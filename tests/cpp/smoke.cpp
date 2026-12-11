#include "toweloffice.h"

#include <QCoreApplication>

#include <cstring>
#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        ++failures;
    }
}
} // namespace

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);

    // Linking and Qt initialization work.
    check(true, "qt init");

    char* version = towel_version();
    check(version != nullptr && std::strlen(version) > 0, "version is present");
    if (version) towel_string_free(version);

    TowelPackage* pkg = nullptr;
    check(towel_package_new("writer", &pkg) == TOWEL_OK && pkg != nullptr, "package new");
    if (pkg) {
        check(towel_package_set_title(pkg, "Smoke") == TOWEL_OK, "package set title");
        char* title = towel_package_get_title(pkg);
        check(title != nullptr && std::strcmp(title, "Smoke") == 0, "package get title");
        if (title) towel_string_free(title);
        towel_package_free(pkg);
    }

    char* formula = towel_formula_eval_json("=1+2*3");
    check(formula != nullptr, "formula evaluated");
    if (formula) {
        check(std::strstr(formula, "7") != nullptr, "formula result is 7");
        towel_string_free(formula);
    }

    char* badFormula = towel_formula_eval_json("=UNKNOWN(1)");
    if (badFormula) towel_string_free(badFormula);

    return failures == 0 ? 0 : 1;
}
