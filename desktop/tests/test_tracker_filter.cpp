#include "web/PlayerScriptsBridge.h"
#include "web/PlayerScriptsScrapers.h"
#include "web/TrackerFilter.h"

#include <QStringList>
#include <iostream>

#define ASSERT_TRUE(cond)                                                          \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::cerr << "FAIL at line " << __LINE__ << ": " #cond << "\n";        \
            return 1;                                                              \
        }                                                                          \
    } while (0)

int main() {
    // 1. matchesHostOrSubdomain: exact, subdomain, multi-level, rejects suffix spoofing
    ASSERT_TRUE(evw::matchesHostOrSubdomain(QStringLiteral("evwsports.com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(evw::matchesHostOrSubdomain(QStringLiteral("live.evwsports.com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(evw::matchesHostOrSubdomain(QStringLiteral("a.b.evwsports.com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(!evw::matchesHostOrSubdomain(QStringLiteral("evil-evwsports.com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(!evw::matchesHostOrSubdomain(QStringLiteral("notevwsports.com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(!evw::matchesHostOrSubdomain(QStringLiteral(".com"), QLatin1String("evwsports.com")));
    ASSERT_TRUE(!evw::matchesHostOrSubdomain(QString(), QLatin1String("evwsports.com")));

    // 2. isProtectedPortalHost: EVW, Kiswe, Stripe, Google OAuth (case-insensitive, trimmed), rejects spoofs
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("live.evwsports.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("  LIVE.EVWSPORTS.COM  ")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("evwsports.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("kiswe.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("stream.eu.kiswe.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("stripe.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("js.stripe.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("checkout.stripe.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("accounts.google.com")));
    ASSERT_TRUE(evw::isProtectedPortalHost(QStringLiteral("  SUB.ACCOUNTS.GOOGLE.COM  ")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QStringLiteral("evil-evwsports.com")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QStringLiteral("fakekiswe.com")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QStringLiteral("notstripe.com")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QStringLiteral("google.com")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QStringLiteral("evilaccounts.google.com")));
    ASSERT_TRUE(!evw::isProtectedPortalHost(QString()));

    // 3. isTrustedMediaPermissionHost: only EVW + Kiswe (not Stripe or third parties)
    ASSERT_TRUE(evw::isTrustedMediaPermissionHost(QStringLiteral("live.evwsports.com")));
    ASSERT_TRUE(evw::isTrustedMediaPermissionHost(QStringLiteral("evwsports.com")));
    ASSERT_TRUE(evw::isTrustedMediaPermissionHost(QStringLiteral("player.kiswe.com")));
    ASSERT_TRUE(!evw::isTrustedMediaPermissionHost(QStringLiteral("stripe.com")));
    ASSERT_TRUE(!evw::isTrustedMediaPermissionHost(QStringLiteral("evil-evwsports.com")));
    ASSERT_TRUE(!evw::isTrustedMediaPermissionHost(QStringLiteral("google-analytics.com")));
    ASSERT_TRUE(!evw::isTrustedMediaPermissionHost(QString()));

    // 4. isGoogleOAuthHost
    ASSERT_TRUE(evw::isGoogleOAuthHost(QStringLiteral("accounts.google.com")));
    ASSERT_TRUE(evw::isGoogleOAuthHost(QStringLiteral("  ACCOUNTS.GOOGLE.COM ")));
    ASSERT_TRUE(evw::isGoogleOAuthHost(QStringLiteral("sub.accounts.google.com")));
    ASSERT_TRUE(!evw::isGoogleOAuthHost(QStringLiteral("google.com")));
    ASSERT_TRUE(!evw::isGoogleOAuthHost(QStringLiteral("evilaccounts.google.com")));
    ASSERT_TRUE(!evw::isGoogleOAuthHost(QString()));

    // 5. shouldBlockTrackerHost: blocks known trackers & subdomains
    const QStringList blockedSamples = {
        QStringLiteral("tidio.co"),
        QStringLiteral("code.tidio.co"),
        QStringLiteral("google-analytics.com"),
        QStringLiteral("www.google-analytics.com"),
        QStringLiteral("GOOGLETAGMANAGER.COM"),
        QStringLiteral("ad.doubleclick.net"),
        QStringLiteral("connect.facebook.net"),
        QStringLiteral("static.hotjar.com"),
        QStringLiteral("www.clarity.ms"),
        QStringLiteral("static.zdassets.com"),
        QStringLiteral("v2.zopim.com"),
        QStringLiteral("cdn.cookie-script.com"),
        QStringLiteral("o1234.ingest.sentry.io"),
        QStringLiteral("widget.intercom.io"),
        QStringLiteral("api.segment.io"),
        QStringLiteral("api.mixpanel.com"),
        QStringLiteral("api2.amplitude.com"),
        QStringLiteral("js.hubspot.com"),
        QStringLiteral("cdn.onesignal.com"),
        QStringLiteral("edge.fullstory.com"),
        QStringLiteral("bam.nr-data.newrelic.com"),
        QStringLiteral("  zendesk.com  "),
    };
    for (const QString& host : blockedSamples) {
        ASSERT_TRUE(evw::shouldBlockTrackerHost(host));
    }

    // 6. shouldBlockTrackerHost: NEVER blocks auth, payment, portal, or video CDN hosts
    const QStringList allowedSamples = {
        QString(),
        QStringLiteral("   "),
        QStringLiteral("live.evwsports.com"),
        QStringLiteral("evwsports.com"),
        QStringLiteral("api.evwsports.com"),
        QStringLiteral("kiswe.com"),
        QStringLiteral("cdn.kiswe.com"),
        QStringLiteral("auth.kiswe.com"),
        QStringLiteral("stripe.com"),
        QStringLiteral("js.stripe.com"),
        QStringLiteral("checkout.stripe.com"),
        QStringLiteral("accounts.google.com"),
        QStringLiteral("d12345.cloudfront.net"),
        QStringLiteral("live-hls.akamaized.net"),
        QStringLiteral("stream.fastly.net"),
        QStringLiteral("cdn.bitmovin.com"),
        QStringLiteral("sentry.io.evwsports.com"), // Protected EVW subdomain wins
        QStringLiteral("not-sentry.io"),           // Must not partial-suffix-match
        QStringLiteral("mytidio.co"),
    };
    for (const QString& host : allowedSamples) {
        ASSERT_TRUE(!evw::shouldBlockTrackerHost(host));
    }

    // 7. PlayerScripts split composition sanity checks (pure QString, no WebEngine required)
    const QString scrapers = evw::playerEnhancerScrapersJs();
    const QString bridge = evw::playerEnhancerBridgeJs();
    const QString combined = scrapers + bridge;
    ASSERT_TRUE(!scrapers.isEmpty());
    ASSERT_TRUE(!bridge.isEmpty());
    ASSERT_TRUE(combined.trimmed().startsWith(QLatin1String("(function() {")));
    ASSERT_TRUE(combined.trimmed().endsWith(QLatin1String("})();")));
    ASSERT_TRUE(combined.contains(QLatin1String("window.__evwLiteInstalled")));
    ASSERT_TRUE(combined.contains(QLatin1String("window.__evwBridge")));
    ASSERT_TRUE(combined.contains(QLatin1String("scrapeCatalog()")));
    ASSERT_TRUE(combined.contains(QLatin1String("scrapePlayerState()")));
    ASSERT_TRUE(combined.contains(QLatin1String("scrapeDialogState()")));
    ASSERT_TRUE(combined.contains(QLatin1String("snapshotIfChanged()")));
    ASSERT_TRUE(combined.contains(QLatin1String("playerSnapshotIfChanged()")));
    ASSERT_TRUE(combined.contains(QLatin1String("resetSnapshotCache()")));
    ASSERT_TRUE(combined.contains(QLatin1String("evwlite-player-only")));
    ASSERT_TRUE(scrapers.contains(QLatin1String("const docs = allDocs();")));
    ASSERT_TRUE(scrapers.contains(QLatin1String("getTheoPlayer(docs)")));
    ASSERT_TRUE(scrapers.contains(QLatin1String("getTimelineInfo(v, tp, docs)")));
    ASSERT_TRUE(!scrapers.contains(QLatin1String("img.loading = 'eager'")));
    ASSERT_TRUE(scrapers.contains(QLatin1String("expandedReadMoreBtns")));
    ASSERT_TRUE(bridge.contains(QLatin1String("const target = getTheoPlayer() || v;")));
    ASSERT_TRUE(bridge.contains(QLatin1String("target.playbackRate")));
    ASSERT_TRUE(bridge.contains(QLatin1String("playerStateKey(")));
    ASSERT_TRUE(bridge.contains(QLatin1String("ensurePlayerDirtyHooks(")));
    // Regression test: non-10s seekBy (e.g. +30s/-30s/+5s/-5s) must use direct time-slider seekTo
    // before falling back to multi-step 10s skip-button clicks.
    const qsizetype seekByPos = bridge.indexOf(QLatin1String("seekBy(delta)"));
    ASSERT_TRUE(seekByPos > 0);
    const qsizetype exactTenPos = bridge.indexOf(QLatin1String("Math.abs(delta) === 10"), seekByPos);
    const qsizetype directSliderPos = bridge.indexOf(QLatin1String("if (info.duration > 0 && findTimeSlider())"), seekByPos);
    const qsizetype multiStepPos = bridge.indexOf(QLatin1String("Math.round(Math.abs(delta) / 10)"), seekByPos);
    ASSERT_TRUE(exactTenPos > seekByPos);
    ASSERT_TRUE(directSliderPos > exactTenPos);
    ASSERT_TRUE(multiStepPos > directSliderPos);
    ASSERT_TRUE(scrapers.contains(QLatin1String("getBitmovinPlayer(")));
    ASSERT_TRUE(scrapers.contains(QLatin1String("Math.round(rect.left + rect.width * clamped)")));
    ASSERT_TRUE(bridge.contains(QLatin1String("bp.seek(bpTarget)")));

    std::cout << "All EVWLite desktop tracker filter & player script tests passed!\n";
    return 0;
}
