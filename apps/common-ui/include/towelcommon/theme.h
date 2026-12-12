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
    QString accentPressed;
    QString border;
    QString danger;
    QString hover;
    QString pressed;
    QString selection;
    QString grid;
    QString stripe;
    QString scroll;
    QString scrollHover;
};

class Theme {
public:
    static ThemeTokens light();
    static ThemeTokens dark();
    static QString buildStyleSheet(const ThemeTokens& tokens);
};

} // namespace towel::ui
