//! Coroq as a build to play with (builds.rs).
//!
//! The graphics files come from Coroq's own release. The engine that runs is
//! the Vodkarus build of Coroq's source, published with the Vodkarus release.
use std::{
    fs,
    path::{Path, PathBuf},
    process::Command,
};

use anyhow::{Context, Result, ensure};

use crate::{
    builds::{self, Engine, Fetch, Found, Part},
    config::Config,
};

const VERSION: &str = "1.5.1";
const RELEASE: Part = (
    "https://git.gtahub.st/InternalEXE/coroq/releases/download/v1.5.1/Coroq-1.5.1-windows-x64.zip",
    "07a459f5ff1178980f0df920d78e66fa2591e2ed7efe9b5347599a7721a0d8a3",
);
const DOWNLOAD_SIZE: u64 = 449_906_638;
/// What the Vodkarus build replaces.
const ORIGINAL: &str = "coroq-engine.exe";
pub(crate) const ENGINE: &str = "vodkarus-engine.exe";
/// Names the archive the engine came from, so that a new one replaces it.
const ENGINE_MARK: &str = "vodkarus-engine.txt";
const ENGINE_URL: &str = "https://github.com/JulianG59/vodkarus-launcher/releases/download/v1.5.0/vodkarus-engine-1.5.1.zip";
const ENGINE_SHA256: &str = "7743723cb9d8029bcc3ff9b32cd1fa801db34fa43a13eb8153eceb7a071f1938";
const ENGINE_SIZE: u64 = 21_878_428;
const MAX_ENGINE: u64 = 512 * 1024 * 1024;

/// Everything of Coroq, apart from its own `%APPDATA%\Coroq` settings.
pub(crate) struct Home(PathBuf);

impl Home {
    pub(crate) fn new() -> Result<Self> {
        builds::home("coroq").map(Self)
    }

    fn native(&self) -> PathBuf {
        builds::unpacked(&self.0).join(VERSION).join("native")
    }

    fn files_installed(&self) -> bool {
        let native = self.native();
        [ORIGINAL, "manifest/pipelines-series-x.cqm", "manifest/pipelines-series-s.cqm"]
            .iter()
            .all(|file| native.join(file).is_file())
    }

    fn engine_installed(&self) -> bool {
        let native = self.native();
        native.join(ENGINE).is_file()
            && fs::read_to_string(native.join(ENGINE_MARK)).is_ok_and(|mark| mark == ENGINE_SHA256)
    }

    fn installed(&self) -> bool {
        self.files_installed() && self.engine_installed()
    }

    fn missing_size(&self) -> u64 {
        let files = if self.files_installed() { 0 } else { DOWNLOAD_SIZE };
        if self.engine_installed() { files } else { files + ENGINE_SIZE }
    }

    pub(crate) fn found(&self) -> Found {
        Found {
            installed: self.installed(),
            external: false,
            version: VERSION.into(),
            download_size: self.missing_size(),
        }
    }

    pub(crate) fn command(&self, config: &Config) -> Result<Command> {
        ensure!(self.installed(), "Coroq is not downloaded yet. Open Vodkarus and download it first.");
        Engine {
            prefix: "COROQ_",
            native: &self.native(),
            program: ENGINE,
            cache: &self.0.join("cache"),
            home: &self.0,
        }
        .command(config)
    }

    pub(crate) fn install(&self, fetch: &Fetch<'_>) -> Result<()> {
        if !self.files_installed() {
            fetch.release(&self.0, VERSION, &[RELEASE], DOWNLOAD_SIZE)?;
        }
        if !self.engine_installed() {
            let archive = fetch.file(&builds::unpacked(&self.0), (ENGINE_URL, ENGINE_SHA256), ENGINE_SIZE)?;
            install_engine(archive, &self.native())?;
        }
        ensure!(self.installed(), "The Coroq download is incomplete");
        Ok(())
    }
}

fn install_engine(archive: impl std::io::Read + std::io::Seek, native: &Path) -> Result<()> {
    let mut archive = zip::ZipArchive::new(archive).context("Opening the engine archive")?;
    let entry = archive.by_name(ENGINE).context("The engine download is incomplete")?;
    let mut file = tempfile::NamedTempFile::new_in(native)?;
    let bytes = std::io::copy(&mut std::io::Read::take(entry, MAX_ENGINE + 1), &mut file)?;
    ensure!(bytes <= MAX_ENGINE, "The engine is too large");
    file.persist(native.join(ENGINE)).context("Installing the engine. Close the game and try again.")?;
    fs::write(native.join(ENGINE_MARK), ENGINE_SHA256)?;
    Ok(())
}

#[cfg(all(test, windows))]
mod tests {
    use super::*;
    use crate::builds::tests::{archive, config, env, unpack_into};

    fn unpacked(home: &Home) {
        unpack_into(&builds::unpacked(&home.0).join(VERSION), &[
            ("native/coroq-engine.exe", "engine"),
            ("native/manifest/pipelines-series-x.cqm", ""),
            ("native/manifest/pipelines-series-s.cqm", ""),
            ("CoroqSetup.exe", "setup"),
        ]);
        assert!(home.files_installed() && !home.installed());
        install_engine(archive(&[(ENGINE, "ours")]), &home.native()).unwrap();
    }

    #[test]
    fn plays_with_the_vodkarus_engine_once_downloaded() {
        let temp = tempfile::tempdir().unwrap();
        let (home, config) = (Home(temp.path().join("coroq")), config(temp.path()));
        assert!(home.command(&config).unwrap_err().to_string().contains("not downloaded"));
        unpacked(&home);
        assert!(home.installed() && !builds::unpacked(&home.0).join(VERSION).join("CoroqSetup.exe").exists());
        let game = home.command(&config).unwrap();
        assert_eq!(game.get_program(), home.native().join(ENGINE));
        assert_eq!(PathBuf::from(env(&game, "COROQ_CACHE_DIR").unwrap()), home.0.join("cache").join("series-x"));
    }

    #[test]
    fn a_new_engine_is_fetched_without_the_rest() {
        let temp = tempfile::tempdir().unwrap();
        let home = Home(temp.path().join("coroq"));
        assert_eq!(home.missing_size(), DOWNLOAD_SIZE + ENGINE_SIZE);
        unpacked(&home);
        assert_eq!(home.missing_size(), 0);
        fs::write(home.native().join(ENGINE_MARK), "an older one").unwrap();
        assert!(!home.installed());
        assert_eq!(home.missing_size(), ENGINE_SIZE);
        assert!(install_engine(archive(&[("other.exe", "")]), &home.native()).is_err());
        assert!(!home.installed());
    }
}
