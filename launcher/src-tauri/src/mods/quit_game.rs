//! Quit Game in the title's pause menu, an optional download.
//!
//! It is NativeQuit by 0xAuro, an add-on for the VISE mod loader by letilav0.
//! Neither is part of this package. The launcher fetches both from their own
//! GitHub releases, and only when the player turns the setting on.
use std::io::{Cursor, Write};
use std::time::Duration;

use super::*;

const PLUGIN: &str = "NativeQuit.asi";
const PLUGIN_INI: &str = "NativeQuit.ini";
/// Says that this launcher put VISE here, so it may also turn it off.
const MARK: &str = ".vodka-quit-game";

pub(super) struct Package {
    name: &'static str,
    url: &'static str,
    /// GitHub serves release files from here, under the number of the repository.
    files: &'static str,
    sha256: &'static str,
    limit: u64,
}

pub(super) const VISE: Package = Package {
    name: "VISE",
    url: "https://github.com/letilav0/VISE/releases/download/v0.9.10/VISE-Runner-Bundle-0.9.10-windows-x64.zip",
    files: "https://release-assets.githubusercontent.com/github-production-release-asset/1482758370/",
    sha256: "41347f3544e188437c1a8f82ca8f8cfaa033301bb4f0f22086ae75ad530d2468",
    limit: 32 * 1024 * 1024,
};
pub(super) const NATIVE_QUIT: Package = Package {
    name: "NativeQuit",
    url: "https://github.com/0xAuro/NativeQuit/releases/download/v0.4.4/NativeQuit-v0.4.4.zip",
    files: "https://release-assets.githubusercontent.com/github-production-release-asset/1501746101/",
    sha256: "f8de2d3c4414848d439714a1dd3de87df1d97ba53490a144bfcb8160ad0cb75e",
    limit: 4 * 1024 * 1024,
};

/// VISE without its trainer, script engine and other add-ons.
const VISE_ROOT: &str = "VISE-Runner-Bundle-0.9.10-windows-x64";
const VISE_FILES: [&str; 4] = [
    "profiles/1.0.2.1.json",
    "profiles/natives.1.0.2.1.json",
    "licenses/VISE.txt",
    "vise_core.dll",
];

/// `safe` keeps VISE out of the title's presentation, so frame generation goes
/// on working. NativeQuit then saves and quits without a panel of its own.
const VISE_INI: &str = "[vise]\r
tick_hz = 60\r
game_tick = frame\r
log_level = info\r
enable_luau_watch = false\r
update_reminder = false\r
frame_gen_compat = safe\r
";

#[derive(Debug, Serialize, PartialEq)]
#[serde(rename_all = "camelCase")]
pub struct QuitGame {
    /// NativeQuit is there, on or off.
    pub installed: bool,
    pub enabled: bool,
    /// The player's own VISE, whose settings are theirs.
    pub own_vise: bool,
}

pub(super) fn status(vise: Option<&Vise>) -> Option<QuitGame> {
    if !cfg!(windows) {
        return None;
    }
    let plugin = vise.and_then(|v| v.plugins.iter().find(|p| p.name.eq_ignore_ascii_case(PLUGIN)));
    Some(QuitGame {
        installed: plugin.is_some(),
        enabled: vise.is_some_and(|v| v.enabled) && plugin.is_some_and(|p| p.enabled),
        own_vise: vise.is_some_and(|v| !v.dir.join(MARK).exists()),
    })
}

pub fn set(config: &Config, enabled: bool) -> Result<()> {
    ensure!(cfg!(windows), "Quit Game is available on Windows only");
    if enabled {
        turn_on(config, fetch)
    } else {
        turn_off(config)
    }
}

fn installed(config: &Config) -> Result<Vise> {
    vise(config, &mut Vec::new())?.context("VISE is not installed")
}

fn plugin(vise: &Vise) -> Option<&ViseItem> {
    vise.plugins.iter().find(|p| p.name.eq_ignore_ascii_case(PLUGIN))
}

pub(super) fn turn_off(config: &Config) -> Result<()> {
    let vise = installed(config)?;
    if let Some(item) = plugin(&vise).filter(|p| p.enabled) {
        set_vise_item_enabled(config, "plugin", &item.name, false)?;
    }
    // Leave VISE on for anything else that uses it.
    let used = vise
        .plugins
        .iter()
        .chain(&vise.scripts)
        .chain(vise.packages.iter().flat_map(|packages| &packages.items))
        .any(|p| p.enabled && !p.name.eq_ignore_ascii_case(PLUGIN));
    if vise.enabled && !used && vise.dir.join(MARK).exists() {
        set_vise_enabled(config, false)?;
    }
    Ok(())
}

pub(super) fn turn_on(config: &Config, fetch: impl Fn(&Package) -> Result<Vec<u8>>) -> Result<()> {
    let dir = runner(config)?;
    let had_vise = vise_root(config)?.is_some();
    if !had_vise {
        check_free(dir)?;
    }
    let had_plugin = had_vise && plugin(&installed(config)?).is_some();
    // Have everything before the first change.
    let bundle = if had_vise { None } else { Some(fetch(&VISE)?) };
    let quit = if had_plugin { None } else { Some(fetch(&NATIVE_QUIT)?) };

    if let Some(bundle) = bundle {
        unpack_vise(dir, bundle)?;
    }
    if let Some(quit) = quit {
        let mut zip = zip::ZipArchive::new(Cursor::new(quit))?;
        let ini = String::from_utf8(entry(&mut zip, PLUGIN_INI)?)?;
        let asi = entry(&mut zip, PLUGIN)?;
        let folder = vise_config(dir)?.plugins;
        create_dir(&folder)?;
        if metadata(&folder.join(PLUGIN_INI))?.is_none() {
            // The launcher installs one checked version. It needs no other notice.
            let ini = ini.replace("check_updates = true", "check_updates = false");
            write(&folder.join(PLUGIN_INI), ini.as_bytes())?;
        }
        write(&folder.join(PLUGIN), &asi)?;
    }
    let vise = installed(config)?;
    if let Some(item) = plugin(&vise).filter(|p| !p.enabled) {
        set_vise_item_enabled(config, "plugin", &item.name, true)?;
    }
    if !vise.enabled {
        set_vise_enabled(config, true)?;
    }
    Ok(())
}

fn check_free(dir: &Path) -> Result<()> {
    if !dir.join(MARK).exists() {
        for name in [PROXY, PROXY_OFF, PROXY_DISABLED] {
            ensure!(
                metadata(&dir.join(name))?.is_none(),
                "Another mod loader already uses xinput1_4.dll. Remove it first."
            );
        }
    }
    Ok(())
}

fn unpack_vise(dir: &Path, bundle: Vec<u8>) -> Result<()> {
    let mut zip = zip::ZipArchive::new(Cursor::new(bundle))?;
    let mut read = |name: &str| entry(&mut zip, &format!("{VISE_ROOT}/{name}"));
    let files = VISE_FILES
        .iter()
        .map(|name| Ok((*name, read(name)?)))
        .collect::<Result<Vec<_>>>()?;
    let loader = read(PROXY)?;
    write(&dir.join(MARK), b"VISE was installed by Vodkarus for Quit Game.\r\n")?;
    if metadata(&dir.join("vise.ini"))?.is_none() {
        write(&dir.join("vise.ini"), VISE_INI.as_bytes())?;
    }
    // The title loads VISE through this file, so it stays parked until the end.
    write(&dir.join(PROXY_OFF), &loader)?;
    for (name, bytes) in files {
        let path = name.split('/').fold(dir.to_owned(), |path, part| path.join(part));
        create_dir(path.parent().context("Missing parent folder")?)?;
        write(&path, &bytes)?;
    }
    Ok(())
}

const LUAU: &str = "vise-luau.asi";

/// What a mod for VISE still needs here. Never touches a VISE of the player's own.
pub(super) fn vise_missing(config: &Config, scripts: bool) -> Result<bool> {
    let Some(vise) = vise(config, &mut Vec::new())? else { return Ok(true) };
    let luau = vise.plugins.iter().any(|p| p.name.eq_ignore_ascii_case(LUAU));
    Ok(scripts && !luau && vise.dir.join(MARK).exists())
}

/// For mods from the browser that run on VISE.
pub(super) fn add_vise(config: &Config, scripts: bool) -> Result<()> {
    if vise_missing(config, scripts)? {
        add_vise_from(config, scripts, fetch)?;
    }
    // Quit Game may have turned it off again.
    let vise = installed(config)?;
    if !vise.enabled && vise.dir.join(MARK).exists() {
        set_vise_enabled(config, true)?;
    }
    Ok(())
}

fn add_vise_from(config: &Config, scripts: bool, fetch: impl Fn(&Package) -> Result<Vec<u8>>) -> Result<()> {
    let dir = runner(config)?;
    let had_vise = vise_root(config)?.is_some();
    if !had_vise {
        check_free(dir)?;
    }
    let bundle = fetch(&VISE)?;
    let luau = if scripts {
        let mut zip = zip::ZipArchive::new(Cursor::new(&bundle[..]))?;
        Some(entry(&mut zip, &format!("{VISE_ROOT}/plugins/{LUAU}"))?)
    } else {
        None
    };
    if !had_vise {
        unpack_vise(dir, bundle)?;
        set_vise_enabled(config, true)?;
    }
    if let Some(luau) = luau {
        let folder = vise_config(dir)?.plugins;
        create_dir(&folder)?;
        write(&folder.join(LUAU), &luau)?;
    }
    Ok(())
}

fn entry(zip: &mut zip::ZipArchive<impl Read + io::Seek>, name: &str) -> Result<Vec<u8>> {
    const LIMIT: u64 = 16 * 1024 * 1024;
    let file = zip.by_name(name).with_context(|| format!("The download is missing {name}"))?;
    let mut bytes = Vec::new();
    file.take(LIMIT + 1).read_to_end(&mut bytes)?;
    ensure!(!bytes.is_empty() && bytes.len() as u64 <= LIMIT, "Unexpected size of {name}");
    Ok(bytes)
}

/// Never leaves half a file behind.
fn write(path: &Path, bytes: &[u8]) -> Result<()> {
    if let Some(meta) = metadata(path)? {
        ensure!(meta.is_file(), "{} is not a file", path.display());
    }
    let mut file = tempfile::NamedTempFile::new_in(path.parent().context("Missing parent folder")?)?;
    file.write_all(bytes)?;
    file.as_file().sync_all()?;
    file.persist(path).with_context(|| format!("Writing {}. Close the game and try again.", path.display()))?;
    Ok(())
}

fn fetch(package: &Package) -> Result<Vec<u8>> {
    let (url, files) = (package.url, package.files);
    let client = reqwest::blocking::Client::builder()
        .https_only(true)
        .redirect(reqwest::redirect::Policy::custom(move |attempt| {
            if matches!(attempt.previous(), [original] if original.as_str() == url)
                && attempt.url().as_str().starts_with(files)
            {
                attempt.follow()
            } else {
                attempt.error("Unexpected redirect")
            }
        }))
        .connect_timeout(Duration::from_secs(10))
        .timeout(Duration::from_secs(300))
        .user_agent(format!("Vodkarus-Launcher/{}", crate::updater::CURRENT_VERSION))
        .build()?;
    let load = || -> Result<Vec<u8>> {
        let response = client.get(url).send()?.error_for_status()?;
        let mut bytes = Vec::new();
        response.take(package.limit + 1).read_to_end(&mut bytes)?;
        Ok(bytes)
    };
    let bytes = load().with_context(|| format!("Downloading {}", package.name))?;
    verify(package, &bytes)?;
    Ok(bytes)
}

fn verify(package: &Package, bytes: &[u8]) -> Result<()> {
    ensure!(
        bytes.len() as u64 <= package.limit
            && format!("{:x}", Sha256::digest(bytes)) == package.sha256,
        "The {} download is not the expected file. Nothing was changed.",
        package.name
    );
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    const PROXY_BYTES: &[u8] = b"MZ...vise_core_bootstrap\0";

    struct Setup {
        _temp: tempfile::TempDir,
        root: PathBuf,
        config: Config,
    }

    fn setup() -> Setup {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().join("runner");
        fs::create_dir(&root).unwrap();
        let mut config = Config::default();
        config.paths.larp_exe = root.join("vodkarus.exe");
        fs::write(&config.paths.larp_exe, []).unwrap();
        Setup { _temp: temp, root, config }
    }

    fn loader() -> Vec<u8> {
        let mut bytes = PROXY_BYTES.to_vec();
        bytes.extend("VISE_XINPUT_NO_BOOTSTRAP\0".encode_utf16().flat_map(u16::to_le_bytes));
        bytes
    }

    fn archive(files: &[(String, Vec<u8>)]) -> Vec<u8> {
        let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
        for (name, bytes) in files {
            zip.start_file(name, zip::write::SimpleFileOptions::default()).unwrap();
            zip.write_all(bytes).unwrap();
        }
        zip.finish().unwrap().into_inner()
    }

    /// Both downloads, with more in them than the launcher takes.
    fn downloads(package: &Package) -> Result<Vec<u8>> {
        Ok(if package.name == "VISE" {
            let mut files: Vec<_> = VISE_FILES
                .iter()
                .chain(&["plugins/vise-menu.asi", "Install-VISE.cmd", "ViceHook.dll"])
                .map(|name| (format!("{VISE_ROOT}/{name}"), name.as_bytes().to_vec()))
                .collect();
            files.push((format!("{VISE_ROOT}/{PROXY}"), loader()));
            archive(&files)
        } else {
            archive(&[
                (PLUGIN.into(), b"plugin".to_vec()),
                (PLUGIN_INI.into(), b"check_updates = true\nsave_before_quit = true\n".to_vec()),
            ])
        })
    }

    fn never(package: &Package) -> Result<Vec<u8>> {
        panic!("downloaded {} again", package.name)
    }

    fn state(config: &Config) -> QuitGame {
        status(vise(config, &mut Vec::new()).unwrap().as_ref()).unwrap()
    }

    #[test]
    #[cfg(windows)]
    fn turning_it_on_installs_only_what_quit_game_needs() {
        let s = setup();
        assert_eq!(state(&s.config), QuitGame { installed: false, enabled: false, own_vise: false });
        turn_on(&s.config, downloads).unwrap();
        assert_eq!(state(&s.config), QuitGame { installed: true, enabled: true, own_vise: false });
        for name in ["vise-menu.asi", "vise-luau.asi"] {
            assert!(!s.root.join("plugins").join(name).exists());
        }
        assert!(!s.root.join("Install-VISE.cmd").exists() && !s.root.join("ViceHook.dll").exists());
        assert!(fs::read_to_string(s.root.join("vise.ini")).unwrap().contains("frame_gen_compat = safe"));
        let ini = fs::read_to_string(s.root.join("plugins").join(PLUGIN_INI)).unwrap();
        assert_eq!(ini, "check_updates = false\nsave_before_quit = true\n");

        turn_off(&s.config).unwrap();
        assert_eq!(state(&s.config), QuitGame { installed: true, enabled: false, own_vise: false });
        assert!(s.root.join(PROXY_OFF).exists() && !s.root.join(PROXY).exists(), "the game no longer loads VISE");
        fs::write(s.root.join("plugins").join(PLUGIN_INI), "skip_confirmation = true").unwrap();
        turn_on(&s.config, never).unwrap();
        assert!(state(&s.config).enabled);
        assert_eq!(fs::read_to_string(s.root.join("plugins").join(PLUGIN_INI)).unwrap(), "skip_confirmation = true");
    }

    #[test]
    #[cfg(windows)]
    fn a_players_own_vise_keeps_its_settings_and_other_plugins() {
        let s = setup();
        fs::write(s.root.join("vise_core.dll"), b"theirs").unwrap();
        fs::write(s.root.join(PROXY), loader()).unwrap();
        fs::write(s.root.join("vise.ini"), "[vise]\nplugins_dir = addons\n").unwrap();
        fs::create_dir(s.root.join("addons")).unwrap();
        fs::write(s.root.join("addons/trainer.asi"), b"trainer").unwrap();
        turn_on(&s.config, |package| {
            assert_eq!(package.name, "NativeQuit");
            downloads(package)
        })
        .unwrap();
        assert_eq!(state(&s.config), QuitGame { installed: true, enabled: true, own_vise: true });
        assert_eq!(fs::read(s.root.join("vise_core.dll")).unwrap(), b"theirs");
        assert!(s.root.join("addons").join(PLUGIN).exists());
        turn_off(&s.config).unwrap();
        assert!(!state(&s.config).enabled);
        assert!(s.root.join(PROXY).exists() && s.root.join("addons/trainer.asi").exists());
    }

    #[test]
    #[cfg(windows)]
    fn vise_stays_on_while_another_plugin_uses_it() {
        let s = setup();
        turn_on(&s.config, downloads).unwrap();
        fs::write(s.root.join("plugins/other.asi"), b"other").unwrap();
        turn_off(&s.config).unwrap();
        assert!(s.root.join(PROXY).exists());
    }

    #[test]
    fn a_failed_download_or_another_loader_changes_nothing() {
        let s = setup();
        let files = |root: &Path| fs::read_dir(root).unwrap().count();
        let failed = turn_on(&s.config, |package| match package.name {
            "VISE" => downloads(package),
            _ => bail!("offline"),
        });
        assert!(failed.unwrap_err().to_string().contains("offline"));
        assert_eq!(files(&s.root), 1);
        fs::write(s.root.join(PROXY), b"MZ another loader").unwrap();
        let error = turn_on(&s.config, never).unwrap_err().to_string();
        assert_eq!(error, "Another mod loader already uses xinput1_4.dll. Remove it first.");
        assert_eq!(files(&s.root), 2);
    }

    #[test]
    #[cfg(windows)]
    fn an_interrupted_install_can_be_repeated() {
        let s = setup();
        write(&s.root.join(MARK), b"x").unwrap();
        write(&s.root.join(PROXY_OFF), &loader()).unwrap();
        turn_on(&s.config, downloads).unwrap();
        assert!(state(&s.config).enabled);
    }

    #[test]
    fn only_the_checked_files_are_accepted() {
        for package in [&VISE, &NATIVE_QUIT] {
            assert!(verify(package, b"something else").is_err());
            assert!(package.url.starts_with("https://github.com/"));
            assert!(package.files.ends_with('/'));
        }
    }

    /// `QUIT_GAME_PACKAGES`: a folder with both published archives.
    #[test]
    #[ignore = "needs the published archives"]
    fn the_published_packages_install() {
        let folder = PathBuf::from(std::env::var_os("QUIT_GAME_PACKAGES").unwrap());
        let s = setup();
        turn_on(&s.config, |package| {
            let bytes = fs::read(folder.join(package.url.rsplit('/').next().unwrap()))?;
            verify(package, &bytes)?;
            Ok(bytes)
        })
        .unwrap();
        assert_eq!(state(&s.config), QuitGame { installed: true, enabled: true, own_vise: false });
        let ini = fs::read_to_string(s.root.join("plugins").join(PLUGIN_INI)).unwrap();
        assert!(ini.contains("check_updates = false") && ini.contains("save_before_quit = true"));
        turn_off(&s.config).unwrap();
        assert!(!state(&s.config).enabled);
    }

    #[test]
    #[ignore = "downloads from GitHub"]
    fn the_published_packages_download() {
        for package in [&VISE, &NATIVE_QUIT] {
            fetch(package).unwrap();
        }
    }
}
