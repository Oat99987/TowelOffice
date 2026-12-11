#![no_main]

use libfuzzer_sys::fuzz_target;
use std::io::Cursor;
use toweloffice_core::container::Package;

fuzz_target!(|data: &[u8]| {
    let _ = Package::read_from_reader(Cursor::new(data));
});
