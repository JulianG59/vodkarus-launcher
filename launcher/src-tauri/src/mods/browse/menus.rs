//! Menyoo and Mango Menu, the two mods the rules for all others do not fit.
//!
//! Menyoo's package holds the same menu for several places and a program beside
//! it. Mango Menu has only preview releases, is not in the list of mods, and
//! goes together with its own build of ViceHook. Both are mostly copied in by
//! hand, so the launcher recognizes and updates such copies as well.
use std::{
    fs,
    path::{Path, PathBuf},
};

use anyhow::{Context, Result, ensure};
use serde_json::{Value, json};

use super::{
    Installed, Record, Records, Release, Roots,
    package::{File, Plan, Root, is_code},
};

pub(super) const MENYOO: &str = "MenyooDX12.dll";
const STUFF: &str = "menyooStuff";
const CHAOS: &str = "menyooStuff/plugins/menyoo_chaos_pack.dll";
const MANGO: &str = "MangoMenu.asi";
/// Prepares the vehicle pictures. The menu starts it itself.
const MANGO_PREVIEWS: &str = "MangoMenu/MangoPreviewCache.exe";

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Menu {
    Menyoo,
    Mango,
}

impl Menu {
    const ALL: [Self; 2] = [Self::Menyoo, Self::Mango];

    fn id(self) -> &'static str {
        match self {
            Self::Menyoo => "menyoo-dx12",
            Self::Mango => "mango-menu",
        }
    }

    fn name(self) -> &'static str {
        match self {
            Self::Menyoo => "menyoo-dx12",
            Self::Mango => "Mango Menu",
        }
    }

    fn repo(self) -> &'static str {
        match self {
            Self::Menyoo => "joeplenty/menyoo-dx12",
            Self::Mango => "Lorkydey/MangoMenu",
        }
    }

    fn main(self) -> &'static str {
        match self {
            Self::Menyoo => MENYOO,
            Self::Mango => MANGO,
        }
    }

    pub(super) fn of(repo: &str) -> Option<Self> {
        Self::ALL.into_iter().find(|menu| menu.repo().eq_ignore_ascii_case(repo))
    }

    /// Whether a file that is there already stays. The tables beside a menu
    /// belong to its version, even those that look like settings.
    pub(super) fn keeps(self, roots: &Roots, path: &str) -> bool {
        match self {
            Self::Menyoo => path == "menyooStuff/menyooConfig.ini" || path.starts_with("menyooStuff/scripts/"),
            // Kerosene needs its own build of the loader.
            Self::Mango if path.eq_ignore_ascii_case(super::SHARED) => roots.mods.join("Kerosene.asi").is_file(),
            Self::Mango => path == "MangoMenu/settings.ini",
        }
    }

    /// Tables that players extend. Menyoo's own installer keeps a copy as well.
    pub(super) fn backs_up(self, path: &str) -> bool {
        self == Self::Menyoo && matches!(path, "menyooStuff/names.json" | "menyooStuff/rvas.json")
    }

    /// The version of a copy the launcher did not install, or empty.
    fn version(self, roots: &Roots, main: &Path) -> String {
        match self {
            Self::Menyoo => fs::read_to_string(roots.logical(Root::Mods, "menyooStuff/version.txt"))
                .map(|text| text.trim().to_owned())
                .ok()
                .filter(|text| tag(text.as_bytes()).len() == text.len())
                .unwrap_or_default(),
            Self::Mango => fs::read(main).map(|bytes| mango_version(&bytes)).unwrap_or_default(),
        }
    }

    /// What one of its packages puts where.
    pub(super) fn plan(self, roots: &Roots, names: &[(String, u64)], plan: impl FnOnce() -> Result<Plan>) -> Result<Plan> {
        match self {
            Self::Menyoo => menyoo(roots, names),
            Self::Mango => {
                let mut plan = plan()?;
                let helper = format!("mods/{MANGO_PREVIEWS}");
                if let Some(index) = names.iter().position(|(name, _)| *name == helper) {
                    plan.skipped.retain(|name| *name != helper);
                    plan.files.push(File { index, root: Root::Mods, path: MANGO_PREVIEWS.into() });
                }
                Ok(plan)
            }
        }
    }
}

/// `v1.2.3-beta.4` at the start of `bytes`.
fn tag(bytes: &[u8]) -> &str {
    let ends = |b: &u8| !(b.is_ascii_alphanumeric() || matches!(b, b'.' | b'-'));
    let end = bytes.iter().position(ends).unwrap_or(bytes.len());
    if bytes.len() < 2 || bytes[0] != b'v' || !bytes[1].is_ascii_digit() || end > 40 {
        return "";
    }
    std::str::from_utf8(&bytes[..end]).unwrap_or_default()
}

/// The one beta version it names. It also names versions of Kerosene.
fn mango_version(bytes: &[u8]) -> String {
    let mut found: Vec<&str> = (0..bytes.len())
        .filter(|&at| bytes[at] == b'v' && (at == 0 || !bytes[at - 1].is_ascii_alphanumeric()))
        .map(|at| tag(&bytes[at..]))
        .filter(|tag| tag.contains("-beta."))
        .collect();
    found.sort_unstable();
    found.dedup();
    if let [only] = found[..] { only.to_owned() } else { String::new() }
}

/// Lists menus that were copied in by hand. Nothing is written: the first
/// update records what it puts in place.
pub(super) fn adopt(roots: &Roots, records: &mut Records) -> Result<()> {
    for menu in Menu::ALL {
        if records.mods.values().any(|m| Menu::of(&m.repo) == Some(menu)) {
            continue;
        }
        let Some(main) = roots.existing(Root::Mods, menu.main())? else { continue };
        records.mods.insert(
            menu.id().into(),
            Installed {
                name: menu.name().into(),
                repo: menu.repo().into(),
                tag: menu.version(roots, &main),
                // The shape of its packages' names (`same_choice`).
                asset: match menu {
                    Menu::Menyoo => "Menyoo-DX12-v0-Windows-x64.zip".into(),
                    Menu::Mango => "MangoMenu-0-beta.0-win64.zip".into(),
                },
                files: vec![Record { root: Root::Mods, path: menu.main().into(), sha256: super::hash(fs::File::open(&main)?)? }],
            },
        );
    }
    Ok(())
}

/// Menyoo has one DLL for each name it is loaded under, in three editions.
fn menyoo(roots: &Roots, names: &[(String, u64)]) -> Result<Plan> {
    let below: Vec<&str> = names.iter().map(|(name, _)| name.split_once('/').map_or("", |(_, rest)| rest)).collect();
    let find = |wanted: &str| below.iter().position(|name| *name == wanted);
    let edition = fs::read_to_string(roots.logical(Root::Mods, "menyooStuff/install_mode.txt")).unwrap_or_default();
    let edition = match edition.trim() {
        edition @ ("trainer" | "online") => edition,
        _ => "both",
    };
    let target = roots.logical(Root::Mods, MENYOO);
    let own = |name: &str| find(&format!("bins/{edition}/{name}"));
    let dll = match target.file_name().and_then(|name| name.to_str()) {
        Some("dxgi.dll") => own("dxgi.dll").or_else(|| find("dxgi.dll")),
        // Windows looks for other functions in a version.dll.
        Some("version.dll") => own("version.dll").or_else(|| find("bins/both/version.dll")),
        _ => own(MENYOO).or_else(|| own("dxgi.dll")).or_else(|| find("dxgi.dll")),
    };
    let dll = dll.context("This Menyoo release is packed in a new way. Use its own installer.")?;
    let mut plan = Plan::default();
    plan.files.push(File { index: dll, root: Root::Mods, path: MENYOO.into() });
    for (index, name) in below.iter().enumerate() {
        let inside = name.starts_with("menyooStuff/") && !name.ends_with('/');
        if inside && !super::package::program(name) {
            ensure!(name.split('/').all(super::super::safe_name), "Unsafe path in this download: {name}");
            plan.files.push(File { index, root: Root::Mods, path: (*name).into() });
        } else if index != dll && !name.starts_with("bins/") && (is_code(name) || super::package::program(name)) {
            plan.skipped.push((*name).into());
        }
    }
    // An addon that is only offered. It is updated where it was chosen.
    if let Some(index) = find("addons/menyoo_chaos_pack.dll")
        && find(CHAOS).is_none()
        && roots.existing(Root::Mods, CHAOS)?.is_some()
    {
        plan.skipped.retain(|name| name != "addons/menyoo_chaos_pack.dll");
        plan.files.push(File { index, root: Root::Mods, path: CHAOS.into() });
    }
    Ok(plan)
}

/// Whether `path` belongs into the folder Menyoo is installed in.
pub(super) fn beside_menyoo(path: &str) -> bool {
    path == MENYOO || path.split('/').next() == Some(STUFF)
}

/// Where a file of Menyoo is when `dll` stands beside `vodkarus.exe`.
pub(super) fn in_menyoo(dll: &Path, path: &str) -> PathBuf {
    if path == MENYOO { dll.to_owned() } else { path.split('/').fold(dll.with_file_name(""), |full, part| full.join(part)) }
}

/// The newest release, also one that is not marked as stable.
pub(super) fn newest(bytes: &[u8]) -> Result<Release> {
    let releases: Vec<Release> = serde_json::from_slice(bytes).map_err(|_| anyhow::anyhow!("Invalid release metadata."))?;
    releases.into_iter().find(|release| !release.draft).context("No public release found.")
}

pub(super) fn is_mango(repo: &str) -> bool {
    Menu::of(repo) == Some(Menu::Mango)
}

/// Adds Mango Menu to the list of mods, in the form of the other entries. If
/// GitHub does not answer, the version from last time stays.
pub(super) fn list_mango(list: Vec<u8>, saved: Option<&[u8]>, release: impl FnOnce(&str) -> Result<Release>) -> Vec<u8> {
    let repo = Menu::Mango.repo();
    let at = |list: &Value| {
        let same = |entry: &Value| entry["repo"].as_str().is_some_and(|other| other.eq_ignore_ascii_case(repo));
        list["mods"].as_array()?.iter().position(same)
    };
    let release = match release(repo) {
        Ok(release) => json!({ "tag": release.tag_name, "at": release.published_at.unwrap_or_default() }),
        Err(_) => saved
            .and_then(|saved| serde_json::from_slice::<Value>(saved).ok())
            .and_then(|old| Some(old["mods"][at(&old)?]["gh"]["release"].clone()))
            .unwrap_or_default(),
    };
    let Ok(mut whole) = serde_json::from_slice::<Value>(&list) else { return list };
    let listed = at(&whole);
    let Some(mods) = whole["mods"].as_array_mut() else { return list };
    let listed = listed.unwrap_or_else(|| {
        mods.push(json!({
            "name": Menu::Mango.name(),
            "repo": repo,
            "category": "menus",
            "gh": {
                "description": "A menu for offline story mode: vehicles, weapons, outfits and 3D previews. F11 opens it.",
                "avatar": "https://avatars.githubusercontent.com/u/57268822?v=4",
                "image": "https://raw.githubusercontent.com/Lorkydey/MangoMenu/main/resources/banner.png",
            },
        }));
        mods.len() - 1
    });
    // The name it is recorded under when it was copied in by hand.
    mods[listed]["id"] = Menu::Mango.id().into();
    if !release.is_null() && (mods[listed]["gh"].is_object() || mods[listed]["gh"].is_null()) {
        mods[listed]["gh"]["release"] = release;
    }
    serde_json::to_vec(&whole).unwrap_or(list)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn versions_are_read_from_copies_made_by_hand() {
        assert_eq!(mango_version(b"..\0v0.11.1-alpha\0v1.1.0-beta.24\0rev1.0-beta.9 v1.1.0-beta.24\0"), "v1.1.0-beta.24");
        assert_eq!(mango_version(b"v1.1.0-beta.24 v1.1.0-beta.25"), "");
        assert_eq!((tag(b"v4.3.2"), tag(b"v"), tag(b"version"), tag(b"v1/../x")), ("v4.3.2", "", "", "v1"));
    }

    #[test]
    fn mango_is_listed_with_its_newest_preview() {
        let release = |tag: &str| Release {
            tag_name: tag.into(), published_at: None, draft: false, prerelease: true, assets: Vec::new(),
        };
        let tag = |list: &[u8]| {
            let list: Value = serde_json::from_slice(list).unwrap();
            let mango: Vec<_> = list["mods"].as_array().unwrap().iter().filter(|m| m["id"] == "mango-menu").collect();
            assert_eq!(mango.len(), 1);
            mango[0]["gh"]["release"]["tag"].as_str().unwrap_or("-").to_owned()
        };
        let empty = br#"{"mods":[]}"#.to_vec();
        let first = list_mango(empty.clone(), None, |_| Ok(release("v2-beta.1")));
        assert_eq!(tag(&first), "v2-beta.1");
        assert_eq!(super::super::catalogue::parse(&first).unwrap()[0].tag, "v2-beta.1");
        // GitHub does not answer.
        assert_eq!(tag(&list_mango(empty.clone(), Some(&first), |_| anyhow::bail!("offline"))), "v2-beta.1");
        assert_eq!(tag(&list_mango(empty, None, |_| anyhow::bail!("offline"))), "-");
        // The site lists it too, under another name.
        let theirs = br#"{"mods":[{"id":"mango","repo":"lorkydey/mangomenu","name":"M","category":"menus","gh":null}]}"#.to_vec();
        assert_eq!(tag(&list_mango(theirs, None, |_| Ok(release("v2-beta.2")))), "v2-beta.2");
        assert_eq!(list_mango(b"no list".to_vec(), None, |_| Ok(release("v1"))), b"no list");

        let releases = br#"[{"tag_name":"v9","draft":true,"prerelease":false,"assets":[]},{"tag_name":"v8-beta.1","draft":false,"prerelease":true,"assets":[]}]"#;
        assert_eq!(newest(releases).unwrap().tag_name, "v8-beta.1");
    }
}
