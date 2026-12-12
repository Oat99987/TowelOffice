#include "towelcommon/theme.h"

namespace towel::ui {

ThemeTokens Theme::light() {
    return ThemeTokens{
        QStringLiteral("light"),
        QStringLiteral("#F3F3F3"), /* background / window chrome */
        QStringLiteral("#FFFFFF"), /* surface / document canvas */
        QStringLiteral("#FAFAFA"), /* surfaceAlt / toolbar + headers */
        QStringLiteral("#1F1F1F"), /* text */
        QStringLiteral("#616161"), /* mutedText */
        QStringLiteral("#0F6CBD"), /* accent (Office-style blue) */
        QStringLiteral("#115EA3"), /* accentHover */
        QStringLiteral("#0B5394"), /* accentPressed */
        QStringLiteral("#D6D6D6"), /* border */
        QStringLiteral("#C42B1C"), /* danger */
        QStringLiteral("#EDF3FA"), /* hover */
        QStringLiteral("#DCE9F5"), /* pressed */
        QStringLiteral("#CCE4F7"), /* selection */
        QStringLiteral("#E5E5E5"), /* grid */
        QStringLiteral("#FAFAFA"), /* stripe */
        QStringLiteral("#C8C8C8"), /* scroll */
        QStringLiteral("#A6A6A6"), /* scrollHover */
    };
}

ThemeTokens Theme::dark() {
    return ThemeTokens{
        QStringLiteral("dark"),
        QStringLiteral("#1F1F1F"),
        QStringLiteral("#292929"),
        QStringLiteral("#333333"),
        QStringLiteral("#F2F2F2"),
        QStringLiteral("#B3B3B3"),
        QStringLiteral("#479EF5"),
        QStringLiteral("#62ABF5"),
        QStringLiteral("#2E86D1"),
        QStringLiteral("#444444"),
        QStringLiteral("#FF99A4"),
        QStringLiteral("#3A3A3A"),
        QStringLiteral("#454545"),
        QStringLiteral("#264F78"),
        QStringLiteral("#3C3C3C"),
        QStringLiteral("#2E2E2E"),
        QStringLiteral("#5A5A5A"),
        QStringLiteral("#7A7A7A"),
    };
}

QString Theme::buildStyleSheet(const ThemeTokens& t) {
    // Named placeholders keep the sheet readable and avoid fragile %1...%n
    // ordering when tokens are added.
    QString style = QStringLiteral(R"QSS(
QMainWindow, QDialog { background: %BG%; }
QWidget { color: %TEXT%; font-family: "Segoe UI", "Noto Sans", "Liberation Sans", "Arial", sans-serif; font-size: 9pt; }
QWidget:disabled { color: %MUTED%; }
QToolTip { background: %SURFACE%; color: %TEXT%; border: 1px solid %BORDER%; border-radius: 4px; padding: 5px 8px; }

QMenuBar { background: %CHROME%; border: none; padding: 2px 6px; spacing: 2px; }
QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 4px; }
QMenuBar::item:selected { background: %HOVER%; }
QMenuBar::item:pressed { background: %PRESSED%; }

QMenu { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 6px; padding: 4px; }
QMenu::item { padding: 6px 28px 6px 28px; border-radius: 4px; }
QMenu::item:selected { background: %HOVER%; color: %TEXT%; }
QMenu::item:disabled { color: %MUTED%; }
QMenu::separator { height: 1px; background: %BORDER%; margin: 4px 8px; }

QToolBar { background: %CHROME%; border: none; border-bottom: 1px solid %BORDER%; spacing: 3px; padding: 4px 6px; }
QToolBar::separator { width: 1px; background: %BORDER%; margin: 2px 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 5px 7px; margin: 0; }
QToolButton:hover { background: %HOVER%; }
QToolButton:pressed, QToolButton:checked { background: %PRESSED%; border-color: %SELECTION%; }
QToolButton:disabled { color: %MUTED%; }

QStatusBar { background: %CHROME%; border-top: 1px solid %BORDER%; color: %MUTED%; }
QStatusBar::item { border: none; }

QPushButton { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 4px; padding: 5px 14px; min-height: 22px; }
QPushButton:hover { background: %HOVER%; border-color: %SELECTION%; }
QPushButton:pressed { background: %PRESSED%; }
QPushButton:disabled { color: %MUTED%; background: %CHROME%; border-color: %BORDER%; }
QPushButton:default, QPushButton#primary { background: %ACCENT%; color: #FFFFFF; border: 1px solid %ACCENT%; }
QPushButton:default:hover, QPushButton#primary:hover { background: %ACCENT_HOVER%; border-color: %ACCENT_HOVER%; }
QPushButton:default:pressed, QPushButton#primary:pressed { background: %ACCENT_PRESSED%; border-color: %ACCENT_PRESSED%; }

QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox, QDoubleSpinBox, QComboBox, QDateEdit, QTimeEdit, QDateTimeEdit {
  background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 4px; padding: 4px 6px;
  selection-background-color: %SELECTION%; selection-color: %TEXT%;
}
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus,
QComboBox:focus, QDateEdit:focus, QTimeEdit:focus, QDateTimeEdit:focus { border: 1px solid %ACCENT%; }
QTextEdit, QPlainTextEdit { padding: 8px; }
QComboBox::drop-down { border: none; width: 20px; }
QComboBox QAbstractItemView { background: %SURFACE%; border: 1px solid %BORDER%; selection-background-color: %SELECTION%; selection-color: %TEXT%; outline: none; }

QTableView, QTreeView, QListView, QColumnView {
  background: %SURFACE%; alternate-background-color: %STRIPE%; border: 1px solid %BORDER%; border-radius: 4px;
  gridline-color: %GRID%; selection-background-color: %SELECTION%; selection-color: %TEXT%; outline: none;
}
QTableView::item, QTreeView::item, QListView::item { padding: 4px 6px; }
QHeaderView::section { background: %CHROME%; color: %MUTED%; border: none; border-bottom: 1px solid %BORDER%; border-right: 1px solid %BORDER%; padding: 6px 8px; font-weight: 600; }
QHeaderView::section:hover { background: %HOVER%; color: %TEXT%; }
QTableCornerButton::section { background: %CHROME%; border: none; border-bottom: 1px solid %BORDER%; }

QTabWidget::pane { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 4px; top: -1px; }
QTabBar::tab { background: transparent; border: none; border-bottom: 2px solid transparent; padding: 7px 14px; margin-right: 2px; color: %MUTED%; }
QTabBar::tab:hover { color: %TEXT%; background: %HOVER%; }
QTabBar::tab:selected { color: %ACCENT%; border-bottom: 2px solid %ACCENT%; background: transparent; font-weight: 600; }

QGroupBox { border: 1px solid %BORDER%; border-radius: 4px; margin-top: 12px; padding: 12px 8px 8px 8px; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: %MUTED%; background: %BG%; }

QSplitter::handle { background: %BORDER%; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: %SCROLL%; min-height: 24px; border-radius: 5px; margin: 2px; }
QScrollBar::handle:vertical:hover { background: %SCROLL_HOVER%; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
QScrollBar::handle:horizontal { background: %SCROLL%; min-width: 24px; border-radius: 5px; margin: 2px; }
QScrollBar::handle:horizontal:hover { background: %SCROLL_HOVER%; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; border: none; background: transparent; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QProgressBar { background: %CHROME%; border: 1px solid %BORDER%; border-radius: 4px; text-align: center; min-height: 16px; }
QProgressBar::chunk { background: %ACCENT%; border-radius: 3px; }

QCheckBox, QRadioButton { spacing: 6px; }
QSlider::groove:horizontal { height: 4px; background: %BORDER%; border-radius: 2px; }
QSlider::handle:horizontal { width: 14px; margin: -5px 0; background: %ACCENT%; border-radius: 7px; }
QSlider::handle:horizontal:hover { background: %ACCENT_HOVER%; }

QGraphicsView { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 4px; }
QLabel#muted { color: %MUTED%; }
QLabel#title { font-size: 15pt; font-weight: 600; color: %TEXT%; }

/* Office-style ribbon */
QWidget#ribbon { background: %SURFACE%; border-bottom: 1px solid %BORDER%; }
QToolBar#ribbonQuickBar { background: transparent; border: none; padding: 0 2px; spacing: 1px; }
QToolBar#ribbonQuickBar::separator { width: 1px; background: %BORDER%; margin: 4px 3px; }
QToolBar#ribbonQuickBar QToolButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 3px; }
QToolBar#ribbonQuickBar QToolButton:hover { background: %HOVER%; border-color: %SELECTION%; }
QToolBar#ribbonQuickBar QToolButton:pressed, QToolBar#ribbonQuickBar QToolButton:checked { background: %PRESSED%; border-color: %SELECTION%; }
QTabBar#ribbonTabs { background: transparent; }
QTabBar#ribbonTabs::tab { background: transparent; border: none; border-bottom: 2px solid transparent; padding: 6px 13px; margin: 0 1px 0 0; color: %TEXT%; font-size: 9pt; }
QTabBar#ribbonTabs::tab:hover { color: %TEXT%; background: %HOVER%; }
QTabBar#ribbonTabs::tab:selected { color: %ACCENT%; border-bottom: 2px solid %ACCENT%; font-weight: 600; }
QWidget#ribbonPages { background: %SURFACE%; border-top: 1px solid %BORDER%; }
QFrame#ribbonDivider { background: %BORDER%; border: none; margin: 5px 1px; }
QWidget#ribbonGroup { background: transparent; }
QLabel#ribbonGroupLabel { color: %MUTED%; font-size: 7.5pt; padding: 0 0 2px 0; }
QToolBar#ribbonToolBar, QToolBar#ribbonSmallToolBar { background: transparent; border: none; spacing: 1px; padding: 0; }
QToolBar#ribbonToolBar QToolButton { background: transparent; border: 1px solid transparent; border-radius: 4px; padding: 4px 5px; min-width: 42px; font-size: 8pt; }
QToolBar#ribbonToolBar QToolButton:hover { background: %HOVER%; border-color: %SELECTION%; }
QToolBar#ribbonToolBar QToolButton:pressed, QToolBar#ribbonToolBar QToolButton:checked { background: %PRESSED%; border-color: %SELECTION%; }
QToolBar#ribbonToolBar QToolButton:disabled { color: %MUTED%; background: transparent; border-color: transparent; }
QToolBar#ribbonSmallToolBar QToolButton { background: transparent; border: 1px solid transparent; border-radius: 3px; padding: 3px; min-width: 24px; min-height: 24px; }
QToolBar#ribbonSmallToolBar QToolButton:hover { background: %HOVER%; border-color: %SELECTION%; }
QToolBar#ribbonSmallToolBar QToolButton:pressed, QToolBar#ribbonSmallToolBar QToolButton:checked { background: %PRESSED%; border-color: %SELECTION%; }
QToolBar#ribbonToolBar QComboBox, QToolBar#ribbonSmallToolBar QComboBox, QWidget#ribbonGroup QComboBox {
  min-height: 22px; max-height: 24px; padding: 1px 4px; margin: 0; font-size: 8.5pt;
}
QWidget#ribbonGroup QComboBox { min-width: 90px; }

/* Document canvas */
QWidget#writerCanvas { background: %BG%; }
QFrame#writerPage { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 2px; }
QTextEdit#writerEditor { background: %SURFACE%; border: none; padding: 34px 46px; font-size: 11pt; }

/* Launcher */
QFrame#launcherHeader { background: %SURFACE%; border: none; border-bottom: 1px solid %BORDER%; }
QLabel#brandTitle { color: %ACCENT%; font-size: 20pt; font-weight: 600; }
QLabel#brandSubtitle { color: %MUTED%; font-size: 10pt; }
QLabel#versionPill { background: %HOVER%; color: %ACCENT%; border-radius: 9px; padding: 3px 10px; font-size: 8pt; font-weight: 600; }
QFrame#panel { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 6px; }
QLabel#panelTitle { color: %MUTED%; font-size: 9pt; font-weight: 600; padding: 0 0 2px 0; }
QPushButton#appCard { background: %SURFACE%; border: 1px solid %BORDER%; border-radius: 6px; padding: 12px; text-align: left; }
QPushButton#appCard:hover { background: %HOVER%; border-color: %SELECTION%; }
QPushButton#appCard:pressed { background: %PRESSED%; border-color: %ACCENT%; }
QLabel#cardTitle { font-size: 11pt; font-weight: 600; color: %TEXT%; }
QLabel#cardDescription { color: %MUTED%; font-size: 8.5pt; }
QLabel#cardPath { color: %MUTED%; font-size: 7.5pt; }
)QSS");

    style.replace(QStringLiteral("%BG%"), t.background);
    style.replace(QStringLiteral("%CHROME%"), t.surfaceAlt);
    style.replace(QStringLiteral("%SURFACE%"), t.surface);
    style.replace(QStringLiteral("%TEXT%"), t.text);
    style.replace(QStringLiteral("%MUTED%"), t.mutedText);
    style.replace(QStringLiteral("%ACCENT%"), t.accent);
    style.replace(QStringLiteral("%ACCENT_HOVER%"), t.accentHover);
    style.replace(QStringLiteral("%ACCENT_PRESSED%"), t.accentPressed);
    style.replace(QStringLiteral("%BORDER%"), t.border);
    style.replace(QStringLiteral("%DANGER%"), t.danger);
    style.replace(QStringLiteral("%HOVER%"), t.hover);
    style.replace(QStringLiteral("%PRESSED%"), t.pressed);
    style.replace(QStringLiteral("%SELECTION%"), t.selection);
    style.replace(QStringLiteral("%GRID%"), t.grid);
    style.replace(QStringLiteral("%STRIPE%"), t.stripe);
    style.replace(QStringLiteral("%SCROLL%"), t.scroll);
    style.replace(QStringLiteral("%SCROLL_HOVER%"), t.scrollHover);
    return style;
}

} // namespace towel::ui
