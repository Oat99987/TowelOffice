//! Spreadsheet interchange: minimal, dependency-light XLSX and ODS readers/writers.
//!
//! These routines intentionally emit and accept the smallest valid package for
//! the subset of spreadsheet features `TowelOffice` stores in its document model:
//! sheets with text, numeric, boolean, and empty cells. No macros, no external
//! links, no network references.
#![allow(clippy::uninlined_format_args)]
#![allow(clippy::too_many_lines)]
#![allow(clippy::format_push_string)]
#![allow(clippy::format_collect)]

use std::collections::BTreeMap;
use std::io::{Cursor, Read, Write};

use quick_xml::events::Event;
use quick_xml::{Reader, XmlVersion};
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipArchive, ZipWriter};

use crate::document::{Cell, CellValue, Sheet, SpreadsheetDocument};
use crate::error::{CoreError, Result};

fn options(deflate: bool) -> SimpleFileOptions {
    let method = if deflate {
        CompressionMethod::Deflated
    } else {
        CompressionMethod::Stored
    };
    SimpleFileOptions::default().compression_method(method)
}

fn add_stored<W: Write + std::io::Seek>(
    zip: &mut ZipWriter<W>,
    name: &str,
    data: &[u8],
) -> Result<()> {
    zip.start_file(name, options(false))?;
    zip.write_all(data)?;
    Ok(())
}

fn add_deflated<W: Write + std::io::Seek>(
    zip: &mut ZipWriter<W>,
    name: &str,
    data: &[u8],
) -> Result<()> {
    zip.start_file(name, options(true))?;
    zip.write_all(data)?;
    Ok(())
}

fn xml_escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    for c in s.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&apos;"),
            _ => out.push(c),
        }
    }
    out
}

fn column_name(mut index: u32) -> String {
    // 0 -> A, 25 -> Z, 26 -> AA ...
    let mut chars = Vec::new();
    loop {
        chars.push((b'A' + (index % 26) as u8) as char);
        if index < 26 {
            break;
        }
        index = index / 26 - 1;
    }
    chars.iter().rev().collect()
}

fn cell_ref(cell: &Cell) -> String {
    format!("{}{}", column_name(cell.col), cell.row + 1)
}

// ---------------------------------------------------------------------------
// XLSX
// ---------------------------------------------------------------------------

fn xlsx_cell_xml(cell: &Cell) -> String {
    let r = cell_ref(cell);
    if let Some(formula) = cell.formula.as_deref().and_then(|f| f.strip_prefix('=')) {
        let formula = xml_escape(formula);
        return match &cell.value {
            CellValue::Text(t) => format!(
                "<c r=\"{r}\" t=\"str\"><f>{formula}</f><v>{}</v></c>",
                xml_escape(t)
            ),
            CellValue::Number(n) if n.is_finite() => {
                format!("<c r=\"{r}\"><f>{formula}</f><v>{n}</v></c>")
            }
            CellValue::Bool(b) => format!(
                "<c r=\"{r}\" t=\"b\"><f>{formula}</f><v>{}</v></c>",
                u8::from(*b)
            ),
            CellValue::Empty | CellValue::Number(_) => {
                format!("<c r=\"{r}\"><f>{formula}</f></c>")
            }
        };
    }
    match &cell.value {
        CellValue::Empty => String::new(),
        CellValue::Text(t) => format!(
            "<c r=\"{r}\" t=\"inlineStr\"><is><t xml:space=\"preserve\">{}</t></is></c>",
            xml_escape(t)
        ),
        CellValue::Number(n) => {
            if n.is_finite() {
                format!("<c r=\"{r}\"><v>{n}</v></c>")
            } else {
                String::new()
            }
        }
        CellValue::Bool(b) => format!("<c r=\"{r}\" t=\"b\"><v>{}</v></c>", u8::from(*b)),
    }
}

fn xlsx_sheet_xml(sheet: &Sheet) -> String {
    let mut rows: Vec<Vec<&Cell>> = vec![Vec::new(); sheet.rows as usize];
    for cell in &sheet.cells {
        if (cell.row as usize) < rows.len() {
            rows[cell.row as usize].push(cell);
        }
    }
    let mut body = String::new();
    for (idx, cells) in rows.iter_mut().enumerate() {
        if cells.is_empty() {
            continue;
        }
        cells.sort_by_key(|c| c.col);
        body.push_str(&format!("<row r=\"{}\">", idx + 1));
        for cell in cells {
            body.push_str(&xlsx_cell_xml(cell));
        }
        body.push_str("</row>");
    }
    format!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\
<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">\
<sheetData>{body}</sheetData></worksheet>"
    )
}

/// Write a minimal XLSX workbook from a spreadsheet document.
pub fn export_xlsx_bytes(doc: &SpreadsheetDocument) -> Result<Vec<u8>> {
    let mut buffer = Cursor::new(Vec::new());
    let mut zip = ZipWriter::new(&mut buffer);

    let content_types = format!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\
<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">\
<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>\
<Default Extension=\"xml\" ContentType=\"application/xml\"/>\
<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>\
{}</Types>",
        (0..doc.sheets.len())
            .map(|i| format!(
                "<Override PartName=\"/xl/worksheets/sheet{}.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>",
                i + 1
            ))
            .collect::<String>()
    );
    add_deflated(&mut zip, "[Content_Types].xml", content_types.as_bytes())?;

    let root_rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\
<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">\
<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>\
</Relationships>";
    add_deflated(&mut zip, "_rels/.rels", root_rels.as_bytes())?;

    let sheets_xml: String = doc
        .sheets
        .iter()
        .enumerate()
        .map(|(i, s)| {
            format!(
                "<sheet name=\"{}\" sheetId=\"{}\" r:id=\"rId{}\"/>",
                xml_escape(&s.name),
                i + 1,
                i + 1
            )
        })
        .collect();
    let workbook = format!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\
<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" \
xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">\
<sheets>{sheets_xml}</sheets></workbook>"
    );
    add_deflated(&mut zip, "xl/workbook.xml", workbook.as_bytes())?;

    let mut workbook_rels = String::from(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\
<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">",
    );
    for i in 0..doc.sheets.len() {
        workbook_rels.push_str(&format!(
            "<Relationship Id=\"rId{}\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet{}.xml\"/>",
            i + 1,
            i + 1
        ));
    }
    workbook_rels.push_str("</Relationships>");
    add_deflated(
        &mut zip,
        "xl/_rels/workbook.xml.rels",
        workbook_rels.as_bytes(),
    )?;

    for (i, sheet) in doc.sheets.iter().enumerate() {
        let xml = xlsx_sheet_xml(sheet);
        add_deflated(
            &mut zip,
            &format!("xl/worksheets/sheet{}.xml", i + 1),
            xml.as_bytes(),
        )?;
    }

    zip.finish()?;
    Ok(buffer.into_inner())
}

// ---------------------------------------------------------------------------
// ODS
// ---------------------------------------------------------------------------

fn ods_cell_xml(cell: &Cell) -> String {
    match &cell.value {
        CellValue::Empty => String::new(),
        CellValue::Text(t) => format!(
            "<table:table-cell office:value-type=\"string\"><text:p>{}</text:p></table:table-cell>",
            xml_escape(t)
        ),
        CellValue::Number(n) => {
            if n.is_finite() {
                format!(
                    "<table:table-cell office:value-type=\"float\" office:value=\"{n}\"><text:p>{n}</text:p></table:table-cell>"
                )
            } else {
                "<table:table-cell/>".to_string()
            }
        }
        CellValue::Bool(b) => format!(
            "<table:table-cell office:value-type=\"boolean\" office:boolean-value=\"{}\"><text:p>{}</text:p></table:table-cell>",
            if *b { "true" } else { "false" },
            if *b { "TRUE" } else { "FALSE" }
        ),
    }
}

fn ods_sheet_xml(sheet: &Sheet) -> String {
    let rows_count = sheet.rows.max(1) as usize;
    let mut rows: Vec<Vec<&Cell>> = vec![Vec::new(); rows_count];
    for cell in &sheet.cells {
        if (cell.row as usize) < rows.len() {
            rows[cell.row as usize].push(cell);
        }
    }
    let mut body = String::new();
    for cells in &mut rows {
        body.push_str("<table:table-row>");
        if cells.is_empty() {
            body.push_str("<table:table-cell/>");
        } else {
            cells.sort_by_key(|c| c.col);
            let mut cursor = 0u32;
            for cell in cells.iter() {
                while cursor < cell.col {
                    body.push_str("<table:table-cell/>");
                    cursor += 1;
                }
                body.push_str(&ods_cell_xml(cell));
                cursor += 1;
            }
        }
        body.push_str("</table:table-row>");
    }
    format!(
        "<table:table table:name=\"{}\">{body}</table:table>",
        xml_escape(&sheet.name)
    )
}

/// Write a minimal `OpenDocument` Spreadsheet package.
pub fn export_ods_bytes(doc: &SpreadsheetDocument) -> Result<Vec<u8>> {
    let mut buffer = Cursor::new(Vec::new());
    let mut zip = ZipWriter::new(&mut buffer);

    // The mimetype entry must be first and stored uncompressed.
    add_stored(
        &mut zip,
        "mimetype",
        b"application/vnd.oasis.opendocument.spreadsheet",
    )?;

    let sheets_xml: String = doc.sheets.iter().map(ods_sheet_xml).collect();
    let content = format!(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\
<office:document-content \
xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" \
xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" \
xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" \
xmlns:officeooo=\"http://openoffice.org/2009/office\" \
office:version=\"1.2\">\
<office:body><office:spreadsheet>{sheets_xml}</office:spreadsheet></office:body>\
</office:document-content>"
    );
    add_deflated(&mut zip, "content.xml", content.as_bytes())?;

    let manifest = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\
<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">\
<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>\
<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/>\
</manifest:manifest>";
    add_deflated(&mut zip, "META-INF/manifest.xml", manifest.as_bytes())?;

    zip.finish()?;
    Ok(buffer.into_inner())
}

// ---------------------------------------------------------------------------
// Import helpers
// ---------------------------------------------------------------------------

fn read_entry(archive: &mut ZipArchive<Cursor<Vec<u8>>>, name: &str) -> Result<String> {
    let mut file = archive
        .by_name(name)
        .map_err(|_| CoreError::InvalidContainer(format!("missing entry: {name}")))?;
    let mut text = String::new();
    file.read_to_string(&mut text)?;
    Ok(text)
}

fn xml_unescape(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    let mut chars = s.chars().peekable();
    while let Some(c) = chars.next() {
        if c != '&' {
            out.push(c);
            continue;
        }
        let mut entity = String::new();
        while let Some(&next) = chars.peek() {
            chars.next();
            if next == ';' {
                break;
            }
            entity.push(next);
            if entity.len() > 10 {
                break;
            }
        }
        match entity.as_str() {
            "amp" => out.push('&'),
            "lt" => out.push('<'),
            "gt" => out.push('>'),
            "quot" => out.push('"'),
            "apos" => out.push('\''),
            other => {
                out.push('&');
                out.push_str(other);
                out.push(';');
            }
        }
    }
    out
}

fn attr_value(e: &quick_xml::events::BytesStart<'_>, key: &str) -> Option<String> {
    for attr in e.attributes().flatten() {
        if attr.key.as_ref() == key {
            return Some(xml_unescape(&attr.value));
        }
    }
    None
}

fn parse_column_index(letters: &str) -> Option<u32> {
    let mut col: u32 = 0;
    for ch in letters.chars() {
        if !ch.is_ascii_uppercase() {
            return None;
        }
        col = col
            .checked_mul(26)?
            .checked_add((ch as u32) - ('A' as u32) + 1)?;
    }
    Some(col.saturating_sub(1))
}

fn parse_cell_reference(reference: &str) -> Option<(u32, u32)> {
    let split = reference.find(|c: char| c.is_ascii_digit())?;
    let (letters, digits) = reference.split_at(split);
    let col = parse_column_index(letters)?;
    let row: u32 = digits.parse().ok()?;
    Some((row.saturating_sub(1), col))
}

fn parse_shared_strings(xml: &str) -> Vec<String> {
    let mut reader = Reader::from_str(xml);
    reader.config_mut().trim_text(false);
    let mut buf = Vec::new();
    let mut strings = Vec::new();
    let mut current = String::new();
    let mut in_si = false;
    let mut in_t = false;
    loop {
        match reader.read_event_into(&mut buf) {
            Ok(Event::Start(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "si" {
                    in_si = true;
                    current.clear();
                } else if in_si && name == "t" {
                    in_t = true;
                }
            }
            Ok(Event::End(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "si" {
                    strings.push(current.clone());
                    current.clear();
                    in_si = false;
                } else if name == "t" {
                    in_t = false;
                }
            }
            Ok(Event::Text(t)) => {
                if in_t {
                    current.push_str(
                        &quick_xml::escape::unescape(&t.xml_content(XmlVersion::Explicit1_0))
                            .unwrap_or_default(),
                    );
                }
            }
            Ok(Event::Empty(e)) => {
                if in_si && e.name().as_ref() == "t" {
                    // empty text node
                }
            }
            Ok(Event::Eof) | Err(_) => break,
            _ => {}
        }
        buf.clear();
    }
    strings
}

fn xlsx_sheet_cells(xml: &str, shared: &[String]) -> Vec<Cell> {
    let mut reader = Reader::from_str(xml);
    reader.config_mut().trim_text(false);
    let mut buf = Vec::new();
    let mut cells = Vec::new();

    let mut current: Option<(u32, u32)> = None;
    let mut cell_type = String::new();
    let mut value_text = String::new();
    let mut inline_text = String::new();
    let mut in_v = false;
    let mut in_t = false;

    loop {
        match reader.read_event_into(&mut buf) {
            Ok(Event::Start(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "c" {
                    let r = attr_value(&e, "r").unwrap_or_default();
                    current = parse_cell_reference(&r);
                    cell_type = attr_value(&e, "t").unwrap_or_default();
                    value_text.clear();
                    inline_text.clear();
                } else if name == "v" {
                    in_v = true;
                } else if name == "t" && cell_type == "inlineStr" {
                    in_t = true;
                }
            }
            Ok(Event::End(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "c" {
                    if let Some((row, col)) = current.take() {
                        let value = if cell_type == "inlineStr" {
                            CellValue::Text(inline_text.clone())
                        } else if cell_type == "b" {
                            CellValue::Bool(value_text.trim() == "1")
                        } else if cell_type == "s" {
                            let idx: usize = value_text.trim().parse().unwrap_or(usize::MAX);
                            CellValue::Text(shared.get(idx).cloned().unwrap_or_default())
                        } else if value_text.trim().is_empty() {
                            CellValue::Empty
                        } else {
                            match value_text.trim().parse::<f64>() {
                                Ok(n) => CellValue::Number(n),
                                Err(_) => CellValue::Text(value_text.clone()),
                            }
                        };
                        cells.push(Cell {
                            row,
                            col,
                            value,
                            formula: None,
                            format: None,
                        });
                    }
                } else if name == "v" {
                    in_v = false;
                } else if name == "t" {
                    in_t = false;
                }
            }
            Ok(Event::Text(t)) => {
                let content = t.xml_content(XmlVersion::Explicit1_0);
                let decoded = quick_xml::escape::unescape(&content).unwrap_or_default();
                if in_v {
                    value_text.push_str(&decoded);
                } else if in_t {
                    inline_text.push_str(&decoded);
                }
            }
            Ok(Event::Eof) | Err(_) => break,
            _ => {}
        }
        buf.clear();
    }
    cells
}

struct SheetRef {
    name: String,
    rid: String,
}

/// Read a minimal XLSX workbook. Supports multiple sheets, inline/shared
/// strings, numbers, and booleans; ignores styles and formulas.
pub fn import_xlsx_bytes(bytes: &[u8]) -> Result<SpreadsheetDocument> {
    let mut archive = ZipArchive::new(Cursor::new(bytes.to_vec()))?;

    let workbook = read_entry(&mut archive, "xl/workbook.xml").unwrap_or_default();
    let rels = read_entry(&mut archive, "xl/_rels/workbook.xml.rels").unwrap_or_default();
    let shared = read_entry(&mut archive, "xl/sharedStrings.xml")
        .map(|xml| parse_shared_strings(&xml))
        .unwrap_or_default();

    // relationship id -> target
    let mut rel_map: BTreeMap<String, String> = BTreeMap::new();
    {
        let mut reader = Reader::from_str(&rels);
        let mut buf = Vec::new();
        loop {
            match reader.read_event_into(&mut buf) {
                Ok(Event::Start(e) | Event::Empty(e)) => {
                    if e.name().as_ref() == "Relationship" {
                        if let (Some(id), Some(target)) =
                            (attr_value(&e, "Id"), attr_value(&e, "Target"))
                        {
                            rel_map.insert(id, target);
                        }
                    }
                }
                Ok(Event::Eof) | Err(_) => break,
                _ => {}
            }
            buf.clear();
        }
    }

    let mut sheet_refs: Vec<SheetRef> = Vec::new();
    {
        let mut reader = Reader::from_str(&workbook);
        let mut buf = Vec::new();
        loop {
            match reader.read_event_into(&mut buf) {
                Ok(Event::Start(e) | Event::Empty(e)) => {
                    if e.name().as_ref() == "sheet" {
                        let name = attr_value(&e, "name")
                            .unwrap_or_else(|| format!("Sheet{}", sheet_refs.len() + 1));
                        let rid = attr_value(&e, "r:id")
                            .or_else(|| {
                                e.attributes().flatten().find_map(|a| {
                                    let key = a.key.as_ref().to_string();
                                    if key.ends_with(":id") {
                                        Some(xml_unescape(&a.value))
                                    } else {
                                        None
                                    }
                                })
                            })
                            .unwrap_or_default();
                        sheet_refs.push(SheetRef { name, rid });
                    }
                }
                Ok(Event::Eof) | Err(_) => break,
                _ => {}
            }
            buf.clear();
        }
    }

    if sheet_refs.is_empty() {
        sheet_refs.push(SheetRef {
            name: "Sheet1".into(),
            rid: String::new(),
        });
    }

    let mut sheets = Vec::new();
    for (index, sheet_ref) in sheet_refs.iter().enumerate() {
        let target = rel_map
            .get(&sheet_ref.rid)
            .cloned()
            .unwrap_or_else(|| format!("worksheets/sheet{}.xml", index + 1));
        let normalized = target.trim_start_matches('/').to_string();
        let entry_name = if normalized.starts_with("xl/") {
            normalized
        } else {
            format!("xl/{}", normalized.trim_start_matches("./"))
        };
        let xml = read_entry(&mut archive, &entry_name).unwrap_or_default();
        let cells = xlsx_sheet_cells(&xml, &shared);
        let columns = cells.iter().map(|c| c.col + 1).max().unwrap_or(26).max(1);
        let rows = cells.iter().map(|c| c.row + 1).max().unwrap_or(100).max(1);
        sheets.push(Sheet {
            name: sheet_ref.name.clone(),
            columns,
            rows,
            cells,
        });
    }

    Ok(SpreadsheetDocument { sheets })
}

/// Read a minimal ODS spreadsheet. Supports text, float, boolean cells and
/// repeated columns; ignores styles, formulas, and merged cells.
pub fn import_ods_bytes(bytes: &[u8]) -> Result<SpreadsheetDocument> {
    let mut archive = ZipArchive::new(Cursor::new(bytes.to_vec()))?;
    let content = read_entry(&mut archive, "content.xml")?;

    let mut reader = Reader::from_str(&content);
    reader.config_mut().trim_text(false);
    let mut buf = Vec::new();

    let mut sheets: Vec<Sheet> = Vec::new();
    let mut current_sheet: Option<Sheet> = None;
    let mut row: u32 = 0;
    let mut col: u32 = 0;
    let mut current_cell: Option<(CellValue, u32, u32)> = None; // value, col, repeat
    let mut cell_value_type = String::new();
    let mut cell_value = String::new();
    let mut cell_bool = String::new();
    let mut cell_text = String::new();
    let mut in_text = false;

    loop {
        match reader.read_event_into(&mut buf) {
            Ok(Event::Start(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "table:table" {
                    let sheet_name = attr_value(&e, "table:name")
                        .unwrap_or_else(|| format!("Sheet{}", sheets.len() + 1));
                    current_sheet = Some(Sheet {
                        name: sheet_name,
                        columns: 0,
                        rows: 0,
                        cells: Vec::new(),
                    });
                    row = 0;
                    col = 0;
                } else if name == "table:table-row" {
                    col = 0;
                } else if name == "table:table-cell" {
                    cell_value_type = attr_value(&e, "office:value-type").unwrap_or_default();
                    cell_value = attr_value(&e, "office:value").unwrap_or_default();
                    cell_bool = attr_value(&e, "office:boolean-value").unwrap_or_default();
                    let repeat = attr_value(&e, "table:number-columns-repeated")
                        .and_then(|v| v.parse::<u32>().ok())
                        .unwrap_or(1)
                        .max(1);
                    cell_text.clear();
                    current_cell = Some((CellValue::Empty, col, repeat));
                } else if name == "text:p" {
                    in_text = true;
                    if !cell_text.is_empty() {
                        cell_text.push('\n');
                    }
                }
            }
            Ok(Event::End(e)) => {
                let name = e.name().as_ref().to_string();
                if name == "table:table-cell" {
                    if let Some((_, start_col, repeat)) = current_cell.take() {
                        let value = match cell_value_type.as_str() {
                            "float" | "currency" | "percentage" => cell_value
                                .parse::<f64>()
                                .map_or(CellValue::Empty, CellValue::Number),
                            "boolean" => CellValue::Bool(cell_bool == "true"),
                            "string" => {
                                if cell_text.is_empty() {
                                    CellValue::Empty
                                } else {
                                    CellValue::Text(cell_text.clone())
                                }
                            }
                            _ => CellValue::Empty,
                        };
                        if let Some(sheet) = current_sheet.as_mut() {
                            if !matches!(value, CellValue::Empty) {
                                for offset in 0..repeat {
                                    sheet.cells.push(Cell {
                                        row,
                                        col: start_col + offset,
                                        value: value.clone(),
                                        formula: None,
                                        format: None,
                                    });
                                }
                            }
                            sheet.columns = sheet.columns.max(start_col + repeat);
                        }
                        col = start_col + repeat;
                    }
                } else if name == "table:table-row" {
                    row += 1;
                    if let Some(sheet) = current_sheet.as_mut() {
                        sheet.rows = sheet.rows.max(row);
                    }
                } else if name == "table:table" {
                    if let Some(mut sheet) = current_sheet.take() {
                        if sheet.columns == 0 {
                            sheet.columns = 26;
                        }
                        if sheet.rows == 0 {
                            sheet.rows = 100;
                        }
                        sheets.push(sheet);
                    }
                    row = 0;
                    col = 0;
                } else if name == "text:p" {
                    in_text = false;
                }
            }
            Ok(Event::Text(t)) => {
                if in_text {
                    cell_text.push_str(
                        &quick_xml::escape::unescape(&t.xml_content(XmlVersion::Explicit1_0))
                            .unwrap_or_default(),
                    );
                }
            }
            Ok(Event::Empty(e)) => {
                if e.name().as_ref() == "table:table-cell" {
                    // An empty cell advances the column by one.
                    col += 1;
                }
            }
            Ok(Event::Eof) | Err(_) => break,
            _ => {}
        }
        buf.clear();
    }

    if sheets.is_empty() {
        sheets.push(Sheet::default());
    }
    Ok(SpreadsheetDocument { sheets })
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::document::DocumentModel;

    fn sample() -> SpreadsheetDocument {
        SpreadsheetDocument {
            sheets: vec![Sheet {
                name: "Data".into(),
                columns: 4,
                rows: 3,
                cells: vec![
                    Cell {
                        row: 0,
                        col: 0,
                        value: CellValue::Text("Name".into()),
                        formula: None,
                        format: None,
                    },
                    Cell {
                        row: 0,
                        col: 1,
                        value: CellValue::Text("Value".into()),
                        formula: None,
                        format: None,
                    },
                    Cell {
                        row: 1,
                        col: 0,
                        value: CellValue::Text("Total".into()),
                        formula: None,
                        format: None,
                    },
                    Cell {
                        row: 1,
                        col: 1,
                        value: CellValue::Number(42.5),
                        formula: None,
                        format: None,
                    },
                    Cell {
                        row: 2,
                        col: 1,
                        value: CellValue::Bool(true),
                        formula: None,
                        format: None,
                    },
                    Cell {
                        row: 2,
                        col: 0,
                        value: CellValue::Number(3.0),
                        formula: Some("=SUM(1,2)".into()),
                        format: None,
                    },
                ],
            }],
        }
    }

    #[test]
    fn xlsx_roundtrip_container() {
        let bytes = export_xlsx_bytes(&sample()).expect("xlsx export");
        let mut archive = zip::ZipArchive::new(Cursor::new(bytes)).expect("zip");
        assert!(archive.by_name("[Content_Types].xml").is_ok());
        let mut sheet = String::new();
        archive
            .by_name("xl/worksheets/sheet1.xml")
            .unwrap()
            .read_to_string(&mut sheet)
            .unwrap();
        assert!(sheet.contains("Total"));
        assert!(sheet.contains("42.5"));
        assert!(sheet.contains("<f>SUM(1,2)</f>"));
    }

    #[test]
    fn ods_roundtrip_container() {
        let bytes = export_ods_bytes(&sample()).expect("ods export");
        let mut archive = zip::ZipArchive::new(Cursor::new(bytes)).expect("zip");
        let mut mime = String::new();
        archive
            .by_name("mimetype")
            .unwrap()
            .read_to_string(&mut mime)
            .unwrap();
        assert_eq!(mime, "application/vnd.oasis.opendocument.spreadsheet");
        let mut content = String::new();
        archive
            .by_name("content.xml")
            .unwrap()
            .read_to_string(&mut content)
            .unwrap();
        assert!(content.contains("Total"));
    }

    #[test]
    fn model_json_parses() {
        let model = DocumentModel::Spreadsheet(sample());
        let json = serde_json::to_string(&model).unwrap();
        assert!(json.contains("\"type\":\"spreadsheet\""));
    }

    #[test]
    fn xlsx_import_roundtrip() {
        let bytes = export_xlsx_bytes(&sample()).unwrap();
        let doc = import_xlsx_bytes(&bytes).unwrap();
        assert_eq!(doc.sheets.len(), 1);
        let sheet = &doc.sheets[0];
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Text(t) if t == "Total")));
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Number(n) if (*n - 42.5).abs() < f64::EPSILON)));
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Bool(true))));
    }

    #[test]
    fn ods_import_roundtrip() {
        let bytes = export_ods_bytes(&sample()).unwrap();
        let doc = import_ods_bytes(&bytes).unwrap();
        assert_eq!(doc.sheets.len(), 1);
        let sheet = &doc.sheets[0];
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Text(t) if t == "Total")));
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Number(n) if (*n - 42.5).abs() < f64::EPSILON)));
        assert!(sheet
            .cells
            .iter()
            .any(|c| matches!(&c.value, CellValue::Bool(true))));
    }
}
