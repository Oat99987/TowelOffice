use std::path::Path;

use crate::error::Result;

/// Decode an image and return (width, height, rgba8 bytes).
pub fn decode_image(path: &Path) -> Result<(u32, u32, Vec<u8>)> {
    let img = image::open(path).map_err(|e| {
        crate::error::CoreError::InvalidArgument(format!("image decode error: {e}"))
    })?;
    let rgba = img.to_rgba8();
    let (w, h) = rgba.dimensions();
    Ok((w, h, rgba.into_raw()))
}

pub fn encode_png(path: &Path, width: u32, height: u32, rgba: &[u8]) -> Result<()> {
    let img = image::RgbaImage::from_raw(width, height, rgba.to_vec()).ok_or_else(|| {
        crate::error::CoreError::InvalidArgument("invalid RGBA buffer".to_string())
    })?;
    img.save(path)
        .map_err(|e| crate::error::CoreError::Io(std::io::Error::other(e.to_string())))?;
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn png_round_trip() {
        let dir = std::env::temp_dir().join("toweloffice-img-test");
        std::fs::create_dir_all(&dir).unwrap();
        let p = dir.join("t.png");
        let rgba = vec![
            255u8, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255,
        ];
        encode_png(&p, 2, 2, &rgba).unwrap();
        let (w, h, bytes) = decode_image(&p).unwrap();
        assert_eq!((w, h), (2, 2));
        assert_eq!(bytes.len(), 16);
        let _ = std::fs::remove_file(&p);
    }
}
