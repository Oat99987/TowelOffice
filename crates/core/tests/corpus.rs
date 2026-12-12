use std::path::PathBuf;

use toweloffice_core::container::Package;

#[test]
fn opens_all_corpus_files() {
    // Cargo sets CARGO_MANIFEST_DIR for this crate (core).
    let manifest_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let corpus_dir = manifest_dir.join("../../format/corpus");
    assert!(
        corpus_dir.exists(),
        "corpus dir missing: {}",
        corpus_dir.display()
    );

    let mut count = 0usize;
    let mut stack = vec![corpus_dir];
    while let Some(dir) = stack.pop() {
        for entry in std::fs::read_dir(&dir).unwrap() {
            let entry = entry.unwrap();
            let path = entry.path();
            if path.is_dir() {
                stack.push(path);
            } else if path.extension().and_then(|s| s.to_str()) == Some("twd")
                || path.extension().and_then(|s| s.to_str()) == Some("tws")
                || path.extension().and_then(|s| s.to_str()) == Some("twl")
                || path.extension().and_then(|s| s.to_str()) == Some("twp")
                || path.extension().and_then(|s| s.to_str()) == Some("twv")
                || path.extension().and_then(|s| s.to_str()) == Some("twdb")
            {
                let pkg = Package::read_from_path(&path).unwrap_or_else(|e| {
                    panic!("failed to open corpus file {}: {e}", path.display())
                });
                assert!(pkg.manifest.format_major >= 1);
                count += 1;
            }
        }
    }
    assert!(count > 0, "no corpus files found");
}
