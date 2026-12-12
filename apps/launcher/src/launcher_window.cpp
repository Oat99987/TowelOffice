#include "launcher_window.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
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
    const char* color;
};

static const AppEntry kApps[] = {
    {"Database", "Browse tables, run SQL, and manage local SQLite data.", "towel-database", "#107C10"},
    {"Writer", "Write documents with rich text, tables, and offline spell check.", "towel-writer", "#0F6CBD"},
    {"Spreadsheet", "Build sheets with formulas plus CSV, XLSX, and ODS interchange.", "towel-spreadsheet", "#217346"},
    {"Slideshow", "Create presentations with editable text and speaker notes.", "towel-slideshow", "#C43E1C"},
    {"Desktop Publishing", "Lay out pages for print and export polished PDFs.", "towel-desktop-publishing", "#7719AA"},
    {"Vector", "Draw shapes and text, then export print-ready PDFs.", "towel-vector", "#038387"},
};

QString executableForSuffix(const QString& suffix) {
    const QString ext = suffix.toLower();
    if (ext == QStringLiteral("twd")) return QStringLiteral("towel-writer");
    if (ext == QStringLiteral("tws")) return QStringLiteral("towel-spreadsheet");
    if (ext == QStringLiteral("twl")) return QStringLiteral("towel-slideshow");
    if (ext == QStringLiteral("twp")) return QStringLiteral("towel-desktop-publishing");
    if (ext == QStringLiteral("twv")) return QStringLiteral("towel-vector");
    if (ext == QStringLiteral("twdb") || ext == QStringLiteral("db") || ext == QStringLiteral("sqlite"))
        return QStringLiteral("towel-database");
    return QString();
}
} // namespace

LauncherWindow::LauncherWindow(QWidget* parent)
    : towel::ui::AppWindow(QStringLiteral("Launcher"), parent) {
    buildUi();
    resize(1040, 660);
}

void LauncherWindow::buildUi() {
    auto* root = new QWidget(this);
    auto* outer = new QVBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---------------------------------------------------------------- header
    auto* header = new QFrame(root);
    header->setObjectName(QStringLiteral("launcherHeader"));
    auto* headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(24, 16, 24, 16);
    headerLayout->setSpacing(10);

    auto* brand = new QLabel(QStringLiteral("TowelOffice"), header);
    brand->setObjectName(QStringLiteral("brandTitle"));
    auto* subtitle = new QLabel(QStringLiteral("Free, open source, offline office suite"), header);
    subtitle->setObjectName(QStringLiteral("brandSubtitle"));
    auto* version = new QLabel(QStringLiteral("v0.1.0"), header);
    version->setObjectName(QStringLiteral("versionPill"));

    headerLayout->addWidget(brand);
    headerLayout->addWidget(subtitle, 0, Qt::AlignBottom);
    headerLayout->addStretch(1);
    headerLayout->addWidget(version, 0, Qt::AlignVCenter);
    outer->addWidget(header);

    // ------------------------------------------------------------------ body
    auto* body = new QWidget(root);
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(20, 18, 20, 18);
    bodyLayout->setSpacing(18);

    auto* appsColumn = new QWidget(body);
    auto* appsLayout = new QVBoxLayout(appsColumn);
    appsLayout->setContentsMargins(0, 0, 0, 0);
    appsLayout->setSpacing(10);

    auto* appsTitle = new QLabel(QStringLiteral("Applications"), appsColumn);
    appsTitle->setObjectName(QStringLiteral("panelTitle"));
    appsLayout->addWidget(appsTitle);

    auto* grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(12);

    int index = 0;
    for (const auto& app : kApps) {
        const QString name = QString::fromUtf8(app.name);
        const QString description = QString::fromUtf8(app.description);
        const QString exe = QString::fromUtf8(app.exe);
        const QColor accent(QString::fromLatin1(app.color));

        auto* card = new QPushButton(appsColumn);
        card->setObjectName(QStringLiteral("appCard"));
        card->setCursor(Qt::PointingHandCursor);
        card->setMinimumHeight(112);
        card->setAccessibleName(name);

        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(14, 12, 14, 12);
        cardLayout->setSpacing(4);

        auto* topRow = new QHBoxLayout();
        topRow->setContentsMargins(0, 0, 0, 0);
        topRow->setSpacing(10);
        auto* badge = new QLabel(name.left(1), card);
        badge->setFixedSize(38, 38);
        badge->setAlignment(Qt::AlignCenter);
        badge->setStyleSheet(QStringLiteral("background: %1; color: white; border-radius: 7px; "
                                            "font-size: 17px; font-weight: 600;")
                                 .arg(accent.name()));
        auto* cardTitle = new QLabel(name, card);
        cardTitle->setObjectName(QStringLiteral("cardTitle"));
        topRow->addWidget(badge, 0, Qt::AlignTop);
        topRow->addWidget(cardTitle, 1, Qt::AlignVCenter);
        cardLayout->addLayout(topRow);

        auto* cardDescription = new QLabel(description, card);
        cardDescription->setObjectName(QStringLiteral("cardDescription"));
        cardDescription->setWordWrap(true);
        cardDescription->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        cardLayout->addWidget(cardDescription, 1);

        auto* cardPath = new QLabel(exe + QStringLiteral(".exe"), card);
        cardPath->setObjectName(QStringLiteral("cardPath"));
        cardLayout->addWidget(cardPath);

        connect(card, &QPushButton::clicked, this, [this, exe, name]() { launchApp(exe, name); });
        grid->addWidget(card, index / 2, index % 2);
        ++index;
    }
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    appsLayout->addLayout(grid);
    appsLayout->addStretch(1);

    // ---------------------------------------------------------------- sidebar
    auto* panel = new QFrame(body);
    panel->setObjectName(QStringLiteral("panel"));
    panel->setMinimumWidth(320);
    panel->setMaximumWidth(380);
    auto* panelLayout = new QVBoxLayout(panel);
    panelLayout->setContentsMargins(16, 14, 16, 14);
    panelLayout->setSpacing(8);

    auto* recentTitle = new QLabel(QStringLiteral("Recent documents"), panel);
    recentTitle->setObjectName(QStringLiteral("panelTitle"));
    auto* recentList = new QListWidget(panel);
    recentList->setAlternatingRowColors(false);
    recentList->setFrameShape(QFrame::NoFrame);

    QSettings settings(QStringLiteral("TowelOffice"), QStringLiteral("TowelOffice"));
    const QStringList recent = settings.value(QStringLiteral("recentFiles")).toStringList();
    if (recent.isEmpty()) {
        auto* item = new QListWidgetItem(QStringLiteral("No recent documents yet."), recentList);
        item->setFlags(Qt::NoItemFlags);
    } else {
        for (const QString& path : recent) {
            auto* item = new QListWidgetItem(QFileInfo(path).fileName(), recentList);
            item->setToolTip(path);
            item->setData(Qt::UserRole, path);
        }
    }
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (!item) return;
        openRecent(item->data(Qt::UserRole).toString());
    });

    auto* aboutTitle = new QLabel(QStringLiteral("About"), panel);
    aboutTitle->setObjectName(QStringLiteral("panelTitle"));
    auto* about = new QLabel(
        QStringLiteral("TowelOffice is a free, open source, offline suite. "
                       "The editors make no network calls and include no telemetry "
                       "or AI features.\n\nFiles use the open TowelOffice container "
                       "format, version 1.0."),
        panel);
    about->setWordWrap(true);
    about->setObjectName(QStringLiteral("muted"));

    panelLayout->addWidget(recentTitle);
    panelLayout->addWidget(recentList, 1);
    panelLayout->addSpacing(10);
    panelLayout->addWidget(aboutTitle);
    panelLayout->addWidget(about);

    bodyLayout->addWidget(appsColumn, 1);
    bodyLayout->addWidget(panel, 0);
    outer->addWidget(body, 1);

    setCentralWidget(root);
}

void LauncherWindow::launchApp(const QString& exe, const QString& name) {
    const QString exePath = QDir(QCoreApplication::applicationDirPath()).filePath(exe);
    if (!QProcess::startDetached(exePath, {})) {
        QMessageBox::warning(this, QStringLiteral("Launch failed"),
            QStringLiteral("Could not start %1.\n\nLooked for: %2\n\n"
                           "In a development build, run the app executable directly "
                           "from the build output.")
                .arg(name, exePath));
        return;
    }
    statusBar()->showMessage(QStringLiteral("Started %1").arg(name), 4000);
}

void LauncherWindow::openRecent(const QString& path) {
    if (path.isEmpty()) return;
    const QString exe = executableForSuffix(QFileInfo(path).suffix());
    if (exe.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Open"),
            QStringLiteral("Unknown file type: %1").arg(QFileInfo(path).suffix()));
        return;
    }
    const QString exePath = QDir(QCoreApplication::applicationDirPath()).filePath(exe);
    if (!QProcess::startDetached(exePath, {path})) {
        QMessageBox::warning(this, QStringLiteral("Open failed"),
            QStringLiteral("Could not start %1 for:\n%2").arg(exe, path));
    }
}
