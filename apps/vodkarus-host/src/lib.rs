//! The Vodkarus side of the other builds. Coroq and Victory Bogdy load this DLL as
//! a script hook (`COROQ_LOAD_DLLS`, `BOGDY_LOAD_DLLS`) and call
//! [`coroq_on_title_mapped`] before the title's first code. It loads VISE and the mods from the Vodkarus folder itself
//! (`VODKARUS_HOME`), so all builds always run the same files, then starts the
//! Icarus trainer with the same settings as in `vodkarus.exe`.
#![cfg(windows)]

mod engine_input;

use std::ffi::c_void;
use std::os::windows::ffi::OsStrExt;
use std::path::{Path, PathBuf};
use std::sync::OnceLock;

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
fn load_vise(home: &Path) {
    let proxy = home.join("xinput1_4.dll");
    if !home.join("vise_core.dll").is_file() || !proxy.is_file() || std::env::var("LARP_NO_MODS").is_ok_and(|v| v.trim() == "1") {
        return;
    }
    match load(&proxy) {
        Ok(()) => println!("VISE loaded ({}).", proxy.display()),
        Err(code) => println!("VISE did not load (Windows error {code}): running without it."),
    }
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
