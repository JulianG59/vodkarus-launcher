fn main() {
    let target = std::env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    if target != "windows" {
        return;
    }
    let files = [
        "cpp/src/core/shvi_core.cpp",
        "cpp/src/platform/win32_host.cpp",
        "cpp/src/platform/win32_dx12.cpp",
        "cpp/src/nod_menu/nod_menu.cpp",
        "cpp/src/nod_menu/nod_ui.cpp",
        "cpp/src/vodkarus_embed.cpp",
    ];
    let mut build = cc::Build::new();
    build
        .cpp(true)
        .std("c++20")
        .define("SHVI_STATIC", None)
        .define("VODKARUS_EMBED", None)
        .define("WIN32_LEAN_AND_MEAN", None)
        .define("NOMINMAX", None)
        .flag_if_supported("/EHsc")
        .flag_if_supported("/utf-8")
        .flag_if_supported("/bigobj")
        .warnings(false);
    for f in files {
        build.file(f);
        println!("cargo:rerun-if-changed={f}");
    }
    println!("cargo:rerun-if-changed=cpp");
    build.compile("vodkarus_trainer");
    for lib in ["d3d12", "dxgi", "d3dcompiler", "gdi32", "user32", "psapi", "xinput", "ole32", "shell32", "advapi32"] {
        println!("cargo:rustc-link-lib={lib}");
    }
}
