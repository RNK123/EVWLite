#include "ui/EventNativeWidget.h"
#include "data/EvwRepository.h"
#include "data/MatchMetadata.h"
#include "ui/MatchDetailModal.h"
#include "ui/ImageUtils.h"
#include "ui/Motion.h"
#include "ui/Palette.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QAbstractButton>
#include <QBoxLayout>
#include <QEvent>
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

namespace evw {

namespace {
constexpr int kMaxCardWidth = 960;
constexpr int kWideThreshold = 760;
constexpr int kPosterRadius = 10;
constexpr int kDescCollapseChars = 240;

QSize quantizePixmapSize(const QSize& sz) {
    if (sz.isEmpty()) return sz;
    auto q = [](int v) { return ((v + 15) / 16) * 16; };
    return QSize(q(sz.width()), q(sz.height()));
}

bool isLiveTile(const PortalTile& tile) {
    const QString hay = (tile.title + QLatin1Char(' ') + tile.subtitle).toLower();
    if (hay.contains(QLatin1String("en direct")) ||
        hay.contains(QLatin1String("live now")) ||
        hay.contains(QLatin1String("watch live")) ||
        hay.contains(QLatin1String("on air"))) {
        return true;
    }
    return tile.duration.isEmpty() &&
           !hay.contains(QLatin1String("upcoming")) &&
           !hay.contains(QLatin1String("à venir")) &&
           !hay.contains(QLatin1String("bientôt"));
}

QString truncatedDescription(const QString& full) {
    const qsizetype nlPos = full.indexOf(QLatin1Char('\n'));
    qsizetype cut = std::min<qsizetype>(full.size(), kDescCollapseChars);
    if (nlPos > 80 && nlPos < cut) {
        const qsizetype nl2 = full.indexOf(QLatin1Char('\n'), nlPos + 1);
        if (nl2 > 0 && nl2 < cut) cut = nl2;
    }
    if (cut < full.size()) {
        const qsizetype sp = full.lastIndexOf(QLatin1Char(' '), cut);
        if (sp > cut - 40) cut = sp;
        return full.left(cut).trimmed() + QStringLiteral("…");
    }
    return full;
}
} // namespace

EventNativeWidget::EventNativeWidget(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    setObjectName(QStringLiteral("EventRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Top Bar ──
    auto* topBar = new QWidget(this);
    topBar->setObjectName(QStringLiteral("StageTopBar"));
    topBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* tb = new QHBoxLayout(topBar);
    tb->setContentsMargins(24, 12, 24, 12);
    tb->setSpacing(14);

    auto* backBtn = new QPushButton(QStringLiteral("Accueil"), topBar);
    backBtn->setObjectName(QStringLiteral("BackBtn"));
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setIcon(makeVectorIcon(UiIcon::ChevronLeft, QColor(0xF5, 0xF7, 0xFA), 14));
    backBtn->setIconSize(QSize(14, 14));
    backBtn->setFixedHeight(34);

    m_topTitle = new QLabel(QStringLiteral("Événement"), topBar);
    m_topTitle->setObjectName(QStringLiteral("StageTopTitleItalic"));

    tb->addWidget(backBtn);
    tb->addWidget(m_topTitle, 1);
    root->addWidget(topBar);

    // ── Fluid Centered Scroll Area (max 960px card) ──
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->installEventFilter(this);
    installSmoothScroll(m_scroll);

    auto* centerWrap = new QWidget(m_scroll);
    centerWrap->setObjectName(QStringLiteral("ScrollContent"));
    auto* outerV = new QVBoxLayout(centerWrap);
    outerV->setContentsMargins(24, 24, 24, 28);
    outerV->setSpacing(0);

    auto* centerH = new QHBoxLayout();
    centerH->setContentsMargins(0, 0, 0, 0);

    m_card = new QFrame(centerWrap);
    m_card->setObjectName(QStringLiteral("StaticCard"));
    m_card->setMaximumWidth(kMaxCardWidth);
    m_card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);

    auto* cardLay = new QVBoxLayout(m_card);
    cardLay->setContentsMargins(24, 24, 24, 24);
    cardLay->setSpacing(18);

    // Adaptive hero split (side-by-side when wide, stacked when narrow)
    m_heroSplit = new QBoxLayout(QBoxLayout::LeftToRight);
    m_heroSplit->setContentsMargins(0, 0, 0, 0);
    m_heroSplit->setSpacing(22);

    m_poster = new QLabel(m_card);
    m_poster->setAlignment(Qt::AlignCenter);

    auto* metaWrap = new QWidget(m_card);
    metaWrap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* metaCol = new QVBoxLayout(metaWrap);
    metaCol->setContentsMargins(0, 0, 0, 0);
    metaCol->setSpacing(10);

    m_liveBadge = new motion::LivePulseBadge(metaWrap);
    m_liveBadge->setVisible(false);
    m_badge = makeCompactPill(QString(), QStringLiteral("AccentBadge"), metaWrap, 24);

    m_title = new QLabel(metaWrap);
    m_title->setObjectName(QStringLiteral("HeroTitle"));
    m_title->setWordWrap(true);
    m_title->setMinimumWidth(0);

    m_subtitle = new QLabel(metaWrap);
    m_subtitle->setObjectName(QStringLiteral("GoldLabelLg"));
    m_subtitle->setWordWrap(true);
    m_subtitle->setMinimumWidth(0);

    // Action buttons always stay visible above description
    m_actionsWidget = new QWidget(metaWrap);
    m_actionsLayout = new QVBoxLayout(m_actionsWidget);
    m_actionsLayout->setContentsMargins(0, 8, 0, 0);
    m_actionsLayout->setSpacing(10);

    metaCol->addWidget(m_liveBadge, 0, Qt::AlignLeft);
    metaCol->addWidget(m_badge, 0, Qt::AlignLeft);
    metaCol->addWidget(m_title);
    metaCol->addWidget(m_subtitle);
    metaCol->addWidget(m_actionsWidget);
    metaCol->addStretch(1);

    m_heroSplit->addWidget(m_poster, 0, Qt::AlignTop | Qt::AlignLeft);
    m_heroSplit->addWidget(metaWrap, 1);
    cardLay->addLayout(m_heroSplit);

    // Collapsible description section (with native Lire plus / Lire moins toggle)
    m_descDivider = new QFrame(m_card);
    m_descDivider->setObjectName(QStringLiteral("Divider"));
    m_descDivider->setVisible(false);

    m_descHeader = new QLabel(QStringLiteral("À PROPOS DE L'ÉVÉNEMENT"), m_card);
    m_descHeader->setObjectName(QStringLiteral("Kicker"));
    m_descHeader->setVisible(false);

    m_desc = new QLabel(m_card);
    m_desc->setObjectName(QStringLiteral("BodyText"));
    m_desc->setWordWrap(true);
    m_desc->setMinimumWidth(0);
    m_desc->setVisible(false);

    m_descToggleBtn = new QPushButton(QStringLiteral("Lire plus"), m_card);
    m_descToggleBtn->setObjectName(QStringLiteral("GhostLinkBtn"));
    m_descToggleBtn->setCursor(Qt::PointingHandCursor);
    m_descToggleBtn->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_descToggleBtn->setVisible(false);
    connect(m_descToggleBtn, &QPushButton::clicked, this, [this]() {
        m_descExpanded = !m_descExpanded;
        updateDescriptionDisplay();
    });

    m_includedBox = new QWidget(m_card);
    m_includedLayout = new QVBoxLayout(m_includedBox);
    m_includedLayout->setContentsMargins(0, 4, 0, 0);
    m_includedLayout->setSpacing(10);
    m_includedBox->setVisible(false);
    cardLay->addWidget(m_includedBox);

    cardLay->addWidget(m_descDivider);
    cardLay->addWidget(m_descHeader);
    cardLay->addWidget(m_desc);
    cardLay->addWidget(m_descToggleBtn, 0, Qt::AlignLeft);

    centerH->addStretch(1);
    centerH->addWidget(m_card, 100);
    centerH->addStretch(1);
    outerV->addLayout(centerH);
    outerV->addStretch(1);

    m_scroll->setWidget(centerWrap);
    root->addWidget(m_scroll, 1);

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(32);
    connect(m_resizeTimer, &QTimer::timeout, this, &EventNativeWidget::updateResponsiveLayout);

    connect(backBtn, &QPushButton::clicked, this, &EventNativeWidget::backRequested);
    updateResponsiveLayout();
}

void EventNativeWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (m_resizeTimer) m_resizeTimer->start();
}

bool EventNativeWidget::eventFilter(QObject* watched, QEvent* event) {
    if (m_scroll && watched == m_scroll->viewport() && event->type() == QEvent::Resize) {
        if (m_resizeTimer) m_resizeTimer->start();
    }
    return QWidget::eventFilter(watched, event);
}

void EventNativeWidget::updateResponsiveLayout() {
    // Never trust a stale larger viewport width while the widget is shrinking
    int hostW = width();
    if (m_scroll && m_scroll->viewport()) {
        const int vpW = m_scroll->viewport()->width();
        if (vpW > 100 && (hostW <= 100 || vpW < hostW)) hostW = vpW;
    }
    if (hostW == m_lastLayoutHostW) return;
    m_lastLayoutHostW = hostW;
    const int availW = std::max(300, hostW - 60);
    const int cardW = std::min(kMaxCardWidth, availW);
    m_card->setMinimumWidth(0);
    m_card->setMaximumWidth(cardW);

    const bool wide = (cardW >= kWideThreshold);
    if (m_isWide != wide) {
        m_isWide = wide;
        m_heroSplit->setDirection(wide ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        m_heroSplit->setAlignment(m_poster, wide ? (Qt::AlignTop | Qt::AlignLeft) : (Qt::AlignTop | Qt::AlignHCenter));
        if (!m_includedMatches.isEmpty()) {
            setIncludedMatches(m_includedTier, m_includedMatches);
        }
    }

    const int innerW = std::max(240, cardW - 44);
    const int posterW = wide
        ? std::clamp(static_cast<int>(innerW * 0.50), 300, 480)
        : std::clamp(innerW, 240, 720);
    const int posterH = std::max(135, (posterW * 9) / 16);
    const QSize targetSize(posterW, posterH);
    if (m_poster->size() != targetSize) {
        m_poster->setFixedSize(targetSize);
        applyPosterPixmap();
    }
    m_card->updateGeometry();
}

void EventNativeWidget::applyPosterPixmap() {
    const QSize sz = m_poster->size();
    if (sz.isEmpty()) return;

    const QSize qSz = quantizePixmapSize(sz);
    const QPixmap px = (m_repo && !m_currentImageUrl.isEmpty())
        ? m_repo->cachedRoundedPixmap(m_currentImageUrl, qSz, kPosterRadius)
        : QPixmap();
    if (!px.isNull()) {
        m_poster->setPixmap(px);
    } else {
        m_poster->setPixmap(createEvwPlaceholderPixmap(sz, kPosterRadius));
    }
}

void EventNativeWidget::updateDescriptionDisplay() {
    const bool hasDesc = !m_fullDescription.isEmpty();
    m_descDivider->setVisible(hasDesc);
    m_descHeader->setVisible(hasDesc);
    m_desc->setVisible(hasDesc);
    if (!hasDesc) {
        m_descToggleBtn->setVisible(false);
        return;
    }

    const bool canCollapse = (m_fullDescription.size() > kDescCollapseChars) ||
                             (m_fullDescription.count(QLatin1Char('\n')) >= 4);
    m_descToggleBtn->setVisible(canCollapse);
    if (canCollapse && !m_descExpanded) {
        m_desc->setText(truncatedDescription(m_fullDescription));
        m_descToggleBtn->setText(QStringLiteral("Lire plus"));
    } else {
        m_desc->setText(m_fullDescription);
        m_descToggleBtn->setText(QStringLiteral("Lire moins"));
    }
}

void EventNativeWidget::setState(const PortalTile& tile, const PortalDialogState& dialog, bool loggedIn) {
    const QString title = dialog.title.isEmpty() ? tile.title : dialog.title;
    const QString imgUrl = tile.thumbnailUrl.isEmpty() ? dialog.imageUrl : tile.thumbnailUrl;
    const QString tileKey = tile.title + QLatin1Char('|') + tile.thumbnailUrl;
    if (tileKey != m_currentTileKey) {
        m_currentTileKey = tileKey;
        m_descExpanded = false;
    }

    const QString cleanSub = cleanDateSubtitle(tile.subtitle);

    m_topTitle->setText(title.isEmpty() ? QStringLiteral("Événement") : title);
    const bool isLive = isLiveTile(tile);
    const bool isReplay = !isLive && !tile.duration.isEmpty();
    if (m_liveBadge) m_liveBadge->setVisible(isLive);
    if (m_badge) {
        m_badge->setVisible(!isLive);
        if (!isLive) {
            const QString badgeObj = isReplay ? QStringLiteral("GoldBadge") : QStringLiteral("AccentBadge");
            m_badge->setText(isReplay
                ? QStringLiteral("REPLAY · %1").arg(tile.duration)
                : QStringLiteral("PROCHAIN ÉVÉNEMENT"));
            if (badgeObj != m_lastBadgeKey) {
                m_lastBadgeKey = badgeObj;
                m_badge->setObjectName(badgeObj);
                repolishWidget(m_badge);
            }
        }
    }

    m_title->setText(title);
    m_subtitle->setText(cleanSub);
    m_subtitle->setVisible(!cleanSub.isEmpty());

    m_fullDescription = dialog.description.trimmed();
    updateDescriptionDisplay();

    m_currentImageUrl = imgUrl;
    m_imageTargets.clear();
    m_lastLayoutHostW = -1;
    updateResponsiveLayout();
    applyPosterPixmap();
    if (m_repo && !imgUrl.isEmpty() && m_repo->cachedPixmap(imgUrl).isNull()) {
        m_imageTargets[imgUrl].append(m_poster);
        m_repo->requestImage(imgUrl, 960);
    }

    clearLayout(m_actionsLayout);

    if (!dialog.open) {
        auto* panel = new QFrame(m_actionsWidget);
        panel->setObjectName(QStringLiteral("LaunchPanel"));
        auto* pl = new QVBoxLayout(panel);
        pl->setContentsMargins(16, 14, 16, 14);
        pl->setSpacing(8);

        auto* heading = new QLabel(QStringLiteral("Lancement du lecteur natif…"), panel);
        heading->setObjectName(QStringLiteral("LaunchHeading"));
        auto* sub = new QLabel(QStringLiteral("Vérification de l'accès et préparation du flux vidéo."), panel);
        sub->setObjectName(QStringLiteral("MutedLabelSm"));
        sub->setWordWrap(true);

        auto* bar = new QProgressBar(panel);
        bar->setObjectName(QStringLiteral("LaunchProgress"));
        bar->setRange(0, 0);
        bar->setTextVisible(false);
        bar->setFixedHeight(6);

        pl->addWidget(heading);
        pl->addWidget(sub);
        pl->addWidget(bar);
        m_actionsLayout->addWidget(panel);
        return;
    }

    if (dialog.actions.isEmpty()) {
        auto* soonPanel = new QFrame(m_actionsWidget);
        soonPanel->setObjectName(QStringLiteral("MatchRow"));
        auto* sl = new QVBoxLayout(soonPanel);
        sl->setContentsMargins(14, 12, 14, 12);
        auto* soonLbl = new QLabel(QStringLiteral("Cet événement n'a pas encore commencé."), soonPanel);
        soonLbl->setObjectName(QStringLiteral("MutedLabelMd"));
        soonLbl->setWordWrap(true);
        sl->addWidget(soonLbl);
        m_actionsLayout->addWidget(soonPanel);
    }

    for (const auto& act : dialog.actions) {
        const QString btnLabel = localizePortalActionLabel(act.label, act.kind);
        auto* btn = new QPushButton(btnLabel, m_actionsWidget);
        if (act.kind == QLatin1String("buy")) {
            btn->setObjectName(QStringLiteral("GoldBtn"));
            btn->setIcon(makeVectorIcon(UiIcon::ExternalArrow, QColor(0x06, 0x08, 0x0C), 15));
        } else if (act.kind == QLatin1String("watch")) {
            btn->setObjectName(QStringLiteral("PrimaryBtn"));
            btn->setIcon(makeVectorIcon(UiIcon::Play, QColor(0xFF, 0xFF, 0xFF), 15));
        } else if (act.kind == QLatin1String("signin")) {
            btn->setObjectName(QStringLiteral("PrimaryBtn"));
            btn->setIcon(makeVectorIcon(UiIcon::User, QColor(0xFF, 0xFF, 0xFF), 15));
        } else {
            btn->setObjectName(QStringLiteral("SecondaryBtn"));
        }
        btn->setIconSize(QSize(15, 15));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setMinimumHeight(44);
        connect(btn, &QPushButton::clicked, this, [this, act]() { emit actionTriggered(act); });
        m_actionsLayout->addWidget(btn);
    }

    if (!loggedIn) {
        auto* loginBtn = new QPushButton(QStringLiteral("Se connecter à mon compte EVW"), m_actionsWidget);
        loginBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        loginBtn->setIcon(makeVectorIcon(UiIcon::User, QColor(0xF5, 0xF7, 0xFA), 15));
        loginBtn->setIconSize(QSize(15, 15));
        loginBtn->setCursor(Qt::PointingHandCursor);
        loginBtn->setMinimumHeight(38);
        connect(loginBtn, &QPushButton::clicked, this, &EventNativeWidget::signInRequested);
        m_actionsLayout->addWidget(loginBtn);
    }
}

void EventNativeWidget::setIncludedMatches(MatchTier tier, const QVector<Matchup>& matches) {
    m_includedTier = tier;
    m_includedMatches = matches;
    m_includedTargets.clear();
    m_includedBox->setUpdatesEnabled(false);
    if (m_includedLayout) {
        clearLayout(m_includedLayout);
    }
    m_includedBox->setVisible(!matches.isEmpty());
    if (matches.isEmpty()) {
        m_includedBox->setUpdatesEnabled(true);
        return;
    }

    if (!matches.isEmpty() && m_repo) {
        if (m_repo->cachedRankings().isEmpty()) m_repo->fetchRankings(false);
        if (m_repo->cachedResults(QStringLiteral("EVW")).isEmpty()) m_repo->fetchResults(QStringLiteral("EVW"), false);
        if (m_repo->cachedResults(QStringLiteral("KOTT")).isEmpty()) m_repo->fetchResults(QStringLiteral("KOTT"), false);
        if (m_repo->cachedAthleteMedia().isEmpty()) m_repo->fetchAthleteMedia(false);
    }

    const QString eventTitle = m_title ? m_title->text() : QString();
    const QString eventDate = m_subtitle ? m_subtitle->text() : QString();
    const MatchCrossRefContext ctx = m_repo ? m_repo->matchCrossRefContext() : MatchCrossRefContext{};

    auto* v = m_includedLayout;
    auto* div = new QFrame(m_includedBox);
    div->setObjectName(QStringLiteral("Divider"));
    v->addWidget(div);
    auto* head = new QLabel(QStringLiteral("COMBATS INCLUS"), m_includedBox);
    head->setObjectName(QStringLiteral("Kicker"));
    v->addWidget(head);
    v->addWidget(makeTierHeader(tier, static_cast<int>(matches.size()), m_includedBox));

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(10);
    const int cols = m_isWide ? 2 : 1;
    const QSize thumb(44, 55);
    for (int i = 0; i < matches.size(); ++i) {
        const auto& mu = matches[i];
        auto* rowW = new ClickableCard(m_includedBox);
        rowW->setObjectName(QStringLiteral("MatchRow"));
        rowW->setCursor(Qt::PointingHandCursor);
        rowW->setToolTip(QStringLiteral("%1\nCliquer pour les détails").arg(mu.title));
        connect(rowW, &QAbstractButton::clicked, this, [this, i]() {
            const MatchCrossRefContext freshCtx = m_repo ? m_repo->matchCrossRefContext() : MatchCrossRefContext{};
            const QString eventTitle = m_title ? m_title->text() : QString();
            const QString eventDate = m_subtitle ? m_subtitle->text() : QString();
            QVector<ResolvedMatchMetadata> allResolved;
            allResolved.reserve(m_includedMatches.size());
            for (const auto& item : m_includedMatches) {
                allResolved.append(resolveMatchMetadata(item, eventTitle, eventDate, freshCtx));
            }
            MatchDetailModal::open(this, m_repo, allResolved, i, true);
        });
        auto* h = new QHBoxLayout(rowW);
        h->setContentsMargins(8, 8, 12, 8);
        h->setSpacing(12);
        auto* img = new QLabel(rowW);
        img->setFixedSize(thumb);
        const QPixmap px = (m_repo && !mu.imageUrl.isEmpty())
            ? m_repo->cachedRoundedPixmap(mu.imageUrl, thumb, 6)
            : QPixmap();
        if (!px.isNull()) {
            img->setPixmap(px);
        } else {
            img->setPixmap(createEvwPlaceholderPixmap(thumb, 6, QStringLiteral("VS")));
            if (m_repo && !mu.imageUrl.isEmpty()) {
                m_includedTargets[mu.imageUrl].append(img);
                m_repo->requestImage(mu.imageUrl, 320);
            }
        }
        auto* name = new QLabel(mu.title, rowW);
        name->setObjectName(QStringLiteral("MatchCardName"));
        name->setWordWrap(true);
        auto* textCol = new QVBoxLayout();
        textCol->setContentsMargins(0, 0, 0, 0);
        textCol->setSpacing(2);
        textCol->addWidget(name);
        const ResolvedMatchMetadata resolved = resolveMatchMetadata(mu, eventTitle, eventDate, ctx);
        if (!resolved.cardSubtitle().isEmpty()) {
            auto* subLbl = new QLabel(resolved.cardSubtitle(), rowW);
            subLbl->setWordWrap(true);
            subLbl->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(pal::muted().name()));
            textCol->addWidget(subLbl);
        }
        h->addWidget(img);
        h->addLayout(textCol, 1);
        grid->addWidget(rowW, i / cols, i % cols);
    }
    v->addLayout(grid);
    m_includedBox->setUpdatesEnabled(true);
}

void EventNativeWidget::updateImage(const QString& url, const QPixmap& px) {
    if (m_includedTargets.contains(url)) {
        const QPixmap base = (!px.isNull()) ? px : (m_repo ? m_repo->cachedPixmap(url) : QPixmap());
        const auto targets = m_includedTargets.take(url);
        if (!base.isNull()) {
            for (const auto& lbl : targets) {
                if (!lbl) continue;
                const QSize qSz = quantizePixmapSize(lbl->size());
                const QPixmap rounded = m_repo
                    ? m_repo->cachedRoundedPixmap(url, qSz, 6)
                    : roundedRectPixmap(base, qSz, 6);
                lbl->setPixmap(rounded.isNull() ? roundedRectPixmap(base, qSz, 6) : rounded);
            }
        }
    }
    if (!m_imageTargets.contains(url)) return;
    const QPixmap base = (!px.isNull()) ? px : (m_repo ? m_repo->cachedPixmap(url) : QPixmap());
    const auto targets = m_imageTargets.take(url);
    if (base.isNull()) return;
    for (const auto& lbl : targets) {
        if (!lbl) continue;
        const QSize qSz = quantizePixmapSize(lbl->size());
        const QPixmap rounded = m_repo
            ? m_repo->cachedRoundedPixmap(url, qSz, kPosterRadius)
            : roundedRectPixmap(base, qSz, kPosterRadius);
        lbl->setPixmap(rounded.isNull() ? roundedRectPixmap(base, qSz, kPosterRadius) : rounded);
    }
}

} // namespace evw
