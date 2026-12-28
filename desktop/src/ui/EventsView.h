#pragma once

#include "model/EvwModels.h"
#include <QHash>
#include <QPointer>
#include <QSet>
#include <QVector>
#include <QWidget>

class QComboBox;
class QFrame;
class QGridLayout;
class QLabel;
class QResizeEvent;
class QScrollArea;
class QTimer;

namespace evw {
class EvwRepository;

class EventsView : public QWidget {
    Q_OBJECT
public:
    explicit EventsView(EvwRepository* repo, QWidget* parent = nullptr);
    void preloadData();
    void ensureLoaded();
    void refresh();
    void selectEvent(int eventId, const QString& slug = {});

signals:
    void openLiveRequested();
    void backRequested();

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    int availableGridWidth() const;
    void setupBannerImage(QLabel* banner, const QString& url, QSet<QString>* requestedUrls = nullptr);
    void renderUpcomingSpotlightDetail(const EventSummary& ev, bool forceRelayout = false);
    void showLoadingSkeletons();
    void showErrorState(const QString& message);
    void renderDetail(const EventDetail& detail, bool forceRelayout = false);
    void updateImageLabels(const QString& url, const QPixmap& px);

    EvwRepository* m_repo = nullptr;
    QLabel* m_eventsCountPill = nullptr;
    QComboBox* m_eventCombo = nullptr;
    EventSummary m_spotlightEvent;
    bool m_showingUpcomingDetail = false;
    QFrame* m_heroCard = nullptr;
    QLabel* m_heroTitle = nullptr;
    QLabel* m_heroMatchPill = nullptr;
    QLabel* m_heroDate = nullptr;
    QLabel* m_heroTimings = nullptr;
    QScrollArea* m_scroll = nullptr;
    QWidget* m_gridContainer = nullptr;
    QGridLayout* m_grid = nullptr;
    QTimer* m_resizeTimer = nullptr;
    QVector<EventSummary> m_events;
    EventDetail m_currentDetail;
    int m_selectedEventId = -1;
    QString m_selectedEventSlug;
    bool m_hasSelectedEvent = false;
    bool m_hasPendingSelect = false;
    int m_pendingSelectId = -1;
    QString m_pendingSelectSlug;
    int m_lastRenderedId = -1;
    int m_lastRenderedCount = -1;
    QString m_lastRenderedFirstTitle;
    int m_lastLayoutWidth = 0;
    QHash<QString, QVector<QPointer<QLabel>>> m_imageTargets;
    bool m_dataRequested = false;
    bool m_loaded = false;
};

} // namespace evw
