use std::fs;
use std::path::Path;

use ttf_parser::Face;

use crate::error::{CoreError, Result};

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FontInfo {
    pub family: String,
    pub style: String,
    pub units_per_em: u16,
    pub glyph_count: u16,
}

pub fn inspect_font_bytes(data: &[u8]) -> Result<FontInfo> {
    let face = Face::parse(data, 0)
        .map_err(|e| CoreError::InvalidArgument(format!("font parse error: {e}")))?;
    let family = face
        .names()
        .into_iter()
        .find(|n| n.name_id == ttf_parser::name_id::FAMILY && n.is_unicode())
        .and_then(|n| n.to_string())
        .unwrap_or_else(|| "Unknown".to_string());
    let style = face
        .names()
        .into_iter()
        .find(|n| n.name_id == ttf_parser::name_id::SUBFAMILY && n.is_unicode())
        .and_then(|n| n.to_string())
        .unwrap_or_else(|| "Regular".to_string());
    Ok(FontInfo {
        family,
        style,
        units_per_em: face.units_per_em(),
        glyph_count: face.number_of_glyphs(),
    })
}

pub fn inspect_font_file(path: &Path) -> Result<FontInfo> {
    let data = fs::read(path)?;
    inspect_font_bytes(&data)
}
