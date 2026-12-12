use std::fmt::Write as _;
use std::fs;
use std::path::Path;

use crate::error::Result;

/// Minimal PDF writer foundation. Produces a single-page text PDF.
/// Full layout/pagination is layered on top by the apps/core layout engine.
#[allow(clippy::cast_possible_truncation, clippy::cast_possible_wrap)]
pub fn write_simple_text_pdf(path: &Path, title: &str, lines: &[String]) -> Result<()> {
    // Build a very small, valid PDF 1.4 with Helvetica.
    let mut content = String::new();
    content.push_str("BT\n/F1 16 Tf\n50 800 Td\n");
    let _ = writeln!(content, "({}) Tj", pdf_escape(title));
    content.push_str("/F1 11 Tf\n");
    for (i, line) in lines.iter().enumerate() {
        let y = 770_i32 - (i as i32 * 16);
        if y < 50 {
            break;
        }
        let _ = writeln!(content, "1 0 0 1 50 {y} Tm");
        let _ = writeln!(content, "({}) Tj", pdf_escape(line));
    }
    content.push_str("ET\n");

    let objects: Vec<String> = vec![
        "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n".to_string(),
        "2 0 obj\n<< /Type /Pages /Kids [3 0 R] /Count 1 >>\nendobj\n".to_string(),
        "3 0 obj\n<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 4 0 R >> >> /Contents 5 0 R >>\nendobj\n".to_string(),
        "4 0 obj\n<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>\nendobj\n".to_string(),
        format!("5 0 obj\n<< /Length {} >>\nstream\n{}endstream\nendobj\n", content.len(), content),
    ];

    let mut out: Vec<u8> = Vec::new();
    out.extend_from_slice(b"%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
    let mut offsets: Vec<usize> = vec![0]; // object 0
    for obj in &objects {
        offsets.push(out.len());
        out.extend_from_slice(obj.as_bytes());
    }
    let xref_start = out.len();
    out.extend_from_slice(format!("xref\n0 {}\n", objects.len() + 1).as_bytes());
    out.extend_from_slice(b"0000000000 65535 f \n");
    for off in offsets.iter().skip(1) {
        out.extend_from_slice(format!("{off:010} 00000 n \n").as_bytes());
    }
    out.extend_from_slice(
        format!(
            "trailer\n<< /Size {} /Root 1 0 R >>\nstartxref\n{}\n%%EOF\n",
            objects.len() + 1,
            xref_start
        )
        .as_bytes(),
    );

    fs::write(path, out)?;
    Ok(())
}

fn pdf_escape(s: &str) -> String {
    let mut out = String::new();
    for ch in s.chars() {
        match ch {
            '\\' => out.push_str("\\\\"),
            '(' => out.push_str("\\("),
            ')' => out.push_str("\\)"),
            c if c.is_ascii() && !c.is_control() => out.push(c),
            _ => out.push('?'),
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn writes_pdf() {
        let dir = std::env::temp_dir().join("toweloffice-pdf-test");
        std::fs::create_dir_all(&dir).unwrap();
        let p = dir.join("t.pdf");
        write_simple_text_pdf(&p, "Title", &[String::from("Hello"), String::from("World")])
            .unwrap();
        let bytes = std::fs::read(&p).unwrap();
        assert!(bytes.starts_with(b"%PDF-"));
        let _ = std::fs::remove_file(&p);
    }
}
