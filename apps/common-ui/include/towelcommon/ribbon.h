#pragma once

#include <QWidget>

class QAction;
class QHBoxLayout;
class QLabel;
class QTabBar;
class QStackedWidget;
class QToolBar;
class QVBoxLayout;

namespace towel::ui {

/// One captioned ribbon group (Clipboard, Font, Paragraph, ...).
///
/// Groups mix Word-style large buttons (icon above text) with dense
/// LibreOffice-style small icon buttons and inline widgets such as font/size
/// combo boxes. Actions added with addAction()/addLargeAction() get the large
/// treatment; addSmallAction() packs commands into two compact rows so a group
/// can expose many editing commands without becoming a wall of text.
class RibbonGroup : public QWidget {
    Q_OBJECT

public:
    explicit RibbonGroup(const QString& caption, QWidget* parent = nullptr);

    /// Large command button (icon above text).
    QAction* addAction(const QString& text);
    QAction* addLargeAction(const QString& text);
    /// Compact icon-only command button with a tooltip.
    QAction* addSmallAction(const QString& text);
    /// Add a spaced separator to the large-button row.
    void addSeparator();

    /// Inline widget in the top row of the group (combo boxes, etc.).
    void addWidget(QWidget* widget);
    void addSmallWidget(QWidget* widget);

    QToolBar* largeToolBar() const { return m_large; }
    QToolBar* smallToolBar() const { return m_smallTop; }

private:
    QToolBar* makeToolBar(QWidget* parent, bool large);

    QVBoxLayout* m_outer = nullptr;
    QHBoxLayout* m_widgets = nullptr;
    QToolBar* m_large = nullptr;
    QToolBar* m_smallTop = nullptr;
    QToolBar* m_smallBottom = nullptr;
    QLabel* m_caption = nullptr;
    int m_smallIndex = 0;
};

/// One ribbon page ("Home", "Insert", ...). Groups line up left to right with
/// thin separators and a stretch at the end.
class RibbonPage : public QWidget {
    Q_OBJECT

public:
    explicit RibbonPage(QWidget* parent = nullptr);

    RibbonGroup* addGroup(const QString& caption);

private:
    QHBoxLayout* m_layout = nullptr;
};

/// A flat, Office-style tabbed command ribbon. Install it with
/// QMainWindow::setMenuWidget().
class Ribbon : public QWidget {
    Q_OBJECT

public:
    explicit Ribbon(QWidget* parent = nullptr);

    RibbonPage* addPage(const QString& title);
    void setCurrentPage(int index);
    /// Add a compact quick-access command next to the tabs (Save, Undo, ...).
    void addQuickAction(QAction* action);
    void addQuickSeparator();

private:
    QTabBar* m_tabs = nullptr;
    QStackedWidget* m_pages = nullptr;
    QToolBar* m_quickBar = nullptr;
};

} // namespace towel::ui
