//! Mouse and Insert for engines that do not know the trainer. The Vodkarus
//! build of Coroq hands over a call for the mouse (`vodkarus_set_cursor_hook`)
//! and uses another key than Insert itself. An official engine does neither, so
//! two of its imports from `user32.dll` answer differently, in memory only:
//!
//! - `GetForegroundWindow`: while the trainer is open, another window of this
//!   process. The engine then gives the mouse back, as after Alt+Tab.
//! - `GetAsyncKeyState`: Insert is never down, because it opens the trainer.
//!
//! Menyoo redirects `GetAsyncKeyState` as well, and again whenever it finds
//! another function there. It is taken back a moment later, then calls Menyoo's.
use std::cell::Cell;
use std::ffi::{CStr, c_char, c_void};
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};

const VK_INSERT: i32 = 0x2D;
const PAGE_READWRITE: u32 = 4;
const HWND_MESSAGE: *mut c_void = -3_isize as *mut c_void;

type Foreground = extern "system" fn() -> *mut c_void;
type KeyState = extern "system" fn(i32) -> i16;

static OPEN: AtomicBool = AtomicBool::new(false);
static STAND_IN: AtomicUsize = AtomicUsize::new(0);
static FOREGROUND: AtomicUsize = AtomicUsize::new(0);
static KEY_STATE: AtomicUsize = AtomicUsize::new(0);
/// The one in Windows, whatever the import slots say.
static WINDOWS_KEY_STATE: AtomicUsize = AtomicUsize::new(0);
/// Where the program keeps the address of `GetAsyncKeyState`.
static KEY_SLOT: AtomicUsize = AtomicUsize::new(0);
/// How often in a row another function was found there.
static TAKEN: AtomicUsize = AtomicUsize::new(0);
/// Enough for the other side to be done with that memory.
const PATIENCE: usize = 60;

thread_local! {
    static ASKING: Cell<bool> = const { Cell::new(false) };
}

#[link(name = "kernel32")]
unsafe extern "system" {
    fn GetModuleHandleW(name: *const u16) -> *mut u8;
    fn GetProcAddress(module: *mut u8, name: *const c_char) -> *mut c_void;
    fn GetCurrentProcessId() -> u32;
    fn VirtualProtect(address: *mut c_void, size: usize, protect: u32, old: *mut u32) -> i32;
}

#[link(name = "user32")]
unsafe extern "system" {
    fn GetWindowThreadProcessId(window: *mut c_void, process: *mut u32) -> u32;
    fn GetMessageW(message: *mut [u64; 6], window: *mut c_void, first: u32, last: u32) -> i32;
    fn CreateWindowExW(
        ex_style: u32,
        class: *const u16,
        title: *const u16,
        style: u32,
        x: i32,
        y: i32,
        width: i32,
        height: i32,
        parent: *mut c_void,
        menu: *mut c_void,
        instance: *mut c_void,
        param: *mut c_void,
    ) -> *mut c_void;
}

extern "system" fn foreground() -> *mut c_void {
    keep_keys();
    // SAFETY: stored before this function could be called, never changed after.
    let real: Foreground = unsafe { std::mem::transmute(FOREGROUND.load(Ordering::Acquire)) };
    let front = real();
    if !OPEN.load(Ordering::Acquire) {
        return front;
    }
    let mut process = 0;
    // SAFETY: any window handle is allowed, also null.
    let ours = unsafe {
        GetWindowThreadProcessId(front, &mut process);
        process == GetCurrentProcessId()
    };
    if ours { STAND_IN.load(Ordering::Acquire) as *mut c_void } else { front }
}

extern "system" fn key_state(key: i32) -> i16 {
    if key == VK_INSERT {
        return 0;
    }
    // When the other function calls this one in turn, Windows ends the circle.
    let again = ASKING.replace(true);
    let next = if again { &WINDOWS_KEY_STATE } else { &KEY_STATE };
    // SAFETY: as in `foreground`.
    let next: KeyState = unsafe { std::mem::transmute(next.load(Ordering::Acquire)) };
    let state = next(key);
    ASKING.set(again);
    state
}

/// The engine asks for the foreground window all the time, so this notices when
/// another function took the place of `key_state`.
fn keep_keys() {
    let (slot, own) = (KEY_SLOT.load(Ordering::Acquire) as *mut usize, key_state as *const () as usize);
    // SAFETY: null or an import slot of the program, which stays valid.
    if slot.is_null() || unsafe { AtomicUsize::from_ptr(slot) }.load(Ordering::Acquire) == own {
        TAKEN.store(0, Ordering::Relaxed);
    } else if TAKEN.fetch_add(1, Ordering::Relaxed) + 1 == PATIENCE {
        // SAFETY: as above.
        unsafe { put(slot, &KEY_STATE, own) };
        TAKEN.store(0, Ordering::Relaxed);
    }
}

/// The trainer's menu opened or closed.
extern "C" fn trainer_open(open: i32) {
    OPEN.store(open != 0, Ordering::Release);
}

/// Where the 64-bit image at `base` keeps the address of an import by name.
///
/// # Safety
/// `base` is a module Windows loaded into this process.
unsafe fn import_slot(base: *mut u8, dll: &str, name: &str) -> Option<*mut usize> {
    // SAFETY: Windows checked these headers and tables when it loaded the module.
    unsafe {
        let u32_at = |offset: usize| base.add(offset).cast::<u32>().read_unaligned() as usize;
        let text = |offset: usize| CStr::from_ptr(base.add(offset).cast::<c_char>()).to_bytes();
        let headers = u32_at(0x3C);
        // The second data directory of a PE32+ optional header: the imports.
        let mut entry = u32_at(headers + 24 + 112 + 8);
        if entry == 0 {
            return None;
        }
        while u32_at(entry + 12) != 0 {
            if text(u32_at(entry + 12)).eq_ignore_ascii_case(dll.as_bytes()) {
                let (names, slots) = (u32_at(entry), base.add(u32_at(entry + 16)).cast::<usize>());
                let names = base.add(if names == 0 { return None } else { names }).cast::<u64>();
                for index in 0.. {
                    let import = names.add(index).read();
                    if import == 0 {
                        break;
                    }
                    if import >> 63 == 0 && text(import as usize + 2) == name.as_bytes() {
                        return Some(slots.add(index));
                    }
                }
            }
            entry += 20;
        }
        None
    }
}

/// Writes `to` into an import slot and keeps what was there in `real`.
///
/// # Safety
/// `slot` is an import slot of a loaded module.
unsafe fn put(slot: *mut usize, real: &AtomicUsize, to: usize) -> bool {
    let mut protection = 0;
    // SAFETY: the slot is written in one piece while other threads may read it.
    unsafe {
        if VirtualProtect(slot.cast(), size_of::<usize>(), PAGE_READWRITE, &mut protection) == 0 {
            return false;
        }
        let place = AtomicUsize::from_ptr(slot);
        real.store(place.load(Ordering::Acquire), Ordering::Release);
        place.store(to, Ordering::Release);
        VirtualProtect(slot.cast(), size_of::<usize>(), protection, &mut protection);
    }
    true
}

/// Sends an import of the program to `to`, keeps the real one in `real` and
/// returns where the import is.
fn redirect(name: &str, real: &AtomicUsize, to: usize) -> Option<*mut usize> {
    // SAFETY: the program itself is always loaded.
    unsafe {
        let slot = import_slot(GetModuleHandleW(std::ptr::null()), "user32.dll", name)?;
        put(slot, real, to).then_some(slot)
    }
}

/// A window nobody sees. It lives as long as its thread.
fn make_stand_in() {
    let (send, made) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        let class: Vec<u16> = "STATIC\0".encode_utf16().collect();
        let null = std::ptr::null_mut();
        // SAFETY: a message-only window of a system class, used by this thread.
        unsafe {
            let window = CreateWindowExW(0, class.as_ptr(), std::ptr::null(), 0, 0, 0, 0, 0, HWND_MESSAGE, null, null, null);
            STAND_IN.store(window as usize, Ordering::Release);
            let _ = send.send(());
            let mut message = [0; 6];
            while !window.is_null() && GetMessageW(&mut message, null, 0, 0) > 0 {}
        }
    });
    let _ = made.recv();
}

/// Returns what tells the engine about the trainer, or None when this program
/// does not read the mouse and the keys this way.
pub(crate) fn take() -> Option<extern "C" fn(i32)> {
    make_stand_in();
    let user32: Vec<u16> = "user32.dll\0".encode_utf16().collect();
    // SAFETY: NUL-terminated names; this DLL itself imports from user32.
    let windows = unsafe { GetProcAddress(GetModuleHandleW(user32.as_ptr()), c"GetAsyncKeyState".as_ptr()) };
    WINDOWS_KEY_STATE.store(windows as usize, Ordering::Release);
    let slot = (!windows.is_null()).then(|| redirect("GetAsyncKeyState", &KEY_STATE, key_state as *const () as usize));
    match slot.flatten() {
        Some(slot) => KEY_SLOT.store(slot as usize, Ordering::Release),
        None => println!("Insert opens this engine's own panel as well. F8 opens the trainer alone."),
    }
    redirect("GetForegroundWindow", &FOREGROUND, foreground as *const () as usize)
        .is_some()
        .then_some(trainer_open as extern "C" fn(i32))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[link(name = "user32")]
    unsafe extern "system" {
        safe fn GetForegroundWindow() -> *mut c_void;
        safe fn GetAsyncKeyState(key: i32) -> i16;
        safe fn GetDesktopWindow() -> *mut c_void;
    }

    static FRONT: AtomicUsize = AtomicUsize::new(0);

    extern "system" fn front() -> *mut c_void {
        FRONT.load(Ordering::Acquire) as *mut c_void
    }

    extern "system" fn all_down(_: i32) -> i16 {
        i16::MIN
    }

    static MENYOO: AtomicUsize = AtomicUsize::new(0);
    static ASKED: AtomicUsize = AtomicUsize::new(0);

    extern "system" fn menyoo(key: i32) -> i16 {
        ASKED.fetch_add(1, Ordering::AcqRel);
        // SAFETY: what `put` found in the slot.
        let before: KeyState = unsafe { std::mem::transmute(MENYOO.load(Ordering::Acquire)) };
        before(key);
        0x55
    }

    #[test]
    fn the_mouse_and_insert_belong_to_the_trainer() {
        make_stand_in();
        let game = STAND_IN.load(Ordering::Acquire);
        let hook = take().expect("this test imports both functions");
        let stand_in = STAND_IN.load(Ordering::Acquire);
        assert!(game != 0 && stand_in != 0 && game != stand_in);
        assert!(FOREGROUND.swap(front as *const () as usize, Ordering::AcqRel) != 0);
        assert!(KEY_STATE.swap(all_down as *const () as usize, Ordering::AcqRel) != 0);

        assert_eq!((GetAsyncKeyState(VK_INSERT), GetAsyncKeyState(0x41)), (0, i16::MIN));
        let desktop = GetDesktopWindow() as usize;
        for (open, front, seen) in [(0, game, game), (1, game, stand_in), (1, desktop, desktop), (0, game, game)] {
            hook(open);
            FRONT.store(front, Ordering::Release);
            assert_eq!(GetForegroundWindow() as usize, seen);
        }
        // Menyoo takes the keys and calls what it found there. They are taken
        // back, and neither calls the other forever.
        hook(0);
        let slot = KEY_SLOT.load(Ordering::Acquire) as *mut usize;
        // SAFETY: the slot of this test program.
        assert!(unsafe { put(slot, &MENYOO, menyoo as *const () as usize) });
        assert_eq!(GetAsyncKeyState(VK_INSERT), 0x55);
        for _ in 0..PATIENCE {
            GetForegroundWindow();
        }
        assert_eq!((GetAsyncKeyState(VK_INSERT), GetAsyncKeyState(0x41)), (0, 0x55));
        assert!(ASKED.load(Ordering::Acquire) == 2);

        // SAFETY: the program itself is loaded.
        assert!(unsafe { import_slot(GetModuleHandleW(std::ptr::null()), "user32.dll", "NoSuchImport") }.is_none());
    }
}
