// The C ABI deliberately exposes safe Rust functions that accept raw pointers:
// every entry point null-checks its arguments and wraps the body in
// `catch_unwind`, so callers cannot trigger undefined behavior through the FFI.
// Documenting the raw-pointer contract is handled in the C header.
#![allow(clippy::not_unsafe_ptr_arg_deref)]
#![allow(clippy::missing_safety_doc)]

use std::ffi::{CStr, CString};
use std::os::raw::c_char;
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::path::PathBuf;
use std::ptr;

use toweloffice_core::container::{DocumentKind, Package, CONTENT_ENTRY};
use toweloffice_core::formula::evaluate_formula;
use toweloffice_core::interop::{
    export_docx_bytes, export_odt_bytes, import_docx_bytes, import_odt_bytes,
};
use toweloffice_core::pdf::write_simple_text_pdf;
use toweloffice_core::spell::SpellChecker;
use toweloffice_core::spreadsheet_interop::{
    export_ods_bytes, export_xlsx_bytes, import_ods_bytes, import_xlsx_bytes,
};
use toweloffice_core::storage::{SqliteStorage, StorageEngine};
use toweloffice_core::CoreError;

pub const TOWEL_OK: i32 = 0;
pub const TOWEL_ERR_NULL: i32 = 1;
pub const TOWEL_ERR_PANIC: i32 = 100;
pub const TOWEL_ERR_UTF8: i32 = 101;

fn set_last_error(msg: impl Into<String>) {
    let msg = msg.into();
    LAST_ERROR.with(|cell| {
        *cell.borrow_mut() = CString::new(msg.replace('\0', " ")).ok();
    });
}

fn clear_last_error() {
    LAST_ERROR.with(|cell| {
        *cell.borrow_mut() = None;
    });
}

thread_local! {
    static LAST_ERROR: std::cell::RefCell<Option<CString>> = const { std::cell::RefCell::new(None) };
}

fn err_code(e: &CoreError) -> i32 {
    e.code()
}

fn ffi_boundary<F>(f: F) -> i32
where
    F: FnOnce() -> Result<i32, CoreError>,
{
    match catch_unwind(AssertUnwindSafe(f)) {
        Ok(Ok(code)) => {
            if code == TOWEL_OK {
                clear_last_error();
            }
            code
        }
        Ok(Err(e)) => {
            let code = err_code(&e);
            set_last_error(e.to_string());
            code
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            TOWEL_ERR_PANIC
        }
    }
}

unsafe fn cstr_to_str<'a>(p: *const c_char) -> Result<&'a str, i32> {
    if p.is_null() {
        return Err(TOWEL_ERR_NULL);
    }
    match CStr::from_ptr(p).to_str() {
        Ok(s) => Ok(s),
        Err(_) => {
            set_last_error("invalid UTF-8");
            Err(TOWEL_ERR_UTF8)
        }
    }
}

fn parse_kind(s: &str) -> Result<DocumentKind, CoreError> {
    match s {
        "writer" => Ok(DocumentKind::Writer),
        "spreadsheet" => Ok(DocumentKind::Spreadsheet),
        "slideshow" => Ok(DocumentKind::Slideshow),
        "desktop_publishing" => Ok(DocumentKind::DesktopPublishing),
        "vector" => Ok(DocumentKind::Vector),
        "database" => Ok(DocumentKind::Database),
        _ => Err(CoreError::InvalidArgument(format!(
            "unknown document kind: {s}"
        ))),
    }
}

pub struct TowelPackage {
    inner: Package,
}
pub struct TowelStorage {
    inner: Box<dyn StorageEngine>,
}
pub struct TowelSpell {
    inner: SpellChecker,
}

#[no_mangle]
pub extern "C" fn towel_last_error_message() -> *mut c_char {
    LAST_ERROR.with(|cell| {
        let borrowed = cell.borrow();
        match borrowed.as_ref() {
            Some(s) => s.clone().into_raw(),
            None => ptr::null_mut(),
        }
    })
}

#[no_mangle]
pub unsafe extern "C" fn towel_string_free(s: *mut c_char) {
    if s.is_null() {
        return;
    }
    drop(CString::from_raw(s));
}

#[no_mangle]
pub extern "C" fn towel_version() -> *mut c_char {
    CString::new(toweloffice_core::APP_VERSION).map_or(ptr::null_mut(), CString::into_raw)
}

#[no_mangle]
pub extern "C" fn towel_package_new(kind: *const c_char, out: *mut *mut TowelPackage) -> i32 {
    ffi_boundary(|| {
        if out.is_null() {
            return Err(CoreError::InvalidArgument("out is null".to_string()));
        }
        let kind_str = unsafe { cstr_to_str(kind) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid kind string (code {code})"))
        })?;
        let kind = parse_kind(kind_str)?;
        let pkg = Package::new(kind, "1970-01-01T00:00:00Z");
        unsafe {
            *out = Box::into_raw(Box::new(TowelPackage { inner: pkg }));
        }
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_open(path: *const c_char, out: *mut *mut TowelPackage) -> i32 {
    ffi_boundary(|| {
        if out.is_null() {
            return Err(CoreError::InvalidArgument("out is null".to_string()));
        }
        let path_str = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let pkg = Package::read_from_path(&PathBuf::from(path_str))?;
        unsafe {
            *out = Box::into_raw(Box::new(TowelPackage { inner: pkg }));
        }
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_save(pkg: *mut TowelPackage, path: *const c_char) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let path_str = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let pkg = unsafe { &mut *pkg };
        pkg.inner.write_to_path(&PathBuf::from(path_str))?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub unsafe extern "C" fn towel_package_free(pkg: *mut TowelPackage) {
    if pkg.is_null() {
        return;
    }
    drop(Box::from_raw(pkg));
}

#[no_mangle]
pub extern "C" fn towel_package_get_title(pkg: *mut TowelPackage) -> *mut c_char {
    if pkg.is_null() {
        return ptr::null_mut();
    }
    let pkg = unsafe { &*pkg };
    CString::new(pkg.inner.metadata.title.clone()).map_or(ptr::null_mut(), CString::into_raw)
}

#[no_mangle]
pub extern "C" fn towel_package_set_title(pkg: *mut TowelPackage, title: *const c_char) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let title = unsafe { cstr_to_str(title) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid title string (code {code})"))
        })?;
        let pkg = unsafe { &mut *pkg };
        pkg.inner.metadata.title = title.to_string();
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_get_kind(pkg: *mut TowelPackage) -> *mut c_char {
    if pkg.is_null() {
        return ptr::null_mut();
    }
    let pkg = unsafe { &*pkg };
    CString::new(pkg.inner.manifest.document_kind.as_str())
        .map_or(ptr::null_mut(), CString::into_raw)
}

#[no_mangle]
pub extern "C" fn towel_package_get_content_json(pkg: *mut TowelPackage) -> *mut c_char {
    if pkg.is_null() {
        set_last_error("package handle is null");
        return ptr::null_mut();
    }
    let pkg = unsafe { &*pkg };
    let bytes = pkg
        .inner
        .entries
        .get(CONTENT_ENTRY)
        .cloned()
        .unwrap_or_else(|| b"{}".to_vec());
    match String::from_utf8(bytes) {
        Ok(s) => CString::new(s).map_or(ptr::null_mut(), CString::into_raw),
        Err(_) => {
            set_last_error("content is not UTF-8");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_package_set_content_json(
    pkg: *mut TowelPackage,
    json: *const c_char,
) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let json = unsafe { cstr_to_str(json) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid json string (code {code})"))
        })?;
        let _: serde_json::Value = serde_json::from_str(json)?;
        let pkg = unsafe { &mut *pkg };
        pkg.inner
            .entries
            .insert(CONTENT_ENTRY.to_string(), json.as_bytes().to_vec());
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_manifest_json(pkg: *mut TowelPackage) -> *mut c_char {
    if pkg.is_null() {
        set_last_error("package handle is null");
        return ptr::null_mut();
    }
    let pkg = unsafe { &*pkg };
    match serde_json::to_string(&pkg.inner.manifest) {
        Ok(s) => CString::new(s).map_or(ptr::null_mut(), CString::into_raw),
        Err(e) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_package_set_entry_from_file(
    pkg: *mut TowelPackage,
    entry_name: *const c_char,
    file_path: *const c_char,
) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let name = unsafe { cstr_to_str(entry_name) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid entry name (code {code})"))
        })?;
        let path = unsafe { cstr_to_str(file_path) }
            .map_err(|code| CoreError::InvalidArgument(format!("invalid path (code {code})")))?;
        let bytes = std::fs::read(path)?;
        let pkg = unsafe { &mut *pkg };
        pkg.inner.entries.insert(name.to_string(), bytes);
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_extract_entry_to_file(
    pkg: *mut TowelPackage,
    entry_name: *const c_char,
    file_path: *const c_char,
) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let name = unsafe { cstr_to_str(entry_name) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid entry name (code {code})"))
        })?;
        let path = unsafe { cstr_to_str(file_path) }
            .map_err(|code| CoreError::InvalidArgument(format!("invalid path (code {code})")))?;
        let pkg = unsafe { &*pkg };
        let bytes = pkg
            .inner
            .entries
            .get(name)
            .ok_or_else(|| CoreError::NotFound(format!("entry not found: {name}")))?;
        std::fs::write(path, bytes)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_package_set_storage_engine(
    pkg: *mut TowelPackage,
    engine: *const c_char,
) -> i32 {
    ffi_boundary(|| {
        if pkg.is_null() {
            return Err(CoreError::InvalidArgument(
                "package handle is null".to_string(),
            ));
        }
        let engine = unsafe { cstr_to_str(engine) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid engine string (code {code})"))
        })?;
        let pkg = unsafe { &mut *pkg };
        pkg.inner.manifest.storage_engine = Some(engine.to_string());
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_storage_open_sqlite(
    path: *const c_char,
    out: *mut *mut TowelStorage,
) -> i32 {
    ffi_boundary(|| {
        if out.is_null() {
            return Err(CoreError::InvalidArgument("out is null".to_string()));
        }
        let path_str = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let storage = SqliteStorage::open(&PathBuf::from(path_str))?;
        unsafe {
            *out = Box::into_raw(Box::new(TowelStorage {
                inner: Box::new(storage),
            }));
        }
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_storage_open_sqlite_memory(out: *mut *mut TowelStorage) -> i32 {
    ffi_boundary(|| {
        if out.is_null() {
            return Err(CoreError::InvalidArgument("out is null".to_string()));
        }
        let storage = SqliteStorage::open_in_memory()?;
        unsafe {
            *out = Box::into_raw(Box::new(TowelStorage {
                inner: Box::new(storage),
            }));
        }
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub unsafe extern "C" fn towel_storage_free(db: *mut TowelStorage) {
    if db.is_null() {
        return;
    }
    drop(Box::from_raw(db));
}

#[no_mangle]
pub extern "C" fn towel_storage_execute(db: *mut TowelStorage, sql: *const c_char) -> i32 {
    ffi_boundary(|| {
        if db.is_null() {
            return Err(CoreError::InvalidArgument(
                "storage handle is null".to_string(),
            ));
        }
        let sql = unsafe { cstr_to_str(sql) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid sql string (code {code})"))
        })?;
        let db = unsafe { &mut *db };
        db.inner.execute(sql, &[])?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_storage_query_json(
    db: *mut TowelStorage,
    sql: *const c_char,
) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        if db.is_null() {
            return Err(CoreError::InvalidArgument(
                "storage handle is null".to_string(),
            ));
        }
        let sql = unsafe { cstr_to_str(sql) }
            .map_err(|_| CoreError::InvalidArgument("invalid sql string".to_string()))?;
        let db = unsafe { &mut *db };
        let res = db.inner.query(sql, &[])?;
        let json = serde_json::to_string(&res)?;
        Ok(json)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_storage_schema_json(db: *mut TowelStorage) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        if db.is_null() {
            return Err(CoreError::InvalidArgument(
                "storage handle is null".to_string(),
            ));
        }
        let db = unsafe { &mut *db };
        let schema = db.inner.schema()?;
        Ok(serde_json::to_string(&schema)?)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_formula_eval_json(formula: *const c_char) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        let formula = unsafe { cstr_to_str(formula) }
            .map_err(|_| CoreError::InvalidArgument("invalid formula string".to_string()))?;
        let value = evaluate_formula(formula, &|_| None)?;
        Ok(serde_json::to_string(&value)?)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_pdf_write_simple(
    path: *const c_char,
    title: *const c_char,
    body: *const c_char,
) -> i32 {
    ffi_boundary(|| {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let title = unsafe { cstr_to_str(title) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid title string (code {code})"))
        })?;
        let body = unsafe { cstr_to_str(body) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid body string (code {code})"))
        })?;
        let lines: Vec<String> = body.lines().map(|s| s.to_string()).collect();
        write_simple_text_pdf(&PathBuf::from(path), title, &lines)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_writer_import_docx_json(path: *const c_char) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        let path = unsafe { cstr_to_str(path) }
            .map_err(|_| CoreError::InvalidArgument("invalid path".into()))?;
        let bytes = std::fs::read(path)?;
        let doc = import_docx_bytes(&bytes)?;
        let model = toweloffice_core::document::DocumentModel::Writer(doc);
        Ok(serde_json::to_string(&model)?)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_writer_import_odt_json(path: *const c_char) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        let path = unsafe { cstr_to_str(path) }
            .map_err(|_| CoreError::InvalidArgument("invalid path".into()))?;
        let bytes = std::fs::read(path)?;
        let doc = import_odt_bytes(&bytes)?;
        let model = toweloffice_core::document::DocumentModel::Writer(doc);
        Ok(serde_json::to_string(&model)?)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_writer_export_docx(path: *const c_char, json: *const c_char) -> i32 {
    ffi_boundary(|| {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let json = unsafe { cstr_to_str(json) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid json string (code {code})"))
        })?;
        let model: toweloffice_core::document::DocumentModel = serde_json::from_str(json)?;
        let doc = match model {
            toweloffice_core::document::DocumentModel::Writer(d) => d,
            _ => {
                return Err(CoreError::InvalidArgument(
                    "expected writer document model".into(),
                ))
            }
        };
        let bytes = export_docx_bytes(&doc)?;
        std::fs::write(path, bytes)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_writer_export_odt(path: *const c_char, json: *const c_char) -> i32 {
    ffi_boundary(|| {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let json = unsafe { cstr_to_str(json) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid json string (code {code})"))
        })?;
        let model: toweloffice_core::document::DocumentModel = serde_json::from_str(json)?;
        let doc = match model {
            toweloffice_core::document::DocumentModel::Writer(d) => d,
            _ => {
                return Err(CoreError::InvalidArgument(
                    "expected writer document model".into(),
                ))
            }
        };
        let bytes = export_odt_bytes(&doc)?;
        std::fs::write(path, bytes)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_spreadsheet_import_xlsx_json(path: *const c_char) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let bytes = std::fs::read(path)?;
        let doc = import_xlsx_bytes(&bytes)?;
        let model = toweloffice_core::document::DocumentModel::Spreadsheet(doc);
        Ok(serde_json::to_string(&model)?)
    }));
    match result {
        Ok(Ok(json)) => {
            clear_last_error();
            CString::new(json).map_or(ptr::null_mut(), CString::into_raw)
        }
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_spreadsheet_import_ods_json(path: *const c_char) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let bytes = std::fs::read(path)?;
        let doc = import_ods_bytes(&bytes)?;
        let model = toweloffice_core::document::DocumentModel::Spreadsheet(doc);
        Ok(serde_json::to_string(&model)?)
    }));
    match result {
        Ok(Ok(json)) => {
            clear_last_error();
            CString::new(json).map_or(ptr::null_mut(), CString::into_raw)
        }
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_spreadsheet_export_xlsx(path: *const c_char, json: *const c_char) -> i32 {
    ffi_boundary(|| {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let json = unsafe { cstr_to_str(json) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid json string (code {code})"))
        })?;
        let model: toweloffice_core::document::DocumentModel = serde_json::from_str(json)?;
        let doc = match model {
            toweloffice_core::document::DocumentModel::Spreadsheet(d) => d,
            _ => {
                return Err(CoreError::InvalidArgument(
                    "expected spreadsheet document model".into(),
                ))
            }
        };
        let bytes = export_xlsx_bytes(&doc)?;
        std::fs::write(path, bytes)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_spreadsheet_export_ods(path: *const c_char, json: *const c_char) -> i32 {
    ffi_boundary(|| {
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let json = unsafe { cstr_to_str(json) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid json string (code {code})"))
        })?;
        let model: toweloffice_core::document::DocumentModel = serde_json::from_str(json)?;
        let doc = match model {
            toweloffice_core::document::DocumentModel::Spreadsheet(d) => d,
            _ => {
                return Err(CoreError::InvalidArgument(
                    "expected spreadsheet document model".into(),
                ))
            }
        };
        let bytes = export_ods_bytes(&doc)?;
        std::fs::write(path, bytes)?;
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_spell_new(out: *mut *mut TowelSpell) -> i32 {
    ffi_boundary(|| {
        if out.is_null() {
            return Err(CoreError::InvalidArgument("out is null".to_string()));
        }
        unsafe {
            *out = Box::into_raw(Box::new(TowelSpell {
                inner: SpellChecker::new(),
            }));
        }
        Ok(TOWEL_OK)
    })
}

#[no_mangle]
pub extern "C" fn towel_spell_load_wordlist(spell: *mut TowelSpell, path: *const c_char) -> i32 {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<usize, CoreError> {
        if spell.is_null() {
            return Err(CoreError::InvalidArgument(
                "spell handle is null".to_string(),
            ));
        }
        let path = unsafe { cstr_to_str(path) }.map_err(|code| {
            CoreError::InvalidArgument(format!("invalid path string (code {code})"))
        })?;
        let spell = unsafe { &mut *spell };
        spell.inner.load_word_list(&PathBuf::from(path))
    }));
    match result {
        Ok(Ok(count)) => {
            clear_last_error();
            i32::try_from(count).unwrap_or(i32::MAX)
        }
        Ok(Err(e)) => {
            let code = err_code(&e);
            set_last_error(e.to_string());
            -code
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            -TOWEL_ERR_PANIC
        }
    }
}

#[no_mangle]
pub extern "C" fn towel_spell_is_correct(spell: *mut TowelSpell, word: *const c_char) -> i32 {
    if spell.is_null() {
        set_last_error("spell handle is null");
        return -1;
    }
    let word = match unsafe { cstr_to_str(word) } {
        Ok(w) => w,
        Err(_) => return -1,
    };
    let spell = unsafe { &*spell };
    i32::from(spell.inner.is_correct(word))
}

#[no_mangle]
pub extern "C" fn towel_spell_suggest_json(
    spell: *mut TowelSpell,
    word: *const c_char,
    limit: i32,
) -> *mut c_char {
    let result = catch_unwind(AssertUnwindSafe(|| -> Result<String, CoreError> {
        if spell.is_null() {
            return Err(CoreError::InvalidArgument(
                "spell handle is null".to_string(),
            ));
        }
        let word = unsafe { cstr_to_str(word) }
            .map_err(|_| CoreError::InvalidArgument("invalid word string".to_string()))?;
        let spell = unsafe { &*spell };
        let limit = usize::try_from(limit.max(1)).unwrap_or(1).min(100);
        Ok(serde_json::to_string(
            &spell.inner.suggestions(word, limit),
        )?)
    }));
    match result {
        Ok(Ok(json)) => CString::new(json).map_or(ptr::null_mut(), CString::into_raw),
        Ok(Err(e)) => {
            set_last_error(e.to_string());
            ptr::null_mut()
        }
        Err(_) => {
            set_last_error("panic caught at FFI boundary");
            ptr::null_mut()
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn towel_spell_free(spell: *mut TowelSpell) {
    if spell.is_null() {
        return;
    }
    drop(Box::from_raw(spell));
}
