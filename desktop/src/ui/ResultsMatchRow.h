#pragma once

#include "model/EvwModels.h"
#include "ui/Palette.h"
#include "ui/UiFormatters.h"

#include <QColor>
#include <QPointer>
#include <QString>
#include <functional>

class QFrame;
class QPushButton;

namespace evw {

constexpr int kResultsInitialBatch = 2;
constexpr int kResultsPageBatch = 4;
constexpr int kResultsAvatarDiameter = 52;
constexpr int kResultsAvatarRequestDim = 128; // ceil(52 * 2x DPR) rounded up

struct ResultsAvatarStyle {
    QColor borderColor;
    qreal borderWidth = 1.5;
    qreal opacity = 1.0;
    QColor textColor;
};

inline ResultsAvatarStyle resultsAvatarStyleFor(bool isWinner, bool isDimmed, int side) {
    QColor ring = pal::borderStrong();
    if (isWinner) ring = pal::gold();
    else if (side == 1) ring = pal::east();
    else if (side == 2) ring = pal::west();
    return {
        ring,
        (isWinner || side != 0) ? 2.6 : 1.5,
        isDimmed ? 0.45 : 1.0,
        isWinner ? pal::goldSoft()
                 : (side == 1 ? pal::eastBright()
                              : (side == 2 ? pal::westBright() : pal::textSecondary())),
    };
}

inline QString resultsMatchKey(const ResultEvent& ev, const MatchResult& m) {
    return formatMatchResultKey(ev, m);
}

struct ResultsMatchRowRef {
    QPointer<QFrame> frame;
    ResultEvent ev;
    MatchResult match;
    std::function<void()> syncToggleAll;
};

struct ResultsToggleAllRef {
    QPointer<QPushButton> button;
    std::function<void()> sync;
};

} // namespace evw
