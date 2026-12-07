#include "ui/EventsView.h"
#include "data/EvwRepository.h"
#include "ui/ImageUtils.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QTimer>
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
    m_heroDate->setObjectName(QStringLiteral("GoldLabel"));
    m_heroDate->setStyleSheet(QStringLiteral("font-size: 14px;"));
    m_heroDate->setWordWrap(true);

    m_heroTimings = new QLabel(hero);
    m_heroTimings->setObjectName(QStringLiteral("MutedLabel"));
    m_heroTimings->setStyleSheet(QStringLiteral("font-size: 12px;"));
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
            if (m_currentDetail.id > 0) {
                renderDetail(m_currentDetail, true);
            } else if (m_events.isEmpty()) {
                showLoadingSkeletons();
            }
        }
    });

    connect(ppvBtn, &QPushButton::clicked, this, &EventsView::openLiveRequested);
    connect(refreshBtn, &QPushButton::clicked, this, &EventsView::refresh);

    connect(m_eventCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx >= 0 && idx < m_events.size()) {
            m_selectedEventId = m_events[idx].id;
            m_heroTitle->setText(m_events[idx].title);
            m_heroDate->setText(QStringLiteral("Chargement de la carte…"));
            m_heroMatchPill->setVisible(false);
            m_heroTimings->clear();
            m_heroTimings->setVisible(false);
            if (m_loaded) showLoadingSkeletons();
            if (m_repo) m_repo->fetchEventDetail(m_events[idx].id);
        }
    });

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
            m_repo->fetchEventDetail(events[selectIdx].id);
        });

        connect(m_repo, &EvwRepository::eventDetailReady, this, [this](const EventDetail& detail, bool) {
            if (m_selectedEventId > 0 && detail.id != m_selectedEventId) return;
            m_currentDetail = detail;
            if (m_loaded) renderDetail(detail);
        });

        connect(m_repo, &EvwRepository::imageReady, this, &EventsView::updateImageLabels);

        connect(m_repo, &EvwRepository::errorOccurred, this, [this](const QString& ctx, const QString&) {
            if ((ctx == QLatin1String("Événements") || ctx == QLatin1String("Carte de l'événement")) &&
                m_currentDetail.id == 0) {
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
    preloadData();
    if (m_loaded) return;
    m_loaded = true;
    if (m_currentDetail.id > 0) {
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
        m_repo->fetchEventDetail(m_events[idx].id, true);
    }
}

int EventsView::availableGridWidth() const {
    return availableScrollWidth(m_scroll, width(), 260);
}

void EventsView::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    if (m_resizeTimer) m_resizeTimer->start();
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
        m_grid->addWidget(createSkeletonCard(m_gridContainer, mediaH, 2), i / cols, i % cols);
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
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(title);
    dlg->setModal(true);
    dlg->setStyleSheet(QStringLiteral(
        "QDialog { background-color: #06080C; border: 1px solid #232A37; }"));

    auto* lay = new QVBoxLayout(dlg);
    lay->setContentsMargins(18, 14, 18, 16);
    lay->setSpacing(12);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(12);
    auto* titleLbl = new QLabel(title, dlg);
    titleLbl->setWordWrap(true);
    titleLbl->setStyleSheet(QStringLiteral(
        "font-size: 16px; font-weight: 900; font-style: italic; color: #FFFFFF; background: transparent; border: none;"));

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
    img->setPixmap(roundedRectPixmap(px, scaledSize, 12));
    img->setAlignment(Qt::AlignCenter);
    img->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
    lay->addWidget(img, 1, Qt::AlignCenter);

    auto* hintLbl = new QLabel(QStringLiteral("Clique sur l'affiche ou appuie sur Échap pour fermer"), dlg);
    hintLbl->setObjectName(QStringLiteral("DimLabel"));
    hintLbl->setAlignment(Qt::AlignCenter);
    hintLbl->setStyleSheet(QStringLiteral("font-size: 11px; color: #5C6678; background: transparent;"));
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

    m_gridContainer->setUpdatesEnabled(false);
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
        m_gridContainer->setUpdatesEnabled(true);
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
    QHash<int, QVector<int>> groups;
    for (int i = 0; i < detail.matchups.size(); ++i) {
        const MatchTier t = matchTierFromText(detail.matchups[i].section);
        if (!groups.contains(static_cast<int>(t))) order.append(t);
        groups[static_cast<int>(t)].append(i);
    }
    const bool showHeaders = order.size() > 1 || (order.size() == 1 && order.first() != MatchTier::Other);

    int row = 0;
    for (const MatchTier tier : order) {
        const auto& idxs = groups[static_cast<int>(tier)];
        if (showHeaders) {
            m_grid->addWidget(makeTierHeader(tier, static_cast<int>(idxs.size()), m_gridContainer), row++, 0, 1, cols);
        }
        for (int k = 0; k < idxs.size(); ++k) {
            const auto& mu = detail.matchups[idxs[k]];
            auto* card = new ClickableCard(m_gridContainer);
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
                    m_repo->requestImage(mu.imageUrl, 720);
                }
            }
            if (showHeaders) addTierOverlay(poster, tier);

            auto* lbl = new QLabel(mu.title, card);
            lbl->setWordWrap(true);
            lbl->setAlignment(Qt::AlignCenter | Qt::AlignTop);
            lbl->setMinimumHeight(36);
            lbl->setStyleSheet(QStringLiteral("font-weight: 800; font-size: 13px; color: #F5F7FA; background: transparent;"));

            cl->addWidget(poster, 0, Qt::AlignHCenter);
            cl->addWidget(lbl);
            cl->addStretch(1);
            m_grid->addWidget(card, row + k / cols, k % cols);
        }
        row += static_cast<int>((idxs.size() + cols - 1) / cols);
    }
    m_gridContainer->setUpdatesEnabled(true);
}

void EventsView::updateImageLabels(const QString& url, const QPixmap& px) {
    if (!m_imageTargets.contains(url)) return;
    const auto targets = m_imageTargets.take(url);
    const QPixmap base = (!px.isNull()) ? px : (m_repo ? m_repo->cachedPixmap(url) : QPixmap());
    if (base.isNull()) return;
    for (const QPointer<QLabel>& lbl : targets) {
        if (!lbl) continue;
        const QPixmap rounded = m_repo
            ? m_repo->cachedRoundedPixmap(url, lbl->size(), kPosterRadius)
            : roundedRectPixmap(base, lbl->size(), kPosterRadius);
        lbl->setPixmap(rounded.isNull() ? roundedRectPixmap(base, lbl->size(), kPosterRadius) : rounded);
    }
}

} // namespace evw
