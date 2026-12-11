#include "towelcommon/app_window.h"

#include "towelcommon/theme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QPalette>
#include <QStatusBar>
#include <QStyleFactory>
#include <QTranslator>

namespace towel::ui {

namespace {
// Optional offline translations. The apps ship without network access; if a
// matching .qm file is installed under resources/i18n it is loaded here.
void installBundledTranslations() {
    static bool attempted = false;
    static QTranslator translator;
    if (attempted) return;
    attempted = true;
    const QString base = QCoreApplication::applicationDirPath();
    const QStringList dirs = {
        QDir(base).filePath(QStringLiteral("resources/i18n")),
        QDir(base).filePath(QStringLiteral("../share/toweloffice/resources/i18n")),
    };
    for (const QString& dir : dirs) {
        const QString candidate = QDir(dir).filePath(
            QStringLiteral("toweloffice_%1.qm").arg(QLocale::system().name()));
        if (QFileInfo::exists(candidate) && translator.load(candidate)) {
            QCoreApplication::installTranslator(&translator);
            return;
        }
    }
}
} // namespace

AppWindow::AppWindow(const QString& appName, QWidget* parent)
    : QMainWindow(parent), m_appName(appName) {
    installBundledTranslations();
    setWindowTitle(m_appName + QStringLiteral(" - TowelOffice"));
    resize(1200, 800);
    statusBar()->showMessage(QStringLiteral("Ready"));
    // Prefer a classic desktop style (Fusion) for consistent, non-glowy Office/LO-like look.
    if (QStyleFactory::keys().contains(QStringLiteral("Fusion"), Qt::CaseInsensitive)) {
        QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    }
    applyDefaultTheme();
}

void AppWindow::applyDefaultTheme() {
    const QPalette pal = QApplication::palette();
    const int windowLightness = pal.color(QPalette::Window).lightness();
    const bool dark = windowLightness < 128;
    const ThemeTokens tokens = dark ? Theme::dark() : Theme::light();
    qApp->setStyleSheet(Theme::buildStyleSheet(tokens));

    // Also set palette for native-feeling widgets.
    QPalette p = pal;
    if (!dark) {
        p.setColor(QPalette::Window, QColor(tokens.background));
        p.setColor(QPalette::Base, QColor(tokens.surfaceAlt));
        p.setColor(QPalette::AlternateBase, QColor(tokens.surface));
        p.setColor(QPalette::Button, QColor(tokens.surfaceAlt));
        p.setColor(QPalette::Text, QColor(tokens.text));
        p.setColor(QPalette::WindowText, QColor(tokens.text));
        p.setColor(QPalette::Highlight, QColor("#CDE4FA"));
        p.setColor(QPalette::HighlightedText, QColor("#000000"));
        qApp->setPalette(p);
    }
}

} // namespace towel::ui
