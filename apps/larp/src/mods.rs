//! Native mods ([`vodkarus_mods`]), the built-in VI-Ultrawide patches and the
//! trainer.
//!
//! With Auto, `LARP_ULTRAWIDE=1` enables VI-Ultrawide by outcome
//! (github.com/outcome/VI-Ultrawide) with options from `ultrawide\uw-options.ini`.
//! Explicit sizes always bypass the ini and use patches only for unlisted sizes.

use std::path::{Path, PathBuf};

use vodkarus_mods::{ModEvent, describe, file_stem};

/// Pending resolution patches. The title can still report a listed size
/// when the mod renders to a different output and UI target.
#[derive(Clone, Copy)]
pub struct UltrawideTarget {
    pub output: (u32, u32),
    pub ui: (u32, u32),
    pub hosted: bool,
}

static ULTRAWIDE_TARGET: std::sync::OnceLock<UltrawideTarget> = std::sync::OnceLock::new();

pub fn ultrawide_target() -> Option<UltrawideTarget> {
    ULTRAWIDE_TARGET.get().copied()
}

#[derive(Debug, PartialEq, Eq)]
enum ResolutionPath {
    Title,
    Hosted((u32, u32)),
    Ini,
}

fn resolution_path(requested: Option<(u32, u32)>, toggled: bool) -> ResolutionPath {
    match requested {
        Some((w, h)) if larp_game::settings::title_lists(w, h) => {
            if toggled {
                tracing::info!("explicit {w}x{h}: Ultrawide toggle ignored");
            }
            ResolutionPath::Title
        }
        Some(size) => ResolutionPath::Hosted(size),
        None if toggled => ResolutionPath::Ini,
        None => ResolutionPath::Title,
    }
}

/// Start only the patches needed by the selected output. Hosted sizes leave
/// heap, page pool and back-buffer sizing to the runtime. An automatic size is
/// that of the display the game opens on (`run::remember_window` before this).
pub fn start_ultrawide(game_dir: Option<&Path>) {
    let toggled = std::env::var("LARP_ULTRAWIDE").is_ok_and(|v| v.trim() == "1");
    let custom = match resolution_path(requested_resolution(), toggled) {
        ResolutionPath::Title => return,
        ResolutionPath::Hosted(size) => Some(size),
        ResolutionPath::Ini => None,
    };
    let Some(dir) = std::env::current_exe().ok().and_then(|exe| exe.parent().map(|d| d.join("ultrawide"))) else {
        return;
    };
    let started = larp_ultrawide::start_at(dir, game_dir.map(Path::to_path_buf), custom, || {
        larp_gpu::windowplace::target().map(|t| t.size)
    });
    if started.patching
        && let Some(output) = started.res
    {
        let _ = ULTRAWIDE_TARGET.set(UltrawideTarget {
            output,
            ui: started.ui.unwrap_or(output),
            hosted: started.hosted,
        });
        larp_hle::settings::any_size_patches(larp_ultrawide::settle);
    }
    let res = started.res.map_or("the title's own".to_string(), |(w, h)| format!("{w}x{h}"));
    tracing::info!(res = %res, patching = started.patching, toggled, hosted = started.hosted, "ultrawide on");
    match custom {
        Some(_) => eprintln!(
            "Resolution {res} requests the built-in VI-Ultrawide patches by outcome. This preset ignores uw-options.ini."
        ),
        None => eprintln!(
            "Ultrawide on (VI-Ultrawide by outcome): {res} resolution; options in {}.",
            started.ini.display()
        ),
    }
}

fn requested_resolution() -> Option<(u32, u32)> {
    larp_game::settings::output_choice(&std::env::var("LARP_RESOLUTION").ok()?)
}

/// Loads the `.dll` and `.asi` mods beside this executable.
pub fn load_mods() {
    let exe = std::env::current_exe().ok();
    let on = vodkarus_mods::load_mods(exe.as_deref().and_then(Path::parent), vodkarus_mods::load_library, |event| {
        eprintln!("{}", describe(&event));
        match event {
            ModEvent::Loaded(dll) => {
                tracing::info!(mod_name = %file_stem(&dll), path = %dll.display(), "mod loaded");
            }
            ModEvent::Failed(dll, code) => {
                tracing::warn!(mod_name = %file_stem(&dll), path = %dll.display(), error = code, "mod failed to load");
            }
            ModEvent::LeftToHost { asi, host } => {
                tracing::info!(mod_name = %file_stem(&asi), path = %asi.display(), host = %host.display(), "mod left to its plugin host");
            }
        }
    });
    if !on {
        tracing::info!("mods: off (LARP_NO_MODS=1)");
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn explicit_resolution_takes_precedence_over_ultrawide_options() {
        use super::{ResolutionPath::*, resolution_path};
        for toggled in [false, true] {
            assert_eq!(resolution_path(Some((2560, 1440)), toggled), Title);
            for size in [(3440, 1440), (2560, 1080)] {
                assert_eq!(resolution_path(Some(size), toggled), Hosted(size));
            }
        }
        assert_eq!(resolution_path(None, true), Ini);
        assert_eq!(resolution_path(None, false), Title);
    }
}

/// Starts the built-in Vodkarus trainer (the Nod Menu by Travers in the
/// Icarus UI, crate `vodkarus-trainer`). It waits on its own thread for the
/// title image. Settings and its log are in `%LOCALAPPDATA%\Vodkarus\trainer`.
/// `VODKARUS_TRAINER=0` turns it off.
pub fn start_trainer() -> bool {
    let dir = std::env::var_os("LOCALAPPDATA")
        .map(PathBuf::from)
        .or_else(|| std::env::current_exe().ok().and_then(|e| e.parent().map(Path::to_path_buf)))
        .unwrap_or_default()
        .join("Vodkarus")
        .join("trainer");
    extern "C" fn trainer_menu(open: i32) {
        larp_hle::modules::gameinput::mnk::set_trainer_menu_open(open != 0);
    }
    vodkarus_trainer::set_cursor_hook(trainer_menu);
    if vodkarus_trainer::start(&dir) {
        tracing::info!(dir = %dir.display(), "vodkarus trainer on");
        eprintln!("Vodkarus trainer on: Insert opens the menu.");
        return true;
    }
    false
}
