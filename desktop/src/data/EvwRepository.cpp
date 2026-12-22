#include "data/EvwRepository.h"
#include "data/EvwParsers.h"
#include "ui/ImageUtils.h"

#include <QBuffer>
#include <QDateTime>
#include <QElapsedTimer>
#include <QImage>
#include <QImageReader>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QThread>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <curl/curl.h>
#include <memory>

namespace evw {

namespace {
constexpr qint64 kEventsTtl = 300;     // 5 min
constexpr qint64 kDetailTtl = 300;     // 5 min
constexpr qint64 kRankingsTtl = 900;   // 15 min
constexpr qint64 kResultsTtl = 300;    // 5 min
constexpr qint64 kMediaTtl = 86400;    // 24 h
constexpr int kRawPixmapCacheKb = 48 * 1024;    // 48 MiB
constexpr int kScaledPixmapCacheKb = 48 * 1024; // 48 MiB

constexpr qsizetype kMaxImageBytes = 8 * 1024 * 1024;
constexpr int kMaxActiveImages = 4;
constexpr qsizetype kMaxPendingImages = 512;
constexpr long kImageTimeoutMs = 30000;

bool isHttpImageUrl(const QUrl& url) {
    return url.isValid() && !url.host().isEmpty()
        && (url.scheme() == QStringLiteral("https") || url.scheme() == QStringLiteral("http"));
}

size_t appendImageBytes(char* data, size_t size, size_t count, void* context) {
    // libcurl supplies size == 1 and at most CURL_MAX_WRITE_SIZE bytes per call.
    auto& bytes = *static_cast<QByteArray*>(context);
    if (size != 1 || count > static_cast<size_t>(kMaxImageBytes - bytes.size())) return 0;
    bytes.append(data, static_cast<qsizetype>(count));
    return count;
}

size_t checkImageEncoding(char* data, size_t size, size_t count, void*) {
    const QByteArrayView line(data, static_cast<qsizetype>(size * count));
    const qsizetype colon = line.indexOf(':');
    if (colon >= 0) {
        const auto name = line.first(colon);
        const auto value = line.sliced(colon + 1).trimmed();
        // Only allow HTTP framing. An encoding header is checked before the
        // body so a server cannot opt in to another transport decoder.
        if ((name.compare("Content-Encoding", Qt::CaseInsensitive) == 0
             && value.compare("identity", Qt::CaseInsensitive) != 0)
            || (name.compare("Transfer-Encoding", Qt::CaseInsensitive) == 0
                && value.compare("chunked", Qt::CaseInsensitive) != 0)) return 0;
    }
    return size * count;
}

int stopImageTransfer(void* context, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    return static_cast<std::atomic_bool*>(context)->load(std::memory_order_relaxed) ? 1 : 0;
}

QByteArray fetchImage(QUrl target, std::atomic_bool& stop) {
    // Initialize once before creating any image transfer handles.
    static const CURLcode initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (initialized != CURLE_OK) return {};
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl) return {};

    QByteArray bytes;
    CURL* handle = curl.get();
    if (curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, "http,https") != CURLE_OK
        // Image formats already compress their data. Forbid transport decoding
        // even when the server ignores Accept-Encoding.
        || curl_easy_setopt(handle, CURLOPT_ACCEPT_ENCODING, "identity") != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_HTTP_CONTENT_DECODING, 0L) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_HEADERFUNCTION, checkImageEncoding) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_FAILONERROR, 1L) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_NOPROGRESS, 0L) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_XFERINFOFUNCTION, stopImageTransfer) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_XFERINFODATA, &stop) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_USERAGENT, "Mozilla/5.0 (X11; Linux x86_64) EVWLite/1.0") != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(kMaxImageBytes)) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, appendImageBytes) != CURLE_OK
        || curl_easy_setopt(handle, CURLOPT_WRITEDATA, &bytes) != CURLE_OK) return {};

    QElapsedTimer elapsed;
    elapsed.start();
    int redirectsLeft = QNetworkRequest().maximumRedirectsAllowed();
    while (!stop.load(std::memory_order_relaxed)) {
        const long remainingMs = kImageTimeoutMs - elapsed.elapsed();
        if (remainingMs <= 0) return {};
        const QByteArray url = target.toEncoded();
        if (curl_easy_setopt(handle, CURLOPT_URL, url.constData()) != CURLE_OK
            || curl_easy_setopt(handle, CURLOPT_TIMEOUT_MS, remainingMs) != CURLE_OK
            || curl_easy_perform(handle) != CURLE_OK) return {};

        long status = 0;
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &status);
        if (status >= 200 && status < 300) return bytes;

        if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308) return {};
        char* redirect = nullptr;
        curl_easy_getinfo(handle, CURLINFO_REDIRECT_URL, &redirect);
        if (!redirect || redirectsLeft-- <= 0) return {};
        const QUrl next = QUrl::fromEncoded(redirect);
        // Preserve the existing NoLessSafe redirect policy for HTTP(S).
        if (!isHttpImageUrl(next)
            || (target.scheme() == QStringLiteral("https") && next.scheme() != target.scheme())) return {};
        target = next;
        bytes.clear();
    }
    return {};
}

int pixmapCostKb(const QPixmap& px) {
    if (px.isNull()) return 1;
    const qint64 bytes = static_cast<qint64>(px.width()) * px.height() * std::max(1, px.depth() / 8);
    return static_cast<int>(std::max<qint64>(1, (bytes + 1023) / 1024));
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

QNetworkRequest makeRequest(const QString& url, bool bypassCache = false) {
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
                    const std::function<void()>& startNetworkFetch) {
    if (forceRefresh) {
        startNetworkFetch();
        return;
    }
    (void)QtConcurrent::run(&workerPool, [self, cache, key, ttlSecs, parseFn, isValidFn, deliverFn, clearInFlightFn, startNetworkFetch]() {
        bool stale = true;
        const QByteArray cached = cache.loadJson(key, ttlSecs, &stale);
        const Parsed parsed = cached.isEmpty() ? Parsed{} : parseFn(cached);
        QMetaObject::invokeMethod(self, [self, stale, parsed, isValidFn, deliverFn, clearInFlightFn, startNetworkFetch]() {
            if (!self) return;
            if (isValidFn(parsed)) {
                deliverFn(parsed);
                if (!stale) {
                    clearInFlightFn();
                    return;
                }
            }
            startNetworkFetch();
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
    m_imagePool.setMaxThreadCount(kMaxActiveImages);
    const QString imgDir = m_cache.imageDir();
    (void)QtConcurrent::run(&m_workerPool, [imgDir]() {
        CacheStore::pruneImageCacheDir(imgDir);
    });
}

EvwRepository::~EvwRepository() {
    m_stopImages.store(true, std::memory_order_relaxed);
}

void EvwRepository::saveJsonAsync(const QString& key, const QByteArray& data) {
    const CacheStore cache = m_cache;
    (void)QtConcurrent::run(&m_workerPool, [cache, key, data]() {
        cache.saveJson(key, data);
    });
}

void EvwRepository::fetchUrl(const QString& url,
                             const std::function<void(const QByteArray&)>& onSuccess,
                             const QString& context,
                             const std::function<void()>& onError,
                             bool bypassCache) {
    QNetworkReply* reply = m_nam.get(makeRequest(url, bypassCache));
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess, context, onError]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (onError) onError();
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
    if (!forceRefresh && m_inFlightFetches.contains(key)) return;
    m_inFlightFetches.insert(key);

    auto startNetworkFetch = [this, key, forceRefresh]() {
        const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages?per_page=40&_fields=id,slug,title,modified,link");
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key](const QByteArray& data) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, data]() {
                const auto parsed = parseEventsList(data);
                if (!parsed.isEmpty()) cache.saveJson(key, data);
                QMetaObject::invokeMethod(self, [self, key, parsed]() {
                    if (!self) return;
                    self->m_inFlightFetches.remove(key);
                    if (!parsed.isEmpty()) self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                    emit self->eventsListReady(parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Événements"), [this, key]() {
            m_inFlightFetches.remove(key);
        }, forceRefresh);
    };

    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    runCachedFetch<QVector<EventSummary>>(
        m_workerPool, self, cache, key, kEventsTtl, forceRefresh,
        [](const QByteArray& cached) { return parseEventsList(cached); },
        [](const QVector<EventSummary>& p) { return !p.isEmpty(); },
        [self](const QVector<EventSummary>& p) {
            self->m_eventsMem = {QDateTime::currentMSecsSinceEpoch(), p};
            emit self->eventsListReady(p, true);
        },
        [self, key]() { self->m_inFlightFetches.remove(key); },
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
    if (!forceRefresh && m_inFlightFetches.contains(key)) return;
    m_inFlightFetches.insert(key);

    auto startNetworkFetch = [this, key, eventId, forceRefresh]() {
        const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages/%1?_fields=id,slug,title,link,modified,content").arg(eventId);
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key, eventId](const QByteArray& data) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, eventId, data]() {
                const auto parsed = parseEventDetail(data);
                if (parsed.id > 0) cache.saveJson(key, data);
                QMetaObject::invokeMethod(self, [self, key, eventId, parsed]() {
                    if (!self) return;
                    self->m_inFlightFetches.remove(key);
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
            m_inFlightFetches.remove(key);
        }, forceRefresh);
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
        [self, key]() { self->m_inFlightFetches.remove(key); },
        startNetworkFetch);
}

void EvwRepository::fetchRankings(bool forceRefresh) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!forceRefresh && !m_rankingsMem.second.isEmpty() && (now - m_rankingsMem.first) < kRankingsTtl * 1000) {
        emit rankingsReady(m_rankingsMem.second, true);
        return;
    }
    const QString key = QStringLiteral("rankings_html");
    if (!forceRefresh && m_inFlightFetches.contains(key)) return;
    m_inFlightFetches.insert(key);

    auto startNetworkFetch = [this, key, forceRefresh]() {
        const QString url = QStringLiteral("https://evwsports.com/rankings/");
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key](const QByteArray& data) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, data]() {
                const auto parsed = parseRankingsHtml(QString::fromUtf8(data));
                if (!parsed.isEmpty()) cache.saveJson(key, data);
                QMetaObject::invokeMethod(self, [self, key, parsed]() {
                    if (!self) return;
                    self->m_inFlightFetches.remove(key);
                    if (!parsed.isEmpty()) self->m_rankingsMem = {QDateTime::currentMSecsSinceEpoch(), parsed};
                    emit self->rankingsReady(parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Classements"), [this, key]() {
            m_inFlightFetches.remove(key);
        }, forceRefresh);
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
        [self, key]() { self->m_inFlightFetches.remove(key); },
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
    if (!forceRefresh && m_inFlightFetches.contains(key)) return;
    m_inFlightFetches.insert(key);

    auto startNetworkFetch = [this, key, slug, promotion, forceRefresh]() {
        const QString url = QStringLiteral("https://evwsports.com/wp-json/wp/v2/pages?slug=%1&_fields=id,modified,content").arg(slug);
        const CacheStore cache = m_cache;
        fetchUrl(url, [this, cache, key, promotion](const QByteArray& data) {
            QPointer<EvwRepository> self(this);
            (void)QtConcurrent::run(&m_workerPool, [self, cache, key, promotion, data]() {
                const auto parsed = parseResultsWpJson(data);
                if (!parsed.isEmpty()) cache.saveJson(key, data);
                QMetaObject::invokeMethod(self, [self, key, promotion, parsed]() {
                    if (!self) return;
                    self->m_inFlightFetches.remove(key);
                    if (!parsed.isEmpty()) self->m_resultsMem.insert(promotion, {QDateTime::currentMSecsSinceEpoch(), parsed});
                    emit self->resultsReady(promotion, parsed, false);
                }, Qt::QueuedConnection);
            });
        }, QStringLiteral("Résultats"), [this, key]() {
            m_inFlightFetches.remove(key);
        }, forceRefresh);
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
        [self, key]() { self->m_inFlightFetches.remove(key); },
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
        if (!forceRefresh && m_inFlightFetches.contains(key)) continue;
        m_inFlightFetches.insert(key);

        auto startNetworkFetch = [this, key, url]() {
            const CacheStore cache = m_cache;
            fetchUrl(url, [this, cache, key](const QByteArray& data) {
                QPointer<EvwRepository> self(this);
                (void)QtConcurrent::run(&m_workerPool, [self, cache, key, data]() {
                    const auto parsed = parseAthleteMediaJson(data);
                    if (!parsed.isEmpty()) cache.saveJson(key, data);
                    QMetaObject::invokeMethod(self, [self, key, parsed]() {
                        if (!self) return;
                        self->m_inFlightFetches.remove(key);
                        if (!parsed.isEmpty()) emit self->athleteMediaReady(parsed);
                    }, Qt::QueuedConnection);
                });
            }, QStringLiteral("Portraits athlètes"), [this, key]() {
                m_inFlightFetches.remove(key);
            });
        };

        const QPointer<EvwRepository> self(this);
        const CacheStore cache = m_cache;
        runCachedFetch<QHash<QString, QString>>(
            m_workerPool, self, cache, key, kMediaTtl, forceRefresh,
            [](const QByteArray& cached) { return parseAthleteMediaJson(cached); },
            [](const QHash<QString, QString>& p) { return !p.isEmpty(); },
            [self](const QHash<QString, QString>& p) { emit self->athleteMediaReady(p); },
            [self, key]() { self->m_inFlightFetches.remove(key); },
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
    if (auto* entry = m_pixmapCache.object(url);
        entry && !entry->pixmap.isNull() && entry->maxDim >= maxDim) {
        emit imageReady(url, entry->pixmap);
        return;
    }
    if (m_inFlightImages.contains(url) || m_pendingImages.size() >= kMaxPendingImages) return;
    if (!isHttpImageUrl(QUrl(url))) return;
    m_inFlightImages.insert(url);
    m_pendingImages.enqueue({url, maxDim});
    startPendingImages();
}

void EvwRepository::startPendingImages() {
    // Keep the slot until decoding and caching are done, so worker jobs
    // cannot accumulate completed response bodies behind the downloads.
    while (m_activeImages < kMaxActiveImages && !m_pendingImages.isEmpty()) {
        const auto [url, maxDim] = m_pendingImages.dequeue();
        ++m_activeImages;
        loadImage(url, maxDim);
    }
}

void EvwRepository::loadImage(const QString& url, int maxDim) {
    const QPointer<EvwRepository> self(this);
    const CacheStore cache = m_cache;
    (void)QtConcurrent::run(&m_imagePool, [self, cache, url, maxDim, stop = &m_stopImages]() {
        QImage img;
        if (const QByteArray disk = cache.loadImage(url, kMaxImageBytes); !disk.isEmpty()) {
            img = decodeScaledImage(disk, maxDim);
        }
        if (img.isNull()) {
            const QByteArray bytes = fetchImage(QUrl(url), *stop);
            if (!bytes.isEmpty()) {
                img = decodeScaledImage(bytes, maxDim);
                if (!img.isNull()) cache.saveImage(url, bytes);
            }
        }
        QMetaObject::invokeMethod(self, [self, url, maxDim, img]() {
            if (self) self->finishImage(url, maxDim, img);
        }, Qt::QueuedConnection);
    });
}

void EvwRepository::finishImage(const QString& url, int maxDim, const QImage& img) {
    m_inFlightImages.remove(url);
    --m_activeImages;
    startPendingImages();
    if (img.isNull()) return;

    const QPixmap px = QPixmap::fromImage(img, Qt::NoFormatConversion);
    const auto* existing = m_pixmapCache.object(url);
    if (!existing || existing->maxDim <= maxDim) {
        m_pixmapCache.insert(url, new CachedPixmap{px, maxDim}, pixmapCostKb(px));
    }
    emit imageReady(url, px);
}

} // namespace evw
