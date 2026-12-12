#include "launcher_window.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QWidget>

namespace {
struct AppEntry {
    const char* name;
    const char* description;
    const char* exe;
};

static const AppEntry kApps[] = {
    {"Database", "Tables, queries, and SQL over a local SQLite database.", "towel-database"},
    {"Writer", "Word processor for documents.", "towel-writer"},
    {"Spreadsheet", "Sheets, formulas, charts, and data tools.", "towel-spreadsheet"},
    {"Slideshow", "Presentations and speaker mode.", "towel-slideshow"},
    {"Desktop Publishing", "Page layout and print-ready PDF output.", "towel-desktop-publishing"},
    {"Vector", "Vector drawing and SVG/PDF export.", "towel-vector"},
};
}

LauncherWindow::LauncherWindow(QWidget* parent)
    : towel::ui::AppWindow(QStringLiteral("Launcher"), parent) {
    buildUi();
}

void LauncherWindow::buildUi() {
    auto* root = new QWidget(this);
    auto* outer = new QVBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* header = new QFrame(root);
    header->setObjectName("launcherHeader");
    header->setStyleSheet("QFrame#launcherHeader { background: #2B579A; } QLabel { color: white; background: transparent; }");
    auto* hl = new QHBoxLayout(header);
    hl->setContentsMargins(20, 14, 20, 14);
    auto* title = new QLabel(QStringLiteral("TowelOffice"), header);
    QFont tf = title->font(); tf.setPointSize(18); tf.setBold(true); title->setFont(tf);
    auto* subtitle = new QLabel(QStringLiteral("  Office Suite"), header);
    QFont sf = subtitle->font(); sf.setPointSize(11); subtitle->setFont(sf);
    subtitle->setStyleSheet("color: #D6E4F5;");
    hl->addWidget(title);
    hl->addWidget(subtitle);
    hl->addStretch(1);
    auto* ver = new QLabel(QStringLiteral("v0.1.0"), header);
    ver->setStyleSheet("color: #D6E4F5;");
    hl->addWidget(ver);
    outer->addWidget(header);

    auto* body = new QWidget(root);
    auto* layout = new QHBoxLayout(body);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(16);

    auto* left = new QFrame(body);
    left->setFrameShape(QFrame::StyledPanel);
    auto* leftL = new QVBoxLayout(left);
    leftL->setContentsMargins(10, 10, 10, 10);
    auto* appsLabel = new QLabel(QStringLiteral("Applications"), left);
    QFont al = appsLabel->font(); al.setBold(true); al.setPointSize(10); appsLabel->setFont(al);
    m_apps = new QListWidget(left);
    m_apps->setAlternatingRowColors(true);
    for (const auto& app : kApps) {
        auto* item = new QListWidgetItem(QString::fromUtf8(app.name), m_apps);
        item->setData(Qt::UserRole, QString::fromUtf8(app.exe));
        item->setData(Qt::UserRole + 1, QString::fromUtf8(app.description));
        item->setToolTip(QString::fromUtf8(app.description));
    }
    m_apps->setCurrentRow(0);

    m_description = new QLabel(left);
    m_description->setWordWrap(true);
    m_description->setObjectName("muted");
    m_description->setMinimumHeight(36);
    connect(m_apps, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur, QListWidgetItem*) {
        if (cur) m_description->setText(cur->data(Qt::UserRole + 1).toString());
    });
    if (m_apps->currentItem()) m_description->setText(m_apps->currentItem()->data(Qt::UserRole + 1).toString());

    auto* btnRow = new QHBoxLayout();
    auto* launch = new QPushButton(QStringLiteral("Open"), left);
    launch->setObjectName("primary");
    auto* locationBtn = new QPushButton(QStringLiteral("Open file location"), left);
    btnRow->addWidget(launch);
    btnRow->addWidget(locationBtn);
    btnRow->addStretch(1);
    connect(launch, &QPushButton::clicked, this, &LauncherWindow::launchSelected);
    connect(m_apps, &QListWidget::itemDoubleClicked, this, &LauncherWindow::launchSelected);
    connect(locationBtn, &QPushButton::clicked, this, [this]() {
        const QString dir = QCoreApplication::applicationDirPath();
        QMessageBox::information(this, QStringLiteral("Install location"), QStringLiteral("Applications are located in:\n%1").arg(dir));
    });

    leftL->addWidget(appsLabel);
    leftL->addWidget(m_apps, 1);
    leftL->addWidget(m_description);
    leftL->addLayout(btnRow);

    auto* right = new QFrame(body);
    right->setFrameShape(QFrame::StyledPanel);
    auto* rightL = new QVBoxLayout(right);
    rightL->setContentsMargins(10, 10, 10, 10);
    auto* recentTitle = new QLabel(QStringLiteral("Recent documents"), right);
    QFont rt = recentTitle->font(); rt.setBold(true); rt.setPointSize(10); recentTitle->setFont(rt);
    auto* recentList = new QListWidget(right);
    recentList->setAlternatingRowColors(true);

    QSettings settings(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
    const QStringList recent = settings.value(QStringLiteral("recentFiles")).toStringList();
    if (recent.isEmpty()) {
        recentList->addItem(QStringLiteral("No recent documents."));
        recentList->item(0)->setFlags(Qt::NoItemFlags);
        recentList->item(0)->setForeground(QColor("#666666"));
    } else {
        for (const QString& p : recent) {
            auto* it = new QListWidgetItem(QFileInfo(p).fileName(), recentList);
            it->setToolTip(p);
            it->setData(Qt::UserRole, p);
        }
    }
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        const QString p = it->data(Qt::UserRole).toString();
        if (p.isEmpty()) return;
        const QString ext = QFileInfo(p).suffix().toLower();
        QString exe;
        if (ext == "twd") exe = "towel-writer";
        else if (ext == "tws") exe = "towel-spreadsheet";
        else if (ext == "twl") exe = "towel-slideshow";
        else if (ext == "twp") exe = "towel-desktop-publishing";
        else if (ext == "twv") exe = "towel-vector";
        else if (ext == "twdb" || ext == "db" || ext == "sqlite") exe = "towel-database";
        if (exe.isEmpty()) { QMessageBox::information(this, QStringLiteral("Open"), QStringLiteral("Unknown file type: %1").arg(ext)); return; }
        const QString exePath = QDir(QCoreApplication::applicationDirPath()).filePath(exe);
        if (!QProcess::startDetached(exePath, {p})) {
            QMessageBox::warning(this, QStringLiteral("Open failed"), QStringLiteral("Could not start %1 for %2").arg(exe, p));
        }
    });

    auto* infoTitle = new QLabel(QStringLiteral("About"), right);
    QFont itf = infoTitle->font(); itf.setBold(true); itf.setPointSize(10); infoTitle->setFont(itf);
    auto* info = new QLabel(QStringLiteral("TowelOffice is a free, open source, offline desktop office suite.\n\nNo network access. No telemetry. No AI features.\n\nFile format version: 1.0"), right);
    info->setWordWrap(true);
    info->setObjectName("muted");

    auto* tip = new QLabel(QStringLiteral("Tip: open apps from here or double-click a .twd/.tws/.twl/.twp/.twv/.twdb file after install."), right);
    tip->setWordWrap(true);
    tip->setObjectName("muted");

    rightL->addWidget(recentTitle);
    rightL->addWidget(recentList, 1);
    rightL->addSpacing(8);
    rightL->addWidget(infoTitle);
    rightL->addWidget(info);
    rightL->addSpacing(8);
    rightL->addWidget(tip);

    layout->addWidget(left, 2);
    layout->addWidget(right, 3);
    outer->addWidget(body, 1);
    setCentralWidget(root);
}

void LauncherWindow::launchSelected() {
    auto* item = m_apps->currentItem();
    if (!item) return;
    const QString exeName = item->data(Qt::UserRole).toString();
    const QString exePath = QDir(QCoreApplication::applicationDirPath()).filePath(exeName);
    const bool started = QProcess::startDetached(exePath, {});
    if (!started) {
        QMessageBox::warning(this, QStringLiteral("Launch failed"),
            QStringLiteral("Could not start %1.\n\nLooked for: %2\n\nIn a development build, run the app executable directly from the build output.").arg(exeName, exePath));
    } else {
        statusBar()->showMessage(QStringLiteral("Started %1").arg(item->text()));
    }
}
