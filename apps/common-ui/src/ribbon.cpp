#include "towelcommon/ribbon.h"

#include "towelcommon/icons.h"

#include <QAction>
#include <QActionEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolBar>
#include <QVBoxLayout>

namespace towel::ui {

namespace {

/// QToolBar subclass that decorates newly added actions with a generated flat
/// icon. Keeping this here means every app gets consistent iconography without
/// repeating icon assignments at every call site.
class RibbonToolBar : public QToolBar {
public:
    explicit RibbonToolBar(QWidget* parent = nullptr) : QToolBar(parent) {}

protected:
    void actionEvent(QActionEvent* event) override {
        QToolBar::actionEvent(event);
        if (event->type() != QEvent::ActionAdded) return;
        QAction* action = event->action();
        if (!action || action->isSeparator() || !action->icon().isNull()) return;
        const QIcon icon = commandIcon(action->text());
        if (!icon.isNull()) action->setIcon(icon);
    }
};

} // namespace

RibbonPage::RibbonPage(QWidget* parent) : QWidget(parent) {
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(8, 2, 8, 2);
    m_layout->setSpacing(10);
    m_layout->addStretch(1);
}

QToolBar* RibbonPage::addGroup(const QString& caption) {
    auto* group = new QWidget(this);
    group->setObjectName(QStringLiteral("ribbonGroup"));
    auto* layout = new QVBoxLayout(group);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(0);

    auto* toolbar = new RibbonToolBar(group);
    toolbar->setObjectName(QStringLiteral("ribbonToolBar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    layout->addWidget(toolbar, 1);

    auto* label = new QLabel(caption, group);
    label->setObjectName(QStringLiteral("ribbonGroupLabel"));
    label->setAlignment(Qt::AlignHCenter);
    layout->addWidget(label, 0);

    m_layout->insertWidget(m_layout->count() - 1, group);
    return toolbar;
}

Ribbon::Ribbon(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("ribbon"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_tabs = new QTabBar(this);
    m_tabs->setObjectName(QStringLiteral("ribbonTabs"));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setFocusPolicy(Qt::NoFocus);

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("ribbonPages"));

    root->addWidget(m_tabs);
    root->addWidget(m_pages);

    connect(m_tabs, &QTabBar::currentChanged, m_pages, &QStackedWidget::setCurrentIndex);
}

RibbonPage* Ribbon::addPage(const QString& title) {
    auto* page = new RibbonPage(this);
    const int index = m_pages->addWidget(page);
    m_tabs->addTab(title);
    if (index == 0) {
        m_tabs->setCurrentIndex(0);
        m_pages->setCurrentIndex(0);
    }
    return page;
}

void Ribbon::setCurrentPage(int index) {
    if (index < 0 || index >= m_tabs->count()) return;
    m_tabs->setCurrentIndex(index);
}

} // namespace towel::ui
