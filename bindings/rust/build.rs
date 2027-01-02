use std::env;
use std::path::{Path, PathBuf};

fn main() {
    println!("cargo:rerun-if-env-changed=SYMCPP_LIB_DIR");
    println!("cargo:rerun-if-env-changed=SYMCPP_LIBRARY");

    let mut dirs: Vec<PathBuf> = Vec::new();
    if let Ok(dir) = env::var("SYMCPP_LIB_DIR") {
        dirs.push(PathBuf::from(dir));
    }
    if let Ok(lib) = env::var("SYMCPP_LIBRARY") {
        if let Some(parent) = Path::new(&lib).parent() {
            dirs.push(parent.to_path_buf());
        }
    }
    if let Ok(manifest) = env::var("CARGO_MANIFEST_DIR") {
        let manifest_dir = PathBuf::from(manifest);
        dirs.push(manifest_dir.join("../../build"));
        dirs.push(manifest_dir.join("../../build/lib"));
    }

    for dir in dirs {
        if dir.exists() {
            println!("cargo:rustc-link-search=native={}", dir.display());
        }
    }
    println!("cargo:rustc-link-lib=dylib=symcpp_c");
}
