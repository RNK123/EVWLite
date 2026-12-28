#include "ui/ResultsView.h"
#include "data/EvwRepository.h"
#include "data/MatchMetadata.h"
#include "ui/AccountView.h"
#include "ui/MatchDetailModal.h"
#include "ui/ImageUtils.h"
#include "ui/Motion.h"
#include "ui/ResultsViewHelpers.h"
#include "ui/UiUtils.h"
#include "ui/Widgets.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

namespace evw {

namespace {
using AvatarStyle = ResultsAvatarStyle;
constexpr int kInitialBatch = kResultsInitialBatch;
constexpr int kPageBatch = kResultsPageBatch;
constexpr int kAvatarDiameter = kResultsAvatarDiameter;

inline AvatarStyle avatarStyleFor(bool isWinner, bool isDimmed, int side) {
    return resultsAvatarStyleFor(isWinner, isDimmed, side);
}

inline QString matchKey(const ResultEvent& ev, const MatchResult& m) {
    return resultsMatchKey(ev, m);
}
} // namespace

ResultsView::ResultsView(EvwRepository* repo, QWidget* parent)
    : QWidget(parent), m_repo(repo) {
    setObjectName(QStringLiteral("ResultsRoot"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(32, 22, 24, 18);
    root->setSpacing(16);
    m_antiSpoiler = AccountView::antiSpoilerDefault();

    // ── Header: Title + Count Pill + Refresh ──
    auto* headRow1 = new QHBoxLayout();
    headRow1->setSpacing(10);
    headRow1->addWidget(makePageHeader(QStringLiteral("RÉSULTATS"),
                                       QStringLiteral("Tous les combats officiels, vainqueurs et scores."),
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

    // ── Header Line 2: Promotion Pills + Anti-Spoiler Shield Pill + Search ──
    auto* headRow2 = new QHBoxLayout();
    headRow2->setSpacing(8);

    m_evwBtn = new QPushButton(QStringLiteral("East vs West"), this);
    m_kottBtn = new QPushButton(QStringLiteral("King of the Table"), this);
    for (auto* b : {m_evwBtn, m_kottBtn}) {
        b->setObjectName(QStringLiteral("PillBtn"));
        b->setCursor(Qt::PointingHandCursor);
        b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }
    m_evwBtn->setProperty("active", true);

    m_spoilerBtn = new QPushButton(this);
    m_spoilerBtn->setObjectName(QStringLiteral("SpoilerPill"));
    m_spoilerBtn->setCursor(Qt::PointingHandCursor);
    m_spoilerBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_spoilerBtn->setIconSize(QSize(14, 14));
    updateSpoilerButtonStyle();

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(QStringLiteral("Filtrer par athlète, division…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(160);
    m_searchEdit->setMaximumWidth(270);
    m_searchEdit->addAction(makeVectorIcon(UiIcon::Search, pal::muted(), 15),
                            QLineEdit::LeadingPosition);

    headRow2->addWidget(m_evwBtn);
    headRow2->addWidget(m_kottBtn);
    headRow2->addSpacing(6);
    headRow2->addWidget(m_spoilerBtn);
    headRow2->addStretch(1);
    headRow2->addWidget(m_searchEdit, 1);
    root->addLayout(headRow2);

    // ── Scrollable Results List ──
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
        if (maxVal > 0 && val >= maxVal - 320 && m_renderedEventsCount < m_filteredEvents.size()) {
            appendNextBatch(kPageBatch);
        }
    });

    auto setPromo = [this](const QString& promo) {
        if (m_promotion == promo) return;
        m_promotion = promo;
        m_evwBtn->setProperty("active", promo == QLatin1String("EVW"));
        m_kottBtn->setProperty("active", promo == QLatin1String("KOTT"));
        repolishWidget(m_evwBtn);
        repolishWidget(m_kottBtn);
        renderResults();
    };

    connect(m_evwBtn, &QPushButton::clicked, this, [setPromo]() { setPromo(QStringLiteral("EVW")); });
    connect(m_kottBtn, &QPushButton::clicked, this, [setPromo]() { setPromo(QStringLiteral("KOTT")); });
    connect(m_spoilerBtn, &QPushButton::clicked, this, [this]() {
        m_antiSpoiler = !m_antiSpoiler;
        updateSpoilerButtonStyle();
        renderResults();
    });

    auto* searchDebounce = new QTimer(this);
    searchDebounce->setSingleShot(true);
    searchDebounce->setInterval(150);
    connect(searchDebounce, &QTimer::timeout, this, &ResultsView::renderResults);
    connect(m_searchEdit, &QLineEdit::textChanged, searchDebounce, qOverload<>(&QTimer::start));
    connect(refreshBtn, &QPushButton::clicked, this, &ResultsView::refresh);

    if (m_repo) {
        connect(m_repo, &EvwRepository::resultsReady, this, [this](const QString& promo, const QVector<ResultEvent>& events, bool) {
            m_hasError = false;
            if (promo == QLatin1String("EVW")) m_evwEvents = events;
            else m_kottEvents = events;
            if (m_loaded && promo == m_promotion) renderResults();
        });

        connect(m_repo, &EvwRepository::rankingsReady, this, [this](const QVector<RankingDivision>& divs, bool) {
            bool weightsChanged = false;
            bool photosChanged = false;
            for (const auto& div : divs) {
                if (!div.title.isEmpty() && !div.weightSubtitle.isEmpty()) {
                    const QString dKey = div.title.toLower().simplified();
                    if (!m_divisionWeights.contains(dKey)) {
                        m_divisionWeights.insert(dKey, div.weightSubtitle);
                        weightsChanged = true;
                    }
                }
                if (!div.champion.name.isEmpty() && !div.champion.photoUrl.isEmpty()) {
                    const QString key = normalizeAthleteName(div.champion.name);
                    if (!m_athletePhotos.contains(key)) {
                        insertAthletePhoto(key, div.champion.photoUrl);
                        photosChanged = true;
                    }
                }
                for (const auto& a : div.athletes) {
                    if (!a.name.isEmpty() && !a.photoUrl.isEmpty()) {
                        const QString key = normalizeAthleteName(a.name);
                        if (!m_athletePhotos.contains(key)) {
                            insertAthletePhoto(key, a.photoUrl);
                            photosChanged = true;
                        }
                    }
                }
            }
            if (m_loaded && photosChanged) refreshPendingAvatars();
            if (m_loaded && weightsChanged) refreshDivisionLabels();
        });

        connect(m_repo, &EvwRepository::athleteMediaReady, this, [this](const QHash<QString, QString>& photos) {
            bool changed = false;
            for (auto it = photos.cbegin(); it != photos.cend(); ++it) {
                if (!m_athletePhotos.contains(it.key())) {
                    insertAthletePhoto(it.key(), it.value());
                    changed = true;
                }
            }
            if (m_loaded && changed) refreshPendingAvatars();
        });

        connect(m_repo, &EvwRepository::imageReady, this, &ResultsView::updateImageLabels);

        connect(m_repo, &EvwRepository::errorOccurred, this, [this](const QString& ctx, const QString&) {
            if (ctx != QLatin1String("Résultats")) return;
            const auto& source = (m_promotion == QLatin1String("EVW")) ? m_evwEvents : m_kottEvents;
            if (!source.isEmpty()) return;
            m_hasError = true;
            if (m_loaded) renderResults();
        });
    }
}

void ResultsView::updateSpoilerButtonStyle() {
    m_spoilerBtn->setText(m_antiSpoiler
        ? QStringLiteral("Anti-spoiler activé")
        : QStringLiteral("Anti-spoiler désactivé"));
    m_spoilerBtn->setToolTip(QStringLiteral("Masquer / afficher vainqueurs et scores"));
    m_spoilerBtn->setProperty("active", m_antiSpoiler);
    m_spoilerBtn->setIcon(makeVectorIcon(
        UiIcon::Shield,
        m_antiSpoiler ? pal::eastBright() : pal::muted(),
        14));
    repolishWidget(m_spoilerBtn);
}

void ResultsView::setAntiSpoiler(bool enabled) {
    if (m_antiSpoiler == enabled) return;
    m_antiSpoiler = enabled;
    updateSpoilerButtonStyle();
    if (!m_loaded) return;
    if (m_renderedRows.isEmpty()) {
        renderResults();
        return;
    }
    UpdatesGuard guard(m_listContainer);
    for (const auto& ref : m_toggleAllRefs) {
        if (ref.button) {
            ref.button->setVisible(m_antiSpoiler);
            if (m_antiSpoiler && ref.sync) ref.sync();
        }
    }
    for (const auto& row : m_renderedRows) {
        if (!row.frame) continue;
        const bool revealed = !m_antiSpoiler || m_revealedMatches.contains(matchKey(row.ev, row.match));
        populateMatchRow(row.frame.data(), row.ev, row.match, revealed, row.syncToggleAll);
    }
}

void ResultsView::focusSearch() {
    if (!m_searchEdit) return;
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
}

void ResultsView::preloadData() {
    if (m_dataRequested) return;
    m_dataRequested = true;
    if (!m_repo) return;
    m_repo->fetchRankings(false);
    m_repo->fetchAthleteMedia(false);
    m_repo->fetchResults(QStringLiteral("EVW"), false);
    m_repo->fetchResults(QStringLiteral("KOTT"), false);
}

void ResultsView::ensureLoaded() {
    if (!m_dataRequested) {
        preloadData();
    } else if (m_repo) {
        m_repo->fetchResults(m_promotion, false);
    }
    if (m_loaded) return;
    m_loaded = true;
    renderResults();
}

void ResultsView::prewarmFirstPage() {
    if (m_loaded) return;
    const auto& source = (m_promotion == QLatin1String("EVW")) ? m_evwEvents : m_kottEvents;
    if (source.isEmpty()) return;
    m_loaded = true;
    renderResults();
}

void ResultsView::insertAthletePhoto(const QString& key, const QString& url) {
    if (key.isEmpty() || url.isEmpty()) return;
    if (!m_athletePhotos.contains(key)) {
        m_athletePhotos.insert(key, url);
    }
    const QStringList parts = key.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() >= 2 && parts.last().size() >= 4) {
        const QString idxKey = QString(parts.first().at(0)) + QLatin1Char('_') + parts.last();
        if (!m_athletePhotosByLastInit.contains(idxKey)) {
            m_athletePhotosByLastInit.insert(idxKey, url);
        }
    }
}

QString ResultsView::lookupAthletePhoto(const QString& name) const {
    const QString norm = normalizeAthleteName(name);
    if (norm.isEmpty()) return {};
    if (m_athletePhotos.contains(norm)) return m_athletePhotos.value(norm);

    QString compact = norm;
    compact.remove(QLatin1Char(' '));
    if (m_athletePhotos.contains(compact)) return m_athletePhotos.value(compact);

    const QStringList parts = norm.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.size() >= 2) {
        const QString shortKey = parts.first() + parts.last().left(1);
        if (m_athletePhotos.contains(shortKey)) return m_athletePhotos.value(shortKey);

        if (parts.last().size() >= 4) {
            const QString idxKey = QString(parts.first().at(0)) + QLatin1Char('_') + parts.last();
            if (m_athletePhotosByLastInit.contains(idxKey)) {
                return m_athletePhotosByLastInit.value(idxKey);
            }
        }
    }
    if (!parts.isEmpty() && parts.first().size() >= 5 && m_athletePhotos.contains(parts.first())) {
        return m_athletePhotos.value(parts.first());
    }
    return {};
}

void ResultsView::refresh() {
    m_hasError = false;
    const auto& source = (m_promotion == QLatin1String("EVW")) ? m_evwEvents : m_kottEvents;
    if (source.isEmpty() && m_loaded) renderResults();
    if (m_repo) m_repo->fetchResults(m_promotion, true);
}

void ResultsView::applyAvatar(const AvatarSlot& slot) {
    if (!slot.label) return;
    const AvatarStyle st = avatarStyleFor(slot.isWinner, slot.isDimmed, slot.side);

    const QString url = lookupAthletePhoto(slot.athleteName);
    if (m_repo && !url.isEmpty()) {
        const QPixmap px = m_repo->cachedCircularAvatar(url, kAvatarDiameter, st.borderColor, st.borderWidth, st.opacity);
        if (!px.isNull()) {
            slot.label->setPixmap(px);
            return;
        }
        m_imageSlots[url].append(slot);
        m_repo->requestImage(url, kResultsAvatarRequestDim);
    } else if (url.isEmpty()) {
        m_pendingAvatars.append(slot);
    }
    slot.label->setPixmap(circularInitialsPixmap(athleteInitials(slot.athleteName), kAvatarDiameter, st.borderColor, st.borderWidth, st.textColor, st.opacity));
}

void ResultsView::refreshPendingAvatars() {
    if (!m_repo) return;
    QVector<AvatarSlot> stillPending;
    stillPending.reserve(m_pendingAvatars.size());
    for (const auto& slot : m_pendingAvatars) {
        if (!slot.label) continue;
        const QString url = lookupAthletePhoto(slot.athleteName);
        if (url.isEmpty()) {
            stillPending.append(slot);
            continue;
        }
        const AvatarStyle st = avatarStyleFor(slot.isWinner, slot.isDimmed, slot.side);
        const QPixmap px = m_repo->cachedCircularAvatar(url, kAvatarDiameter, st.borderColor, st.borderWidth, st.opacity);
        if (!px.isNull()) {
            slot.label->setPixmap(px);
        } else {
            m_imageSlots[url].append(slot);
            m_repo->requestImage(url, kResultsAvatarRequestDim);
        }
    }
    m_pendingAvatars = std::move(stillPending);
}

void ResultsView::refreshDivisionLabels() {
    QVector<QPair<QPointer<QLabel>, QString>> alive;
    alive.reserve(m_divisionLabels.size());
    for (const auto& pair : m_divisionLabels) {
        if (pair.first) {
            pair.first->setText(formatDivisionWithWeight(pair.second, m_divisionWeights));
            alive.append(pair);
        }
    }
    m_divisionLabels = std::move(alive);
}

void ResultsView::populateMatchRow(QFrame* rowFrame, const ResultEvent& ev, const MatchResult& m, bool revealed,
                                   const std::function<void()>& onRevealChanged) {
    if (!rowFrame) return;
    rowFrame->setUpdatesEnabled(false);

    auto* rowLay = qobject_cast<QVBoxLayout*>(rowFrame->layout());
    if (rowLay) {
        clearLayout(rowLay);
    } else {
        rowLay = new QVBoxLayout(rowFrame);
    }
    rowLay->setContentsMargins(14, 12, 14, 10);
    rowLay->setSpacing(8);

    auto* sbRow = new QHBoxLayout();
    sbRow->setContentsMargins(0, 0, 0, 0);
    sbRow->setSpacing(12);

    const QPointer<QFrame> safeRow(rowFrame);
    const QString key = matchKey(ev, m);

    auto openDetails = [this, ev, m, revealed]() {
        if (m_repo) {
            if (m_repo->cachedRankings().isEmpty()) m_repo->fetchRankings(false);
            if (m_repo->cachedAthleteMedia().isEmpty()) m_repo->fetchAthleteMedia(false);
            if (m_repo->cachedResults(QStringLiteral("EVW")).isEmpty()) m_repo->fetchResults(QStringLiteral("EVW"), false);
            if (m_repo->cachedResults(QStringLiteral("KOTT")).isEmpty()) m_repo->fetchResults(QStringLiteral("KOTT"), false);
        }
        const MatchCrossRefContext ctx = m_repo ? m_repo->matchCrossRefContext() : MatchCrossRefContext{};
        QVector<ResolvedMatchMetadata> resolvedMatches;
        int matchIdx = 0;
        if (ev.matches.isEmpty()) {
            resolvedMatches.append(resolveResultMatchMetadata(ev, m, ctx));
        } else {
            resolvedMatches.reserve(ev.matches.size());
            for (const auto& item : ev.matches) {
                if (item.winner == m.winner && item.loser == m.loser &&
                    item.score == m.score && item.division == m.division) {
                    matchIdx = resolvedMatches.size();
                }
                resolvedMatches.append(resolveResultMatchMetadata(ev, item, ctx));
            }
        }
        const bool spoilerSafe = (m_antiSpoiler && !revealed);
        MatchDetailModal::open(this, m_repo, resolvedMatches, matchIdx, spoilerSafe);
    };

    if (!revealed) {
        const auto [leftName, rightName] = spoilerSafeMatchOrder(m);

        auto* leftAv = new QLabel(rowFrame);
        leftAv->setObjectName(QStringLiteral("AvatarLabel"));
        leftAv->setFixedSize(kAvatarDiameter, kAvatarDiameter);
        leftAv->setAlignment(Qt::AlignCenter);
        applyAvatar({leftAv, leftName, false, false, 1});

        auto* leftLbl = new QLabel(leftName, rowFrame);
        leftLbl->setObjectName(QStringLiteral("MatchAthleteName"));
        leftLbl->setWordWrap(true);

        auto* vsBadge = new VsBadge(rowFrame, 44, 26);

        auto* rightLbl = new QLabel(rightName, rowFrame);
        rightLbl->setObjectName(QStringLiteral("MatchAthleteName"));
        rightLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rightLbl->setWordWrap(true);

        auto* rightAv = new QLabel(rowFrame);
        rightAv->setObjectName(QStringLiteral("AvatarLabel"));
        rightAv->setFixedSize(kAvatarDiameter, kAvatarDiameter);
        rightAv->setAlignment(Qt::AlignCenter);
        applyAvatar({rightAv, rightName, false, false, 2});

        auto* detailsBtn = new QPushButton(QStringLiteral("Détails"), rowFrame);
        detailsBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        detailsBtn->setFixedHeight(32);
        detailsBtn->setCursor(Qt::PointingHandCursor);
        detailsBtn->setToolTip(QStringLiteral("Voir la fiche du combat"));
        connect(detailsBtn, &QPushButton::clicked, rowFrame, openDetails);

        auto* revealBtn = new QPushButton(QStringLiteral("Révéler"), rowFrame);
        revealBtn->setObjectName(QStringLiteral("SecondaryBtn"));
        revealBtn->setToolTip(QStringLiteral("Afficher le vainqueur et le score"));
        revealBtn->setCursor(Qt::PointingHandCursor);
        revealBtn->setFixedHeight(32);

        sbRow->addWidget(leftAv);
        sbRow->addWidget(leftLbl, 1);
        sbRow->addWidget(vsBadge, 0, Qt::AlignVCenter);
        sbRow->addWidget(rightLbl, 1);
        sbRow->addWidget(rightAv);
        sbRow->addSpacing(6);
        sbRow->addWidget(detailsBtn);
        sbRow->addWidget(revealBtn);

        connect(revealBtn, &QPushButton::clicked, rowFrame, [this, safeRow, ev, m, key, onRevealChanged]() {
            if (!safeRow) return;
            m_revealedMatches.insert(key);
            populateMatchRow(safeRow.data(), ev, m, true, onRevealChanged);
            if (onRevealChanged) onRevealChanged();
        });
    } else {
        // ── Winner Side (Left, Gold Highlight) ──
        auto* winBox = new QFrame(rowFrame);
        winBox->setObjectName(QStringLiteral("WinnerBox"));
        auto* winLay = new QHBoxLayout(winBox);
        winLay->setContentsMargins(10, 7, 12, 7);
        winLay->setSpacing(12);

        auto* winAv = new QLabel(winBox);
        winAv->setObjectName(QStringLiteral("AvatarLabel"));
        winAv->setFixedSize(kAvatarDiameter, kAvatarDiameter);
        winAv->setAlignment(Qt::AlignCenter);
        applyAvatar({winAv, m.winner, true, false, 0});

        auto* winTextCol = new QVBoxLayout();
        winTextCol->setContentsMargins(0, 0, 0, 0);
        winTextCol->setSpacing(4);
        auto* winLbl = new QLabel(m.winner, winBox);
        winLbl->setObjectName(QStringLiteral("WinnerName"));
        winLbl->setWordWrap(true);

        auto* badgeWrap = new QFrame(winBox);
        badgeWrap->setObjectName(QStringLiteral("WinnerBadgeWrap"));
        auto* bwl = new QHBoxLayout(badgeWrap);
        bwl->setContentsMargins(6, 2, 7, 2);
        bwl->setSpacing(4);
        auto* trophyIco = new QLabel(badgeWrap);
        trophyIco->setObjectName(QStringLiteral("AvatarLabel"));
        trophyIco->setFixedSize(11, 11);
        trophyIco->setPixmap(renderVectorIconPixmap(UiIcon::Crown, QColor(0x06, 0x08, 0x0C), 11));
        auto* winPill = new QLabel(QStringLiteral("VAINQUEUR"), badgeWrap);
        winPill->setObjectName(QStringLiteral("WinnerPillText"));
        bwl->addWidget(trophyIco);
        bwl->addWidget(winPill);

        winTextCol->addWidget(winLbl);
        winTextCol->addWidget(badgeWrap, 0, Qt::AlignLeft);

        winLay->addWidget(winAv);
        winLay->addLayout(winTextCol, 1);

        // ── High-Contrast Compact Score Pill (Center) ──
        auto* scoreLbl = new QLabel(m.score, rowFrame);
        scoreLbl->setObjectName(QStringLiteral("ScorePill"));
        scoreLbl->setAlignment(Qt::AlignCenter);
        scoreLbl->setMinimumWidth(62);
        scoreLbl->setFixedHeight(32);
        scoreLbl->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);

        // ── Loser Side (Right, Dimmed) ──
        auto* loseBox = new QWidget(rowFrame);
        auto* loseLay = new QHBoxLayout(loseBox);
        loseLay->setContentsMargins(6, 6, 6, 6);
        loseLay->setSpacing(11);

        auto* loseLbl = new QLabel(m.loser, loseBox);
        loseLbl->setObjectName(QStringLiteral("LoserName"));
        loseLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        loseLbl->setWordWrap(true);

        auto* loseAv = new QLabel(loseBox);
        loseAv->setObjectName(QStringLiteral("AvatarLabel"));
        loseAv->setFixedSize(kAvatarDiameter, kAvatarDiameter);
        loseAv->setAlignment(Qt::AlignCenter);
        applyAvatar({loseAv, m.loser, false, true, 0});

        loseLay->addWidget(loseLbl, 1);
        loseLay->addWidget(loseAv);

        sbRow->addWidget(winBox, 1);
        sbRow->addWidget(scoreLbl, 0, Qt::AlignVCenter);
        sbRow->addWidget(loseBox, 1);
    }

    rowLay->addLayout(sbRow);

    // ── Bottom Category + Weight Row ──
    if (!m.division.isEmpty() || revealed) {
        auto* footRow = new QHBoxLayout();
        footRow->setContentsMargins(2, 0, 2, 0);
        footRow->setSpacing(8);
        if (!m.division.isEmpty()) {
            auto* divLbl = new QLabel(formatDivisionWithWeight(m.division, m_divisionWeights), rowFrame);
            divLbl->setObjectName(QStringLiteral("DivisionChip"));
            m_divisionLabels.append({divLbl, m.division});
            footRow->addWidget(divLbl);
        }
        footRow->addStretch(1);
        if (revealed) {
            auto* detailsBtn = new QPushButton(QStringLiteral("Détails"), rowFrame);
            detailsBtn->setObjectName(QStringLiteral("MatchHideBtn"));
            detailsBtn->setCursor(Qt::PointingHandCursor);
            detailsBtn->setToolTip(QStringLiteral("Voir la fiche du combat"));
            connect(detailsBtn, &QPushButton::clicked, rowFrame, openDetails);
            footRow->addWidget(detailsBtn);
        }
        if (m_antiSpoiler && revealed) {
            auto* hideBtn = new QPushButton(QStringLiteral("Masquer"), rowFrame);
            hideBtn->setObjectName(QStringLiteral("MatchHideBtn"));
            hideBtn->setCursor(Qt::PointingHandCursor);
            connect(hideBtn, &QPushButton::clicked, rowFrame, [this, safeRow, ev, m, key, onRevealChanged]() {
                if (!safeRow) return;
                m_revealedMatches.remove(key);
                populateMatchRow(safeRow.data(), ev, m, false, onRevealChanged);
                if (onRevealChanged) onRevealChanged();
            });
            footRow->addWidget(hideBtn);
        }
        rowLay->addLayout(footRow);
    }

    rowFrame->setUpdatesEnabled(true);
}

void ResultsView::appendNextBatch(int count) {
    if (m_renderedEventsCount >= m_filteredEvents.size()) return;
    UpdatesGuard guard(m_listContainer);
    const int end = std::min<int>(static_cast<int>(m_filteredEvents.size()), m_renderedEventsCount + count);
    const int insertPos = m_loadMoreBtn ? m_listLayout->indexOf(m_loadMoreBtn) : (m_listLayout->count() - 1);

    for (int i = m_renderedEventsCount; i < end; ++i) {
        const auto& ev = m_filteredEvents[i].first;
        const auto& matches = m_filteredEvents[i].second;

        auto* card = new QFrame(m_listContainer);
        card->setObjectName(QStringLiteral("StaticCard"));
        auto* cl = new QVBoxLayout(card);
        cl->setContentsMargins(20, 18, 20, 18);
        cl->setSpacing(10);

        auto* headRow = new QHBoxLayout();
        headRow->setSpacing(10);
        auto* accent = new SectionBar(card, 6, 20);

        auto* titleLbl = new QLabel(ev.title.toUpper(), card);
        titleLbl->setObjectName(QStringLiteral("SectionTitle"));
        titleLbl->setWordWrap(true);

        auto* mCount = makeCompactPill(
            QStringLiteral("%1 %2").arg(matches.size()).arg(matches.size() > 1 ? QStringLiteral("matchs") : QStringLiteral("match")),
            QStringLiteral("CountPill"),
            card,
            22);

        headRow->addWidget(accent, 0, Qt::AlignVCenter);
        headRow->addWidget(titleLbl, 0, Qt::AlignVCenter);
        headRow->addWidget(mCount, 0, Qt::AlignVCenter);
        headRow->addStretch(1);

        auto rowFrames = std::make_shared<QVector<QPair<QPointer<QFrame>, MatchResult>>>();
        rowFrames->reserve(matches.size());

        QPushButton* toggleAllBtn = nullptr;
        std::function<void()> syncToggleAllText;
        if (!matches.isEmpty()) {
            toggleAllBtn = new QPushButton(card);
            toggleAllBtn->setObjectName(QStringLiteral("SecondaryBtn"));
            toggleAllBtn->setCursor(Qt::PointingHandCursor);
            toggleAllBtn->setFixedHeight(28);
            toggleAllBtn->setVisible(m_antiSpoiler);
            QPointer<QPushButton> safeToggle(toggleAllBtn);
            syncToggleAllText = [this, ev, rowFrames, safeToggle]() {
                if (!safeToggle) return;
                bool allRevealed = true;
                for (const auto& pair : *rowFrames) {
                    if (!m_revealedMatches.contains(matchKey(ev, pair.second))) {
                        allRevealed = false;
                        break;
                    }
                }
                safeToggle->setText(allRevealed ? QStringLiteral("Tout masquer") : QStringLiteral("Tout révéler"));
            };
            connect(toggleAllBtn, &QPushButton::clicked, card, [this, ev, rowFrames, syncToggleAllText]() {
                bool anyHidden = false;
                for (const auto& pair : *rowFrames) {
                    if (!m_revealedMatches.contains(matchKey(ev, pair.second))) {
                        anyHidden = true;
                        break;
                    }
                }
                for (const auto& pair : *rowFrames) {
                    if (!pair.first) continue;
                    const QString k = matchKey(ev, pair.second);
                    if (anyHidden) m_revealedMatches.insert(k);
                    else m_revealedMatches.remove(k);
                    populateMatchRow(pair.first.data(), ev, pair.second, anyHidden, syncToggleAllText);
                }
                if (syncToggleAllText) syncToggleAllText();
            });
            headRow->addWidget(toggleAllBtn);
            m_toggleAllRefs.append({toggleAllBtn, syncToggleAllText});
        }
        cl->addLayout(headRow);

        const QString cleanLoc = cleanDateSubtitle(ev.dateLocation);
        if (!cleanLoc.isEmpty()) {
            auto* dateLbl = new QLabel(cleanLoc, card);
            dateLbl->setObjectName(QStringLiteral("ResultEventDate"));
            cl->addWidget(dateLbl);
        }

        for (const auto& m : matches) {
            auto* rowFrame = new QFrame(card);
            rowFrame->setObjectName(QStringLiteral("MatchRow"));
            new motion::HoverGlowFilter(rowFrame);
            const bool revealed = !m_antiSpoiler || m_revealedMatches.contains(matchKey(ev, m));
            populateMatchRow(rowFrame, ev, m, revealed, syncToggleAllText);
            rowFrames->append({rowFrame, m});
            m_renderedRows.append({rowFrame, ev, m, syncToggleAllText});
            cl->addWidget(rowFrame);
        }
        if (syncToggleAllText) syncToggleAllText();

        m_listLayout->insertWidget(insertPos + (i - m_renderedEventsCount), card);
    }

    m_renderedEventsCount = end;
    if (m_loadMoreBtn) {
        const qsizetype remaining = m_filteredEvents.size() - m_renderedEventsCount;
        if (remaining > 0) {
            m_loadMoreBtn->setText(QStringLiteral("Afficher plus d'événements (%1 restants)").arg(remaining));
            m_loadMoreBtn->setVisible(true);
        } else {
            m_loadMoreBtn->setVisible(false);
        }
    }
}

void ResultsView::renderResults() {
    UpdatesGuard guard(m_listContainer);
    m_imageSlots.clear();
    m_pendingAvatars.clear();
    m_divisionLabels.clear();
    m_renderedRows.clear();
    m_toggleAllRefs.clear();
    m_filteredEvents.clear();
    m_renderedEventsCount = 0;
    ++m_renderGen;
    m_loadMoreBtn = nullptr;
    if (m_scroll && m_scroll->verticalScrollBar()) {
        m_scroll->verticalScrollBar()->setValue(0);
    }

    clearLayout(m_listLayout, 1);

    const auto& source = (m_promotion == QLatin1String("EVW")) ? m_evwEvents : m_kottEvents;
    if (source.isEmpty()) {
        m_countPill->setVisible(false);
        if (m_hasError) {
            auto* errCard = createStateCard(
                m_listContainer,
                UiIcon::ErrorCircle,
                QStringLiteral("Impossible de charger les résultats"),
                QStringLiteral("Vérifie ta connexion Internet puis clique sur Réessayer."),
                QStringLiteral("Réessayer"),
                [this]() { refresh(); },
                QColor(0xFF, 0x3B, 0x4E));
            m_listLayout->insertWidget(0, errCard);
        } else {
            for (int i = 0; i < 3; ++i) {
                m_listLayout->insertWidget(i, results_ui::makeResultsShimmerCard(m_listContainer, 180, 4));
            }
        }
        return;
    }

    const QString query = m_searchEdit->text().trimmed();
    const QString queryLower = query.toLower();
    m_filteredEvents.reserve(source.size());
    for (const auto& ev : source) {
        const bool eventMatches = queryLower.isEmpty() || ev.title.toLower().contains(queryLower);
        QVector<MatchResult> filteredMatches;
        filteredMatches.reserve(ev.matches.size());
        for (const auto& m : ev.matches) {
            if (eventMatches || results_ui::matchResultRowMatchesQuery(ev, m, queryLower)) {
                filteredMatches.append(m);
            }
        }
        if (!filteredMatches.isEmpty() || eventMatches) {
            m_filteredEvents.append({ev, filteredMatches});
        }
    }

    const qsizetype n = m_filteredEvents.size();
    m_countPill->setText(QStringLiteral("%1 %2").arg(n).arg(n > 1 ? QStringLiteral("événements") : QStringLiteral("événement")));
    m_countPill->setVisible(true);

    if (m_filteredEvents.isEmpty()) {
        auto* emptyCard = createStateCard(
            m_listContainer,
            UiIcon::Search,
            QStringLiteral("Aucun résultat"),
            QStringLiteral("Aucun match ou événement ne correspond à « %1 ».").arg(query),
            QStringLiteral("Effacer la recherche"),
            [this]() {
                {
                    const QSignalBlocker blocker(m_searchEdit);
                    m_searchEdit->clear();
                }
                renderResults();
            });
        m_listLayout->insertWidget(0, emptyCard);
        return;
    }

    m_loadMoreBtn = new QPushButton(m_listContainer);
    m_loadMoreBtn->setObjectName(QStringLiteral("SecondaryBtn"));
    m_loadMoreBtn->setCursor(Qt::PointingHandCursor);
    m_loadMoreBtn->setMinimumHeight(40);
    m_loadMoreBtn->setVisible(false);
    connect(m_loadMoreBtn, &QPushButton::clicked, this, [this]() { appendNextBatch(kPageBatch); });
    m_listLayout->insertWidget(std::max(0, m_listLayout->count() - 1), m_loadMoreBtn);

    appendNextBatch(query.isEmpty() ? kInitialBatch : 12);
    if (query.isEmpty() && m_renderedEventsCount < m_filteredEvents.size()) {
        const int gen = m_renderGen;
        QTimer::singleShot(30, this, [this, gen]() {
            if (gen == m_renderGen) appendNextBatch(3);
        });
    }
}

void ResultsView::updateImageLabels(const QString& url, const QPixmap&) {
    if (!m_repo || !m_imageSlots.contains(url)) return;
    const auto slotsList = m_imageSlots.take(url);
    for (const auto& slot : slotsList) {
        if (!slot.label) continue;
        const AvatarStyle st = avatarStyleFor(slot.isWinner, slot.isDimmed, slot.side);
        const QPixmap px = m_repo->cachedCircularAvatar(url, kAvatarDiameter, st.borderColor, st.borderWidth, st.opacity);
        if (!px.isNull()) {
            slot.label->setPixmap(px);
        }
    }
}

} // namespace evw
