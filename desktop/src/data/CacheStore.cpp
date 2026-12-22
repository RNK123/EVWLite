#include "data/CacheStore.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVector>
#include <algorithm>

namespace evw {

CacheStore::CacheStore(const QString& baseDir) {
    const QString root = baseDir.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
        : baseDir;
    m_jsonDir = root + QStringLiteral("/json");
    m_imageDir = root + QStringLiteral("/images");
    QDir().mkpath(m_jsonDir);
    QDir().mkpath(m_imageDir);
}

QString CacheStore::jsonPathFor(const QString& key) const {
    bool needsSanitize = false;
    const qsizetype n = key.size();
    for (qsizetype i = 0; i < n; ++i) {
        const char16_t u = key[i].unicode();
        if (u == u'/' || u == u'\\' || u < 0x20 || u == 0x7f ||
            (u == u'.' && i + 1 < n && key[i + 1].unicode() == u'.')) {
            needsSanitize = true;
            break;
        }
    }

    QString out;
    out.reserve(m_jsonDir.size() + 1 + n + 6);
    out.append(m_jsonDir);
    out.append(QLatin1Char('/'));
    if (!needsSanitize) {
        out.append(key);
    } else {
        QString safe = key;
        safe.replace(QLatin1Char('/'), QLatin1Char('_'));
        safe.replace(QLatin1Char('\\'), QLatin1Char('_'));
        safe.replace(QLatin1StringView(".."), QLatin1StringView("_"));
        for (QChar& ch : safe) {
            const char16_t u = ch.unicode();
            if (u < 0x20 || u == 0x7f) {
                ch = QLatin1Char('_');
            }
        }
        out.append(safe);
    }
    out.append(QLatin1StringView(".cache"));
    return out;
}

QString CacheStore::imagePathFor(const QString& url) const {
    const QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex();
    QString out;
    out.reserve(m_imageDir.size() + 1 + hash.size());
    out.append(m_imageDir);
    out.append(QLatin1Char('/'));
    out.append(QLatin1StringView(hash.constData(), hash.size()));
    return out;
}

void CacheStore::saveJson(const QString& key, const QByteArray& data) const {
    QSaveFile f(jsonPathFor(key));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(data);
        f.commit();
    }
}

QByteArray CacheStore::loadJson(const QString& key, qint64 maxAgeSeconds, bool* isStale) const {
    QFile f(jsonPathFor(key));
    if (!f.open(QIODevice::ReadOnly)) {
        if (isStale) *isStale = true;
        return {};
    }
    if (isStale) {
        const QDateTime mtime = f.fileTime(QFileDevice::FileModificationTime);
        const qint64 age = mtime.isValid()
            ? (QDateTime::currentSecsSinceEpoch() - mtime.toSecsSinceEpoch())
            : (maxAgeSeconds + 1);
        *isStale = (age > maxAgeSeconds);
    }
    return f.readAll();
}

void CacheStore::saveImage(const QString& url, const QByteArray& data) const {
    if (data.isEmpty()) return;
    QSaveFile f(imagePathFor(url));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(data);
        f.commit();
    }
}

QByteArray CacheStore::loadImage(const QString& url, qint64 maxBytes) const {
    QFile f(imagePathFor(url));
    if (f.open(QIODevice::ReadOnly)) {
        if (maxBytes < 0) return f.readAll();
        if (f.size() > maxBytes) return {};
        QByteArray data = f.read(maxBytes);
        if (f.atEnd()) return data;
    }
    return {};
}

void CacheStore::pruneImageCacheDir(const QString& imageDir, qint64 maxBytes, qint64 maxAgeSeconds) {
    QDir dir(imageDir);
    if (!dir.exists()) return;

    const qint64 nowSecs = QDateTime::currentSecsSinceEpoch();
    const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    struct FileEntry {
        QString path;
        qint64 size;
        qint64 mtimeSecs;
    };
    QVector<FileEntry> kept;
    kept.reserve(entries.size());
    qint64 totalBytes = 0;

    for (const QFileInfo& fi : entries) {
        const qint64 mtime = fi.lastModified().toSecsSinceEpoch();
        if (maxAgeSeconds > 0 && (nowSecs - mtime) > maxAgeSeconds) {
            QFile::remove(fi.absoluteFilePath());
            continue;
        }
        const qint64 sz = fi.size();
        totalBytes += sz;
        kept.push_back({fi.absoluteFilePath(), sz, mtime});
    }

    if (maxBytes > 0 && totalBytes > maxBytes) {
        std::sort(kept.begin(), kept.end(), [](const FileEntry& a, const FileEntry& b) {
            return a.mtimeSecs < b.mtimeSecs;
        });
        for (const auto& f : kept) {
            if (totalBytes <= maxBytes) break;
            if (QFile::remove(f.path)) {
                totalBytes -= f.size;
            }
        }
    }
}

} // namespace evw
