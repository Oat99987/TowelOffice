/* TowelOffice FFI - generated header. Regenerate with cbindgen. */
/* This header is committed so ABI changes are visible in review. */

#ifndef TOWELOFFICE_FFI_H
#define TOWELOFFICE_FFI_H

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#define TOWEL_OK 0
#define TOWEL_ERR_NULL 1
#define TOWEL_ERR_PANIC 100
#define TOWEL_ERR_UTF8 101

typedef struct TowelPackage TowelPackage;
typedef struct TowelStorage TowelStorage;
typedef struct TowelSpell TowelSpell;

#ifdef __cplusplus
extern "C" {
#endif

char *towel_last_error_message(void);
void towel_string_free(char *s);
char *towel_version(void);

int32_t towel_package_new(const char *kind, TowelPackage **out);
int32_t towel_package_open(const char *path, TowelPackage **out);
int32_t towel_package_save(TowelPackage *pkg, const char *path);
void towel_package_free(TowelPackage *pkg);
char *towel_package_get_title(TowelPackage *pkg);
int32_t towel_package_set_title(TowelPackage *pkg, const char *title);
char *towel_package_get_kind(TowelPackage *pkg);
char *towel_package_get_content_json(TowelPackage *pkg);
int32_t towel_package_set_content_json(TowelPackage *pkg, const char *json);
char *towel_package_manifest_json(TowelPackage *pkg);
int32_t towel_package_set_entry_from_file(TowelPackage *pkg, const char *entry_name, const char *file_path);
int32_t towel_package_extract_entry_to_file(TowelPackage *pkg, const char *entry_name, const char *file_path);
int32_t towel_package_set_storage_engine(TowelPackage *pkg, const char *engine);

int32_t towel_storage_open_sqlite(const char *path, TowelStorage **out);
int32_t towel_storage_open_sqlite_memory(TowelStorage **out);
void towel_storage_free(TowelStorage *db);
int32_t towel_storage_execute(TowelStorage *db, const char *sql);
char *towel_storage_query_json(TowelStorage *db, const char *sql);
char *towel_storage_schema_json(TowelStorage *db);

char *towel_formula_eval_json(const char *formula);
int32_t towel_pdf_write_simple(const char *path, const char *title, const char *body);
char *towel_writer_import_docx_json(const char *path);
char *towel_writer_import_odt_json(const char *path);
int32_t towel_writer_export_docx(const char *path, const char *json);
int32_t towel_writer_export_odt(const char *path, const char *json);

char *towel_spreadsheet_import_xlsx_json(const char *path);
char *towel_spreadsheet_import_ods_json(const char *path);
int32_t towel_spreadsheet_export_xlsx(const char *path, const char *json);
int32_t towel_spreadsheet_export_ods(const char *path, const char *json);

int32_t towel_spell_new(TowelSpell **out);
int32_t towel_spell_load_wordlist(TowelSpell *spell, const char *path);
int32_t towel_spell_is_correct(TowelSpell *spell, const char *word);
char *towel_spell_suggest_json(TowelSpell *spell, const char *word, int32_t limit);
void towel_spell_free(TowelSpell *spell);

#ifdef __cplusplus
}
#endif

#endif /* TOWELOFFICE_FFI_H */
