use toweloffice_core::document::{Paragraph, Run, WriterDocument};
use toweloffice_core::interop::{export_docx_bytes, import_docx_bytes};

#[test]
fn docx_round_trip_basic() {
    let doc = WriterDocument {
        paragraphs: vec![
            Paragraph {
                style: "Normal".into(),
                runs: vec![Run {
                    text: "Hello DOCX".into(),
                    ..Default::default()
                }],
            },
            Paragraph {
                style: "Normal".into(),
                runs: vec![Run {
                    text: "Second line".into(),
                    ..Default::default()
                }],
            },
        ],
    };
    let bytes = export_docx_bytes(&doc).unwrap();
    let imported = import_docx_bytes(&bytes).unwrap();
    assert_eq!(imported.paragraphs.len(), 2);
    assert!(imported.paragraphs[0].runs[0].text.contains("Hello DOCX"));
}
