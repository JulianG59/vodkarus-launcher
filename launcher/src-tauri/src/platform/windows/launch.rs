use std::process::Command;
pub fn command(path: impl AsRef<std::ffi::OsStr>) -> Command {
    let mut command = Command::new(path);
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        command.creation_flags(0x0800_0000); // CREATE_NO_WINDOW
    }
    command
}

use crate::{
    config::{Config, GAME_EXE},
    process::Kind,
};
use anyhow::Result;
use std::{
    ffi::OsStr,
    path::Path,
    time::{Duration, Instant},
};
pub(crate) struct LaunchContext;
impl LaunchContext {
    pub(crate) fn new(_: &mut Config, _: Kind) -> Result<Self> {
        Ok(Self)
    }
    pub(crate) fn child(&self, c: &Config, root: &Path, _: Kind) -> Command {
        let mut cmd = command(&c.paths.larp_exe);
        cmd.current_dir(root);
        for (key, _) in std::env::vars_os() {
            if crate::process::is_managed_larp_env(&key.to_string_lossy().to_ascii_uppercase()) {
                cmd.env_remove(key);
            }
        }
        cmd
    }
    pub(crate) fn inherited(&self, _: &str) -> Option<&OsStr> {
        None
    }
    pub(crate) fn play(&self, cmd: &mut Command, c: &Config) {
        cmd.arg("run")
            .arg(c.paths.game_dir.join(GAME_EXE))
            .arg("--execute");
    }
    pub(crate) fn preflight(&self, _: &Command, _: bool) -> Result<String> {
        Ok(String::new())
    }
}
pub(crate) fn prepare(cmd: &mut Command, c: &Config, translate: bool) {
    cmd.arg(if translate {
        "translate"
    } else {
        "prepare-shaders"
    })
    .arg(&c.paths.game_dir);
}
pub(crate) fn validate_runtime(_: &Path) -> Result<()> {
    Ok(())
}

pub(crate) struct RunningChild {
    pub(crate) child: std::process::Child,
    program: std::path::PathBuf,
    stop_deadline: Option<Instant>,
    /// The native renderer: the child only starts the game, which is a process of its own.
    native: bool,
    /// Tequila: as with the native renderer, or the game itself.
    tequila: bool,
}
impl RunningChild {
    pub(crate) fn spawn(
        cmd: Command,
        installation: &mut crate::instance::Installation,
    ) -> Result<Self> {
        use anyhow::Context;
        let program = std::path::PathBuf::from(cmd.get_program());
        let native = program.file_name() == Some(OsStr::new(crate::process::NATIVE_EXE));
        let tequila = program.file_name() == Some(OsStr::new(crate::tequila::ENGINE));
        let starting = if tequila || crate::builds::is_engine(&program) {
            "Starting the engine of the chosen build"
        } else if native {
            "Starting vodka-native.exe"
        } else {
            "Starting vodkarus.exe"
        };
        Ok(Self {
            child: installation.spawn(cmd).context(starting)?,
            program,
            stop_deadline: None,
            native,
            tequila,
        })
    }
    pub(crate) fn poll(&mut self, cancel: bool) -> Result<Option<std::process::ExitStatus>> {
        let exit = self.child.try_wait()?;
        if !cancel || exit.is_some() {
            return Ok(exit);
        }
        // The open child handle keeps this PID from being recycled.
        let pid = self.child.id();
        let close_all = || {
            let closed: Vec<_> = descendants(pid).into_iter().map(|pid| request_close(pid, true)).collect();
            closed.contains(&true)
        };
        if self.stop_deadline.is_none()
            && (crate::builds::signal_quit(&self.program, pid)
                || self.tequila && (close_all() || request_close(pid, false)))
        {
            self.stop_deadline = Some(Instant::now() + BUILD_GRACE);
        }
        if force_stop(&mut self.stop_deadline, Instant::now(), || {
            if self.native {
                // Without a window it is still preparing, which can stop at any time.
                close_all()
            } else {
                request_close(pid, false)
            }
        }) {
            self.child.kill()?;
            return Ok(self.child.try_wait()?);
        }
        Ok(None)
    }
}

// The title has a one-second suspend deadline, then drains saves, flushes the
// pipeline cache and disarms the NR session marker. The runner keeps draining
// child output meanwhile. A hung window must not extend this on each poll.
const CLOSE_GRACE: Duration = Duration::from_secs(5);
/// The other builds need about six seconds to end their save and graphics work.
const BUILD_GRACE: Duration = Duration::from_secs(20);

/// Asks for a close on the first call only. True once the child must be
/// killed: the grace is over, or nothing could be asked.
fn force_stop(deadline: &mut Option<Instant>, now: Instant, close: impl FnOnce() -> bool) -> bool {
    let until = deadline.get_or_insert_with(|| if close() { now + CLOSE_GRACE } else { now });
    now >= *until
}

#[derive(Debug, PartialEq, Eq)]
enum GameWindow {
    /// The GPU layer's own window. It is only made to present in.
    Presenter,
    /// Made by the title and hooked by the HLE.
    Title,
}

/// Never matches mod windows, dialogs or the borderless backdrop.
fn game_window(hooked: bool, class: &[u16]) -> Option<GameWindow> {
    if class.iter().copied().eq("larp".encode_utf16()) {
        Some(GameWindow::Presenter)
    } else {
        hooked.then_some(GameWindow::Title)
    }
}

/// The processes `root` started, and those they started. Its end takes all of
/// them along (`native/apps/launcher/src/family.rs`).
fn descendants(root: u32) -> Vec<u32> {
    use ::windows::Win32::{
        Foundation::CloseHandle,
        System::Diagnostics::ToolHelp::{
            CreateToolhelp32Snapshot, PROCESSENTRY32W, Process32FirstW, Process32NextW, TH32CS_SNAPPROCESS,
        },
    };
    let mut all = Vec::new();
    // SAFETY: the entry has its size, and the snapshot is closed once.
    unsafe {
        let Ok(snapshot) = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) else { return Vec::new() };
        let mut entry = PROCESSENTRY32W { dwSize: size_of::<PROCESSENTRY32W>() as u32, ..Default::default() };
        let mut more = Process32FirstW(snapshot, &mut entry).is_ok();
        while more {
            all.push((entry.th32ProcessID, entry.th32ParentProcessID));
            more = Process32NextW(snapshot, &mut entry).is_ok();
        }
        let _ = CloseHandle(snapshot);
    }
    family(root, &all)
}

fn family(root: u32, all: &[(u32, u32)]) -> Vec<u32> {
    let mut found = vec![root];
    let mut at = 0;
    while let Some(&parent) = found.get(at) {
        at += 1;
        for &(pid, of) in all {
            if of == parent && pid != 0 && !found.contains(&pid) {
                found.push(pid);
            }
        }
    }
    found.remove(0);
    found
}

/// Posts one WM_CLOSE to the game window of `pid`. Nothing here waits for
/// that window's thread. False without a window or if the post failed.
/// `any`: the native renderer's game window has none of our marks.
fn request_close(pid: u32, any: bool) -> bool {
    use ::windows::{
        Win32::{
            Foundation::{HWND, LPARAM, WPARAM},
            UI::WindowsAndMessaging::{
                EnumWindows, GA_ROOTOWNER, GetAncestor, GetClassNameW, GetPropW,
                GetWindowThreadProcessId, IsWindowVisible, PostMessageW, WM_CLOSE,
            },
        },
        core::{BOOL, w},
    };
    struct Target {
        pid: u32,
        any: bool,
        window: Option<HWND>,
    }
    extern "system" fn visit(hwnd: HWND, param: LPARAM) -> BOOL {
        // SAFETY: EnumWindows supplies hwnd and synchronously passes back the
        // live Target below. Only query the property, never dereference it.
        unsafe {
            let target = &mut *(param.0 as *mut Target);
            let mut owner = 0;
            GetWindowThreadProcessId(hwnd, Some(&mut owner));
            if owner != target.pid
                || !IsWindowVisible(hwnd).as_bool()
                || GetAncestor(hwnd, GA_ROOTOWNER) != hwnd
            {
                return true.into();
            }
            let mut class = [0; 32];
            let len = GetClassNameW(hwnd, &mut class).max(0) as usize;
            let hooked = target.any || !GetPropW(hwnd, w!("larp.wndproc")).0.is_null();
            match game_window(hooked, &class[..len]) {
                Some(GameWindow::Presenter) => {
                    target.window = Some(hwnd);
                    return false.into();
                }
                Some(GameWindow::Title) if target.window.is_none() => target.window = Some(hwnd),
                _ => {}
            }
            true.into()
        }
    }
    let mut target = Target { pid, any, window: None };
    // SAFETY: the callback borrows target only during this enumeration. The
    // message carries no pointers and Windows validates the handle.
    unsafe {
        let _ = EnumWindows(Some(visit), LPARAM(&raw mut target as isize));
        target
            .window
            .is_some_and(|hwnd| PostMessageW(Some(hwnd), WM_CLOSE, WPARAM(0), LPARAM(0)).is_ok())
    }
}

impl LaunchContext {
    pub(crate) fn settings_changes(
        &self,
        _: &Config,
        changes: crate::settings::Values,
    ) -> crate::settings::Values {
        changes
    }
    pub(crate) fn warp(&self) -> Option<std::ffi::OsString> {
        std::env::var_os("LARP_WARP")
    }
    pub(crate) fn mouse_override(&self) -> Option<std::ffi::OsString> {
        std::env::var_os("LARP_MOUSE_RAW_THREAD")
    }
}

#[cfg(test)]
mod stop_tests {
    use super::*;

    #[test]
    fn stop_posts_once_and_waits_only_until_the_original_deadline() {
        let now = Instant::now();
        let mut deadline = None;
        assert!(!force_stop(&mut deadline, now, || true));
        let end = now + CLOSE_GRACE;
        let before = end - Duration::from_millis(1);
        assert!(!force_stop(&mut deadline, before, || unreachable!()));
        assert!(force_stop(&mut deadline, end, || unreachable!()));
        assert!(force_stop(&mut deadline, end, || unreachable!()));
    }

    #[test]
    fn the_native_renderers_processes_are_found_through_each_other() {
        // The game (3) was started by the starter (2) and began anew (5). 7 is somebody else's, 0 is Windows' own.
        let all = [(0, 0), (1, 0), (2, 1), (3, 2), (5, 3), (7, 1), (9, 9)];
        assert_eq!(family(2, &all), [3, 5]);
        assert!(family(7, &all).is_empty());
        assert!(family(9, &all).is_empty());
    }

    #[test]
    fn no_window_or_failed_post_keeps_immediate_stop() {
        assert!(force_stop(&mut None, Instant::now(), || false));
    }

    #[test]
    fn only_game_windows_are_closed() {
        let class = |name: &str| name.encode_utf16().collect::<Vec<_>>();
        assert_eq!(
            game_window(false, &class("larp")),
            Some(GameWindow::Presenter)
        );
        assert_eq!(
            game_window(true, &class("title")),
            Some(GameWindow::Title)
        );
        for other in ["", "larp-backdrop", "#32770", "ModOverlay"] {
            assert_eq!(game_window(false, &class(other)), None, "{other}");
        }
    }

    fn windowless() -> RunningChild {
        let child = command("ping.exe")
            .args(["-n", "60", "127.0.0.1"])
            .stdout(std::process::Stdio::null())
            .spawn()
            .unwrap();
        RunningChild {
            child,
            program: "ping.exe".into(),
            stop_deadline: None,
            native: false,
            tequila: false,
        }
    }

    fn stopped(running: &mut RunningChild) -> std::process::ExitStatus {
        let start = Instant::now();
        loop {
            if let Some(exit) = running.poll(true).unwrap() {
                return exit;
            }
            assert!(start.elapsed() < CLOSE_GRACE, "the child was not killed");
            std::thread::sleep(Duration::from_millis(10));
        }
    }

    #[test]
    fn a_child_without_a_window_is_killed_at_once() {
        let mut running = windowless();
        assert!(running.poll(false).unwrap().is_none());
        assert!(running.stop_deadline.is_none());
        assert!(!request_close(running.child.id(), false));
        assert!(!request_close(running.child.id(), true));
        assert!(descendants(std::process::id()).contains(&running.child.id()));
        assert!(!stopped(&mut running).success());
        // Later polls report the same exit and kill nothing.
        assert!(running.poll(true).unwrap().is_some());
    }

    #[test]
    fn a_child_that_ignores_the_close_is_killed_after_the_grace() {
        let mut running = windowless();
        let until = Instant::now() + Duration::from_millis(300);
        running.stop_deadline = Some(until);
        assert!(running.poll(true).unwrap().is_none());
        assert!(!stopped(&mut running).success());
        assert!(Instant::now() >= until);
    }
}
