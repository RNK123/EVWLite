#include "data/EvwRepository.h"
#include "data/EvwParsers.h"
#include "ui/ImageUtils.h"

#include <QBuffer>
#include <QDateTime>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QSharedPointer>
#include <QThread>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>

namespace evw {

namespace {
constexpr qint64 kEventsTtl = 300;     // 5 min
constexpr qint64 kDetailTtl = 300;     // 5 min
constexpr qint64 kRankingsTtl = 900;   // 15 min
constexpr qint64 kResultsTtl = 300;    // 5 min
constexpr qint64 kHomeHeroTtl = 300;   // 5 min
constexpr qint64 kHeroCssTtl = 900;    // 15 min
constexpr qint64 kMediaTtl = 86400;    // 24 h
constexpr int kRawPixmapCacheKb = 48 * 1024;    // 48 MiB
constexpr int kScaledPixmapCacheKb = 48 * 1024; // 48 MiB

int pixmapCostKb(const QPixmap& px) {
    if (px.isNull()) return 1;
    const qint64 bytes = static_cast<qint64>(px.width()) * px.height() * std::max(1, px.depth() / 8);
    return static_cast<int>(std::max<qint64>(1, (bytes + 1023) / 1024));
}

// Snaps a requested max dimension up to the nearest bucket so decode/scaling
// work and cache keys are shared across similar requests.
int quantizeMaxDim(int d) {
    static constexpr int kBuckets[] = {320, 640, 960, 1600};
    for (const int b : kBuckets) {
        if (d <= b) return b;
    }
    return 1600;
}

template <typename Map>
void evictOldestIfFull(Map& map, qsizetype maxSize = 30) {
    if (map.size() < maxSize) return;
    auto oldest = map.begin();
    for (auto it = map.begin(); it != map.end(); ++it) {
        if (it.value().first < oldest.value().first) {
            oldest = it;
        }
    }
    if (oldest != map.end()) {
        map.erase(oldest);
    }
}

QNetworkRequest makeRequest(const QString& url,
                             bool bypassCache = false,
                             const CacheStore::HttpCacheMeta& meta = {}) {
    QString finalUrl = url;
    if (bypassCache) {
        const QChar sep = finalUrl.contains(QLatin1Char('?')) ? QLatin1Char('&') : QLatin1Char('?');
        finalUrl.append(sep);
        finalUrl.append(QStringLiteral("_ts=%1").arg(QDateTime::currentSecsSinceEpoch()));
    }
    QNetworkRequest req{QUrl(finalUrl)};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) EVWLite/1.0"));
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, true);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    if (bypassCache) {
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
        req.setRawHeader("Cache-Control", "no-cache");
        req.setRawHeader("Pragma", "no-cache");
    } else {
        if (!meta.etag.isEmpty()) {
            req.setRawHeader("If-None-Match", meta.etag);
        }
        if (!meta.lastModified.isEmpty()) {
            req.setRawHeader("If-Modified-Since", meta.lastModified);
        }
    }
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
    if (!img.isNull()) {
        // Pre-convert off-thread so QPixmap::fromImage avoids GUI-thread format conversion.
        const QImage::Format targetFmt = img.hasAlphaChannel()
            ? QImage::Format_ARGB32_Premultiplied
            : QImage::Format_RGB32;
        if (img.format() != targetFmt) {
            img.convertTo(targetFmt);
        }
    }
    return img;
}
template <typename Parsed, typename ParseFn, typename IsValidFn, typename DeliverFn, typename ClearInFlightFn>
void runCachedFetch(QThreadPool& workerPool,
                    const QPointer<EvwRepository>& self,
                    const CacheStore& cache,
                    const QString& key,
                    qint64 ttlSecs,
                    bool forceRefresh,
                    ParseFn parseFn,
                    IsValidFn isValidFn,
                    DeliverFn deliverFn,
                    ClearInFlightFn clearInFlightFn,
                    const std::function<void(const CacheStore::HttpCacheMeta&)>& startNetworkFetch) {
    if (forceRefresh) {
        startNetworkFetch({});
        return;
    }
    (void)QtConcurrent::run(&workerPool, [self, cache, key, ttlSecs, parseFn, isValidFn, deliverFn, clearInFlightFn, startNetworkFetch]() {
        bool stale = true;
        const QByteArray cached = cache.loadJson(key, ttlSecs, &stale);
        const Parsed parsed = cached.isEmpty() ? Parsed{} : parseFn(cached);
        const CacheStore::HttpCacheMeta meta = (!cached.isEmpty() && stale) ? cache.loadMeta(key) : CacheStore::HttpCacheMeta{};
        QMetaObject::invokeMethod(self, [self, stale, parsed, meta, isValidFn, deliverFn, clearInFlightFn, startNetworkFetch]() {
            if (!self) return;
            const bool valid = isValidFn(parsed);
            if (valid) {
                deliverFn(parsed);
                if (!stale) {
                    clearInFlightFn();
                    return;
                }
            }
            startNetworkFetch(valid ? meta : CacheStore::HttpCacheMeta{});
        }, Qt::QueuedConnection);
    });
}
} // namespace

EvwRepository::EvwRepository(QObject* parent)
    : QObject(parent),
      m_pixmapCache(kRawPixmapCacheKb),
      m_scaledCache(kScaledPixmapCacheKb) {
    m_workerPool.setMaxThreadCount(std::clamp(QThread::idealThreadCount() / 2, 2, 4));
    m_nam.connectToHostEncrypted(QStringLiteral("evwsports.com"));
    m_nam.connectToHostEncrypted(QStringLiteral("live.evwsports.com"));
    const QString imgDir = m_cache.imageDir();
    (void)QtConcurrent::run(&m_workerPool, [imgDir]() {
        CacheStore::pruneImageCacheDir(imgDir);
    });
}

void EvwRepository::saveJsonAsync(const QString& key, const QByteArray& data) {
    const CacheStore cache = m_cache;
    (void)QtConcurrent::run(&m_workerPool, [cache, key, data]() {
        cache.saveJson(key, data);
    });
}

void EvwRepository::releaseInFlightFetch(const QString& key) {
    auto it = m_inFlightFetches.find(key);
    if (it != m_inFlightFetches.end()) {
        if (--it.value() <= 0) {
            m_inFlightFetches.erase(it);
        }
    }
}

void EvwRepository::fetchUrl(const QString& url,
                             const std::function<void(const QByteArray&, const CacheStore::HttpCacheMeta&)>& onSuccess,
                             const QString& context,
                             const std::function<void()>& onError,
                             bool bypassCache,
                             const CacheStore::HttpCacheMeta& requestMeta,
                             const std::function<void(const CacheStore::HttpCacheMeta&)>& onNotModified) {
    QNetworkReply* reply = m_nam.get(makeRequest(url, bypassCache, requestMeta));
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess, context, onError, onNotModified]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        CacheStore::HttpCacheMeta respMeta;
        respMeta.etag = reply->rawHeader("ETag").trimmed();
        respMeta.lastModified = reply->rawHeader("Last-Modified").trimmed();
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        const QByteArray body = (netErr == QNetworkReply::NoError && status != 304) ? reply->readAll() : QByteArray();
        reply->deleteLater();

        if (status == 304) {
            if (onNotModified) {
                onNotModified(respMeta);
            } else if (onError) {
                onError();
            }
            return;
        }
        if (netErr != QNetworkReply::NoError) {
            if (onError) onError();
            if (!context.isEmpty()) emit errorOccurred(context, errStr);
            return;
        }
        onSuccess(body, respMeta);
    });
}

QVector<EventSummary> EvwRepository::combineDiscoveredEvents(const QVector<EventSummary>& wpEvents,
                                                             const EventSummary& hero,
                                                             const QVector<EventSummary>& tribeEvents,
                                                             qint64 nowUtcMs) {
    const qint64 now = nowUtcMs > 0 ? nowUtcMs : QDateTime::currentMSecsSinceEpoch();
    QVector<EventSummary> combined = wpEvents;
    if (!hero.slug.isEmpty() || hero.startTimeUtcMs > 0 || !hero.title.isEmpty()) {
        mergeHeroEventIntoList(combined, hero, now);
    }
    if (!tribeEvents.isEmpty()) {
        mergeTribeEventsIntoList(combined, tribeEvents, now);
    }
    sortEventsList(combined);
    return combined;
}

void EvwRepository::rebuildAndEmitEvents(bool fromCache) {
    if (m_wpEventsMem.second.isEmpty() && m_inFlightFetches.value(QStringLiteral("events_list_v2")) > 0) {
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const auto combined = combineDiscoveredEvents(m_wpEventsMem.second, m_heroEventMem.second, m_tribeEventsMem.second, now);
    if (combined.isEmpty()) return;
    m_eventsMem = {now, combined};
    emit eventsListReady(combined, fromCache);
}

void EvwRepository::fetchHomeHeroAsync(bool forceRefresh) {
    if (m_homeUrl.isEmpty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && m_heroLastCheckedMs > 0 && (now - m_heroLastCheckedMs) < kHomeHeroTtl * 1000) {
        return;
    }
    const QString key = QStringLiteral("home_hero");
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;

    auto finishHero = [self, key](const QByteArray& htmlData, const QByteArray& cssData, bool fromCache) {
        if (!self) return;
        (void)QtConcurrent::run(&self->m_workerPool, [self, key, htmlData, cssData, fromCache]() {
            const qint64 parsedNow = QDateTime::currentMSecsSinceEpoch();
            const EventSummary hero = htmlData.isEmpty()
                ? EventSummary{}
                : parseHomeHeroEvent(QString::fromUtf8(htmlData), QString::fromUtf8(cssData), parsedNow);
            QMetaObject::invokeMethod(self, [self, key, hero, parsedNow, fromCache]() {
                if (!self) return;
                self->m_heroLastCheckedMs = parsedNow;
                self->releaseInFlightFetch(key);
                if (!hero.slug.isEmpty() || hero.startTimeUtcMs > 0 || !hero.title.isEmpty()) {
                    self->m_heroEventMem = {parsedNow, hero};
                    self->rebuildAndEmitEvents(fromCache);
                }
            }, Qt::QueuedConnection);
        });
    };

    auto startHeroNetwork = [this, self, cache, key, forceRefresh, finishHero](
                                const CacheStore::HttpCacheMeta& htmlReqMeta,
                                const QByteArray& fallbackCss) {
        fetchUrl(
            m_homeUrl,
            [this, self, cache, key, forceRefresh, finishHero, fallbackCss](
                const QByteArray& htmlData, const CacheStore::HttpCacheMeta& respMeta) {
                if (!self) return;
                if (!htmlData.isEmpty()) {
                    (void)QtConcurrent::run(&m_workerPool, [cache, htmlData, respMeta]() {
                        cache.saveJson(QStringLiteral("home_hero_html"), htmlData, respMeta);
                    });
                }
                const QString cssUrl = htmlData.isEmpty()
                    ? QString()
                    : extractAviaHeroCssUrl(QString::fromUtf8(htmlData));
                if (cssUrl.isEmpty()) {
                    finishHero(htmlData, {}, false);
                    return;
                }
                (void)QtConcurrent::run(&m_workerPool, [self, cache, cssUrl, htmlData, fallbackCss, forceRefresh, finishHero]() {
                    bool cssStale = true;
                    const QByteArray cachedCss = forceRefresh
                        ? QByteArray()
                        : cache.loadJson(QStringLiteral("home_hero_css"), kHeroCssTtl, &cssStale);
                    const CacheStore::HttpCacheMeta cssMeta = (!cachedCss.isEmpty() && cssStale)
                        ? cache.loadMeta(QStringLiteral("home_hero_css"))
                        : CacheStore::HttpCacheMeta{};
                    const QByteArray effectiveCss = !cachedCss.isEmpty() ? cachedCss : fallbackCss;
                    QMetaObject::invokeMethod(self, [self, cache, cssUrl, htmlData, effectiveCss, cssStale, cssMeta, forceRefresh, finishHero]() {
                        if (!self) return;
                        if (!forceRefresh && !cssStale && !effectiveCss.isEmpty()) {
                            finishHero(htmlData, effectiveCss, false);
                            return;
                        }
                        self->fetchUrl(
                            cssUrl,
                            [self, cache, htmlData, finishHero](const QByteArray& cssBytes, const CacheStore::HttpCacheMeta& cssRespMeta) {
                                if (!self) return;
                                if (!cssBytes.isEmpty()) {
                                    (void)QtConcurrent::run(&self->m_workerPool, [cache, cssBytes, cssRespMeta]() {
                                        cache.saveJson(QStringLiteral("home_hero_css"), cssBytes, cssRespMeta);
                                    });
                                }
                                finishHero(htmlData, cssBytes, false);
                            },
                            QString(),
                            [htmlData, effectiveCss, finishHero]() {
                                finishHero(htmlData, effectiveCss, false);
                            },
                            forceRefresh,
                            cssMeta,
                            [self, cache, htmlData, effectiveCss, finishHero](const CacheStore::HttpCacheMeta& cssRespMeta) {
                                if (!self) return;
                                (void)QtConcurrent::run(&self->m_workerPool, [cache, cssRespMeta]() {
                                    cache.touchJson(QStringLiteral("home_hero_css"));
                                    if (!cssRespMeta.isEmpty()) cache.saveMeta(QStringLiteral("home_hero_css"), cssRespMeta);
                                });
                                finishHero(htmlData, effectiveCss, false);
                            });
                    }, Qt::QueuedConnection);
                });
            },
            QString(),
            [self, key]() {
                if (!self) return;
                self->m_heroLastCheckedMs = QDateTime::currentMSecsSinceEpoch();
                self->releaseInFlightFetch(key);
            },
            forceRefresh,
            htmlReqMeta,
            [self, cache, key](const CacheStore::HttpCacheMeta& respMeta) {
                if (!self) return;
                self->m_heroLastCheckedMs = QDateTime::currentMSecsSinceEpoch();
                self->releaseInFlightFetch(key);
                (void)QtConcurrent::run(&self->m_workerPool, [cache, respMeta]() {
                    cache.touchJson(QStringLiteral("home_hero_html"));
                    if (!respMeta.isEmpty()) cache.saveMeta(QStringLiteral("home_hero_html"), respMeta);
                });
            });
    };

    if (forceRefresh) {
        startHeroNetwork({}, {});
        return;
    }

    (void)QtConcurrent::run(&m_workerPool, [self, cache, key, startHeroNetwork]() {
        bool htmlStale = true;
        const QByteArray cachedHtml = cache.loadJson(QStringLiteral("home_hero_html"), kHomeHeroTtl, &htmlStale);
        bool cssStale = true;
        const QByteArray cachedCss = cache.loadJson(QStringLiteral("home_hero_css"), kHeroCssTtl, &cssStale);
        const CacheStore::HttpCacheMeta htmlMeta = (!cachedHtml.isEmpty() && htmlStale)
            ? cache.loadMeta(QStringLiteral("home_hero_html"))
            : CacheStore::HttpCacheMeta{};
        const qint64 parsedNow = QDateTime::currentMSecsSinceEpoch();
        const EventSummary cachedHero = cachedHtml.isEmpty()
            ? EventSummary{}
            : parseHomeHeroEvent(QString::fromUtf8(cachedHtml), QString::fromUtf8(cachedCss), parsedNow);
        QMetaObject::invokeMethod(self, [self, key, cachedHtml, cachedCss, htmlStale, htmlMeta, cachedHero, parsedNow, startHeroNetwork]() {
            if (!self) return;
            if (!cachedHero.slug.isEmpty() || cachedHero.startTimeUtcMs > 0 || !cachedHero.title.isEmpty()) {
                self->m_heroEventMem = {parsedNow, cachedHero};
                self->rebuildAndEmitEvents(true);
            }
            if (!cachedHtml.isEmpty() && !htmlStale) {
                self->m_heroLastCheckedMs = parsedNow;
                self->releaseInFlightFetch(key);
                return;
            }
            startHeroNetwork(htmlMeta, cachedCss);
        }, Qt::QueuedConnection);
    });
}

void EvwRepository::fetchTribeEventsAsync(bool forceRefresh) {
    if (m_tribeUrl.isEmpty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && m_tribeLastCheckedMs > 0 && (now - m_tribeLastCheckedMs) < kEventsTtl * 1000) {
        return;
    }
    const QString key = QStringLiteral("tribe_events");
    const QString cacheKey = QStringLiteral("tribe_events_v1");
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;

    auto startNetworkFetch = [this, self, cache, key, cacheKey, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        fetchUrl(
            m_tribeUrl,
            [self, cache, key, cacheKey](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
                if (!self) return;
                (void)QtConcurrent::run(&self->m_workerPool, [self, cache, key, cacheKey, data, respMeta]() {
                    const qint64 parsedNow = QDateTime::currentMSecsSinceEpoch();
                    QJsonParseError err{};
                    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
                    const bool validJson = (err.error == QJsonParseError::NoError) && (doc.isObject() || doc.isArray());
                    const auto parsed = validJson ? parseTribeEventsJson(data, parsedNow) : QVector<EventSummary>{};
                    if (validJson) cache.saveJson(cacheKey, data, respMeta);
                    QMetaObject::invokeMethod(self, [self, key, parsed, parsedNow]() {
                        if (!self) return;
                        self->m_tribeLastCheckedMs = parsedNow;
                        self->releaseInFlightFetch(key);
                        self->m_tribeEventsMem = {parsedNow, parsed};
                        if (!parsed.isEmpty()) self->rebuildAndEmitEvents(false);
                    }, Qt::QueuedConnection);
                });
            },
            QString(),
            [self, key]() {
                if (!self) return;
                self->m_tribeLastCheckedMs = QDateTime::currentMSecsSinceEpoch();
                self->releaseInFlightFetch(key);
            },
            forceRefresh,
            reqMeta,
            [self, cache, key, cacheKey](const CacheStore::HttpCacheMeta& respMeta) {
                if (!self) return;
                self->m_tribeLastCheckedMs = QDateTime::currentMSecsSinceEpoch();
                self->releaseInFlightFetch(key);
                (void)QtConcurrent::run(&self->m_workerPool, [cache, cacheKey, respMeta]() {
                    cache.touchJson(cacheKey);
                    if (!respMeta.isEmpty()) cache.saveMeta(cacheKey, respMeta);
                });
            });
    };

    runCachedFetch<QVector<EventSummary>>(
        m_workerPool, self, cache, cacheKey, kEventsTtl, forceRefresh,
        [](const QByteArray& cached) { return parseTribeEventsJson(cached, QDateTime::currentMSecsSinceEpoch()); },
        [](const QVector<EventSummary>& p) { return !p.isEmpty(); },
        [self](const QVector<EventSummary>& p) {
            const qint64 ts = QDateTime::currentMSecsSinceEpoch();
            self->m_tribeEventsMem = {ts, p};
            self->m_tribeLastCheckedMs = ts;
            self->rebuildAndEmitEvents(true);
        },
        [self, key]() {
            self->m_tribeLastCheckedMs = QDateTime::currentMSecsSinceEpoch();
            self->releaseInFlightFetch(key);
        },
        startNetworkFetch);
}

void EvwRepository::fetchEventsList(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const bool wpMemFresh = !forceRefresh && !m_wpEventsMem.second.isEmpty()
        && (now - m_wpEventsMem.first) < kEventsTtl * 1000;
    if (wpMemFresh) {
        rebuildAndEmitEvents(true);
        fetchHomeHeroAsync(false);
        fetchTribeEventsAsync(false);
        return;
    }

    const QString key = QStringLiteral("events_list_v2");
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) {
        fetchHomeHeroAsync(false);
        fetchTribeEventsAsync(false);
        return;
    }
    ++m_inFlightFetches[key];

    // Always run Home Hero and Tribe Events discovery independently so fresh WP
    // cache or HTTP 304 on WP pages never skips upcoming event discovery.
    fetchHomeHeroAsync(forceRefresh);
    fetchTribeEventsAsync(forceRefresh);

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;

    auto startNetworkFetch = [this, self, cache, key, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString base = m_wpApiBase + QStringLiteral(
            "/pages?per_page=100&orderby=date&order=desc&_fields=id,slug,title,modified,link");
        QNetworkReply* reply = m_nam.get(makeRequest(base + QLatin1String("&page=1"), forceRefresh, reqMeta));
        connect(reply, &QNetworkReply::finished, this, [this, self, reply, cache, key, base, forceRefresh]() {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            CacheStore::HttpCacheMeta respMeta;
            respMeta.etag = reply->rawHeader("ETag").trimmed();
            respMeta.lastModified = reply->rawHeader("Last-Modified").trimmed();
            int headerTotalPages = 0;
            for (const auto& hdr : reply->rawHeaderPairs()) {
                if (hdr.first.compare("X-WP-TotalPages", Qt::CaseInsensitive) == 0) {
                    headerTotalPages = hdr.second.trimmed().toInt();
                    break;
                }
            }
            const QNetworkReply::NetworkError netErr = reply->error();
            const QString errStr = reply->errorString();
            const QByteArray body = (netErr == QNetworkReply::NoError && status != 304)
                ? reply->readAll()
                : QByteArray();
            reply->deleteLater();
            if (!self) return;

            if (status == 304) {
                releaseInFlightFetch(key);
                const qint64 ts = QDateTime::currentMSecsSinceEpoch();
                if (!m_wpEventsMem.second.isEmpty()) {
                    m_wpEventsMem.first = ts;
                }
                rebuildAndEmitEvents(true);
                (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                    cache.touchJson(key);
                    if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
                });
                return;
            }
            if (netErr != QNetworkReply::NoError) {
                releaseInFlightFetch(key);
                rebuildAndEmitEvents(false);
                emit errorOccurred(QStringLiteral("Événements"), errStr);
                return;
            }

            auto finishCombined = [self, cache, key](const QByteArray& json, const CacheStore::HttpCacheMeta& meta) {
                if (!self) return;
                (void)QtConcurrent::run(&self->m_workerPool, [self, cache, key, json, meta]() {
                    const auto parsed = parseEventsList(json);
                    if (!parsed.isEmpty()) cache.saveJson(key, json, meta);
                    QMetaObject::invokeMethod(self, [self, key, parsed]() {
                        if (!self) return;
                        self->releaseInFlightFetch(key);
                        if (!parsed.isEmpty()) {
                            self->m_wpEventsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                        }
                        self->rebuildAndEmitEvents(false);
                    }, Qt::QueuedConnection);
                });
            };

            const QJsonArray page1 = QJsonDocument::fromJson(body).array();
            const int totalPages = std::clamp(
                headerTotalPages > 0 ? headerTotalPages : (page1.size() >= 100 ? 2 : 1),
                1, 5);
            if (totalPages <= 1) {
                finishCombined(body, respMeta);
                return;
            }

            struct MultiPageCollector {
                QVector<QJsonArray> pages;
                int remaining = 0;
                bool allOk = true;
                CacheStore::HttpCacheMeta page1Meta;
            };
            auto collector = QSharedPointer<MultiPageCollector>::create();
            collector->pages.resize(totalPages);
            collector->pages[0] = page1;
            collector->remaining = totalPages - 1;
            collector->page1Meta = respMeta;

            auto onPageDone = [collector, finishCombined]() {
                if (--collector->remaining > 0) return;
                QJsonArray merged;
                for (const auto& arr : collector->pages) {
                    for (const auto& v : arr) merged.append(v);
                }
                finishCombined(
                    QJsonDocument(merged).toJson(QJsonDocument::Compact),
                    collector->allOk ? collector->page1Meta : CacheStore::HttpCacheMeta{});
            };

            for (int p = 2; p <= totalPages; ++p) {
                fetchUrl(
                    base + QStringLiteral("&page=%1").arg(p),
                    [collector, p, onPageDone](const QByteArray& dataP, const CacheStore::HttpCacheMeta&) {
                        collector->pages[p - 1] = QJsonDocument::fromJson(dataP).array();
                        onPageDone();
                    },
                    QString(),
                    [collector, onPageDone]() {
                        collector->allOk = false;
                        onPageDone();
                    },
                    forceRefresh);
            }
        });
    };

    runCachedFetch<QVector<EventSummary>>(
        m_workerPool, self, cache, key, kEventsTtl, forceRefresh,
        [](const QByteArray& cached) { return parseEventsList(cached); },
        [](const QVector<EventSummary>& p) { return !p.isEmpty(); },
        [self](const QVector<EventSummary>& p) {
            self->m_wpEventsMem = {QDateTime::currentMSecsSinceEpoch(), p};
            self->rebuildAndEmitEvents(true);
        },
        [self, key]() {
            self->releaseInFlightFetch(key);
            self->rebuildAndEmitEvents(true);
        },
        startNetworkFetch);
}

void EvwRepository::fetchEventDetail(int eventId, bool forceRefresh) {
    if (eventId <= 0) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh) {
        if (const auto it = m_eventDetailsMem.constFind(eventId);
            it != m_eventDetailsMem.constEnd() && it.value().second.id > 0 && (now - it.value().first) < kDetailTtl * 1000) {
            emit eventDetailReady(it.value().second, true);
            return;
        }
    }
    const QString key = QStringLiteral("event_detail_%1").arg(eventId);
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    auto startNetworkFetch = [this, key, eventId, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString url = m_wpApiBase + QStringLiteral("/pages/%1?_fields=id,slug,title,link,modified,content").arg(eventId);
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key, eventId](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, eventId, data, respMeta]() {
                const auto parsed = parseEventDetail(data);
                if (parsed.id > 0) cache.saveJson(key, data, respMeta);
                QMetaObject::invokeMethod(self, [self, key, eventId, parsed]() {
                    if (!self) return;
                    self->releaseInFlightFetch(key);
                    if (parsed.id > 0) {
                        if (!self->m_eventDetailsMem.contains(eventId)) {
                            evictOldestIfFull(self->m_eventDetailsMem, 30);
                        }
                        self->m_eventDetailsMem.insert(eventId, {QDateTime::currentMSecsSinceEpoch(), parsed});
                    }
                    emit self->eventDetailReady(parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Carte de l'événement"), [this, key]() {
            releaseInFlightFetch(key);
        }, forceRefresh, reqMeta, [this, cache, key, eventId](const CacheStore::HttpCacheMeta& respMeta) {
            releaseInFlightFetch(key);
            if (auto it = m_eventDetailsMem.find(eventId); it != m_eventDetailsMem.end()) {
                it.value().first = QDateTime::currentMSecsSinceEpoch();
            }
            (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                cache.touchJson(key);
                if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
            });
        });
    };

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    runCachedFetch<EventDetail>(
        m_workerPool, self, cache, key, kDetailTtl, forceRefresh,
        [](const QByteArray& cached) { return parseEventDetail(cached); },
        [](const EventDetail& p) { return p.id > 0; },
        [self, eventId](const EventDetail& p) {
            if (!self->m_eventDetailsMem.contains(eventId)) {
                evictOldestIfFull(self->m_eventDetailsMem, 30);
            }
            self->m_eventDetailsMem.insert(eventId, {QDateTime::currentMSecsSinceEpoch(), p});
            emit self->eventDetailReady(p, true);
        },
        [self, key]() { self->releaseInFlightFetch(key); },
        startNetworkFetch);
}

void EvwRepository::fetchRankings(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && !m_rankingsMem.second.isEmpty() && (now - m_rankingsMem.first) < kRankingsTtl * 1000) {
        emit rankingsReady(m_rankingsMem.second, true);
        return;
    }
    const QString key = QStringLiteral("rankings_html");
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    auto startNetworkFetch = [this, key, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString url = QStringLiteral("https://evwsports.com/rankings/");
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, data, respMeta]() {
                const auto parsed = parseRankingsHtml(QString::fromUtf8(data));
                if (!parsed.isEmpty()) cache.saveJson(key, data, respMeta);
                QMetaObject::invokeMethod(self, [self, key, parsed]() {
                    if (!self) return;
                    self->releaseInFlightFetch(key);
                    if (!parsed.isEmpty()) self->m_rankingsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                    emit self->rankingsReady(parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Classements"), [this, key]() {
            releaseInFlightFetch(key);
        }, forceRefresh, reqMeta, [this, cache, key](const CacheStore::HttpCacheMeta& respMeta) {
            releaseInFlightFetch(key);
            if (!m_rankingsMem.second.isEmpty()) {
                m_rankingsMem.first = QDateTime::currentMSecsSinceEpoch();
            }
            (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                cache.touchJson(key);
                if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
            });
        });
    };

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    runCachedFetch<QVector<RankingDivision>>(
        m_workerPool, self, cache, key, kRankingsTtl, forceRefresh,
        [](const QByteArray& cached) { return parseRankingsHtml(QString::fromUtf8(cached)); },
        [](const QVector<RankingDivision>& p) { return !p.isEmpty(); },
        [self](const QVector<RankingDivision>& p) {
            self->m_rankingsMem = {QDateTime::currentMSecsSinceEpoch(), p};
            emit self->rankingsReady(p, true);
        },
        [self, key]() { self->releaseInFlightFetch(key); },
        startNetworkFetch);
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
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    auto startNetworkFetch = [this, key, slug, promotion, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString url = m_wpApiBase + QStringLiteral("/pages?slug=%1&_fields=id,modified,content").arg(slug);
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key, promotion](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, promotion, data, respMeta]() {
                const auto parsed = parseResultsWpJson(data);
                if (!parsed.isEmpty()) cache.saveJson(key, data, respMeta);
                QMetaObject::invokeMethod(self, [self, key, promotion, parsed]() {
                    if (!self) return;
                    self->releaseInFlightFetch(key);
                    if (!parsed.isEmpty()) self->m_resultsMem.insert(promotion, {QDateTime::currentMSecsSinceEpoch(), parsed});
                    emit self->resultsReady(promotion, parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Résultats"), [this, key]() {
            releaseInFlightFetch(key);
        }, forceRefresh, reqMeta, [this, cache, key, promotion](const CacheStore::HttpCacheMeta& respMeta) {
            releaseInFlightFetch(key);
            if (auto it = m_resultsMem.find(promotion); it != m_resultsMem.end()) {
                it.value().first = QDateTime::currentMSecsSinceEpoch();
            }
            (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                cache.touchJson(key);
                if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
            });
        });
    };

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    runCachedFetch<QVector<ResultEvent>>(
        m_workerPool, self, cache, key, kResultsTtl, forceRefresh,
        [](const QByteArray& cached) { return parseResultsWpJson(cached); },
        [](const QVector<ResultEvent>& p) { return !p.isEmpty(); },
        [self, promotion](const QVector<ResultEvent>& p) {
            self->m_resultsMem.insert(promotion, {QDateTime::currentMSecsSinceEpoch(), p});
            emit self->resultsReady(promotion, p, true);
        },
        [self, key]() { self->releaseInFlightFetch(key); },
        startNetworkFetch);
}

void EvwRepository::fetchAthleteMedia(bool forceRefresh) {
    struct MediaReq { QString key; QString url; };
    QVector<MediaReq> reqs;
    reqs.reserve(4);
    reqs.append({QStringLiteral("athlete_media_p1"),
                 m_wpApiBase + QStringLiteral("/media?search=Athletes&per_page=100&page=1&_fields=title,source_url")});
    for (int page = 2; page <= 4; ++page) {
        reqs.append({QStringLiteral("athlete_media_all_p%1").arg(page),
                     m_wpApiBase + QStringLiteral("/media?per_page=100&page=%1&_fields=title,source_url").arg(page)});
    }

    for (const auto& r : reqs) {
        const QString key = r.key;
        const QString url = r.url;
        if (!forceRefresh && m_inFlightFetches.value(key) > 0) continue;
        ++m_inFlightFetches[key];

        auto startNetworkFetch = [this, key, url](const CacheStore::HttpCacheMeta& reqMeta) {
            const CacheStore cache = m_cache;
            fetchUrl(url, [this, cache, key](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
                QPointer<EvwRepository> self(this);
                (void)QtConcurrent::run(&m_workerPool, [self, cache, key, data, respMeta]() {
                    const auto parsed = parseAthleteMediaJson(data);
                    if (!parsed.isEmpty()) cache.saveJson(key, data, respMeta);
                    QMetaObject::invokeMethod(self, [self, key, parsed]() {
                        if (!self) return;
                        self->releaseInFlightFetch(key);
                        if (!parsed.isEmpty()) {
                            for (auto it = parsed.cbegin(); it != parsed.cend(); ++it) {
                                self->m_athleteMediaMem.insert(it.key(), it.value());
                            }
                            emit self->athleteMediaReady(parsed);
                        }
                    }, Qt::QueuedConnection);
                });
            }, QStringLiteral("Portraits athlètes"), [this, key]() {
                releaseInFlightFetch(key);
            }, false, reqMeta, [this, cache, key](const CacheStore::HttpCacheMeta& respMeta) {
                releaseInFlightFetch(key);
                (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                    cache.touchJson(key);
                    if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
                });
            });
        };

        const QPointer<EvwRepository> self(this);
        const CacheStore cache = m_cache;
        runCachedFetch<QHash<QString, QString>>(
            m_workerPool, self, cache, key, kMediaTtl, forceRefresh,
            [](const QByteArray& cached) { return parseAthleteMediaJson(cached); },
            [](const QHash<QString, QString>& p) { return !p.isEmpty(); },
            [self](const QHash<QString, QString>& p) {
                for (auto it = p.cbegin(); it != p.cend(); ++it) {
                    self->m_athleteMediaMem.insert(it.key(), it.value());
                }
                emit self->athleteMediaReady(p);
            },
            [self, key]() { self->releaseInFlightFetch(key); },
            startNetworkFetch);
    }
}

QVector<EventSummary> EvwRepository::cachedEvents() const {
    return m_eventsMem.second;
}

EventDetail EvwRepository::cachedEventDetail(int eventId) const {
    return m_eventDetailsMem.value(eventId).second;
}

QVector<RankingDivision> EvwRepository::cachedRankings() const {
    return m_rankingsMem.second;
}

QVector<ResultEvent> EvwRepository::cachedResults(const QString& promotion) const {
    return m_resultsMem.value(promotion).second;
}

QHash<QString, QString> EvwRepository::cachedAthleteMedia() const {
    return m_athleteMediaMem;
}

QHash<QString, QString> EvwRepository::cachedDivisionWeights() const {
    return buildDivisionWeightsMap(m_rankingsMem.second);
}

MatchCrossRefContext EvwRepository::matchCrossRefContext() const {
    MatchCrossRefContext ctx;
    ctx.rankings = m_rankingsMem.second;
    ctx.evwResults = m_resultsMem.value(QStringLiteral("EVW")).second;
    ctx.kottResults = m_resultsMem.value(QStringLiteral("KOTT")).second;
    ctx.athleteMedia = m_athleteMediaMem;
    ctx.divisionWeights = buildDivisionWeightsMap(m_rankingsMem.second);
    return ctx;
}

void EvwRepository::setEndpointsForTesting(const QString& wpApiBase,
                                           const QString& homeUrl,
                                           const QString& tribeUrl) {
    m_wpApiBase = wpApiBase;
    m_homeUrl = homeUrl;
    m_tribeUrl = tribeUrl;
    m_eventsMem = {};
    m_wpEventsMem = {};
    m_heroEventMem = {};
    m_tribeEventsMem = {};
    m_heroLastCheckedMs = 0;
    m_tribeLastCheckedMs = 0;
}

QPixmap EvwRepository::cachedPixmap(const QString& url) const {
    if (url.isEmpty()) return {};
    if (auto* entry = m_pixmapCache.object(url)) {
        return entry->pixmap;
    }
    return {};
}

QPixmap EvwRepository::cachedRoundedPixmap(const QString& url, const QSize& target, int radius) {
    if (url.isEmpty() || target.isEmpty()) return {};
    const int dprBucket = static_cast<int>(std::lround(effectivePixmapDpr() * 100.0));
    const QString key = QStringLiteral("rnd|%1|%2x%3|%4|%5")
        .arg(url)
        .arg(target.width())
        .arg(target.height())
        .arg(radius)
        .arg(dprBucket);
    if (auto* spx = m_scaledCache.object(key)) {
        return *spx;
    }
    const QPixmap base = cachedPixmap(url);
    if (base.isNull()) return {};
    const QPixmap rounded = roundedRectPixmap(base, target, radius);
    m_scaledCache.insert(key, new QPixmap(rounded), pixmapCostKb(rounded));
    return rounded;
}

QPixmap EvwRepository::cachedCircularAvatar(const QString& url, int diameter, const QColor& borderColor, qreal borderWidth, qreal opacity) {
    if (url.isEmpty() || diameter <= 0) return {};
    const int dprBucket = static_cast<int>(std::lround(effectivePixmapDpr() * 100.0));
    const QString key = QStringLiteral("circ|%1|%2|%3|%4|%5|%6")
        .arg(url)
        .arg(diameter)
        .arg(borderColor.rgba(), 0, 16)
        .arg(static_cast<int>(borderWidth * 10))
        .arg(static_cast<int>(opacity * 100))
        .arg(dprBucket);
    if (auto* spx = m_scaledCache.object(key)) {
        return *spx;
    }
    const QPixmap base = cachedPixmap(url);
    if (base.isNull()) return {};
    const QPixmap avatar = circularAvatarPixmap(base, diameter, borderColor, borderWidth, opacity);
    m_scaledCache.insert(key, new QPixmap(avatar), pixmapCostKb(avatar));
    return avatar;
}

void EvwRepository::requestImage(const QString& url, int maxDim) {
    if (url.isEmpty()) return;
    maxDim = quantizeMaxDim(maxDim);
    if (auto* entry = m_pixmapCache.object(url);
        entry && !entry->pixmap.isNull() && entry->maxDim >= maxDim) {
        emit imageReady(url, entry->pixmap);
        return;
    }
    if (auto it = m_inFlightImages.find(url); it != m_inFlightImages.end() && it.value().maxDim >= maxDim) {
        return;
    }
    auto& inflight = m_inFlightImages[url];
    if (maxDim > inflight.maxDim) inflight.maxDim = maxDim;
    ++inflight.count;

    auto releaseInFlightImage = [this, url]() {
        if (auto it = m_inFlightImages.find(url); it != m_inFlightImages.end()) {
            if (--it.value().count <= 0) {
                m_inFlightImages.erase(it);
            }
        }
    };

    QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    (void)QtConcurrent::run(&m_workerPool, [self, cache, url, maxDim, releaseInFlightImage]() {
        const QByteArray disk = cache.loadImage(url);
        if (!disk.isEmpty()) {
            const QImage img = decodeScaledImage(disk, maxDim);
            if (!img.isNull()) {
                QMetaObject::invokeMethod(self, [self, url, maxDim, img, releaseInFlightImage]() {
                    if (!self) return;
                    releaseInFlightImage();
                    const QPixmap px = QPixmap::fromImage(img, Qt::NoFormatConversion);
                    const auto* existing = self->m_pixmapCache.object(url);
                    if (!existing || existing->maxDim <= maxDim) {
                        self->m_pixmapCache.insert(url, new CachedPixmap{px, maxDim}, pixmapCostKb(px));
                    }
                    emit self->imageReady(url, px);
                }, Qt::QueuedConnection);
                return;
            }
        }

        QMetaObject::invokeMethod(self, [self, cache, url, maxDim, releaseInFlightImage]() {
            if (!self) return;
            QNetworkReply* reply = self->m_nam.get(makeRequest(url));
            connect(reply, &QNetworkReply::finished, self, [self, cache, reply, url, maxDim, releaseInFlightImage]() {
                reply->deleteLater();
                if (!self) return;
                if (reply->error() != QNetworkReply::NoError) {
                    releaseInFlightImage();
                    return;
                }
                const QByteArray bytes = reply->readAll();
                (void)QtConcurrent::run(&self->m_workerPool, [self, cache, url, bytes, maxDim, releaseInFlightImage]() {
                    const QImage img = decodeScaledImage(bytes, maxDim);
                    if (!img.isNull()) {
                        cache.saveImage(url, bytes);
                    }
                    QMetaObject::invokeMethod(self, [self, url, maxDim, img, releaseInFlightImage]() {
                        if (!self) return;
                        releaseInFlightImage();
                        if (!img.isNull()) {
                            const QPixmap px = QPixmap::fromImage(img, Qt::NoFormatConversion);
                            const auto* existing = self->m_pixmapCache.object(url);
                            if (!existing || existing->maxDim <= maxDim) {
                                self->m_pixmapCache.insert(url, new CachedPixmap{px, maxDim}, pixmapCostKb(px));
                            }
                            emit self->imageReady(url, px);
                        }
                    }, Qt::QueuedConnection);
                });
            });
        }, Qt::QueuedConnection);
    });
}

} // namespace evw
