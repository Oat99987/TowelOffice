#pragma once

#include <QString>

namespace towel::ui {

struct ThemeTokens {
    QString name;
    QString background;
    QString surface;
    QString surfaceAlt;
    QString text;
    QString mutedText;
    QString accent;
    QString accentHover;
    QString border;
    QString danger;
};

class Theme {
public:
    static ThemeTokens light();
    static ThemeTokens dark();
    static QString buildStyleSheet(const ThemeTokens& tokens);
};

} // namespace towel::ui
