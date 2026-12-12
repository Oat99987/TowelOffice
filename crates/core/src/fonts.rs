use std::fs;
use std::path::Path;

use skrifa::instance::{LocationRef, Size};
use skrifa::string::StringId;
use skrifa::{FontRef, MetadataProvider};

use crate::error::{CoreError, Result};

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct FontInfo {
    pub family: String,
    pub style: String,
    pub units_per_em: u16,
    pub glyph_count: u32,
}

pub fn inspect_font_bytes(data: &[u8]) -> Result<FontInfo> {
    let font = FontRef::new(data)
        .map_err(|e| CoreError::InvalidArgument(format!("font parse error: {e}")))?;
    let family = font
        .localized_strings(StringId::FAMILY_NAME)
        .english_or_first()
        .map(|name| name.to_string())
        .filter(|name| !name.is_empty())
        .unwrap_or_else(|| "Unknown".to_string());
    let style = font
        .localized_strings(StringId::SUBFAMILY_NAME)
        .english_or_first()
        .map(|name| name.to_string())
        .filter(|name| !name.is_empty())
        .unwrap_or_else(|| "Regular".to_string());
    let metrics = font.metrics(Size::unscaled(), LocationRef::default());
    Ok(FontInfo {
        family,
        style,
        units_per_em: metrics.units_per_em,
        glyph_count: metrics.glyph_count,
    })
}

pub fn inspect_font_file(path: &Path) -> Result<FontInfo> {
    let data = fs::read(path)?;
    inspect_font_bytes(&data)
}
