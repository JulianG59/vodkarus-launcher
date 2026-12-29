//! The Vodkarus side of the other builds. Coroq and Victory Bogdy load this DLL as
//! a script hook (`COROQ_LOAD_DLLS`, `BOGDY_LOAD_DLLS`) and call
//! [`coroq_on_title_mapped`] before the title's first code. It loads VISE and the mods from the Vodkarus folder itself
//! (`VODKARUS_HOME`), so all builds always run the same files, then starts the
//! Icarus trainer with the same settings as in `vodkarus.exe`.
//!
//! Tequila has no such hook and loads this DLL as one of its mods, before the
//! title starts. With `VODKARUS_ATTACH=1`, everything happens then ([`DllMain`]).
#![cfg(windows)]

mod engine_input;

use std::ffi::{OsString, c_void};
use std::os::windows::ffi::{OsStrExt, OsStringExt};
use std::path::{Path, PathBuf};
use std::sync::OnceLock;
use std::time::{Duration, Instant, SystemTime};

use vodkarus_mods::{ModEvent, describe, load_mods};

type CursorHook = extern "C" fn(i32);
static CURSOR: OnceLock<CursorHook> = OnceLock::new();

/// Coroq's `CoroqTitleInfo`, version 1.
#[repr(C)]
pub struct TitleInfo {
    struct_size: u32,
    version: u32,
    image_base: *mut c_void,
    image_size: u64,
    exe_path: *const u16,
}

/// The Vodkarus build of the engine hands over what frees the mouse cursor.
#[unsafe(no_mangle)]
pub extern "C" fn vodkarus_set_cursor_hook(hook: CursorHook) {
    let _ = CURSOR.set(hook);
}

fn wide(path: &Path) -> Vec<u16> {
    path.as_os_str().encode_wide().chain([0]).collect()
}

#[link(name = "kernel32")]
unsafe extern "system" {
    fn AddDllDirectory(path: *const u16) -> *mut c_void;
    fn LoadLibraryExW(name: *const u16, file: *mut c_void, flags: u32) -> *mut c_void;
    fn GetLastError() -> u32;
    fn GetModuleHandleW(name: *const u16) -> *mut u8;
    fn GetProcAddress(module: *mut u8, name: *const std::ffi::c_char) -> *mut c_void;
    fn VirtualProtect(at: *mut c_void, size: usize, protect: u32, before: *mut u32) -> i32;
    fn GetCurrentProcess() -> *mut c_void;
    fn QueryFullProcessImageNameW(process: *mut c_void, flags: u32, name: *mut u16, len: *mut u32) -> i32;
}

/// Mods expect the Vodkarus folder to be the program's own, so what they need
/// is looked for there as well. The title's own loads are not affected.
fn load(path: &Path) -> Result<(), u32> {
    /// `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`
    const SEARCH: u32 = 0x100 | 0x1000;
    // SAFETY: a NUL-terminated absolute path; the module stays loaded.
    let module = unsafe { LoadLibraryExW(wide(path).as_ptr(), std::ptr::null_mut(), SEARCH) };
    // SAFETY: reads this thread's last error.
    if module.is_null() { Err(unsafe { GetLastError() }) } else { Ok(()) }
}

/// VISE starts from its `xinput1_4.dll` beside `vodkarus.exe`.
fn load_vise(home: &Path) -> bool {
    let proxy = home.join("xinput1_4.dll");
    if !home.join("vise_core.dll").is_file() || !proxy.is_file() || std::env::var("LARP_NO_MODS").is_ok_and(|v| v.trim() == "1") {
        return false;
    }
    let loaded = load(&proxy);
    match loaded {
        Ok(()) => println!("VISE loaded ({}).", proxy.display()),
        Err(code) => println!("VISE did not load (Windows error {code}): running without it."),
    }
    loaded.is_ok()
}

/// The launcher's copy of Menyoo. In `vodkarus.exe` it is there before all mods.
fn load_menyoo() {
    let Some(dll) = std::env::var_os("VODKARUS_MENYOO").map(PathBuf::from).filter(|p| p.is_absolute()) else { return };
    let event = match load(&dll) {
        Ok(()) => ModEvent::Loaded(dll),
        Err(code) => ModEvent::Failed(dll, code),
    };
    println!("{}", describe(&event));
}

/// Tequila's native version is the title's program itself, and it is larger than
/// the original. VISE has to be handed the image and takes the original size
/// only, in the header too. Tequila shows that size while it loads its mods.
/// VISE is not that quick, so the size stays until it has found the title. While
/// it prepares, it needs the real one: the import table lies in what Tequila
/// added. Its plugins then look for the original size again, at any time.
fn hand_over_image(home: &Path) {
    // SAFETY: the main module stays mapped.
    let Some((size, original, mapped)) = (unsafe { image_size(GetModuleHandleW(std::ptr::null())) }) else { return };
    let size = size as usize;
    let log = home.join("vise.log");
    // VISE itself is loaded by a thread of its `xinput1_4.dll`, later than this.
    std::thread::spawn(move || {
        let (start, now) = (Instant::now(), SystemTime::now());
        // Its log says so at once, its status after all its preparations.
        let logged = || {
            std::fs::metadata(&log).and_then(|m| m.modified()).is_ok_and(|at| at >= now)
                && std::fs::read(&log).is_ok_and(|text| text.windows(MATCHED.len()).any(|part| part == MATCHED))
        };
        let mut found = false;
        while !found && start.elapsed() < Duration::from_secs(10) {
            if original < mapped {
                // SAFETY: the size in the header of the main module.
                unsafe { write_size(size as *mut u32, original) };
            }
            found = match vise_state(original) {
                LOOKING => logged(),
                state => state == READY,
            };
            std::thread::sleep(Duration::from_millis(5));
        }
        let took = start.elapsed().as_millis();
        // SAFETY: as above.
        unsafe { write_size(size as *mut u32, mapped) };
        println!("VISE {} ({} ms).", if found { "found the title" } else { "did not find the title" }, took);
        while found && vise_state(original) == LOOKING && start.elapsed() < Duration::from_secs(60) {
            std::thread::sleep(Duration::from_millis(5));
        }
        if found && original < mapped {
            // SAFETY: as above.
            unsafe { write_size(size as *mut u32, original) };
        }
    });
}

/// What VISE writes into its log when it has found the title.
const MATCHED: &[u8] = b"matched target image";

/// `vise_core_get_status`.
#[repr(C)]
#[derive(Default)]
struct ViseStatus {
    size: u32,
    /// 0 before it runs, [`LOOKING`] for the title and preparing, then [`READY`] or a failure.
    state: u32,
    rest: [u64; 4],
}
const LOOKING: u32 = 1;
const READY: u32 = 2;

/// Hands the title's program to VISE, once that is loaded, and asks how far it is.
fn vise_state(image_size: u32) -> u32 {
    // SAFETY: NUL-terminated names; VISE's exports with their C signatures.
    unsafe {
        let core = GetModuleHandleW(wide(Path::new("vise_core.dll")).as_ptr());
        if core.is_null() {
            return 0;
        }
        let set = GetProcAddress(core, c"vise_core_set_game_image".as_ptr());
        let status = GetProcAddress(core, c"vise_core_get_status".as_ptr());
        if set.is_null() || status.is_null() {
            return 0;
        }
        let set: unsafe extern "C" fn(*const c_void, u64) = std::mem::transmute(set);
        let status: unsafe extern "C" fn(*mut ViseStatus) -> i32 = std::mem::transmute(status);
        set(GetModuleHandleW(std::ptr::null()).cast(), image_size.into());
        let mut now = ViseStatus { size: size_of::<ViseStatus>() as u32, ..Default::default() };
        status(&mut now);
        now.state
    }
}

/// Where the header of the program at `base` says its size, what it says, and
/// how much its sections take up.
///
/// # Safety
/// `base` is a mapped program.
unsafe fn image_size(base: *mut u8) -> Option<(*mut u32, u32, u32)> {
    // SAFETY: the header of a mapped program is readable, its section table included.
    unsafe {
        let nt = base.add(base.add(0x3c).cast::<u32>().read_unaligned() as usize);
        let sections = nt.add(6).cast::<u16>().read_unaligned() as usize;
        let table = nt.add(24 + nt.add(20).cast::<u16>().read_unaligned() as usize);
        let end = |i: usize| {
            let section = table.add(40 * i);
            section.add(12).cast::<u32>().read_unaligned().checked_add(section.add(8).cast::<u32>().read_unaligned())
        };
        let mapped = (0..sections).filter_map(end).max()?.checked_next_multiple_of(0x1000)?;
        let size = nt.add(0x50).cast::<u32>();
        Some((size, size.read_unaligned(), mapped))
    }
}

/// Header pages are read-only.
///
/// # Safety
/// `at` is an aligned value in the header of the program.
unsafe fn write_size(at: *mut u32, value: u32) {
    const PAGE_READWRITE: u32 = 4;
    let mut before = 0;
    // SAFETY: as documented.
    unsafe {
        if at.read_volatile() != value && VirtualProtect(at.cast(), 4, PAGE_READWRITE, &mut before) != 0 {
            at.write_volatile(value);
            VirtualProtect(at.cast(), 4, before, &mut before);
        }
    }
}

/// This program's file. `current_exe` gives the outer `tequila.exe`, as which
/// the native version passes itself off while it loads its mods.
fn program() -> Option<PathBuf> {
    let mut name = [0u16; 1024];
    let mut len = name.len() as u32;
    // SAFETY: the buffer and its length.
    let found = unsafe { QueryFullProcessImageNameW(GetCurrentProcess(), 0, name.as_mut_ptr(), &mut len) } != 0;
    found.then(|| OsString::from_wide(&name[..len as usize]).into())
}

/// What the Vodkarus folder adds to the mods Tequila has itself. One that is in
/// both is left to Tequila.
fn attach() {
    let Some(home) = std::env::var_os("VODKARUS_HOME").map(PathBuf::from).filter(|p| p.is_absolute()) else { return };
    let program = program();
    let own = program.as_deref().and_then(Path::parent);
    let native = own.is_some_and(|dir| dir.ends_with("native"));
    let folders: Vec<_> = own.into_iter().chain(own.filter(|_| native).and_then(Path::parent)).collect();
    let theirs: Vec<_> = folders.iter().map(|dir| dir.join("mods")).collect();
    // SAFETY: Tequila loads its mods on the only thread there is so far.
    unsafe {
        // Its own meaning of this one, a folder with this DLL alone, is settled.
        match std::env::var_os("VODKARUS_EXTRA_MODS") {
            Some(dir) => std::env::set_var("LARP_MODS_DIR", dir),
            None => std::env::remove_var("LARP_MODS_DIR"),
        }
        AddDllDirectory(wide(&home).as_ptr());
    }
    if !theirs.iter().any(|dir| dir.join("MenyooDX12.dll").is_file()) {
        load_menyoo();
    }
    if folders.iter().any(|dir| dir.join("vise_core.dll").is_file() && dir.join("xinput1_4.dll").is_file()) {
        // Two of them would hook the same code.
        println!("VISE: Tequila has its own, with its own plugins.");
    } else if load_vise(&home) && native {
        hand_over_image(&home);
    }
    let missing = |path: &Path| !path.file_name().is_some_and(|name| theirs.iter().any(|dir| dir.join(name).is_file()));
    load_mods(Some(&home), |path| if missing(path) { load(path) } else { Ok(()) }, |event| println!("{}", describe(&event)));
}

/// # Safety
/// Called by Windows.
#[unsafe(no_mangle)]
#[allow(non_snake_case)]
pub unsafe extern "system" fn DllMain(_: *mut c_void, reason: u32, _: *mut c_void) -> i32 {
    const ATTACH: u32 = 1;
    if reason == ATTACH && std::env::var("VODKARUS_ATTACH").is_ok_and(|v| v == "1") {
        attach();
    }
    1
}

/// # Safety
/// `info` is Coroq's title description or null.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn coroq_on_title_mapped(info: *const TitleInfo) -> i32 {
    // SAFETY: as documented; the first two fields exist in every version.
    if info.is_null() || unsafe { (*info).version != 1 || (*info).struct_size < 32 } {
        return 1;
    }
    let home = std::env::var_os("VODKARUS_HOME").map(PathBuf::from).filter(|p| p.is_absolute());
    if let Some(home) = &home {
        // SAFETY: a NUL-terminated absolute path.
        unsafe { AddDllDirectory(wide(home).as_ptr()) };
        load_menyoo();
        load_vise(home);
        if !load_mods(Some(home), load, |event| println!("{}", describe(&event))) {
            println!("Mods are off.");
        }
    }
    let settings = std::env::var_os("LOCALAPPDATA").map(PathBuf::from).or(home).unwrap_or_default();
    let trainer = vodkarus_trainer::start(&settings.join("Vodkarus").join("trainer"));
    if trainer && let Some(hook) = CURSOR.get().copied().or_else(engine_input::take) {
        vodkarus_trainer::set_cursor_hook(hook);
    }
    if trainer {
        println!("Vodkarus trainer on: Insert opens the menu.");
    }
    0
}
