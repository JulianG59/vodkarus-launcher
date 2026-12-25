//! Vodkarus: the GTA VI trainer built into the runtime.
//!
//! The ScriptHookVI core and the Nod Menu by Travers are compiled from
//! `cpp/` and linked statically. [`start`] runs the trainer on its own
//! thread: it waits for the title image, hooks the swap chain and
//! `scrThread::UpdateAll`, and draws the menu in the Icarus look.
//! `VODKARUS_TRAINER=0` turns it off.

#[cfg(windows)]
unsafe extern "C" {
    fn vodkarus_trainer_start(config_dir: *const u8) -> i32;
    fn vodkarus_trainer_stop();
    fn vodkarus_trainer_set_cursor_hook(hook: Option<extern "C" fn(i32)>);
}

/// Calls `hook(1)` when the trainer menu opens and `hook(0)` when it closes,
/// so the runtime can free the mouse cursor for it.
pub fn set_cursor_hook(hook: extern "C" fn(i32)) {
    #[cfg(windows)]
    // SAFETY: stores a plain function pointer that lives for the process.
    unsafe {
        vodkarus_trainer_set_cursor_hook(Some(hook))
    }
    #[cfg(not(windows))]
    let _ = hook;
}

/// Starts the trainer once. `config_dir` holds its settings and logs.
pub fn start(config_dir: &std::path::Path) -> bool {
    if std::env::var("VODKARUS_TRAINER").is_ok_and(|v| v.trim() == "0") {
        return false;
    }
    #[cfg(windows)]
    {
        let _ = std::fs::create_dir_all(config_dir);
        let mut dir = config_dir.to_string_lossy().into_owned().into_bytes();
        dir.push(0);
        // SAFETY: a NUL-terminated UTF-8 path; the trainer copies it.
        unsafe { vodkarus_trainer_start(dir.as_ptr()) != 0 }
    }
    #[cfg(not(windows))]
    {
        let _ = config_dir;
        false
    }
}

/// Restores the hooks and stops the trainer thread.
pub fn stop() {
    #[cfg(windows)]
    // SAFETY: safe to call at any time, also when the trainer never started.
    unsafe {
        vodkarus_trainer_stop()
    }
}
