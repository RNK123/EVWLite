#include "ui/RankingsView.h"
#include "data/EvwRepository.h"
#include "ui/ImageUtils.h"
#include "ui/Motion.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace evw {

namespace {
constexpr int kChampAvatarPx = 56;
constexpr int kRowAvatarPx = 40;

QColor rankRingColor(int rank) {
    if (rank == 1) return pal::gold();
    if (rank == 2) return pal::silver();
    if (rank == 3) return pal::bronze();
    return pal::borderStrong();
}

QString rankBadgeObjectName(int rank) {
    if (rank == 1) return QStringLiteral("RankBadgeGold");
    if (rank == 2) return QStringLiteral("RankBadgeSilver");
    if (rank == 3) return QStringLiteral("RankBadgeBronze");
    return QStringLiteral("RankBadgeDefault");
}

QLabel* makeMovementBadge(const QString& rawMovement, QWidget* parent) {
    const QString m = rawMovement.trimmed();
    auto* lbl = new QLabel(m, parent);
    lbl->setAlignment(Qt::AlignCenter);
    lbl->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    lbl->setFixedHeight(22);
    const bool isDown = m.contains(QChar(0x25BC)) || m.contains(QChar(0x2193)) || m.startsWith(QLatin1Char('-'));
    const bool isNew = m.compare(QLatin1String("NEW"), Qt::CaseInsensitive) == 0 ||
                       m.contains(QLatin1String("NEW"), Qt::CaseInsensitive);
    if (isNew) {
        lbl->setText(QStringLiteral("NEW"));
        lbl->setObjectName(QStringLiteral("MoveBadgeNew"));
    } else if (isDown) {
        lbl->setObjectName(QStringLiteral("MoveBadgeDown"));
    } else {
        lbl->setObjectName(QStringLiteral("MoveBadgeUp"));
    }
    return lbl;
}
} // namespace

RankingsView::RankingsView(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    setObjectName(QStringLiteral("RankingsRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(32, 22, 24, 18);
    root->setSpacing(16);

    // ── Header: Title + Count Pill + Refresh ──
    auto* headRow1 = new QHBoxLayout();
    headRow1->setSpacing(10);
    headRow1->addWidget(makePageHeader(QStringLiteral("CLASSEMENTS"),
                                       QStringLiteral("Le top officiel East vs West par catégorie et par bras."),
                                       this, &m_countPill), 1);

    auto* refreshBtn = new QPushButton(this);
    refreshBtn->setObjectName(QStringLiteral("IconBtn"));
    refreshBtn->setCursor(Qt::PointingHandCursor);
    refreshBtn->setFixedSize(36, 36);
    refreshBtn->setToolTip(QStringLiteral("Actualiser"));
    refreshBtn->setIcon(makeVectorIcon(UiIcon::Refresh, pal::text(), 15));
    refreshBtn->setIconSize(QSize(15, 15));
    headRow1->addWidget(refreshBtn, 0, Qt::AlignTop);
    root->addLayout(headRow1);

    // ── Header Line 2: Arm Pills + Division Combo + Search (zero crowding at 900px) ──
    auto* headRow2 = new QHBoxLayout();
    headRow2->setSpacing(8);

    m_allBtn = new QPushButton(QStringLiteral("Tous"), this);
    m_rightBtn = new QPushButton(QStringLiteral("Bras Droit"), this);
    m_leftBtn = new QPushButton(QStringLiteral("Bras Gauche"), this);
    for (auto* b : {m_allBtn, m_rightBtn, m_leftBtn}) {
        b->setObjectName(QStringLiteral("PillBtn"));
        b->setCursor(Qt::PointingHandCursor);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
    m_allBtn->setProperty("active", true);

    m_divCombo = new EvwComboBox(this);
    m_divCombo->addItem(QStringLiteral("Toutes les divisions"));
    m_divCombo->setMinimumWidth(196);
    m_divCombo->setMaximumWidth(300);
    m_divCombo->setCursor(Qt::PointingHandCursor);
    m_divCombo->view()->setMinimumWidth(300);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("Rechercher un athlète…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(140);
    m_searchEdit->setMaximumWidth(260);
    m_searchEdit->addAction(makeVectorIcon(UiIcon::Search, pal::muted(), 15),
                            QLineEdit::LeadingPosition);

    headRow2->addWidget(m_allBtn, 0, Qt::AlignVCenter);
    headRow2->addWidget(m_rightBtn, 0, Qt::AlignVCenter);
    headRow2->addWidget(m_leftBtn, 0, Qt::AlignVCenter);
    headRow2->addSpacing(6);
    headRow2->addWidget(m_divCombo, 3, Qt::AlignVCenter);
    headRow2->addStretch(1);
    headRow2->addWidget(m_searchEdit, 2, Qt::AlignVCenter);
    root->addLayout(headRow2);

    // ── Scrollable Rankings List ──
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    installSmoothScroll(m_scroll);
    m_listContainer = new QWidget(m_scroll);
    m_listContainer->setObjectName(QStringLiteral("ScrollContent"));
    m_listLayout = new QVBoxLayout(m_listContainer);
    m_listLayout->setContentsMargins(0, 4, 10, 12);
    m_listLayout->setSpacing(16);
    m_listLayout->addStretch(1);
    m_scroll->setWidget(m_listContainer);
    root->addWidget(m_scroll, 1);

    connect(m_scroll->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int val) {
        if (!m_loaded) return;
        const int maxVal = m_scroll->verticalScrollBar()->maximum();
        if (maxVal > 0 && val >= maxVal - 320 && m_renderedDivsCount < m_filteredDivisions.size()) {
            appendNextBatch(4);
        }
    });

    auto setArm = [this](const QString& arm, QPushButton* activeBtn) {
        m_armFilter = arm;
        for (auto* b : {m_allBtn, m_rightBtn, m_leftBtn}) {
            b->setProperty("active", b == activeBtn);
            repolishWidget(b);
        }
        applyFilters();
    };

    auto* searchDebounce = new QTimer(this);
    searchDebounce->setSingleShot(true);
    searchDebounce->setInterval(150);
    connect(searchDebounce, &QTimer::timeout, this, &RankingsView::applyFilters);

    connect(m_allBtn, &QPushButton::clicked, this, [setArm, this]() { setArm(QStringLiteral("All"), m_allBtn); });
    connect(m_rightBtn, &QPushButton::clicked, this, [setArm, this]() { setArm(QStringLiteral("Right"), m_rightBtn); });
    connect(m_leftBtn, &QPushButton::clicked, this, [setArm, this]() { setArm(QStringLiteral("Left"), m_leftBtn); });
    connect(m_divCombo, &QComboBox::currentIndexChanged, this, &RankingsView::applyFilters);
    connect(m_searchEdit, &QLineEdit::textChanged, searchDebounce, qOverload<>(&QTimer::start));
    connect(refreshBtn, &QPushButton::clicked, this, &RankingsView::refresh);

    if (m_repo) {
        connect(m_repo, &EvwRepository::rankingsReady, this, [this](const QVector<RankingDivision>& divs, bool) {
            m_hasError = false;
            const QString prevDiv = m_divCombo->currentIndex() > 0 ? m_divCombo->currentText() : QString();
            m_divisions = divs;
            m_divCombo->blockSignals(true);
            m_divCombo->clear();
            m_divCombo->addItem(QStringLiteral("Toutes les divisions"));
            int restoreIdx = 0;
            for (int i = 0; i < divs.size(); ++i) {
                m_divCombo->addItem(divs[i].title);
                if (!prevDiv.isEmpty() && divs[i].title == prevDiv) restoreIdx = i + 1;
            }
            m_divCombo->setCurrentIndex(restoreIdx);
            m_divCombo->blockSignals(false);
            if (m_loaded) applyFilters();
        });

        connect(m_repo, &EvwRepository::imageReady, this, &RankingsView::updateImageLabels);

        connect(m_repo, &EvwRepository::errorOccurred, this, [this](const QString& ctx, const QString&) {
            if (ctx != QLatin1String("Classements") || !m_divisions.isEmpty()) return;
            m_hasError = true;
            if (!m_loaded) return;
            applyFilters();
        });
    }
}

void RankingsView::ensureLoaded() {
    if (m_repo) m_repo->fetchRankings(false);
    if (m_loaded) return;
    m_loaded = true;
    applyFilters();
}

void RankingsView::prewarmFirstPage() {
    if (m_loaded || m_divisions.isEmpty()) return;
    m_loaded = true;
    applyFilters();
}

void RankingsView::refresh() {
    m_hasError = false;
    if (m_divisions.isEmpty() && m_loaded) applyFilters();
    if (m_repo) m_repo->fetchRankings(true);
}

void RankingsView::focusSearch() {
    if (!m_searchEdit) return;
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
}

void RankingsView::resetFilters() {
    m_armFilter = QStringLiteral("All");
    for (auto* b : {m_allBtn, m_rightBtn, m_leftBtn}) {
        b->setProperty("active", b == m_allBtn);
        repolishWidget(b);
    }
    m_divCombo->blockSignals(true);
    m_divCombo->setCurrentIndex(0);
    m_divCombo->blockSignals(false);
    m_searchEdit->blockSignals(true);
    m_searchEdit->clear();
    m_searchEdit->blockSignals(false);
    applyFilters();
}

void RankingsView::applyFilters() {
    if (m_scroll && m_scroll->verticalScrollBar()) {
        m_scroll->verticalScrollBar()->setValue(0);
    }
    UpdatesGuard guard(m_listContainer);
    m_imageTargets.clear();
    m_filteredDivisions.clear();
    m_renderedDivsCount = 0;
    ++m_renderGen;
    m_loadMoreBtn = nullptr;

    clearLayout(m_listLayout, 1);

    if (m_divisions.isEmpty()) {
        m_countPill->setVisible(false);
        if (m_hasError) {
            auto* errCard = createStateCard(
                m_listContainer,
                UiIcon::ErrorCircle,
                QStringLiteral("Impossible de charger les classements"),
                QStringLiteral("Vérifie ta connexion Internet puis clique sur Réessayer."),
                QStringLiteral("Réessayer"),
                [this]() { refresh(); },
                QColor(0xFF, 0x3B, 0x4E));
            m_listLayout->insertWidget(0, errCard);
        } else {
            for (int i = 0; i < 3; ++i) {
                auto* shim = new motion::ShimmerSkeleton(m_listContainer, 14.0, 4);
                shim->setFixedHeight(220);
                m_listLayout->insertWidget(i, shim);
            }
        }
        m_listContainer->setUpdatesEnabled(true);
        return;
    }

    m_activeQuery = m_searchEdit->text().trimmed();
    const QString selectedDiv = m_divCombo->currentIndex() > 0 ? m_divCombo->currentText() : QString();
    m_filteredDivisions.reserve(m_divisions.size());

    for (const auto& div : m_divisions) {
        if (m_armFilter != QLatin1String("All") && div.arm != m_armFilter) continue;
        if (!selectedDiv.isEmpty() && div.title != selectedDiv) continue;

        bool matchesSearch = m_activeQuery.isEmpty() ||
            div.title.contains(m_activeQuery, Qt::CaseInsensitive) ||
            div.champion.name.contains(m_activeQuery, Qt::CaseInsensitive) ||
            div.champion.country.contains(m_activeQuery, Qt::CaseInsensitive);
        if (!matchesSearch) {
            for (const auto& a : div.athletes) {
                if (a.name.contains(m_activeQuery, Qt::CaseInsensitive) ||
                    a.country.contains(m_activeQuery, Qt::CaseInsensitive)) {
                    matchesSearch = true;
                    break;
                }
            }
        }
        if (matchesSearch) {
            m_filteredDivisions.append(div);
        }
    }

    const qsizetype n = m_filteredDivisions.size();
    m_countPill->setText(QStringLiteral("%1 %2").arg(n).arg(n > 1 ? QStringLiteral("divisions") : QStringLiteral("division")));
    m_countPill->setVisible(true);

    if (m_filteredDivisions.isEmpty()) {
        auto* emptyCard = createStateCard(
            m_listContainer,
            UiIcon::Search,
            QStringLiteral("Aucun classement trouvé"),
            QStringLiteral("Aucun athlète ou division ne correspond aux filtres sélectionnés."),
            QStringLiteral("Réinitialiser les filtres"),
            [this]() { resetFilters(); });
        m_listLayout->insertWidget(0, emptyCard);
        return;
    }

    m_loadMoreBtn = new QPushButton(m_listContainer);
    m_loadMoreBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    m_loadMoreBtn->setCursor(Qt::PointingHandCursor);
    m_loadMoreBtn->setMinimumHeight(40);
    m_loadMoreBtn->setVisible(false);
    connect(m_loadMoreBtn, &QPushButton::clicked, this, [this]() { appendNextBatch(4); });
    m_listLayout->insertWidget(std::max(0, m_listLayout->count() - 1), m_loadMoreBtn);

    appendNextBatch(m_activeQuery.isEmpty() ? 3 : 10);
    if (m_activeQuery.isEmpty() && m_renderedDivsCount < m_filteredDivisions.size()) {
        const int gen = m_renderGen;
        QTimer::singleShot(30, this, [this, gen]() {
            if (gen == m_renderGen) appendNextBatch(4);
        });
    }
}

void RankingsView::appendNextBatch(int count) {
    if (m_renderedDivsCount >= m_filteredDivisions.size()) return;
    UpdatesGuard guard(m_listContainer);
    QSet<QString> requestedUrls;
    const int end = std::min<int>(static_cast<int>(m_filteredDivisions.size()), m_renderedDivsCount + count);
    const int insertPos = m_loadMoreBtn ? m_listLayout->indexOf(m_loadMoreBtn) : (m_listLayout->count() - 1);

    for (int i = m_renderedDivsCount; i < end; ++i) {
        const auto& div = m_filteredDivisions[i];

        auto* card = new QFrame(m_listContainer);
        card->setObjectName(QStringLiteral("StaticCard"));
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(20, 18, 20, 14);
        cl->setSpacing(8);

        // Division header
        auto* header = new QHBoxLayout();
        header->setSpacing(10);
        auto* dt = new QLabel(div.title.toUpper(), card);
        dt->setObjectName(QStringLiteral("SectionTitle"));
        header->addWidget(new SectionBar(card), 0, Qt::AlignVCenter);
        header->addWidget(dt, 0, Qt::AlignVCenter);
        const QString weightText = div.weightSubtitle.isEmpty()
            ? formatDivisionWithWeight(div.title, {})
            : div.weightSubtitle;
        if (!weightText.isEmpty() && weightText.compare(div.title, Qt::CaseInsensitive) != 0) {
            auto* sub = makeCompactPill(weightText, QStringLiteral("CountPill"), card, 24);
            header->addWidget(sub, 0, Qt::AlignVCenter);
        }
        header->addStretch(1);
        if (div.arm == QLatin1String("Right") || div.arm == QLatin1String("Left")) {
            auto* armBadge = makeCompactPill(
                div.arm == QLatin1String("Right") ? QStringLiteral("BRAS DROIT") : QStringLiteral("BRAS GAUCHE"),
                div.arm == QLatin1String("Right") ? QStringLiteral("WestBadge") : QStringLiteral("EastBadge"),
                card,
                22);
            header->addWidget(armBadge, 0, Qt::AlignVCenter);
        }
        cl->addLayout(header);

        // ── Champion du Monde Card ──
        if (!div.champion.name.isEmpty()) {
            auto* champFrame = new QFrame(card);
            champFrame->setObjectName(QStringLiteral("ChampCard"));
            champFrame->setStyleSheet(QStringLiteral(
                "QFrame#ChampCard { border-left: 3px solid %1; border-top: 1px solid %2; }")
                .arg(pal::gold().name(), pal::borderSpecular().name(QColor::HexArgb)));
            new motion::HoverGlowFilter(champFrame);
            auto* cfl = new QHBoxLayout(champFrame);
            cfl->setContentsMargins(14, 12, 18, 12);
            cfl->setSpacing(14);

            auto* photo = new QLabel(champFrame);
            photo->setObjectName(QStringLiteral("AvatarLabel"));
            photo->setFixedSize(kChampAvatarPx, kChampAvatarPx);
            photo->setAlignment(Qt::AlignCenter);
            const QColor goldRing = pal::gold();
            const QPixmap px = m_repo ? m_repo->cachedCircularAvatar(div.champion.photoUrl, kChampAvatarPx, goldRing, 2.4) : QPixmap();
            if (!px.isNull()) {
                photo->setPixmap(px);
            } else {
                const QString initials = athleteInitials(div.champion.name);
                photo->setPixmap(circularInitialsPixmap(initials, kChampAvatarPx, goldRing, 2.4, goldRing));
                if (m_repo && !div.champion.photoUrl.isEmpty()) {
                    m_imageTargets[div.champion.photoUrl].append({photo, true});
                    if (!requestedUrls.contains(div.champion.photoUrl)) {
                        requestedUrls.insert(div.champion.photoUrl);
                        m_repo->requestImage(div.champion.photoUrl, 128);
                    }
                }
            }

            auto* info = new QVBoxLayout();
            info->setSpacing(4);
            auto* badgeRow = new QHBoxLayout();
            badgeRow->setContentsMargins(0, 0, 0, 0);
            badgeRow->setSpacing(5);
            auto* crownIcon = new QLabel(champFrame);
            crownIcon->setFixedSize(14, 14);
            crownIcon->setPixmap(renderVectorIconPixmap(UiIcon::Crown, goldRing, 14));
            auto* badge = new QLabel(QStringLiteral("CHAMPION DU MONDE"), champFrame);
            badge->setObjectName(QStringLiteral("ChampBadgeText"));
            badgeRow->addWidget(crownIcon);
            badgeRow->addWidget(badge);
            badgeRow->addStretch(1);

            auto* nameRow = new QHBoxLayout();
            nameRow->setContentsMargins(0, 0, 0, 0);
            nameRow->setSpacing(8);
            auto* cname = new QLabel(div.champion.name, champFrame);
            cname->setObjectName(QStringLiteral("ChampName"));
            nameRow->addWidget(cname, 0, Qt::AlignVCenter);
            if (!div.champion.movement.isEmpty()) {
                nameRow->addWidget(makeMovementBadge(div.champion.movement, champFrame), 0, Qt::AlignVCenter);
            }
            nameRow->addStretch(1);

            info->addLayout(badgeRow);
            info->addLayout(nameRow);

            auto* country = new QLabel(div.champion.country, champFrame);
            country->setObjectName(QStringLiteral("ChampCountry"));

            cfl->addWidget(photo);
            cfl->addLayout(info, 1);
            cfl->addWidget(country);
            cl->addWidget(champFrame);
        }

        // ── Ranked Athletes Rows ──
        const bool divTitleMatched = !m_activeQuery.isEmpty() && div.title.contains(m_activeQuery, Qt::CaseInsensitive);
        for (const auto& a : div.athletes) {
            if (!m_activeQuery.isEmpty() && !divTitleMatched &&
                !a.name.contains(m_activeQuery, Qt::CaseInsensitive) &&
                !a.country.contains(m_activeQuery, Qt::CaseInsensitive)) {
                continue;
            }
            auto* rowFrame = new QFrame(card);
            rowFrame->setObjectName(QStringLiteral("RankRow"));
            if (a.rank >= 1 && a.rank <= 3) {
                const QColor podium = rankRingColor(a.rank);
                rowFrame->setStyleSheet(QStringLiteral(
                    "QFrame#RankRow { background: %1; border-left: 3px solid %2; border-radius: 10px; }")
                    .arg(pal::withAlpha(podium, 18).name(QColor::HexArgb), podium.name()));
            }
            new motion::HoverGlowFilter(rowFrame);
            auto* row = new QHBoxLayout(rowFrame);
            row->setContentsMargins(10, 7, 12, 7);
            row->setSpacing(10);

            auto* rLbl = new QLabel(QStringLiteral("#%1").arg(a.rank), rowFrame);
            rLbl->setObjectName(rankBadgeObjectName(a.rank));
            rLbl->setFixedSize(38, 26);
            rLbl->setAlignment(Qt::AlignCenter);

            auto* photo = new QLabel(rowFrame);
            photo->setObjectName(QStringLiteral("AvatarLabel"));
            photo->setFixedSize(kRowAvatarPx, kRowAvatarPx);
            photo->setAlignment(Qt::AlignCenter);
            const QColor neutralRing = rankRingColor(a.rank);
            const QPixmap px = m_repo ? m_repo->cachedCircularAvatar(a.photoUrl, kRowAvatarPx, neutralRing, 1.5) : QPixmap();
            if (!px.isNull()) {
                photo->setPixmap(px);
            } else {
                const QString initials = athleteInitials(a.name);
                photo->setPixmap(circularInitialsPixmap(initials, kRowAvatarPx, neutralRing, 1.5, pal::textSecondary()));
                if (m_repo && !a.photoUrl.isEmpty()) {
                    m_imageTargets[a.photoUrl].append({photo, false});
                    photo->setProperty("ringRank", a.rank);
                    if (!requestedUrls.contains(a.photoUrl)) {
                        requestedUrls.insert(a.photoUrl);
                        m_repo->requestImage(a.photoUrl, 96);
                    }
                }
            }

            auto* nLbl = new QLabel(a.name, rowFrame);
            nLbl->setObjectName(a.rank <= 3 ? QStringLiteral("RankNameTop") : QStringLiteral("RankName"));

            row->addWidget(rLbl, 0, Qt::AlignVCenter);
            row->addWidget(photo, 0, Qt::AlignVCenter);
            row->addWidget(nLbl, 0, Qt::AlignVCenter);
            if (!a.movement.isEmpty()) {
                row->addWidget(makeMovementBadge(a.movement, rowFrame), 0, Qt::AlignVCenter);
            }
            row->addStretch(1);

            auto* cLbl = new QLabel(a.country, rowFrame);
            cLbl->setObjectName(QStringLiteral("RankCountry"));
            row->addWidget(cLbl, 0, Qt::AlignVCenter);
            cl->addWidget(rowFrame);
        }

        m_listLayout->insertWidget(insertPos + (i - m_renderedDivsCount), card);
    }

    m_renderedDivsCount = end;
    if (m_loadMoreBtn) {
        const qsizetype remaining = m_filteredDivisions.size() - m_renderedDivsCount;
        if (remaining > 0) {
            m_loadMoreBtn->setText(QStringLiteral("Afficher plus de divisions (%1 restantes)").arg(remaining));
            m_loadMoreBtn->setVisible(true);
        } else {
            m_loadMoreBtn->setVisible(false);
        }
    }
}

void RankingsView::updateImageLabels(const QString& url, const QPixmap&) {
    if (!m_repo || !m_imageTargets.contains(url)) return;
    const auto targets = m_imageTargets.take(url);
    for (const auto& pair : targets) {
        const QPointer<QLabel>& lbl = pair.first;
        if (!lbl) continue;
        const bool isChamp = pair.second;
        const int rank = lbl->property("ringRank").toInt();
        const QColor ring = rankRingColor(rank);
        const QPixmap px = isChamp
            ? m_repo->cachedCircularAvatar(url, kChampAvatarPx, pal::gold(), 2.4)
            : m_repo->cachedCircularAvatar(url, kRowAvatarPx, ring, 1.5);
        if (!px.isNull()) lbl->setPixmap(px);
    }
}

} // namespace evw
