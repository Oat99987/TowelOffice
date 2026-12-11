#include "launcher_window.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Launcher"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    LauncherWindow window;
    window.show();
    return app.exec();
}
