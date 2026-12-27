//! Victory Bogdy NVIDIA as a build to play with (builds.rs). It is a changed
//! Coroq by ByBogdy, and its official engine runs as it is.
//!
//! Its prepared shaders belong to one engine in one folder: the program's name
//! and its full path are part of their key. A copy of the engine would prepare
//! everything again. So where Victory Bogdy's own launcher has installed it,
//! that engine starts from there, with that shader cache and those graphics
//! settings. Only without such an installation is there a download, with a
//! shader cache of its own.
use std::{
    fs,
    path::{Component, Path, PathBuf},
    process::Command,
};

use anyhow::{Context, Result, ensure};
use serde_json::Value;
use sha2::{Digest, Sha256};

use crate::{
    builds::{self, Engine, Fetch, Found, Part},
    config::{Config, GAME_EXE},
    save_import::TITLE,
};

const VERSION: &str = "1.0.2";
const DOWNLOAD_SIZE: u64 = 436_586_580;
pub(crate) const ENGINE: &str = "bogdy-engine.exe";

macro_rules! part {
    ($number:literal, $sha256:literal) => {
        (
            concat!(
                "https://git.victorybogdy.com/victory-bogdy/victory-bogdy/releases/download/v1.0.2-nvidia/",
                "victory-bogdy-nvidia-1.0.2-windows-x64.zip.",
                $number
            ),
            $sha256,
        )
    };
}

/// The release is one archive in several files.
const PARTS: [Part; 9] = [
    part!("001", "9dcd1d5719396084554878278a72b262cb76932b6def8382b83dafeccd6ffad4"),
    part!("002", "2cc78da4ff6f65c99d68d0d1eaa5c5a5415d77f69397d97c0b88d2ec7ceac04b"),
    part!("003", "fb8d754dd928dafa59b6847f40f052c2a3ceb26ed692e4a88c0625eb9818c2e2"),
    part!("004", "a39b5a1cb93d6cd7bd5cab440aef800606e95f0b28df490359cce4329b07ffb6"),
    part!("005", "21f66d735e41326acb79333b47bf97fefb7244335725591814eb0698089f9de2"),
    part!("006", "f1e3952e373c618c6426670fe8b3d74c5ab85f9f922d3ee0c127756559914552"),
    part!("007", "3a46412edb75c63a593bade49f96f4a8d89676fc7c894f8cf5ee5293418be4d5"),
    part!("008", "cce33bbb3da3d03c4f374d7d68f4dc23493876bc61288263cde544d2b712ed6b"),
    part!("009", "59e8b52a3146affcba318169a47d80b4d994939915f162a89f7252deba526378"),
];

pub(crate) struct Home {
    /// What this launcher keeps for it.
    own: PathBuf,
    /// `%LOCALAPPDATA%` and `%APPDATA%`, where its own launcher keeps its files.
    local: PathBuf,
    roaming: PathBuf,
}

/// An engine that can start.
struct Install {
    native: PathBuf,
    cache: PathBuf,
    version: String,
    external: bool,
}

fn complete(native: &Path) -> bool {
    [ENGINE, "manifest/pipelines-series-x.cqm", "manifest/pipelines-series-s.cqm"]
        .iter()
        .all(|file| native.join(file).is_file())
}

fn json(path: &Path) -> Option<Value> {
    serde_json::from_slice(&fs::read(path).ok()?).ok()
}

impl Home {
    pub(crate) fn new() -> Result<Self> {
        let folder = |name| std::env::var_os(name).map(PathBuf::from).with_context(|| format!("Finding %{name}%"));
        Ok(Self { own: builds::home("bogdy")?, local: folder("LOCALAPPDATA")?, roaming: folder("APPDATA")? })
    }

    fn downloaded(&self) -> Option<Install> {
        let native = builds::unpacked(&self.own).join(VERSION).join("native");
        complete(&native).then(|| Install {
            native,
            cache: self.own.join("cache"),
            version: VERSION.into(),
            external: false,
        })
    }

    /// The version its own launcher starts, and the shader cache prepared for it.
    fn official(&self) -> Option<Install> {
        let root = self.local.join("VIctoryBogdy-NVIDIA");
        let config = json(&root.join("config.json"))?;
        let folder = Path::new(config["folder"].as_str()?);
        if !matches!(folder.components().collect::<Vec<_>>()[..], [Component::Normal(_)]) {
            return None;
        }
        let native = root.join("versions").join(folder).join("native");
        let version = config["version"].as_str().unwrap_or_default();
        complete(&native).then(|| Install {
            native,
            cache: json(&self.roaming.join("Bogdy").join("settings"))
                .and_then(|settings| settings["cache"].as_str().map(PathBuf::from))
                .filter(|cache| cache.is_absolute())
                .unwrap_or_else(|| self.local.join("Bogdy").join("cache")),
            version: version.trim_start_matches('v').trim_end_matches("-nvidia").into(),
            external: true,
        })
    }

    fn installed(&self) -> Option<Install> {
        self.official().or_else(|| self.downloaded())
    }

    pub(crate) fn found(&self) -> Found {
        match self.installed() {
            Some(install) => Found {
                installed: true,
                external: install.external,
                version: install.version,
                download_size: 0,
            },
            None => Found {
                installed: false,
                external: false,
                version: VERSION.into(),
                download_size: DOWNLOAD_SIZE,
            },
        }
    }

    pub(crate) fn command(&self, config: &Config) -> Result<Command> {
        let install = self
            .installed()
            .context("Victory Bogdy is not downloaded yet. Open Vodkarus and download it first.")?;
        let engine = Engine {
            prefix: "BOGDY_",
            native: &install.native,
            program: ENGINE,
            cache: &install.cache,
            home: &self.own,
        };
        let mut game = engine.command(config)?;
        if install.external {
            self.keep_settings(&engine.data(), &mut game)?;
        }
        Ok(game)
    }

    /// The player's own installation as its launcher would start it, but with the
    /// saves and the mods of Vodkarus. The Icarus trainer stays out.
    pub(crate) fn original(&self, config: &Config) -> Result<Command> {
        ensure!(self.official().is_some(), "Victory Bogdy is not installed with its own launcher");
        let mut game = self.command(config)?;
        game.env("VODKARUS_TRAINER", "0");
        let settings = json(&self.roaming.join("Bogdy").join("settings")).unwrap_or_default();
        if let Some(language) = settings["language"].as_str().filter(|language| *language != "system") {
            game.env("BOGDY_LANGUAGE", language);
        }
        if settings["preload"] == false {
            game.env("BOGDY_PIPELINE_PRECOMPILE", "0");
        }
        for (name, key) in [("BOGDY_STREAM_BUDGET_MB", "streamBudget"), ("BOGDY_CARD_BUDGET_MB", "cardBudget")] {
            if let Some(budget) = settings[key].as_u64().filter(|budget| *budget > 0) {
                game.env(name, budget.to_string());
            }
        }
        Ok(game)
    }

    /// The graphics chosen in its own launcher or F10 menu, and once a copy of
    /// the game's own settings. Later changes in the game stay apart.
    fn keep_settings(&self, data: &Path, game: &mut Command) -> Result<()> {
        // Its launcher keeps each game under the start of the SHA-256 of the
        // game's file name.
        let id = format!("{:x}", Sha256::digest(GAME_EXE.to_ascii_lowercase()));
        let own = self.roaming.join("Bogdy").join("games").join(&id[..16]);
        let graphics = own.join("graphics.json");
        if graphics.is_file() {
            let unlocker = own.join("mfg-unlocker");
            game.env("BOGDY_GRAPHICS_FILE", graphics)
                .env("RTX_MFG_CONFIG_PATH", unlocker.join("RTXMFG-Universal.json"))
                .env("RTX_MFG_STATUS_PATH", unlocker.join("RTXMFG-Universal.status.json"));
        }
        let settings = data.join(TITLE).join("settings.ini");
        let theirs = self.local.join("Bogdy").join("data").join(TITLE).join("settings.ini");
        if !settings.exists() && theirs.is_file() {
            fs::copy(&theirs, &settings).with_context(|| format!("Copying {}", theirs.display()))?;
        }
        Ok(())
    }

    pub(crate) fn install(&self, fetch: &Fetch<'_>) -> Result<()> {
        if self.installed().is_none() {
            fetch.release(&self.own, VERSION, &PARTS, DOWNLOAD_SIZE)?;
        }
        ensure!(self.installed().is_some(), "The Victory Bogdy download is incomplete");
        Ok(())
    }
}

#[cfg(all(test, windows))]
mod tests {
    use super::*;
    use crate::builds::tests::{config, env, unpack_into};

    const FILES: [(&str, &str); 3] = [
        ("native/bogdy-engine.exe", "engine"),
        ("native/manifest/pipelines-series-x.cqm", ""),
        ("native/manifest/pipelines-series-s.cqm", ""),
    ];

    fn fixture() -> (tempfile::TempDir, Home, Config) {
        let temp = tempfile::tempdir().unwrap();
        let home = Home {
            own: temp.path().join("own"),
            local: temp.path().join("local"),
            roaming: temp.path().join("roaming"),
        };
        let config = config(temp.path());
        (temp, home, config)
    }

    fn write(path: &Path, text: &str) {
        fs::create_dir_all(path.parent().unwrap()).unwrap();
        fs::write(path, text).unwrap();
    }

    fn official(home: &Home, folder: &str) -> PathBuf {
        let root = home.local.join("VIctoryBogdy-NVIDIA");
        write(&root.join("config.json"), &serde_json::json!({ "version": "v1.2.3-nvidia", "folder": folder }).to_string());
        root.join("versions").join(folder)
    }

    #[test]
    fn an_installed_engine_starts_in_place_with_its_own_shaders() {
        let (temp, home, config) = fixture();
        let root = official(&home, "v1.2.3-nvidia");
        assert!(!home.found().installed, "an unfinished installation");
        unpack_into(&root, &FILES);
        let found = home.found();
        assert!(found.installed && found.external);
        assert_eq!((found.version.as_str(), found.download_size), ("1.2.3", 0));

        let game = home.command(&config).unwrap();
        assert_eq!(game.get_program(), root.join("native").join(ENGINE));
        assert_eq!(PathBuf::from(env(&game, "BOGDY_CACHE_DIR").unwrap()), home.local.join("Bogdy/cache/series-x"));
        assert_eq!(PathBuf::from(env(&game, "BOGDY_DATA_DIR").unwrap()), home.own.join("data"));
        assert_eq!(env(&game, "BOGDY_GRAPHICS_FILE"), None);

        // Its launcher can keep the shaders elsewhere.
        let moved = temp.path().join("shaders");
        write(&home.roaming.join("Bogdy/settings"), &serde_json::json!({ "cache": moved }).to_string());
        let graphics = home.roaming.join("Bogdy/games/419239bf355abb2d/graphics.json");
        write(&graphics, "{}");
        let game = home.command(&config).unwrap();
        assert_eq!(PathBuf::from(env(&game, "BOGDY_CACHE_DIR").unwrap()), moved.join("series-x"));
        assert_eq!(PathBuf::from(env(&game, "BOGDY_GRAPHICS_FILE").unwrap()), graphics);
    }

    #[test]
    fn the_original_keeps_its_launchers_settings() {
        let (_temp, home, mut config) = fixture();
        config.language = "de".into();
        unpack_into(&builds::unpacked(&home.own).join(VERSION), &FILES);
        assert!(home.original(&config).is_err(), "only a download");
        let root = official(&home, "current");
        unpack_into(&root, &FILES);

        let game = home.original(&config).unwrap();
        assert_eq!(game.get_program(), root.join("native").join(ENGINE));
        assert_eq!(env(&game, "VODKARUS_TRAINER").unwrap(), "0");
        assert_eq!(env(&game, "BOGDY_CARD_BUDGET_MB"), None);
        assert_eq!(env(&home.command(&config).unwrap(), "VODKARUS_TRAINER"), None);
        // The saves are those of Vodkarus.
        fs::write(config.paths.data_dir.join(TITLE).join("saves/slot"), "shared").unwrap();
        let saves = PathBuf::from(env(&game, "BOGDY_DATA_DIR").unwrap()).join(TITLE).join("saves");
        assert_eq!(fs::read_to_string(saves.join("slot")).unwrap(), "shared");

        let settings = serde_json::json!({ "language": "fr", "preload": false, "streamBudget": 0, "cardBudget": 8192 });
        write(&home.roaming.join("Bogdy/settings"), &settings.to_string());
        let game = home.original(&config).unwrap();
        assert_eq!(env(&game, "BOGDY_LANGUAGE").unwrap(), "fr");
        assert_eq!(env(&game, "BOGDY_PIPELINE_PRECOMPILE").unwrap(), "0");
        assert_eq!(env(&game, "BOGDY_CARD_BUDGET_MB").unwrap(), "8192");
        assert_eq!(env(&game, "BOGDY_STREAM_BUDGET_MB"), None);
    }

    #[test]
    fn the_games_settings_are_copied_once() {
        let (_temp, home, config) = fixture();
        unpack_into(&official(&home, "current"), &FILES);
        let theirs = home.local.join("Bogdy/data").join(TITLE);
        write(&theirs.join("settings.ini"), "first");
        write(&theirs.join("saves/slot"), "theirs");
        home.command(&config).unwrap();
        let own = home.own.join("data").join(TITLE);
        assert_eq!(fs::read_to_string(own.join("settings.ini")).unwrap(), "first");
        assert!(!own.join("saves/slot").exists());
        fs::write(own.join("settings.ini"), "changed").unwrap();
        home.command(&config).unwrap();
        assert_eq!(fs::read_to_string(own.join("settings.ini")).unwrap(), "changed");
        assert_eq!(fs::read_to_string(theirs.join("saves/slot")).unwrap(), "theirs");
    }

    #[test]
    fn a_download_is_used_without_an_installation() {
        let (_temp, home, config) = fixture();
        assert!(home.command(&config).unwrap_err().to_string().contains("not downloaded"));
        assert_eq!(home.found().download_size, DOWNLOAD_SIZE);
        unpack_into(&builds::unpacked(&home.own).join(VERSION), &FILES);
        let game = home.command(&config).unwrap();
        assert_eq!(PathBuf::from(env(&game, "BOGDY_CACHE_DIR").unwrap()), home.own.join("cache").join("series-x"));
        assert!(!home.found().external);

        // Not a folder of its own: never followed.
        unpack_into(&home.local.join("elsewhere"), &FILES);
        official(&home, "../../elsewhere");
        assert!(!home.found().external);
    }
}
