#pragma once

#include "model/EvwModels.h"
#include "ui/Motion.h"
#include "ui/Palette.h"

#include <QColor>
#include <QFrame>
#include <QLabel>
#include <QString>
#include <QVBoxLayout>

namespace evw::results_ui {

inline QWidget* makeResultsShimmerCard(QWidget* parent, int height = 64, int lines = 4) {
    auto* shim = new evw::motion::ShimmerSkeleton(parent, 12.0, lines);
    shim->setFixedHeight(height);
    return shim;
}

inline QLabel* makeEventAccentLabel(const QString& text, bool isEvw, QWidget* parent) {
    auto* lbl = new QLabel(text, parent);
    lbl->setAttribute(Qt::WA_StyledBackground, true);
    lbl->setFixedHeight(22);
    lbl->setWordWrap(false);
    lbl->setAlignment(Qt::AlignCenter);

    const QColor accent = isEvw ? pal::eastBright() : pal::gold();
    const QColor bg = pal::withAlpha(accent, 34);
    const QColor border = pal::withAlpha(accent, 96);

    lbl->setStyleSheet(QStringLiteral(
        "QLabel {"
        "  background: %1;"
        "  border: 1px solid %2;"
        "  color: %3;"
        "  font-size: 10px;"
        "  font-weight: 800;"
        "  letter-spacing: 0.8px;"
        "  border-radius: 11px;"
        "  padding: 0 9px;"
        "}").arg(bg.name(QColor::HexArgb), border.name(QColor::HexArgb), accent.name()));
    return lbl;
}

inline QFrame* makeSpecularCardFrame(QWidget* parent, const QString& objectName = QStringLiteral("StaticCard")) {
    auto* frame = new QFrame(parent);
    frame->setObjectName(objectName);
    frame->setAttribute(Qt::WA_StyledBackground, true);
    frame->setStyleSheet(QStringLiteral(
        "QFrame#%1 {"
        "  background: %2;"
        "  border: 1px solid %3;"
        "  border-radius: 12px;"
        "}").arg(objectName, pal::surfaceCard().name(), pal::borderSpecular().name(QColor::HexArgb)));
    return frame;
}

inline bool matchResultEventMatchesQuery(const ResultEvent& ev, const QString& queryLower) {
    if (queryLower.isEmpty()) return true;
    if (ev.title.toLower().contains(queryLower) || ev.dateLocation.toLower().contains(queryLower)) {
        return true;
    }
    for (const auto& m : ev.matches) {
        if (m.winner.toLower().contains(queryLower) ||
            m.loser.toLower().contains(queryLower) ||
            m.division.toLower().contains(queryLower)) {
            return true;
        }
    }
    return false;
}

inline bool matchResultRowMatchesQuery(const ResultEvent& ev, const MatchResult& m, const QString& queryLower) {
    if (queryLower.isEmpty()) return true;
    return ev.title.toLower().contains(queryLower) ||
           m.winner.toLower().contains(queryLower) ||
           m.loser.toLower().contains(queryLower) ||
           m.division.toLower().contains(queryLower);
}

} // namespace evw::results_ui
