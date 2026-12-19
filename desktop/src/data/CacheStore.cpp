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
    QString safe = key;
    safe.replace(QLatin1Char('/'), QLatin1Char('_'));
    safe.replace(QLatin1Char('\\'), QLatin1Char('_'));
    safe.replace(QStringLiteral(".."), QStringLiteral("_"));
    for (QChar& ch : safe) {
        const ushort u = ch.unicode();
        if (u < 0x20 || u == 0x7f) {
            ch = QLatin1Char('_');
        }
    }
    return m_jsonDir + QLatin1Char('/') + safe + QStringLiteral(".cache");
}

QString CacheStore::imagePathFor(const QString& url) const {
    const QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Sha256).toHex();
    return m_imageDir + QLatin1Char('/') + QString::fromLatin1(hash);
}

void CacheStore::saveJson(const QString& key, const QByteArray& data) const {
    QSaveFile f(jsonPathFor(key));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(data);
        f.commit();
    }
}

QByteArray CacheStore::loadJson(const QString& key, qint64 maxAgeSeconds, bool* isStale) const {
    const QString path = jsonPathFor(key);
    QFileInfo fi(path);
    if (!fi.exists()) {
        if (isStale) *isStale = true;
        return {};
    }
    const qint64 age = QDateTime::currentSecsSinceEpoch() - fi.lastModified().toSecsSinceEpoch();
    if (isStale) {
        *isStale = (age > maxAgeSeconds);
    }
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) {
        return f.readAll();
    }
    return {};
}

void CacheStore::saveImage(const QString& url, const QByteArray& data) const {
    if (data.isEmpty()) return;
    QSaveFile f(imagePathFor(url));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(data);
        f.commit();
    }
}

QByteArray CacheStore::loadImage(const QString& url) const {
    QFile f(imagePathFor(url));
    if (f.open(QIODevice::ReadOnly)) {
        return f.readAll();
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
