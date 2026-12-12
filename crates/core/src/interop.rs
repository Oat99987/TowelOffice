use quick_xml::events::Event;
use quick_xml::{Reader, XmlVersion};
use std::io::{Cursor, Read, Write};
use zip::write::SimpleFileOptions;

use crate::document::{Paragraph, Run, WriterDocument};
use crate::error::{CoreError, Result};

/// Minimal ODT text extractor/importer (best-effort).
/// Supports paragraph and span text nodes from content.xml.
pub fn import_odt_bytes(bytes: &[u8]) -> Result<WriterDocument> {
    let mut archive = zip::ZipArchive::new(Cursor::new(bytes))?;
    let mut content = String::new();
    {
        let mut file = archive
            .by_name("content.xml")
            .map_err(|_| CoreError::InvalidContainer("ODT missing content.xml".into()))?;
        file.read_to_string(&mut content)?;
    }
    parse_odt_content(&content)
}

fn parse_odt_content(xml: &str) -> Result<WriterDocument> {
    let mut reader = Reader::from_str(xml);
    reader.config_mut().trim_text(false);
    let mut buf = Vec::new();
    let mut doc = WriterDocument::default();
    let mut cur_para: Option<Paragraph> = None;
    let mut cur_text = String::new();
    let mut in_para = false;

    loop {
        match reader.read_event_into(&mut buf) {
            Ok(Event::Start(e)) => {
                let n = e.name().as_ref().to_string();
                if n == "text:p" || n == "text:h" {
                    in_para = true;
                    cur_para = Some(Paragraph {
                        style: "Normal".into(),
                        runs: Vec::new(),
                    });
                    cur_text.clear();
                }
            }
            Ok(Event::End(e)) => {
                let n = e.name().as_ref().to_string();
                if n == "text:p" || n == "text:h" {
                    if let Some(mut p) = cur_para.take() {
                        if !cur_text.is_empty() {
                            p.runs.push(Run {
                                text: cur_text.clone(),
                                ..Default::default()
                            });
                            cur_text.clear();
                        }
                        if p.runs.is_empty() {
                            p.runs.push(Run {
                                text: String::new(),
                                ..Default::default()
                            });
                        }
                        doc.paragraphs.push(p);
                    }
                    in_para = false;
                }
            }
            Ok(Event::Text(t)) => {
                if in_para {
                    let s = quick_xml::escape::unescape(&t.xml_content(XmlVersion::Explicit1_0))
                        .unwrap_or_default()
                        .to_string();
                    cur_text.push_str(&s);
                }
            }
            Ok(Event::Eof) => break,
            Err(e) => return Err(CoreError::Xml(e)),
            _ => {}
        }
        buf.clear();
    }
    if doc.paragraphs.is_empty() {
        doc.paragraphs.push(Paragraph {
            style: "Normal".into(),
            runs: vec![Run {
                text: String::new(),
                ..Default::default()
            }],
        });
    }
    Ok(doc)
}

/// Export a `WriterDocument` to a minimal ODT.
pub fn export_odt_bytes(doc: &WriterDocument) -> Result<Vec<u8>> {
    let mut buf = Cursor::new(Vec::new());
    {
        let mut zip = zip::ZipWriter::new(&mut buf);
        let stored =
            SimpleFileOptions::default().compression_method(zip::CompressionMethod::Stored);
        let def = SimpleFileOptions::default().compression_method(zip::CompressionMethod::Deflated);
        zip.start_file("mimetype", stored)?;
        zip.write_all(b"application/vnd.oasis.opendocument.text")?;

        zip.start_file("content.xml", def)?;
        let mut body = String::from(
            r#"<?xml version="1.0" encoding="UTF-8"?>
<office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0"
 xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0">
<office:body><office:text>"#,
        );
        for para in &doc.paragraphs {
            body.push_str("<text:p>");
            for run in &para.runs {
                body.push_str(&xml_escape(&run.text));
            }
            body.push_str("</text:p>");
        }
        body.push_str("</office:text></office:body></office:document-content>");
        zip.write_all(body.as_bytes())?;

        zip.start_file("manifest.rdf", def)?;
        zip.write_all(b"<?xml version=\"1.0\" encoding=\"utf-8\"?><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"></rdf:RDF>")?;
        zip.add_directory("META-INF/", def)?;
        zip.start_file("META-INF/manifest.xml", def)?;
        zip.write_all(br#"<?xml version="1.0" encoding="UTF-8"?>
<manifest:manifest xmlns:manifest="urn:oasis:names:tc:opendocument:xmlns:manifest:1.0">
  <manifest:file-entry manifest:full-path="/" manifest:version="1.3" manifest:media-type="application/vnd.oasis.opendocument.text"/>
  <manifest:file-entry manifest:full-path="content.xml" manifest:media-type="text/xml"/>
</manifest:manifest>"#)?;
        zip.finish()?;
    }
    Ok(buf.into_inner())
}

/// Minimal DOCX text extractor/importer (best-effort).
pub fn import_docx_bytes(bytes: &[u8]) -> Result<WriterDocument> {
    let mut archive = zip::ZipArchive::new(Cursor::new(bytes))?;
    let mut content = String::new();
    {
        let mut file = archive
            .by_name("word/document.xml")
            .map_err(|_| CoreError::InvalidContainer("DOCX missing word/document.xml".into()))?;
        file.read_to_string(&mut content)?;
    }
    parse_docx_document(&content)
}

fn parse_docx_document(xml: &str) -> Result<WriterDocument> {
    let mut reader = Reader::from_str(xml);
    reader.config_mut().trim_text(false);
    let mut buf = Vec::new();
    let mut doc = WriterDocument::default();
    let mut cur_para: Option<Paragraph> = None;
    let mut cur_text = String::new();
    let mut in_para = false;
    let mut in_text = false;

    loop {
        match reader.read_event_into(&mut buf) {
            Ok(Event::Start(e) | Event::Empty(e)) => {
                let n = e.name().as_ref().to_string();
                match n.as_str() {
                    "w:p" => {
                        in_para = true;
                        cur_para = Some(Paragraph {
                            style: "Normal".into(),
                            runs: Vec::new(),
                        });
                        cur_text.clear();
                    }
                    "w:t" => {
                        in_text = true;
                    }
                    _ => {}
                }
            }
            Ok(Event::End(e)) => {
                let n = e.name().as_ref().to_string();
                match n.as_str() {
                    "w:p" => {
                        if let Some(mut p) = cur_para.take() {
                            if !cur_text.is_empty() {
                                p.runs.push(Run {
                                    text: cur_text.clone(),
                                    ..Default::default()
                                });
                                cur_text.clear();
                            }
                            if p.runs.is_empty() {
                                p.runs.push(Run {
                                    text: String::new(),
                                    ..Default::default()
                                });
                            }
                            doc.paragraphs.push(p);
                        }
                        in_para = false;
                    }
                    "w:t" => {
                        in_text = false;
                    }
                    _ => {}
                }
            }
            Ok(Event::Text(t)) => {
                if in_para && in_text {
                    let s = quick_xml::escape::unescape(&t.xml_content(XmlVersion::Explicit1_0))
                        .unwrap_or_default()
                        .to_string();
                    cur_text.push_str(&s);
                }
            }
            Ok(Event::Eof) => break,
            Err(e) => return Err(CoreError::Xml(e)),
            _ => {}
        }
        buf.clear();
    }
    if doc.paragraphs.is_empty() {
        doc.paragraphs.push(Paragraph {
            style: "Normal".into(),
            runs: vec![Run {
                text: String::new(),
                ..Default::default()
            }],
        });
    }
    Ok(doc)
}

/// Export a `WriterDocument` to a minimal DOCX.
pub fn export_docx_bytes(doc: &WriterDocument) -> Result<Vec<u8>> {
    let mut buf = Cursor::new(Vec::new());
    {
        let mut zip = zip::ZipWriter::new(&mut buf);
        let def = SimpleFileOptions::default().compression_method(zip::CompressionMethod::Deflated);
        zip.start_file("[Content_Types].xml", def)?;
        zip.write_all(br#"<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
  <Default Extension="xml" ContentType="application/xml"/>
  <Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/>
</Types>"#)?;
        zip.add_directory("_rels/", def)?;
        zip.start_file("_rels/.rels", def)?;
        zip.write_all(br#"<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/>
</Relationships>"#)?;
        zip.add_directory("word/", def)?;
        zip.start_file("word/document.xml", def)?;
        let mut body = String::from(
            r#"<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body>"#,
        );
        for para in &doc.paragraphs {
            body.push_str("<w:p><w:r><w:t xml:space=\"preserve\">");
            for run in &para.runs {
                body.push_str(&xml_escape(&run.text));
            }
            body.push_str("</w:t></w:r></w:p>");
        }
        body.push_str(
            r#"<w:sectPr><w:pgSz w:w="11906" w:h="16838"/></w:sectPr></w:body></w:document>"#,
        );
        zip.write_all(body.as_bytes())?;
        zip.finish()?;
    }
    Ok(buf.into_inner())
}

fn xml_escape(s: &str) -> String {
    s.replace('&', "&amp;")
        .replace('<', "&lt;")
        .replace('>', "&gt;")
        .replace('"', "&quot;")
        .replace('\'', "&apos;")
}
