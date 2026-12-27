//! Decides where the files of a downloaded mod belong. Authors pack them in
//! many ways. Whatever is not clearly a mod is left out or refused. Nothing
//! from a download is ever started.
use std::collections::HashSet;

use anyhow::{Result, bail, ensure};
use serde::{Deserialize, Serialize};

use super::super::{runtime_file, safe_name};

const PROGRAM: &str = "This is a program of its own, not a mod. Follow the author's instructions.";
const MAX_FILES: usize = 6000;
const MAX_UNPACKED: u64 = 4 * 1024 * 1024 * 1024;

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Root {
    Mods,
    Plugins,
    Scripts,
}

impl Root {
    fn named(folder: &str) -> Option<Self> {
        match folder.to_ascii_lowercase().as_str() {
            "mods" => Some(Self::Mods),
            "plugins" => Some(Self::Plugins),
            "scripts" => Some(Self::Scripts),
            _ => None,
        }
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct File {
    /// Position in the archive.
    pub index: usize,
    pub root: Root,
    /// Below the folder, with `/`.
    pub path: String,
}

#[derive(Debug, Default)]
pub struct Plan {
    pub files: Vec<File>,
    pub skipped: Vec<String>,
}

fn extension(name: &str) -> String {
    name.rsplit_once('.').map(|(_, ext)| ext.to_ascii_lowercase()).unwrap_or_default()
}

pub fn is_code(name: &str) -> bool {
    matches!(extension(name).as_str(), "dll" | "asi" | "luau")
}

/// Settings the player may have changed.
pub fn is_settings(name: &str) -> bool {
    matches!(extension(name).as_str(), "ini" | "json" | "toml" | "cfg" | "conf" | "yaml" | "yml" | "xml" | "txt")
}

pub fn program(name: &str) -> bool {
    matches!(
        extension(name).as_str(),
        "exe" | "msi" | "com" | "scr" | "bat" | "cmd" | "ps1" | "psm1" | "vbs" | "wsf" | "lnk" | "reg" | "sh" | "py" | "elf"
    )
}

/// DLLs that Windows or the title would load under a system name. They belong
/// beside a program, where the launcher only ever puts its own files.
fn proxy(name: &str) -> bool {
    let name = name.to_ascii_lowercase();
    matches!(
        name.as_str(),
        "dxgi.dll" | "d3d9.dll" | "d3d10.dll" | "d3d11.dll" | "d3d12.dll" | "version.dll" | "winmm.dll" | "winhttp.dll"
            | "wininet.dll" | "dinput8.dll" | "dsound.dll" | "dbghelp.dll" | "opengl32.dll" | "bink2w64.dll"
    ) || (name.starts_with("xinput") && name.ends_with(".dll"))
}

fn installer(name: &str) -> bool {
    let name = name.to_ascii_lowercase();
    ["install", "setup", "update"].iter().any(|word| name.contains(word))
}

/// Notes for the reader, beside the mod itself.
fn note(name: &str) -> bool {
    let lower = name.to_ascii_lowercase();
    matches!(extension(&lower).as_str(), "md" | "pdf" | "url" | "sha256" | "sig" | "pdb" | "html")
        || ["readme", "license", "licence", "notice", "credits", "changelog", "install", "sha256sums", "third"]
            .iter()
            .any(|word| lower.starts_with(word))
}

fn unrelated(folder: &str) -> bool {
    matches!(
        folder.to_ascii_lowercase().as_str(),
        "source" | "src" | "docs" | "doc" | "linux" | "examples" | "sdk" | "tools" | "tests" | ".github" | "__macosx" | ".disabled"
    )
}

struct Entry<'a> {
    index: usize,
    parts: Vec<&'a str>,
}

impl Entry<'_> {
    fn name(&self) -> &str {
        self.parts[self.parts.len() - 1]
    }

    fn marker(&self) -> Option<(usize, Root)> {
        let folders = &self.parts[..self.parts.len() - 1];
        folders.iter().enumerate().find_map(|(at, part)| Some((at, Root::named(part)?)))
    }
}

/// `files` are the names and sizes in the archive. `needs_vise` looks into an
/// .asi file, and is asked only about those the author did not sort.
pub fn plan(files: &[(String, u64)], needs_vise: impl Fn(usize) -> Result<bool>) -> Result<Plan> {
    ensure!(files.len() <= MAX_FILES, "This download has too many files.");
    ensure!(
        files.iter().try_fold(0_u64, |sum, (_, size)| sum.checked_add(*size)).is_some_and(|sum| sum <= MAX_UNPACKED),
        "This download is too large."
    );
    let mut entries = Vec::new();
    for (index, (name, _)) in files.iter().enumerate() {
        if name.ends_with(['/', '\\']) {
            continue;
        }
        let parts: Vec<&str> = name.split(['/', '\\']).collect();
        ensure!(parts.iter().all(|part| safe_name(part)), "Unsafe path in this download: {name}");
        entries.push(Entry { index, parts });
    }
    // A program beside the folders is what the player is meant to start.
    let wrapped = entries.iter().all(|e| e.parts.len() > 1 && e.parts[0] == entries[0].parts[0]);
    ensure!(
        !entries.iter().any(|e| {
            e.parts.len() == 1 + usize::from(wrapped) && matches!(extension(e.name()).as_str(), "exe" | "msi") && !installer(e.name())
        }),
        PROGRAM
    );
    let sorted = entries.iter().any(|entry| {
        entry.marker().is_some_and(|(at, _)| !entry.parts[..at].iter().any(|part| unrelated(part))) && !program(entry.name())
    });
    let mut plan = Plan::default();
    if sorted {
        for entry in &entries {
            match entry.marker() {
                Some((at, root)) if !entry.parts[..at].iter().any(|part| unrelated(part)) => {
                    add(&mut plan, entry, root, at + 1);
                }
                _ => leave_out(&mut plan, entry),
            }
        }
    } else {
        loose(&mut plan, &entries, needs_vise)?;
    }
    ensure!(!plan.files.is_empty(), "This download has no mod files the launcher can install.");
    let mut seen = HashSet::new();
    for file in &plan.files {
        ensure!(
            seen.insert((file.root, file.path.to_lowercase())),
            "This download has files for several builds. Follow the author's instructions."
        );
    }
    Ok(plan)
}

fn leave_out(plan: &mut Plan, entry: &Entry) {
    if is_code(entry.name()) || program(entry.name()) {
        plan.skipped.push(entry.parts.join("/"));
    }
}

fn add(plan: &mut Plan, entry: &Entry, root: Root, from: usize) {
    let below = &entry.parts[from..];
    let name = entry.name();
    if program(name) || runtime_file(name) || proxy(name) || below.iter().any(|part| part.eq_ignore_ascii_case(".disabled")) {
        plan.skipped.push(entry.parts.join("/"));
    } else if below.len() > 1 || !note(name) {
        plan.files.push(File { index: entry.index, root, path: below.join("/") });
    }
}

/// Files without a `mods`, `plugins` or `scripts` folder: the shallowest mod
/// file shows where the mod starts.
fn loose(plan: &mut Plan, entries: &[Entry], needs_vise: impl Fn(usize) -> Result<bool>) -> Result<()> {
    let usable = |entry: &Entry| {
        is_code(entry.name())
            && !runtime_file(entry.name())
            && !proxy(entry.name())
            && !entry.parts[..entry.parts.len() - 1].iter().any(|part| unrelated(part))
    };
    let depth = entries.iter().filter(|e| usable(e)).map(|e| e.parts.len()).min();
    let Some(depth) = depth else { bail!("This download has no mod files the launcher can install.") };
    let mut main: Vec<&Entry> = entries.iter().filter(|e| usable(e) && e.parts.len() == depth).collect();
    let base = &main[0].parts[..depth - 1];
    ensure!(
        main.iter().all(|e| &e.parts[..depth - 1] == base),
        "This download has files for several builds. Follow the author's instructions."
    );
    let inside = |entry: &Entry| entry.parts.len() >= depth && &entry.parts[..depth - 1] == base;
    ensure!(
        !entries.iter().any(|e| {
            inside(e) && e.parts.len() == depth && matches!(extension(e.name()).as_str(), "exe" | "msi") && !installer(e.name())
        }),
        PROGRAM
    );
    let place = |entry: &Entry| -> Result<Root> {
        Ok(match extension(entry.name()).as_str() {
            "luau" => Root::Scripts,
            "asi" if needs_vise(entry.index)? => Root::Plugins,
            _ => Root::Mods,
        })
    };
    // Data belongs beside the file that reads it.
    main.sort_by_key(|e| match extension(e.name()).as_str() {
        "asi" => 0,
        "dll" => 1,
        _ => 2,
    });
    let data = place(main[0])?;
    for entry in entries {
        if inside(entry) && !entry.parts[depth - 1..entry.parts.len() - 1].iter().any(|part| unrelated(part)) {
            let root = if entry.parts.len() == depth && is_code(entry.name()) { place(entry)? } else { data };
            add(plan, entry, root, depth - 1);
        } else {
            leave_out(plan, entry);
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn planned(names: &[&str]) -> Result<(Vec<String>, Vec<String>)> {
        let files: Vec<_> = names.iter().map(|name| (name.to_string(), 1)).collect();
        let plan = plan(&files, |index| Ok(names[index].contains("vise")))?;
        let files = plan.files.iter().map(|f| format!("{:?}/{}", f.root, f.path).to_lowercase()).collect();
        Ok((files, plan.skipped))
    }

    #[test]
    fn folders_of_the_author_decide_and_installers_stay_out() {
        let (files, skipped) = planned(&[
            "Mod-1.0/Install.bat", "Mod-1.0/README.md", "Mod-1.0/bin/plugins/a.asi", "Mod-1.0/bin/plugins/a/data.bin",
            "Mod-1.0/bin/plugins/a/converter.exe", "Mod-1.0/bin/scripts/b.luau", "Mod-1.0/bin/scripts/lib/c.luau",
            "Mod-1.0/source/plugins/a.asi", "Mod-1.0/plugins/.disabled/hello.asi", "Mod-1.0/xinput1_4.dll", "Mod-1.0/mods/SDL3.dll",
        ]).unwrap();
        assert_eq!(files, ["plugins/a.asi", "plugins/a/data.bin", "scripts/b.luau", "scripts/lib/c.luau"]);
        assert_eq!(skipped.len(), 6);
        // The first of these folders counts. The rest is the mod's own order.
        let (files, _) = planned(&["mods/menyooStuff/plugins/Menu.dll"]).unwrap();
        assert_eq!(files, ["mods/menyoostuff/plugins/menu.dll"]);
    }

    #[test]
    fn loose_files_go_where_their_kind_is_loaded() {
        assert_eq!(planned(&["x/a.asi", "x/a.ini", "x/a/b.dat", "x/LICENSE"]).unwrap().0, ["mods/a.asi", "mods/a.ini", "mods/a/b.dat"]);
        assert_eq!(planned(&["vise.asi", "vise.ini"]).unwrap().0, ["plugins/vise.asi", "plugins/vise.ini"]);
        assert_eq!(planned(&["help.luau", "lib/x.luau"]).unwrap().0, ["scripts/help.luau", "scripts/lib/x.luau"]);
        assert_eq!(planned(&["files/hud.dll", "install.cmd"]).unwrap(), (vec!["mods/hud.dll".into()], vec!["install.cmd".into()]));
    }

    #[test]
    fn unclear_or_unsafe_downloads_are_refused() {
        for names in [
            &["../a.dll"][..],
            &["a/../../b.asi"],
            &["C:/a.asi"],
            &["mods/a.dll:x"],
            &["mods/NUL.dll"],
            &["dxgi.dll"],
            &["mods/version.dll"],
            &["python/python.exe", "python/python3.dll"],
            &["Co-op/coop.exe", "Co-op/plugins/a.asi"],
            &["for-CNF/a.dll", "for-VODKA/a.dll"],
            &["cnf/mods/a.dll", "vodka/mods/A.dll"],
            &["readme.txt"],
            &[],
        ] {
            assert!(planned(names).is_err(), "{names:?}");
        }
        let huge = [("mods/a.dll".to_string(), u64::MAX), ("mods/b.dll".to_string(), 1)];
        assert!(plan(&huge, |_| Ok(false)).is_err());
    }
}
