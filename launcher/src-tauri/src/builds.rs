//! Builds other than Vodkarus that Play can start. Each is a separate program
//! with its own settings, shader cache and logs. The saves, the mods and the
//! Icarus trainer are shared with Vodkarus.
//!
//! What they have in common is here. The files of each build are in coroq.rs,
//! bogdy.rs and tequila.rs. The first two come from the same source, so they
//! take the same switches under another prefix.
use std::{
    fs,
    io::Read,
    path::{Path, PathBuf},
    process::Command,
    sync::Mutex,
    time::{Duration, Instant},
};

use anyhow::{Context, Result, ensure};
use serde::Serialize;
use tauri::{AppHandle, Emitter, Manager, State, async_runtime};

use crate::{
    Launcher, Reply, bogdy,
    config::{Config, GAME_EXE},
    coroq, reply, runtimes,
    save_import::TITLE,
    tequila,
};

/// More than twice what a build unpacks to today.
const MAX_UNPACKED: u64 = 2 * 1024 * 1024 * 1024;
/// Starts the trainer and loads the mods. Empty in builds without it.
pub(crate) const HOST: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/vodkarus_host.dll"));
/// The player chose Restart in F10. The launcher starts the game again.
pub(crate) const RESTART: i32 = 3011;
const NVIDIA: u32 = 0x10de;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(crate) enum Build {
    Coroq,
    Bogdy,
    /// The player's own Victory Bogdy, only with the saves and the mods of Vodkarus.
    Original,
    /// The player's own Tequila, with the saves and the mods of Vodkarus.
    Tequila,
}

impl Build {
    const ALL: [Self; 4] = [Self::Coroq, Self::Bogdy, Self::Original, Self::Tequila];

    /// As stored in the settings and sent by the interface.
    fn id(self) -> &'static str {
        match self {
            Self::Coroq => "coroq",
            Self::Bogdy => "bogdy",
            Self::Original => "bogdy-original",
            Self::Tequila => "tequila",
        }
    }

    /// Both ways to play Victory Bogdy keep their files together.
    fn folder(self) -> &'static str {
        match self {
            Self::Coroq => "coroq",
            Self::Bogdy | Self::Original => "bogdy",
            Self::Tequila => "tequila",
        }
    }

    pub(crate) fn name(self) -> &'static str {
        match self {
            Self::Coroq => "Coroq",
            Self::Bogdy => "Victory Bogdy",
            Self::Original => "Victory Original",
            Self::Tequila => "Tequila",
        }
    }

    fn author(self) -> &'static str {
        match self {
            Self::Coroq => "InternalEXE",
            Self::Bogdy | Self::Original => "ByBogdy",
            Self::Tequila => "recompdev",
        }
    }

    /// For the list of attempts in the diagnostics.
    pub(crate) fn played(self) -> &'static str {
        match self {
            Self::Coroq => "played with Coroq",
            Self::Bogdy => "played with Victory Bogdy",
            Self::Original => "played with Victory Original",
            Self::Tequila => "played with Tequila",
        }
    }

    fn of(id: &str) -> Result<Self> {
        Self::ALL.into_iter().find(|build| build.id() == id).context("Unknown game build")
    }

    /// Victory Bogdy is made for NVIDIA cards only.
    fn runs_on(self, vendor: Option<u32>) -> bool {
        cfg!(windows)
            && match self {
                Self::Coroq => true,
                Self::Bogdy => vendor == Some(NVIDIA),
                Self::Original => {
                    vendor == Some(NVIDIA) && bogdy::Home::new().is_ok_and(|home| home.found().external)
                }
                Self::Tequila => tequila::Home::new().is_ok_and(|home| home.found().installed),
            }
    }

    /// What Play starts instead of Vodkarus.
    pub(crate) fn selected(config: &Config, vendor: Option<u32>) -> Option<Self> {
        Self::of(&config.build).ok().filter(|build| build.runs_on(vendor))
    }

    /// The engine itself, not the build's own launcher, so that Stop reaches the game.
    pub(crate) fn play(self, config: &Config) -> Result<Command> {
        match self {
            Self::Coroq => coroq::Home::new()?.command(config),
            Self::Bogdy => bogdy::Home::new()?.command(config),
            Self::Original => bogdy::Home::new()?.original(config),
            Self::Tequila => tequila::Home::new()?.command(config),
        }
    }

    pub(crate) fn exit_message(self, code: Option<i32>) -> String {
        let code = code.map_or_else(|| "unknown".into(), |code| {
            if code < 0 { format!("0x{code:08X}") } else { code.to_string() }
        });
        let log = home(self.folder())
            .map(|home| match self {
                Self::Tequila => home.join("data").join(TITLE).join("logs"),
                _ => home.join("logs").join("engine.log"),
            })
            .map(|log| log.display().to_string())
            .unwrap_or_default();
        format!("{} closed with an error (code {code}). Details: {log}", self.name())
    }

    fn status(self, vendor: Option<u32>) -> Status {
        let found = match self {
            Self::Coroq => coroq::Home::new().map(|home| home.found()),
            Self::Bogdy | Self::Original => bogdy::Home::new().map(|home| home.found()),
            Self::Tequila => tequila::Home::new().map(|home| home.found()),
        };
        let available = found.is_ok() && self.runs_on(vendor);
        Status { id: self.id(), name: self.name(), author: self.author(), available, found: found.unwrap_or_default() }
    }

    fn install(self, fetch: &Fetch<'_>) -> Result<()> {
        match self {
            Self::Coroq => coroq::Home::new()?.install(fetch),
            Self::Bogdy | Self::Original => bogdy::Home::new()?.install(fetch),
            Self::Tequila => anyhow::bail!("Tequila is not installed"),
        }
    }
}

/// `%LOCALAPPDATA%\Vodkarus\<id>`: everything the launcher keeps for a build.
pub(crate) fn home(id: &str) -> Result<PathBuf> {
    ensure!(cfg!(windows), "This build is only available on Windows");
    let local = std::env::var_os("LOCALAPPDATA").context("Finding the local app data folder")?;
    Ok(Path::new(&local).join("Vodkarus").join(id))
}

/// Where the launcher unpacks a build, one folder per version.
pub(crate) fn unpacked(home: &Path) -> PathBuf {
    home.join("build")
}

#[derive(Default, Serialize)]
#[serde(rename_all = "camelCase")]
pub(crate) struct Found {
    pub(crate) installed: bool,
    /// Installed by the build's own launcher, which also updates and removes it.
    pub(crate) external: bool,
    pub(crate) version: String,
    /// What a download would fetch now.
    pub(crate) download_size: u64,
}

#[derive(Serialize)]
pub(crate) struct Status {
    id: &'static str,
    name: &'static str,
    author: &'static str,
    available: bool,
    #[serde(flatten)]
    found: Found,
}

#[derive(Clone, Serialize)]
struct Progress {
    /// Unpacking after the download, which counts files instead of bytes.
    installing: bool,
    done: u64,
    total: Option<u64>,
}

/// Points `link` at the real saves folder. Only ever replaces a link or an
/// empty folder, never a folder that holds something.
#[cfg(windows)]
pub(crate) fn link_saves(link: &Path, saves: &Path) -> Result<()> {
    fs::create_dir_all(saves)?;
    fs::create_dir_all(link.parent().context("Missing data folder")?)?;
    if same_file::is_same_file(link, saves).unwrap_or(false) {
        return Ok(());
    }
    if junction::exists(link).unwrap_or(false) || link.symlink_metadata().is_ok() {
        // Removes a link or an empty folder and fails on everything else.
        fs::remove_dir(link)
            .with_context(|| format!("There are already other saves in {}. Move them away first.", link.display()))?;
    }
    junction::create(saves, link).with_context(|| format!("Sharing the saves folder: {}", link.display()))
}

#[cfg(not(windows))]
pub(crate) fn link_saves(_: &Path, _: &Path) -> Result<()> {
    Ok(())
}

/// Written before each start, so it always belongs to this launcher.
fn place(home: &Path, name: &str, contents: &[u8]) -> Result<PathBuf> {
    let path = home.join(name);
    if fs::read(&path).is_ok_and(|bytes| bytes == contents) {
        return Ok(path);
    }
    let mut file = tempfile::NamedTempFile::new_in(home)?;
    std::io::Write::write_all(&mut file, contents)?;
    file.persist(&path).with_context(|| format!("Writing {}", path.display()))?;
    Ok(path)
}

/// Menyoo is installed as `dxgi.dll` or `version.dll` beside `vodkarus.exe`,
/// where no other program loads it. Under any other name it hooks into a running
/// game instead. None when it is not installed, or is in a mods folder already.
fn place_menyoo(home: &Path, root: &Path, extra_mods: Option<&Path>) -> Result<Option<PathBuf>> {
    const NAME: &str = "MenyooDX12.dll";
    if root.join("mods").join(NAME).is_file() || extra_mods.is_some_and(|dir| dir.join(NAME).is_file()) {
        return Ok(None);
    }
    crate::mods::menyoo_beside(root).map(|(_, bytes)| place(home, NAME, &bytes)).transpose()
}

/// What the trainer's DLL needs to load the mods from the Vodkarus folder.
/// Written to `home` with its files; `extra_mods` names the switch for the
/// second mods folder. None in builds without the DLL.
pub(crate) fn share_mods(
    game: &mut Command,
    home: &Path,
    host: &Path,
    extra_mods: &str,
    config: &Config,
) -> Result<Option<PathBuf>> {
    if HOST.is_empty() {
        return Ok(None);
    }
    let root = config.paths.larp_exe.parent().context("Missing Vodkarus folder")?;
    let host = place(host, "vodkarus_host.dll", HOST)?;
    game.env("VODKARUS_HOME", root);
    // The same switches as for Vodkarus itself (process/environment.rs).
    if config.launch.disable_native_mods {
        game.env("LARP_NO_MODS", "1");
    } else {
        let extra = crate::mods::extra_dir(config).ok().flatten();
        if let Some(menyoo) = place_menyoo(home, root, extra.as_deref())? {
            // It keeps its settings where it is installed.
            game.env("VODKARUS_MENYOO", menyoo).env("MENYOO_DX12_DIR", root.join("menyooStuff"));
        }
        if let Some(dir) = extra {
            game.env(extra_mods, dir);
        }
    }
    Ok(Some(host))
}

/// An engine and the folders it works with.
pub(crate) struct Engine<'a> {
    /// What the names of its switches start with, such as `COROQ_`.
    pub(crate) prefix: &'static str,
    pub(crate) native: &'a Path,
    pub(crate) program: &'static str,
    /// Holds one folder per console.
    pub(crate) cache: &'a Path,
    /// Its data, logs and the trainer's DLL.
    pub(crate) home: &'a Path,
}

impl Engine<'_> {
    pub(crate) fn data(&self) -> PathBuf {
        self.home.join("data")
    }

    pub(crate) fn command(&self, config: &Config) -> Result<Command> {
        let data = self.data();
        link_saves(
            &data.join(TITLE).join("saves"),
            &config.paths.data_dir.join(TITLE).join("saves"),
        )?;
        let console = config.launch.console.as_str();
        let cache = self.cache.join(console);
        let logs = self.home.join("logs");
        fs::create_dir_all(&cache)?;
        fs::create_dir_all(&logs)?;
        let mut game = crate::platform::command(self.native.join(self.program));
        for (key, _) in std::env::vars_os() {
            if key.to_string_lossy().to_ascii_uppercase().starts_with(self.prefix) {
                game.env_remove(key);
            }
        }
        let name = |switch: &str| format!("{}{switch}", self.prefix);
        game.current_dir(self.native)
            .arg("run")
            .arg(config.paths.game_dir.join(GAME_EXE))
            .args(["--console", console, "--execute", "--", "-skipToIIS"])
            .env(name("GAME_DIR"), &config.paths.game_dir)
            .env(name("DATA_DIR"), &data)
            .env(name("CACHE_DIR"), &cache)
            .env(name("LOG_DIR"), &logs)
            .env(name("DLSS_PATH"), self.native.join("streamline"))
            .env(name("FSR_PATH"), self.native.join("fsr"))
            // Errors come back through the launcher instead of a message box. With
            // this set, the engine leaves save copies at exit to its own launcher.
            .env(name("LAUNCHER"), "1")
            // The look of the trainer and the launcher.
            .env(name("LAUNCHER_DARK"), "1")
            .env(name("SAVE_HISTORY"), "0")
            .env(name("LAUNCHER_RELAUNCHES"), "1")
            .env(name("ALLOCATOR"), "auto")
            // The build's own launcher turns this off for the game as well.
            .env(name("VRAM_SPILL"), "0")
            // Nothing of a session leaves this PC.
            .env(name("AUTO_SEND"), "0")
            .env(name("PIPELINE_SHARE"), "0")
            .env("NO_COLOR", "1")
            .stdin(std::process::Stdio::null())
            .stdout(std::process::Stdio::piped())
            .stderr(std::process::Stdio::piped());
        if config.language != "auto" {
            game.env(name("LANGUAGE"), &config.language);
        }
        if let Some(host) = share_mods(&mut game, self.home, self.home, "LARP_MODS_DIR", config)? {
            game.env(name("LOAD_DLLS"), host);
        }
        Ok(game)
    }
}

#[cfg(windows)]
pub(crate) fn is_engine(program: &Path) -> bool {
    program.file_name().is_some_and(|name| name == coroq::ENGINE || name == bogdy::ENGINE)
}

/// Asks a running game to save and quit. False when it could not be asked.
#[cfg(windows)]
pub(crate) fn signal_quit(program: &Path, pid: u32) -> bool {
    is_engine(program)
        && crate::platform::command(program)
            .args(["--signal-quit", &pid.to_string()])
            .stdin(std::process::Stdio::null())
            .stdout(std::process::Stdio::null())
            .stderr(std::process::Stdio::null())
            .status()
            .is_ok_and(|status| status.success())
}

/// Other versions, and whatever an interrupted download left behind.
fn clear(builds: &Path) -> Result<()> {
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
    archive: impl Read + std::io::Seek,
    target: &Path,
    batch: &runtimes::InstallBatch,
    report: impl Fn(u64, u64),
) -> Result<()> {
    let mut archive = zip::ZipArchive::new(archive).context("Opening the downloaded archive")?;
    let total = archive.len() as u64;
    let mut left = MAX_UNPACKED;
    let mut last = Instant::now();
    for index in 0..archive.len() {
        batch.remaining()?;
        let mut entry = archive.by_index(index)?;
        let name = entry.enclosed_name().context("Unsafe path in the downloaded archive")?;
        let path = target.join(&name);
        if entry.is_dir() {
            fs::create_dir_all(&path)?;
        } else if name != Path::new("CoroqSetup.exe") {
            fs::create_dir_all(path.parent().context("Missing folder")?)?;
            let mut file = fs::File::create(&path)?;
            let mut limited = Read::take(&mut entry, left + 1);
            let bytes = std::io::copy(&mut limited, &mut file)
                .with_context(|| format!("Writing {}", path.display()))?;
            left = left.checked_sub(bytes).context("The downloaded archive is too large")?;
        }
        if last.elapsed() >= Duration::from_millis(100) {
            report(index as u64 + 1, total);
            last = Instant::now();
        }
    }
    Ok(())
}

/// A file of a release and its SHA-256.
pub(crate) type Part = (&'static str, &'static str);

/// The running download of one build.
pub(crate) struct Fetch<'a> {
    pub(crate) name: &'static str,
    pub(crate) batch: &'a runtimes::InstallBatch,
    report: &'a dyn Fn(Progress),
}

impl Fetch<'_> {
    pub(crate) fn file(&self, dir: &Path, (url, sha256): Part, size: u64) -> Result<tempfile::NamedTempFile> {
        self.after(dir, (url, sha256), 0, size)
    }

    fn after(&self, dir: &Path, (url, sha256): Part, before: u64, size: u64) -> Result<tempfile::NamedTempFile> {
        runtimes::fetch(
            |done, _| (self.report)(Progress { installing: false, done: before + done, total: Some(size) }),
            self.name,
            dir,
            url,
            sha256,
            self.batch,
        )
    }

    /// Downloads a release that comes in `parts` and unpacks it as `home/build/<version>`.
    pub(crate) fn release(&self, home: &Path, version: &str, parts: &[Part], size: u64) -> Result<()> {
        let builds = unpacked(home);
        fs::create_dir_all(&builds)?;
        clear(&builds)?;
        let [first, rest @ ..] = parts else { anyhow::bail!("Nothing to download") };
        let mut archive = self.after(&builds, *first, 0, size)?;
        for part in rest {
            let before = std::io::Seek::seek(&mut archive, std::io::SeekFrom::End(0))?;
            let mut part = self.after(&builds, *part, before, size)?;
            std::io::copy(&mut part, &mut archive).context("Putting the download together")?;
        }
        (self.report)(Progress { installing: true, done: 0, total: None });
        let part = tempfile::Builder::new().prefix(".part-").tempdir_in(&builds)?;
        unpack(archive, part.path(), self.batch, |done, total| {
            (self.report)(Progress { installing: true, done, total: Some(total) });
        })?;
        // A virus scanner can hold a new file for a moment.
        let target = builds.join(version);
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
        ensure!(current.is_none(), "Another installation or update is already in progress");
        let batch = runtimes::InstallBatch::lasting(Duration::from_secs(6 * 60 * 60));
        *current = Some(batch.clone());
        Ok((batch, Release(self)))
    }
}

fn vendor() -> Option<u32> {
    crate::hardware::detect().vendor_id
}

#[tauri::command]
pub(crate) async fn build_status() -> Reply<Vec<Status>> {
    async_runtime::spawn_blocking(|| {
        let vendor = vendor();
        Build::ALL.map(|build| build.status(vendor)).into()
    })
    .await
    .map_err(|error| error.to_string())
}

/// Without an error, `installed` tells a finished download from a canceled one.
#[tauri::command]
pub(crate) async fn install_build(app: AppHandle, build: String) -> Reply<Status> {
    async_runtime::spawn_blocking(move || {
        reply((|| {
            let build = Build::of(&build)?;
            let download = app.state::<Download>();
            let (batch, _release) = download.claim()?;
            let report = |progress| {
                let _ = app.emit("build-progress", progress);
            };
            match build.install(&Fetch { name: build.name(), batch: &batch, report: &report }) {
                Err(error) if !error.is::<runtimes::InstallCancelled>() => Err(error),
                _ => Ok(build.status(vendor())),
            }
        })())
    })
    .await
    .map_err(|error| error.to_string())?
}

#[tauri::command]
pub(crate) fn cancel_build(download: State<'_, Download>) {
    if let Some(batch) = &*download.0.lock().unwrap_or_else(|e| e.into_inner()) {
        batch.cancel();
    }
}

/// Only ever what this launcher downloaded and the shader cache made with it.
fn remove(home: &Path) -> Result<()> {
    for folder in [unpacked(home), home.join("cache")] {
        if folder.exists() {
            fs::remove_dir_all(&folder).with_context(|| format!("Removing {}", folder.display()))?;
        }
    }
    Ok(())
}

/// Removes the program and its shader cache. Settings and saves stay.
#[tauri::command]
pub(crate) async fn remove_build(app: AppHandle, build: String) -> Reply<Status> {
    async_runtime::spawn_blocking(move || {
        let state = app.state::<Launcher>();
        let (_operation, _settings) = crate::begin_operation(&state, "Another launcher operation is in progress")?;
        let build = reply(Build::of(&build))?;
        if state.runner.busy() {
            return Err(format!("Stop the game before removing {}", build.name()));
        }
        reply((|| {
            let download = app.state::<Download>();
            let _claimed = download.claim()?;
            remove(&home(build.folder())?)?;
            Ok(build.status(vendor()))
        })())
    })
    .await
    .map_err(|error| error.to_string())?
}

#[cfg(all(test, windows))]
pub(crate) mod tests {
    use super::*;
    use std::io::Write;

    pub(crate) fn archive(files: &[(&str, &str)]) -> std::io::Cursor<Vec<u8>> {
        let mut zip = zip::ZipWriter::new(std::io::Cursor::new(Vec::new()));
        for (name, text) in files {
            zip.start_file(*name, zip::write::SimpleFileOptions::default()).unwrap();
            zip.write_all(text.as_bytes()).unwrap();
        }
        zip.finish().unwrap()
    }

    pub(crate) fn unpack_into(target: &Path, files: &[(&str, &str)]) {
        unpack(archive(files), target, &runtimes::InstallBatch::new(false), |_, _| {}).unwrap();
    }

    pub(crate) fn config(temp: &Path) -> Config {
        let mut config = Config::default();
        config.launch.console = "series-x".into();
        config.paths.game_dir = temp.join("Game & Co");
        config.paths.data_dir = temp.join("data");
        config.paths.larp_exe = temp.join("vodkarus").join("vodkarus.exe");
        config
    }

    pub(crate) fn env(game: &Command, name: &str) -> Option<std::ffi::OsString> {
        game.get_envs().find(|(key, _)| *key == name).and_then(|(_, value)| value).map(ToOwned::to_owned)
    }

    fn command(home: &Path, config: &Config) -> Result<Command> {
        let native = home.join("native");
        Engine { prefix: "TEST_", native: &native, program: "engine.exe", cache: &home.join("cache"), home }.command(config)
    }

    #[test]
    fn saves_are_shared_and_nothing_else() {
        let temp = tempfile::tempdir().unwrap();
        let (home, config) = (temp.path().join("build"), config(temp.path()));
        let real = config.paths.data_dir.join(TITLE).join("saves");
        fs::create_dir_all(&real).unwrap();
        fs::write(real.join("slot"), "kept").unwrap();
        for _ in 0..2 {
            command(&home, &config).unwrap();
        }
        let own = home.join("data").join(TITLE);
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

        // Removing the folder does not follow the link.
        command(&home, &config).unwrap();
        fs::remove_dir_all(&home).unwrap();
        assert_eq!(fs::read_to_string(real.join("slot")).unwrap(), "kept");
    }

    #[test]
    fn a_real_saves_folder_is_never_replaced() {
        let temp = tempfile::tempdir().unwrap();
        let (home, config) = (temp.path().join("build"), config(temp.path()));
        let own = home.join("data").join(TITLE).join("saves");
        fs::create_dir_all(&own).unwrap();
        fs::write(own.join("slot"), "mine").unwrap();
        assert!(command(&home, &config).is_err());
        assert_eq!(fs::read_to_string(own.join("slot")).unwrap(), "mine");
    }

    #[test]
    fn mods_come_from_the_vodkarus_folder() {
        let temp = tempfile::tempdir().unwrap();
        let (home, mut config) = (temp.path().join("build"), config(temp.path()));
        let game = command(&home, &config).unwrap();
        if HOST.is_empty() {
            assert_eq!(env(&game, "TEST_LOAD_DLLS"), None);
            return;
        }
        assert_eq!(fs::read(env(&game, "TEST_LOAD_DLLS").unwrap()).unwrap(), HOST);
        assert_eq!(env(&game, "VODKARUS_HOME").unwrap(), config.paths.larp_exe.parent().unwrap());
        assert_eq!(env(&game, "LARP_NO_MODS"), None);
        config.launch.disable_native_mods = true;
        assert_eq!(env(&command(&home, &config).unwrap(), "LARP_NO_MODS").unwrap(), "1");
    }

    #[test]
    fn menyoo_beside_vodkarus_is_loaded_once() {
        let temp = tempfile::tempdir().unwrap();
        let (home, root) = (temp.path().join("build"), temp.path().join("vodkarus"));
        fs::create_dir_all(&home).unwrap();
        fs::create_dir_all(root.join("mods")).unwrap();
        assert_eq!(place_menyoo(&home, &root, None).unwrap(), None);
        fs::write(root.join("dxgi.dll"), "ReShade").unwrap();
        assert_eq!(place_menyoo(&home, &root, None).unwrap(), None, "another program's file");
        for version in ["one MenyooDX12ProxyMarker", "two MenyooDX12ProxyMarker"] {
            fs::write(root.join("version.dll"), version).unwrap();
            let placed = place_menyoo(&home, &root, None).unwrap().unwrap();
            assert_eq!(placed, home.join("MenyooDX12.dll"));
            assert_eq!(fs::read_to_string(placed).unwrap(), version);
        }
        let extra = temp.path().join("extra");
        fs::create_dir_all(&extra).unwrap();
        fs::write(extra.join("MenyooDX12.dll"), "").unwrap();
        assert_eq!(place_menyoo(&home, &root, Some(&extra)).unwrap(), None);
        fs::write(root.join("mods/MenyooDX12.dll"), "").unwrap();
        assert_eq!(place_menyoo(&home, &root, None).unwrap(), None);

        // The game is told where the copy and its settings are.
        fs::remove_file(root.join("mods/MenyooDX12.dll")).unwrap();
        let mut config = config(temp.path());
        let game = command(&home, &config).unwrap();
        if !HOST.is_empty() {
            assert_eq!(env(&game, "VODKARUS_MENYOO").unwrap(), home.join("MenyooDX12.dll"));
            assert_eq!(env(&game, "MENYOO_DX12_DIR").unwrap(), root.join("menyooStuff"));
        }
        config.launch.disable_native_mods = true;
        assert_eq!(env(&command(&home, &config).unwrap(), "VODKARUS_MENYOO"), None);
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
        let temp = tempfile::tempdir().unwrap();
        let (home, mut config) = (temp.path().join("build"), config(temp.path()));
        config.language = "de".into();
        let game = command(&home, &config).unwrap();
        assert_eq!(env(&game, "TEST_LANGUAGE").unwrap(), "de");
        assert_eq!(PathBuf::from(env(&game, "TEST_CACHE_DIR").unwrap()), home.join("cache").join("series-x"));
        assert_eq!(PathBuf::from(env(&game, "TEST_DATA_DIR").unwrap()), home.join("data"));
        let args: Vec<_> = game.get_args().map(|arg| arg.to_string_lossy().into_owned()).collect();
        assert_eq!(args[0], "run");
        assert_eq!(args[2..], ["--console", "series-x", "--execute", "--", "-skipToIIS"]);
        assert_eq!(game.get_program(), home.join("native").join("engine.exe"));
        assert!(!signal_quit(Path::new("ping.exe"), 1));
    }

    #[test]
    fn victory_bogdy_needs_an_nvidia_card() {
        let mut config = Config::default();
        assert_eq!(Build::selected(&config, Some(NVIDIA)), None);
        for build in [Build::Coroq, Build::Bogdy] {
            config.build = build.id().into();
            assert_eq!(Build::selected(&config, Some(NVIDIA)), Some(build));
        }
        assert_eq!(Build::selected(&config, Some(0x1002)), None);
        assert_eq!(Build::selected(&config, None), None);
        config.build = Build::Original.id().into();
        assert_eq!(Build::selected(&config, Some(0x1002)), None);
    }
}
