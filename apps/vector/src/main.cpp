#include "towelcommon/canvas_doc_window.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Vector"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    towel::ui::CanvasDocWindow w(
        QStringLiteral("Vector"), QStringLiteral("vector"), QStringLiteral("twv"),
        QStringLiteral("TowelOffice Vector (*.twv);;All files (*.*)"),
        1000.0, 700.0);
    if (app.arguments().size() > 1) w.openPath(app.arguments().at(1));
    w.show();
    return app.exec();
}
