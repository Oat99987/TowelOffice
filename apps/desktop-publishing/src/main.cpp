#include "towelcommon/canvas_doc_window.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Desktop Publishing"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    towel::ui::CanvasDocWindow w(
        QStringLiteral("Desktop Publishing"), QStringLiteral("desktop_publishing"),
        QStringLiteral("twp"),
        QStringLiteral("TowelOffice Desktop Publishing (*.twp);;All files (*.*)"),
        595.0, 842.0);
    if (app.arguments().size() > 1) w.openPath(app.arguments().at(1));
    w.show();
    return app.exec();
}
