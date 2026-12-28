#include <QApplication>
#include <QCoreApplication>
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
    for(int i = 0; i < 3; ++i) {
        ResolvedMatchMetadata m;
        m.title = "Match " + QString::number(i);
        m.hasResult = (i == 0);
        m.athleteA.displayName = "A";
        m.athleteB.displayName = "B";
        matches.append(m);
    }

    MatchDetailModal* modal = MatchDetailModal::open(&host, &repo, matches, 0, true);
    ASSERT_TRUE(modal != nullptr);
    QCoreApplication::processEvents();

    modal->showIndex(1);
    QCoreApplication::processEvents();
    host.resize(800, 600);
    QCoreApplication::processEvents();

    modal->showIndex(2);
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
