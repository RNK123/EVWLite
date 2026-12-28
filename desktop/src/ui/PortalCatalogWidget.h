#pragma once

#include "model/EvwModels.h"
#include <QHash>
#include <QPointer>
#include <QVector>
#include <QWidget>

class QLabel;
class QResizeEvent;
class QScrollArea;
class QTimer;
class QVBoxLayout;

namespace evw {

class EvwRepository;
class HeroBanner;

// Unified home: hero spotlight + fight card row + one carousel per portal section.
class PortalCatalogWidget : public QWidget {
    Q_OBJECT
public:
    explicit PortalCatalogWidget(EvwRepository* repo, QWidget* parent = nullptr);

    void setCatalog(const PortalCatalog& catalog);
    void setUpcomingEvent(const EventSummary& ev);
    void updateImage(const QString& url, const QPixmap& px);
    void setSearchQuery(const QString& query);
    // Matches of the upcoming event included in a portal product (Main Card / Extended Pass tile).
    QVector<Matchup> matchesForTile(const PortalTile& tile, MatchTier* tierOut = nullptr) const;

signals:
    void tileSelected(const evw::PortalTile& tile);
    void signInRequested();
    void refreshRequested();
    void openEventsRequested(int eventId = -1, const QString& eventSlug = {});

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    struct ImageTarget {
        QPointer<QLabel> label;
        int radius = 10;
    };

    int availableContentWidth() const;
    void render();
    void rebuildMatchupsRow();
    QWidget* buildHero(const PortalTile& tile, const QString& sectionTitle, int availW);
    QWidget* buildUpcomingSpotlight(const EventSummary& ev, int availW);
    QWidget* buildTileCard(QWidget* parent, const PortalTile& tile, const QString& sectionTitle, int thumbW);
    QWidget* buildLoginBanner(QWidget* parent);
    void trackImage(QLabel* label, const QString& url, const QSize& size, int radius, int requestDim);

    EvwRepository* m_repo = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_container = nullptr;
    QVBoxLayout* m_layout = nullptr;
    QTimer* m_resizeTimer = nullptr;
    QTimer* m_searchTimer = nullptr;
    PortalCatalog m_catalog;
    QString m_query;
    int m_lastLayoutWidth = 0;
    QHash<QString, QVector<ImageTarget>> m_imageTargets;

    QPointer<HeroBanner> m_hero;
    QString m_heroUrl;

    QPointer<QWidget> m_matchupsHost;
    int m_homeEventId = -1;
    QString m_homeEventTitle;
    QString m_homeEventSlug;
    bool m_homeEventLoaded = false;
    EventDetail m_homeEvent;
    QString m_homeEventSig;
    QString m_lastCatalogSig;
    QString m_lastRenderedQuery;
    QString m_lastRenderedHomeEventSig;
    EventSummary m_upcomingEvent;
    QString m_lastUpcomingSig;
    QString m_lastRenderedUpcomingSig;
};

} // namespace evw
