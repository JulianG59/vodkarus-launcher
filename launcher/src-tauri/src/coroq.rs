//! Coroq as a second build to play with. It is a separate program with its own
//! settings, shader cache and logs. The saves, the mods and the Icarus trainer
//! are shared with Vodkarus.
//!
//! The graphics files come from Coroq's own release. The engine that runs is
//! the Vodkarus build of Coroq's source, published with the Vodkarus release.
use std::{
    fs,
    path::{Path, PathBuf},
    process::Command,
    sync::Mutex,
    time::{Duration, Instant},
};

use anyhow::{Context, Result, ensure};
use serde::Serialize;
use tauri::{AppHandle, Emitter, Manager, State, async_runtime};

use crate::{
    Launcher, Reply,
    config::{Config, GAME_EXE},
    reply, runtimes,
    save_import::TITLE,
};

pub(crate) const BUILD: &str = "coroq";
const VERSION: &str = "1.5.1";
const URL: &str = "https://git.gtahub.st/InternalEXE/coroq/releases/download/v1.5.1/Coroq-1.5.1-windows-x64.zip";
const SHA256: &str = "07a459f5ff1178980f0df920d78e66fa2591e2ed7efe9b5347599a7721a0d8a3";
const DOWNLOAD_SIZE: u64 = 449_906_638;
/// More than twice what the build unpacks to today.
const MAX_UNPACKED: u64 = 2 * 1024 * 1024 * 1024;
/// What the Vodkarus build replaces.
const ORIGINAL: &str = "coroq-engine.exe";
const ENGINE: &str = "vodkarus-engine.exe";
/// Names the archive the engine came from, so that a new one replaces it.
const ENGINE_MARK: &str = "vodkarus-engine.txt";
const ENGINE_URL: &str = "https://github.com/JulianG59/vodkarus-launcher/releases/download/v1.5.0/vodkarus-engine-1.5.1.zip";
const ENGINE_SHA256: &str = "7743723cb9d8029bcc3ff9b32cd1fa801db34fa43a13eb8153eceb7a071f1938";
const ENGINE_SIZE: u64 = 21_878_428;
const MAX_ENGINE: u64 = 512 * 1024 * 1024;
/// Starts the trainer and loads the mods. Empty in builds without it.
const HOST: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/vodkarus_host.dll"));
/// The player chose Restart in F10. The launcher starts the game again.
pub(crate) const RESTART: i32 = 3011;

/// Everything of Coroq, apart from its own `%APPDATA%\Coroq` settings.
struct Home(PathBuf);

impl Home {
    fn new() -> Result<Self> {
        ensure!(cfg!(windows), "Coroq is only available on Windows");
        let local = std::env::var_os("LOCALAPPDATA").context("Finding the local app data folder")?;
        Ok(Self(Path::new(&local).join("Vodkarus").join("coroq")))
    }

    fn builds(&self) -> PathBuf {
        self.0.join("build")
    }

    fn native(&self) -> PathBuf {
        self.builds().join(VERSION).join("native")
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

    /// What a download would fetch now.
    fn missing_size(&self) -> u64 {
        let files = if self.files_installed() { 0 } else { DOWNLOAD_SIZE };
        if self.engine_installed() { files } else { files + ENGINE_SIZE }
    }

    fn log(&self) -> PathBuf {
        self.0.join("logs").join("engine.log")
    }

    fn status(&self) -> Status {
        Status {
            available: true,
            installed: self.installed(),
            version: VERSION,
            download_size: self.missing_size(),
        }
    }
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub(crate) struct Status {
    available: bool,
    installed: bool,
    version: &'static str,
    download_size: u64,
}

#[derive(Clone, Serialize)]
struct Progress {
    /// Unpacking after the download, which counts files instead of bytes.
    installing: bool,
    done: u64,
    total: Option<u64>,
}

pub(crate) fn selected(config: &Config) -> bool {
    cfg!(windows) && config.build == BUILD
}

/// Points `link` at the real saves folder. Only ever replaces a link or an
/// empty folder, never a folder that holds something.
#[cfg(windows)]
fn link_saves(link: &Path, saves: &Path) -> Result<()> {
    fs::create_dir_all(saves)?;
    fs::create_dir_all(link.parent().context("Missing data folder")?)?;
    if same_file::is_same_file(link, saves).unwrap_or(false) {
        return Ok(());
    }
    if junction::exists(link).unwrap_or(false) || link.symlink_metadata().is_ok() {
        // Removes a link or an empty folder and fails on everything else.
        fs::remove_dir(link)
            .with_context(|| format!("Coroq already has other saves in {}. Move them away first.", link.display()))?;
    }
    junction::create(saves, link)
        .with_context(|| format!("Sharing the saves folder with Coroq: {}", link.display()))
}

#[cfg(not(windows))]
fn link_saves(_: &Path, _: &Path) -> Result<()> {
    Ok(())
}

/// Written before each start, so it always belongs to this launcher.
fn place_host(home: &Home) -> Result<PathBuf> {
    let path = home.0.join("vodkarus_host.dll");
    if fs::read(&path).is_ok_and(|bytes| bytes == HOST) {
        return Ok(path);
    }
    let mut file = tempfile::NamedTempFile::new_in(&home.0)?;
    std::io::Write::write_all(&mut file, HOST)?;
    file.persist(&path).with_context(|| format!("Writing {}", path.display()))?;
    Ok(path)
}

/// The engine itself, not Coroq's launcher, so that Stop reaches the game.
pub(crate) fn play(config: &Config) -> Result<Command> {
    command(&Home::new()?, config)
}

fn command(home: &Home, config: &Config) -> Result<Command> {
    ensure!(home.installed(), "Coroq is not downloaded yet. Open Vodkarus and download it first.");
    let native = home.native();
    let data = home.0.join("data");
    link_saves(
        &data.join(TITLE).join("saves"),
        &config.paths.data_dir.join(TITLE).join("saves"),
    )?;
    let console = config.launch.console.as_str();
    let cache = home.0.join("cache").join(console);
    let logs = home.0.join("logs");
    fs::create_dir_all(&cache)?;
    fs::create_dir_all(&logs)?;
    let mut game = crate::platform::command(native.join(ENGINE));
    for (key, _) in std::env::vars_os() {
        if key.to_string_lossy().to_ascii_uppercase().starts_with("COROQ_") {
            game.env_remove(key);
        }
    }
    game.current_dir(&native)
        .arg("run")
        .arg(config.paths.game_dir.join(GAME_EXE))
        .args(["--console", console, "--execute", "--", "-skipToIIS"])
        .env("COROQ_GAME_DIR", &config.paths.game_dir)
        .env("COROQ_DATA_DIR", &data)
        .env("COROQ_CACHE_DIR", &cache)
        .env("COROQ_LOG_DIR", &logs)
        .env("COROQ_DLSS_PATH", native.join("streamline"))
        .env("COROQ_FSR_PATH", native.join("fsr"))
        // Errors come back through the launcher instead of a message box. With
        // this set, Coroq leaves save copies at exit to its own launcher.
        .env("COROQ_LAUNCHER", "1")
        // The look of the trainer and the launcher.
        .env("COROQ_LAUNCHER_DARK", "1")
        .env("COROQ_SAVE_HISTORY", "0")
        .env("COROQ_LAUNCHER_RELAUNCHES", "1")
        .env("COROQ_ALLOCATOR", "auto")
        // Coroq's launcher turns this off for the game as well.
        .env("COROQ_VRAM_SPILL", "0")
        // Nothing of a session leaves this PC.
        .env("COROQ_AUTO_SEND", "0")
        .env("COROQ_PIPELINE_SHARE", "0")
        .env("NO_COLOR", "1")
        .stdin(std::process::Stdio::null())
        .stdout(std::process::Stdio::piped())
        .stderr(std::process::Stdio::piped());
    if config.language != "auto" {
        game.env("COROQ_LANGUAGE", &config.language);
    }
    if !HOST.is_empty() {
        let root = config.paths.larp_exe.parent().context("Missing Vodkarus folder")?;
        game.env("COROQ_LOAD_DLLS", place_host(home)?).env("VODKARUS_HOME", root);
        // The same switches as for Vodkarus itself (process/environment.rs).
        if config.launch.disable_native_mods {
            game.env("LARP_NO_MODS", "1");
        } else if let Ok(Some(dir)) = crate::mods::extra_dir(config) {
            game.env("LARP_MODS_DIR", dir);
        }
    }
    Ok(game)
}

pub(crate) fn exit_message(code: Option<i32>) -> String {
    let code = code.map_or_else(|| "unknown".into(), |code| {
        if code < 0 { format!("0x{code:08X}") } else { code.to_string() }
    });
    let log = Home::new().map(|home| home.log().display().to_string()).unwrap_or_default();
    format!("Coroq closed with an error (code {code}). Details: {log}")
}

/// Asks a running game to save and quit. False when it could not be asked.
#[cfg(windows)]
pub(crate) fn signal_quit(program: &Path, pid: u32) -> bool {
    program.file_name().is_some_and(|name| name == ENGINE)
        && crate::platform::command(program)
            .args(["--signal-quit", &pid.to_string()])
            .stdin(std::process::Stdio::null())
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::null())
            .status()
            .is_ok_and(|status| status.success())
}

/// Other versions, and whatever an interrupted download left behind.
fn clear_builds(builds: &Path) -> Result<()> {
    for entry in fs::read_dir(builds)? {
        let path = entry?.path();
        if path.is_dir() {
            fs::remove_dir_all(&path)
        } else {
            fs::remove_file(&path)
        }
        .with_context(|| format!("Removing {}", path.display()))?;
    }
    Ok(())
}

fn unpack(
    archive: impl std::io::Read + std::io::Seek,
    target: &Path,
    batch: &runtimes::InstallBatch,
    report: impl Fn(u64, u64),
) -> Result<()> {
    let mut archive = zip::ZipArchive::new(archive).context("Opening the Coroq archive")?;
    let total = archive.len() as u64;
    let mut left = MAX_UNPACKED;
    let mut last = Instant::now();
    for index in 0..archive.len() {
        batch.remaining()?;
        let mut entry = archive.by_index(index)?;
        let name = entry.enclosed_name().context("Unsafe path in the Coroq archive")?;
        let path = target.join(&name);
        if entry.is_dir() {
            fs::create_dir_all(&path)?;
        } else if name != Path::new("CoroqSetup.exe") {
            fs::create_dir_all(path.parent().context("Missing folder")?)?;
            let mut file = fs::File::create(&path)?;
            let mut limited = std::io::Read::take(&mut entry, left + 1);
            let bytes = std::io::copy(&mut limited, &mut file)
                .with_context(|| format!("Writing {}", path.display()))?;
            left = left.checked_sub(bytes).context("The Coroq archive is too large")?;
        }
        if last.elapsed() >= Duration::from_millis(100) {
            report(index as u64 + 1, total);
            last = Instant::now();
        }
    }
    Ok(())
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

fn install(app: &AppHandle, home: &Home, batch: &runtimes::InstallBatch) -> Result<()> {
    if !home.files_installed() {
        install_files(app, home, batch)?;
    }
    if !home.engine_installed() {
        let archive = runtimes::fetch(
            |done, total| {
                let _ = app.emit("coroq-progress", Progress { installing: false, done, total: total.or(Some(ENGINE_SIZE)) });
            },
            "Vodkarus engine",
            &home.builds(),
            ENGINE_URL,
            ENGINE_SHA256,
            batch,
        )?;
        install_engine(archive, &home.native())?;
    }
    ensure!(home.installed(), "The Coroq download is incomplete");
    Ok(())
}

fn install_files(app: &AppHandle, home: &Home, batch: &runtimes::InstallBatch) -> Result<()> {
    let builds = home.builds();
    fs::create_dir_all(&builds)?;
    clear_builds(&builds)?;
    let report = |installing, done, total| {
        let _ = app.emit("coroq-progress", Progress { installing, done, total });
    };
    let archive = runtimes::fetch(
        |bytes, total| report(false, bytes, total.or(Some(DOWNLOAD_SIZE))),
        "Coroq",
        &builds,
        URL,
        SHA256,
        batch,
    )?;
    report(true, 0, None);
    let part = tempfile::Builder::new().prefix(".part-").tempdir_in(&builds)?;
    unpack(archive, part.path(), batch, |done, total| report(true, done, Some(total)))?;
    // A virus scanner can hold a new file for a moment.
    let target = builds.join(VERSION);
    let mut tries = 0;
    while let Err(error) = fs::rename(part.path(), &target) {
        tries += 1;
        if tries == 20 {
            return Err(error).with_context(|| format!("Installing {}", target.display()));
        }
        std::thread::sleep(Duration::from_millis(250));
    }
    Ok(())
}

/// The running download, if any. Settings and saves stay usable meanwhile.
#[derive(Default)]
pub(crate) struct Download(Mutex<Option<runtimes::InstallBatch>>);

struct Release<'a>(&'a Download);

impl Drop for Release<'_> {
    fn drop(&mut self) {
        *self.0.0.lock().unwrap_or_else(|e| e.into_inner()) = None;
    }
}

impl Download {
    fn claim(&self) -> Result<(runtimes::InstallBatch, Release<'_>)> {
        let mut current = self.0.lock().unwrap_or_else(|e| e.into_inner());
        ensure!(current.is_none(), "Coroq is already being installed");
        let batch = runtimes::InstallBatch::lasting(Duration::from_secs(6 * 60 * 60));
        *current = Some(batch.clone());
        Ok((batch, Release(self)))
    }
}

#[tauri::command]
pub(crate) fn coroq_status() -> Status {
    Home::new().map_or(
        Status { available: false, installed: false, version: VERSION, download_size: DOWNLOAD_SIZE + ENGINE_SIZE },
        |home| home.status(),
    )
}

/// Without an error, `installed` tells a finished download from a canceled one.
#[tauri::command]
pub(crate) async fn install_coroq(app: AppHandle) -> Reply<Status> {
    async_runtime::spawn_blocking(move || {
        reply((|| {
            let home = Home::new()?;
            let download = app.state::<Download>();
            let (batch, _release) = download.claim()?;
            match install(&app, &home, &batch) {
                Err(error) if !error.is::<runtimes::InstallCancelled>() => Err(error),
                _ => Ok(home.status()),
            }
        })())
    })
    .await
    .map_err(|error| error.to_string())?
}

#[tauri::command]
pub(crate) fn cancel_coroq(download: State<'_, Download>) {
    if let Some(batch) = &*download.0.lock().unwrap_or_else(|e| e.into_inner()) {
        batch.cancel();
    }
}

/// Removes the program and its shader cache. Settings and saves stay.
#[tauri::command]
pub(crate) async fn remove_coroq(app: AppHandle) -> Reply<Status> {
    async_runtime::spawn_blocking(move || {
        let state = app.state::<Launcher>();
        let (_operation, _settings) = crate::begin_operation(&state, "Another launcher operation is in progress")?;
        if state.runner.busy() {
            return Err("Stop the game before removing Coroq".into());
        }
        reply((|| {
            let home = Home::new()?;
            let download = app.state::<Download>();
            let _claimed = download.claim()?;
            for folder in [home.builds(), home.0.join("cache")] {
                if folder.exists() {
                    fs::remove_dir_all(&folder).with_context(|| format!("Removing {}", folder.display()))?;
                }
            }
            Ok(home.status())
        })())
    })
    .await
    .map_err(|error| error.to_string())?
}

#[cfg(all(test, windows))]
mod tests {
    use super::*;
    use std::io::Write;

    fn archive(files: &[(&str, &str)]) -> std::io::Cursor<Vec<u8>> {
        let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
        for (name, text) in files {
            zip.start_file(*name, zip::write::SimpleFileOptions::default()).unwrap();
            zip.write_all(text.as_bytes()).unwrap();
        }
        zip.finish().unwrap()
    }

    fn fixture() -> (tempfile::TempDir, Home, Config) {
        let temp = tempfile::tempdir().unwrap();
        let home = Home(temp.path().join("coroq"));
        let mut config = Config::default();
        config.build = BUILD.into();
        config.launch.console = "series-x".into();
        config.paths.game_dir = temp.path().join("Game & Co");
        config.paths.data_dir = temp.path().join("data");
        config.paths.larp_exe = temp.path().join("vodkarus").join("vodkarus.exe");
        (temp, home, config)
    }

    fn unpacked(home: &Home) {
        let files = archive(&[
            ("native/coroq-engine.exe", "engine"),
            ("native/manifest/pipelines-series-x.cqm", ""),
            ("native/manifest/pipelines-series-s.cqm", ""),
            ("CoroqSetup.exe", "setup"),
        ]);
        let batch = runtimes::InstallBatch::new(false);
        unpack(files, &home.builds().join(VERSION), &batch, |_, _| {}).unwrap();
        assert!(home.files_installed() && !home.installed());
        install_engine(archive(&[(ENGINE, "ours")]), &home.native()).unwrap();
    }

    #[test]
    fn saves_are_shared_and_nothing_else() {
        let (_temp, home, config) = fixture();
        assert!(command(&home, &config).unwrap_err().to_string().contains("not downloaded"));
        unpacked(&home);
        assert!(home.installed() && !home.builds().join(VERSION).join("CoroqSetup.exe").exists());
        let real = config.paths.data_dir.join(TITLE).join("saves");
        fs::create_dir_all(&real).unwrap();
        fs::write(real.join("slot"), "kept").unwrap();
        for _ in 0..2 {
            command(&home, &config).unwrap();
        }
        let own = home.0.join("data").join(TITLE);
        assert_eq!(fs::read_to_string(own.join("saves/slot")).unwrap(), "kept");
        fs::write(own.join("saves/new"), "").unwrap();
        assert!(real.join("new").exists());
        assert!(!real.symlink_metadata().unwrap().file_type().is_symlink());

        // A new data folder moves the link and leaves the old saves alone.
        let mut moved = config.clone();
        moved.paths.data_dir = config.paths.data_dir.with_file_name("other");
        command(&home, &moved).unwrap();
        assert_eq!(fs::read_dir(own.join("saves")).unwrap().count(), 0);
        assert_eq!(fs::read_to_string(real.join("slot")).unwrap(), "kept");
    }

    #[test]
    fn a_new_engine_is_fetched_without_the_rest() {
        let (_temp, home, _) = fixture();
        assert_eq!(home.missing_size(), DOWNLOAD_SIZE + ENGINE_SIZE);
        unpacked(&home);
        assert_eq!(home.missing_size(), 0);
        fs::write(home.native().join(ENGINE_MARK), "an older one").unwrap();
        assert!(!home.installed());
        assert_eq!(home.missing_size(), ENGINE_SIZE);
        assert!(install_engine(archive(&[("other.exe", "")]), &home.native()).is_err());
        assert!(!home.installed());
    }

    #[test]
    fn mods_come_from_the_vodkarus_folder() {
        let (_temp, home, mut config) = fixture();
        unpacked(&home);
        let env = |config: &Config, name: &str| {
            let game = command(&home, config).unwrap();
            game.get_envs().find(|(key, _)| *key == name).and_then(|(_, value)| value).map(ToOwned::to_owned)
        };
        if HOST.is_empty() {
            assert_eq!(env(&config, "COROQ_LOAD_DLLS"), None);
            return;
        }
        assert_eq!(fs::read(env(&config, "COROQ_LOAD_DLLS").unwrap()).unwrap(), HOST);
        assert_eq!(env(&config, "VODKARUS_HOME").unwrap(), config.paths.larp_exe.parent().unwrap());
        assert_eq!(env(&config, "LARP_NO_MODS"), None);
        config.launch.disable_native_mods = true;
        assert_eq!(env(&config, "LARP_NO_MODS").unwrap(), "1");
    }

    #[test]
    fn a_real_saves_folder_is_never_replaced() {
        let (_temp, home, config) = fixture();
        unpacked(&home);
        let own = home.0.join("data").join(TITLE).join("saves");
        fs::create_dir_all(&own).unwrap();
        fs::write(own.join("slot"), "mine").unwrap();
        assert!(command(&home, &config).is_err());
        assert_eq!(fs::read_to_string(own.join("slot")).unwrap(), "mine");
    }

    #[test]
    fn removing_builds_does_not_follow_the_saves_link() {
        let (_temp, home, config) = fixture();
        unpacked(&home);
        let real = config.paths.data_dir.join(TITLE).join("saves");
        fs::create_dir_all(&real).unwrap();
        fs::write(real.join("slot"), "kept").unwrap();
        command(&home, &config).unwrap();
        fs::remove_dir_all(&home.0).unwrap();
        assert_eq!(fs::read_to_string(real.join("slot")).unwrap(), "kept");
    }

    #[test]
    fn archives_cannot_write_outside_the_build() {
        let temp = tempfile::tempdir().unwrap();
        let batch = runtimes::InstallBatch::new(false);
        let target = temp.path().join("build");
        assert!(unpack(archive(&[("../escaped", "x")]), &target, &batch, |_, _| {}).is_err());
        assert!(!temp.path().join("escaped").exists());
        batch.cancel();
        let error = unpack(archive(&[("a", "x")]), &target, &batch, |_, _| {}).unwrap_err();
        assert!(error.is::<runtimes::InstallCancelled>());
    }

    #[test]
    fn the_engine_gets_its_own_folders_and_the_chosen_console() {
        let (_temp, home, mut config) = fixture();
        unpacked(&home);
        config.language = "de".into();
        let game = command(&home, &config).unwrap();
        let env = |name: &str| {
            game.get_envs().find(|(key, _)| *key == name).and_then(|(_, value)| value).unwrap().to_owned()
        };
        assert_eq!(env("COROQ_LANGUAGE"), "de");
        assert_eq!(PathBuf::from(env("COROQ_CACHE_DIR")), home.0.join("cache").join("series-x"));
        assert_eq!(PathBuf::from(env("COROQ_DATA_DIR")), home.0.join("data"));
        let args: Vec<_> = game.get_args().map(|arg| arg.to_string_lossy().into_owned()).collect();
        assert_eq!(args[0], "run");
        assert_eq!(args[2..], ["--console", "series-x", "--execute", "--", "-skipToIIS"]);
        assert_eq!(game.get_program(), home.native().join(ENGINE));
        assert!(!signal_quit(Path::new("ping.exe"), 1));
    }
}
