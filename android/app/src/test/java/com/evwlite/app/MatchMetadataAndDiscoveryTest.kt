package com.evwlite.app

import com.evwlite.app.data.EvwParsers
import com.evwlite.app.data.MatchCrossRefContext
import com.evwlite.app.data.MatchMetadata.athletesMatchFuzzy
import com.evwlite.app.data.MatchMetadata.buildDivisionWeightsMap
import com.evwlite.app.data.MatchMetadata.normalizeAthleteNameFuzzy
import com.evwlite.app.data.MatchMetadata.parseDivisionText
import com.evwlite.app.data.MatchMetadata.resolveMatchup
import com.evwlite.app.data.MatchMetadata.resolveResultMatch
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.HomeHeroEvent
import com.evwlite.app.model.MatchResult
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.RankedAthlete
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant

class MatchMetadataAndDiscoveryTest {

    @Test
    fun romanNumeralsAndBroadSlugs() {
        val evw29 = EvwParsers.parseEventTitleOrSlug("evw-29")
        assertNotNull(evw29)
        assertEquals("evw", evw29!!.first)
        assertEquals(29, evw29.second)

        val eastVsWest29 = EvwParsers.parseEventTitleOrSlug("east-vs-west-29")
        assertNotNull(eastVsWest29)
        assertEquals("evw", eastVsWest29!!.first)
        assertEquals(29, eastVsWest29.second)

        val romanTitle = EvwParsers.parseEventTitleOrSlug("East vs West XXIX")
        assertNotNull(romanTitle)
        assertEquals("evw", romanTitle!!.first)
        assertEquals(29, romanTitle.second)

        val romanLowerSlug = EvwParsers.parseEventTitleOrSlug("east-vs-west-xviii")
        assertNotNull(romanLowerSlug)
        assertEquals("evw", romanLowerSlug!!.first)
        assertEquals(18, romanLowerSlug.second)

        val kott14 = EvwParsers.parseEventTitleOrSlug("kott-14")
        assertNotNull(kott14)
        assertEquals("kot", kott14!!.first)
        assertEquals(14, kott14.second)

        val kottTitle = EvwParsers.parseEventTitleOrSlug("King of the Table XIV")
        assertNotNull(kottTitle)
        assertEquals("kot", kottTitle!!.first)
        assertEquals(14, kottTitle.second)

        assertEquals(null, EvwParsers.parseEventTitleOrSlug("about-us"))
        assertEquals(null, EvwParsers.parseEventTitleOrSlug("evw27-prediction-contest"))
    }

    @Test
    fun masonryCaptionsAndFilenameMetadata() {
        val html = buildString {
            append("<a class=\"av-masonry-entry\" title=\"Levan Saginashvili vs Devon Larratt\" href=\"https://evwsports.com/wp-content/uploads/evw28_01_Levan_vs_Devon_SHW_RH.jpg\">")
            append("<img src=\"https://evwsports.com/wp-content/uploads/evw28_01_Levan_vs_Devon_SHW_RH.jpg\">")
            append("<div class=\"av-masonry-entry-content\">Right Arm · Super Heavyweight World Title</div>")
            append("</a>")
            append("<a class=\"av-masonry-entry\" title=\"Ermes Gasparini vs Vitaly Laletin\" href=\"https://evwsports.com/wp-content/uploads/evw28_02_Ermes_vs_Vitaly_LH_115kg.jpg\">")
            append("<img src=\"https://evwsports.com/wp-content/uploads/evw28_02_Ermes_vs_Vitaly_LH_115kg.jpg\">")
            append("</a>")
        }
        val json = buildJsonObject {
            put("id", 280)
            put("slug", "evw28")
            put("title", buildJsonObject { put("rendered", "EVW28") })
            put("content", buildJsonObject { put("rendered", html) })
        }.toString()

        val detail = EvwParsers.parseEventDetail(json)
        assertEquals(2, detail.matchups.size)

        val card1 = detail.matchups[0]
        assertTrue(card1.caption.contains("Right Arm"))
        assertEquals("Right", card1.arm)
        assertTrue(card1.weightClass.isNotBlank())
        assertTrue(card1.stakes.isNotBlank())
        assertEquals(1, card1.boutNumber)
        assertEquals("Levan Saginashvili", card1.athleteA)
        assertEquals("Devon Larratt", card1.athleteB)

        val card2 = detail.matchups[1]
        assertEquals("Left", card2.arm)
        assertEquals(2, card2.boutNumber)
        assertEquals("Ermes Gasparini", card2.athleteA)
        assertEquals("Vitaly Laletin", card2.athleteB)
    }

    @Test
    fun nonNumberedFutureCountdownHero() {
        val html = """
            <div id="av_section_1" class="avia-section">
              <h1>East vs West Istanbul</h1>
              <div class="av-countdown-timer" data-year="2028" data-month="6" data-day="15" data-hour="18" data-minute="0" data-timezone="+00:00"></div>
            </div>
        """.trimIndent()
        val nowUtcMs = Instant.parse("2026-12-01T00:00:00Z").toEpochMilli()
        val hero = EvwParsers.parseHomeHeroEvent(html, null, nowUtcMs)
        assertNotNull(hero)
        assertTrue(hero!!.title.contains("Istanbul"))
        assertTrue(hero.slug.isNotBlank())
        assertTrue(hero.startTimeUtcMs > nowUtcMs)
    }

    @Test
    fun tribeEventsParseAndCombineDiscovered() {
        val nowUtcMs = Instant.parse("2026-12-01T00:00:00Z").toEpochMilli()
        val json = """
            {"events": [
              {
                "id": 4242,
                "slug": "east-vs-west-30",
                "title": "East vs West 30",
                "start_date_utc": "2028-09-01 18:00:00",
                "venue": {"venue": "Istanbul"}
              }
            ]}
        """.trimIndent()
        val tribeEvents = EvwParsers.parseTribeEventsJson(json, nowUtcMs)
        assertEquals(1, tribeEvents.size)
        assertTrue(tribeEvents[0].isUpcoming)
        assertTrue(tribeEvents[0].startTimeUtcMs > nowUtcMs)

        val heroHtml = """
            <div id="av_section_1" class="avia-section">
              <h1>EVW 29</h1>
              <div class="av-countdown-timer" data-year="2028" data-month="5" data-day="1" data-hour="18" data-minute="0" data-timezone="+00:00"></div>
            </div>
        """.trimIndent()
        val hero = EvwParsers.parseHomeHeroEvent(heroHtml, null, nowUtcMs)
        assertNotNull(hero)
        val heroSummary = EventSummary(
            id = 0,
            slug = hero!!.slug,
            title = hero.title,
            startTimeUtcMs = hero.startTimeUtcMs,
            isUpcoming = true
        )

        val wpEvents = listOf(
            EventSummary(id = 280, slug = "evw28", title = "EVW28", modifiedIso = "2026-11-26")
        )
        val combined = EvwParsers.combineDiscoveredEvents(wpEvents, heroSummary, tribeEvents, nowUtcMs)
        assertEquals(3, combined.size)
        assertEquals(1, combined.count { it.id == 0 })
        assertEquals(1, combined.count { it.id < 0 })
        assertEquals(1, combined.count { it.id == 280 })
        val evw28Idx = combined.indexOfFirst { it.id == 280 }
        assertTrue(evw28Idx > 0)
        assertTrue(combined.take(evw28Idx).all { it.isUpcoming })
    }

    @Test
    fun mergeHeroEventPreservesWpLinkWhenHeroDetailsUrlEmptyOrDefault() {
        val wpLink = "https://evwsports.com/evw29/"
        val nowMs = Instant.parse("2026-12-27T00:00:00Z").toEpochMilli()
        val hero = HomeHeroEvent(
            title = "EVW 29",
            slug = "evw29",
            promo = "evw",
            number = 29,
            startTimeUtcMs = Instant.parse("2028-05-01T18:00:00Z").toEpochMilli()
        )
        val wpEvents = listOf(
            EventSummary(
                id = 99999,
                slug = "evw29",
                title = "EVW 29",
                link = wpLink,
                modifiedIso = "2026-12-25"
            )
        )
        for (detailsUrl in listOf("", "https://evwsports.com/")) {
            val merged = EvwParsers.mergeHeroEvent(wpEvents, hero.copy(detailsUrl = detailsUrl), nowMs)
            assertEquals(1, merged.size)
            val ev = merged.first { it.id == 99999 }
            assertEquals(wpLink, ev.link)
        }
    }

    @Test
    fun matchMetadataCrossRefH2hAndSpoilerSafeOrder() {
        val rankings = listOf(
            RankingDivision(
                title = "Right Arm Super Heavyweight",
                weightSubtitle = "+115 kg",
                arm = "Right",
                champion = RankedAthlete(
                    rank = 1,
                    name = "Levan Saginashvili",
                    country = "GEO",
                    photoUrl = "https://evwsports.com/levan.webp"
                ),
                athletes = listOf(
                    RankedAthlete(
                        rank = 1,
                        name = "Devon Larratt",
                        country = "CAN",
                        photoUrl = "https://evwsports.com/devon.webp"
                    ),
                    RankedAthlete(
                        rank = 2,
                        name = "Peter Čeleš",
                        country = "SVK",
                        photoUrl = "https://evwsports.com/peter.webp"
                    )
                )
            )
        )

        val evwResults = listOf(
            ResultEvent(
                title = "EVW 1",
                dateLocation = "Istanbul 2019",
                matches = listOf(
                    MatchResult(
                        winner = "Devon \"No Limits\" Larratt",
                        score = "3-2",
                        loser = "Peter Celes",
                        division = "Right Arm Super Heavyweight"
                    )
                )
            ),
            ResultEvent(
                title = "EVW 2",
                dateLocation = "Istanbul 2020",
                matches = listOf(
                    MatchResult(
                        winner = "Peter Čeleš",
                        score = "3-1",
                        loser = "Devon Larratt",
                        division = "Right Arm Super Heavyweight World Title"
                    )
                )
            )
        )

        val ctx = MatchCrossRefContext(
            rankings = rankings,
            evwResults = evwResults,
            kottResults = emptyList(),
            athleteMedia = mapOf(
                normalizeAthleteNameFuzzy("devon larratt") to "https://evwsports.com/devon-medium.webp",
                normalizeAthleteNameFuzzy("peter celes") to "https://evwsports.com/peter-medium.webp"
            ),
            divisionWeights = buildDivisionWeightsMap(rankings)
        )

        assertTrue(athletesMatchFuzzy("Peter Čeleš", "Peter Celes"))
        assertTrue(athletesMatchFuzzy("Devon \"No Limits\" Larratt", "Devon Larratt"))

        val matchup = Matchup(
            title = "Devon Larratt vs Peter Čeleš",
            imageUrl = "https://evwsports.com/wp-content/uploads/evw28_01_Devon_vs_Peter_RH.jpg",
            caption = "Right Arm · Super Heavyweight · World Title"
        )
        val meta = resolveMatchup(matchup, "EVW28", "2028-09-01", ctx)

        assertEquals(1, meta.athleteA.armRank)
        assertEquals(2, meta.athleteB.armRank)
        assertEquals("CAN", meta.athleteA.country)
        assertEquals("SVK", meta.athleteB.country)
        assertTrue(meta.athleteA.photoUrl.isNotBlank())
        assertTrue(meta.athleteB.photoUrl.isNotBlank())
        assertEquals(2, meta.headToHead.size)
        assertEquals(1, meta.winsA)
        assertEquals(1, meta.winsB)
        assertEquals(1, meta.athleteA.careerWins)
        assertEquals(1, meta.athleteA.careerLosses)
        assertTrue(meta.armDisplayFr().isNotBlank())
        assertTrue(meta.weightDisplayFr().isNotBlank())
        assertTrue(meta.stakesDisplayFr().isNotBlank())
        assertTrue(meta.cardSubtitle().isNotBlank())

        // parseDivisionText used in resolveMatchup may also be exercised here.
        val parsed = parseDivisionText("Right Arm · Super Heavyweight World Title")
        assertEquals("Right", parsed.arm)
        assertTrue(parsed.weightClass.isNotBlank())
        assertTrue(parsed.stakes.isNotBlank())

        val evw2 = evwResults[1]
        val evw2Match = evw2.matches[0]
        val resultMeta = resolveResultMatch(evw2, evw2Match, ctx)
        assertTrue(resultMeta.hasResult)
        assertEquals("Devon Larratt", resultMeta.athleteA.displayName)
        assertEquals("Peter Čeleš", resultMeta.athleteB.displayName)
        assertEquals(2, resultMeta.headToHead.size)
        assertEquals(1, resultMeta.headToHead.count { it.isCurrentEvent })
        assertEquals(1, resultMeta.winsA)
        assertEquals(1, resultMeta.winsB)
        assertFalse(resultMeta.athleteA.displayName.isEmpty())

        assertEquals(
            "Heavyweight (105kg / 232lb)",
            meta.copy(weightClass = "Heavyweight", weightLimit = "(105kg / 232lb)", isWomens = false).weightDisplayFr()
        )
        assertEquals(
            "Super Heavyweight (115kg / 254lb+)",
            meta.copy(weightClass = "Super Heavyweight", weightLimit = "(115kg / 254lb) PLUS", isWomens = false).weightDisplayFr()
        )
        assertEquals(
            "Heavyweight (105kg)",
            meta.copy(weightClass = "Heavyweight", weightLimit = "105kg", isWomens = false).weightDisplayFr()
        )
    }
}
