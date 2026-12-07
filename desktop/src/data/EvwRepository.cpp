#include "data/EvwRepository.h"
#include "data/EvwParsers.h"
#include "ui/ImageUtils.h"

#include <QBuffer>
#include <QDateTime>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>

namespace evw {

namespace {
constexpr qint64 kEventsTtl = 900;     // 15 min
constexpr qint64 kDetailTtl = 900;     // 15 min
constexpr qint64 kRankingsTtl = 3600;  // 1 h
constexpr qint64 kResultsTtl = 3600;   // 1 h
constexpr qint64 kMediaTtl = 86400;    // 24 h

QNetworkRequest makeRequest(const QString& url) {
    QNetworkRequest req{QUrl(url)};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) EVWLite/1.0"));
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, true);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(15000);
    return req;
}
QImage decodeScaledImage(const QByteArray& bytes, int maxDim = 960) {
    QBuffer buf;
    buf.setData(bytes);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    if (sz.isValid() && (sz.width() > maxDim || sz.height() > maxDim)) {
        reader.setScaledSize(sz.scaled(maxDim, maxDim, Qt::KeepAspectRatio));
    }
    QImage img = reader.read();
    if (!img.isNull() && (img.width() > maxDim || img.height() > maxDim)) {
        img = img.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return img;
}
} // namespace

EvwRepository::EvwRepository(QObject* parent)
    : QObject(parent), m_pixmapCache(260), m_scaledCache(520) {
    m_nam.connectToHostEncrypted(QStringLiteral("evwsports.com"));
    m_nam.connectToHostEncrypted(QStringLiteral("live.evwsports.com"));
    const QString imgDir = m_cache.imageDir();
    (void)QtConcurrent::run([imgDir]() {
        CacheStore::pruneImageCacheDir(imgDir);
    });
}

void EvwRepository::fetchUrl(const QString& url,
                             const std::function<void(const QByteArray&)>& onSuccess,
                             const QString& context) {
    QNetworkReply* reply = m_nam.get(makeRequest(url));
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess, context]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(context, reply->errorString());
            return;
        }
        onSuccess(reply->readAll());
    });
}

void EvwRepository::fetchEventsList(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && !m_eventsMem.second.isEmpty() && (now - m_eventsMem.first) < kEventsTtl * 1000) {
        emit eventsListReady(m_eventsMem.second, true);
        return;
    }
    const QString key = QStringLiteral("events_list");
    bool stale = true;
    const QByteArray cached = m_cache.loadJson(key, kEventsTtl, &stale);
    if (!cached.isEmpty()) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, cached]() {
            const auto parsed = parseEventsList(cached);
            QMetaObject::invokeMethod(self, [self, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                emit self->eventsListReady(parsed, true);
            }, Qt::QueuedConnection);
        });
        if (!forceRefresh && !stale) return;
    }

    const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages?per_page=40&_fields=id,slug,title,modified,link");
    fetchUrl(url, [this, key](const QByteArray& data) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, key, data]() {
            const auto parsed = parseEventsList(data);
            QMetaObject::invokeMethod(self, [self, key, data, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) {
                    self->m_cache.saveJson(key, data);
                    self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                }
                emit self->eventsListReady(parsed, false);
            }, Qt::QueuedConnection);
        });
    }, QStringLiteral("Événements"));
}

void EvwRepository::fetchEventDetail(int eventId, bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh) {
        if (const auto it = m_eventDetailsMem.constFind(eventId);
            it != m_eventDetailsMem.constEnd() && it.value().second.id > 0 && (now - it.value().first) < kDetailTtl * 1000) {
            emit eventDetailReady(it.value().second, true);
            return;
        }
    }
    const QString key = QStringLiteral("event_detail_%1").arg(eventId);
    bool stale = true;
    const QByteArray cached = m_cache.loadJson(key, kDetailTtl, &stale);
    if (!cached.isEmpty()) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, eventId, cached]() {
            const auto parsed = parseEventDetail(cached);
            QMetaObject::invokeMethod(self, [self, eventId, parsed]() {
                if (!self) return;
                if (parsed.id > 0) {
                    if (self->m_eventDetailsMem.size() >= 30) self->m_eventDetailsMem.clear();
                    self->m_eventDetailsMem.insert(eventId, {QDateTime::currentMSecsSinceEpoch(), parsed});
                }
                emit self->eventDetailReady(parsed, true);
            }, Qt::QueuedConnection);
        });
        if (!forceRefresh && !stale) return;
    }

    const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages/%1?_fields=id,slug,title,link,modified,content").arg(eventId);
    fetchUrl(url, [this, key, eventId](const QByteArray& data) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, key, eventId, data]() {
            const auto parsed = parseEventDetail(data);
            QMetaObject::invokeMethod(self, [self, key, eventId, data, parsed]() {
                if (!self) return;
                if (parsed.id > 0) {
                    self->m_cache.saveJson(key, data);
                    if (self->m_eventDetailsMem.size() >= 30) self->m_eventDetailsMem.clear();
                    self->m_eventDetailsMem.insert(eventId, {QDateTime::currentMSecsSinceEpoch(), parsed});
                }
                emit self->eventDetailReady(parsed, false);
            }, Qt::QueuedConnection);
        });
    }, QStringLiteral("Carte de l'événement"));
}

void EvwRepository::fetchRankings(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && !m_rankingsMem.second.isEmpty() && (now - m_rankingsMem.first) < kRankingsTtl * 1000) {
        emit rankingsReady(m_rankingsMem.second, true);
        return;
    }
    const QString key = QStringLiteral("rankings_html");
    bool stale = true;
    const QByteArray cached = m_cache.loadJson(key, kRankingsTtl, &stale);
    if (!cached.isEmpty()) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, cached]() {
            const auto parsed = parseRankingsHtml(QString::fromUtf8(cached));
            QMetaObject::invokeMethod(self, [self, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) self->m_rankingsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                emit self->rankingsReady(parsed, true);
            }, Qt::QueuedConnection);
        });
        if (!forceRefresh && !stale) return;
    }

    const QString url = QStringLiteral("https://evwsports.com/rankings/");
    fetchUrl(url, [this, key](const QByteArray& data) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, key, data]() {
            const auto parsed = parseRankingsHtml(QString::fromUtf8(data));
            QMetaObject::invokeMethod(self, [self, key, data, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) {
                    self->m_cache.saveJson(key, data);
                    self->m_rankingsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                }
                emit self->rankingsReady(parsed, false);
            }, Qt::QueuedConnection);
        });
    }, QStringLiteral("Classements"));
}

void EvwRepository::fetchResults(const QString& promotion, bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh) {
        if (const auto it = m_resultsMem.constFind(promotion);
            it != m_resultsMem.constEnd() && !it.value().second.isEmpty() && (now - it.value().first) < kResultsTtl * 1000) {
            emit resultsReady(promotion, it.value().second, true);
            return;
        }
    }
    const QString slug = (promotion == QLatin1String("KOTT"))
        ? QStringLiteral("kott-results")
        : QStringLiteral("evw-results");
    const QString key = QStringLiteral("results_%1").arg(promotion);
    bool stale = true;
    const QByteArray cached = m_cache.loadJson(key, kResultsTtl, &stale);
    if (!cached.isEmpty()) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, promotion, cached]() {
            const auto parsed = parseResultsWpJson(cached);
            QMetaObject::invokeMethod(self, [self, promotion, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) self->m_resultsMem.insert(promotion, {QDateTime::currentMSecsSinceEpoch(), parsed});
                emit self->resultsReady(promotion, parsed, true);
            }, Qt::QueuedConnection);
        });
        if (!forceRefresh && !stale) return;
    }

    const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages?slug=%1&_fields=id,modified,content").arg(slug);
    fetchUrl(url, [this, key, promotion](const QByteArray& data) {
        QPointer<EvwRepository> self(this);
        (void)QtConcurrent::run([self, key, promotion, data]() {
            const auto parsed = parseResultsWpJson(data);
            QMetaObject::invokeMethod(self, [self, key, promotion, data, parsed]() {
                if (!self) return;
                if (!parsed.isEmpty()) {
                    self->m_cache.saveJson(key, data);
                    self->m_resultsMem.insert(promotion, {QDateTime::currentMSecsSinceEpoch(), parsed});
                }
                emit self->resultsReady(promotion, parsed, false);
            }, Qt::QueuedConnection);
        });
    }, QStringLiteral("Résultats"));
}

void EvwRepository::fetchAthleteMedia(bool forceRefresh) {
    struct MediaReq { QString key; QString url; };
    QVector<MediaReq> reqs;
    reqs.append({QStringLiteral("athlete_media_p1"),
                 QStringLiteral("https://evwsports.com/wp-json/wp/v2/media?search=Athletes&per_page=100&page=1&_fields=title,source_url")});
    for (int page = 1; page <= 4; ++page) {
        reqs.append({QStringLiteral("athlete_media_all_p%1").arg(page),
                     QStringLiteral("https://evwsports.com/wp-json/wp/v2/media?per_page=100&page=%1&_fields=title,source_url").arg(page)});
    }

    for (const auto& r : reqs) {
        bool stale = true;
        const QByteArray cached = m_cache.loadJson(r.key, kMediaTtl, &stale);
        if (!cached.isEmpty()) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run([self, cached]() {
                const auto parsed = parseAthleteMediaJson(cached);
                if (parsed.isEmpty()) return;
                QMetaObject::invokeMethod(self, [self, parsed]() {
                    if (self) emit self->athleteMediaReady(parsed);
                }, Qt::QueuedConnection);
            });
            if (!forceRefresh && !stale) continue;
        }

        const QString key = r.key;
        fetchUrl(r.url, [this, key](const QByteArray& data) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run([self, key, data]() {
                const auto parsed = parseAthleteMediaJson(data);
                QMetaObject::invokeMethod(self, [self, key, data, parsed]() {
                    if (!self || parsed.isEmpty()) return;
                    self->m_cache.saveJson(key, data);
                    emit self->athleteMediaReady(parsed);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Portraits athlètes"));
    }
}

QPixmap EvwRepository::cachedPixmap(const QString& url) const {
    if (url.isEmpty()) return {};
    if (auto* px = m_pixmapCache.object(url)) {
        return *px;
    }
    return {};
}

QPixmap EvwRepository::cachedRoundedPixmap(const QString& url, const QSize& target, int radius) {
    if (url.isEmpty() || target.isEmpty()) return {};
    const QString key = QStringLiteral("rnd|%1|%2x%3|%4")
        .arg(url)
        .arg(target.width())
        .arg(target.height())
        .arg(radius);
    if (auto* spx = m_scaledCache.object(key)) {
        return *spx;
    }
    const QPixmap base = cachedPixmap(url);
    if (base.isNull()) return {};
    const QPixmap rounded = roundedRectPixmap(base, target, radius);
    m_scaledCache.insert(key, new QPixmap(rounded));
    return rounded;
}

QPixmap EvwRepository::cachedCircularAvatar(const QString& url, int diameter, const QColor& borderColor, qreal borderWidth, qreal opacity) {
    if (url.isEmpty() || diameter <= 0) return {};
    const QString key = QStringLiteral("circ|%1|%2|%3|%4|%5")
        .arg(url)
        .arg(diameter)
        .arg(borderColor.rgba(), 0, 16)
        .arg(static_cast<int>(borderWidth * 10))
        .arg(static_cast<int>(opacity * 100));
    if (auto* spx = m_scaledCache.object(key)) {
        return *spx;
    }
    const QPixmap base = cachedPixmap(url);
    if (base.isNull()) return {};
    const QPixmap avatar = circularAvatarPixmap(base, diameter, borderColor, borderWidth, opacity);
    m_scaledCache.insert(key, new QPixmap(avatar));
    return avatar;
}

void EvwRepository::requestImage(const QString& url, int maxDim) {
    if (url.isEmpty()) return;
    const QPixmap existing = cachedPixmap(url);
    if (!existing.isNull()) {
        emit imageReady(url, existing);
        return;
    }
    if (m_inFlightImages.contains(url)) return;
    m_inFlightImages.insert(url);

    QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    (void)QtConcurrent::run([self, cache, url, maxDim]() {
        const QByteArray disk = cache.loadImage(url);
        if (!disk.isEmpty()) {
            const QImage img = decodeScaledImage(disk, maxDim);
            if (!img.isNull()) {
                QMetaObject::invokeMethod(self, [self, url, img]() {
                    if (!self) return;
                    self->m_inFlightImages.remove(url);
                    const QPixmap px = QPixmap::fromImage(img);
                    self->m_pixmapCache.insert(url, new QPixmap(px));
                    emit self->imageReady(url, px);
                }, Qt::QueuedConnection);
                return;
            }
        }

        QMetaObject::invokeMethod(self, [self, url, maxDim]() {
            if (!self) return;
            QNetworkReply* reply = self->m_nam.get(makeRequest(url));
            connect(reply, &QNetworkReply::finished, self, [self, reply, url, maxDim]() {
                reply->deleteLater();
                if (!self) return;
                if (reply->error() != QNetworkReply::NoError) {
                    self->m_inFlightImages.remove(url);
                    return;
                }
                const QByteArray bytes = reply->readAll();
                (void)QtConcurrent::run([self, url, bytes, maxDim]() {
                    const QImage img = decodeScaledImage(bytes, maxDim);
                    QMetaObject::invokeMethod(self, [self, url, bytes, img]() {
                        if (!self) return;
                        self->m_inFlightImages.remove(url);
                        if (!img.isNull()) {
                            self->m_cache.saveImage(url, bytes);
                            const QPixmap px = QPixmap::fromImage(img);
                            self->m_pixmapCache.insert(url, new QPixmap(px));
                            emit self->imageReady(url, px);
                        }
                    }, Qt::QueuedConnection);
                });
            });
        }, Qt::QueuedConnection);
    });
}

} // namespace evw
