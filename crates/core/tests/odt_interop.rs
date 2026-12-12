use toweloffice_core::document::{Paragraph, Run, WriterDocument};
use toweloffice_core::interop::{export_odt_bytes, import_odt_bytes};

#[test]
fn odt_round_trip_basic() {
    let doc = WriterDocument {
        paragraphs: vec![Paragraph {
            style: "Normal".into(),
            runs: vec![Run {
                text: "Hello ODT".into(),
                ..Default::default()
            }],
        }],
    };
    let bytes = export_odt_bytes(&doc).unwrap();
    let imported = import_odt_bytes(&bytes).unwrap();
    assert_eq!(imported.paragraphs.len(), 1);
    assert!(imported.paragraphs[0].runs[0].text.contains("Hello ODT"));
}
