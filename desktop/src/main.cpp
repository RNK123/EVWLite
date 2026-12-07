#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "web/EvwWebProfile.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    evw::configureChromiumFlags();

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("EVWLite"));
    app.setOrganizationName(QStringLiteral("EVWLite"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
    app.setStyleSheet(evw::darkThemeQss());

    evw::MainWindow win;
    win.show();
    return app.exec();
}
