use std::fs;

use toweloffice_core::container::{DocumentKind, Metadata, Package};
use toweloffice_core::formula::{evaluate_formula, Value};
use toweloffice_core::storage::{SqlValue, SqliteStorage, StorageEngine};

#[test]
fn container_round_trip_all_kinds() {
    let kinds = [
        DocumentKind::Writer,
        DocumentKind::Spreadsheet,
        DocumentKind::Slideshow,
        DocumentKind::DesktopPublishing,
        DocumentKind::Vector,
        DocumentKind::Database,
    ];
    let dir = std::env::temp_dir().join("toweloffice-it");
    fs::create_dir_all(&dir).unwrap();
    for kind in kinds {
        let mut pkg = Package::new(kind.clone(), "2026-12-11T00:00:00Z");
        pkg.metadata = Metadata {
            title: format!("{:?}", kind),
            author: "test".into(),
            description: "".into(),
            language: "en".into(),
        };
        let path = dir.join(format!("sample.{}", kind.extension()));
        pkg.write_to_path(&path).unwrap();
        let read = Package::read_from_path(&path).unwrap();
        assert_eq!(read.manifest.document_kind, kind);
        assert_eq!(read.metadata.author, "test");
        fs::remove_file(&path).unwrap();
    }
}

#[test]
fn sqlite_storage_smoke() {
    let db = SqliteStorage::open_in_memory().unwrap();
    db.execute("CREATE TABLE t(id INTEGER PRIMARY KEY, name TEXT)", &[])
        .unwrap();
    db.execute(
        "INSERT INTO t(name) VALUES(?1)",
        &[SqlValue::Text("Alice".into())],
    )
    .unwrap();
    let res = db.query("SELECT name FROM t", &[]).unwrap();
    assert_eq!(res.rows[0][0], SqlValue::Text("Alice".into()));
}

#[test]
fn formula_smoke() {
    let v = evaluate_formula("=SUM(1,2,3)", &|_| None).unwrap();
    assert_eq!(v, Value::Number(6.0));
}
