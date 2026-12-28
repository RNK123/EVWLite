#include "ui/MatchDetailModal.h"
#include "data/EvwRepository.h"
#include "ui/Palette.h"
#include "ui/UiFormatters.h"
#include "ui/UiUtils.h"
#include "ui/VectorIcons.h"

#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace evw {
namespace {

class ModalBrandBar : public QWidget {
public:
    explicit ModalBrandBar(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedHeight(3);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), pal::brandGradient(QPointF(0.0, 0.0), QPointF(width(), 0.0)));
    }
};

QLabel* makeModalPill(const QString& text,
                      const QString& textColor,
                      const QString& bgColor,
                      const QString& borderColor,
                      QWidget* parent) {
    auto* lbl = new QLabel(text, parent);
    lbl->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; background-color: %2; border: 1px solid %3; "
        "border-radius: 6px; padding: 3px 10px; font-size: 11px; font-weight: 800; }")
        .arg(textColor, bgColor, borderColor));
    lbl->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return lbl;
}

QFrame* makeStakesPill(const QString& text, bool isTitle, QWidget* parent) {
    auto* wrap = new QFrame(parent);
    wrap->setStyleSheet(isTitle
        ? QStringLiteral("QFrame { background-color: rgba(255, 184, 28, 36); border: 1px solid rgba(255, 184, 28, 130); border-radius: 6px; }")
        : QStringLiteral("QFrame { background-color: #161B25; border: 1px solid #2A3446; border-radius: 6px; }"));
    auto* hl = new QHBoxLayout(wrap);
    hl->setContentsMargins(8, 3, 10, 3);
    hl->setSpacing(5);
    if (isTitle) {
        auto* ico = new QLabel(wrap);
        ico->setFixedSize(12, 12);
        ico->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
        ico->setPixmap(renderVectorIconPixmap(UiIcon::Crown, pal::gold(), 12));
        hl->addWidget(ico);
    }
    auto* lbl = new QLabel(text, wrap);
    lbl->setStyleSheet(QStringLiteral("background: transparent; border: none; font-size: 11px; font-weight: 800; color: %1;")
        .arg(isTitle ? QStringLiteral("#FFD15C") : QStringLiteral("#C3CAD6")));
    hl->addWidget(lbl);
    wrap->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return wrap;
}

} // namespace

MatchDetailModal* MatchDetailModal::open(QWidget* host,
                                         EvwRepository* repo,
                                         const QVector<ResolvedMatchMetadata>& matches,
                                         int initialIndex,
                                         bool spoilerSafe) {
    QWidget* parentWindow = host ? host->window() : nullptr;
    if (!parentWindow || matches.isEmpty()) return nullptr;

    // Close any previously open MatchDetailModal on this window
    const auto existing = parentWindow->findChildren<MatchDetailModal*>(QString(), Qt::FindDirectChildrenOnly);
    for (auto* old : existing) {
        old->closeModal();
    }

    auto* modal = new MatchDetailModal(repo, matches, initialIndex, spoilerSafe, parentWindow);
    modal->syncGeometryToParent();
    modal->show();
    modal->raise();
    modal->setFocus(Qt::PopupFocusReason);
    return modal;
}

MatchDetailModal::MatchDetailModal(EvwRepository* repo,
                                   const QVector<ResolvedMatchMetadata>& matches,
                                   int initialIndex,
                                   bool spoilerSafe,
                                   QWidget* parentWindow)
    : QWidget(parentWindow),
      m_parentWindow(parentWindow),
      m_repo(repo),
      m_matches(matches),
      m_index(std::clamp(initialIndex, 0, static_cast<int>(matches.size()) - 1)),
      m_defaultSpoilerSafe(spoilerSafe) {
    setAttribute(Qt::WA_DeleteOnClose, true);
    setFocusPolicy(Qt::StrongFocus);
    setAutoFillBackground(false);

    if (m_parentWindow) {
        m_parentWindow->installEventFilter(this);
    }

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 24, 24, 24);
    outer->setAlignment(Qt::AlignCenter);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("MatchModalCard"));
    m_card->setStyleSheet(QStringLiteral(
        "QFrame#MatchModalCard { background-color: #0D111A; border: 1px solid #2A3548; border-radius: 16px; }"
        "QScrollArea#MatchModalScroll { background: transparent; border: none; }"
        "QWidget#MatchModalScrollBody { background: transparent; }"));

    auto* cardOuter = new QVBoxLayout(m_card);
    cardOuter->setContentsMargins(0, 0, 0, 0);
    cardOuter->setSpacing(0);
    cardOuter->addWidget(new ModalBrandBar(m_card));

    auto* bodyWrap = new QWidget(m_card);
    bodyWrap->setStyleSheet(QStringLiteral("background: transparent;"));
    m_cardLayout = new QVBoxLayout(bodyWrap);
    m_cardLayout->setContentsMargins(22, 16, 22, 16);
    m_cardLayout->setSpacing(14);
    cardOuter->addWidget(bodyWrap, 1);

    outer->addWidget(m_card, 0, Qt::AlignCenter);

    if (m_repo) {
        connect(m_repo, &EvwRepository::imageReady, this, &MatchDetailModal::onImageReady);
    }

    syncGeometryToParent();
    rebuildCard();
}

MatchDetailModal::~MatchDetailModal() {
    if (m_parentWindow) {
        m_parentWindow->removeEventFilter(this);
    }
}

void MatchDetailModal::showIndex(int index) {
    if (m_matches.isEmpty()) return;
    const int clamped = std::clamp(index, 0, static_cast<int>(m_matches.size()) - 1);
    if (clamped == m_index) return;
    m_index = clamped;
    rebuildCard();
}

void MatchDetailModal::closeModal() {
    if (m_parentWindow) {
        m_parentWindow->removeEventFilter(this);
    }
    emit closed();
    close();
}

void MatchDetailModal::syncGeometryToParent() {
    if (!m_parentWindow) return;
    const QRect pr = m_parentWindow->rect();
    setGeometry(pr);
    if (m_card) {
        const int maxW = std::clamp(pr.width() - 56, 360, 980);
        const int maxH = std::clamp(pr.height() - 56, 340, 720);
        m_card->setFixedWidth(maxW);
        m_card->setMaximumHeight(maxH);
    }
}

void MatchDetailModal::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(6, 8, 12, 214));
}

void MatchDetailModal::mousePressEvent(QMouseEvent* event) {
    if (m_card && !m_card->geometry().contains(event->pos())) {
        closeModal();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MatchDetailModal::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) {
        closeModal();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Left && m_index > 0) {
        showIndex(m_index - 1);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Right && m_index + 1 < m_matches.size()) {
        showIndex(m_index + 1);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool MatchDetailModal::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_parentWindow) {
        if (event->type() == QEvent::Resize) {
            const int prevW = m_card ? m_card->width() : 0;
            syncGeometryToParent();
            const int nextW = m_card ? m_card->width() : 0;
            if ((prevW < 720) != (nextW < 720)) {
                rebuildCard();
            }
        } else if (event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Escape) {
                closeModal();
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

QWidget* MatchDetailModal::buildAthleteCard(const AthleteTapeInfo& info, const QColor& accent, QWidget* parent) {
    auto* box = new QFrame(parent);
    box->setStyleSheet(QStringLiteral(
        "QFrame { background-color: #131926; border: 1px solid #222C3E; "
        "border-top: 2px solid %1; border-radius: 12px; }")
        .arg(accent.name()));

    auto* vl = new QVBoxLayout(box);
    vl->setContentsMargins(12, 12, 12, 12);
    vl->setSpacing(8);

    auto* top = new QHBoxLayout();
    top->setSpacing(10);

    constexpr int kDiam = 48;
    auto* av = new QLabel(box);
    av->setFixedSize(kDiam, kDiam);
    av->setAlignment(Qt::AlignCenter);
    av->setStyleSheet(QStringLiteral(
        "QLabel { background-color: #1B2333; color: #F5F7FA; border: 2px solid %1; "
        "border-radius: %2px; font-size: 14px; font-weight: 900; }")
        .arg(accent.name()).arg(kDiam / 2));

    const QPixmap cachedAv = (m_repo && !info.photoUrl.isEmpty())
        ? m_repo->cachedCircularAvatar(info.photoUrl, kDiam, accent, 2.0)
        : QPixmap();
    if (!cachedAv.isNull()) {
        av->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
        av->setPixmap(cachedAv);
    } else {
        av->setText(athleteInitials(info.displayName));
        if (m_repo && !info.photoUrl.isEmpty()) {
            m_avatarTargets[info.photoUrl].append({av, accent, kDiam});
            m_repo->requestImage(info.photoUrl, 320);
        }
    }

    auto* nameCol = new QVBoxLayout();
    nameCol->setSpacing(2);
    auto* nameLbl = new QLabel(info.displayName.isEmpty() ? QStringLiteral("Athl\u00E8te") : info.displayName, box);
    nameLbl->setWordWrap(true);
    nameLbl->setStyleSheet(QStringLiteral("color: #F5F7FA; font-size: 13px; font-weight: 800; background: transparent; border: none;"));
    nameCol->addWidget(nameLbl);

    if (!info.country.isEmpty()) {
        auto* cLbl = new QLabel(info.country, box);
        cLbl->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 11px; font-weight: 600; background: transparent; border: none;"));
        nameCol->addWidget(cLbl);
    }

    top->addWidget(av, 0, Qt::AlignTop);
    top->addLayout(nameCol, 1);
    vl->addLayout(top);

    // Official ranking pill
    const int displayRank = info.armRank > 0 ? info.armRank : info.bestRank;
    const bool displayChamp = info.armRank > 0 ? info.isArmChampion : info.isChampion;
    const QString displayDiv = info.armRank > 0 ? info.armRankDivision : info.bestRankDivision;

    if (displayRank > 0) {
        const QString rankTxt = displayChamp
            ? QStringLiteral("\u265B Champion")
            : QStringLiteral("#%1 EVW").arg(displayRank);
        auto* rankPill = makeModalPill(
            rankTxt,
            displayChamp ? QStringLiteral("#FFD15C") : QStringLiteral("#E2E8F0"),
            displayChamp ? QStringLiteral("rgba(255, 184, 28, 34)") : QStringLiteral("#1B2333"),
            displayChamp ? QStringLiteral("rgba(255, 184, 28, 120)") : QStringLiteral("#2D3A50"),
            box);
        vl->addWidget(rankPill);
        if (!displayDiv.isEmpty()) {
            auto* divLbl = new QLabel(displayDiv, box);
            divLbl->setWordWrap(true);
            divLbl->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 10px; background: transparent; border: none;"));
            vl->addWidget(divLbl);
        }
    } else {
        auto* unranked = new QLabel(QStringLiteral("Non class\u00E9 EVW"), box);
        unranked->setStyleSheet(QStringLiteral("color: #6B7588; font-size: 11px; background: transparent; border: none;"));
        vl->addWidget(unranked);
    }

    // Career EVW/KOTT record
    if (info.careerWins + info.careerLosses > 0) {
        auto* recLbl = new QLabel(
            QStringLiteral("Bilan EVW/KOTT : %1V - %2D").arg(info.careerWins).arg(info.careerLosses), box);
        recLbl->setStyleSheet(QStringLiteral("color: #C3CAD6; font-size: 11px; font-weight: 700; background: transparent; border: none;"));
        vl->addWidget(recLbl);
    }
    vl->addStretch(1);
    return box;
}

void MatchDetailModal::rebuildCard() {
    if (!m_cardLayout || m_matches.isEmpty()) return;
    const ResolvedMatchMetadata& meta = m_matches[m_index];
    const bool isRevealed = !m_defaultSpoilerSafe || m_revealedIndices.contains(m_index);

    m_posterLabel.clear();
    m_currentPosterUrl.clear();
    m_avatarTargets.clear();

    UpdatesGuard guard(m_card);
    clearLayout(m_cardLayout);

    // ── Header Bar ──
    auto* header = new QHBoxLayout();
    header->setSpacing(8);

    QString kickerText = meta.eventTitle;
    if (!meta.eventDate.isEmpty()) {
        if (!kickerText.isEmpty()) kickerText += QStringLiteral("  \u00B7  ");
        kickerText += meta.eventDate;
    }
    auto* kicker = new QLabel(kickerText.isEmpty() ? QStringLiteral("FICHE COMBAT") : kickerText, m_card);
    kicker->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 11px; font-weight: 800; letter-spacing: 0.5px; background: transparent;"));
    header->addWidget(kicker, 1);

    if (meta.boutNumber > 0) {
        header->addWidget(makeModalPill(
            QStringLiteral("Combat #%1").arg(meta.boutNumber),
            QStringLiteral("#C3CAD6"), QStringLiteral("#161B25"), QStringLiteral("#2A3548"), m_card));
    }

    if (m_matches.size() > 1) {
        auto* countLbl = new QLabel(QStringLiteral("%1 / %2").arg(m_index + 1).arg(m_matches.size()), m_card);
        countLbl->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 11px; font-weight: 700; background: transparent; padding: 0 4px;"));
        header->addWidget(countLbl);

        auto* prevBtn = new QPushButton(m_card);
        prevBtn->setObjectName(QStringLiteral("PlayerIconBtn"));
        prevBtn->setFixedSize(30, 30);
        prevBtn->setCursor(Qt::PointingHandCursor);
        prevBtn->setEnabled(m_index > 0);
        prevBtn->setToolTip(QStringLiteral("Combat pr\u00E9c\u00E9dent (\u2190)"));
        prevBtn->setIcon(makeVectorIcon(UiIcon::ChevronLeft, m_index > 0 ? pal::text() : pal::dim(), 15));
        connect(prevBtn, &QPushButton::clicked, this, [this]() { showIndex(m_index - 1); });

        auto* nextBtn = new QPushButton(m_card);
        nextBtn->setObjectName(QStringLiteral("PlayerIconBtn"));
        nextBtn->setFixedSize(30, 30);
        nextBtn->setCursor(Qt::PointingHandCursor);
        nextBtn->setEnabled(m_index + 1 < m_matches.size());
        nextBtn->setToolTip(QStringLiteral("Combat suivant (\u2192)"));
        nextBtn->setIcon(makeVectorIcon(UiIcon::ChevronRight, m_index + 1 < m_matches.size() ? pal::text() : pal::dim(), 15));
        connect(nextBtn, &QPushButton::clicked, this, [this]() { showIndex(m_index + 1); });

        header->addWidget(prevBtn);
        header->addWidget(nextBtn);
    }

    auto* closeBtn = new QPushButton(m_card);
    closeBtn->setObjectName(QStringLiteral("PlayerIconBtn"));
    closeBtn->setFixedSize(30, 30);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setToolTip(QStringLiteral("Fermer (\u00C9chap)"));
    closeBtn->setIcon(makeVectorIcon(UiIcon::Close, pal::text(), 14));
    connect(closeBtn, &QPushButton::clicked, this, &MatchDetailModal::closeModal);
    header->addWidget(closeBtn);
    m_cardLayout->addLayout(header);

    // ── Broadcast Metadata Pills Strip ──
    auto* pillsRow = new QHBoxLayout();
    pillsRow->setSpacing(8);
    const QString armFr = meta.armDisplayFr();
    if (!armFr.isEmpty()) {
        const bool isRight = meta.arm.compare(QLatin1String("Right"), Qt::CaseInsensitive) == 0;
        pillsRow->addWidget(makeModalPill(
            armFr.toUpper(),
            isRight ? QStringLiteral("#7FB2FF") : QStringLiteral("#FF7A88"),
            isRight ? QStringLiteral("rgba(30, 107, 255, 38)") : QStringLiteral("rgba(232, 17, 45, 38)"),
            isRight ? QStringLiteral("rgba(30, 107, 255, 130)") : QStringLiteral("rgba(232, 17, 45, 130)"),
            m_card));
    }
    const QString weightFr = meta.weightDisplayFr();
    if (!weightFr.isEmpty()) {
        pillsRow->addWidget(makeModalPill(
            weightFr, QStringLiteral("#F5F7FA"), QStringLiteral("#18202E"), QStringLiteral("#2E3B52"), m_card));
    }
    if (!meta.stakes.isEmpty() && meta.stakes.compare(meta.weightClass, Qt::CaseInsensitive) != 0) {
        const bool isTitle = meta.stakes.contains(QLatin1String("Title"), Qt::CaseInsensitive);
        pillsRow->addWidget(makeStakesPill(meta.stakesDisplayFr(), isTitle, m_card));
    }
    const QString tierBadge = matchTierShortBadge(meta.tier);
    if (!tierBadge.isEmpty()) {
        pillsRow->addWidget(makeModalPill(
            tierBadge, QStringLiteral("#C3CAD6"), QStringLiteral("#131823"), QStringLiteral("#263042"), m_card));
    }
    if (pillsRow->count() == 0) {
        pillsRow->addWidget(makeModalPill(
            QStringLiteral("Cat\u00E9gorie non communiqu\u00E9e"),
            QStringLiteral("#8A94A6"), QStringLiteral("#131823"), QStringLiteral("#222B3B"), m_card));
    }
    pillsRow->addStretch(1);
    m_cardLayout->addLayout(pillsRow);

    // ── Main Content Body (2-column when wide, stacked when narrow) ──
    const bool wide = !m_card || m_card->width() >= 720;
    const bool hasPoster = !meta.imageUrl.isEmpty();

    auto* scroll = new QScrollArea(m_card);
    scroll->setObjectName(QStringLiteral("MatchModalScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* scrollBody = new QWidget(scroll);
    scrollBody->setObjectName(QStringLiteral("MatchModalScrollBody"));
    auto* rightCol = new QVBoxLayout(scrollBody);
    rightCol->setContentsMargins(0, 0, 6, 0);
    rightCol->setSpacing(14);

    // Match title
    auto* titleLbl = new QLabel(meta.title, scrollBody);
    titleLbl->setWordWrap(true);
    titleLbl->setStyleSheet(QStringLiteral(
        "color: #FFFFFF; font-size: 20px; font-weight: 900; font-style: italic; background: transparent;"));
    rightCol->addWidget(titleLbl);

    // Tale of the Tape
    auto* tapeHeader = new QLabel(QStringLiteral("TALE OF THE TAPE"), scrollBody);
    tapeHeader->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 10px; font-weight: 800; letter-spacing: 1px; background: transparent;"));
    rightCol->addWidget(tapeHeader);

    auto* tapeRow = new QHBoxLayout();
    tapeRow->setSpacing(10);
    tapeRow->addWidget(buildAthleteCard(meta.athleteA, pal::eastBright(), scrollBody), 1);
    auto* vsLbl = new QLabel(QStringLiteral("VS"), scrollBody);
    vsLbl->setAlignment(Qt::AlignCenter);
    vsLbl->setFixedSize(34, 24);
    vsLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: #FFFFFF; background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #1E6BFF, stop:1 #E8112D); "
        "border-radius: 6px; font-size: 11px; font-weight: 900; font-style: italic; }"));
    tapeRow->addWidget(vsLbl, 0, Qt::AlignVCenter);
    tapeRow->addWidget(buildAthleteCard(meta.athleteB, pal::westBright(), scrollBody), 1);
    rightCol->addLayout(tapeRow);

    // Official Result section (with anti-spoiler guard!)
    if (meta.hasResult) {
        auto* resHeader = new QLabel(QStringLiteral("R\u00C9SULTAT OFFICIEL"), scrollBody);
        resHeader->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 10px; font-weight: 800; letter-spacing: 1px; background: transparent;"));
        rightCol->addWidget(resHeader);

        auto* resCard = new QFrame(scrollBody);
        if (!isRevealed) {
            resCard->setStyleSheet(QStringLiteral(
                "QFrame { background-color: #131926; border: 1px solid #243045; border-radius: 12px; }"));
            auto* rl = new QHBoxLayout(resCard);
            rl->setContentsMargins(14, 12, 14, 12);
            rl->setSpacing(10);
            auto* lockIco = new QLabel(resCard);
            lockIco->setFixedSize(16, 16);
            lockIco->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
            lockIco->setPixmap(renderVectorIconPixmap(UiIcon::Lock, pal::muted(), 16));
            auto* txt = new QLabel(QStringLiteral("R\u00E9sultat masqu\u00E9 (anti-spoiler)"), resCard);
            txt->setStyleSheet(QStringLiteral("color: #C3CAD6; font-size: 12px; font-weight: 700; background: transparent; border: none;"));
            auto* revealBtn = new QPushButton(QStringLiteral("R\u00E9v\u00E9ler le r\u00E9sultat"), resCard);
            revealBtn->setObjectName(QStringLiteral("PrimaryBtn"));
            revealBtn->setCursor(Qt::PointingHandCursor);
            revealBtn->setFixedHeight(32);
            connect(revealBtn, &QPushButton::clicked, this, [this]() {
                m_revealedIndices.insert(m_index);
                rebuildCard();
            });
            rl->addWidget(lockIco);
            rl->addWidget(txt, 1);
            rl->addWidget(revealBtn);
        } else {
            resCard->setStyleSheet(QStringLiteral(
                "QFrame { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #2B2008, stop:0.6 #161410, stop:1 #111622); "
                "border: 1px solid rgba(255, 184, 28, 120); border-radius: 12px; }"));
            auto* rv = new QVBoxLayout(resCard);
            rv->setContentsMargins(14, 12, 14, 12);
            rv->setSpacing(6);

            auto* topLine = new QHBoxLayout();
            topLine->setSpacing(10);
            auto* crown = new QLabel(resCard);
            crown->setFixedSize(16, 16);
            crown->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
            crown->setPixmap(renderVectorIconPixmap(UiIcon::Crown, pal::gold(), 16));

            auto* winLbl = new QLabel(QStringLiteral("%1  bat  %2").arg(meta.winner, meta.loser), resCard);
            winLbl->setWordWrap(true);
            winLbl->setStyleSheet(QStringLiteral("color: #FFFFFF; font-size: 14px; font-weight: 800; background: transparent; border: none;"));

            auto* scorePill = new QLabel(meta.score, resCard);
            scorePill->setObjectName(QStringLiteral("ScorePill"));
            scorePill->setAlignment(Qt::AlignCenter);
            scorePill->setMinimumWidth(56);
            scorePill->setFixedHeight(28);

            topLine->addWidget(crown);
            topLine->addWidget(winLbl, 1);
            topLine->addWidget(scorePill);
            if (m_defaultSpoilerSafe) {
                auto* hideBtn = new QPushButton(QStringLiteral("Masquer"), resCard);
                hideBtn->setObjectName(QStringLiteral("SecondaryBtn"));
                hideBtn->setCursor(Qt::PointingHandCursor);
                hideBtn->setFixedHeight(28);
                connect(hideBtn, &QPushButton::clicked, this, [this]() {
                    m_revealedIndices.remove(m_index);
                    rebuildCard();
                });
                topLine->addWidget(hideBtn);
            }
            rv->addLayout(topLine);

            if (!meta.notes.isEmpty()) {
                auto* noteLbl = new QLabel(meta.notes, resCard);
                noteLbl->setWordWrap(true);
                noteLbl->setStyleSheet(QStringLiteral("color: #C3CAD6; font-size: 11px; font-style: italic; background: transparent; border: none;"));
                rv->addWidget(noteLbl);
            }
        }
        rightCol->addWidget(resCard);
    }

    // Head-to-Head history (spoiler-safe: hides current-event entry while result is masked!)
    QVector<HeadToHeadEntry> visibleH2h;
    int visWinsA = 0;
    int visWinsB = 0;
    for (const auto& entry : meta.headToHead) {
        if (entry.isCurrentEvent && meta.hasResult && !isRevealed) continue;
        visibleH2h.append(entry);
        if (athletesMatchFuzzy(meta.athleteA.displayName, entry.winner)) ++visWinsA;
        else if (athletesMatchFuzzy(meta.athleteB.displayName, entry.winner)) ++visWinsB;
    }
    if (!visibleH2h.isEmpty()) {
        auto* h2hHeadRow = new QHBoxLayout();
        auto* h2hTitle = new QLabel(QStringLiteral("FACE-\u00C0-FACE (H2H)"), scrollBody);
        h2hTitle->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 10px; font-weight: 800; letter-spacing: 1px; background: transparent;"));
        h2hHeadRow->addWidget(h2hTitle);
        h2hHeadRow->addStretch(1);
        h2hHeadRow->addWidget(makeModalPill(
            QStringLiteral("%1 - %2").arg(visWinsA).arg(visWinsB),
            QStringLiteral("#F5F7FA"), QStringLiteral("#18202E"), QStringLiteral("#2E3B52"), scrollBody));
        rightCol->addLayout(h2hHeadRow);

        for (const auto& h : visibleH2h) {
            auto* row = new QFrame(scrollBody);
            row->setStyleSheet(QStringLiteral(
                "QFrame { background-color: #111622; border: 1px solid #1E2636; border-radius: 8px; }"));
            auto* hl = new QHBoxLayout(row);
            hl->setContentsMargins(10, 7, 10, 7);
            hl->setSpacing(8);
            auto* evLbl = new QLabel(h.eventTitle, row);
            evLbl->setStyleSheet(QStringLiteral("color: #8A94A6; font-size: 11px; font-weight: 700; background: transparent; border: none;"));
            auto* descLbl = new QLabel(QStringLiteral("%1 (%2) %3").arg(h.winner, h.score, h.division), row);
            descLbl->setWordWrap(true);
            descLbl->setStyleSheet(QStringLiteral("color: #E2E8F0; font-size: 11px; font-weight: 600; background: transparent; border: none;"));
            hl->addWidget(evLbl);
            hl->addWidget(descLbl, 1);
            rightCol->addWidget(row);
        }
    }

    rightCol->addStretch(1);
    scroll->setWidget(scrollBody);

    if (hasPoster && wide) {
        auto* split = new QHBoxLayout();
        split->setSpacing(18);

        m_posterTargetSize = QSize(276, 368);
        auto* poster = new QLabel(m_card);
        poster->setFixedSize(m_posterTargetSize);
        poster->setAlignment(Qt::AlignCenter);
        m_posterLabel = poster;
        m_currentPosterUrl = meta.imageUrl;

        const QPixmap px = m_repo ? m_repo->cachedRoundedPixmap(meta.imageUrl, m_posterTargetSize, 12) : QPixmap();
        if (!px.isNull()) {
            poster->setPixmap(px);
        } else {
            poster->setPixmap(createEvwPlaceholderPixmap(m_posterTargetSize, 12));
            if (m_repo) m_repo->requestImage(meta.imageUrl, 960);
        }

        split->addWidget(poster, 0, Qt::AlignTop);
        split->addWidget(scroll, 1);
        m_cardLayout->addLayout(split, 1);
    } else {
        if (hasPoster) {
            m_posterTargetSize = QSize(210, 280);
            auto* poster = new QLabel(scrollBody);
            poster->setFixedSize(m_posterTargetSize);
            poster->setAlignment(Qt::AlignCenter);
            m_posterLabel = poster;
            m_currentPosterUrl = meta.imageUrl;
            const QPixmap px = m_repo ? m_repo->cachedRoundedPixmap(meta.imageUrl, m_posterTargetSize, 12) : QPixmap();
            if (!px.isNull()) {
                poster->setPixmap(px);
            } else {
                poster->setPixmap(createEvwPlaceholderPixmap(m_posterTargetSize, 12));
                if (m_repo) m_repo->requestImage(meta.imageUrl, 960);
            }
            rightCol->insertWidget(0, poster, 0, Qt::AlignHCenter);
        }
        m_cardLayout->addWidget(scroll, 1);
    }

    // ── Footer Hint ──
    const QString hintText = m_matches.size() > 1
        ? QStringLiteral("\u2190 / \u2192 pour naviguer  \u00B7  \u00C9chap ou clic ext\u00E9rieur pour fermer")
        : QStringLiteral("\u00C9chap ou clic ext\u00E9rieur pour fermer");
    auto* hint = new QLabel(hintText, m_card);
    hint->setAlignment(Qt::AlignCenter);
    hint->setStyleSheet(QStringLiteral("color: #6B7588; font-size: 11px; background: transparent;"));
    m_cardLayout->addWidget(hint);
}

void MatchDetailModal::onImageReady(const QString& url, const QPixmap&) {
    if (!m_repo || url.isEmpty()) return;
    if (m_posterLabel && url == m_currentPosterUrl && m_posterTargetSize.isValid()) {
        const QPixmap px = m_repo->cachedRoundedPixmap(url, m_posterTargetSize, 12);
        if (!px.isNull()) m_posterLabel->setPixmap(px);
    }
    if (auto it = m_avatarTargets.find(url); it != m_avatarTargets.end()) {
        for (const auto& t : it.value()) {
            if (!t.label) continue;
            const QPixmap av = m_repo->cachedCircularAvatar(url, t.diameter, t.borderColor, 2.0);
            if (!av.isNull()) {
                t.label->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
                t.label->setPixmap(av);
            }
        }
    }
}

} // namespace evw
