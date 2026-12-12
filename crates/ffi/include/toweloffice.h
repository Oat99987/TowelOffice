/* TowelOffice FFI - generated header. Regenerate with cbindgen. */

#pragma once

/* Generated with cbindgen:0.27.0 */

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#define TOWEL_OK 0

#define TOWEL_ERR_NULL 1

#define TOWEL_ERR_PANIC 100

#define TOWEL_ERR_UTF8 101

typedef struct TowelPackage TowelPackage;

typedef struct TowelSpell TowelSpell;

typedef struct TowelStorage TowelStorage;

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

char *towel_last_error_message(void);

void towel_string_free(char *s);

char *towel_version(void);

int32_t towel_package_new(const char *kind, struct TowelPackage **out);

int32_t towel_package_open(const char *path, struct TowelPackage **out);

int32_t towel_package_save(struct TowelPackage *pkg, const char *path);

void towel_package_free(struct TowelPackage *pkg);

char *towel_package_get_title(struct TowelPackage *pkg);

int32_t towel_package_set_title(struct TowelPackage *pkg, const char *title);

char *towel_package_get_kind(struct TowelPackage *pkg);

char *towel_package_get_content_json(struct TowelPackage *pkg);

int32_t towel_package_set_content_json(struct TowelPackage *pkg, const char *json);

char *towel_package_manifest_json(struct TowelPackage *pkg);

int32_t towel_package_set_entry_from_file(struct TowelPackage *pkg,
                                          const char *entry_name,
                                          const char *file_path);

int32_t towel_package_extract_entry_to_file(struct TowelPackage *pkg,
                                            const char *entry_name,
                                            const char *file_path);

int32_t towel_package_set_storage_engine(struct TowelPackage *pkg, const char *engine);

int32_t towel_storage_open_sqlite(const char *path, struct TowelStorage **out);

int32_t towel_storage_open_sqlite_memory(struct TowelStorage **out);

void towel_storage_free(struct TowelStorage *db);

int32_t towel_storage_execute(struct TowelStorage *db, const char *sql);

char *towel_storage_query_json(struct TowelStorage *db, const char *sql);

char *towel_storage_schema_json(struct TowelStorage *db);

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

int32_t towel_spell_new(struct TowelSpell **out);

int32_t towel_spell_load_wordlist(struct TowelSpell *spell, const char *path);

int32_t towel_spell_is_correct(struct TowelSpell *spell, const char *word);

char *towel_spell_suggest_json(struct TowelSpell *spell, const char *word, int32_t limit);

void towel_spell_free(struct TowelSpell *spell);

#ifdef __cplusplus
}  // extern "C"
#endif  // __cplusplus
