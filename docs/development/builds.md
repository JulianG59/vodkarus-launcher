# The other builds

`launcher/src-tauri/src/builds.rs` holds what Coroq and Victory Bogdy have in common (Tequila is different, see below): they come from the same source and take the same switches as `COROQ_*` and `BOGDY_*`. `apps/vodkarus-host` is loaded by both as a script hook (`COROQ_LOAD_DLLS`, `BOGDY_LOAD_DLLS`). It loads VISE and the mods from the Vodkarus folder and starts the trainer. The launcher carries this DLL and writes it before each start.

Menyoo is usually `dxgi.dll` or `version.dll` beside `vodkarus.exe`, where an engine in another folder never finds it. The launcher recognizes it by its `MenyooDX12ProxyMarker` export and writes a copy named `MenyooDX12.dll` into the folder of the build (`VODKARUS_MENYOO`). Under that name it hooks into the running game instead of standing in for a Windows DLL. `MENYOO_DX12_DIR` keeps its settings in the original `menyooStuff`. It redirects `GetAsyncKeyState` as well, so `engine_input.rs` takes that import back.

## Victory Bogdy

The official engine runs unchanged (`bogdy.rs`). Some things follow from that:

- **Its shaders belong to one folder.** The engine's file name, its full path and its digests are part of the key of every prepared pipeline. Never copy, rename or rebuild an engine that has shaders. An installation by its own launcher (`%LOCALAPPDATA%\VIctoryBogdy-NVIDIA\config.json`) therefore starts in place, with the cache folder and `graphics.json` its launcher uses. To check that nothing is prepared again, run the engine with the environment of `Home::command` and `precompile --check --console series-x --manifest <cqm>` and with `BOGDY_PRECOMPILE_SCOPE=essential`: it should report 0. Without that scope, the check deletes `precompile-complete.txt` when it finds work.
- **It knows nothing of the trainer.** `apps/vodkarus-host/src/engine_input.rs` redirects two imports of the engine, so that it gives the mouse back while the trainer is open and leaves Insert to the trainer.
- **Victory Original** is the same start without the trainer (`VODKARUS_TRAINER=0`) and with the language, warm-up and memory limits from its launcher's settings. It does not go through `bogdy-cli launch`, which clears `BOGDY_LOAD_DLLS` and uses the saves of its own data folder. Never link those saves: they are the player's.
- **A new version** needs new values for `VERSION`, `DOWNLOAD_SIZE` and `PARTS` in `bogdy.rs`. They come from the release's `.sha256` list. Check the switches against `Product.Configure` in its launcher.

Its NOTICE grants no right to its names or logo, so the launcher names it only to say what it starts.

## Tequila

An installed Tequila starts in place (`tequila.rs`): `tequila.exe run <title> --execute`, with `LARP_*` variables and with what `tequila.json` says about the version and the resolution. Nothing is written into its folder.

- **Saves:** its data folder is one of ours (`%LOCALAPPDATA%\Vodkarus\tequila\data`), in which `saves` is a link to the saves of Vodkarus. Its `settings.ini` is copied there once. The cache folder stays the one of the installation, so no shaders are prepared again.
- **Mods:** Tequila has no script hook, but reads one more mods folder (`LARP_MODS_DIR`). That folder holds only `vodkarus_host.dll`, which loads the mods of Vodkarus from `DllMain` (`VODKARUS_ATTACH=1`). That keeps every mod in its own folder, beside its files.
- **The native version is a larger program.** It is the title converted, with 24 KB added at its end for the import table. VISE before 1.2 and some of its plugins compare the size in the header with the original, and Tequila shows the original size only while its mods load. `hand_over_image` shows it until VISE has found the title, then the real one while VISE prepares (it needs the import table), then the original one for the plugins.
- **It passes itself off as the outer `tequila.exe`** while it loads mods: `current_exe` is wrong there, `QueryFullProcessImageNameW` is right.
- **Two VISE cannot run together.** Tequila starts one beside its `tequila.exe` before all mods, so ours stays out then.
- **Stopping:** the game is a child of the outer `tequila.exe`. Closing its window lets it save, ending the outer program ends both.

## Coroq

The launcher downloads the official Coroq release for its graphics files and runs `vodkarus-engine.exe` instead of `coroq-engine.exe`. That engine is Coroq's source with the changes in `third-party/coroq/vodkarus-<version>.patch`: the Icarus look, another name and logo (Coroq reserves its own, see its NOTICE), F6 instead of Insert for the advanced panel, and a call that frees the mouse cursor for the trainer.

### A new engine

1. Unpack the source of the Coroq release and apply the patch: `git apply vodkarus-<version>.patch`.
2. `bash engine/pgo/build.sh`. Without its profile, the engine is about a fifth slower. The first build in another folder is refused, because the names in the profile are those of the PC it was recorded on. Fit them once with the `llvm-profdata` of the same toolchain (`rustup component add llvm-tools`), then build again:

   ```text
   llvm-profdata merge --text engine/pgo/coroq.profdata -o profile.txt
   python -I engine/pgo/rename.py profile.txt engine/target/x86_64-pc-windows-msvc/release/pgo-build.json fitted.txt
   llvm-profdata merge fitted.txt -o fitted.profdata
   COROQ_PGO_PROFILE=fitted.profdata COROQ_PGO_MAX_MISMATCH=20 bash engine/pgo/build.sh
   ```

   The report should name only functions the patch changes (15 in 1.5.1, in the menu, the start screen, the script hook and the mouse).
3. Zip `coroq-engine.exe` as `vodkarus-engine.exe`, together with LICENSE and NOTICE, into `vodkarus-engine-<version>.zip`. Zip the patched source into `vodkarus-engine-<version>-source.zip`.
4. Set `ENGINE_URL`, `ENGINE_SHA256` and `ENGINE_SIZE` in `launcher/src-tauri/src/coroq.rs`, then build the release.
5. Attach both zips to the release that `ENGINE_URL` names. The GPL asks for the source beside the program.
