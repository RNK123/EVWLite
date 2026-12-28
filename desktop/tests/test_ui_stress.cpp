#include <QApplication>
#include <QCoreApplication>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QVector>
#include <QWidget>
#include <iostream>

#include "ui/EventNativeWidget.h"
#include "ui/MatchDetailModal.h"
#include "data/EvwRepository.h"
#include "model/EvwModels.h"

#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        std::cerr << "Assertion failed: " << #cond << " at line " << __LINE__ << std::endl; \
        return 1; \
    } \
} while(0)

using namespace evw;

int testEventNativeWidgetSetIncludedMatchesStress() {
    EvwRepository repo;
    QWidget host;
    host.resize(1100, 700);

    EventNativeWidget* widget = new EventNativeWidget(&repo, &host);
    widget->resize(1100, 700);

    PortalTile tile;
    tile.title = "East vs West 28";
    tile.subtitle = "Dec 19, 2026";
    
    PortalDialogState dialog;
    dialog.title = "East vs West 28";
    dialog.description = "Dec 19, 2026";
    dialog.actions = { {0, "Watch Now", "ppv"}, {1, "Tickets", "link"} };

    widget->setState(tile, dialog, true);
    host.show();
    QCoreApplication::processEvents();

    QVector<Matchup> twelveMatches;
    for(int i = 0; i < 12; ++i) {
        twelveMatches.append({
            "Match " + QString::number(i),
            "", "Main Card", "Right Arm · +115 kg · World Title",
            "Right", "Super Heavyweight", "World Title", 
            i, "Athlete A", "Athlete B"
        });
    }

    QVector<Matchup> threeMatches;
    for(int i = 0; i < 3; ++i) {
        threeMatches.append({
            "Extra " + QString::number(i),
            "", "Extended", "Sub", 
            "Left", "Middleweight", "", 
            i, "Athlete C", "Athlete D"
        });
    }

    for(int i = 0; i < 30; ++i) {
        widget->setIncludedMatches(MatchTier::Main, twelveMatches);
        
        host.resize(1280, 760);
        QCoreApplication::processEvents();
        
        host.resize(520, 700);
        QCoreApplication::processEvents();
        
        host.resize(900, 700);
        QCoreApplication::processEvents();

        widget->setIncludedMatches(MatchTier::Extended, threeMatches);
        widget->setIncludedMatches(MatchTier::Main, {});
        QCoreApplication::processEvents();
    }

    ASSERT_TRUE(widget->findChildren<QWidget*>().size() > 0);
    
    widget->deleteLater();
    QCoreApplication::processEvents();
    return 0;
}

int testMatchDetailModalLifecycleAndNavigation() {
    EvwRepository repo;
    QWidget host;
    host.resize(1000, 720);
    host.show();

    QVector<ResolvedMatchMetadata> matches;
    
    auto makeH2h = [](const QString& ev, const QString& w, const QString& l, bool cur) {
        HeadToHeadEntry h;
        h.eventTitle = ev;
        h.winner = w;
        h.loser = l;
        h.score = QStringLiteral("3-0");
        h.division = QStringLiteral("Right Arm Super Heavyweight");
        h.isCurrentEvent = cur;
        return h;
    };

    // Match 0
    ResolvedMatchMetadata m0;
    m0.eventTitle = QStringLiteral("EVW28");
    m0.title = QStringLiteral("Devon Larratt vs Kamil Jablonski");
    m0.hasResult = true;
    m0.winner = QStringLiteral("Devon Larratt");
    m0.loser = QStringLiteral("Kamil Jablonski");
    m0.score = QStringLiteral("4-0");
    m0.notes = QStringLiteral("Long match note");
    m0.athleteA.displayName = QStringLiteral("Devon Larratt");
    m0.athleteA.careerWins = 18;
    m0.athleteA.careerLosses = 5;
    m0.athleteB.displayName = QStringLiteral("Kamil Jablonski");
    m0.athleteB.careerWins = 6;
    m0.athleteB.careerLosses = 7;
    m0.headToHead = {makeH2h(QStringLiteral("EVW28"), m0.winner, m0.loser, true)};
    matches.append(m0);

    // Match 1
    ResolvedMatchMetadata m1;
    m1.eventTitle = QStringLiteral("EVW28");
    m1.title = QStringLiteral("Artyom Morozov vs Georgi Tsvetkov");
    m1.hasResult = false;
    m1.athleteA.displayName = QStringLiteral("Artyom Morozov");
    m1.athleteB.displayName = QStringLiteral("Georgi Tsvetkov");
    m1.headToHead = {
        makeH2h(QStringLiteral("East vs West 8"), QStringLiteral("Georgi Tsvetkov"), QStringLiteral("Artyom Morozov"), false),
        makeH2h(QStringLiteral("EVW28"), QStringLiteral("Georgi Tsvetkov"), QStringLiteral("Artyom Morozov"), true)
    };
    matches.append(m1);

    // Match 2
    ResolvedMatchMetadata m2;
    m2.eventTitle = QStringLiteral("EVW28");
    m2.title = QStringLiteral("Match 2");
    m2.hasResult = true;
    m2.winner = QStringLiteral("Athlete A");
    m2.loser = QStringLiteral("Athlete B");
    m2.athleteA.displayName = QStringLiteral("Athlete A");
    m2.athleteB.displayName = QStringLiteral("Athlete B");
    matches.append(m2);

    MatchDetailModal* modal = MatchDetailModal::open(&host, &repo, matches, 0, true);
    ASSERT_TRUE(modal != nullptr);
    QCoreApplication::processEvents();

    auto findNavBtn = [&](const char* role) -> QPushButton* {
        for (auto* btn : modal->findChildren<QPushButton*>()) {
            if (btn->property("navRole").toString() == QLatin1String(role)) return btn;
        }
        return nullptr;
    };
    auto hasForbiddenH2hLabel = [&]() -> bool {
        for (auto* l : modal->findChildren<QLabel*>()) {
            const QString text = l->text().toUpper();
            if (text.contains(QStringLiteral("FACE-")) || text.contains(QStringLiteral("H2H"))) return true;
        }
        return false;
    };
    auto hasLabelContaining = [&](const QString& needle) -> bool {
        for (auto* l : modal->findChildren<QLabel*>()) {
            if (l->text().contains(needle)) return true;
        }
        return false;
    };

    QFrame* card = modal->findChild<QFrame*>(QStringLiteral("MatchModalCard"));
    QPushButton* prev0 = findNavBtn("prev");
    QPushButton* next0 = findNavBtn("next");
    ASSERT_TRUE(card != nullptr && prev0 != nullptr && next0 != nullptr);
    ASSERT_TRUE(!hasForbiddenH2hLabel());
    ASSERT_TRUE(hasLabelContaining(QStringLiteral("17V - 5D")));
    ASSERT_TRUE(hasLabelContaining(QStringLiteral("6V - 6D")));

    const QRect cardRect0 = card->geometry();
    const QPoint prevPos0 = prev0->mapTo(modal, QPoint(0, 0));
    const QPoint nextPos0 = next0->mapTo(modal, QPoint(0, 0));

    for (int idx : {1, 2}) {
        modal->showIndex(idx);
        QCoreApplication::processEvents();
        QPushButton* curPrev = findNavBtn("prev");
        QPushButton* curNext = findNavBtn("next");
        ASSERT_TRUE(curPrev != nullptr && curNext != nullptr);
        ASSERT_TRUE(card->geometry() == cardRect0);
        ASSERT_TRUE(curPrev->mapTo(modal, QPoint(0, 0)) == prevPos0);
        ASSERT_TRUE(curNext->mapTo(modal, QPoint(0, 0)) == nextPos0);
        ASSERT_TRUE(!hasForbiddenH2hLabel());
    }

    host.resize(800, 600);
    QCoreApplication::processEvents();
    host.resize(1200, 800);
    QCoreApplication::processEvents();

    modal->showIndex(0);
    QCoreApplication::processEvents();

    modal->closeModal();
    QCoreApplication::processEvents();

    return 0;
}

int main(int argc, char *argv[]) {
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    
    QTemporaryDir cacheDir;
    qputenv("XDG_CACHE_HOME", cacheDir.path().toLocal8Bit());

    QApplication app(argc, argv);

    int result = 0;
    
    result |= testEventNativeWidgetSetIncludedMatchesStress();
    result |= testMatchDetailModalLifecycleAndNavigation();

    return result;
}
