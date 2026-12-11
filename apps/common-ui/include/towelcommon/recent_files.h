#pragma once

#include <QSettings>
#include <QStringList>

namespace towel::ui {
inline QStringList loadRecentFiles() {
    QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
    return s.value(QStringLiteral("recentFiles")).toStringList();
}
inline void addRecentFile(const QString& path) {
    if (path.isEmpty()) return;
    QSettings s(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
    QStringList files = s.value(QStringLiteral("recentFiles")).toStringList();
    files.removeAll(path);
    files.prepend(path);
    while (files.size() > 15) files.removeLast();
    s.setValue(QStringLiteral("recentFiles"), files);
}
} // namespace towel::ui
