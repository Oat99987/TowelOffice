use std::path::PathBuf;
use walkdir::WalkDir;

fn main() {
    // Usage: cargo run -p toweloffice-spec -- check
    let mut args = std::env::args().skip(1);
    match args.next().as_deref() {
        Some("check") => {
            let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../..");
            let corpus = root.join("format/corpus");
            let mut ok = 0usize;
            let mut bad = 0usize;
            for entry in WalkDir::new(&corpus).into_iter().filter_map(Result::ok) {
                let path = entry.path();
                if !path.is_file() {
                    continue;
                }
                let ext = path.extension().and_then(|s| s.to_str()).unwrap_or("");
                if !matches!(ext, "twd" | "tws" | "twl" | "twp" | "twv" | "twdb") {
                    continue;
                }
                match toweloffice_core::container::Package::read_from_path(path) {
                    Ok(pkg) => {
                        println!(
                            "OK  {} ({})",
                            path.display(),
                            pkg.manifest.document_kind.as_str()
                        );
                        ok += 1;
                    }
                    Err(e) => {
                        eprintln!("BAD {}: {e}", path.display());
                        bad += 1;
                    }
                }
            }
            println!("Corpus check: {ok} ok, {bad} bad");
            if bad > 0 {
                std::process::exit(1);
            }
        }
        Some(other) => {
            eprintln!("unknown command: {other}");
            std::process::exit(2);
        }
        None => {
            println!("usage: toweloffice-spec check");
        }
    }
}
