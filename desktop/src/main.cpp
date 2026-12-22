#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "util/DiagnosticLogger.h"
#include "web/EvwWebProfile.h"

#include <QApplication>
#include <QIcon>
#include <cstdio>
#include <cstring>

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && std::strcmp(argv[i], "--logs") == 0) {
            const QStringList lines = evw::DiagnosticLogger::readRecent(50);
            if (lines.isEmpty()) {
                const auto path = evw::DiagnosticLogger::escapeForTerminal(evw::DiagnosticLogger::defaultLogPath());
                std::printf("Aucun log de diagnostic (%s).\n", path.toUtf8().constData());
            } else {
                for (const QString& line : lines) {
                    const auto escaped = evw::DiagnosticLogger::escapeForTerminal(line);
                    std::printf("%s\n", escaped.toUtf8().constData());
                }
            }
            return 0;
        }
    }

    evw::configureChromiumFlags();

#ifndef EVWLITE_APP_VERSION
#define EVWLITE_APP_VERSION "1.0.0"
#endif

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("EVWLite"));
    app.setOrganizationName(QStringLiteral("EVWLite"));
    app.setApplicationVersion(QStringLiteral(EVWLITE_APP_VERSION));
    app.setDesktopFileName(QStringLiteral("evwlite"));
    QIcon appIcon = QIcon::fromTheme(QStringLiteral("evwlite"));
    if (appIcon.pixmap(64, 64).isNull()) {
        appIcon = QIcon(QStringLiteral(":/icons/evwlite.png"));
    }
    app.setWindowIcon(appIcon);
    evw::DiagnosticLogger::install();
    app.setStyleSheet(evw::darkThemeQss());

    evw::MainWindow win;
    win.show();
    return app.exec();
}
