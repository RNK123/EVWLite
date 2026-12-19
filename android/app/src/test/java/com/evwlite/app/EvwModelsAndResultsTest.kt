package com.evwlite.app

import com.evwlite.app.data.EvwParsers
import com.evwlite.app.data.computeInSampleSize
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.PlayerState
import com.evwlite.app.model.PortalCatalog
import com.evwlite.app.model.PortalDialogState
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.matchTierOf
import com.evwlite.app.model.portalTileTier
import kotlinx.serialization.json.Json
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class EvwModelsAndResultsTest {
    private val json = Json { ignoreUnknownKeys = true }

    @Test
    fun bridgePayloadsDeserializeWithDefaultsAndIgnoreUnknownKeys() {
        val rawPlayer = """
            {
              "hasVideo": true,
              "paused": false,
              "buffering": true,
              "currentTime": 124.5,
              "duration": 3600.0,
              "isLive": false,
              "muted": true,
              "playbackRate": 1.5,
              "videoWidth": 1920,
              "videoHeight": 1080,
              "title": "EVW 28",
              "extraFutureField": "ignored"
            }
        """.trimIndent()
        val player = json.decodeFromString<PlayerState>(rawPlayer)
        assertTrue(player.hasVideo)
        assertFalse(player.paused)
        assertTrue(player.buffering)
        assertEquals(124.5, player.currentTime, 1e-6)
        assertEquals(3600.0, player.duration, 1e-6)
        assertTrue(player.muted)
        assertEquals(1.5, player.playbackRate, 1e-6)
        assertEquals(1080, player.videoHeight)

        val rawDialog = """
            {
              "open": true,
              "title": "East vs West 28",
              "description": "Live supermatches",
              "imageUrl": "https://cdn.example/evw28.jpg",
              "actions": [
                {"index": 0, "label": "Watch Now", "kind": "watch"},
                {"index": 1, "label": "Buy Ticket", "kind": "buy"}
              ]
            }
        """.trimIndent()
        val dialog = json.decodeFromString<PortalDialogState>(rawDialog)
        assertTrue(dialog.open)
        assertEquals(2, dialog.actions.size)
        assertEquals("watch", dialog.actions[0].kind)
        assertEquals("Buy Ticket", dialog.actions[1].label)

        val minimalCatalog = json.decodeFromString<PortalCatalog>("{}")
        assertFalse(minimalCatalog.loggedIn)
        assertTrue(minimalCatalog.loading)
        assertTrue(minimalCatalog.sections.isEmpty())
    }

    @Test
    fun matchTierClassificationAndIncludedMatchupsEdgeCases() {
        assertEquals(MatchTier.MAIN, matchTierOf("MAIN CARD MATCHES"))
        assertEquals(MatchTier.EXTENDED, matchTierOf("Extended Pass Bonus"))
        assertEquals(MatchTier.PRELIM, matchTierOf("Undercard"))
        assertEquals(MatchTier.PRELIM, matchTierOf("Preliminary Bout"))
        assertEquals(MatchTier.PRELIM, matchTierOf("Free on YouTube"))
        assertEquals(MatchTier.OTHER, matchTierOf("Exhibition"))

        assertEquals(MatchTier.EXTENDED, portalTileTier("EVW 28 EXTENDED PASS"))
        assertEquals(MatchTier.MAIN, portalTileTier("East vs West 28 - main card"))
        assertNull(portalTileTier("East vs West 28 Full Replay"))

        val detail = EventDetail(
            id = 28,
            title = "EVW28",
            matchups = listOf(
                Matchup("A vs B", "https://x/1.jpg", "Main Card"),
                Matchup("C vs D", "https://x/2.jpg", "Extended Pass"),
                Matchup("E vs F", "https://x/3.jpg", "Preliminary")
            )
        )
        assertNull(includedMatchupsForTile("East vs West 28 - Main Card", null))
        assertNull(includedMatchupsForTile("East vs West 28", detail))
        assertNull(includedMatchupsForTile("East vs West 27 - Main Card", detail))

        val main = includedMatchupsForTile("East vs West 28 - Main Card", detail)
        assertEquals(MatchTier.MAIN, main?.first)
        assertEquals(listOf("A vs B"), main?.second?.map { it.title })

        val emptyExtended = detail.copy(matchups = listOf(Matchup("A vs B", "", "Main Card")))
        assertNull(includedMatchupsForTile("East vs West 28 - Extended Pass", emptyExtended))
    }

    @Test
    fun parseRankingsClassifiesArmsAndMultipleContenders() {
        val html = """
            <div class="evw-ranking-block">
              <div class="evw-champion-header">
                <div class="evw-champ-title">Left Arm Middleweight<span class="evw-champ-sub">(95kg)</span></div>
                <h3 class="evw-champ-name"><span class="evw-champ-label">Champion</span>Oleg Zhokh <span class="evw-rank-move">NEW</span></h3>
                <div class="evw-champ-country">Ukraine</div>
              </div>
              <div class="evw-ranking-list">
                <div class="evw-ranking-item">
                  <div class="evw-rank">2 <span class="evw-rank-move">▼1</span></div>
                  <div class="evw-athlete-name">Dadikyan</div>
                  <div class="evw-country">Armenia</div>
                </div>
                <div class="evw-ranking-item">
                  <div class="evw-rank">3</div>
                  <div class="evw-athlete-name">Todd Hutchings</div>
                  <div class="evw-country">USA</div>
                </div>
              </div>
            </div>
        """.trimIndent()
        val divs = EvwParsers.parseRankingsHtml(html)
        assertEquals(1, divs.size)
        assertEquals("Left", divs[0].arm)
        assertEquals("Oleg Zhokh", divs[0].champion.name)
        assertEquals("NEW", divs[0].champion.movement)
        assertEquals(2, divs[0].athletes.size)
        assertEquals("▼1", divs[0].athletes[0].movement)
        assertEquals("", divs[0].athletes[1].movement)
    }

    @Test
    fun parseResultsHandlesMultipleMatchesAndDivisions() {
        val jsonPayload = """
            [{
              "content": {
                "rendered": "<div class='avia-section av-vis'><h3 class='av-special-heading-tag'>East vs West 28</h3><div class='av-subheading'><p>Istanbul · Dec 19, 2026</p></div><div class='avia_textblock'><p>Levan Saginashvili 4-0 Ermes Gasparini<br />Right Arm Super Heavyweight</p><p>Devon Larratt 3-2 Vitaly Laletin<br />Left Arm Heavyweight</p></div></div>"
              }
            }]
        """.trimIndent()
        val events = EvwParsers.parseResultsWpJson(jsonPayload)
        assertEquals(1, events.size)
        assertEquals("East vs West 28", events[0].title)
        assertEquals(2, events[0].matches.size)
        assertEquals("Levan Saginashvili", events[0].matches[0].winner)
        assertEquals("4-0", events[0].matches[0].score)
        assertEquals("Ermes Gasparini", events[0].matches[0].loser)
        assertEquals("Right Arm Super Heavyweight", events[0].matches[0].division)
        assertEquals("Devon Larratt", events[0].matches[1].winner)
        assertEquals("3-2", events[0].matches[1].score)
    }

    @Test
    fun computeInSampleSizeGuardsInvalidDimensionsAndScalesPowerOfTwo() {
        assertEquals(1, computeInSampleSize(1080, 1920, 0))
        assertEquals(1, computeInSampleSize(1080, 1920, -10))
        assertEquals(1, computeInSampleSize(0, 1920, 512))
        assertEquals(1, computeInSampleSize(1080, -1, 512))
        assertEquals(1, computeInSampleSize(400, 300, 512))
        assertEquals(2, computeInSampleSize(1080, 1920, 1080))
        assertEquals(4, computeInSampleSize(2160, 3840, 1080))
    }
}
