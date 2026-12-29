//! Tequila as a build to play with (builds.rs), only where it is installed
//! already. It belongs to the same family as Vodkarus and takes `LARP_*`
//! switches, but its folder is only ever read: its engine starts in place, with
//! the shaders it has prepared there.
//!
//! `tequila.exe` makes and starts the native version, if that is chosen, and
//! stays until the game has ended. Its own `mods` folder and its own VISE count as
//! well: the host leaves to Tequila what is there already.
use std::{
    fs,
    path::{Path, PathBuf},
    process::{Command, Stdio},
};

use anyhow::{Context, Result};
use serde::Deserialize;

use crate::{
    builds::{self, Found},
    config::{Config, GAME_EXE},
    save_import::{self, TITLE},
};

pub(crate) const ENGINE: &str = "tequila.exe";

pub(crate) struct Home {
    /// What this launcher keeps for it.
    own: PathBuf,
    /// Tequila's folder.
    root: PathBuf,
}

/// `tequila.json`: what was chosen where Tequila was installed.
#[derive(Deserialize)]
#[serde(default, rename_all = "PascalCase")]
struct Chosen {
    tag: String,
    series_s: Option<bool>,
    native: Option<bool>,
    resolution: String,
    skip_intro: bool,
    vsync: bool,
    perf_overlay: bool,
    trophies: bool,
    weather_fix: bool,
}

impl Default for Chosen {
    fn default() -> Self {
        Self {
            tag: String::new(),
            series_s: None,
            native: None,
            resolution: "default".into(),
            skip_intro: true,
            vsync: false,
            perf_overlay: false,
            trophies: true,
            weather_fix: true,
        }
    }
}

/// The last `key = value` line of a settings file.
fn value<'a>(ini: &'a str, key: &str) -> &'a str {
    let lines = ini.lines().filter_map(|line| line.split_once('='));
    lines.filter(|(name, _)| name.trim() == key).last().map_or("", |(_, value)| value.trim())
}

fn ultrawide(resolution: &str) -> bool {
    let size = resolution.split_once('x').and_then(|(w, h)| Some((w.parse::<u32>().ok()?, h.parse::<u32>().ok()?)));
    size.is_some_and(|(width, height)| height > 0 && width > height * 2)
}

impl Home {
    pub(crate) fn new() -> Result<Self> {
        let local = std::env::var_os("LOCALAPPDATA").context("Finding the local app data folder")?;
        Ok(Self { own: builds::home("tequila")?, root: Path::new(&local).join("tequila-n") })
    }

    fn installed(&self) -> bool {
        self.root.join(ENGINE).is_file()
    }

    fn chosen(&self) -> Chosen {
        let file = fs::read(self.root.join("tequila.json")).unwrap_or_default();
        serde_json::from_slice(&file).unwrap_or_default()
    }

    pub(crate) fn found(&self) -> Found {
        Found {
            installed: self.installed(),
            external: true,
            version: self.chosen().tag.trim_start_matches('v').into(),
            download_size: 0,
        }
    }

    /// Its own graphics and menu settings, once. Later changes stay apart, and
    /// so do the saves made without this launcher.
    fn keep_settings(&self, data: &Path) -> Result<()> {
        for name in ["settings.ini", "menu_style.ini"] {
            let (theirs, own) = (self.root.join("data").join(TITLE).join(name), data.join(TITLE).join(name));
            if !own.exists() && theirs.is_file() {
                fs::copy(&theirs, &own).with_context(|| format!("Copying {}", theirs.display()))?;
            }
        }
        Ok(())
    }

    pub(crate) fn command(&self, config: &Config) -> Result<Command> {
        anyhow::ensure!(self.installed(), "Tequila is not installed in {}", self.root.display());
        let data = self.own.join("data");
        #[cfg(windows)]
        save_import::before_native(&config.paths.data_dir).context("Backing up your saves")?;
        builds::link_saves(
            &data.join(TITLE).join("saves"),
            &config.paths.data_dir.join(TITLE).join("saves"),
        )?;
        self.keep_settings(&data)?;
        let chosen = self.chosen();
        let settings = fs::read_to_string(data.join(TITLE).join("settings.ini")).unwrap_or_default();
        let series_s = chosen.series_s.unwrap_or(config.launch.console == "series-s");
        let there = |name: &str| Some(self.root.join(name)).filter(|path| path.exists());

        let mut game = crate::platform::command(self.root.join(ENGINE));
        for (key, _) in std::env::vars_os() {
            let name = key.to_string_lossy().to_ascii_uppercase();
            if name.starts_with("LARP_") || name.starts_with("TEQUILA_") {
                game.env_remove(key);
            }
        }
        game.current_dir(&self.root)
            .arg("run")
            .arg(config.paths.game_dir.join(GAME_EXE))
            .args(["--execute", "--console", if series_s { "series-s" } else { "series-x" }, "--"])
            .args(chosen.skip_intro.then_some("-skipToIIS"))
            .env("LARP_GAME_DIR", &config.paths.game_dir)
            .env("LARP_DATA_DIR", &data)
            .env("LARP_CACHE_DIR", self.root.join("cache"))
            // As its launchers start it.
            .env("LARP_RT", "hardware")
            .env("LARP_MIP_BIAS", "stable")
            .env("LARP_SUBRENDER_WORKERS", "auto")
            .env("LARP_LAZY_PIPELINES", "0")
            .env("LARP_DS_SPEAKER", "0")
            .env("LARP_PERF_OVERLAY", if chosen.perf_overlay { "1" } else { "0" })
            .env("LARP_WEATHER_FIX", if chosen.weather_fix { "1" } else { "0" })
            .env("LARP_LOG", "info")
            .env("NO_COLOR", "1")
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped());
        for (name, folder) in [
            ("LARP_DLSS_PATH", "dlss"),
            ("LARP_FSR_PATH", "fsr"),
            ("LARP_XESS_PATH", "xess"),
            ("LARP_DLSS_INT8_DIR", "dlss-int8"),
            ("LARP_SHADER_REPLACE", "shader-replace"),
            ("LARP_MNK_BINDINGS", "bindings.ini"),
        ] {
            if let Some(path) = there(folder) {
                game.env(name, path);
            }
        }
        // XeSS frame generation and Streamline's cannot run together.
        let xess = Some(value(&settings, "frame_generation"))
            .filter(|_| value(&settings, "frame_generator") == "xess")
            .and_then(|times| ["2x", "3x", "4x"].contains(&times).then(|| &times[..1]));
        if there("streamline/sl.interposer.dll").is_some() {
            game.env("LARP_STREAMLINE_DIR", self.root.join("streamline"));
            if let Some(unlocker) = there("mfg/MFGUnlocker.dll").filter(|_| xess.is_none()) {
                game.env("LARP_MFG_UNLOCKER", unlocker);
            }
        }
        if let Some(times) = xess {
            game.env("LARP_XESS_FG", times);
        }
        // Not chosen: what its own menu says.
        if let Some(native) = chosen.native {
            game.env("LARP_ENGINE", if native { "native" } else { "classic" });
        }
        if chosen.resolution != "default" {
            game.env("LARP_RESOLUTION", &chosen.resolution);
        }
        for (name, on) in [
            ("LARP_ULTRAWIDE", ultrawide(&chosen.resolution)),
            ("LARP_VSYNC", chosen.vsync),
            ("LARP_ACHIEVEMENTS", chosen.trophies),
        ] {
            if on {
                game.env(name, "1");
            }
        }
        // The same saves need the same add-ons.
        if let Some(owned) = crate::process::owned(&config.launch) {
            game.env("LARP_OWNED", owned);
        }
        self.share_mods(&mut game, config)?;
        Ok(game)
    }

    /// Tequila takes one more mods folder. It holds only the DLL that loads
    /// what is in the Vodkarus folder: the mods, VISE and Menyoo.
    fn share_mods(&self, game: &mut Command, config: &Config) -> Result<()> {
        let folder = self.own.join("host");
        fs::create_dir_all(&folder)?;
        let root = config.paths.larp_exe.parent().context("Missing Vodkarus folder")?;
        if builds::share_mods(game, &self.own, &folder, "VODKARUS_EXTRA_MODS", config)?.is_none() {
            game.env("LARP_MODS_DIR", root.join("mods"));
            return Ok(());
        }
        // Tequila has a trainer of its own.
        game.env("LARP_MODS_DIR", folder).env("VODKARUS_ATTACH", "1").env("VODKARUS_TRAINER", "0");
        Ok(())
    }
}

#[cfg(all(test, windows))]
mod tests {
    use super::*;
    use crate::builds::tests::{config, env};

    fn write(path: &Path, text: &str) {
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }

    fn fixture() -> (tempfile::TempDir, Home, Config) {
        let temp = tempfile::tempdir().unwrap();
        let home = Home { own: temp.path().join("own"), root: temp.path().join("tequila-n") };
        write(&home.root.join(ENGINE), "engine");
        let config = config(temp.path());
        (temp, home, config)
    }

    fn args(game: &Command) -> Vec<String> {
        game.get_args().skip(2).map(|arg| arg.to_string_lossy().into_owned()).collect()
    }

    #[test]
    fn an_installation_starts_in_place_with_its_own_shaders() {
        let (_temp, home, mut config) = fixture();
        write(&home.root.join("streamline/sl.interposer.dll"), "");
        write(&home.root.join("mfg/MFGUnlocker.dll"), "");
        write(
            &home.root.join("tequila.json"),
            r#"{"Tag":"v0.8.1","Channel":"stable","SeriesS":false,"Native":true,"Resolution":"2560x1440","SkipIntro":true,"Vsync":false,"PerfOverlay":false,"Trophies":true,"WeatherFix":true}"#,
        );
        config.launch.console = "series-s".into();
        config.launch.ultimate_edition = true;
        let found = home.found();
        assert!(found.installed && found.external);
        assert_eq!((found.version.as_str(), found.download_size), ("0.8.1", 0));

        let game = home.command(&config).unwrap();
        assert_eq!(game.get_program(), home.root.join(ENGINE));
        assert_eq!(game.get_current_dir().unwrap(), home.root);
        assert_eq!(args(&game), ["--execute", "--console", "series-x", "--", "-skipToIIS"]);
        for (name, path) in [
            ("LARP_CACHE_DIR", home.root.join("cache")),
            ("LARP_DATA_DIR", home.own.join("data")),
            ("LARP_MFG_UNLOCKER", home.root.join("mfg/MFGUnlocker.dll")),
        ] {
            assert_eq!(PathBuf::from(env(&game, name).unwrap()), path);
        }
        for (name, value) in [("LARP_ENGINE", "native"), ("LARP_RESOLUTION", "2560x1440"), ("LARP_ACHIEVEMENTS", "1"), ("LARP_OWNED", "9PN4LLBR8RCH")] {
            assert_eq!(env(&game, name).unwrap(), value);
        }
        for name in ["LARP_ULTRAWIDE", "LARP_VSYNC", "LARP_XESS_FG", "LARP_DLSS_PATH"] {
            assert_eq!(env(&game, name), None, "{name}");
        }
    }

    #[test]
    fn an_installation_of_its_own_launcher_has_no_choices_to_read() {
        let (_temp, home, mut config) = fixture();
        config.launch.console = "series-s".into();
        assert!(home.found().installed && home.found().version.is_empty());
        let game = home.command(&config).unwrap();
        assert_eq!(args(&game)[2], "series-s");
        assert_eq!((env(&game, "LARP_ENGINE"), env(&game, "LARP_RESOLUTION")), (None, None));
        fs::remove_file(home.root.join(ENGINE)).unwrap();
        assert!(!home.found().installed && home.command(&config).is_err());
    }

    #[test]
    fn saves_are_shared_and_its_own_folder_stays_as_it_is() {
        let (_temp, home, config) = fixture();
        let theirs = home.root.join("data").join(TITLE);
        write(&theirs.join("settings.ini"), "frame_generator = xess\r\nframe_generation = 3x\r\n");
        write(&theirs.join("saves/slot"), "theirs");
        let shared = config.paths.data_dir.join(TITLE).join("saves");
        write(&shared.join("slot"), "shared");

        let game = home.command(&config).unwrap();
        assert_eq!(env(&game, "LARP_XESS_FG").unwrap(), "3");
        let own = home.own.join("data").join(TITLE);
        assert_eq!(fs::read_to_string(own.join("saves/slot")).unwrap(), "shared");
        fs::write(own.join("saves/new"), "").unwrap();
        assert!(shared.join("new").exists());
        assert_eq!(fs::read_to_string(theirs.join("saves/slot")).unwrap(), "theirs");
        assert_eq!(fs::read_dir(theirs.join("saves")).unwrap().count(), 1);

        // The settings are copied once.
        fs::write(own.join("settings.ini"), "changed").unwrap();
        home.command(&config).unwrap();
        assert_eq!(fs::read_to_string(own.join("settings.ini")).unwrap(), "changed");
    }

    #[test]
    fn the_saves_are_backed_up_before_they_are_played_with() {
        let (_temp, home, config) = fixture();
        write(&config.paths.data_dir.join(TITLE).join("saves/slot"), "shared");
        home.command(&config).unwrap();
        let copies = |dir: &Path| walk(dir).into_iter().filter(|path| path.ends_with("slot")).count();
        assert_eq!(copies(&config.paths.data_dir), 2);
        home.command(&config).unwrap();
        assert_eq!(copies(&config.paths.data_dir), 2, "nothing has changed since");
    }

    fn walk(dir: &Path) -> Vec<PathBuf> {
        let paths = fs::read_dir(dir).unwrap().map(|entry| entry.unwrap().path());
        paths.flat_map(|path| if path.is_dir() { walk(&path) } else { vec![path] }).collect()
    }

    #[test]
    fn mods_come_from_the_vodkarus_folder() {
        let (temp, home, mut config) = fixture();
        let game = home.command(&config).unwrap();
        let mods = PathBuf::from(env(&game, "LARP_MODS_DIR").unwrap());
        let root = temp.path().join("vodkarus");
        if builds::HOST.is_empty() {
            assert_eq!(mods, root.join("mods"));
            return;
        }
        let names: Vec<_> = fs::read_dir(&mods).unwrap().map(|entry| entry.unwrap().file_name()).collect();
        assert_eq!(names, ["vodkarus_host.dll"]);
        assert_eq!(env(&game, "VODKARUS_HOME").unwrap(), root);
        assert_eq!((env(&game, "VODKARUS_ATTACH").unwrap(), env(&game, "VODKARUS_TRAINER").unwrap()), ("1".into(), "0".into()));
        config.launch.disable_native_mods = true;
        assert_eq!(env(&home.command(&config).unwrap(), "LARP_NO_MODS").unwrap(), "1");
    }
}
