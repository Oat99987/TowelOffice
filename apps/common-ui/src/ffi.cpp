#include "towelcommon/ffi.h"

#include <stdexcept>

namespace towel::ui {

namespace {
std::string takeError() {
    char* msg = towel_last_error_message();
    if (msg == nullptr) return std::string("unknown error");
    std::string out(msg);
    towel_string_free(msg);
    return out;
}
}

FfiError::FfiError(int code, std::string message)
    : std::runtime_error(message), m_code(code), m_message(std::move(message)) {}

void throwIfError(int code) {
    if (code == TOWEL_OK) return;
    throw FfiError(code, takeError());
}

std::string fromCString(char* s) {
    if (s == nullptr) return {};
    std::string out(s);
    towel_string_free(s);
    return out;
}

PackageHandle openPackage(const std::string& path) {
    TowelPackage* pkg = nullptr;
    throwIfError(towel_package_open(path.c_str(), &pkg));
    return PackageHandle(pkg);
}

PackageHandle newPackage(const std::string& kind) {
    TowelPackage* pkg = nullptr;
    throwIfError(towel_package_new(kind.c_str(), &pkg));
    return PackageHandle(pkg);
}

StorageHandle openSqliteMemory() {
    TowelStorage* db = nullptr;
    throwIfError(towel_storage_open_sqlite_memory(&db));
    return StorageHandle(db);
}

} // namespace towel::ui
