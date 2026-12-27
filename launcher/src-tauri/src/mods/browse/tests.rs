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
        let (files, skipped) = unpack(source, "mod.zip", stage.path(), None)?;
        Ok(Prepared { id: id.into(), name: id.into(), repo: format!("o/{id}"), tag: tag.into(), asset: "mod.zip".into(), files, skipped, stage })
    }

    /// A package of a mod the launcher knows by its repository.
    fn install_menu(&self, id: &str, repo: &str, tag: &str, files: &[(&str, &str)]) -> Result<Vec<String>> {
        let mut prepared = self.prepared(id, tag, &[("mods/x.dll", "")])?;
        let mut zip = zip::ZipWriter::new(tempfile::tempfile_in(prepared.stage.path())?);
        for (name, text) in files {
            zip.start_file(*name, zip::write::SimpleFileOptions::default()).unwrap();
            zip.write_all(text.as_bytes()).unwrap();
        }
        let inner = tempfile::tempdir_in(prepared.stage.path())?;
        let roots = Roots::new(&self.config)?;
        (prepared.files, prepared.skipped) = unpack(zip.finish().unwrap(), "m.zip", inner.path(), Menu::of(repo).map(|m| (m, &roots)))?;
        prepared.repo = repo.into();
        let skipped = prepared.skipped.clone();
        apply(&self.base, &self.config, prepared, |_, _| Ok(()))?;
        Ok(skipped)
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
fn menyoo_beside_the_program_is_updated_where_it_is() {
    let pc = Pc::new();
    pc.write("dxgi.dll", "old MenyooDX12ProxyMarker");
    pc.write("menyooStuff/version.txt", "v4.3.2\r\n");
    for (name, text) in [("menyooConfig.ini", "mine"), ("scripts/a.ms", "mine"), ("rvas.json", "r1"), ("Outfits/x.json", "mine")] {
        pc.write(&format!("menyooStuff/{name}"), text);
    }
    let records = known(&pc.base, &pc.config).unwrap();
    assert_eq!(present(&pc.config, &records)["menyoo-dx12"], "v4.3.2");
    assert!(load(&pc.base).unwrap().mods.is_empty(), "only looked at");
    assert!(same_choice(&records.mods["menyoo-dx12"].asset, "Menyoo-DX12-v4.10.0-Windows-x64.zip"));

    let package = [
        ("M/dxgi.dll", "both MenyooDX12ProxyMarker"), ("M/bins/both/MenyooDX12.dll", "mods"), ("M/bins/both/version.dll", "version MenyooDX12ProxyMarker"),
        ("M/bins/trainer/dxgi.dll", "trainer MenyooDX12ProxyMarker"), ("M/menyoo-preview.exe", "no"), ("M/Install-Menyoo.cmd", "no"),
        ("M/config/rvas.json", "no"), ("M/addons/menyoo_chaos_pack.dll", "chaos"), ("M/menyooStuff/version.txt", "v5"),
        ("M/menyooStuff/menyooConfig.ini", "new"), ("M/menyooStuff/scripts/a.ms", "new"), ("M/menyooStuff/scripts/b.ms", "new"),
        ("M/menyooStuff/rvas.json", "r2"), ("M/menyooStuff/languages/de-DE.json", "de"),
    ];
    let repo = "joeplenty/menyoo-dx12";
    let skipped = pc.install_menu("menyoo-dx12", repo, "v5", &package).unwrap();
    assert_eq!(skipped, ["menyoo-preview.exe", "Install-Menyoo.cmd", "addons/menyoo_chaos_pack.dll"]);
    let stuff = |name: &str| pc.text(&format!("menyooStuff/{name}"));
    assert!(pc.text("dxgi.dll").starts_with("both"));
    assert_eq!([stuff("menyooConfig.ini"), stuff("scripts/a.ms"), stuff("Outfits/x.json")], ["mine", "mine", "mine"]);
    assert_eq!([stuff("scripts/b.ms"), stuff("rvas.json"), stuff("rvas.json.bak"), stuff("languages/de-DE.json")], ["new", "r2", "r1", "de"]);
    assert_eq!([stuff("plugins/menyoo_chaos_pack.dll"), stuff("menyoo-preview.exe")], ["-", "-"]);
    assert!(!pc.root.join("mods").exists() && !pc.root.join("scripts").exists());
    assert_eq!(present(&pc.config, &known(&pc.base, &pc.config).unwrap())["menyoo-dx12"], "v5");

    // Another edition, and an addon that was chosen.
    pc.write("menyooStuff/install_mode.txt", "trainer");
    pc.write("menyooStuff/plugins/menyoo_chaos_pack.dll", "old");
    pc.install_menu("menyoo-dx12", repo, "v6", &package).unwrap();
    assert!(pc.text("dxgi.dll").starts_with("trainer") && pc.tidy());
    assert_eq!(stuff("plugins/menyoo_chaos_pack.dll"), "chaos");

    // version.dll is never replaced with a DLL that stands in for another one.
    fs::remove_file(pc.root.join("dxgi.dll")).unwrap();
    pc.write("version.dll", "old MenyooDX12ProxyMarker");
    pc.install_menu("menyoo-dx12", repo, "v7", &package).unwrap();
    assert!(pc.text("version.dll").starts_with("version "));
    assert!(pc.install_menu("menyoo-dx12", repo, "v8", &[("M/bins/both/dxgi.dll", "x")]).is_err());
    assert!(pc.install_menu("menyoo-dx12", repo, "v8", &[("M/dxgi.dll", "x"), ("M/bins/both/version.dll", "x"), ("M/menyooStuff/../../a.dll", "x")]).is_err());
}

#[test]
fn menyoo_goes_into_the_mods_folder_when_it_is_new() {
    let pc = Pc::new();
    pc.install_menu("menyoo-dx12", "joeplenty/menyoo-dx12", "v5", &[
        ("M/dxgi.dll", "both"), ("M/bins/both/MenyooDX12.dll", "mods"), ("M/menyooStuff/version.txt", "v5"),
    ]).unwrap();
    assert_eq!([pc.text("mods/MenyooDX12.dll"), pc.text("mods/menyooStuff/version.txt"), pc.text("dxgi.dll")], ["mods", "v5", "-"]);
}

#[test]
fn mango_brings_its_loader_and_its_tables() {
    let pc = Pc::new();
    pc.write("mods/MangoMenu.asi", "v0.11.1-alpha v1.1.0-beta.24");
    pc.write("mods/ViceHook.dll", "of another");
    pc.write("mods/MangoMenu/settings.ini", "mine");
    pc.write("mods/MangoMenu/loadouts.txt", "mine");
    pc.write("mods/MangoMenu/vehicles.txt", "old");
    assert_eq!(present(&pc.config, &known(&pc.base, &pc.config).unwrap())["mango-menu"], "v1.1.0-beta.24");
    let package = [
        ("INSTALL.md", "x"), ("mods/MangoMenu.asi", "new"), ("mods/ViceHook.dll", "its own"), ("mods/MangoMenu/settings.ini", "new"),
        ("mods/MangoMenu/vehicles.txt", "new"), ("mods/MangoMenu/MangoPreviewCache.exe", "helper"), ("mods/MangoMenu/other.exe", "no"),
    ];
    let install = |tag: &str| pc.install_menu("mango-menu", "Lorkydey/MangoMenu", tag, &package).unwrap();
    pc.write("mods/Kerosene.asi", "needs the other one");
    assert_eq!(install("b1"), ["mods/MangoMenu/other.exe"]);
    assert_eq!(pc.text("mods/ViceHook.dll"), "of another");
    fs::remove_file(pc.root.join("mods/Kerosene.asi")).unwrap();
    install("b2");
    let mango = |name: &str| pc.text(&format!("mods/{name}"));
    assert_eq!([mango("MangoMenu.asi"), mango("ViceHook.dll"), mango("MangoMenu/vehicles.txt")], ["new", "its own", "new"]);
    assert_eq!([mango("MangoMenu/settings.ini"), mango("MangoMenu/loadouts.txt")], ["mine", "mine"]);
    assert_eq!(mango("MangoMenu/MangoPreviewCache.exe"), "helper");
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
        tag_name: "v1".into(), published_at: None, draft: false, prerelease: false, assets: names.iter().map(|n| asset(n)).collect(),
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

/// Updates the menus in a copy of a Vodkarus folder from their real releases:
/// `MENUS_COPY=<folder> cargo test real_menus -- --ignored --nocapture`
#[test]
#[ignore = "downloads the menus"]
fn real_menus() {
    let root = PathBuf::from(std::env::var("MENUS_COPY").expect("MENUS_COPY"));
    let base = tempfile::tempdir().unwrap();
    let mut config = Config::default();
    config.paths.larp_exe = root.join("vodkarus.exe");
    let (listed, offline) = catalogue::load(base.path(), true).unwrap();
    assert!(!offline);
    for (id, installed) in known(base.path(), &config).unwrap().mods {
        let listing = listed.iter().find(|m| m.id == id && m.repo == installed.repo).unwrap();
        let release = release(&installed.repo).unwrap();
        assert_eq!(listing.tag, release.tag_name);
        let choices = choices(&release);
        let asset = choices.iter().find(|a| same_choice(&installed.asset, &a.name)).unwrap();
        let wanted = Wanted { id: &id, name: &installed.name, repo: &installed.repo };
        let prepared = prepare(&config, &wanted, &release, asset, &AtomicBool::new(false), &|_, _| ()).unwrap();
        println!("{id}: {:?} -> {} from {}, {} files, left out {:?}", installed.tag, release.tag_name, asset.name, prepared.files.len(), prepared.skipped);
        apply(base.path(), &config, prepared, |_, _| Ok(())).unwrap();
    }
    println!("now {:?}", present(&config, &known(base.path(), &config).unwrap()));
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
            match unpack(fs::File::open(entry.path()).unwrap(), &name, stage.path(), None) {
                Ok((files, skipped)) => {
                    let top: Vec<_> = files.iter().filter(|f| is_code(&f.record.path)).map(|f| format!("{:?}/{}", f.record.root, f.record.path)).collect();
                    println!("OK   {name}: {} files, {top:?}, left out {skipped:?}", files.len());
                }
                Err(error) => println!("NO   {name}: {error:#}"),
            }
        }
    }
}
