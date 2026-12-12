#include "towelcommon/ribbon.h"

#include "towelcommon/icons.h"

#include <QAction>
#include <QActionEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>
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

RibbonGroup::RibbonGroup(const QString& caption, QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("ribbonGroup"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    m_outer = new QVBoxLayout(this);
    m_outer->setContentsMargins(7, 2, 7, 1);
    m_outer->setSpacing(0);

    m_widgets = new QHBoxLayout();
    m_widgets->setContentsMargins(1, 0, 1, 1);
    m_widgets->setSpacing(4);
    m_outer->addLayout(m_widgets);

    auto* actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(3);

    m_large = makeToolBar(this, true);
    actionRow->addWidget(m_large, 0, Qt::AlignTop);

    auto* smallColumn = new QVBoxLayout();
    smallColumn->setContentsMargins(0, 0, 0, 0);
    smallColumn->setSpacing(1);
    m_smallTop = makeToolBar(this, false);
    m_smallBottom = makeToolBar(this, false);
    smallColumn->addWidget(m_smallTop);
    smallColumn->addWidget(m_smallBottom);
    smallColumn->addStretch(1);
    actionRow->addLayout(smallColumn);

    m_outer->addLayout(actionRow);

    m_caption = new QLabel(caption, this);
    m_caption->setObjectName(QStringLiteral("ribbonGroupLabel"));
    m_caption->setAlignment(Qt::AlignHCenter);
    m_caption->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_outer->addWidget(m_caption);
}

QToolBar* RibbonGroup::makeToolBar(QWidget* parent, bool large) {
    auto* toolbar = new RibbonToolBar(parent);
    toolbar->setObjectName(large ? QStringLiteral("ribbonToolBar")
                                 : QStringLiteral("ribbonSmallToolBar"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setIconSize(large ? QSize(24, 24) : QSize(16, 16));
    toolbar->setToolButtonStyle(large ? Qt::ToolButtonTextUnderIcon : Qt::ToolButtonIconOnly);
    toolbar->setSizePolicy(large ? QSizePolicy::Minimum : QSizePolicy::Expanding,
                           QSizePolicy::Fixed);
    return toolbar;
}

QAction* RibbonGroup::addAction(const QString& text) { return addLargeAction(text); }

QAction* RibbonGroup::addLargeAction(const QString& text) {
    QAction* action = m_large->addAction(text);
    action->setToolTip(text);
    return action;
}

QAction* RibbonGroup::addSmallAction(const QString& text) {
    QToolBar* row = (m_smallIndex++ % 2 == 0) ? m_smallTop : m_smallBottom;
    QAction* action = row->addAction(text);
    action->setToolTip(text);
    return action;
}

void RibbonGroup::addSeparator() {
    m_large->addSeparator();
}

void RibbonGroup::addWidget(QWidget* widget) {
    m_widgets->addWidget(widget, 0, Qt::AlignVCenter);
}

void RibbonGroup::addSmallWidget(QWidget* widget) {
    m_widgets->addWidget(widget, 0, Qt::AlignVCenter);
}

RibbonPage::RibbonPage(QWidget* parent) : QWidget(parent) {
    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(3, 2, 3, 2);
    m_layout->setSpacing(0);
    m_layout->addStretch(1);
}

RibbonGroup* RibbonPage::addGroup(const QString& caption) {
    auto* group = new RibbonGroup(caption, this);

    // Thin vertical rule between adjacent groups, like Word's group dividers.
    if (m_layout->count() > 1) {
        auto* divider = new QFrame(this);
        divider->setObjectName(QStringLiteral("ribbonDivider"));
        divider->setFrameShape(QFrame::VLine);
        divider->setFrameShadow(QFrame::Plain);
        divider->setFixedWidth(1);
        m_layout->insertWidget(m_layout->count() - 1, divider);
    }

    m_layout->insertWidget(m_layout->count() - 1, group);
    return group;
}

Ribbon::Ribbon(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("ribbon"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* topRow = new QHBoxLayout();
    topRow->setContentsMargins(6, 1, 6, 0);
    topRow->setSpacing(4);

    m_quickBar = new QToolBar(this);
    m_quickBar->setObjectName(QStringLiteral("ribbonQuickBar"));
    m_quickBar->setMovable(false);
    m_quickBar->setFloatable(false);
    m_quickBar->setIconSize(QSize(16, 16));
    m_quickBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_quickBar->hide();
    topRow->addWidget(m_quickBar, 0, Qt::AlignVCenter);

    m_tabs = new QTabBar(this);
    m_tabs->setObjectName(QStringLiteral("ribbonTabs"));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    topRow->addWidget(m_tabs, 0, Qt::AlignVCenter);
    topRow->addStretch(1);
    root->addLayout(topRow);

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("ribbonPages"));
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

void Ribbon::addQuickAction(QAction* action) {
    if (!action) return;
    m_quickBar->addAction(action);
    m_quickBar->show();
}

void Ribbon::addQuickSeparator() {
    m_quickBar->addSeparator();
    m_quickBar->show();
}

} // namespace towel::ui
