#include "util/DiagnosticLogger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextStream>
#include <QtGlobal>

#include <cstdlib>
#include <cstring>
#include <exception>
#include <mutex>
#include <unistd.h>

namespace evw::DiagnosticLogger {
namespace {

std::mutex g_mutex;
QString g_logPath;
QString g_logDir;
bool g_dirCreated = false;
qint64 g_cachedSize = -1;
qint64 g_maxBytes = 128 * 1024;
QtMessageHandler g_prevQtHandler = nullptr;
std::terminate_handler g_prevTerminate = nullptr;
bool g_installed = false;
thread_local bool g_inQtMessageHandler = false;

void resetCacheLocked(const QString& path) {
    g_logDir = path.isEmpty() ? QString() : QFileInfo(path).absolutePath();
    g_dirCreated = false;
    g_cachedSize = -1;
}

struct ReentrancyGuard {
    bool active = false;
    ReentrancyGuard() : active(!g_inQtMessageHandler) {
        if (active) g_inQtMessageHandler = true;
    }
    ~ReentrancyGuard() {
        if (active) g_inQtMessageHandler = false;
    }
    ReentrancyGuard(const ReentrancyGuard&) = delete;
    ReentrancyGuard& operator=(const ReentrancyGuard&) = delete;
};

void writeLineLocked(const QString& path, qint64 maxBytes, const QString& level, const QString& tag, const QString& msg) {
    if (path.isEmpty()) return;
    const QString dir = QFileInfo(path).absolutePath();
    if (dir != g_logDir) {
        g_logDir = dir;
        g_dirCreated = false;
        g_cachedSize = -1;
    }
    if (!g_dirCreated) {
        if (QDir().mkpath(g_logDir)) {
            g_dirCreated = true;
        }
    }
    if (g_cachedSize < 0) {
        g_cachedSize = QFileInfo(path).size();
    }

    if (g_cachedSize >= maxBytes) {
        const QString backup = path + QStringLiteral(".1");
        QFile::remove(backup);
        QFile::rename(path, backup);
        g_cachedSize = 0;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append)) {
        return;
    }
    QString clean = msg;
    clean.replace(QLatin1Char('\r'), QLatin1Char(' '));
    clean.replace(QLatin1Char('\n'), QLatin1Char(' '));
    const QString ts = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    const QString line = QStringLiteral("[%1] %2 [%3] %4\n").arg(ts, level, tag, clean);
    const QByteArray bytes = line.toUtf8();
    const qint64 written = file.write(bytes);
    if (written > 0) {
        g_cachedSize += written;
    }
}

void qtMessageHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    ReentrancyGuard guard;
    if (!guard.active) return;

    if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg) {
        const QString level = (type == QtWarningMsg)
            ? QStringLiteral("WARN")
            : (type == QtCriticalMsg ? QStringLiteral("ERROR") : QStringLiteral("FATAL"));
        const QString tag = (ctx.category && ctx.category[0] != '\0')
            ? QString::fromUtf8(ctx.category)
            : QStringLiteral("qt");
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            writeLineLocked(g_logPath, g_maxBytes, level, tag, msg);
        }
    }
    if (g_prevQtHandler) {
        g_prevQtHandler(type, ctx, msg);
    }
}

void terminateHandler() {
    QString detail = QStringLiteral("std::terminate called");
    if (auto eptr = std::current_exception()) {
        try {
            std::rethrow_exception(eptr);
        } catch (const std::exception& ex) {
            detail = QStringLiteral("Uncaught exception: %1").arg(QString::fromUtf8(ex.what()));
        } catch (...) {
            detail = QStringLiteral("Uncaught non-std exception");
        }
    }
    {
        std::unique_lock<std::mutex> lock(g_mutex, std::try_to_lock);
        if (lock.owns_lock()) {
            writeLineLocked(g_logPath, g_maxBytes, QStringLiteral("FATAL"), QStringLiteral("terminate"), detail);
        } else {
            static constexpr char kPrefix[] = "FATAL [terminate] std::terminate (logger mutex busy)\n";
            const auto ignored = ::write(STDERR_FILENO, kPrefix, sizeof(kPrefix) - 1);
            (void)ignored;
        }
    }
    if (g_prevTerminate) {
        g_prevTerminate();
    }
    std::abort();
}

} // namespace

QString defaultLogPath() {
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::homePath() + QStringLiteral("/.local/share/EVWLite");
    }
    return QDir(dir).filePath(QStringLiteral("diagnostics.log"));
}

void install(const QString& customLogPath, qint64 maxBytes) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const QString newPath = customLogPath.isEmpty() ? defaultLogPath() : customLogPath;
    if (newPath != g_logPath) {
        g_logPath = newPath;
        resetCacheLocked(g_logPath);
    }
    g_maxBytes = maxBytes > 256 ? maxBytes : 128 * 1024;
    if (!g_installed) {
        g_prevQtHandler = qInstallMessageHandler(qtMessageHandler);
        g_prevTerminate = std::set_terminate(terminateHandler);
        g_installed = true;
    }
}

void uninstall() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_installed) {
        qInstallMessageHandler(g_prevQtHandler);
        std::set_terminate(g_prevTerminate);
        g_prevQtHandler = nullptr;
        g_prevTerminate = nullptr;
        g_installed = false;
    }
    g_logPath.clear();
    resetCacheLocked(g_logPath);
}

void record(const QString& level, const QString& tag, const QString& message) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_logPath.isEmpty()) {
        g_logPath = defaultLogPath();
        resetCacheLocked(g_logPath);
    }
    writeLineLocked(g_logPath, g_maxBytes, level, tag, message);
}

QStringList readRecent(int maxLines, const QString& customLogPath) {
    QString path;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        path = !customLogPath.isEmpty() ? customLogPath : (g_logPath.isEmpty() ? defaultLogPath() : g_logPath);
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    QStringList lines;
    QTextStream in(&file);
    while (!in.atEnd()) {
        lines.append(in.readLine());
    }
    if (maxLines > 0 && lines.size() > maxLines) {
        return lines.mid(lines.size() - maxLines);
    }
    return lines;
}

QString escapeForTerminal(const QString& line) {
    QString escaped;
    escaped.reserve(line.size());
    for (const QChar ch : line) {
        if (ch.category() == QChar::Other_Control) {
            escaped += QStringLiteral("\\x%1").arg(static_cast<unsigned int>(ch.unicode()), 2, 16, QLatin1Char('0'));
        } else {
            escaped += ch;
        }
    }
    return escaped;
}

} // namespace evw::DiagnosticLogger
