use std::collections::BTreeMap;
use std::fs;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};

use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipArchive, ZipWriter};

use crate::error::{CoreError, Result};
use crate::{APP_VERSION, FORMAT_MAJOR, FORMAT_MINOR};

pub const MIMETYPE_ENTRY: &str = "mimetype";
pub const MANIFEST_ENTRY: &str = "manifest.json";
pub const METADATA_ENTRY: &str = "metadata.json";
pub const CONTENT_ENTRY: &str = "content/document.json";
pub const THUMBNAIL_ENTRY: &str = "thumbnail.png";

/// Safety limits for untrusted containers.
pub const MAX_ENTRY_COUNT: usize = 10_000;
pub const MAX_TOTAL_UNCOMPRESSED_BYTES: u64 = 512 * 1024 * 1024; // 512 MiB
pub const MAX_SINGLE_ENTRY_BYTES: u64 = 256 * 1024 * 1024; // 256 MiB
pub const MAX_COMPRESSION_RATIO: u64 = 200;

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "snake_case")]
pub enum DocumentKind {
    Writer,
    Spreadsheet,
    Slideshow,
    DesktopPublishing,
    Vector,
    Database,
}

impl DocumentKind {
    #[must_use]
    pub fn as_str(&self) -> &'static str {
        match self {
            Self::Writer => "writer",
            Self::Spreadsheet => "spreadsheet",
            Self::Slideshow => "slideshow",
            Self::DesktopPublishing => "desktop_publishing",
            Self::Vector => "vector",
            Self::Database => "database",
        }
    }

    #[must_use]
    pub fn mime_type(&self) -> String {
        format!("application/vnd.toweloffice.{}+zip", self.as_str())
    }

    #[must_use]
    pub fn extension(&self) -> &'static str {
        match self {
            Self::Writer => "twd",
            Self::Spreadsheet => "tws",
            Self::Slideshow => "twl",
            Self::DesktopPublishing => "twp",
            Self::Vector => "twv",
            Self::Database => "twdb",
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
pub struct Manifest {
    pub format_major: u16,
    pub format_minor: u16,
    pub document_kind: DocumentKind,
    pub created_by_app: String,
    pub created_by_version: String,
    pub created_utc: String,
    pub modified_utc: String,
    /// SHA-256 hex digest for each non-manifest entry.
    pub entries: BTreeMap<String, String>,
    /// Storage engine name for database files (e.g. "sqlite"). None for non-db.
    #[serde(default)]
    pub storage_engine: Option<String>,
}

impl Manifest {
    #[must_use]
    pub fn new(kind: DocumentKind, now_utc: &str) -> Self {
        Self {
            format_major: FORMAT_MAJOR,
            format_minor: FORMAT_MINOR,
            document_kind: kind,
            created_by_app: "toweloffice".to_string(),
            created_by_version: APP_VERSION.to_string(),
            created_utc: now_utc.to_string(),
            modified_utc: now_utc.to_string(),
            entries: BTreeMap::new(),
            storage_engine: None,
        }
    }
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, Default)]
pub struct Metadata {
    pub title: String,
    #[serde(default)]
    pub author: String,
    #[serde(default)]
    pub description: String,
    #[serde(default)]
    pub language: String,
}

#[derive(Debug, Clone)]
pub struct Package {
    pub manifest: Manifest,
    pub metadata: Metadata,
    /// Entry name -> bytes. Includes content/resources/thumbnail/data entries.
    pub entries: BTreeMap<String, Vec<u8>>,
}

impl Package {
    #[must_use]
    pub fn new(kind: DocumentKind, now_utc: &str) -> Self {
        let mut entries = BTreeMap::new();
        entries.insert(
            CONTENT_ENTRY.to_string(),
            br#"{"version":1,"body":{}}"#.to_vec(),
        );
        entries.insert(THUMBNAIL_ENTRY.to_string(), minimal_png());
        Self {
            manifest: Manifest::new(kind, now_utc),
            metadata: Metadata::default(),
            entries,
        }
    }

    pub fn read_from_path(path: &Path) -> Result<Self> {
        let file = fs::File::open(path)?;
        Self::read_from_reader(file)
    }

    #[allow(clippy::too_many_lines)]
    pub fn read_from_reader<R: Read + std::io::Seek>(reader: R) -> Result<Self> {
        let mut zip = ZipArchive::new(reader)?;
        if zip.len() > MAX_ENTRY_COUNT {
            return Err(CoreError::LimitExceeded(format!(
                "too many entries: {}",
                zip.len()
            )));
        }

        // First entry must be mimetype, stored uncompressed.
        {
            let first = zip.by_index(0)?;
            if first.name()?.as_ref() != MIMETYPE_ENTRY {
                return Err(CoreError::InvalidContainer(
                    "first entry must be 'mimetype'".to_string(),
                ));
            }
            if first.compression() != CompressionMethod::Stored {
                return Err(CoreError::InvalidContainer(
                    "mimetype must be stored uncompressed".to_string(),
                ));
            }
        }

        let mut entries: BTreeMap<String, Vec<u8>> = BTreeMap::new();
        let mut total: u64 = 0;
        let mut mimetype: Option<String> = None;
        let mut manifest_bytes: Option<Vec<u8>> = None;
        let mut metadata_bytes: Option<Vec<u8>> = None;

        for i in 0..zip.len() {
            let mut file = zip.by_index(i)?;
            let name = file.name()?.to_string();
            validate_entry_name(&name)?;

            if file.is_dir() {
                continue;
            }

            let declared = file.size();
            if declared > MAX_SINGLE_ENTRY_BYTES {
                return Err(CoreError::LimitExceeded(format!(
                    "entry '{name}' exceeds per-entry size limit"
                )));
            }
            let compressed = file.compressed_size().max(1);
            if declared / compressed > MAX_COMPRESSION_RATIO {
                return Err(CoreError::LimitExceeded(format!(
                    "entry '{name}' has suspicious compression ratio"
                )));
            }

            let mut buf =
                Vec::with_capacity(usize::try_from(declared.min(1024 * 1024)).unwrap_or(0));
            // Read with a hard limit to defend against declared-size lies.
            let mut limited = (&mut file).take(MAX_SINGLE_ENTRY_BYTES + 1);
            limited.read_to_end(&mut buf)?;
            let actual = u64::try_from(buf.len()).unwrap_or(u64::MAX);
            if actual > MAX_SINGLE_ENTRY_BYTES {
                return Err(CoreError::LimitExceeded(format!(
                    "entry '{name}' exceeds per-entry size limit"
                )));
            }
            total = total.saturating_add(actual);
            if total > MAX_TOTAL_UNCOMPRESSED_BYTES {
                return Err(CoreError::LimitExceeded(
                    "total uncompressed size exceeds limit".to_string(),
                ));
            }

            match name.as_str() {
                MIMETYPE_ENTRY => {
                    mimetype = Some(String::from_utf8(buf).map_err(|_| {
                        CoreError::InvalidContainer("mimetype is not valid UTF-8".to_string())
                    })?);
                }
                MANIFEST_ENTRY => manifest_bytes = Some(buf),
                METADATA_ENTRY => metadata_bytes = Some(buf),
                _ => {
                    entries.insert(name, buf);
                }
            }
        }

        let mimetype = mimetype
            .ok_or_else(|| CoreError::InvalidContainer("missing mimetype entry".to_string()))?;
        let manifest_bytes = manifest_bytes
            .ok_or_else(|| CoreError::InvalidContainer("missing manifest.json".to_string()))?;
        let manifest: Manifest = serde_json::from_slice(&manifest_bytes)?;

        if manifest.format_major != FORMAT_MAJOR {
            return Err(CoreError::UnsupportedFormatMajor {
                found: manifest.format_major,
                supported: FORMAT_MAJOR,
            });
        }

        let expected_mime = manifest.document_kind.mime_type();
        if mimetype.trim() != expected_mime {
            return Err(CoreError::InvalidContainer(format!(
                "mimetype mismatch: expected '{expected_mime}', found '{}'",
                mimetype.trim()
            )));
        }

        // Verify hashes for all entries listed in manifest.
        for (name, expected_hash) in &manifest.entries {
            let data = entries.get(name).ok_or_else(|| {
                CoreError::InvalidContainer(format!("manifest lists missing entry '{name}'"))
            })?;
            let actual_hash = sha256_hex(data);
            if &actual_hash != expected_hash {
                return Err(CoreError::HashMismatch {
                    entry: name.clone(),
                });
            }
        }
        // Also ensure there are no unlisted payload entries (except metadata/manifest/mimetype which are handled).
        for name in entries.keys() {
            if !manifest.entries.contains_key(name) {
                return Err(CoreError::InvalidContainer(format!(
                    "entry '{name}' is not listed in manifest"
                )));
            }
        }

        let metadata = match metadata_bytes {
            Some(bytes) => serde_json::from_slice(&bytes)?,
            None => Metadata::default(),
        };

        Ok(Self {
            manifest,
            metadata,
            entries,
        })
    }

    pub fn write_to_path(&mut self, path: &Path) -> Result<()> {
        // Safe save: write to temp, flush, then rename.
        let parent = path.parent().ok_or_else(|| {
            CoreError::InvalidArgument("output path has no parent directory".to_string())
        })?;
        let file_name = path.file_name().and_then(|n| n.to_str()).ok_or_else(|| {
            CoreError::InvalidArgument("output path has invalid file name".to_string())
        })?;
        let tmp_path = parent.join(format!(".{file_name}.tmp"));

        {
            let file = fs::File::create(&tmp_path)?;
            self.write_to_writer(file)?;
        }

        // On Windows, rename fails if target exists; remove then rename.
        if path.exists() {
            fs::remove_file(path)?;
        }
        fs::rename(&tmp_path, path)?;
        Ok(())
    }

    pub fn write_to_writer<W: Write + std::io::Seek>(&mut self, writer: W) -> Result<()> {
        // Rebuild manifest entry hashes.
        self.manifest.entries.clear();
        for (name, data) in &self.entries {
            validate_entry_name(name)?;
            self.manifest.entries.insert(name.clone(), sha256_hex(data));
        }

        let mut zip = ZipWriter::new(writer);

        // mimetype MUST be first and stored.
        let stored = SimpleFileOptions::default().compression_method(CompressionMethod::Stored);
        zip.start_file(MIMETYPE_ENTRY, stored)?;
        zip.write_all(self.manifest.document_kind.mime_type().as_bytes())?;

        let deflated = SimpleFileOptions::default().compression_method(CompressionMethod::Deflated);

        // manifest.json
        let manifest_json = serde_json::to_vec_pretty(&self.manifest)?;
        zip.start_file(MANIFEST_ENTRY, deflated)?;
        zip.write_all(&manifest_json)?;

        // metadata.json
        let metadata_json = serde_json::to_vec_pretty(&self.metadata)?;
        zip.start_file(METADATA_ENTRY, deflated)?;
        zip.write_all(&metadata_json)?;

        // Remaining entries in stable order.
        for (name, data) in &self.entries {
            let options = if name.starts_with("resources/") || name == THUMBNAIL_ENTRY {
                stored
            } else {
                deflated
            };
            zip.start_file(name, options)?;
            zip.write_all(data)?;
        }

        zip.finish()?;
        Ok(())
    }
}

fn validate_entry_name(name: &str) -> Result<()> {
    if name.is_empty() {
        return Err(CoreError::UnsafePath("empty entry name".to_string()));
    }
    if name.starts_with('/') || name.starts_with('\\') {
        return Err(CoreError::UnsafePath(name.to_string()));
    }
    if name.contains('\0') {
        return Err(CoreError::UnsafePath(name.to_string()));
    }
    // Reject Windows drive prefixes like C:
    if name.len() >= 2 && name.as_bytes()[1] == b':' {
        return Err(CoreError::UnsafePath(name.to_string()));
    }
    let normalized = name.replace('\\', "/");
    for part in normalized.split('/') {
        if part == ".." {
            return Err(CoreError::UnsafePath(name.to_string()));
        }
    }
    // Reject backslashes to keep canonical names.
    if name.contains('\\') {
        return Err(CoreError::UnsafePath(name.to_string()));
    }
    Ok(())
}

fn sha256_hex(data: &[u8]) -> String {
    let mut hasher = Sha256::new();
    hasher.update(data);
    hex::encode(hasher.finalize())
}

/// A tiny valid 1x1 transparent PNG, used as a placeholder thumbnail.
fn minimal_png() -> Vec<u8> {
    // Precomputed minimal PNG (67 bytes): 1x1 RGBA transparent.
    vec![
        137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82, 0, 0, 0, 1, 0, 0, 0, 1, 8, 6,
        0, 0, 0, 31, 21, 196, 137, 0, 0, 0, 13, 73, 68, 65, 84, 120, 156, 99, 0, 1, 0, 0, 5, 0, 1,
        13, 10, 45, 180, 0, 0, 0, 0, 73, 69, 78, 68, 174, 66, 96, 130,
    ]
}

pub fn write_lockfile_for(path: &Path) -> Result<PathBuf> {
    let parent = path
        .parent()
        .ok_or_else(|| CoreError::InvalidArgument("document path has no parent".to_string()))?;
    let name = path
        .file_name()
        .and_then(|n| n.to_str())
        .ok_or_else(|| CoreError::InvalidArgument("document path has invalid name".to_string()))?;
    let lock = parent.join(format!(".~{name}.lock"));
    if lock.exists() {
        return Err(CoreError::InvalidContainer(format!(
            "lock file exists for '{}'; the document may be open in another instance",
            path.display()
        )));
    }
    fs::write(&lock, b"toweloffice-lock\n")?;
    Ok(lock)
}

pub fn remove_lockfile(lock: &Path) -> Result<()> {
    if lock.exists() {
        fs::remove_file(lock)?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Cursor;

    #[test]
    fn round_trip_package() {
        let mut pkg = Package::new(DocumentKind::Writer, "2026-12-11T00:00:00Z");
        pkg.metadata.title = "Test".to_string();
        pkg.entries.insert(
            CONTENT_ENTRY.to_string(),
            br#"{"version":1,"body":{"paragraphs":["Hello"]}}"#.to_vec(),
        );

        let mut buf = Cursor::new(Vec::new());
        pkg.write_to_writer(&mut buf).unwrap();
        let bytes = buf.into_inner();

        let read = Package::read_from_reader(Cursor::new(bytes)).unwrap();
        assert_eq!(read.manifest.document_kind, DocumentKind::Writer);
        assert_eq!(read.metadata.title, "Test");
        assert_eq!(read.manifest.format_major, 1);
        assert!(read.entries.contains_key(CONTENT_ENTRY));
    }

    #[test]
    fn rejects_zip_slip() {
        assert!(validate_entry_name("../evil.txt").is_err());
        assert!(validate_entry_name("/etc/passwd").is_err());
        assert!(validate_entry_name("C:/evil.txt").is_err());
        assert!(validate_entry_name("ok/../evil.txt").is_err());
        assert!(validate_entry_name("content/good.json").is_ok());
    }

    #[test]
    fn rejects_wrong_major() {
        let mut pkg = Package::new(DocumentKind::Writer, "2026-12-11T00:00:00Z");
        pkg.manifest.format_major = 99;
        // Recompute hashes for consistency.
        let mut buf = Cursor::new(Vec::new());
        pkg.write_to_writer(&mut buf).unwrap();
        let bytes = buf.into_inner();
        let err = Package::read_from_reader(Cursor::new(bytes)).unwrap_err();
        match err {
            CoreError::UnsupportedFormatMajor { found, supported } => {
                assert_eq!(found, 99);
                assert_eq!(supported, 1);
            }
            other => panic!("unexpected error: {other}"),
        }
    }

    #[test]
    fn detects_hash_mismatch() {
        let mut pkg = Package::new(DocumentKind::Writer, "2026-12-11T00:00:00Z");
        let mut buf = Cursor::new(Vec::new());
        pkg.write_to_writer(&mut buf).unwrap();
        let bytes = buf.into_inner();

        // Corrupt a byte in the content entry payload area by flipping a byte near end.
        // Safer: rebuild manually with wrong hash.
        let mut pkg2 = Package::new(DocumentKind::Writer, "2026-12-11T00:00:00Z");
        pkg2.manifest
            .entries
            .insert(CONTENT_ENTRY.to_string(), "00".repeat(32));
        pkg2.manifest
            .entries
            .insert(THUMBNAIL_ENTRY.to_string(), "00".repeat(32));
        // Write manually to bypass hash recomputation: do a direct zip.
        let mut out = Cursor::new(Vec::new());
        {
            let mut zip = ZipWriter::new(&mut out);
            let stored = SimpleFileOptions::default().compression_method(CompressionMethod::Stored);
            zip.start_file(MIMETYPE_ENTRY, stored).unwrap();
            zip.write_all(pkg2.manifest.document_kind.mime_type().as_bytes())
                .unwrap();
            let deflated =
                SimpleFileOptions::default().compression_method(CompressionMethod::Deflated);
            zip.start_file(MANIFEST_ENTRY, deflated).unwrap();
            zip.write_all(&serde_json::to_vec(&pkg2.manifest).unwrap())
                .unwrap();
            zip.start_file(METADATA_ENTRY, deflated).unwrap();
            zip.write_all(&serde_json::to_vec(&pkg2.metadata).unwrap())
                .unwrap();
            zip.start_file(CONTENT_ENTRY, deflated).unwrap();
            zip.write_all(pkg2.entries.get(CONTENT_ENTRY).unwrap())
                .unwrap();
            zip.start_file(THUMBNAIL_ENTRY, stored).unwrap();
            zip.write_all(pkg2.entries.get(THUMBNAIL_ENTRY).unwrap())
                .unwrap();
            zip.finish().unwrap();
        }
        let err = Package::read_from_reader(out).unwrap_err();
        assert!(matches!(err, CoreError::HashMismatch { .. }));
        let _ = bytes.len();
    }
}
