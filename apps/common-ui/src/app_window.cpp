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

    // Align the Qt palette with the flat theme so native-drawn pieces (menus,
    // dialogs, item views) match the stylesheet in both light and dark mode.
    QPalette p = pal;
    p.setColor(QPalette::Window, QColor(tokens.background));
    p.setColor(QPalette::WindowText, QColor(tokens.text));
    p.setColor(QPalette::Base, QColor(tokens.surface));
    p.setColor(QPalette::AlternateBase, QColor(tokens.stripe));
    p.setColor(QPalette::Text, QColor(tokens.text));
    p.setColor(QPalette::Button, QColor(tokens.surfaceAlt));
    p.setColor(QPalette::ButtonText, QColor(tokens.text));
    p.setColor(QPalette::Highlight, QColor(tokens.accent));
    p.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
    p.setColor(QPalette::PlaceholderText, QColor(tokens.mutedText));
    p.setColor(QPalette::Mid, QColor(tokens.border));
    p.setColor(QPalette::Dark, QColor(tokens.border));
    p.setColor(QPalette::Shadow, QColor(tokens.border));
    p.setColor(QPalette::Link, QColor(tokens.accent));
    p.setColor(QPalette::LinkVisited, QColor(tokens.accentPressed));
    p.setColor(QPalette::ToolTipBase, QColor(tokens.surface));
    p.setColor(QPalette::ToolTipText, QColor(tokens.text));
    qApp->setPalette(p);
}

} // namespace towel::ui
