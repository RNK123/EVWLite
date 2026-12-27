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
            emit errorOccurred(context, errStr);
            return;
        }
        onSuccess(body, respMeta);
    });
}

void EvwRepository::fetchEventsList(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && !m_eventsMem.second.isEmpty() && (now - m_eventsMem.first) < kEventsTtl * 1000) {
        emit eventsListReady(m_eventsMem.second, true);
        return;
    }
    const QString key = QStringLiteral("events_list");
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    // Emit the WP list, then merge the homepage hero event when available.
    // Non-blocking: the hero pass runs on the worker pool / network and falls
    // back to emitting the WP list as-is if the homepage or CSS fetch fails.
    auto finalizeList = [this, forceRefresh](QVector<EventSummary> events) {
        if (!events.isEmpty()) m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), events};
        const QPointer<EvwRepository> self(this);
        const CacheStore cache = m_cache;
        auto deliver = [self, cache, events](const QString& html, const QString& css) {
            if (!self) return;
            EventSummary hero;
            if (!html.isEmpty()) hero = parseHomeHeroEvent(html, css, QDateTime::currentMSecsSinceEpoch());
            auto merged = events;
            if (!hero.slug.isEmpty() || hero.startTimeUtcMs > 0) {
                mergeHeroEventIntoList(merged, hero, QDateTime::currentMSecsSinceEpoch());
            }
            if (!merged.isEmpty()) self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), merged};
            emit self->eventsListReady(merged, false);
            self->releaseInFlightFetch(QStringLiteral("events_list"));
        };
        (void)QtConcurrent::run(&m_workerPool, [self, cache, deliver, forceRefresh]() {
            if (!self) return;
            bool htmlStale = true;
            const QByteArray cachedHtmlBytes = cache.loadJson(QStringLiteral("home_hero_html"), kHomeHeroTtl, &htmlStale);
            const QString html = cachedHtmlBytes.isEmpty() ? QString() : QString::fromUtf8(cachedHtmlBytes);

            bool cssStale = true;
            const QByteArray cachedCssBytes = cache.loadJson(QStringLiteral("home_hero_css"), kHeroCssTtl, &cssStale);
            const QString fallbackCss = cachedCssBytes.isEmpty() ? QString() : QString::fromUtf8(cachedCssBytes);

            if (!forceRefresh && !htmlStale && !html.isEmpty()) {
                const QString cssUrl = extractAviaHeroCssUrl(html);
                if (cssUrl.isEmpty() || (!cssStale && !fallbackCss.isEmpty())) {
                    QMetaObject::invokeMethod(self, [self, deliver, html, cssUrl, fallbackCss]() {
                        if (self) deliver(html, cssUrl.isEmpty() ? QString() : fallbackCss);
                    }, Qt::QueuedConnection);
                    return;
                }
                const QString cssUrlCapture = cssUrl;
                QMetaObject::invokeMethod(self, [self, deliver, html, cssUrlCapture, fallbackCss, cache]() {
                    if (!self) return;
                    QNetworkReply* reply = self->m_nam.get(makeRequest(cssUrlCapture));
                    connect(reply, &QNetworkReply::finished, self, [self, reply, cache, deliver, html, fallbackCss]() {
                        reply->deleteLater();
                        if (!self) return;
                        QString css = fallbackCss;
                        if (reply->error() == QNetworkReply::NoError) {
                            const QString fetched = QString::fromUtf8(reply->readAll());
                            if (!fetched.isEmpty()) {
                                css = fetched;
                                cache.saveJson(QStringLiteral("home_hero_css"), css.toUtf8());
                            }
                        }
                        deliver(html, css);
                    });
                }, Qt::QueuedConnection);
                return;
            }

            // Network fetch path (stale/missing or forceRefresh).
            QMetaObject::invokeMethod(self, [self, deliver, cache, forceRefresh, cssStale, fallbackCss]() {
                if (!self) return;
                QNetworkReply* reply = self->m_nam.get(makeRequest(QStringLiteral("https://evwsports.com/")));
                connect(reply, &QNetworkReply::finished, self, [self, reply, cache, deliver, forceRefresh, cssStale, fallbackCss]() {
                    reply->deleteLater();
                    if (!self) return;
                    QString html;
                    if (reply->error() == QNetworkReply::NoError) {
                        html = QString::fromUtf8(reply->readAll());
                        if (!html.isEmpty()) cache.saveJson(QStringLiteral("home_hero_html"), html.toUtf8());
                    }
                    const QString cssUrl = html.isEmpty() ? QString() : extractAviaHeroCssUrl(html);
                    if (!cssUrl.isEmpty() && (!forceRefresh && !cssStale && !fallbackCss.isEmpty())) {
                        QMetaObject::invokeMethod(self, [self, deliver, html, fallbackCss]() {
                            if (self) deliver(html, fallbackCss);
                        }, Qt::QueuedConnection);
                        return;
                    }
                    if (cssUrl.isEmpty()) {
                        QMetaObject::invokeMethod(self, [self, deliver, html]() {
                            if (self) deliver(html, QString());
                        }, Qt::QueuedConnection);
                        return;
                    }
                    QNetworkReply* cssReply = self->m_nam.get(makeRequest(cssUrl));
                    connect(cssReply, &QNetworkReply::finished, self, [self, cssReply, cache, deliver, html, fallbackCss]() {
                        cssReply->deleteLater();
                        if (!self) return;
                        QString css = fallbackCss;
                        if (cssReply->error() == QNetworkReply::NoError) {
                            const QString fetched = QString::fromUtf8(cssReply->readAll());
                            if (!fetched.isEmpty()) {
                                css = fetched;
                                cache.saveJson(QStringLiteral("home_hero_css"), css.toUtf8());
                            }
                        }
                        deliver(html, css);
                    });
                });
            }, Qt::QueuedConnection);
        });
    };

    auto startNetworkFetch = [this, key, finalizeList, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString base = QStringLiteral(
            "https://evwsports.com/wp-json/wp/v2/pages?per_page=100&orderby=date&order=desc"
            "&_fields=id,slug,title,modified,link");
        const CacheStore cache = m_cache;
        fetchUrl(base + QLatin1String("&page=1"),
            [this, key, base, cache, finalizeList](const QByteArray& data, const CacheStore::HttpCacheMeta& respMeta) {
                QPointer<EvwRepository> self(this);
                const QJsonArray page1 = QJsonDocument::fromJson(data).array();
                auto parseAndFinish = [self, cache, key, finalizeList](const QByteArray& json, const CacheStore::HttpCacheMeta& meta) {
                    if (!self) return;
                    (void)QtConcurrent::run(&self->m_workerPool, [self, cache, key, json, meta, finalizeList]() {
                        const auto parsed = parseEventsList(json);
                        if (!parsed.isEmpty()) cache.saveJson(key, json, meta);
                        QMetaObject::invokeMethod(self, [self, parsed, finalizeList]() {
                            if (self) finalizeList(parsed);
                        }, Qt::QueuedConnection);
                    });
                };
                if (page1.size() < 100) {
                    parseAndFinish(data, respMeta);
                    return;
                }
                fetchUrl(base + QLatin1String("&page=2"),
                    [parseAndFinish, page1](const QByteArray& data2, const CacheStore::HttpCacheMeta&) {
                        const QJsonArray page2 = QJsonDocument::fromJson(data2).array();
                        QJsonArray combined;
                        for (const auto& v : page1) combined.append(v);
                        for (const auto& v : page2) combined.append(v);
                        parseAndFinish(QJsonDocument(combined).toJson(QJsonDocument::Compact), {});
                    },
                    QStringLiteral("Événements"), [self, key]() {
                        if (self) self->releaseInFlightFetch(key);
                    }, false, {}, nullptr);
            },
            QStringLiteral("Événements"), [this, key]() {
                releaseInFlightFetch(key);
            }, forceRefresh, reqMeta, [this, cache, key](const CacheStore::HttpCacheMeta& respMeta) {
                releaseInFlightFetch(key);
                if (!m_eventsMem.second.isEmpty()) {
                    m_eventsMem.first = QDateTime::currentMSecsSinceEpoch();
                    emit eventsListReady(m_eventsMem.second, true);
                }
                (void)QtConcurrent::run(&m_workerPool, [cache, key, respMeta]() {
                    cache.touchJson(key);
                    if (!respMeta.isEmpty()) cache.saveMeta(key, respMeta);
                });
            });
    };

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    runCachedFetch<QVector<EventSummary>>(
        m_workerPool, self, cache, key, kEventsTtl, forceRefresh,
        [cache](const QByteArray& cached) {
            auto list = parseEventsList(cached);
            if (!list.isEmpty()) {
                bool htmlStale = true;
                const QByteArray htmlBytes = cache.loadJson(QStringLiteral("home_hero_html"), kHomeHeroTtl, &htmlStale);
                if (!htmlBytes.isEmpty()) {
                    const QString html = QString::fromUtf8(htmlBytes);
                    bool cssStale = true;
                    const QByteArray cssBytes = cache.loadJson(QStringLiteral("home_hero_css"), kHeroCssTtl, &cssStale);
                    const QString css = cssBytes.isEmpty() ? QString() : QString::fromUtf8(cssBytes);
                    const EventSummary hero = parseHomeHeroEvent(html, css, QDateTime::currentMSecsSinceEpoch());
                    if (!hero.slug.isEmpty() || hero.startTimeUtcMs > 0) {
                        mergeHeroEventIntoList(list, hero, QDateTime::currentMSecsSinceEpoch());
                    }
                }
            }
            return list;
        },
        [](const QVector<EventSummary>& p) { return !p.isEmpty(); },
        [self](const QVector<EventSummary>& p) {
            self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), p};
            emit self->eventsListReady(p, true);
        },
        [self, key]() { self->releaseInFlightFetch(key); },
        startNetworkFetch);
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
    if (!forceRefresh && m_inFlightFetches.value(key) > 0) return;
    ++m_inFlightFetches[key];

    auto startNetworkFetch = [this, key, eventId, forceRefresh](const CacheStore::HttpCacheMeta& reqMeta) {
        const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages/%1?_fields=id,slug,title,link,modified,content").arg(eventId);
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
        const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages?slug=%1&_fields=id,modified,content").arg(slug);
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
                 QStringLiteral("https://evwsports.com/wp-json/wp/v2/media?search=Athletes&per_page=100&page=1&_fields=title,source_url")});
    for (int page = 2; page <= 4; ++page) {
        reqs.append({QStringLiteral("athlete_media_all_p%1").arg(page),
                     QStringLiteral("https://evwsports.com/wp-json/wp/v2/media?per_page=100&page=%1&_fields=title,source_url").arg(page)});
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
                        if (!parsed.isEmpty()) emit self->athleteMediaReady(parsed);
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
            [self](const QHash<QString, QString>& p) { emit self->athleteMediaReady(p); },
            [self, key]() { self->releaseInFlightFetch(key); },
            startNetworkFetch);
    }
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
