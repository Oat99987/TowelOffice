#pragma once

#include <QWidget>

class QHBoxLayout;
class QTabBar;
class QStackedWidget;
class QToolBar;

namespace towel::ui {

/// One ribbon page ("Home", "Insert", ...). Commands are added to captioned
/// groups so related actions line up the way they do in a modern Office ribbon.
class RibbonPage : public QWidget {
    Q_OBJECT

public:
    explicit RibbonPage(QWidget* parent = nullptr);

    /// Adds a captioned group and returns its toolbar. Actions added to the
    /// toolbar automatically receive a flat command icon.
    QToolBar* addGroup(const QString& caption);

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

private:
    QTabBar* m_tabs = nullptr;
    QStackedWidget* m_pages = nullptr;
};

} // namespace towel::ui
