#include "ui/PortalCatalogWidget.h"
#include "data/EvwRepository.h"
#include "data/MatchMetadata.h"
#include "ui/ImageUtils.h"
#include "ui/MatchDetailModal.h"
#include "ui/Motion.h"
#include "ui/Palette.h"
#include "ui/PortalCatalogHelpers.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace evw {

namespace {
constexpr int kPageMarginH = 32;
constexpr int kRowGap = 14;
constexpr int kThumbRadius = 10;
} // namespace

PortalCatalogWidget::PortalCatalogWidget(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    setObjectName(QStringLiteral("CatalogRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    installSmoothScroll(m_scroll);
    m_container = new QWidget(m_scroll);
    m_container->setObjectName(QStringLiteral("ScrollContent"));
    m_layout = new QVBoxLayout(m_container);
    m_layout->setContentsMargins(kPageMarginH, 24, kPageMarginH - 8, 32);
    m_layout->setSpacing(30);
    m_layout->addStretch(1);
    m_scroll->setWidget(m_container);
    root->addWidget(m_scroll, 1);

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(140);
    connect(m_searchTimer, &QTimer::timeout, this, &PortalCatalogWidget::render);

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(90);
    connect(m_resizeTimer, &QTimer::timeout, this, [this]() {
        if (std::abs(availableContentWidth() - m_lastLayoutWidth) >= 32) render();
    });

    // Home fight card: follow the first (next) event of the official list.
    if (m_repo) {
        connect(m_repo, &EvwRepository::eventsListReady, this, [this](const QVector<EventSummary>& events, bool) {
            if (events.isEmpty()) return;
            EventSummary target;
            bool found = false;
            for (const auto& ev : events) {
                if (ev.id > 0) { target = ev; found = true; break; }
            }
            if (!found) {
                m_homeEventLoaded = true;
                rebuildMatchupsRow();
                return;
            }
            m_homeEventTitle = target.title;
            m_homeEventSlug = target.slug;
            if (target.id != m_homeEventId) {
                m_homeEventId = target.id;
                m_homeEvent = EventDetail();
                m_homeEventSig.clear();
                m_homeEventLoaded = false;
                m_repo->fetchEventDetail(target.id);
            }
        });
        connect(m_repo, &EvwRepository::eventDetailReady, this, [this](const EventDetail& d, bool) {
            if (d.id <= 0 || d.id != m_homeEventId) return;
            m_homeEventLoaded = true;
            QString sig = QString::number(d.id) + d.title + d.dateLine;
            for (const auto& mu : d.matchups) sig += mu.title + QLatin1Char('|') + mu.section;
            m_homeEvent = d;
            if (sig != m_homeEventSig) {
                m_homeEventSig = sig;
                render(); // hero + tiles show which fights each pass includes
            } else {
                rebuildMatchupsRow();
            }
        });
        connect(m_repo, &EvwRepository::errorOccurred, this, [this](const QString& ctx, const QString&) {
            if (ctx == QLatin1String("Carte de l'événement") && m_homeEvent.matchups.isEmpty() && !m_homeEventLoaded) {
                m_homeEventLoaded = true;
                rebuildMatchupsRow();
            }
        });
    }

    render();
}

int PortalCatalogWidget::availableContentWidth() const {
    return availableScrollWidth(m_scroll, width(), 320) - 8;
}

void PortalCatalogWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (m_resizeTimer) m_resizeTimer->start();
}

void PortalCatalogWidget::setCatalog(const PortalCatalog& catalog) {
    m_catalog = catalog;
    render();
}

void PortalCatalogWidget::setUpcomingEvent(const EventSummary& ev) {
    const QString sig = ev.slug + QLatin1Char('|') + ev.title + QLatin1Char('|') + ev.location +
                        QLatin1Char('|') + ev.bannerUrl + QLatin1Char('|') +
                        QString::number(ev.startTimeUtcMs) + QLatin1Char('|') +
                        (ev.isUpcoming ? QLatin1Char('1') : QLatin1Char('0'));
    if (sig == m_lastUpcomingSig) return;
    m_lastUpcomingSig = sig;
    m_upcomingEvent = ev;
    if (sig != m_lastRenderedUpcomingSig) {
        render();
    }
}

void PortalCatalogWidget::setSearchQuery(const QString& query) {
    const QString q = query.trimmed();
    if (q == m_query) return;
    m_query = q;
    m_searchTimer->start();
}

QVector<Matchup> PortalCatalogWidget::matchesForTile(const PortalTile& tile, MatchTier* tierOut) const {
    const MatchTier tier = matchTierFromText(tile.title);
    if (tierOut) *tierOut = tier;
    if (tier == MatchTier::Other || m_homeEvent.matchups.isEmpty()) return {};
    const int tileNo = eventNumberIn(tile.title);
    const int evNo = eventNumberIn(m_homeEvent.title.isEmpty() ? m_homeEvent.slug : m_homeEvent.title);
    if (tileNo < 0 || tileNo != evNo) return {};
    QVector<Matchup> out;
    out.reserve(m_homeEvent.matchups.size());
    for (const auto& mu : m_homeEvent.matchups) {
        if (matchTierFromText(mu.section) == tier) out.append(mu);
    }
    return out;
}

void PortalCatalogWidget::trackImage(QLabel* label, const QString& url, const QSize& size, int radius, int requestDim) {
    const QSize qSize = quantizePixmapSize(size);
    const QPixmap px = (m_repo && !url.isEmpty()) ? m_repo->cachedRoundedPixmap(url, qSize, radius) : QPixmap();
    if (!px.isNull()) {
        label->setPixmap(px);
        return;
    }
    label->setPixmap(createEvwPlaceholderPixmap(size, radius));
    if (m_repo && !url.isEmpty()) {
        const bool alreadyPending = m_imageTargets.contains(url);
        m_imageTargets[url].append({label, radius});
        if (!alreadyPending) m_repo->requestImage(url, requestDim);
    }
}

void PortalCatalogWidget::updateImage(const QString& url, const QPixmap& px) {
    const QPixmap base = (!px.isNull()) ? px : (m_repo ? m_repo->cachedPixmap(url) : QPixmap());
    if (base.isNull()) return;
    if (m_hero && url == m_heroUrl) {
        m_hero->setPixmap(base);
    }
    if (!m_imageTargets.contains(url)) return;
    const auto targets = m_imageTargets.take(url);
    for (const auto& t : targets) {
        if (!t.label) continue;
        const QSize qSize = quantizePixmapSize(t.label->size());
        const QPixmap rounded = m_repo
            ? m_repo->cachedRoundedPixmap(url, qSize, t.radius)
            : roundedRectPixmap(base, qSize, t.radius);
        t.label->setPixmap(rounded.isNull() ? roundedRectPixmap(base, qSize, t.radius) : rounded);
    }
}

QWidget* PortalCatalogWidget::buildHero(const PortalTile& tile, const QString& sectionTitle, int availW) {
    auto* hero = new HeroBanner(m_container);
    const int heroH = std::clamp(static_cast<int>(availW * 0.36), 300, 460);
    hero->setMinimumHeight(heroH);
    hero->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    hero->setCursor(Qt::PointingHandCursor);
    hero->onClick = [this, tile]() { emit tileSelected(tile); };
    new motion::HoverGlowFilter(hero);

    m_hero = hero;
    m_heroUrl = tile.thumbnailUrl;
    const QPixmap px = (m_repo && !tile.thumbnailUrl.isEmpty()) ? m_repo->cachedPixmap(tile.thumbnailUrl) : QPixmap();
    if (!px.isNull()) {
        hero->setPixmap(px);
    } else if (m_repo && !tile.thumbnailUrl.isEmpty()) {
        m_repo->requestImage(tile.thumbnailUrl, 1600);
    }

    const TileKind kind = classifyPortalTile(tile, sectionTitle);
    const bool isReplay = (kind == TileKind::Replay);
    const bool upcoming = (kind == TileKind::Upcoming);

    auto* v = new QVBoxLayout(hero);
    v->setContentsMargins(40, 34, 40, 38);
    v->setSpacing(10);

    auto* kickRow = new QHBoxLayout();
    kickRow->setSpacing(10);
    auto* kicker = new QLabel(QStringLiteral("À LA UNE"), hero);
    kicker->setObjectName(QStringLiteral("Kicker"));
    kickRow->addWidget(kicker, 0, Qt::AlignVCenter);
    if (kind == TileKind::Live) {
        kickRow->addWidget(new motion::LivePulseBadge(hero), 0, Qt::AlignVCenter);
    } else if (kind == TileKind::Upcoming) {
        kickRow->addWidget(makeCompactPill(QStringLiteral("PROCHAIN"), QStringLiteral("UpcomingOverlayBadge"), hero, 22), 0, Qt::AlignVCenter);
    } else {
        kickRow->addWidget(makeCompactPill(QStringLiteral("REPLAY · %1").arg(tile.duration), QStringLiteral("GoldBadge"), hero, 22), 0, Qt::AlignVCenter);
    }
    kickRow->addStretch(1);
    v->addStretch(1);
    v->addLayout(kickRow);

    const int textMaxW = std::max(320, static_cast<int>(availW * 0.56));
    auto* title = new QLabel(tile.title, hero);
    title->setObjectName(availW >= 900 ? QStringLiteral("HeroTitleXL") : QStringLiteral("HeroTitle"));
    title->setWordWrap(true);
    title->setMaximumWidth(textMaxW);
    v->addWidget(title);

    const QString sub = cleanDateSubtitle(tile.subtitle);
    if (!sub.isEmpty()) {
        auto* s = new QLabel(sub, hero);
        s->setObjectName(QStringLiteral("GoldLabelLg"));
        s->setWordWrap(true);
        s->setMaximumWidth(textMaxW);
        v->addWidget(s);
    }

    MatchTier heroTier = MatchTier::Other;
    const QVector<Matchup> included = matchesForTile(tile, &heroTier);
    if (!included.isEmpty()) {
        QStringList names;
        names.reserve(std::min<qsizetype>(included.size(), 4));
        for (int i = 0; i < included.size() && i < 4; ++i) names << included[i].title;
        QString list = names.join(QStringLiteral(" · "));
        if (included.size() > 4) list += QStringLiteral(" · +%1 autres").arg(included.size() - 4);
        const int boxW = std::min(textMaxW, 640);
        const QLatin1String tierProp(tierPropertyValue(heroTier));
        auto* inc = new QFrame(hero);
        inc->setObjectName(QStringLiteral("HeroIncluded"));
        inc->setProperty("tier", tierProp);
        inc->setFixedWidth(boxW);
        auto* il = new QVBoxLayout(inc);
        il->setContentsMargins(12, 8, 12, 9);
        il->setSpacing(3);
        auto* ih = new QLabel(QStringLiteral("%1 · %2 COMBATS INCLUS").arg(matchTierLabel(heroTier).toUpper()).arg(included.size()), inc);
        ih->setObjectName(QStringLiteral("HeroIncludedHead"));
        ih->setProperty("tier", tierProp);
        auto* ilist = new QLabel(list, inc);
        ilist->setObjectName(QStringLiteral("HeroIncludedList"));
        ilist->setWordWrap(true);
        ilist->setFixedWidth(boxW - 27);
        ilist->setMinimumHeight(ilist->heightForWidth(boxW - 27));
        il->addWidget(ih);
        il->addWidget(ilist);
        v->addWidget(inc, 0, Qt::AlignLeft);
    }

    if (isReplay && tile.progress > 0.02) {
        const int pct = std::clamp(static_cast<int>(std::lround(tile.progress * 100.0)), 1, 100);
        auto* prog = new QLabel(QStringLiteral("Vu à %1 %").arg(pct), hero);
        prog->setObjectName(QStringLiteral("MutedLabel"));
        v->addWidget(prog);
    }

    v->addSpacing(8);
    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);
    const QString cta = isReplay
        ? (tile.progress > 0.02 ? QStringLiteral("Reprendre") : QStringLiteral("Regarder"))
        : (upcoming ? QStringLiteral("Voir l'événement") : QStringLiteral("Regarder le direct"));
    auto* play = new QPushButton(cta, hero);
    play->setObjectName(QStringLiteral("PrimaryBtn"));
    play->setCursor(Qt::PointingHandCursor);
    play->setIcon(makeVectorIcon(upcoming ? UiIcon::ExternalArrow : UiIcon::Play, Qt::white, 15));
    play->setIconSize(QSize(15, 15));
    play->setMinimumHeight(44);
    connect(play, &QPushButton::clicked, this, [this, tile]() { emit tileSelected(tile); });

    auto* card = new QPushButton(QStringLiteral("Carte des combats"), hero);
    card->setObjectName(QStringLiteral("GlassBtn"));
    card->setCursor(Qt::PointingHandCursor);
    card->setIcon(makeVectorIcon(UiIcon::Calendar, Qt::white, 15));
    card->setIconSize(QSize(15, 15));
    card->setMinimumHeight(44);
    connect(card, &QPushButton::clicked, this, [this]() { emit openEventsRequested(m_homeEventId, m_homeEventSlug); });

    btnRow->addWidget(play);
    btnRow->addWidget(card);
    btnRow->addStretch(1);
    v->addLayout(btnRow);
    return hero;
}

QWidget* PortalCatalogWidget::buildUpcomingSpotlight(const EventSummary& ev, int availW) {
    auto* card = new ClickableCard(m_container);
    card->setObjectName(QStringLiteral("UpcomingSpotlightCard"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    card->setStyleSheet(
        QStringLiteral("#UpcomingSpotlightCard { background: %1; border: 1px solid %2; border-radius: 14px; }")
            .arg(pal::surfaceElevated().name(), pal::borderSpecular().name(QColor::HexArgb)));
    card->setCursor(Qt::PointingHandCursor);
    new motion::HoverGlowFilter(card);
    connect(card, &QAbstractButton::clicked, this, [this, ev]() { emit openEventsRequested(ev.id, ev.slug); });

    auto* row = new QHBoxLayout(card);
    row->setContentsMargins(16, 14, 20, 14);
    row->setSpacing(18);

    const int thumbW = std::clamp(static_cast<int>(availW * 0.22), 140, 240);
    const QSize thumbSize(thumbW, (thumbW * 9) / 16);
    auto* thumb = new QLabel(card);
    thumb->setFixedSize(thumbSize);
    trackImage(thumb, ev.bannerUrl, thumbSize, 10, 640);
    row->addWidget(thumb, 0, Qt::AlignVCenter);

    auto* info = new QVBoxLayout();
    info->setSpacing(6);

    auto* kickRow = new QHBoxLayout();
    kickRow->setSpacing(8);
    auto* kicker = makeCompactPill(QStringLiteral("PROCHAIN ÉVÉNEMENT"), QStringLiteral("UpcomingOverlayBadge"), card, 22);
    kickRow->addWidget(kicker, 0, Qt::AlignVCenter);
    if (ev.startTimeUtcMs > 0) {
        auto* cd = new motion::CountdownBadge(card);
        cd->setTargetUtcMs(ev.startTimeUtcMs);
        kickRow->addWidget(cd, 0, Qt::AlignVCenter);
    }
    kickRow->addStretch(1);
    info->addLayout(kickRow);

    auto* titleLbl = new QLabel(ev.title, card);
    titleLbl->setObjectName(QStringLiteral("HeroTitle"));
    titleLbl->setWordWrap(true);
    info->addWidget(titleLbl);

    QStringList metaParts;
    if (!ev.location.isEmpty()) metaParts << ev.location;
    if (ev.startTimeUtcMs > 0) metaParts << formatEventLocalDateTime(ev.startTimeUtcMs);
    if (!metaParts.isEmpty()) {
        auto* meta = new QLabel(metaParts.join(QStringLiteral(" · ")), card);
        meta->setObjectName(QStringLiteral("GoldLabelLg"));
        meta->setWordWrap(true);
        info->addWidget(meta);
    }
    row->addLayout(info, 1);

    auto* cta = new QPushButton(ev.id > 0 ? QStringLiteral("Voir la carte") : QStringLiteral("Voir l'événement"), card);
    cta->setObjectName(QStringLiteral("SecondaryBtn"));
    cta->setMinimumHeight(34);
    cta->setCursor(Qt::PointingHandCursor);
    connect(cta, &QPushButton::clicked, this, [this, ev]() { emit openEventsRequested(ev.id, ev.slug); });
    row->addWidget(cta, 0, Qt::AlignVCenter);

    return card;
}

QWidget* PortalCatalogWidget::buildTileCard(QWidget* parent, const PortalTile& tile, const QString& sectionTitle, int thumbW) {
    auto* card = new ClickableCard(parent);
    card->setObjectName(QStringLiteral("TileCard"));
    card->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    card->setFixedWidth(thumbW + 16);
    new motion::HoverGlowFilter(card);
    connect(card, &QAbstractButton::clicked, this, [this, tile]() { emit tileSelected(tile); });

    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(8, 8, 8, 12);
    cl->setSpacing(8);

    const QSize thumbSize(thumbW, (thumbW * 9) / 16);
    auto* thumb = new QLabel(card);
    thumb->setFixedSize(thumbSize);
    trackImage(thumb, tile.thumbnailUrl, thumbSize, kThumbRadius, thumbW > 360 ? 960 : 640);

    auto* overlay = new QVBoxLayout(thumb);
    overlay->setContentsMargins(10, 10, 10, 8);
    overlay->setSpacing(0);
    const TileKind kind = classifyPortalTile(tile, sectionTitle);
    auto* topRow = new QHBoxLayout();
    if (kind == TileKind::Live) {
        topRow->addWidget(new motion::LivePulseBadge(thumb), 0, Qt::AlignVCenter);
    } else if (kind == TileKind::Upcoming) {
        topRow->addWidget(makeCompactPill(QStringLiteral("PROCHAIN"), QStringLiteral("UpcomingOverlayBadge"), thumb, 20), 0, Qt::AlignVCenter);
    }
    topRow->addStretch(1);
    overlay->addLayout(topRow);
    overlay->addStretch(1);
    if (kind == TileKind::Replay && !tile.duration.isEmpty()) {
        auto* durRow = new QHBoxLayout();
        durRow->addStretch(1);
        durRow->addWidget(makeCompactPill(tile.duration, QStringLiteral("DurationOverlayBadge"), thumb, 20));
        overlay->addLayout(durRow);
    }
    if (tile.progress > 0.0) {
        overlay->addSpacing(6);
        auto* pb = new QProgressBar(thumb);
        pb->setObjectName(QStringLiteral("ThumbProgress"));
        pb->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        pb->setRange(0, 1000);
        pb->setValue(static_cast<int>(std::clamp(tile.progress, 0.0, 1.0) * 1000.0));
        pb->setTextVisible(false);
        pb->setFixedHeight(4);
        overlay->addWidget(pb);
    }

    auto* t = new QLabel(card);
    t->setObjectName(QStringLiteral("CardTitle"));
    t->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    t->setText(elideTwoLines(t->font(), tile.title, thumbW));
    cl->addWidget(thumb);
    cl->addWidget(t);
    MatchTier tileTier = MatchTier::Other;
    const QVector<Matchup> inc = matchesForTile(tile, &tileTier);
    if (!inc.isEmpty()) {
        auto* incLbl = new QLabel(QStringLiteral("%1 · %2 combats inclus").arg(matchTierLabel(tileTier)).arg(inc.size()), card);
        incLbl->setObjectName(QStringLiteral("TileIncludedLabel"));
        incLbl->setProperty("tier", QLatin1String(tierPropertyValue(tileTier)));
        QStringList tip;
        tip.reserve(inc.size());
        for (const auto& mu : inc) tip << QStringLiteral("• ") + mu.title;
        card->setToolTip(QStringLiteral("%1\n\n%2 :\n%3").arg(tile.title, matchTierAccess(tileTier), tip.join(QLatin1Char('\n'))));
        cl->addWidget(incLbl);
    } else {
        card->setToolTip(tile.title);
    }
    const QString sub = cleanDateSubtitle(tile.subtitle);
    if (!sub.isEmpty()) {
        auto* s = new QLabel(sub, card);
        s->setObjectName(QStringLiteral("MutedLabelSm"));
        s->setWordWrap(true);
        s->setMaximumHeight(34);
        cl->addWidget(s);
    }
    cl->addStretch(1);
    return card;
}

QWidget* PortalCatalogWidget::buildLoginBanner(QWidget* parent) {
    auto* banner = new QFrame(parent);
    banner->setObjectName(QStringLiteral("LoginBanner"));
    auto* bl = new QHBoxLayout(banner);
    bl->setContentsMargins(20, 16, 20, 16);
    bl->setSpacing(16);

    auto* iconLbl = new QLabel(banner);
    iconLbl->setObjectName(QStringLiteral("LoginBannerIcon"));
    iconLbl->setFixedSize(42, 42);
    iconLbl->setAlignment(Qt::AlignCenter);
    iconLbl->setPixmap(renderVectorIconPixmap(UiIcon::User, Qt::white, 20));

    auto* textCol = new QVBoxLayout();
    textCol->setSpacing(2);
    auto* msg = new QLabel(QStringLiteral("CONNECTE-TOI POUR REGARDER"), banner);
    msg->setObjectName(QStringLiteral("SectionTitle"));
    auto* sub = new QLabel(QStringLiteral("Accède à tes directs PPV et à tes replays achetés sur live.evwsports.com."), banner);
    sub->setObjectName(QStringLiteral("MutedLabel"));
    sub->setWordWrap(true);
    textCol->addWidget(msg);
    textCol->addWidget(sub);

    auto* cta = new QPushButton(QStringLiteral("Se connecter"), banner);
    cta->setObjectName(QStringLiteral("PrimaryBtn"));
    cta->setCursor(Qt::PointingHandCursor);
    cta->setMinimumHeight(40);
    connect(cta, &QPushButton::clicked, this, &PortalCatalogWidget::signInRequested);

    bl->addWidget(iconLbl);
    bl->addLayout(textCol, 1);
    bl->addWidget(cta);
    return banner;
}

void PortalCatalogWidget::rebuildMatchupsRow() {
    if (!m_matchupsHost) return;
    auto* host = m_matchupsHost.data();
    auto* lay = qobject_cast<QVBoxLayout*>(host->layout());
    if (!lay) return;
    UpdatesGuard guard(m_container->updatesEnabled() ? host : nullptr);
    clearLayout(lay);

    const int availW = availableContentWidth();
    const QString evTitle = m_homeEvent.title.isEmpty() ? m_homeEventTitle : m_homeEvent.title;

    if (m_homeEvent.matchups.isEmpty()) {
        if (!m_homeEventLoaded) {
            // Lightweight skeleton strip while the official card loads
            auto* row = new CarouselRow(QStringLiteral("Carte des combats"), QString(), host);
            const int posterW = std::clamp(availW / 7, 150, 196);
            for (int i = 0; i < 6; ++i) {
                auto* sk = createSkeletonCard(row->contentParent(), static_cast<int>(posterW * 1.26), 1);
                sk->setFixedWidth(posterW + 16);
                row->addCard(sk);
            }
            row->finalize();
            lay->addWidget(row);
            return;
        }
        auto* row = new CarouselRow(QStringLiteral("Carte des combats"), QString(), host);
        row->addSeeAll(QStringLiteral("Tout voir"), [this]() { emit openEventsRequested(m_homeEventId, m_homeEventSlug); });
        row->finalize();
        auto* lbl = new QLabel(QStringLiteral("Les affiches de combats ne sont pas encore disponibles."), host);
        lbl->setObjectName(QStringLiteral("MutedLabel"));
        lbl->setContentsMargins(20, 4, 20, 10);
        lay->addWidget(row);
        lay->addWidget(lbl);
        return;
    }

    if (m_repo) {
        if (m_repo->cachedRankings().isEmpty()) m_repo->fetchRankings(false);
        if (m_repo->cachedResults(QStringLiteral("EVW")).isEmpty()) m_repo->fetchResults(QStringLiteral("EVW"), false);
        if (m_repo->cachedResults(QStringLiteral("KOTT")).isEmpty()) m_repo->fetchResults(QStringLiteral("KOTT"), false);
        if (m_repo->cachedAthleteMedia().isEmpty()) m_repo->fetchAthleteMedia(false);
    }

    const qsizetype n = m_homeEvent.matchups.size();
    auto* row = new CarouselRow(QStringLiteral("Carte des combats"),
                                QStringLiteral("%1 %2").arg(n).arg(n > 1 ? QStringLiteral("combats") : QStringLiteral("combat")),
                                host);
    row->addSeeAll(QStringLiteral("Tout voir"), [this]() { emit openEventsRequested(m_homeEventId, m_homeEventSlug); });

    if (!evTitle.isEmpty() || !m_homeEvent.dateLine.isEmpty()) {
        auto* metaW = new QWidget(row);
        auto* meta = new QHBoxLayout(metaW);
        meta->setContentsMargins(20, 0, 0, 0);
        meta->setSpacing(8);
        auto* evLbl = new QLabel(evTitle, metaW);
        evLbl->setObjectName(QStringLiteral("BodyTextBold"));
        meta->addWidget(evLbl);
        const QString date = cleanDateSubtitle(m_homeEvent.dateLine);
        if (!date.isEmpty()) {
            auto* d = new QLabel(QStringLiteral("·  %1").arg(date), metaW);
            d->setObjectName(QStringLiteral("GoldLabelMd"));
            meta->addWidget(d);
        }
        meta->addStretch(1);
        row->setSubHeader(metaW);
    }
    lay->addWidget(row);

    const int posterW = std::clamp(availW / 7, 150, 196);
    const QSize posterSize(posterW, static_cast<int>(std::lround(posterW * 1.26)));
    QHash<int, int> tierCounts;
    for (const auto& mu : m_homeEvent.matchups) tierCounts[static_cast<int>(matchTierFromText(mu.section))]++;
    const bool tiered = tierCounts.size() > 1 || !tierCounts.contains(static_cast<int>(MatchTier::Other));
    int lastTier = -1;
    const MatchCrossRefContext ctx = m_repo ? m_repo->matchCrossRefContext() : MatchCrossRefContext{};
    const QString evDate = cleanDateSubtitle(m_homeEvent.dateLine);
    for (int matchupIdx = 0; matchupIdx < m_homeEvent.matchups.size(); ++matchupIdx) {
        const auto& mu = m_homeEvent.matchups[matchupIdx];
        const MatchTier tier = matchTierFromText(mu.section);
        if (tiered && static_cast<int>(tier) != lastTier) {
            lastTier = static_cast<int>(tier);
            // Separator card announcing the tier and how to watch it
            const QLatin1String tierProp(tierPropertyValue(tier));
            auto* sep = new QFrame(row->contentParent());
            sep->setObjectName(QStringLiteral("TierSep"));
            sep->setProperty("tier", tierProp);
            sep->setFixedSize(150, posterSize.height() + 16);
            auto* sv = new QVBoxLayout(sep);
            sv->setContentsMargins(14, 16, 14, 14);
            sv->setSpacing(6);
            auto* tl = new QLabel(matchTierLabel(tier).toUpper(), sep);
            tl->setObjectName(QStringLiteral("TierSepTitle"));
            tl->setWordWrap(true);
            const int tierCount = tierCounts.value(static_cast<int>(tier));
            auto* nl = new QLabel(QStringLiteral("%1 %2").arg(tierCount).arg(tierCount > 1 ? QStringLiteral("combats") : QStringLiteral("combat")), sep);
            nl->setObjectName(QStringLiteral("TierSepCount"));
            nl->setProperty("tier", tierProp);
            auto* al = new QLabel(matchTierAccess(tier), sep);
            al->setObjectName(QStringLiteral("TierSepAccess"));
            al->setWordWrap(true);
            sv->addWidget(tl);
            sv->addWidget(nl);
            sv->addStretch(1);
            sv->addWidget(al);
            row->addCard(sep);
        }
        auto* card = new ClickableCard(row->contentParent());
        card->setObjectName(QStringLiteral("TileCard"));
        card->setFixedWidth(posterW + 16);
        card->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
        connect(card, &QAbstractButton::clicked, this, [this, matchupIdx, evTitle, evDate]() {
            if (m_homeEvent.matchups.isEmpty()) return;
            const MatchCrossRefContext freshCtx = m_repo ? m_repo->matchCrossRefContext() : MatchCrossRefContext{};
            QVector<ResolvedMatchMetadata> allResolved;
            allResolved.reserve(m_homeEvent.matchups.size());
            for (const auto& item : m_homeEvent.matchups) {
                allResolved.append(resolveMatchMetadata(item, evTitle, evDate, freshCtx));
            }
            const int safeIdx = std::clamp(matchupIdx, 0, static_cast<int>(allResolved.size()) - 1);
            MatchDetailModal::open(this, m_repo, allResolved, safeIdx, true);
        });
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(8, 8, 8, 10);
        cl->setSpacing(8);
        auto* poster = new QLabel(card);
        poster->setFixedSize(posterSize);
        trackImage(poster, mu.imageUrl, posterSize, kThumbRadius, 640);
        if (tiered) addTierOverlay(poster, tier);
        card->setToolTip(QStringLiteral("%1 — %2\nCliquer pour les détails").arg(mu.title, matchTierLabel(tier)));
        auto* t = new QLabel(mu.title, card);
        t->setObjectName(QStringLiteral("MatchCardNameSm"));
        t->setWordWrap(true);
        t->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
        t->setMaximumHeight(36);
        cl->addWidget(poster);
        cl->addWidget(t);
        const QString sub = resolveMatchMetadata(mu, evTitle, evDate, ctx).cardSubtitle();
        if (!sub.isEmpty()) {
            auto* subLbl = new QLabel(sub, card);
            subLbl->setWordWrap(true);
            subLbl->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
            subLbl->setStyleSheet(QStringLiteral("color: %1; font-size: 10px;").arg(pal::muted().name()));
            cl->addWidget(subLbl);
        }
        cl->addStretch(1);
        row->addCard(card);
    }
    row->finalize();
}

void PortalCatalogWidget::render() {
    const int availW = availableContentWidth();
    QString catSig = QString::number(m_catalog.loading ? 1 : 0) + QLatin1Char('|')
        + QString::number(m_catalog.authKnown ? 1 : 0) + QLatin1Char('|')
        + QString::number(m_catalog.loggedIn ? 1 : 0);
    for (const auto& sec : m_catalog.sections) {
        catSig += QLatin1Char('#') + sec.title + QLatin1Char(':') + QString::number(sec.tiles.size());
        for (const auto& t : sec.tiles) {
            catSig += QLatin1Char('|') + t.title + QLatin1Char('@') + t.duration + QLatin1Char('@') + t.thumbnailUrl;
        }
    }
    if (m_lastLayoutWidth > 0 &&
        catSig == m_lastCatalogSig &&
        m_query == m_lastRenderedQuery &&
        m_homeEventSig == m_lastRenderedHomeEventSig &&
        std::abs(availW - m_lastLayoutWidth) < 32) {
        return;
    }
    m_lastCatalogSig = catSig;
    m_lastRenderedQuery = m_query;
    m_lastRenderedHomeEventSig = m_homeEventSig;
    m_lastLayoutWidth = availW;

    UpdatesGuard guard(m_container);
    // Prune destroyed labels while keeping live pending URLs across rebuilds.
    for (auto it = m_imageTargets.begin(); it != m_imageTargets.end(); ) {
        auto& list = it.value();
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [](const ImageTarget& t) { return !t.label; }),
                   list.end());
        if (list.isEmpty()) it = m_imageTargets.erase(it);
        else ++it;
    }
    m_hero = nullptr;
    m_heroUrl.clear();
    m_matchupsHost = nullptr;
    clearLayout(m_layout, 1);
    int insertAt = 0;
    auto add = [this, &insertAt](QWidget* w) { m_layout->insertWidget(insertAt++, w); };

    // Responsive tile size: ~4.3 cards visible so the next one peeks in.
    const double visible = availW >= 1500 ? 5.3 : (availW >= 1100 ? 4.3 : (availW >= 760 ? 3.3 : 2.2));
    const int thumbW = std::clamp(static_cast<int>((availW - kRowGap * std::floor(visible)) / visible) - 16, 220, 360);

    // ── Search mode: flat responsive grid of matches ──
    if (!m_query.isEmpty()) {
        QVector<QPair<PortalTile, QString>> hits;
        qsizetype totalTiles = 0;
        for (const auto& sec : m_catalog.sections) totalTiles += sec.tiles.size();
        hits.reserve(totalTiles);
        for (const auto& sec : m_catalog.sections) {
            for (const auto& t : sec.tiles) {
                if (t.title.contains(m_query, Qt::CaseInsensitive) || t.subtitle.contains(m_query, Qt::CaseInsensitive)) {
                    hits.append({t, sec.title});
                }
            }
        }
        auto* head = new QWidget(m_container);
        auto* hl = makeSectionHeader(QStringLiteral("Résultats pour « %1 »").arg(m_query),
                                     QString::number(hits.size()), head);
        hl->addStretch(1);
        head->setLayout(hl);
        add(head);
        if (hits.isEmpty()) {
            add(createStateCard(m_container, UiIcon::Search, QStringLiteral("Aucun résultat"),
                                QStringLiteral("Aucun PPV ou replay ne correspond à « %1 ».").arg(m_query)));
        } else {
            const int cols = std::max(1, (availW + kRowGap) / (thumbW + 16 + kRowGap));
            auto* gridHost = new QWidget(m_container);
            auto* grid = new QGridLayout(gridHost);
            grid->setContentsMargins(0, 0, 0, 0);
            grid->setHorizontalSpacing(kRowGap);
            grid->setVerticalSpacing(kRowGap);
            grid->setAlignment(Qt::AlignLeft | Qt::AlignTop);
            for (int i = 0; i < hits.size(); ++i) {
                grid->addWidget(buildTileCard(gridHost, hits[i].first, hits[i].second, thumbW), i / cols, i % cols);
            }
            add(gridHost);
        }
        return;
    }

    // ── Hero spotlight (LIVE > UPCOMING > REPLAY) ──
    m_lastRenderedUpcomingSig = m_lastUpcomingSig;
    const PortalTile* featured = nullptr;
    QString featuredSection;
    int bestRank = 99;
    for (const auto& sec : m_catalog.sections) {
        for (const auto& t : sec.tiles) {
            const int rank = tilePriorityRank(classifyPortalTile(t, sec.title));
            if (rank < bestRank) {
                bestRank = rank;
                featured = &t;
                featuredSection = sec.title;
                if (bestRank == 0) break;
            }
        }
        if (bestRank == 0) break;
    }

    if (featured) {
        add(buildHero(*featured, featuredSection, availW));
    } else if (m_catalog.loading) {
        auto* sk = new motion::ShimmerSkeleton(m_container, 14.0, 2);
        sk->setMinimumHeight(std::clamp(static_cast<int>(availW * 0.36), 300, 460));
        add(sk);
    }

    if (m_upcomingEvent.isUpcoming && !m_upcomingEvent.title.isEmpty()) {
        add(buildUpcomingSpotlight(m_upcomingEvent, availW));
    }

    if (m_catalog.authKnown && !m_catalog.loggedIn) {
        add(buildLoginBanner(m_container));
    }

    // ── Fight card row (native, independent of the portal) ──
    auto* host = new QWidget(m_container);
    auto* hostLay = new QVBoxLayout(host);
    hostLay->setContentsMargins(0, 0, 0, 0);
    hostLay->setSpacing(0);
    m_matchupsHost = host;
    add(host);
    rebuildMatchupsRow();

    // ── Portal sections ──
    if (m_catalog.sections.isEmpty()) {
        if (m_catalog.loading) {
            auto* row = new CarouselRow(QStringLiteral("PPV & Replays"), QString(), m_container);
            for (int i = 0; i < 5; ++i) {
                auto* sk = new motion::ShimmerSkeleton(row->contentParent(), 12.0, 2);
                sk->setFixedSize(thumbW + 16, (thumbW * 9) / 16 + 56);
                row->addCard(sk);
            }
            row->finalize();
            add(row);
        } else {
            add(createStateCard(m_container, UiIcon::LiveTv, QStringLiteral("Catalogue indisponible"),
                                QStringLiteral("Le catalogue PPV & Replays n'a pas pu être chargé. Vérifie ta connexion."),
                                QStringLiteral("Actualiser"), [this]() { emit refreshRequested(); }));
        }
    }

    for (const auto& sec : m_catalog.sections) {
        if (sec.tiles.isEmpty()) continue;
        const qsizetype n = sec.tiles.size();
        auto* row = new CarouselRow(localizeSectionTitle(sec.title),
                                    QStringLiteral("%1").arg(n), m_container);
        for (const auto& t : sec.tiles) {
            row->addCard(buildTileCard(row->contentParent(), t, sec.title, thumbW));
        }
        row->finalize();
        add(row);
    }
}

} // namespace evw
