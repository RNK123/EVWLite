#pragma once

#include <QByteArray>
#include <QString>

namespace evw {

class CacheStore {
public:
    struct HttpCacheMeta {
        QByteArray etag;
        QByteArray lastModified;
        bool isEmpty() const { return etag.isEmpty() && lastModified.isEmpty(); }
    };

    explicit CacheStore(const QString& baseDir = QString());

    void saveJson(const QString& key, const QByteArray& data) const;
    void saveJson(const QString& key, const QByteArray& data, const HttpCacheMeta& meta) const;
    void saveMeta(const QString& key, const HttpCacheMeta& meta) const;
    HttpCacheMeta loadMeta(const QString& key) const;
    bool touchJson(const QString& key) const;
    QByteArray loadJson(const QString& key, qint64 maxAgeSeconds, bool* isStale = nullptr) const;

    void saveImage(const QString& url, const QByteArray& data) const;
    QByteArray loadImage(const QString& url) const;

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
