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

static int g_reentrantCalls = 0;

static void reentrantPrevHandler(QtMsgType /*type*/, const QMessageLogContext& /*ctx*/, const QString& msg) {
    if (msg.contains(QStringLiteral("trigger_reentry")) && g_reentrantCalls == 0) {
        ++g_reentrantCalls;
        qWarning() << "nested_reentrant_warning";
    }
}

int main() {
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString logFile = QDir(tmp.path()).filePath(QStringLiteral("diagnostics.log"));

    QtMessageHandler origHandler = qInstallMessageHandler(reentrantPrevHandler);
    evw::DiagnosticLogger::install(logFile, 512);
    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("webengine"), QStringLiteral("js_err\nline2"));
    qWarning() << "evw_qt_warning";
    qWarning() << "trigger_reentry";
    CHECK(g_reentrantCalls == 1);

    const QStringList lines = evw::DiagnosticLogger::readRecent(10, logFile);
    CHECK(lines.size() == 3);
    CHECK(lines[0].contains(QStringLiteral("ERROR [webengine] js_err line2")));
    CHECK(lines[1].contains(QStringLiteral("WARN")));
    CHECK(lines[1].contains(QStringLiteral("evw_qt_warning")));
    CHECK(lines[2].contains(QStringLiteral("trigger_reentry")));

    CHECK(evw::DiagnosticLogger::escapeForTerminal(QStringLiteral("source\x1b:42 café\x009b\t\x007f"))
          == QStringLiteral("source\\x1b:42 café\\x9b\\x09\\x7f"));

    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("rot"), QString(600, QLatin1Char('X')));
    evw::DiagnosticLogger::record(QStringLiteral("ERROR"), QStringLiteral("post"), QStringLiteral("rotated_ok"));
    CHECK(QFile::exists(logFile + QStringLiteral(".1")));
    const QStringList post = evw::DiagnosticLogger::readRecent(10, logFile);
    CHECK(post.size() == 1);
    CHECK(post[0].contains(QStringLiteral("rotated_ok")));

    evw::DiagnosticLogger::uninstall();
    qInstallMessageHandler(origHandler);
    std::printf("EVWLite DiagnosticLogger tests passed!\n");
    return 0;
}
