package com.evwlite.app

import com.evwlite.app.ui.PLAYBACK_RATES
import com.evwlite.app.ui.PORTAL_BRIDGE_ACTIONS_JS
import com.evwlite.app.ui.PORTAL_BRIDGE_JS
import com.evwlite.app.ui.PORTAL_BRIDGE_SCRAPERS_JS
import com.evwlite.app.ui.formatSpeedRate
import com.evwlite.app.ui.isGoogleOAuthHost
import com.evwlite.app.ui.isProtectedPortalHost
import com.evwlite.app.ui.isTrustedBridgeOriginHost
import com.evwlite.app.ui.isTrustedMediaPermissionHost
import com.evwlite.app.ui.matchupCountLabel
import com.evwlite.app.ui.matchesHostOrSubdomain
import com.evwlite.app.ui.seekFraction
import com.evwlite.app.ui.shouldBlockTrackerHost
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PortalHostFilterAndBridgeTest {

    @Test
    fun matchesHostOrSubdomainRejectsSuffixSpoofing() {
        assertTrue(matchesHostOrSubdomain("evwsports.com", "evwsports.com"))
        assertTrue(matchesHostOrSubdomain("live.evwsports.com", "evwsports.com"))
        assertTrue(matchesHostOrSubdomain("a.b.evwsports.com", "evwsports.com"))
        assertFalse(matchesHostOrSubdomain("evil-evwsports.com", "evwsports.com"))
        assertFalse(matchesHostOrSubdomain("notevwsports.com", "evwsports.com"))
        assertFalse(matchesHostOrSubdomain("", "evwsports.com"))
    }

    @Test
    fun protectedPortalAndMediaHostsCoverEvwKisweStripe() {
        assertTrue(isProtectedPortalHost("live.evwsports.com"))
        assertTrue(isProtectedPortalHost("  LIVE.EVWSPORTS.COM "))
        assertTrue(isProtectedPortalHost("evwsports.com"))
        assertTrue(isProtectedPortalHost("stream.kiswe.com"))
        assertTrue(isProtectedPortalHost("js.stripe.com"))
        assertTrue(isProtectedPortalHost("accounts.google.com"))
        assertFalse(isProtectedPortalHost("evil-evwsports.com"))
        assertFalse(isProtectedPortalHost("fakekiswe.com"))
        assertFalse(isProtectedPortalHost(""))

        assertTrue(isTrustedBridgeOriginHost("live.evwsports.com"))
        assertTrue(isTrustedBridgeOriginHost("player.kiswe.com"))
        assertFalse(isTrustedBridgeOriginHost("accounts.google.com"))
        assertFalse(isTrustedBridgeOriginHost("evil.example.com"))
        assertFalse(isTrustedBridgeOriginHost(null))
        assertFalse(isTrustedBridgeOriginHost(""))

        assertTrue(isTrustedMediaPermissionHost("live.evwsports.com"))
        assertTrue(isTrustedMediaPermissionHost("player.kiswe.com"))
        assertFalse(isTrustedMediaPermissionHost("stripe.com"))
        assertFalse(isTrustedMediaPermissionHost("evil-evwsports.com"))

        assertTrue(isGoogleOAuthHost("accounts.google.com"))
        assertTrue(isGoogleOAuthHost("sub.accounts.google.com"))
        assertFalse(isGoogleOAuthHost("google.com"))
        assertFalse(isGoogleOAuthHost("evilaccounts.google.com"))
    }

    @Test
    fun trackerFilterBlocksTrackersAndNeverBlocksPortalAuthPaymentOrVideo() {
        val blocked = listOf(
            "tidio.co",
            "code.tidio.co",
            "google-analytics.com",
            "www.google-analytics.com",
            "GOOGLETAGMANAGER.COM",
            "ad.doubleclick.net",
            "connect.facebook.net",
            "static.hotjar.com",
            "www.clarity.ms",
            "zendesk.com",
            "static.zdassets.com",
            "v2.zopim.com",
            "cdn.cookie-script.com",
            "o123.ingest.sentry.io",
            "widget.intercom.io",
            "api.segment.io",
            "api.mixpanel.com",
            "api2.amplitude.com",
            "js.hubspot.com",
            "cdn.onesignal.com",
            "edge.fullstory.com",
            "bam.nr-data.newrelic.com"
        )
        for (host in blocked) {
            assertTrue("Expected tracker host to be blocked: $host", shouldBlockTrackerHost(host))
        }

        val allowed = listOf(
            "",
            "   ",
            "live.evwsports.com",
            "evwsports.com",
            "api.evwsports.com",
            "kiswe.com",
            "cdn.kiswe.com",
            "auth.kiswe.com",
            "stripe.com",
            "js.stripe.com",
            "checkout.stripe.com",
            "accounts.google.com",
            "d12345.cloudfront.net",
            "live-hls.akamaized.net",
            "cdn.bitmovin.com",
            "sentry.io.evwsports.com",
            "not-sentry.io",
            "mytidio.co"
        )
        for (host in allowed) {
            assertFalse("Expected host to remain allowed: $host", shouldBlockTrackerHost(host))
        }
    }

    @Test
    fun portalBridgeScriptAssemblesValidIifeAndApi() {
        assertTrue(PORTAL_BRIDGE_SCRAPERS_JS.isNotBlank())
        assertTrue(PORTAL_BRIDGE_ACTIONS_JS.isNotBlank())
        val trimmed = PORTAL_BRIDGE_JS.trim()
        assertTrue(trimmed.startsWith("(function() {"))
        assertTrue(trimmed.endsWith("})();"))

        val expectedSymbols = listOf(
            "window.__evwBridgeInstalled",
            "if (window.__evwBridgeInstalled) return;",
            "initObserverTimeout",
            "stopInitObserver",
            "20000",
            "window.__evwBridge",
            "scrapeCatalog()",
            "scrapePlayerState()",
            "scrapeDialogState()",
            "openTile(",
            "openSignIn()",
            "goHome()",
            "playPause()",
            "seekTo(",
            "seekBy(",
            "setMuted(",
            "setRate(",
            "jumpToLive()",
            "setPollingPaused(",
            "installDomDirtyObserver()",
            "ensurePlayerDirtyHooks(",
            "if (!dlg) return false;",
            "bp.getMaxTimeShift()",
            "bp.timeShift(liveTarget)",
            "watchThrottleTimer",
            "evwlite-player-only",
            "evwlite-fit-cover"
        )
        for (sym in expectedSymbols) {
            assertTrue("Missing expected bridge symbol: $sym", PORTAL_BRIDGE_JS.contains(sym))
        }

        // Regression test: scrapers must NOT repeat the __evwBridgeInstalled early-return guard,
        // otherwise PORTAL_BRIDGE_JS immediately aborts before installing scrapers or window.__evwBridge.
        assertFalse(
            "PORTAL_BRIDGE_SCRAPERS_JS must not check or set __evwBridgeInstalled",
            PORTAL_BRIDGE_SCRAPERS_JS.contains("__evwBridgeInstalled")
        )
        assertEquals(
            "Duplicate __evwBridgeInstalled guard found in PORTAL_BRIDGE_JS",
            1,
            Regex("""if\s*\(\s*window\.__evwBridgeInstalled\s*\)\s*return;""").findAll(PORTAL_BRIDGE_JS).count()
        )
        assertEquals(
            1,
            Regex("""window\.__evwBridgeInstalled\s*=\s*true;""").findAll(PORTAL_BRIDGE_JS).count()
        )

        // Verify CPU/observer/dialog hardening markers are present
        assertTrue(PORTAL_BRIDGE_JS.contains("timeupdate"))
        assertTrue(PORTAL_BRIDGE_JS.contains("loadedmetadata"))
        assertTrue(PORTAL_BRIDGE_JS.contains("dataset.evwEager"))
        assertTrue(PORTAL_BRIDGE_JS.contains("withTickDocs"))
        assertTrue(PORTAL_BRIDGE_JS.contains("cancelRetryTimers"))
        assertTrue(PORTAL_BRIDGE_JS.contains("cancelTransientObservers"))
        assertTrue(PORTAL_BRIDGE_JS.contains("""input[type="password"]"""))
        assertTrue(PORTAL_BRIDGE_JS.contains("playerStateKey("))

        // Regression test: non-10s seekBy (e.g. +30s/-30s/+5s/-5s) must use direct time-slider seekTo
        // before falling back to multi-step 10s skip-button clicks.
        val seekByPos = PORTAL_BRIDGE_JS.indexOf("seekBy(delta)")
        assertTrue(seekByPos > 0)
        val exactTenPos = PORTAL_BRIDGE_JS.indexOf("Math.abs(delta) === 10", seekByPos)
        val directSliderPos = PORTAL_BRIDGE_JS.indexOf("if (info.duration > 0 && findTimeSlider())", seekByPos)
        val multiStepPos = PORTAL_BRIDGE_JS.indexOf("Math.round(Math.abs(delta) / 10)", seekByPos)
        assertTrue(exactTenPos > seekByPos)
        assertTrue(directSliderPos > exactTenPos)
        assertTrue(multiStepPos > directSliderPos)
        assertTrue(PORTAL_BRIDGE_JS.contains("getBitmovinPlayer("))
        assertTrue(PORTAL_BRIDGE_JS.contains("Math.round(rect.left + rect.width * clamped)"))
        assertTrue(PORTAL_BRIDGE_JS.contains("bp.seek(bpTarget)"))
    }

    @Test
    fun hudSpeedFormatterSeekFractionAndMatchupLabels() {
        assertEquals(listOf(0.5, 0.75, 1.0, 1.25, 1.5, 2.0), PLAYBACK_RATES)
        assertEquals("0.5x", formatSpeedRate(0.5))
        assertEquals("0.75x", formatSpeedRate(0.75))
        assertEquals("1x", formatSpeedRate(1.0))
        assertEquals("1.25x", formatSpeedRate(1.25))
        assertEquals("2x", formatSpeedRate(2.0))

        assertEquals(0f, seekFraction(0f, 200, 10f), 1e-4f)
        assertEquals(0f, seekFraction(10f, 200, 10f), 1e-4f)
        assertEquals(0.5f, seekFraction(100f, 200, 10f), 1e-4f)
        assertEquals(1f, seekFraction(190f, 200, 10f), 1e-4f)
        assertEquals(1f, seekFraction(250f, 200, 10f), 1e-4f)
        assertEquals(0f, seekFraction(5f, 0, 10f), 1e-4f)

        assertEquals("0 combats", matchupCountLabel(0))
        assertEquals("1 combat", matchupCountLabel(1))
        assertEquals("8 combats", matchupCountLabel(8))
    }

    @Test
    fun trailingDotFqdnHostsHandledCleanly() {
        assertTrue(shouldBlockTrackerHost("tidio.co."))
        assertTrue(shouldBlockTrackerHost("cdn.tidio.co.."))
        assertFalse(shouldBlockTrackerHost("live.evwsports.com."))
        assertFalse(shouldBlockTrackerHost("accounts.google.com."))
        assertFalse(shouldBlockTrackerHost("."))
    }

    @Test
    fun portalTileStatusChecksExplicitAndLiveBeforeDuration() {
        val T = com.evwlite.app.ui.TileStatus::class.java
        assertEquals(com.evwlite.app.ui.TileStatus.LIVE, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 0, "Old", duration = "1:20:00", status = "live")))
        assertEquals(com.evwlite.app.ui.TileStatus.UPCOMING, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 1, "EVW 29 Live", status = " upcoming ")))
        assertEquals(com.evwlite.app.ui.TileStatus.REPLAY, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 2, "EVW 28 Live Now", status = "REPLAY")))
        assertEquals(com.evwlite.app.ui.TileStatus.LIVE, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 3, "EVW 29", subtitle = "LIVE NOW", duration = "0:42:10")))
        assertEquals(com.evwlite.app.ui.TileStatus.LIVE, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 4, "EVW 29 En Direct", duration = "0:15:00")))
        assertEquals(com.evwlite.app.ui.TileStatus.REPLAY, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 5, "EVW 28", duration = "2:15:00")))
        assertEquals(com.evwlite.app.ui.TileStatus.UPCOMING, com.evwlite.app.ui.portalTileStatus(com.evwlite.app.model.PortalTile(0, 6, "EVW 29", subtitle = "Jan 27, 2027")))
        assertTrue(T.isEnum)
    }

    @Test
    fun pickFeaturedTileAndHoistPrioritizeLiveUpcomingReplay() {
        val replay = com.evwlite.app.model.PortalTile(0, 0, "EVW 28 Replay", duration = "2:10:00")
        val replay2 = com.evwlite.app.model.PortalTile(0, 1, "EVW 27 Replay", duration = "1:50:00")
        val upcoming = com.evwlite.app.model.PortalTile(0, 2, "EVW 29", subtitle = "Jan 27, 2027")
        val live = com.evwlite.app.model.PortalTile(0, 3, "EVW 29 Live", subtitle = "LIVE NOW", duration = "0:25:00")
        val sec = com.evwlite.app.model.PortalSection("Events", listOf(replay, replay2, upcoming, live))
        assertEquals(live, com.evwlite.app.ui.pickFeaturedTile(listOf(sec)))
        assertEquals(upcoming, com.evwlite.app.ui.pickFeaturedTile(listOf(sec.copy(tiles = listOf(replay, replay2, upcoming)))))
        assertEquals(replay, com.evwlite.app.ui.pickFeaturedTile(listOf(sec.copy(tiles = listOf(replay, replay2)))))
        assertEquals(listOf(live, upcoming, replay, replay2), com.evwlite.app.ui.hoistTilesByStatus(sec.tiles))
    }

    @Test
    fun bridgeScriptExtractsTileStatusAndUses2800msIdlePoll() {
        assertTrue(PORTAL_BRIDGE_JS.contains("inferTileStatus("))
        assertTrue(PORTAL_BRIDGE_JS.contains("UPCOMING_STATUS_RE"))
        assertTrue(PORTAL_BRIDGE_JS.contains("domMutationTimer"))
        assertTrue(PORTAL_BRIDGE_JS.contains("isLaunching ? 250 : 2800"))
        assertFalse(PORTAL_BRIDGE_JS.contains("isLaunching ? 250 : 1200"))
    }

    @Test
    fun shouldPausePollingTruthTable() {
        assertFalse(com.evwlite.app.ui.shouldPausePolling(hostPaused = false, tabVisible = true))
        assertTrue(com.evwlite.app.ui.shouldPausePolling(hostPaused = false, tabVisible = false))
        assertTrue(com.evwlite.app.ui.shouldPausePolling(hostPaused = true, tabVisible = true))
        assertTrue(com.evwlite.app.ui.shouldPausePolling(hostPaused = true, tabVisible = false))
    }
}
