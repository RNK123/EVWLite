#pragma once

#include <QByteArray>
#include <QString>

namespace evw {

class CacheStore {
public:
    explicit CacheStore(const QString& baseDir = QString());

    void saveJson(const QString& key, const QByteArray& data) const;
    QByteArray loadJson(const QString& key, qint64 maxAgeSeconds, bool* isStale = nullptr) const;

    void saveImage(const QString& url, const QByteArray& data) const;
    QByteArray loadImage(const QString& url, qint64 maxBytes = -1) const;

    static void pruneImageCacheDir(const QString& imageDir,
                                   qint64 maxBytes = 128LL * 1024LL * 1024LL,
                                   qint64 maxAgeSeconds = 14LL * 24LL * 3600LL);

    QString imageDir() const { return m_imageDir; }

private:
    QString jsonPathFor(const QString& key) const;
    QString imagePathFor(const QString& url) const;

    QString m_jsonDir;
    QString m_imageDir;
};

} // namespace evw
