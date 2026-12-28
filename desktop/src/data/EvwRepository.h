#pragma once

#include "data/CacheStore.h"
#include "data/MatchMetadata.h"
#include "model/EvwModels.h"
#include <QCache>
#include <QColor>
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPair>
#include <QPixmap>
#include <QSet>
#include <QThreadPool>
#include <functional>

namespace evw {

class EvwRepository : public QObject {
    Q_OBJECT
public:
    explicit EvwRepository(QObject* parent = nullptr);

    void fetchEventsList(bool forceRefresh = false);
    void fetchEventDetail(int eventId, bool forceRefresh = false);
    void fetchRankings(bool forceRefresh = false);
    void fetchResults(const QString& promotion, bool forceRefresh = false);
    void fetchAthleteMedia(bool forceRefresh = false);

    QVector<EventSummary> cachedEvents() const;
    EventDetail cachedEventDetail(int eventId) const;
    QVector<RankingDivision> cachedRankings() const;
    QVector<ResultEvent> cachedResults(const QString& promotion) const;
    QHash<QString, QString> cachedAthleteMedia() const;
    QHash<QString, QString> cachedDivisionWeights() const;
    MatchCrossRefContext matchCrossRefContext() const;
    void setEndpointsForTesting(const QString& wpApiBase, const QString& homeUrl, const QString& tribeUrl);
    static QVector<EventSummary> combineDiscoveredEvents(const QVector<EventSummary>& wpEvents, const EventSummary& hero, const QVector<EventSummary>& tribeEvents, qint64 nowUtcMs = 0);

    void requestImage(const QString& url, int maxDim = 960);
    QPixmap cachedPixmap(const QString& url) const;
    QPixmap cachedRoundedPixmap(const QString& url, const QSize& target, int radius);
    QPixmap cachedCircularAvatar(const QString& url, int diameter, const QColor& borderColor, qreal borderWidth, qreal opacity = 1.0);
    void saveJsonAsync(const QString& key, const QByteArray& data);
    CacheStore& cache() { return m_cache; }

signals:
    void eventsListReady(const QVector<evw::EventSummary>& events, bool fromCache);
    void eventDetailReady(const evw::EventDetail& detail, bool fromCache);
    void rankingsReady(const QVector<evw::RankingDivision>& divisions, bool fromCache);
    void resultsReady(const QString& promotion, const QVector<evw::ResultEvent>& events, bool fromCache);
    void athleteMediaReady(const QHash<QString, QString>& photos);
    void imageReady(const QString& url, const QPixmap& pixmap);
    void errorOccurred(const QString& context, const QString& message);

private:
    void releaseInFlightFetch(const QString& key);
    void fetchHomeHeroAsync(bool forceRefresh);
    void fetchTribeEventsAsync(bool forceRefresh);
    void rebuildAndEmitEvents(bool fromCache);
    void fetchUrl(const QString& url,
                  const std::function<void(const QByteArray&, const CacheStore::HttpCacheMeta&)>& onSuccess,
                  const QString& context,
                  const std::function<void()>& onFinished = nullptr,
                  bool bypassCache = false,
                  const CacheStore::HttpCacheMeta& requestMeta = {},
                  const std::function<void(const CacheStore::HttpCacheMeta&)>& onNotModified = nullptr);

    struct CachedPixmap {
        QPixmap pixmap;
        int maxDim = 0;
    };

    struct InFlightImage {
        int maxDim = 0;
        int count = 0;
    };

    QNetworkAccessManager m_nam;
    CacheStore m_cache;
    QCache<QString, CachedPixmap> m_pixmapCache;
    QCache<QString, QPixmap> m_scaledCache;
    QHash<QString, InFlightImage> m_inFlightImages;
    QHash<QString, int> m_inFlightFetches;

    QPair<qint64, QVector<EventSummary>> m_eventsMem;
    QPair<qint64, QVector<EventSummary>> m_wpEventsMem;
    QPair<qint64, EventSummary> m_heroEventMem;
    QPair<qint64, QVector<EventSummary>> m_tribeEventsMem;
    qint64 m_heroLastCheckedMs = 0;
    qint64 m_tribeLastCheckedMs = 0;
    QHash<QString, QString> m_athleteMediaMem;
    QHash<int, QPair<qint64, EventDetail>> m_eventDetailsMem;
    QPair<qint64, QVector<RankingDivision>> m_rankingsMem;
    QHash<QString, QPair<qint64, QVector<ResultEvent>>> m_resultsMem;
    QString m_wpApiBase = QStringLiteral("https://evwsports.com/wp-json/wp/v2");
    QString m_homeUrl = QStringLiteral("https://evwsports.com/");
    QString m_tribeUrl = QStringLiteral("https://evwsports.com/wp-json/tribe/events/v1/events?per_page=20&status=publish");
    QThreadPool m_workerPool;
};

} // namespace evw
