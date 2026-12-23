#include "ui/PortalCatalogWidget.h"
#include "data/EvwRepository.h"
#include "ui/ImageUtils.h"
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

bool isUpcomingSection(const QString& sectionTitle) {
    const QString s = sectionTitle.toLower();
    return s.contains(QLatin1String("upcoming")) || s.contains(QLatin1String("venir")) ||
           s.contains(QLatin1String("schedule")) || s.contains(QLatin1String("soon"));
}

QString localizeSectionTitle(const QString& raw) {
    const QString low = raw.trimmed().toLower();
    if (low.contains(QLatin1String("upcoming"))) return QStringLiteral("À venir");
    if (low.contains(QLatin1String("live"))) return QStringLiteral("En direct");
    if (low.contains(QLatin1String("continue"))) return QStringLiteral("Reprendre");
    if (low.contains(QLatin1String("replay")) || low.contains(QLatin1String("past"))) return QStringLiteral("Replays");
    if (low.contains(QLatin1String("pay per view")) || low == QLatin1String("ppv")) return QStringLiteral("PPV");
    return raw;
}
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
            const int id = events.first().id;
            m_homeEventTitle = events.first().title;
            if (id != m_homeEventId) {
                m_homeEventId = id;
                m_repo->fetchEventDetail(id);
            }
        });
        connect(m_repo, &EvwRepository::eventDetailReady, this, [this](const EventDetail& d, bool) {
            if (d.id != m_homeEventId) return;
            QString sig = QString::number(d.id) + d.title + d.dateLine;
            for (const auto& mu : d.matchups) sig += mu.title + QLatin1Char('|') + mu.section;
            m_homeEvent = d;
            if (sig != m_homeEventSig) {
                m_homeEventSig = sig;
                render(); // hero + tiles show which fights each pass includes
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
    const QPixmap px = (m_repo && !url.isEmpty()) ? m_repo->cachedRoundedPixmap(url, size, radius) : QPixmap();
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
        const QPixmap rounded = m_repo
            ? m_repo->cachedRoundedPixmap(url, t.label->size(), t.radius)
            : roundedRectPixmap(base, t.label->size(), t.radius);
        t.label->setPixmap(rounded.isNull() ? roundedRectPixmap(base, t.label->size(), t.radius) : rounded);
    }
}

QWidget* PortalCatalogWidget::buildHero(const PortalTile& tile, const QString& sectionTitle, int availW) {
    auto* hero = new HeroBanner(m_container);
    const int heroH = std::clamp(static_cast<int>(availW * 0.36), 300, 460);
    hero->setFixedHeight(heroH);
    hero->setCursor(Qt::PointingHandCursor);
    hero->onClick = [this, tile]() { emit tileSelected(tile); };

    m_hero = hero;
    m_heroUrl = tile.thumbnailUrl;
    const QPixmap px = (m_repo && !tile.thumbnailUrl.isEmpty()) ? m_repo->cachedPixmap(tile.thumbnailUrl) : QPixmap();
    if (!px.isNull()) {
        hero->setPixmap(px);
    } else if (m_repo && !tile.thumbnailUrl.isEmpty()) {
        m_repo->requestImage(tile.thumbnailUrl, 1600);
    }

    const bool isReplay = !tile.duration.isEmpty();
    const bool upcoming = !isReplay && isUpcomingSection(sectionTitle);

    auto* v = new QVBoxLayout(hero);
    v->setContentsMargins(40, 34, 40, 38);
    v->setSpacing(10);

    auto* kickRow = new QHBoxLayout();
    kickRow->setSpacing(10);
    auto* kicker = new QLabel(QStringLiteral("À LA UNE"), hero);
    kicker->setObjectName(QStringLiteral("Kicker"));
    kickRow->addWidget(kicker, 0, Qt::AlignVCenter);
    QLabel* status = nullptr;
    if (isReplay) {
        status = makeCompactPill(QStringLiteral("REPLAY · %1").arg(tile.duration), QStringLiteral("GoldBadge"), hero, 22);
    } else if (upcoming) {
        status = makeCompactPill(QStringLiteral("À VENIR"), QStringLiteral("UpcomingOverlayBadge"), hero, 22);
    } else {
        status = makeCompactPill(QStringLiteral("● EN DIRECT"), QStringLiteral("LiveOverlayBadge"), hero, 22);
    }
    kickRow->addWidget(status, 0, Qt::AlignVCenter);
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
    connect(card, &QPushButton::clicked, this, &PortalCatalogWidget::openEventsRequested);

    btnRow->addWidget(play);
    btnRow->addWidget(card);
    btnRow->addStretch(1);
    v->addLayout(btnRow);
    return hero;
}

QWidget* PortalCatalogWidget::buildTileCard(QWidget* parent, const PortalTile& tile, const QString& sectionTitle, int thumbW) {
    auto* card = new ClickableCard(parent);
    card->setObjectName(QStringLiteral("TileCard"));
    card->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    card->setFixedWidth(thumbW + 16);
    card->setToolTip(tile.title);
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
    const bool live = tile.duration.isEmpty();
    const bool upcoming = live && isUpcomingSection(sectionTitle);
    auto* topRow = new QHBoxLayout();
    if (live) {
        topRow->addWidget(makeCompactPill(upcoming ? QStringLiteral("À VENIR") : QStringLiteral("● EN DIRECT"),
                                          upcoming ? QStringLiteral("UpcomingOverlayBadge") : QStringLiteral("LiveOverlayBadge"),
                                          thumb, 20), 0, Qt::AlignVCenter);
    }
    topRow->addStretch(1);
    overlay->addLayout(topRow);
    overlay->addStretch(1);
    if (!tile.duration.isEmpty()) {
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

    auto* t = new QLabel(tile.title, card);
    t->setObjectName(QStringLiteral("CardTitle"));
    t->setWordWrap(true);
    t->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    t->setMaximumHeight(40);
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

    const qsizetype n = m_homeEvent.matchups.size();
    auto* row = new CarouselRow(QStringLiteral("Carte des combats"),
                                QStringLiteral("%1 %2").arg(n).arg(n > 1 ? QStringLiteral("combats") : QStringLiteral("combat")),
                                host);
    row->addSeeAll(QStringLiteral("Tout voir"), [this]() { emit openEventsRequested(); });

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
    for (const auto& mu : m_homeEvent.matchups) {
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
        connect(card, &QAbstractButton::clicked, this, &PortalCatalogWidget::openEventsRequested);
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(8, 8, 8, 10);
        cl->setSpacing(8);
        auto* poster = new QLabel(card);
        poster->setFixedSize(posterSize);
        trackImage(poster, mu.imageUrl, posterSize, kThumbRadius, 640);
        if (tiered) addTierOverlay(poster, tier);
        card->setToolTip(QStringLiteral("%1 — %2").arg(mu.title, matchTierLabel(tier)));
        auto* t = new QLabel(mu.title, card);
        t->setObjectName(QStringLiteral("MatchCardNameSm"));
        t->setWordWrap(true);
        t->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
        t->setMaximumHeight(36);
        cl->addWidget(poster);
        cl->addWidget(t);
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

    // ── Hero spotlight ──
    const PortalTile* featured = nullptr;
    QString featuredSection;
    for (const auto& sec : m_catalog.sections) {
        for (const auto& t : sec.tiles) {
            if (t.duration.isEmpty()) {
                featured = &t;
                featuredSection = sec.title;
                break;
            }
        }
        if (featured) break;
    }
    if (!featured) {
        for (const auto& sec : m_catalog.sections) {
            if (!sec.tiles.isEmpty()) {
                featured = &sec.tiles.first();
                featuredSection = sec.title;
                break;
            }
        }
    }

    if (featured) {
        add(buildHero(*featured, featuredSection, availW));
    } else if (m_catalog.loading) {
        auto* sk = new QFrame(m_container);
        sk->setObjectName(QStringLiteral("SkeletonHero"));
        sk->setFixedHeight(std::clamp(static_cast<int>(availW * 0.36), 300, 460));
        add(sk);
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
                auto* sk = createSkeletonCard(row->contentParent(), (thumbW * 9) / 16, 2);
                sk->setFixedWidth(thumbW + 16);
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
