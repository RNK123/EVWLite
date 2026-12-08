#include "util/DiagnosticLogger.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtDebug>

#include <cstdio>
#include <cstdlib>

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
            std::exit(1);                                                                \
        }                                                                                \
    } while (0)

int main() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString logFile = QDir(tmp.path()).filePath(QStringLiteral("diagnostics.log"));

    evw::DiagnosticLogger::install(logFile, 512);
    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("webengine"), QStringLiteral("js_err\nline2"));
    qWarning() << "evw_qt_warning";

    const QStringList lines = evw::DiagnosticLogger::readRecent(10, logFile);
    CHECK(lines.size() == 2);
    CHECK(lines[0].contains(QStringLiteral("ERROR [webengine] js_err line2")));
    CHECK(lines[1].contains(QStringLiteral("WARN")));
    CHECK(lines[1].contains(QStringLiteral("evw_qt_warning")));

    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("rot"), QString(600, QLatin1Char('X')));
    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("post"), QStringLiteral("rotated_ok"));
    CHECK(QFile::exists(logFile + QStringLiteral(".1")));
    const QStringList post = evw::DiagnosticLogger::readRecent(10, logFile);
    CHECK(post.size() == 1);
    CHECK(post[0].contains(QStringLiteral("rotated_ok")));

    evw::DiagnosticLogger::uninstall();
    std::printf("EVWLite DiagnosticLogger tests passed!\n");
    return 0;
}
