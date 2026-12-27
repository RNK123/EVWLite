#include "ui/EventsView.h"
#include "data/EvwRepository.h"
#include "ui/ImageUtils.h"
#include "ui/Motion.h"
#include "ui/Palette.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"
#include "ui/VectorIcons.h"
#include "ui/Widgets.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSet>
#include <QShortcut>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace evw {

namespace {
constexpr int kGridGap = 16;
constexpr int kPosterRadius = 10;

int computeCols(int availW) {
    if (availW >= 1220) return 5;
    if (availW >= 920) return 4;
    if (availW >= 620) return 3;
    return 2;
}

class DismissibleImageLabel : public QLabel {
public:
    explicit DismissibleImageLabel(QDialog* dialog, QWidget* parent = nullptr)
        : QLabel(parent), m_dialog(dialog) {
        setCursor(Qt::PointingHandCursor);
        setToolTip(QStringLiteral("Cliquer pour fermer (Échap)"));
    }

protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && m_dialog) {
            m_dialog->accept();
            e->accept();
            return;
        }
        QLabel::mousePressEvent(e);
    }

private:
    QPointer<QDialog> m_dialog;
};

// Aspect-fill cover-cropped broadcast banner with dark legibility vignettes.
class BannerLabel : public QLabel {
public:
    explicit BannerLabel(QWidget* parent = nullptr) : QLabel(parent) {
        setAttribute(Qt::WA_StyledBackground, false);
    }
    void setBannerPixmap(const QPixmap& px) { m_src = px; update(); }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QRectF r = rect();
        constexpr qreal kRadius = 14.0;
        QPainterPath clip;
        clip.addRoundedRect(r, kRadius, kRadius);
        p.setClipPath(clip);
        p.fillRect(r, pal::bgDeep());

        if (!m_src.isNull()) {
            const qreal scale = std::max(r.width() / m_src.width(), r.height() / m_src.height());
            const qreal dw = m_src.width() * scale;
            const qreal dh = m_src.height() * scale;
            p.drawPixmap(QRectF(r.left() + (r.width() - dw) * 0.5,
                                r.top() + (r.height() - dh) * 0.5, dw, dh),
                         m_src, QRectF(m_src.rect()));
        } else {
            QLinearGradient g(r.topLeft(), r.bottomRight());
            g.setColorAt(0.0, QColor(0x0F, 0x20, 0x40));
            g.setColorAt(0.55, pal::bgDeep());
            g.setColorAt(1.0, QColor(0x2E, 0x0B, 0x14));
            p.fillRect(r, g);
        }

        QLinearGradient lr(r.topLeft(), r.topRight());
        lr.setColorAt(0.0, QColor(6, 8, 12, 246));
        lr.setColorAt(0.52, QColor(6, 8, 12, 186));
        lr.setColorAt(1.0, QColor(6, 8, 12, 24));
        p.fillRect(r, lr);

        QLinearGradient bg(r.topLeft(), r.bottomLeft());
        bg.setColorAt(0.30, QColor(6, 8, 12, 0));
        bg.setColorAt(1.0, QColor(6, 8, 12, 232));
        p.fillRect(r, bg);

        p.setClipping(false);
        p.setPen(QPen(pal::borderSpecular(), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);
    }

private:
    QPixmap m_src;
};

inline bool isUpcomingEvent(const EventSummary& ev, qint64 now) {
    return ev.isUpcoming || (ev.startTimeUtcMs > 0 && ev.startTimeUtcMs > now);
}

inline void openExternalUrl(const QString& url) {
    if (!url.isEmpty()) QDesktopServices::openUrl(QUrl(url));
}
} // namespace

EventsView::EventsView(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    setObjectName(QStringLiteral("EventsRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(32, 22, 24, 18);
    root->setSpacing(16);

    // ── Header: back + title + selector + refresh ──
    auto* headRow1 = new QHBoxLayout();
    headRow1->setSpacing(12);

    auto* backBtn = new QPushButton(QStringLiteral("Accueil"), this);
    backBtn->setObjectName(QStringLiteral("BackBtn"));
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setIcon(makeVectorIcon(UiIcon::ChevronLeft, pal::text(), 14));
    backBtn->setIconSize(QSize(14, 14));
    backBtn->setFixedHeight(34);
    backBtn->setToolTip(QStringLiteral("Retour à l'accueil (Échap)"));

    auto* titleLbl = new QLabel(QStringLiteral("CARTE DES COMBATS"), this);
    titleLbl->setObjectName(QStringLiteral("PageTitle"));

    m_eventsCountPill = makeCompactPill(QString(), QStringLiteral("CountPill"), this, 24);
    m_eventsCountPill->setVisible(false);

    auto* refreshBtn = new QPushButton(this);
    refreshBtn->setObjectName(QStringLiteral("IconBtn"));
    refreshBtn->setCursor(Qt::PointingHandCursor);
    refreshBtn->setFixedSize(36, 36);
    refreshBtn->setToolTip(QStringLiteral("Actualiser"));
    refreshBtn->setIcon(makeVectorIcon(UiIcon::Refresh, pal::text(), 15));
    refreshBtn->setIconSize(QSize(15, 15));

    auto* ppvBtn = new QPushButton(QStringLiteral("PPV && Replays"), this);
    ppvBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    ppvBtn->setCursor(Qt::PointingHandCursor);
    ppvBtn->setIcon(makeVectorIcon(UiIcon::Play, QColor(0xFF, 0xFF, 0xFF), 14));
    ppvBtn->setIconSize(QSize(14, 14));

    m_eventCombo = new EvwComboBox(this);
    m_eventCombo->setMinimumWidth(220);
    m_eventCombo->setMaximumWidth(360);
    m_eventCombo->setCursor(Qt::PointingHandCursor);
    m_eventCombo->view()->setMinimumWidth(300);
    m_eventCombo->setToolTip(QStringLiteral("Choisir un événement"));

    headRow1->addWidget(backBtn, 0, Qt::AlignVCenter);
    headRow1->addSpacing(4);
    headRow1->addWidget(titleLbl, 0, Qt::AlignVCenter);
    headRow1->addWidget(m_eventsCountPill, 0, Qt::AlignVCenter);
    headRow1->addStretch(1);
    headRow1->addWidget(m_eventCombo, 1, Qt::AlignVCenter);
    headRow1->addWidget(refreshBtn, 0, Qt::AlignVCenter);
    headRow1->addWidget(ppvBtn, 0, Qt::AlignVCenter);
    root->addLayout(headRow1);

    // ── Broadcast Hero Spotlight (upcoming event) ──
    m_spotlight = new QFrame(this);
    m_spotlight->setObjectName(QStringLiteral("BroadcastSpotlight"));
    m_spotlight->setVisible(false);
    auto* spotLay = new QVBoxLayout(m_spotlight);
    spotLay->setContentsMargins(0, 0, 0, 0);
    root->addWidget(m_spotlight);

    auto* escSc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escSc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escSc, &QShortcut::activated, this, &EventsView::backRequested);
    connect(backBtn, &QPushButton::clicked, this, &EventsView::backRequested);

    // ── Hero card: event identity (East→West gradient strip) ──
    auto* hero = new QFrame(this);
    hero->setObjectName(QStringLiteral("HeroCard"));
    auto* heroOuter = new QHBoxLayout(hero);
    heroOuter->setContentsMargins(18, 16, 22, 16);
    heroOuter->setSpacing(16);
    heroOuter->addWidget(new SectionBar(hero, 6, 52), 0, Qt::AlignVCenter);

    auto* heroLayout = new QVBoxLayout();
    heroLayout->setContentsMargins(0, 2, 0, 2);
    heroLayout->setSpacing(6);

    auto* heroTopRow = new QHBoxLayout();
    heroTopRow->setSpacing(10);
    m_heroTitle = new QLabel(QStringLiteral("Chargement des événements…"), hero);
    m_heroTitle->setObjectName(QStringLiteral("HeroTitle"));
    m_heroTitle->setWordWrap(true);

    m_heroMatchPill = makeCompactPill(QString(), QStringLiteral("AccentBadge"), hero, 24);
    m_heroMatchPill->setVisible(false);

    auto* kicker = new QLabel(QStringLiteral("ÉVÉNEMENT"), hero);
    kicker->setObjectName(QStringLiteral("Kicker"));
    heroLayout->addWidget(kicker);

    heroTopRow->addWidget(m_heroTitle, 1, Qt::AlignVCenter);
    heroTopRow->addWidget(m_heroMatchPill, 0, Qt::AlignVCenter);

    m_heroDate = new QLabel(hero);
    m_heroDate->setObjectName(QStringLiteral("GoldLabelLg"));
    m_heroDate->setWordWrap(true);

    m_heroTimings = new QLabel(hero);
    m_heroTimings->setObjectName(QStringLiteral("MutedLabelSm"));
    m_heroTimings->setWordWrap(true);
    m_heroTimings->setVisible(false);

    heroLayout->addLayout(heroTopRow);
    heroLayout->addWidget(m_heroDate);
    heroLayout->addWidget(m_heroTimings);
    heroOuter->addLayout(heroLayout, 1);
    root->addWidget(hero);

    // ── Scrollable Matchup Grid ──
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    installSmoothScroll(m_scroll);
    m_gridContainer = new QWidget(m_scroll);
    m_gridContainer->setObjectName(QStringLiteral("ScrollContent"));
    m_grid = new QGridLayout(m_gridContainer);
    m_grid->setContentsMargins(0, 2, 10, 12);
    m_grid->setSpacing(kGridGap);
    m_grid->setAlignment(Qt::AlignTop);
    m_scroll->setWidget(m_gridContainer);
    root->addWidget(m_scroll, 1);

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(75);
    connect(m_resizeTimer, &QTimer::timeout, this, [this]() {
        const int w = availableGridWidth();
        if (std::abs(w - m_lastLayoutWidth) >= 24 && m_loaded) {
            if (m_showingUpcomingDetail) {
                renderUpcomingSpotlightDetail(m_spotlightEvent, true);
            } else if (m_currentDetail.id > 0) {
                renderDetail(m_currentDetail, true);
            } else if (m_events.isEmpty()) {
                showLoadingSkeletons();
            }
        }
    });

    connect(ppvBtn, &QPushButton::clicked, this, &EventsView::openLiveRequested);
    connect(refreshBtn, &QPushButton::clicked, this, &EventsView::refresh);

    connect(m_eventCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0 || idx >= m_events.size()) return;
        const EventSummary& ev = m_events[idx];
        m_selectedEventId = ev.id;
        m_heroTitle->setText(ev.title);
        m_heroDate->setText(ev.startTimeUtcMs > 0
            ? formatEventLocalDateTime(ev.startTimeUtcMs)
            : QStringLiteral("Chargement de la carte…"));
        m_heroMatchPill->setVisible(false);
        m_heroTimings->clear();
        m_heroTimings->setVisible(false);
        m_showingUpcomingDetail = false;
        m_lastRenderedId = -1;
        if (ev.id == 0) {
            // Synthetic upcoming event (before /evw29/ exists on WP): never fetch detail 0.
            if (m_loaded) renderUpcomingSpotlightDetail(ev, true);
            else showLoadingSkeletons();
            return;
        }
        if (m_loaded) showLoadingSkeletons();
        if (m_repo) m_repo->fetchEventDetail(ev.id);
    });

    // Guard: an active synthetic upcoming event must never be replaced by an error card.
    const auto guardUpcomingError = [this]() {
        return m_showingUpcomingDetail || m_selectedEventId == 0 || m_spotlightEvent.id == 0;
    };

    if (m_repo) {
        connect(m_repo, &EvwRepository::eventsListReady, this, [this](const QVector<EventSummary>& events, bool) {
            if (events.isEmpty()) return;
            const int prevId = m_eventCombo->currentData().toInt();
            m_events = events;
            m_eventsCountPill->setText(QStringLiteral("%1 %2").arg(events.size()).arg(events.size() > 1 ? QStringLiteral("cartes") : QStringLiteral("carte")));
            m_eventsCountPill->setVisible(true);

            m_eventCombo->blockSignals(true);
            m_eventCombo->clear();
            int selectIdx = 0;
            for (int i = 0; i < events.size(); ++i) {
                m_eventCombo->addItem(events[i].title, events[i].id);
                if (events[i].id == prevId) selectIdx = i;
            }
            m_eventCombo->setCurrentIndex(selectIdx);
            m_eventCombo->blockSignals(false);
            m_selectedEventId = events[selectIdx].id;
            refreshSpotlight();
            m_showingUpcomingDetail = false;
            m_lastRenderedId = -1;
            if (m_selectedEventId == 0) {
                if (m_loaded) renderUpcomingSpotlightDetail(events[selectIdx], true);
            } else {
                m_repo->fetchEventDetail(events[selectIdx].id);
            }
        });

        connect(m_repo, &EvwRepository::eventDetailReady, this, [this](const EventDetail& detail, bool) {
            if (m_selectedEventId > 0 && detail.id != m_selectedEventId) return;
            m_showingUpcomingDetail = false;
            m_currentDetail = detail;
            if (m_loaded) renderDetail(detail);
        });

        connect(m_repo, &EvwRepository::imageReady, this, &EventsView::updateImageLabels);

        connect(m_repo, &EvwRepository::errorOccurred, this, [this, guardUpcomingError](const QString& ctx, const QString&) {
            if (guardUpcomingError()) return;
            if ((ctx == QLatin1String("Événements") || ctx == QLatin1String("Carte de l'événement")) &&
                m_currentDetail.id == 0 && !m_showingUpcomingDetail && m_selectedEventId != 0) {
                m_heroTitle->setText(QStringLiteral("Événements indisponibles"));
                m_heroDate->setText(QStringLiteral("Impossible de récupérer la carte."));
                m_heroMatchPill->setVisible(false);
                if (m_loaded) {
                    showErrorState(QStringLiteral("Vérifie ta connexion Internet puis clique sur Actualiser."));
                }
            }
        });
    }
}

void EventsView::preloadData() {
    if (m_dataRequested) return;
    m_dataRequested = true;
    if (m_repo) m_repo->fetchEventsList(false);
}

void EventsView::ensureLoaded() {
    if (!m_dataRequested) {
        preloadData();
    } else if (m_repo) {
        m_repo->fetchEventsList(false);
    }
    if (m_loaded) return;
    m_loaded = true;
    if (m_showingUpcomingDetail) {
        renderUpcomingSpotlightDetail(m_spotlightEvent, true);
    } else if (m_currentDetail.id > 0) {
        renderDetail(m_currentDetail, true);
    } else {
        showLoadingSkeletons();
    }
}

void EventsView::refresh() {
    if (!m_repo) return;
    m_repo->fetchEventsList(true);
    const int idx = m_eventCombo->currentIndex();
    if (idx >= 0 && idx < m_events.size()) {
        if (m_events[idx].id == 0) {
            if (m_loaded) renderUpcomingSpotlightDetail(m_events[idx], true);
        } else {
            m_repo->fetchEventDetail(m_events[idx].id, true);
        }
    }
}

int EventsView::availableGridWidth() const {
    return availableScrollWidth(m_scroll, width(), 260);
}

void EventsView::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (m_resizeTimer) m_resizeTimer->start();
}

void EventsView::setupBannerImage(QLabel* banner, const QString& url, QSet<QString>* requestedUrls) {
    if (!banner || url.isEmpty()) return;
    auto* b = dynamic_cast<BannerLabel*>(banner);
    if (!b) return;
    const QPixmap cached = m_repo ? m_repo->cachedPixmap(url) : QPixmap();
    if (!cached.isNull()) {
        b->setBannerPixmap(cached);
    } else if (m_repo) {
        m_imageTargets[url].append(banner);
        if (!requestedUrls || !requestedUrls->contains(url)) {
            if (requestedUrls) requestedUrls->insert(url);
            m_repo->requestImage(url, 1600);
        }
    }
}

void EventsView::refreshSpotlight() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const EventSummary* upcoming = nullptr;
    for (const auto& ev : m_events) {
        if (isUpcomingEvent(ev, now)) { upcoming = &ev; break; }
    }
    if (!upcoming) {
        m_hasSpotlight = false;
        m_spotlightEvent = EventSummary();
        m_spotlight->setVisible(false);
        clearLayout(m_spotlight->layout());
        return;
    }
    const EventSummary ev = *upcoming;
    if (m_hasSpotlight &&
        m_spotlightEvent.id == ev.id &&
        m_spotlightEvent.title == ev.title &&
        m_spotlightEvent.bannerUrl == ev.bannerUrl &&
        m_spotlightEvent.location == ev.location &&
        m_spotlightEvent.link == ev.link &&
        m_spotlightEvent.ticketsUrl == ev.ticketsUrl &&
        m_spotlightEvent.startTimeUtcMs == ev.startTimeUtcMs &&
        m_spotlightEvent.isUpcoming == ev.isUpcoming) {
        return;
    }
    m_hasSpotlight = true;
    m_spotlightEvent = ev;
    clearLayout(m_spotlight->layout());

    auto* banner = new BannerLabel(m_spotlight);
    banner->setObjectName(QStringLiteral("SpotlightBanner"));
    m_spotlightBanner = banner;
    banner->setMinimumHeight(202);
    auto* bl = new QVBoxLayout(banner);
    bl->setContentsMargins(26, 18, 26, 20);
    bl->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(10);
    const bool isLive = ev.isUpcoming && ev.startTimeUtcMs > 0 && ev.startTimeUtcMs <= now;
    if (isLive) {
        topRow->addWidget(new motion::LivePulseBadge(banner), 0, Qt::AlignVCenter);
    } else {
        auto* upcomingPill = new QLabel(banner);
        upcomingPill->setObjectName(QStringLiteral("UpcomingPill"));
        upcomingPill->setFixedHeight(24);
        // Crisp icon + uppercase label in one compact pill.
        auto* pillRow = new QHBoxLayout(upcomingPill);
        pillRow->setContentsMargins(8, 0, 10, 0);
        pillRow->setSpacing(5);
        auto* ico = new QLabel(upcomingPill);
        ico->setFixedSize(13, 13);
        ico->setPixmap(renderVectorIconPixmap(UiIcon::Clock, pal::goldSoft(), 13));
        auto* txt = new QLabel(QStringLiteral("PROCHAIN ÉVÉNEMENT"), upcomingPill);
        txt->setObjectName(QStringLiteral("UpcomingPillText"));
        pillRow->addWidget(ico);
        pillRow->addWidget(txt);
        topRow->addWidget(upcomingPill, 0, Qt::AlignVCenter);
    }
    topRow->addStretch(1);
    if (!ev.location.isEmpty()) {
        auto* loc = makeCompactPill(ev.location, QStringLiteral("SpotlightLocation"), banner, 24);
        topRow->addWidget(loc, 0, Qt::AlignVCenter);
    }
    bl->addLayout(topRow);
    bl->addStretch(1);

    auto* title = new QLabel(ev.title.isEmpty() ? QStringLiteral("EVW") : ev.title, banner);
    title->setObjectName(QStringLiteral("SpotlightTitle"));
    title->setWordWrap(true);
    bl->addWidget(title);

    auto* metaRow = new QHBoxLayout();
    metaRow->setSpacing(12);
    const QString localDate = ev.startTimeUtcMs > 0 ? formatEventLocalDateTime(ev.startTimeUtcMs) : QString();
    if (!localDate.isEmpty()) {
        auto* dt = new QLabel(localDate, banner);
        dt->setObjectName(QStringLiteral("SpotlightDate"));
        metaRow->addWidget(dt, 0, Qt::AlignVCenter);
    }
    if (ev.startTimeUtcMs > 0 && ev.startTimeUtcMs > now) {
        auto* cd = new motion::CountdownBadge(banner);
        cd->setObjectName(QStringLiteral("SpotlightCountdown"));
        cd->setTargetUtcMs(ev.startTimeUtcMs);
        metaRow->addWidget(cd, 0, Qt::AlignVCenter);
    }
    metaRow->addStretch(1);
    bl->addLayout(metaRow);

    auto* ctaRow = new QHBoxLayout();
    ctaRow->setSpacing(10);
    auto* liveBtn = new QPushButton(QStringLiteral("Ouvrir Live / PPV"), banner);
    liveBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    liveBtn->setCursor(Qt::PointingHandCursor);
    liveBtn->setIcon(makeVectorIcon(UiIcon::Play, Qt::white, 14));
    liveBtn->setIconSize(QSize(14, 14));
    connect(liveBtn, &QPushButton::clicked, this, &EventsView::openLiveRequested);
    ctaRow->addWidget(liveBtn);

    if (!ev.link.isEmpty()) {
        auto* siteBtn = new QPushButton(QStringLiteral("Site officiel"), banner);
        siteBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        siteBtn->setCursor(Qt::PointingHandCursor);
        siteBtn->setIcon(makeVectorIcon(UiIcon::ExternalArrow, pal::text(), 14));
        siteBtn->setIconSize(QSize(14, 14));
        connect(siteBtn, &QPushButton::clicked, this, [url = ev.link]() { openExternalUrl(url); });
        ctaRow->addWidget(siteBtn);
    }
    if (!ev.ticketsUrl.isEmpty()) {
        auto* ticketsBtn = new QPushButton(QStringLiteral("Billets"), banner);
        ticketsBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        ticketsBtn->setCursor(Qt::PointingHandCursor);
        ticketsBtn->setIcon(makeVectorIcon(UiIcon::Ticket, pal::goldSoft(), 14));
        ticketsBtn->setIconSize(QSize(14, 14));
        connect(ticketsBtn, &QPushButton::clicked, this, [url = ev.ticketsUrl]() { openExternalUrl(url); });
        ctaRow->addWidget(ticketsBtn);
    }
    ctaRow->addStretch(1);
    bl->addLayout(ctaRow);

    m_spotlight->layout()->addWidget(banner);
    m_spotlight->setVisible(true);
    setupBannerImage(banner, ev.bannerUrl);
}

void EventsView::renderUpcomingSpotlightDetail(const EventSummary& ev, bool forceRelayout) {
    const int availW = availableGridWidth();
    if (!forceRelayout &&
        m_showingUpcomingDetail &&
        m_lastRenderedId == 0 &&
        m_lastRenderedCount == 0 &&
        m_lastRenderedFirstTitle == ev.title &&
        std::abs(availW - m_lastLayoutWidth) < 24) {
        return;
    }
    m_showingUpcomingDetail = true;
    m_spotlightEvent = ev;
    m_currentDetail = EventDetail();
    m_lastRenderedId = 0;
    m_lastRenderedCount = 0;
    m_lastRenderedFirstTitle = ev.title;
    m_lastLayoutWidth = availW;

    m_heroTitle->setText(ev.title.isEmpty() ? QStringLiteral("PROCHAIN ÉVÉNEMENT") : ev.title);
    m_heroDate->setText(ev.startTimeUtcMs > 0
        ? formatEventLocalDateTime(ev.startTimeUtcMs)
        : QStringLiteral("Date à confirmer"));
    m_heroMatchPill->setVisible(false);
    m_heroTimings->clear();
    m_heroTimings->setVisible(false);

    UpdatesGuard gridGuard(m_gridContainer);
    m_imageTargets.clear();
    clearLayout(m_grid);
    const int cols = computeCols(availW);
    for (int c = 0; c < 6; ++c) m_grid->setColumnStretch(c, c < cols ? 1 : 0);
    QSet<QString> requestedUrls;

    auto* card = new QFrame(m_gridContainer);
    card->setObjectName(QStringLiteral("StaticCard"));
    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(14, 14, 14, 18);
    cl->setSpacing(14);

    auto* poster = new BannerLabel(card);
    poster->setObjectName(QStringLiteral("UpcomingHeroPoster"));
    poster->setMinimumHeight(270);
    auto* pl = new QVBoxLayout(poster);
    pl->setContentsMargins(24, 20, 24, 20);
    pl->setSpacing(8);
    auto* pill = makeCompactPill(QStringLiteral("PROCHAIN ÉVÉNEMENT"),
                                 QStringLiteral("AccentBadge"), poster, 24);
    pl->addWidget(pill, 0, Qt::AlignLeft | Qt::AlignTop);
    pl->addStretch(1);
    auto* pTitle = new QLabel(ev.title, poster);
    pTitle->setObjectName(QStringLiteral("SpotlightTitle"));
    pTitle->setWordWrap(true);
    pl->addWidget(pTitle);
    const QString localDate = ev.startTimeUtcMs > 0 ? formatEventLocalDateTime(ev.startTimeUtcMs) : QString();
    if (!localDate.isEmpty() || !ev.location.isEmpty()) {
        auto* info = new QLabel(QStringList{localDate, ev.location}.join(QStringLiteral("  ·  ")), poster);
        info->setObjectName(QStringLiteral("SpotlightDate"));
        info->setWordWrap(true);
        pl->addWidget(info);
    }
    cl->addWidget(poster);
    setupBannerImage(poster, ev.bannerUrl, &requestedUrls);

    auto* infoCard = new QFrame(card);
    infoCard->setObjectName(QStringLiteral("StateCard"));
    auto* il = new QVBoxLayout(infoCard);
    il->setContentsMargins(22, 20, 22, 22);
    il->setSpacing(12);
    auto* head = new QLabel(QStringLiteral("CARTE DES COMBATS À ANNONCER"), infoCard);
    head->setObjectName(QStringLiteral("SectionTitle"));
    il->addWidget(head);
    auto* desc = new QLabel(
        QStringLiteral("La carte complète et les affiches de matchs apparaîtront ici dès leur "
                       "annonce officielle sur evwsports.com."), infoCard);
    desc->setObjectName(QStringLiteral("StateCardSub"));
    desc->setWordWrap(true);
    il->addWidget(desc);

    auto* meta = new QHBoxLayout();
    meta->setSpacing(14);
    if (ev.startTimeUtcMs > 0 && ev.startTimeUtcMs > QDateTime::currentMSecsSinceEpoch()) {
        auto* cd = new motion::CountdownBadge(infoCard);
        cd->setObjectName(QStringLiteral("SpotlightDetailCountdown"));
        cd->setTargetUtcMs(ev.startTimeUtcMs);
        meta->addWidget(cd, 0, Qt::AlignVCenter);
    }
    if (!localDate.isEmpty()) {
        auto* d = new QLabel(localDate, infoCard);
        d->setObjectName(QStringLiteral("GoldLabelLg"));
        meta->addWidget(d, 0, Qt::AlignVCenter);
    }
    if (!ev.location.isEmpty()) {
        meta->addWidget(makeCompactPill(ev.location, QStringLiteral("CountPill"), infoCard, 24),
                        0, Qt::AlignVCenter);
    }
    meta->addStretch(1);
    il->addLayout(meta);

    auto* cta = new QHBoxLayout();
    cta->setSpacing(10);
    auto* ppvBtn = new QPushButton(QStringLiteral("Ouvrir Live / PPV"), infoCard);
    ppvBtn->setObjectName(QStringLiteral("PrimaryBtn"));
    ppvBtn->setCursor(Qt::PointingHandCursor);
    ppvBtn->setIcon(makeVectorIcon(UiIcon::Play, Qt::white, 14));
    ppvBtn->setIconSize(QSize(14, 14));
    connect(ppvBtn, &QPushButton::clicked, this, &EventsView::openLiveRequested);
    cta->addWidget(ppvBtn);
    if (!ev.link.isEmpty()) {
        auto* siteBtn = new QPushButton(QStringLiteral("Site officiel"), infoCard);
        siteBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        siteBtn->setCursor(Qt::PointingHandCursor);
        siteBtn->setIcon(makeVectorIcon(UiIcon::ExternalArrow, pal::text(), 14));
        siteBtn->setIconSize(QSize(14, 14));
        connect(siteBtn, &QPushButton::clicked, this, [url = ev.link]() { openExternalUrl(url); });
        cta->addWidget(siteBtn);
    }
    if (!ev.ticketsUrl.isEmpty()) {
        auto* ticketsBtn = new QPushButton(QStringLiteral("Billets"), infoCard);
        ticketsBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        ticketsBtn->setCursor(Qt::PointingHandCursor);
        ticketsBtn->setIcon(makeVectorIcon(UiIcon::Ticket, pal::goldSoft(), 14));
        ticketsBtn->setIconSize(QSize(14, 14));
        connect(ticketsBtn, &QPushButton::clicked, this, [url = ev.ticketsUrl]() { openExternalUrl(url); });
        cta->addWidget(ticketsBtn);
    }
    cta->addStretch(1);
    il->addLayout(cta);
    cl->addWidget(infoCard);
    m_grid->addWidget(card, 0, 0, 1, cols);
}

void EventsView::showLoadingSkeletons() {
    const int availW = availableGridWidth();
    m_lastLayoutWidth = availW;
    m_gridContainer->setUpdatesEnabled(false);
    m_imageTargets.clear();
    clearLayout(m_grid);

    const int cols = computeCols(availW);
    for (int c = 0; c < 6; ++c) m_grid->setColumnStretch(c, c < cols ? 1 : 0);
    const int cellW = (availW - (cols - 1) * kGridGap) / cols;
    const int mediaH = std::clamp(static_cast<int>((cellW - 20) * 1.24), 180, 290);
    for (int i = 0; i < cols * 2; ++i) {
        auto* shim = new motion::ShimmerSkeleton(m_gridContainer, 12.0, 4);
        shim->setFixedHeight(mediaH + 86);
        m_grid->addWidget(shim, i / cols, i % cols);
    }
    m_gridContainer->setUpdatesEnabled(true);
}

void EventsView::showErrorState(const QString& message) {
    m_gridContainer->setUpdatesEnabled(false);
    m_imageTargets.clear();
    clearLayout(m_grid);
    for (int c = 0; c < 6; ++c) m_grid->setColumnStretch(c, c == 0 ? 1 : 0);
    auto* state = createStateCard(
        m_gridContainer,
        UiIcon::ErrorCircle,
        QStringLiteral("Chargement impossible"),
        message,
        QStringLiteral("Réessayer"),
        [this]() { refresh(); },
        QColor(0xFF, 0x3B, 0x4E));
    m_grid->addWidget(state, 0, 0);
    m_gridContainer->setUpdatesEnabled(true);
}

void EventsView::openPosterZoomDialog(const QString& title, const QString& imageUrl) {
    if (!m_repo || imageUrl.isEmpty()) return;
    const QPixmap px = m_repo->cachedPixmap(imageUrl);
    if (px.isNull()) return;

    auto* dlg = new QDialog(window());
    dlg->setObjectName(QStringLiteral("PosterZoomDialog"));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(title);
    dlg->setModal(true);

    auto* lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(18, 14, 18, 16);
    lay->setSpacing(12);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(12);
    auto* titleLbl = new QLabel(title, dlg);
    titleLbl->setObjectName(QStringLiteral("PosterZoomTitle"));
    titleLbl->setWordWrap(true);

    auto* closeBtn = new QPushButton(QStringLiteral("Fermer"), dlg);
    closeBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setIcon(makeVectorIcon(UiIcon::Close, pal::text(), 14));
    closeBtn->setIconSize(QSize(14, 14));
    connect(closeBtn, &QPushButton::clicked, dlg, &QDialog::accept);

    topRow->addWidget(titleLbl, 1);
    topRow->addWidget(closeBtn);
    lay->addLayout(topRow);

    const QRect avail = screen() ? screen()->availableGeometry() : QRect(0, 0, 1280, 960);
    const int maxW = std::min(760, std::max(320, avail.width() - 100));
    const int maxH = std::min(860, std::max(360, avail.height() - 160));
    const QSize scaledSize = px.size().scaled(maxW, maxH, Qt::KeepAspectRatio);

    auto* img = new DismissibleImageLabel(dlg, dlg);
    img->setObjectName(QStringLiteral("AvatarLabel"));
    img->setPixmap(roundedRectPixmap(px, scaledSize, 12));
    img->setAlignment(Qt::AlignCenter);
    lay->addWidget(img, 1, Qt::AlignCenter);

    auto* hintLbl = new QLabel(QStringLiteral("Clique sur l'affiche ou appuie sur Échap pour fermer"), dlg);
    hintLbl->setObjectName(QStringLiteral("DimLabelSm"));
    hintLbl->setAlignment(Qt::AlignCenter);
    lay->addWidget(hintLbl);

    dlg->adjustSize();
    dlg->show();
}

void EventsView::renderDetail(const EventDetail& detail, bool forceRelayout) {
    const QString firstTitle = detail.matchups.isEmpty() ? QString() : detail.matchups.first().title;
    const int availW = availableGridWidth();
    if (!forceRelayout &&
        detail.id == m_lastRenderedId &&
        detail.matchups.size() == m_lastRenderedCount &&
        firstTitle == m_lastRenderedFirstTitle &&
        std::abs(availW - m_lastLayoutWidth) < 24) {
        return;
    }

    m_currentDetail = detail;
    m_lastRenderedId = detail.id;
    m_lastRenderedCount = static_cast<int>(detail.matchups.size());
    m_lastRenderedFirstTitle = firstTitle;
    m_lastLayoutWidth = availW;

    m_heroTitle->setText(detail.title.isEmpty() ? detail.slug.toUpper() : detail.title);
    const QString cleanDate = cleanDateSubtitle(detail.dateLine);
    m_heroDate->setText(cleanDate.isEmpty() ? QStringLiteral("Carte officielle") : cleanDate);

    const qsizetype matchCount = detail.matchups.size();
    if (matchCount > 0) {
        m_heroMatchPill->setText(QStringLiteral("%1 %2")
            .arg(matchCount)
            .arg(matchCount > 1 ? QStringLiteral("combats") : QStringLiteral("combat")));
        m_heroMatchPill->setVisible(true);
    } else {
        m_heroMatchPill->setVisible(false);
    }

    const QString timingsText = detail.timings.join(QStringLiteral("  ·  "));
    m_heroTimings->setText(timingsText);
    m_heroTimings->setVisible(!timingsText.isEmpty());

    UpdatesGuard gridGuard(m_gridContainer);
    m_imageTargets.clear();
    clearLayout(m_grid);

    if (detail.matchups.isEmpty()) {
        for (int c = 0; c < 6; ++c) m_grid->setColumnStretch(c, c == 0 ? 1 : 0);
        auto* empty = createStateCard(
            m_gridContainer,
            UiIcon::Calendar,
            QStringLiteral("Aucun combat publié"),
            QStringLiteral("Les affiches de matchs ne sont pas encore disponibles pour cet événement."));
        m_grid->addWidget(empty, 0, 0);
        return;
    }

    const int cols = computeCols(availW);
    for (int c = 0; c < 6; ++c) m_grid->setColumnStretch(c, c < cols ? 1 : 0);

    const int cellW = (availW - (cols - 1) * kGridGap) / cols;
    const int posterW = std::clamp(cellW - 22, 150, 290);
    const int posterH = static_cast<int>(std::lround(posterW * 1.26));
    const QSize posterSize(posterW, posterH);

    // Group matchups by tier (page order preserved: Main Card → Extended Pass → Preliminaries)
    QVector<MatchTier> order;
    order.reserve(4);
    QHash<int, QVector<int>> groups;
    groups.reserve(4);
    for (int i = 0; i < detail.matchups.size(); ++i) {
        const MatchTier t = matchTierFromText(detail.matchups[i].section);
        auto it = groups.find(static_cast<int>(t));
        if (it == groups.end()) {
            order.append(t);
            it = groups.insert(static_cast<int>(t), {});
        }
        it.value().append(i);
    }
    const bool showHeaders = order.size() > 1 || (order.size() == 1 && order.first() != MatchTier::Other);

    QSet<QString> requestedUrls;
    int row = 0;
    for (const MatchTier tier : order) {
        const auto& idxs = groups[static_cast<int>(tier)];
        if (showHeaders) {
            m_grid->addWidget(makeTierHeader(tier, static_cast<int>(idxs.size()), m_gridContainer), row++, 0, 1, cols);
        }
        for (int k = 0; k < idxs.size(); ++k) {
            const auto& mu = detail.matchups[idxs[k]];
            auto* card = new ClickableCard(m_gridContainer);
            new motion::HoverGlowFilter(card);
            card->setToolTip(QStringLiteral("%1 — %2\nCliquer pour agrandir").arg(mu.title, matchTierLabel(tier)));
            const QString muTitle = mu.title;
            const QString muUrl = mu.imageUrl;
            connect(card, &QAbstractButton::clicked, this, [this, muTitle, muUrl]() {
                openPosterZoomDialog(muTitle, muUrl);
            });

            auto* cl = new QVBoxLayout(card);
            cl->setContentsMargins(11, 11, 11, 13);
            cl->setSpacing(9);

            auto* poster = new QLabel(card);
            poster->setFixedSize(posterSize);
            poster->setAlignment(Qt::AlignCenter);

            const QPixmap cached = m_repo ? m_repo->cachedRoundedPixmap(mu.imageUrl, posterSize, kPosterRadius) : QPixmap();
            if (!cached.isNull()) {
                poster->setPixmap(cached);
            } else {
                poster->setPixmap(createEvwPlaceholderPixmap(posterSize, kPosterRadius));
                if (m_repo && !mu.imageUrl.isEmpty()) {
                    m_imageTargets[mu.imageUrl].append(poster);
                    if (!requestedUrls.contains(mu.imageUrl)) {
                        requestedUrls.insert(mu.imageUrl);
                        m_repo->requestImage(mu.imageUrl, 720);
                    }
                }
            }
            if (showHeaders) addTierOverlay(poster, tier);

            auto* lbl = new QLabel(mu.title, card);
            lbl->setObjectName(QStringLiteral("MatchCardName"));
            lbl->setWordWrap(true);
            lbl->setAlignment(Qt::AlignCenter | Qt::AlignTop);
            lbl->setMinimumHeight(36);

            cl->addWidget(poster, 0, Qt::AlignHCenter);
            cl->addWidget(lbl);
            cl->addStretch(1);
            m_grid->addWidget(card, row + k / cols, k % cols);
        }
        row += static_cast<int>((idxs.size() + cols - 1) / cols);
    }
}

void EventsView::updateImageLabels(const QString& url, const QPixmap& px) {
    const bool hasTargets = m_imageTargets.contains(url);
    const bool isSpotlightBanner = m_spotlightBanner && m_hasSpotlight &&
        url == m_spotlightEvent.bannerUrl;
    if (!hasTargets && !isSpotlightBanner) return;
    const QPixmap base = (!px.isNull()) ? px : (m_repo ? m_repo->cachedPixmap(url) : QPixmap());
    if (base.isNull()) return;
    if (isSpotlightBanner) {
        if (auto* b = dynamic_cast<BannerLabel*>(m_spotlightBanner.data())) b->setBannerPixmap(base);
    }
    if (!hasTargets) return;
    const auto targets = m_imageTargets.take(url);
    for (const QPointer<QLabel>& lbl : targets) {
        if (!lbl) continue;
        if (auto* b = dynamic_cast<BannerLabel*>(lbl.data())) {
            b->setBannerPixmap(base);
            continue;
        }
        const QPixmap rounded = m_repo
            ? m_repo->cachedRoundedPixmap(url, lbl->size(), kPosterRadius)
            : roundedRectPixmap(base, lbl->size(), kPosterRadius);
        lbl->setPixmap(rounded.isNull() ? roundedRectPixmap(base, lbl->size(), kPosterRadius) : rounded);
    }
}

} // namespace evw
