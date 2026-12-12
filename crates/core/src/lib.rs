#![forbid(unsafe_code)]
#![deny(clippy::all)]
#![warn(clippy::pedantic)]
#![allow(clippy::module_name_repetitions)]
#![allow(clippy::missing_errors_doc)]
#![allow(clippy::must_use_candidate)]

//! `TowelOffice` core library.
//!
//! This crate contains all document logic and all code that touches untrusted
//! input: container handling, serialization, document model, command system,
//! formula/validation engines, storage interface, font/image helpers, spell
//! checking, and PDF writing. It exposes a safe Rust API; the C ABI is provided
//! by the `toweloffice-ffi` crate.

pub mod command;
pub mod container;
pub mod csv;
pub mod document;
pub mod error;
pub mod fonts;
pub mod formula;
pub mod imaging;
pub mod interop;
pub mod pdf;
pub mod spell;
pub mod spreadsheet_interop;
pub mod storage;
pub mod validation;

pub use error::{CoreError, Result};

pub const FORMAT_MAJOR: u16 = 1;
pub const FORMAT_MINOR: u16 = 0;
pub const APP_VERSION: &str = env!("CARGO_PKG_VERSION");
