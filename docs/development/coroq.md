# The Coroq build

The launcher downloads the official Coroq release for its graphics files and runs `vodkarus-engine.exe` instead of `coroq-engine.exe`. That engine is Coroq's source with the changes in `third-party/coroq/vodkarus-<version>.patch`: the Icarus look, another name and logo (Coroq reserves its own, see its NOTICE), F6 instead of Insert for the advanced panel, and a call that frees the mouse cursor for the trainer.

`apps/vodkarus-host` is loaded by Coroq as a script hook (`COROQ_LOAD_DLLS`). It loads VISE and the mods from the Vodkarus folder and starts the trainer. The launcher carries this DLL and writes it before each start.

## A new engine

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
