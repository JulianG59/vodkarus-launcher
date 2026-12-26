use super::*;
use std::io::Cursor;

struct Pc {
    _temp: tempfile::TempDir,
    base: PathBuf,
    root: PathBuf,
    config: Config,
}

impl Pc {
    fn new() -> Self {
        let temp = tempfile::tempdir().unwrap();
        let (base, root) = (temp.path().join("settings"), temp.path().join("runner"));
        fs::create_dir_all(&base).unwrap();
        fs::create_dir_all(&root).unwrap();
        let mut config = Config::default();
        config.paths.larp_exe = root.join("vodkarus.exe");
        fs::write(&config.paths.larp_exe, []).unwrap();
        Self { _temp: temp, base, root, config }
    }

    fn prepared(&self, id: &str, tag: &str, files: &[(&str, &str)]) -> Result<Prepared> {
        let mut zip = zip::ZipWriter::new(Cursor::new(Vec::new()));
        for (name, text) in files {
            zip.start_file(*name, zip::write::SimpleFileOptions::default()).unwrap();
            zip.write_all(text.as_bytes()).unwrap();
        }
        let stage = tempfile::Builder::new().prefix(STAGE).tempdir_in(&self.root)?;
        let mut source = tempfile::tempfile_in(stage.path())?;
        source.write_all(&zip.finish().unwrap().into_inner())?;
        source.seek(SeekFrom::Start(0))?;
        let (files, skipped) = unpack(source, "mod.zip", stage.path())?;
        Ok(Prepared { id: id.into(), name: id.into(), repo: format!("o/{id}"), tag: tag.into(), asset: "mod.zip".into(), files, skipped, stage })
    }

    fn install(&self, id: &str, tag: &str, files: &[(&str, &str)]) -> Result<()> {
        apply(&self.base, &self.config, self.prepared(id, tag, files)?, |_, _| Ok(()))
    }

    fn text(&self, path: &str) -> String {
        fs::read_to_string(self.root.join(path)).unwrap_or_else(|_| "-".into())
    }

    fn write(&self, path: &str, text: &str) {
        fs::create_dir_all(self.root.join(path).parent().unwrap()).unwrap();
        fs::write(self.root.join(path), text).unwrap();
    }

    /// Nothing is left of downloads and backups.
    fn tidy(&self) -> bool {
        fs::read_dir(&self.root).unwrap().flatten().all(|e| !e.file_name().to_string_lossy().starts_with(STAGE))
    }
}

#[test]
fn an_update_replaces_the_mod_and_keeps_what_the_player_changed() {
    let pc = Pc::new();
    pc.install("hud", "v1", &[
        ("mods/hud.asi", "one"), ("mods/hud.ini", "a=1"), ("mods/hud/new.ini", "b=1"), ("mods/hud/old.dat", "x"), ("install.bat", "no"),
    ]).unwrap();
    assert_eq!((pc.text("mods/hud.asi"), pc.text("install.bat")), ("one".into(), "-".into()));
    // Turned off, with changed settings.
    fs::rename(pc.root.join("mods/hud.asi"), pc.root.join("mods/hud.asi.disabled")).unwrap();
    pc.write("mods/hud.ini", "a=mine");
    pc.install("hud", "v2", &[("mods/hud.asi", "two"), ("mods/hud.ini", "a=2"), ("mods/hud/new.ini", "b=2")]).unwrap();
    assert_eq!((pc.text("mods/hud.asi"), pc.text("mods/hud.asi.disabled")), ("-".into(), "two".into()));
    assert_eq!((pc.text("mods/hud.ini"), pc.text("mods/hud/new.ini")), ("a=mine".into(), "b=2".into()));
    assert_eq!(pc.text("mods/hud/old.dat"), "-");
    // Still the player's after yet another version.
    pc.install("hud", "v3", &[("mods/hud.asi", "3"), ("mods/hud.ini", "a=3"), ("mods/hud/new.ini", "b=2")]).unwrap();
    assert_eq!(pc.text("mods/hud.ini"), "a=mine");
    let records = load(&pc.base).unwrap();
    assert_eq!(present(&pc.config, &records)["hud"], "v3");
    assert!(pc.tidy());

    remove(&pc.base, &pc.config, "hud").unwrap();
    assert_eq!((pc.text("mods/hud.asi.disabled"), pc.text("mods/hud.ini")), ("-".into(), "a=mine".into()));
    assert!(!pc.root.join("mods/hud").exists() && pc.root.join("mods").exists());
    assert!(load(&pc.base).unwrap().mods.is_empty() && pc.tidy());
}

#[test]
fn a_failed_change_leaves_everything_as_it_was() {
    let pc = Pc::new();
    pc.install("m", "v1", &[("mods/a.dll", "a1"), ("mods/b.dll", "b1")]).unwrap();
    // A folder in the way of a new file.
    fs::create_dir_all(pc.root.join("mods/c.dll/x")).unwrap();
    let update = pc.prepared("m", "v2", &[("mods/a.dll", "a2"), ("mods/c.dll", "c2")]).unwrap();
    fs::remove_file(&update.files[1].file).unwrap();
    assert!(apply(&pc.base, &pc.config, update, |_, _| Ok(())).is_err());
    assert_eq!((pc.text("mods/a.dll"), pc.text("mods/b.dll")), ("a1".into(), "b1".into()));
    assert!(pc.root.join("mods/c.dll/x").exists());
    assert_eq!(load(&pc.base).unwrap().mods["m"].tag, "v1");
    assert!(pc.tidy());
}

#[test]
fn a_shared_loader_is_not_replaced_or_taken_away() {
    let pc = Pc::new();
    pc.write("mods/ViceHook.dll", "mine");
    pc.install("a", "v1", &[("mods/a.asi", "a"), ("mods/ViceHook.dll", "from a")]).unwrap();
    assert_eq!(pc.text("mods/ViceHook.dll"), "mine");
    remove(&pc.base, &pc.config, "a").unwrap();
    assert_eq!(pc.text("mods/ViceHook.dll"), "mine");
    fs::remove_file(pc.root.join("mods/ViceHook.dll")).unwrap();
    pc.install("b", "v1", &[("mods/b.asi", "b"), ("mods/ViceHook.dll", "b1")]).unwrap();
    pc.install("b", "v2", &[("mods/b.asi", "b"), ("mods/ViceHook.dll", "b2")]).unwrap();
    assert_eq!(pc.text("mods/ViceHook.dll"), "b2");
}

#[test]
fn mods_for_vise_ask_for_it_first() {
    let pc = Pc::new();
    let asked = std::cell::Cell::new(None);
    let mod_ = pc.prepared("s", "v1", &[("scripts/s.luau", "s"), ("scripts/lib/t.luau", "t")]).unwrap();
    assert!(review(&pc.config, &mod_).unwrap().adds_vise);
    apply(&pc.base, &pc.config, mod_, |_, scripts| { asked.set(Some(scripts)); Ok(()) }).unwrap();
    assert_eq!((asked.get(), pc.text("scripts/lib/t.luau")), (Some(true), "t".into()));
    let mod_ = pc.prepared("p", "v1", &[("p.asi", "uses VISE_core.dll")]).unwrap();
    assert!(apply(&pc.base, &pc.config, mod_, |_, _| bail!("no VISE")).is_err());
    assert_eq!(pc.text("plugins/p.asi"), "-");
}

fn asset(name: &str) -> Asset {
    Asset { name: name.into(), size: 1, digest: None, browser_download_url: String::new() }
}

#[test]
fn the_likeliest_file_comes_first_and_updates_keep_the_choice() {
    let release = |names: &[&str]| Release {
        tag_name: "v1".into(), draft: false, prerelease: false, assets: names.iter().map(|n| asset(n)).collect(),
    };
    let first = |names: &[&str]| choices(&release(names)).first().map(|a| a.name.clone());
    assert_eq!(first(&["Kerosene-0.15-victory-darner.zip", "Kerosene-0.15-larp.zip", "SHA256SUMS.txt"]).unwrap(), "Kerosene-0.15-larp.zip");
    assert_eq!(first(&["mod-source.zip", "mod-linux.zip", "Setup.exe"]), None);
    assert_eq!(first(&["radio.asi", "radio.dll", "radio.zip"]).unwrap(), "radio.zip");
    assert!(same_choice("Mod-1.2.0-larp.zip", "Mod-1.10-larp.zip"));
    assert!(same_choice("mod_v9.dll", "mod_v10.dll") && same_choice("mod.asi", "mod.asi"));
    assert!(!same_choice("Mod-1.2-larp.zip", "Mod-1.2-darner.zip"));
}

#[test]
fn downloads_need_a_checksum_and_the_right_host() {
    let temp = tempfile::tempdir().unwrap();
    let run = |url: &str, digest: Option<&str>| {
        let asset = Asset { browser_download_url: url.into(), digest: digest.map(Into::into), ..asset("a.zip") };
        download(&asset, temp.path(), &AtomicBool::new(true), &|_, _| ()).unwrap_err().to_string()
    };
    assert!(run("https://github.com.evil.example/a.zip", None).contains("address"));
    assert!(run("https://github.com/o/a/releases/download/v1/a.zip", None).contains("checksum"));
    assert!(run("https://github.com/o/a/releases/download/v1/a.zip", Some("md5:00")).contains("checksum"));
}

/// Real packages, if a folder of them is given: `MODS_SAMPLE=<folder> cargo test sample -- --ignored --nocapture`
#[test]
#[ignore = "needs downloaded mods"]
fn sample_packages() {
    let folder = std::env::var("MODS_SAMPLE").expect("MODS_SAMPLE");
    for entry in fs::read_dir(folder).unwrap().flatten() {
        let name = entry.file_name().into_string().unwrap();
        if name.ends_with(".zip") {
            let stage = tempfile::tempdir().unwrap();
            match unpack(fs::File::open(entry.path()).unwrap(), &name, stage.path()) {
                Ok((files, skipped)) => {
                    let top: Vec<_> = files.iter().filter(|f| is_code(&f.record.path)).map(|f| format!("{:?}/{}", f.record.root, f.record.path)).collect();
                    println!("OK   {name}: {} files, {top:?}, left out {skipped:?}", files.len());
                }
                Err(error) => println!("NO   {name}: {error:#}"),
            }
        }
    }
}
