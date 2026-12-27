//! Find, install and update mods from the launcher. All builds load the same
//! folders, so whatever is installed here is the same in each of them.
//!
//! A download is checked against the hash GitHub publishes for it, sorted
//! ([`package`]) and staged beside the mods. Only then do files change, all of
//! them or none.
use std::{
    collections::BTreeMap,
    fs,
    io::{Read, Seek, SeekFrom, Write},
    path::{Path, PathBuf},
    sync::{
        Mutex,
        atomic::{AtomicBool, Ordering},
    },
    time::{Duration, Instant},
};

use anyhow::{Context, Result, bail, ensure};
use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use tauri::{AppHandle, Emitter, Manager, State, async_runtime};

use super::{create_dir, metadata, quit_game, read_optional, runner, updates, vise_config};
use crate::{Launcher, Reply, change_mod, config::Config, reply, settings};

mod catalogue;
mod menus;
mod package;

use menus::Menu;
use package::{File, Root, is_code, is_settings};

const RECORDS: &str = "mod-installs.json";
const MAX_RECORDS: u64 = 16 * 1024 * 1024;
const MAX_DOWNLOAD: u64 = 2 * 1024 * 1024 * 1024;
const STAGE: &str = ".vodkarus-mods-";
/// Several mods bring this loader along. The copy that is there stays.
const SHARED: &str = "vicehook.dll";
const CANCELLED: &str = "Download canceled.";

#[derive(Debug, Serialize, Deserialize)]
struct Records {
    #[serde(default = "on")]
    auto: bool,
    #[serde(default)]
    mods: BTreeMap<String, Installed>,
}

fn on() -> bool {
    true
}

impl Default for Records {
    fn default() -> Self {
        Self { auto: true, mods: BTreeMap::new() }
    }
}

#[derive(Clone, Debug, Serialize, Deserialize)]
struct Installed {
    name: String,
    repo: String,
    tag: String,
    asset: String,
    files: Vec<Record>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
struct Record {
    root: Root,
    path: String,
    sha256: String,
}

fn load(base: &Path) -> Result<Records> {
    read_optional(&base.join(RECORDS), MAX_RECORDS)?
        .map_or_else(|| Ok(Records::default()), |bytes| serde_json::from_slice(&bytes).context("Reading the installed mods"))
}

fn save(base: &Path, records: &Records) -> Result<()> {
    settings::atomic_write(&base.join(RECORDS), &serde_json::to_vec_pretty(records)?).context("Saving the installed mods")
}

/// With the menus that were copied in by hand.
fn known(base: &Path, config: &Config) -> Result<Records> {
    let mut records = load(base)?;
    // Without a Vodkarus folder there is nothing to find.
    if let Ok(roots) = Roots::new(config) {
        menus::adopt(&roots, &mut records)?;
    }
    Ok(records)
}

/// The folders both builds load from.
struct Roots {
    mods: PathBuf,
    plugins: PathBuf,
    scripts: PathBuf,
    /// Menyoo beside `vodkarus.exe` instead of in the mods folder.
    menyoo: Option<PathBuf>,
}

impl Roots {
    fn new(config: &Config) -> Result<Self> {
        let dir = runner(config)?;
        let vise = vise_config(dir)?;
        Ok(Self { mods: dir.join("mods"), plugins: vise.plugins, scripts: vise.scripts, menyoo: super::menyoo_beside(dir).map(|(path, _)| path) })
    }

    fn of(&self, root: Root) -> &Path {
        match root {
            Root::Mods => &self.mods,
            Root::Plugins => &self.plugins,
            Root::Scripts => &self.scripts,
        }
    }

    fn logical(&self, root: Root, path: &str) -> PathBuf {
        if let Some(dll) = self.menyoo.as_ref().filter(|_| root == Root::Mods && menus::beside_menyoo(path)) {
            return menus::in_menyoo(dll, path);
        }
        path.split('/').fold(self.of(root).to_owned(), |full, part| full.join(part))
    }

    /// Where the file is now. A mod that is turned off has another name.
    fn existing(&self, root: Root, path: &str) -> Result<Option<PathBuf>> {
        let plain = self.logical(root, path);
        let mut names = vec![plain.clone()];
        if !path.contains('/') && is_code(path) {
            names.extend(["off", "disabled"].map(|end| plain.with_file_name(format!("{path}.{end}"))));
            if root != Root::Mods {
                names.push(self.of(root).join(".disabled").join(path));
            }
        }
        if self.menyoo.is_some() && root == Root::Mods && menus::beside_menyoo(path) {
            names.push(self.mods.join(path));
        }
        for name in names {
            if metadata(&name)?.is_some_and(|meta| meta.is_file()) {
                return Ok(Some(name));
            }
        }
        Ok(None)
    }
}

/// Files a mod is loaded from, as the Mods page lists them.
fn code_paths(roots: &Roots, files: &[Record]) -> Vec<PathBuf> {
    files
        .iter()
        .filter(|file| !file.path.contains('/') && is_code(&file.path))
        .map(|file| roots.logical(file.root, &file.path))
        .collect()
}

fn hash(mut source: impl Read) -> Result<String> {
    let mut hasher = Sha256::new();
    std::io::copy(&mut source, &mut hasher)?;
    Ok(format!("{:x}", hasher.finalize()))
}

#[derive(Clone, Debug, Deserialize)]
struct Release {
    tag_name: String,
    #[serde(default)]
    published_at: Option<String>,
    draft: bool,
    prerelease: bool,
    assets: Vec<Asset>,
}

#[derive(Clone, Debug, Deserialize)]
struct Asset {
    name: String,
    size: u64,
    #[serde(default)]
    digest: Option<String>,
    browser_download_url: String,
}

fn release(repo: &str) -> Result<Release> {
    let previews = Menu::of(repo) == Some(Menu::Mango);
    let release: Release = if previews {
        menus::newest(&updates::recent_releases(repo)?)?
    } else {
        serde_json::from_slice(&updates::latest_release(repo)?).map_err(|_| anyhow::anyhow!("Invalid release metadata."))?
    };
    ensure!(
        !release.draft
            && (previews || !release.prerelease)
            && (1..=255).contains(&release.tag_name.len())
            && !release.tag_name.chars().any(char::is_control),
        "Invalid release metadata."
    );
    Ok(release)
}

fn words(name: &str) -> Vec<String> {
    name.to_ascii_lowercase().split(|c: char| !c.is_ascii_alphanumeric()).map(ToOwned::to_owned).collect()
}

/// The files of a release that can be a mod for this PC, the likeliest first.
fn choices(release: &Release) -> Vec<&Asset> {
    let mut choices: Vec<(i32, &Asset)> = release
        .assets
        .iter()
        .filter(|asset| {
            let ext = asset.name.rsplit_once('.').map(|(_, ext)| ext.to_ascii_lowercase()).unwrap_or_default();
            matches!(ext.as_str(), "zip" | "dll" | "asi" | "luau")
                && !words(&asset.name)
                    .iter()
                    .any(|w| matches!(w.as_str(), "linux" | "source" | "src" | "sdk" | "server" | "symbols" | "ps5" | "macos"))
        })
        .map(|asset| {
            let points = words(&asset.name)
                .iter()
                .map(|word| match word.as_str() {
                    "vodka" | "vodkarus" => 6,
                    "larp" | "coroq" => 4,
                    "zip" => 2,
                    "asi" => 1,
                    "optional" | "online" | "with" | "loader" | "darner" | "victory" | "pengvin" | "cnf" | "revive" | "kelvaroq" => -4,
                    _ => 0,
                })
                .sum();
            (points, asset)
        })
        .collect();
    choices.sort_by_key(|(points, _)| -points);
    choices.into_iter().map(|(_, asset)| asset).collect()
}

/// `Mod-1.2.0-win64.zip` and `Mod-1.3-win64.zip` are the same choice.
fn same_choice(old: &str, new: &str) -> bool {
    let shape = |name: &str| {
        let mut out = String::new();
        for c in name.to_ascii_lowercase().chars() {
            match c {
                '0'..='9' if out.ends_with('#') => (),
                '0'..='9' => out.push('#'),
                '.' if out.ends_with('#') => (),
                _ => out.push(c),
            }
        }
        out
    };
    shape(old) == shape(new)
}

/// GitHub's own hosts for release files, over one redirect.
fn download(asset: &Asset, folder: &Path, cancel: &AtomicBool, report: &dyn Fn(u64, u64)) -> Result<fs::File> {
    ensure!(asset.size <= MAX_DOWNLOAD, "This download is too large.");
    ensure!(asset.browser_download_url.starts_with("https://github.com/"), "Unexpected download address.");
    let digest = asset
        .digest
        .as_deref()
        .and_then(|digest| digest.strip_prefix("sha256:"))
        .filter(|digest| digest.len() == 64)
        .context("GitHub has no checksum for this file, so it cannot be checked.")?;
    let client = reqwest::blocking::Client::builder()
        .https_only(true)
        .referer(false)
        .redirect(reqwest::redirect::Policy::custom(|attempt| {
            let known = matches!(
                attempt.url().host_str(),
                Some("github.com" | "release-assets.githubusercontent.com" | "objects.githubusercontent.com")
            );
            if known && attempt.previous().len() < 4 { attempt.follow() } else { attempt.error("Unexpected redirect") }
        }))
        .connect_timeout(Duration::from_secs(15))
        .timeout(Duration::from_secs(60 * 60))
        .user_agent(concat!("Vodkarus-Launcher/", env!("CARGO_PKG_VERSION")))
        .build()?;
    let mut response = client.get(&asset.browser_download_url).send()?.error_for_status()?;
    let mut file = tempfile::tempfile_in(folder)?;
    let mut hasher = Sha256::new();
    let (mut done, mut last) = (0_u64, Instant::now());
    let mut buffer = vec![0; 128 * 1024];
    report(0, asset.size);
    loop {
        ensure!(!cancel.load(Ordering::Relaxed), CANCELLED);
        let read = response.read(&mut buffer)?;
        if read == 0 {
            break;
        }
        done += read as u64;
        ensure!(done <= asset.size, "The download is not the expected file. Nothing was changed.");
        hasher.update(&buffer[..read]);
        file.write_all(&buffer[..read])?;
        if last.elapsed() >= Duration::from_millis(100) {
            report(done, asset.size);
            last = Instant::now();
        }
    }
    ensure!(
        done == asset.size && format!("{:x}", hasher.finalize()).eq_ignore_ascii_case(digest),
        "The download is not the expected file. Nothing was changed."
    );
    file.seek(SeekFrom::Start(0))?;
    Ok(file)
}

struct Staged {
    record: Record,
    file: PathBuf,
}

/// A checked download, ready to be put in place.
struct Prepared {
    id: String,
    name: String,
    repo: String,
    tag: String,
    asset: String,
    files: Vec<Staged>,
    skipped: Vec<String>,
    /// Gone with the download itself, wherever this ends.
    stage: tempfile::TempDir,
}

fn runs_on_vise(mut source: impl Read) -> Result<bool> {
    let mut bytes = Vec::new();
    source.by_ref().take(64 * 1024 * 1024).read_to_end(&mut bytes)?;
    bytes.make_ascii_lowercase();
    Ok(bytes.windows(13).any(|part| part == b"vise_core.dll"))
}

/// Sorts a download and unpacks what belongs to the mod.
fn unpack(mut source: fs::File, asset: &str, stage: &Path, menu: Option<(Menu, &Roots)>) -> Result<(Vec<Staged>, Vec<String>)> {
    let zip = asset.to_ascii_lowercase().ends_with(".zip");
    let mut archive = if zip { Some(zip::ZipArchive::new(source.try_clone()?).context("Opening the download")?) } else { None };
    let names = match &mut archive {
        Some(archive) => (0..archive.len())
            .map(|index| {
                let entry = archive.by_index_raw(index)?;
                Ok((entry.name()?.into_owned(), entry.size()))
            })
            .collect::<Result<Vec<_>>>()?,
        None => vec![(asset.to_owned(), source.metadata()?.len())],
    };
    let shared = std::cell::RefCell::new(archive);
    let plan = || {
        package::plan(&names, |index| match &mut *shared.borrow_mut() {
            Some(archive) => runs_on_vise(archive.by_index(index)?),
            None => runs_on_vise(&source),
        })
    };
    let package::Plan { files, skipped } = match menu {
        Some((menu, roots)) => menu.plan(roots, &names, plan)?,
        None => plan()?,
    };
    let mut archive = shared.into_inner();
    source.seek(SeekFrom::Start(0))?;
    let mut staged = Vec::with_capacity(files.len());
    for (number, File { index, root, path }) in files.into_iter().enumerate() {
        let target = stage.join(number.to_string());
        let mut out = fs::File::options().read(true).write(true).create_new(true).open(&target)?;
        let size = names[index].1;
        // One byte more shows an entry that is larger than it says.
        let copied = match &mut archive {
            Some(archive) => std::io::copy(&mut archive.by_index(index)?.take(size + 1), &mut out),
            None => std::io::copy(&mut source, &mut out),
        }
        .with_context(|| format!("Unpacking {path}"))?;
        ensure!(copied == size, "Unexpected size of {path}");
        out.seek(SeekFrom::Start(0))?;
        let sha256 = hash(&out)?;
        staged.push(Staged { record: Record { root, path, sha256 }, file: target });
    }
    Ok((staged, skipped))
}

/// What an interrupted launcher left behind.
fn clear_stages(dir: &Path) {
    for entry in fs::read_dir(dir).into_iter().flatten().flatten() {
        if entry.file_name().to_string_lossy().starts_with(STAGE) && metadata(&entry.path()).is_ok_and(|m| m.is_some_and(|m| m.is_dir())) {
            let _ = fs::remove_dir_all(entry.path());
        }
    }
}

struct Wanted<'a> {
    id: &'a str,
    name: &'a str,
    repo: &'a str,
}

fn prepare(config: &Config, wanted: &Wanted, release: &Release, asset: &Asset, cancel: &AtomicBool, report: &dyn Fn(u64, u64)) -> Result<Prepared> {
    let dir = runner(config)?;
    // The same drive as the mods, so that putting files in place is a rename.
    let stage = tempfile::Builder::new().prefix(STAGE).tempdir_in(dir)?;
    let source = download(asset, stage.path(), cancel, report)?;
    let roots = Roots::new(config)?;
    let (files, skipped) = unpack(source, &asset.name, stage.path(), Menu::of(wanted.repo).map(|menu| (menu, &roots)))?;
    Ok(Prepared {
        id: wanted.id.into(),
        name: wanted.name.into(),
        repo: wanted.repo.into(),
        tag: release.tag_name.clone(),
        asset: asset.name.clone(),
        files,
        skipped,
        stage,
    })
}

/// Moves files one by one and puts everything back if one of them fails.
struct Swap<'a> {
    stage: &'a Path,
    /// Where a file was put, and what stood there before.
    done: Vec<(PathBuf, Option<PathBuf>)>,
}

impl Swap<'_> {
    fn put(&mut self, new: Option<&Path>, target: &Path) -> Result<()> {
        let closed = || format!("Changing {}. Close the game and try again.", target.display());
        create_dir(target.parent().context("Missing parent folder")?)?;
        let old = if metadata(target)?.is_some() {
            let backup = self.stage.join(format!("old-{}", self.done.len()));
            fs::rename(target, &backup).with_context(closed)?;
            Some(backup)
        } else {
            None
        };
        self.done.push((target.to_owned(), old));
        if let Some(new) = new {
            fs::rename(new, target).with_context(closed)?;
        }
        Ok(())
    }

    fn undo(self) {
        for (target, old) in self.done.into_iter().rev() {
            let _ = fs::remove_file(&target);
            if let Some(old) = old {
                let _ = fs::rename(old, &target);
            }
        }
    }
}

/// Settings the player changed stay as they are.
fn keeps(existing: &Path, new: &Record, before: Option<&Record>) -> Result<bool> {
    if new.root == Root::Mods && new.path.eq_ignore_ascii_case(SHARED) {
        return Ok(before.is_none());
    }
    if !is_settings(&new.path) {
        return Ok(false);
    }
    let current = hash(fs::File::open(existing)?)?;
    Ok(before.is_none_or(|before| before.sha256 != current))
}

fn apply(base: &Path, config: &Config, prepared: Prepared, vise: impl Fn(&Config, bool) -> Result<()>) -> Result<()> {
    let mut records = load(base)?;
    let uses = |root| prepared.files.iter().any(|file| file.record.root == root);
    if uses(Root::Plugins) || uses(Root::Scripts) {
        vise(config, uses(Root::Scripts))?;
    }
    let roots = Roots::new(config)?;
    let before = records.mods.get(&prepared.id).map(|m| m.files.clone()).unwrap_or_default();
    let menu = Menu::of(&prepared.repo);
    let same = |a: &Record, b: &Record| a.root == b.root && a.path.eq_ignore_ascii_case(&b.path);
    let mut swap = Swap { stage: prepared.stage.path(), done: Vec::new() };
    let mut files = Vec::with_capacity(prepared.files.len());
    let result = (|| {
        for new in &prepared.files {
            let old = before.iter().find(|old| same(old, &new.record));
            let existing = roots.existing(new.record.root, &new.record.path)?;
            if let Some(existing) = &existing
                && match menu {
                    Some(menu) => menu.keeps(&roots, &new.record.path),
                    None => keeps(existing, &new.record, old)?,
                }
            {
                // Remember the settings this mod came with, never the player's.
                if old.is_some() {
                    files.push(new.record.clone());
                }
                continue;
            }
            let target = existing.unwrap_or_else(|| roots.logical(new.record.root, &new.record.path));
            if menu.is_some_and(|menu| menu.backs_up(&new.record.path)) && target.is_file() {
                let _ = fs::copy(&target, target.with_added_extension("bak"));
            }
            swap.put(Some(&new.file), &target)?;
            files.push(new.record.clone());
        }
        // What the new version no longer has.
        for old in before.iter().filter(|old| !prepared.files.iter().any(|new| same(old, &new.record))) {
            if !owned_by_others(&records, &prepared.id, old)
                && let Some(path) = roots.existing(old.root, &old.path)?
                && (is_code(&old.path) || hash(fs::File::open(&path)?)? == old.sha256)
            {
                swap.put(None, &path)?;
            }
        }
        let (gone, now) = (code_paths(&roots, &before), code_paths(&roots, &files));
        records.mods.insert(
            prepared.id.clone(),
            Installed { name: prepared.name.clone(), repo: prepared.repo.clone(), tag: prepared.tag.clone(), asset: prepared.asset.clone(), files },
        );
        save(base, &records)?;
        // Only for the Mods page. A broken file of links must not undo the mod.
        let _ = updates::record(base, &gone, None);
        let _ = updates::record(base, &now, Some((&prepared.repo, &prepared.tag)));
        Ok(())
    })();
    if result.is_err() {
        swap.undo();
    }
    result
}

fn owned_by_others(records: &Records, id: &str, file: &Record) -> bool {
    records
        .mods
        .iter()
        .any(|(other, m)| other != id && m.files.iter().any(|f| f.root == file.root && f.path.eq_ignore_ascii_case(&file.path)))
}

/// Settings the player changed stay, for the next time the mod is installed.
fn remove(base: &Path, config: &Config, id: &str) -> Result<()> {
    let mut records = known(base, config)?;
    let installed = records.mods.get(id).context("This mod is not installed.")?.clone();
    let dir = runner(config)?;
    let roots = Roots::new(config)?;
    let stage = tempfile::Builder::new().prefix(STAGE).tempdir_in(dir)?;
    let mut swap = Swap { stage: stage.path(), done: Vec::new() };
    let result = (|| {
        for file in &installed.files {
            if !owned_by_others(&records, id, file)
                && let Some(path) = roots.existing(file.root, &file.path)?
                && (!is_settings(&file.path) || hash(fs::File::open(&path)?)? == file.sha256)
            {
                swap.put(None, &path)?;
            }
        }
        records.mods.remove(id);
        save(base, &records)
    })();
    if result.is_err() {
        swap.undo();
        return result;
    }
    let _ = updates::record(base, &code_paths(&roots, &installed.files), None);
    for file in &installed.files {
        let full = roots.logical(file.root, &file.path);
        // Fails on folders that still hold something.
        for folder in full.ancestors().skip(1).take(file.path.matches('/').count()) {
            let _ = fs::remove_dir(folder);
        }
    }
    Ok(())
}

/// Mods whose main files are gone are not installed any more, whoever removed them.
fn present(config: &Config, records: &Records) -> BTreeMap<String, String> {
    let Ok(roots) = Roots::new(config) else { return BTreeMap::new() };
    records
        .mods
        .iter()
        .filter(|(_, m)| {
            let mut code = m.files.iter().filter(|f| is_code(&f.path) && !f.path.eq_ignore_ascii_case(SHARED)).peekable();
            if code.peek().is_some() {
                code.any(|f| roots.existing(f.root, &f.path).is_ok_and(|path| path.is_some()))
            } else {
                m.files.iter().any(|f| roots.existing(f.root, &f.path).is_ok_and(|path| path.is_some()))
            }
        })
        .map(|(id, m)| (id.clone(), m.tag.clone()))
        .collect()
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Browser {
    mods: Vec<catalogue::Listing>,
    /// The site is unreachable. This is the list from last time.
    offline: bool,
    auto_update: bool,
    /// Installed mods with their version.
    installed: BTreeMap<String, String>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Choice {
    name: String,
    size: u64,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Offer {
    tag: String,
    files: Vec<Choice>,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Review {
    tag: String,
    asset: String,
    /// Where each file goes, shown before anything changes.
    files: Vec<ReviewFile>,
    skipped: Vec<String>,
    adds_vise: bool,
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ReviewFile {
    root: Root,
    path: String,
    exists: bool,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Outcome {
    id: String,
    name: String,
    tag: String,
    error: Option<String>,
}

#[derive(Default)]
pub struct Work {
    ready: Mutex<Option<Prepared>>,
    /// One download at a time.
    busy: Mutex<()>,
    cancel: AtomicBool,
}

#[derive(Clone, Serialize)]
struct Progress<'a> {
    name: &'a str,
    done: u64,
    total: u64,
}

fn reporter<'a>(app: &'a AppHandle, name: &'a str) -> impl Fn(u64, u64) + 'a {
    move |done, total| {
        let _ = app.emit("mod-progress", Progress { name, done, total });
    }
}

async fn blocking<T: Send + 'static>(work: impl FnOnce() -> Reply<T> + Send + 'static) -> Reply<T> {
    async_runtime::spawn_blocking(work).await.map_err(|error| error.to_string())?
}

fn listed(base: &Path, id: &str) -> Result<catalogue::Listing> {
    catalogue::load(base, false)?.0.into_iter().find(|m| m.id == id).context("This mod is no longer listed.")
}

fn browser(base: &Path, config: &Config, refresh: bool) -> Result<Browser> {
    let (mods, offline) = catalogue::load(base, refresh)?;
    let records = known(base, config)?;
    Ok(Browser { mods, offline, auto_update: records.auto, installed: present(config, &records) })
}

#[tauri::command]
pub async fn browse_mods(state: State<'_, Launcher>, config: Config, refresh: bool) -> Reply<Browser> {
    let base = state.base.clone();
    blocking(move || reply(browser(&base, &config, refresh))).await
}

#[tauri::command]
pub async fn mod_offer(state: State<'_, Launcher>, id: String) -> Reply<Offer> {
    let base = state.base.clone();
    blocking(move || {
        reply((|| {
            let release = release(&listed(&base, &id)?.repo)?;
            let files: Vec<_> = choices(&release).into_iter().map(|a| Choice { name: a.name.clone(), size: a.size }).collect();
            ensure!(!files.is_empty(), "This release has no file the launcher can install. Open the mod's page.");
            Ok(Offer { tag: release.tag_name, files })
        })())
    })
    .await
}

#[tauri::command]
pub async fn review_mod(app: AppHandle, config: Config, id: String, asset: String) -> Reply<Review> {
    blocking(move || {
        reply((|| {
            let base = app.state::<Launcher>().base.clone();
            let work = app.state::<Work>();
            let _busy = work.busy.try_lock().map_err(|_| anyhow::anyhow!("Another mod is being downloaded."))?;
            work.cancel.store(false, Ordering::Relaxed);
            *work.ready.lock().unwrap() = None;
            clear_stages(runner(&config)?);
            let listing = listed(&base, &id)?;
            let release = release(&listing.repo)?;
            let chosen = choices(&release).into_iter().find(|a| a.name == asset).context("This release changed. Try again.")?;
            let wanted = Wanted { id: &listing.id, name: &listing.name, repo: &listing.repo };
            let prepared = prepare(&config, &wanted, &release, chosen, &work.cancel, &reporter(&app, &listing.name))?;
            let review = review(&config, &prepared)?;
            *work.ready.lock().unwrap() = Some(prepared);
            Ok(review)
        })())
    })
    .await
}

fn review(config: &Config, prepared: &Prepared) -> Result<Review> {
    let roots = Roots::new(config)?;
    let uses = |root| prepared.files.iter().any(|file| file.record.root == root);
    Ok(Review {
        tag: prepared.tag.clone(),
        asset: prepared.asset.clone(),
        files: prepared
            .files
            .iter()
            .map(|file| {
                let Record { root, path, .. } = &file.record;
                Ok(ReviewFile { root: *root, path: path.clone(), exists: roots.existing(*root, path)?.is_some() })
            })
            .collect::<Result<_>>()?,
        skipped: prepared.skipped.clone(),
        adds_vise: (uses(Root::Plugins) || uses(Root::Scripts)) && quit_game::vise_missing(config, uses(Root::Scripts))?,
    })
}

/// Puts the reviewed download in place.
#[tauri::command]
pub async fn install_mod(app: AppHandle, config: Config, id: String) -> Reply<()> {
    blocking(move || {
        let state = app.state::<Launcher>();
        let work = app.state::<Work>();
        change_mod(&state, || {
            let ready = work.ready.lock().unwrap().take_if(|p| p.id == id);
            apply(&state.base, &config, ready.context("This release changed. Try again.")?, quit_game::add_vise)
        })
    })
    .await
}

#[tauri::command]
pub async fn remove_mod(state: State<'_, Launcher>, config: Config, id: String) -> Reply<()> {
    let state = state.inner().clone();
    blocking(move || change_mod(&state, || remove(&state.base, &config, &id))).await
}

#[tauri::command]
pub fn cancel_mod_download(work: State<'_, Work>) {
    work.cancel.store(true, Ordering::Relaxed);
}

#[tauri::command]
pub fn set_mod_auto_update(state: State<'_, Launcher>, enabled: bool) -> Reply<()> {
    change_mod(&state, || {
        let mut records = load(&state.base)?;
        records.auto = enabled;
        save(&state.base, &records)
    })
}

/// Brings installed mods to their latest release. With `automatic`, only if
/// the player left automatic updates on. Downloads never hold up Play.
#[tauri::command]
pub async fn update_mods(app: AppHandle, config: Config, automatic: bool) -> Reply<Vec<Outcome>> {
    blocking(move || {
        reply((|| {
            let state = app.state::<Launcher>().inner().clone();
            let work = app.state::<Work>();
            let records = known(&state.base, &config)?;
            if (automatic && !records.auto) || records.mods.is_empty() || state.runner.busy() {
                return Ok(Vec::new());
            }
            let Ok(_busy) = work.busy.try_lock() else { return Ok(Vec::new()) };
            work.cancel.store(false, Ordering::Relaxed);
            let present = present(&config, &records);
            // The list already names the newest versions, so this asks GitHub
            // only about mods that changed.
            let (listed, _) = catalogue::load(&state.base, !automatic)?;
            let mut outcomes = Vec::new();
            for (id, installed) in records.mods.iter().filter(|(id, _)| present.contains_key(*id)) {
                let Some(listing) = listed.iter().find(|m| m.id == *id && m.repo == installed.repo) else { continue };
                if listing.tag == installed.tag {
                    continue;
                }
                let result = update(&app, &state, &config, id, installed, &work.cancel);
                let error = match result {
                    Ok(None) => continue,
                    Ok(Some(tag)) => {
                        outcomes.push(Outcome { id: id.clone(), name: installed.name.clone(), tag, error: None });
                        continue;
                    }
                    Err(error) => format!("{error:#}"),
                };
                let stop = error == CANCELLED;
                outcomes.push(Outcome { id: id.clone(), name: installed.name.clone(), tag: listing.tag.clone(), error: Some(error) });
                if stop {
                    break;
                }
            }
            Ok(outcomes)
        })())
    })
    .await
}

fn update(app: &AppHandle, state: &Launcher, config: &Config, id: &str, installed: &Installed, cancel: &AtomicBool) -> Result<Option<String>> {
    let release = release(&installed.repo)?;
    if release.tag_name == installed.tag {
        return Ok(None);
    }
    let choices = choices(&release);
    let asset = match choices[..] {
        [only] => only,
        _ => choices
            .into_iter()
            .find(|asset| same_choice(&installed.asset, &asset.name))
            .context("The new release has other files. Install it again to choose one.")?,
    };
    let wanted = Wanted { id, name: &installed.name, repo: &installed.repo };
    let prepared = prepare(config, &wanted, &release, asset, cancel, &reporter(app, &installed.name))?;
    let tag = prepared.tag.clone();
    match change_mod(state, || apply(&state.base, config, prepared, quit_game::add_vise)) {
        Ok(()) => Ok(Some(tag)),
        Err(error) => bail!(error),
    }
}

#[tauri::command]
pub async fn open_mod_page(state: State<'_, Launcher>, id: String) -> Reply<()> {
    let base = state.base.clone();
    blocking(move || reply((|| crate::platform::open(format!("https://github.com/{}", listed(&base, &id)?.repo).as_ref()))())).await
}

#[cfg(test)]
mod tests;
