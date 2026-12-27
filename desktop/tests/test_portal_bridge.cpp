#include "data/EvwParsers.h"
#include "ui/Motion.h"
#include "ui/PortalBridgeHelpers.h"
#include "ui/PortalCatalogHelpers.h"
#include "ui/UiFormatters.h"

#include <QApplication>
#include <QJsonDocument>
#include <QWidget>
#include <iostream>

#define ASSERT_TRUE(cond)                                                          \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << "FAIL at line " << __LINE__ << ": " #cond << "\n";        \
            return 1;                                                              \
        }                                                                          \
    } while (0)

namespace {

QJsonObject parseObj(const char* raw) {
    return QJsonDocument::fromJson(QByteArray(raw)).object();
}

} // namespace

int main(int argc, char** argv) {
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QApplication app(argc, argv);

    // 1. parsePortalCatalogJson: full payload + defaultLoading fallback
    const auto catObj = parseObj(R"JSON({
        "loggedIn": true,
        "authKnown": true,
        "hasSignInModal": false,
        "loading": false,
        "sections": [
            {
                "title": "Replays",
                "tiles": [
                    {
                        "sectionIdx": 0,
                        "tileIdx": 1,
                        "title": "East vs West 28 - Main Card",
                        "subtitle": "Dec 19, 2026",
                        "duration": "4:12:00",
                        "thumbnailUrl": "https://cdn.example/evw28.jpg",
                        "progress": 0.42
                    }
                ]
            }
        ]
    })JSON");
    const evw::PortalCatalog cat = evw::parsePortalCatalogJson(catObj, true);
    ASSERT_TRUE(cat.loggedIn);
    ASSERT_TRUE(cat.authKnown);
    ASSERT_TRUE(!cat.hasSignInModal);
    ASSERT_TRUE(!cat.loading);
    ASSERT_TRUE(cat.sections.size() == 1);
    ASSERT_TRUE(cat.sections[0].title == QLatin1String("Replays"));
    ASSERT_TRUE(cat.sections[0].tiles.size() == 1);
    ASSERT_TRUE(cat.sections[0].tiles[0].sectionIdx == 0);
    ASSERT_TRUE(cat.sections[0].tiles[0].tileIdx == 1);
    ASSERT_TRUE(cat.sections[0].tiles[0].title == QLatin1String("East vs West 28 - Main Card"));
    ASSERT_TRUE(cat.sections[0].tiles[0].duration == QLatin1String("4:12:00"));
    ASSERT_TRUE(cat.sections[0].tiles[0].progress > 0.41 && cat.sections[0].tiles[0].progress < 0.43);

    // Omitted "loading" falls back to defaultLoading
    const evw::PortalCatalog emptyLoadingTrue = evw::parsePortalCatalogJson(QJsonObject{}, true);
    const evw::PortalCatalog emptyLoadingFalse = evw::parsePortalCatalogJson(QJsonObject{}, false);
    ASSERT_TRUE(emptyLoadingTrue.loading);
    ASSERT_TRUE(!emptyLoadingFalse.loading);
    ASSERT_TRUE(emptyLoadingTrue.sections.isEmpty());

    // 2. effectiveCatalogSignature: deterministic, rounds progress to integer %, includes hasSignInModal
    evw::PortalCatalog catCopy = cat;
    catCopy.sections[0].tiles[0].progress = 0.424; // rounds to 42 just like 0.42
    ASSERT_TRUE(evw::effectiveCatalogSignature(cat) == evw::effectiveCatalogSignature(catCopy));

    catCopy.hasSignInModal = !cat.hasSignInModal;
    ASSERT_TRUE(evw::effectiveCatalogSignature(cat) != evw::effectiveCatalogSignature(catCopy));
    catCopy.hasSignInModal = cat.hasSignInModal;

    catCopy.sections[0].tiles[0].progress = 0.43; // integer % changed -> signature changes
    ASSERT_TRUE(evw::effectiveCatalogSignature(cat) != evw::effectiveCatalogSignature(catCopy));

    evw::PortalCatalog catAuthDiff = cat;
    catAuthDiff.loggedIn = false;
    ASSERT_TRUE(evw::effectiveCatalogSignature(cat) != evw::effectiveCatalogSignature(catAuthDiff));

    // 3. parsePortalDialogJson
    const auto dlgObj = parseObj(R"JSON({
        "open": true,
        "title": "EVW 28",
        "description": "Supermatch card",
        "imageUrl": "https://cdn.example/poster.jpg",
        "actions": [
            {"index": 0, "label": "Watch Now", "kind": "watch"},
            {"index": 1, "label": "Buy Ticket", "kind": "buy"}
        ]
    })JSON");
    const evw::PortalDialogState dlg = evw::parsePortalDialogJson(dlgObj);
    ASSERT_TRUE(dlg.open);
    ASSERT_TRUE(dlg.title == QLatin1String("EVW 28"));
    ASSERT_TRUE(dlg.description == QLatin1String("Supermatch card"));
    ASSERT_TRUE(dlg.imageUrl == QLatin1String("https://cdn.example/poster.jpg"));
    ASSERT_TRUE(dlg.actions.size() == 2);
    ASSERT_TRUE(dlg.actions[0].index == 0 && dlg.actions[0].kind == QLatin1String("watch"));
    ASSERT_TRUE(dlg.actions[1].index == 1 && dlg.actions[1].label == QLatin1String("Buy Ticket"));

    const evw::PortalDialogState closedDlg = evw::parsePortalDialogJson(QJsonObject{});
    ASSERT_TRUE(!closedDlg.open);
    ASSERT_TRUE(closedDlg.actions.isEmpty());

    // 4. parsePlayerStateJson: defaults & volume clamping
    const evw::PlayerState defState = evw::parsePlayerStateJson(QJsonObject{});
    ASSERT_TRUE(!defState.hasVideo);
    ASSERT_TRUE(defState.paused);
    ASSERT_TRUE(defState.volume == 1.0);
    ASSERT_TRUE(defState.playbackRate == 1.0);

    const evw::PlayerState highVol = evw::parsePlayerStateJson(parseObj(R"JSON({
        "hasVideo": true, "paused": false, "buffering": true,
        "currentTime": 125.5, "duration": 3600.0, "isLive": false,
        "muted": false, "volume": 2.5, "playbackRate": 1.25,
        "videoHeight": 1080, "errorMessage": ""
    })JSON"));
    ASSERT_TRUE(highVol.hasVideo);
    ASSERT_TRUE(!highVol.paused);
    ASSERT_TRUE(highVol.buffering);
    ASSERT_TRUE(highVol.volume == 1.0);
    ASSERT_TRUE(highVol.playbackRate == 1.25);
    ASSERT_TRUE(highVol.videoHeight == 1080);

    const evw::PlayerState negVol = evw::parsePlayerStateJson(parseObj(R"JSON({"volume": -0.75})JSON"));
    ASSERT_TRUE(negVol.volume == 0.0);

    // 5. hasPlayerStateChanged: detects real changes, suppresses sub-threshold jitter
    evw::PlayerState jitter = highVol;
    jitter.currentTime = 125.60; // same 0.25s bucket as 125.5 (int(125.5*4)==502, int(125.6*4)==502)
    jitter.duration = 3600.9;    // same whole second
    jitter.volume = 0.999;       // wait: int(1.0*100)==100 vs int(0.999*100)==99 -> keep volume identical here
    jitter.volume = 1.0;
    ASSERT_TRUE(!evw::hasPlayerStateChanged(highVol, jitter));

    jitter.currentTime = 125.80; // next 0.25s bucket (503 != 502)
    ASSERT_TRUE(evw::hasPlayerStateChanged(highVol, jitter));

    evw::PlayerState rateDiff = highVol;
    rateDiff.playbackRate = 1.5;
    ASSERT_TRUE(evw::hasPlayerStateChanged(highVol, rateDiff));

    evw::PlayerState errDiff = highVol;
    errDiff.errorMessage = QStringLiteral("Stream offline");
    ASSERT_TRUE(evw::hasPlayerStateChanged(highVol, errDiff));

    // 6. Standalone UiFormatters.h edge cases
    ASSERT_TRUE(evw::localizePortalActionLabel(QString(), QStringLiteral("watch")) == QStringLiteral("Regarder"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Subscribe"), QStringLiteral("other")) == QStringLiteral("S'abonner"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Share"), QStringLiteral("other")) == QStringLiteral("Partager"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Create Account"), QStringLiteral("other")) == QStringLiteral("Créer un compte"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Continue Watching"), QStringLiteral("watch")) == QStringLiteral("Reprendre"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("Watch Replay"), QStringLiteral("watch")) == QStringLiteral("Regarder le replay"));
    ASSERT_TRUE(evw::localizePortalActionLabel(QStringLiteral("  Custom CTA  "), QStringLiteral("other")) == QStringLiteral("Custom CTA"));

    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("« Devon » Larratt")) == QLatin1String("DL"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("A")) == QLatin1String("A"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("Devon \"No Limits\" Larratt")) == QLatin1String("DL"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("Levan")) == QLatin1String("LE"));
    ASSERT_TRUE(evw::athleteInitials(QStringLiteral("   ")) == QLatin1String("?"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Femme Middleweight")) == QStringLiteral("Femme Middleweight · 70 kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("Super Heavyweight")) == QStringLiteral("Super Heavyweight · 115+ kg"));
    ASSERT_TRUE(evw::formatDivisionWithWeight(QStringLiteral("95 kg Right")) == QStringLiteral("95 kg Right"));

    // cleanDateSubtitle edge cases
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("  · Dec 19, 2026 17:00Z UTC ·  ")) == QStringLiteral("Dec 19, 2026 17:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 17:00:00 UTC · · Istanbul")) == QStringLiteral("Dec 19, 2026 17:00:00 · Istanbul"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("Dec 19, 2026 17:00 GMT")) == QStringLiteral("Dec 19, 2026 17:00"));
    ASSERT_TRUE(evw::cleanDateSubtitle(QStringLiteral("· | •")) == QString());

    // normalizeAthleteName ASCII + Unicode fast/slow paths
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("  Devon   Larratt!  ")) == QStringLiteral("devon larratt"));
    ASSERT_TRUE(evw::normalizeAthleteName(QStringLiteral("Barbora Bajčiová")) == QStringLiteral("barbora bajciova"));

    // 7. New PortalBridgeHelpers regressions: hasSignInModal, progress/time clamp, videoHeight threshold
    evw::PortalCatalog modalCat;
    modalCat.authKnown = true;
    modalCat.loggedIn = false;
    modalCat.hasSignInModal = false;
    const QString sigNoModal = evw::effectiveCatalogSignature(modalCat);
    modalCat.hasSignInModal = true;
    ASSERT_TRUE(evw::effectiveCatalogSignature(modalCat) != sigNoModal);

    const evw::PortalCatalog clampCat = evw::parsePortalCatalogJson(
        parseObj(R"JSON({"sections":[{"title":"Replays","tiles":[{"title":"T","progress":2.5},{"title":"U","progress":-0.5}]}]})JSON"), false);
    ASSERT_TRUE(clampCat.sections[0].tiles[0].progress == 1.0);
    ASSERT_TRUE(clampCat.sections[0].tiles[1].progress == 0.0);

    const evw::PlayerState negTime = evw::parsePlayerStateJson(
        parseObj(R"JSON({"currentTime":-12.0,"duration":-5.0,"videoHeight":-100,"playbackRate":-1.0})JSON"));
    ASSERT_TRUE(negTime.currentTime == 0.0 && negTime.duration == 0.0);
    ASSERT_TRUE(negTime.videoHeight == 0 && negTime.playbackRate == 1.0);

    evw::PlayerState vhJitter = highVol;
    vhJitter.videoHeight = 1084; // delta 4 < 16 threshold
    ASSERT_TRUE(!evw::hasPlayerStateChanged(highVol, vhJitter));
    vhJitter.videoHeight = 720;  // delta 360 >= 16 threshold
    ASSERT_TRUE(evw::hasPlayerStateChanged(highVol, vhJitter));

    // 8. LIVE > UPCOMING > REPLAY tile classification (explicit LIVE keyword wins over non-empty duration)
    evw::PortalTile liveWithDur;
    liveWithDur.title = QStringLiteral("EVW 29 LIVE NOW");
    liveWithDur.duration = QStringLiteral("2:10:00");
    ASSERT_TRUE(evw::classifyPortalTile(liveWithDur, QStringLiteral("Replays")) == evw::TileKind::Live);

    evw::PortalTile upcomingTile;
    upcomingTile.title = QStringLiteral("EVW 29 Main Card");
    ASSERT_TRUE(evw::classifyPortalTile(upcomingTile, QStringLiteral("Upcoming Events")) == evw::TileKind::Upcoming);

    evw::PortalTile replayTile;
    replayTile.title = QStringLiteral("EVW 28 Main Card");
    replayTile.duration = QStringLiteral("3:45:12");
    ASSERT_TRUE(evw::classifyPortalTile(replayTile, QStringLiteral("Replays")) == evw::TileKind::Replay);
    ASSERT_TRUE(evw::tilePriorityRank(evw::TileKind::Live) < evw::tilePriorityRank(evw::TileKind::Upcoming));
    ASSERT_TRUE(evw::tilePriorityRank(evw::TileKind::Upcoming) < evw::tilePriorityRank(evw::TileKind::Replay));

    // 9. extractAviaHeroCssUrl HTTPS + evwsports.com host allowlist
    ASSERT_TRUE(evw::extractAviaHeroCssUrl(QStringLiteral(
        "<link rel='stylesheet' href='http://evwsports.com/wp-content/uploads/dynamic_avia/avia_posts_css/post-2009.css'>")).isEmpty());
    ASSERT_TRUE(evw::extractAviaHeroCssUrl(QStringLiteral(
        "<link rel='stylesheet' href='https://evil.example/dynamic_avia/avia_posts_css/post-2009.css'>")).isEmpty());
    ASSERT_TRUE(evw::extractAviaHeroCssUrl(QStringLiteral(
        "<link rel='stylesheet' href='https://not-evwsports.com/dynamic_avia/avia_posts_css/post-2009.css'>")).isEmpty());
    const QString okCss = evw::extractAviaHeroCssUrl(QStringLiteral(
        "<link rel='stylesheet' href='https://cdn.evwsports.com/wp-content/uploads/dynamic_avia/avia_posts_css/post-2009.css?ver=1'>"));
    ASSERT_TRUE(okCss.startsWith(QStringLiteral("https://cdn.evwsports.com/")));

    // 10. hasPortalDialogChanged field comparison
    evw::PortalDialogState d1{true, QStringLiteral("EVW 28"), QStringLiteral("Desc"), QStringLiteral("img"), {{0, QStringLiteral("Watch"), QStringLiteral("watch")}}};
    evw::PortalDialogState d2 = d1;
    ASSERT_TRUE(!evw::hasPortalDialogChanged(d1, d2));
    d2.actions[0].label = QStringLiteral("Buy");
    ASSERT_TRUE(evw::hasPortalDialogChanged(d1, d2));

    // 11. LivePulseBadge geometry regression
    evw::motion::LivePulseBadge badge;
    ASSERT_TRUE(badge.sizeHint().width() >= 50);
    ASSERT_TRUE(badge.sizeHint().height() == 22);
    ASSERT_TRUE(badge.minimumSizeHint().width() >= 50);
    ASSERT_TRUE(badge.minimumSizeHint().height() == 22);

    // 12. HoverGlowFilter cleanup on widget deletion
    auto* w = new QWidget();
    w->resize(120, 60);
    w->show();
    auto* filter = new evw::motion::HoverGlowFilter(w);
    Q_UNUSED(filter);
    const QWidget* rawPtr = w;
    ASSERT_TRUE(evw::motion::HoverGlowFilter::glowFor(rawPtr) == 0.0);

    // Entering hover on a visible widget advances glow within [0.0, 1.0].
    QEvent enterEvent(QEvent::Enter);
    QCoreApplication::sendEvent(w, &enterEvent);
    QElapsedTimer waitTimer;
    waitTimer.start();
    while (waitTimer.elapsed() < 400 &&
           evw::motion::HoverGlowFilter::glowFor(rawPtr) <= 0.0) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    const qreal glow = evw::motion::HoverGlowFilter::glowFor(rawPtr);
    ASSERT_TRUE(glow >= 0.0 && glow <= 1.0);
    ASSERT_TRUE(glow > 0.0);

    delete w;
    ASSERT_TRUE(evw::motion::HoverGlowFilter::glowFor(rawPtr) == 0.0);

    std::cout << "All EVWLite desktop portal bridge & formatter tests passed!\n";
    return 0;
}
