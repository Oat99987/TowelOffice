#pragma once

#include "toweloffice.h"

#include <memory>
#include <stdexcept>
#include <string>

namespace towel::ui {

class FfiError : public std::runtime_error {
public:
    FfiError(int code, std::string message);
    int code() const noexcept { return m_code; }
    const std::string& message() const noexcept { return m_message; }
private:
    int m_code;
    std::string m_message;
};

void throwIfError(int code);
std::string fromCString(char* s);

struct PackageDeleter { void operator()(TowelPackage* p) const { if (p) towel_package_free(p); } };
struct StorageDeleter { void operator()(TowelStorage* p) const { if (p) towel_storage_free(p); } };

using PackageHandle = std::unique_ptr<TowelPackage, PackageDeleter>;
using StorageHandle = std::unique_ptr<TowelStorage, StorageDeleter>;

PackageHandle openPackage(const std::string& path);
PackageHandle newPackage(const std::string& kind);
StorageHandle openSqliteMemory();

} // namespace towel::ui
