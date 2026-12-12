#pragma once

#include <QIcon>
#include <QString>

namespace towel::ui {

/// Returns a flat, monochrome command icon for an action label. Unknown labels
/// fall back to a generic document glyph, so every command gets a consistent
/// Office-style icon without shipping binary assets.
QIcon commandIcon(const QString& label);

} // namespace towel::ui
