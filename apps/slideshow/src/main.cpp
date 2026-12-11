#include "towelcommon/slideshow_doc_window.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("TowelOffice Slideshow"));
    QApplication::setOrganizationName(QStringLiteral("TowelOffice"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    towel::ui::SlideshowDocWindow w;
    if (app.arguments().size() > 1) w.openPath(app.arguments().at(1));
    w.show();
    return app.exec();
}
