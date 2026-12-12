use std::io::{Cursor, Write};
use zip::write::SimpleFileOptions;
use zip::{CompressionMethod, ZipWriter};

use toweloffice_core::container::Package;
use toweloffice_core::error::CoreError;

#[test]
fn rejects_zip_slip_entry() {
    let mut out = Cursor::new(Vec::new());
    {
        let mut zip = ZipWriter::new(&mut out);
        let stored = SimpleFileOptions::default().compression_method(CompressionMethod::Stored);
        zip.start_file("mimetype", stored).unwrap();
        zip.write_all(b"application/vnd.toweloffice.writer+zip")
            .unwrap();
        let deflated = SimpleFileOptions::default().compression_method(CompressionMethod::Deflated);
        zip.start_file("../evil.txt", deflated).unwrap();
        zip.write_all(b"bad").unwrap();
        zip.finish().unwrap();
    }
    let err = Package::read_from_reader(out).unwrap_err();
    assert!(matches!(err, CoreError::UnsafePath(_)));
}
