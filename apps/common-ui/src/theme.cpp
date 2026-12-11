#include "towelcommon/theme.h"

namespace towel::ui {

ThemeTokens Theme::light() {
    return ThemeTokens{
        "light",
        "#F2F2F2", /* background */
        "#FFFFFF", /* surface */
        "#F7F7F7", /* surfaceAlt */
        "#1A1A1A", /* text */
        "#555555", /* mutedText */
        "#2B579A", /* accent (Office-like blue) */
        "#1E4E8C", /* accentHover */
        "#C6C6C6", /* border */
        "#A4262C"  /* danger */
    };
}

ThemeTokens Theme::dark() {
    return ThemeTokens{
        "dark",
        "#2D2D2D",
        "#3A3A3A",
        "#333333",
        "#F0F0F0",
        "#C0C0C0",
        "#4A90D9",
        "#6AAAE6",
        "#5A5A5A",
        "#D46A6A"
    };
}

QString Theme::buildStyleSheet(const ThemeTokens& t) {
    return QString(
        "QMainWindow, QWidget { background: %1; color: %2; font-family: 'Segoe UI', 'Noto Sans', 'Liberation Sans', 'Arial', sans-serif; font-size: 9pt; }"
        "QMenuBar { background: %3; border-bottom: 1px solid %4; padding: 2px; }"
        "QMenuBar::item { background: transparent; padding: 4px 8px; }"
        "QMenuBar::item:selected { background: %9; border: 1px solid %4; }"
        "QMenu { background: %3; border: 1px solid %4; }"
        "QMenu::item { padding: 4px 24px 4px 24px; }"
        "QMenu::item:selected { background: #D5E1F2; color: #000000; }"
        "QToolBar { background: %3; border-bottom: 1px solid %4; spacing: 2px; padding: 2px; }"
        "QToolButton { background: transparent; border: 1px solid transparent; padding: 4px 6px; margin: 1px; }"
        "QToolButton:hover { background: %9; border: 1px solid %4; }"
        "QToolButton:pressed { background: #D5E1F2; border: 1px solid %6; }"
        "QStatusBar { background: %3; border-top: 1px solid %4; color: %5; }"
        "QPushButton { background: %8; border: 1px solid %4; border-radius: 0px; padding: 4px 12px; min-height: 22px; }"
        "QPushButton:hover { background: %9; border-color: %6; }"
        "QPushButton:pressed { background: #D5E1F2; }"
        "QPushButton#primary { background: %6; color: white; border: 1px solid %6; }"
        "QPushButton#primary:hover { background: %7; }"
        "QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox, QComboBox {"
        "  background: %8; border: 1px solid %4; border-radius: 0px; padding: 3px; selection-background-color: #CDE4FA; selection-color: #000000; }"
        "QTableView, QTreeView, QListView { background: %8; border: 1px solid %4; gridline-color: #D4D4D4; selection-background-color: #CDE4FA; selection-color: #000000; }"
        "QHeaderView::section { background: %3; border: 1px solid %4; padding: 4px; }"
        "QTabWidget::pane { border: 1px solid %4; background: %3; }"
        "QTabBar::tab { background: %1; border: 1px solid %4; padding: 6px 12px; margin-right: 1px; }"
        "QTabBar::tab:selected { background: %3; border-bottom-color: %3; }"
        "QGroupBox { border: 1px solid %4; margin-top: 8px; padding-top: 8px; font-weight: bold; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; }"
        "QSplitter::handle { background: %4; }"
        "QScrollBar:vertical { background: %1; width: 14px; margin: 0; }"
        "QScrollBar::handle:vertical { background: #C1C1C1; min-height: 20px; border: 1px solid %1; }"
        "QScrollBar::handle:vertical:hover { background: #A8A8A8; }"
        "QLabel#muted { color: %5; }"
    ).arg(t.background, t.text, t.surface, t.border, t.mutedText, t.accent, t.accentHover, t.surfaceAlt, t.surfaceAlt);
}

} // namespace towel::ui
