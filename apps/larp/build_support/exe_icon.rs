//! The runner's icon as a compiled resource file, written here byte for byte
//! so that neither the Windows SDK's `rc.exe` nor `llvm-rc` is needed: the
//! Linux cross-build has no resource compiler (`linux/build.sh`).

/// The icon group's number, which `host.rs` loads the window's icon by.
/// Explorer shows the lowest one.
pub const GROUP: u16 = 1;

const RT_ICON: u16 = 3;
const RT_GROUP_ICON: u16 = 14;

fn u16_at(bytes: &[u8], at: usize) -> Option<u16> {
    Some(u16::from_le_bytes(bytes.get(at..at + 2)?.try_into().ok()?))
}

fn u32_at(bytes: &[u8], at: usize) -> Option<u32> {
    Some(u32::from_le_bytes(bytes.get(at..at + 4)?.try_into().ok()?))
}

/// One RESOURCEHEADER with its data, padded to four bytes.
fn entry(out: &mut Vec<u8>, kind: u16, name: u16, data: &[u8]) {
    out.extend(u32::try_from(data.len()).expect("resource size").to_le_bytes());
    out.extend(32u32.to_le_bytes()); // The header's size.
    for id in [0xFFFF, kind, 0xFFFF, name] {
        out.extend(id.to_le_bytes());
    }
    out.extend([0; 4]); // The data's version.
    // Movable, pure and discardable, as rc.exe marks icons; ignored since Win32.
    out.extend(if kind == 0 { 0u16 } else { 0x1030 }.to_le_bytes());
    out.extend(if kind == 0 { 0u16 } else { 0x0409 }.to_le_bytes());
    out.extend([0; 8]); // The entry's version and characteristics.
    out.extend(data);
    out.resize(out.len().next_multiple_of(4), 0);
}

/// The `.res` file with the pictures of the `.ico` file `ico` and their
/// group; `None` if it is not a whole icon file.
pub fn resource(ico: &[u8]) -> Option<Vec<u8>> {
    let count = u16_at(ico, 4)?;
    if u16_at(ico, 0)? != 0 || u16_at(ico, 2)? != 1 || count == 0 {
        return None;
    }
    let mut out = Vec::new();
    entry(&mut out, 0, 0, &[]); // Every 32-bit .res begins with an empty entry.
    let mut group = ico[..6].to_vec();
    for i in 0..count {
        // ICONDIRENTRY: twelve bytes shared with the group's entry, then the
        // picture's place in the file, where the group has its number.
        let at = 6 + 16 * usize::from(i);
        let size = usize::try_from(u32_at(ico, at + 8)?).ok()?;
        let from = usize::try_from(u32_at(ico, at + 12)?).ok()?;
        entry(&mut out, RT_ICON, i + 1, ico.get(from..from.checked_add(size)?)?);
        group.extend(&ico[at..at + 12]);
        group.extend((i + 1).to_le_bytes());
    }
    entry(&mut out, RT_GROUP_ICON, GROUP, &group);
    Some(out)
}
