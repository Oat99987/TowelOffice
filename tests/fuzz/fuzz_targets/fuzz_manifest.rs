#![no_main]

use libfuzzer_sys::fuzz_target;
use toweloffice_core::container::Manifest;

fuzz_target!(|data: &[u8]| {
    let _ = serde_json::from_slice::<Manifest>(data);
});
