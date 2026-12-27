package com.evwlite.app

import com.evwlite.app.data.EvwParsers
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.HomeHeroEvent
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.PortalCatalog
import com.evwlite.app.model.formatPlaybackTime
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.matchTierOf
import com.evwlite.app.model.portalTileTier
import com.evwlite.app.model.tier
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.Instant

class EvwParsersTest {
    private val testJson = Json { ignoreUnknownKeys = true }
    @Test
    fun parseEventsListFiltersAndSorts() {
        val json = """
            [
              {"id":24754,"slug":"evw28","title":{"rendered":"EVW28"},"modified":"2026-11-26","link":"https://evwsports.com/evw28/"},
              {"id":24632,"slug":"evw27-prediction-contest","title":{"rendered":"Contest"},"modified":"2026-10-13","link":""},
              {"id":15584,"slug":"kot14","title":{"rendered":"KoT14 Matches"},"modified":"2025-04-27","link":"https://evwsports.com/kot14/"}
            ]
        """.trimIndent()
        val list = EvwParsers.parseEventsList(json)
        assertEquals(2, list.size)
        assertEquals("evw28", list[0].slug)
        assertEquals("kot14", list[1].slug)
    }

    @Test
    fun parseRankingsExtractsChampionAndContenders() {
        val html = """
            <div class="evw-ranking-block">
              <div class="evw-champion-header">
                <div class="evw-champion-image"><img src="https://evwsports.com/vitaly.webp"></div>
                <div class="evw-champ-title">Right Arm Super Heavyweight<span class="evw-champ-sub">(115kg+)</span></div>
                <h3 class="evw-champ-name"><span class="evw-champ-label">World Champion</span>Vitaly Laletin <span class="evw-rank-move">▲4</span></h3>
                <div class="evw-champ-country">Russia</div>
              </div>
              <div class="evw-ranking-list">
                <div class="evw-ranking-item">
                  <div class="evw-rank">2</div>
                  <div class="evw-athlete-photo"><img src="https://evwsports.com/devon.webp"></div>
                  <div class="evw-athlete-name">Devon Larratt</div>
                  <div class="evw-country">Canada</div>
                </div>
              </div>
            </div>
        """.trimIndent()
        val divs = EvwParsers.parseRankingsHtml(html)
        assertEquals(1, divs.size)
        assertEquals("Right Arm Super Heavyweight", divs[0].title)
        assertEquals("(115kg+)", divs[0].weightSubtitle)
        assertEquals("Right", divs[0].arm)
        assertEquals("Vitaly Laletin", divs[0].champion.name)
        assertEquals(1, divs[0].athletes.size)
        assertEquals(2, divs[0].athletes[0].rank)
    }

    @Test
    fun parseAthleteMediaJsonExtractsKeys() {
        val json = """
            [
              {"title":{"rendered":"EVW-Athletes-LevanS"},"source_url":"https://evwsports.com/levan.webp"},
              {"title":{"rendered":"EvW6-Athletes-John-80x80"},"source_url":"https://evwsports.com/john.jpg"},
              {"title":{"rendered":"Barbora Bajčiová"},"source_url":"https://evwsports.com/barbora.webp"},
              {"title":{"rendered":"EVW28 Main Banner"},"source_url":"https://evwsports.com/banner.jpg"}
            ]
        """.trimIndent()
        val map = EvwParsers.parseAthleteMediaJson(json)
        assertEquals("https://evwsports.com/levan.webp", map["levans"])
        assertEquals("https://evwsports.com/john.jpg", map["john"])
        assertEquals("https://evwsports.com/barbora.webp", map["barbora bajciova"])
        assertEquals("https://evwsports.com/barbora.webp", map["barborab"])
        assertEquals(null, map["evw28 main banner"])
    }

    @Test
    fun portalCatalogAndTimeFormatting() {
        assertEquals("5:18:20", formatPlaybackTime(19100.0))
        assertEquals("4:05", formatPlaybackTime(245.0))
        val raw = """{"loggedIn":true,"loading":false,"sections":[{"title":"Replays","tiles":[{"sectionIdx":0,"tileIdx":0,"title":"EVW 27","duration":"5:18:20"}]}]}"""
        val cat = testJson.decodeFromString<PortalCatalog>(raw)
        assertEquals(true, cat.loggedIn)
        assertEquals(1, cat.sections.size)
        assertEquals("EVW 27", cat.sections[0].tiles[0].title)
    }

    @Test
    fun parseEventDetailAssignsSectionFromPrecedingHeading() {
        val h = { tag: String, text: String -> "<$tag class='av-special-heading-tag'>$text</$tag>" }
        val e = { t: String -> "<a class='av-masonry-entry' title='$t' href='https://x/$t.jpg'><img src='https://x/$t.jpg'></a>" }
        val html = h("h1", "EVW28") + h("h3", "10:00 AM Local") + e("Opening") +
            h("h3", "Main Card Matches") + e("A vs B") + e("C vs D") +
            h("h2", "7:00 PM CET") + e("E vs F") +
            h("h3", "Extended Pass") + e("G vs H") +
            h("h4", "Preliminary <b>Matches</b>") + e("I vs J")
        val json = buildJsonObject {
            put("id", 1)
            put("slug", "evw28")
            put("title", buildJsonObject { put("rendered", "EVW28") })
            put("content", buildJsonObject { put("rendered", html) })
        }.toString()
        val detail = EvwParsers.parseEventDetail(json)
        assertEquals(
            listOf("Main Card", "Main Card Matches", "Main Card Matches", "Main Card Matches", "Extended Pass", "Preliminary Matches"),
            detail.matchups.map { it.section }
        )
        assertEquals(
            listOf(MatchTier.MAIN, MatchTier.MAIN, MatchTier.MAIN, MatchTier.MAIN, MatchTier.EXTENDED, MatchTier.PRELIM),
            detail.matchups.map { it.tier }
        )
        assertEquals(MatchTier.OTHER, matchTierOf("Bonus Matches"))
        assertEquals(MatchTier.PRELIM, matchTierOf("Free on YouTube"))
        assertEquals(MatchTier.EXTENDED, portalTileTier("East vs West 28 - Extended Pass"))
        assertEquals(MatchTier.MAIN, portalTileTier("East vs West 28 - Main Card"))
        assertEquals(null, portalTileTier("East vs West 27 Replay"))
        assertEquals(1, includedMatchupsForTile("East vs West 28 - Extended Pass", detail)?.second?.size)
        assertEquals(null, includedMatchupsForTile("East vs West 27 - Extended Pass", detail))
    }

    @Test
    fun parseEventDetailSkipsHiddenAviaSections() {
        val json = """
            {
              "id": 24754,
              "slug": "evw28",
              "title": {"rendered": "EVW28"},
              "link": "https://evwsports.com/evw28/",
              "content": {"rendered": "<p>Live on December 19, 2026.</p><h4>7:00 PM CET</h4><div class='avia-section av-vis'><a class='av-masonry-entry' title=\"Devon Larratt vs Kamil Jablonski\" href=\"https://evwsports.com/img.jpg\"><img src=\"https://evwsports.com/img.jpg\"></a></div><div class='avia-section av-desktop-hide av-medium-hide av-small-hide av-mini-hide'><a class='av-masonry-entry' title=\"EVW27 Leftover Match\" href=\"https://evwsports.com/old.jpg\"><img src=\"https://evwsports.com/old.jpg\"></a></div>"}
            }
        """.trimIndent()
        val detail = EvwParsers.parseEventDetail(json)
        assertEquals(24754, detail.id)
        assertEquals(1, detail.matchups.size)
        assertEquals("Devon Larratt vs Kamil Jablonski", detail.matchups[0].title)
    }

    @Test
    fun parseResultsSkipsHiddenAviaSections() {
        val json = """
            [{
              "content": {
                "rendered": "<div class='avia-section av-vis'><h3 class='av-special-heading-tag'>East vs West 27</h3><div class='av-subheading'><p>Budapest</p></div><div class='avia_textblock'><p>Peter Celes 3-0 Omer Dror<br />Left Arm Middleweight</p></div></div><div class='avia-section av-desktop-hide av-medium-hide av-small-hide av-mini-hide'><h3 class='av-special-heading-tag'>Hidden Event</h3><div class='avia_textblock'><p>Foo 3-0 Bar</p></div></div>"
              }
            }]
        """.trimIndent()
        val events = EvwParsers.parseResultsWpJson(json)
        assertEquals(1, events.size)
        assertEquals("East vs West 27", events[0].title)
        assertEquals(1, events[0].matches.size)
        assertEquals("Peter Celes", events[0].matches[0].winner)
    }

    @Test
    fun edgeCasesMalformedAndEmptyInputs() {
        assertEquals(0, EvwParsers.parseEventsList("not json").size)
        assertEquals(0, EvwParsers.parseEventsList("[]").size)
        assertEquals(0, EvwParsers.parseEventsList("[123, \"bad\"]").size)
        assertEquals(0, EvwParsers.parseEventDetail("{}").id)
        assertEquals(0, EvwParsers.parseEventDetail("invalid").id)
        assertEquals(0, EvwParsers.parseRankingsHtml("").size)
        assertEquals(0, EvwParsers.parseResultsWpJson("[]").size)
        assertEquals(0, EvwParsers.parseAthleteMediaJson("invalid").size)
        assertEquals(0, EvwParsers.parseAthleteMediaJson("[123, null]").size)
        assertEquals("0:00", formatPlaybackTime(-5.0))
        assertEquals("0:00", formatPlaybackTime(Double.NaN))
        assertEquals("0:00", formatPlaybackTime(Double.POSITIVE_INFINITY))
        assertEquals("0:00", formatPlaybackTime(0.0))
    }

    @Test
    fun decodeHtmlEntitiesHandlesNamedAndNumeric() {
        assertEquals("A & B — 'C' \"D\" …", EvwParsers.decodeHtmlEntities("A &amp; B &mdash; &#039;C&#039; &quot;D&quot; &hellip;"))
        assertEquals("é", EvwParsers.decodeHtmlEntities("&#233;"))
        assertEquals("é", EvwParsers.decodeHtmlEntities("&#xe9;"))
        assertEquals("Plain text unchanged", EvwParsers.decodeHtmlEntities("Plain text unchanged"))
        assertEquals("No tags here", EvwParsers.stripHtmlTags("  No   tags  here "))
        assertEquals("Hello & world", EvwParsers.stripHtmlTags("<b>Hello</b> &amp; world<span"))
    }

    @Test
    fun parseResultsHandlesAdjacentMatchLinesWithoutDivision() {
        val json = """
            [{
              "content": {
                "rendered": "<h3 class='av-special-heading-tag'>EVW 28</h3><div class='avia_textblock'><p>Alice 3-0 Bob<br />Carol 3-1 Dave<br />Women Middleweight<br />Eve 4-2 Frank</p></div>"
              }
            }]
        """.trimIndent()
        val events = EvwParsers.parseResultsWpJson(json)
        assertEquals(1, events.size)
        val matches = events[0].matches
        assertEquals(3, matches.size)
        assertEquals("Alice", matches[0].winner)
        assertEquals("", matches[0].division)
        assertEquals("Carol", matches[1].winner)
        assertEquals("Women Middleweight", matches[1].division)
        assertEquals("Eve", matches[2].winner)
        assertEquals("", matches[2].division)
    }

    @Test
    fun parseRankingsHandlesMultipleDivisionsAndSingleQuotes() {
        val html = """
            <div class='evw-ranking-block'>
              <div class='evw-champ-title'>Right Arm Heavyweight</div>
              <h3 class='evw-champ-name'>Champ One</h3>
              <div class='evw-ranking-item'><div class='evw-rank'>2</div><div class='evw-athlete-name'>Rank Two</div></div>
              <div class='evw-ranking-item'><div class='evw-rank'>3</div><div class='evw-athlete-name'>Rank Three</div></div>
            </div>
            <div class='evw-ranking-block'>
              <div class='evw-champ-title'>Left Arm Middleweight</div>
              <h3 class='evw-champ-name'>Champ Two</h3>
              <div class='evw-ranking-item'><div class='evw-rank'>2</div><div class='evw-athlete-name'>Left Two</div></div>
            </div>
        """.trimIndent()
        val divs = EvwParsers.parseRankingsHtml(html)
        assertEquals(2, divs.size)
        assertEquals("Right", divs[0].arm)
        assertEquals(2, divs[0].athletes.size)
        assertEquals("Left", divs[1].arm)
        assertEquals("Left Two", divs[1].athletes[0].name)
    }

    private val evw29HeroHtml = """
        <div id='av_section_1' class='avia-section av-mxyxfj2j-test home-hero'>
          <h1 class='av-special-heading-tag' itemprop="headline">EVW <strong>29</strong></h1>
          <div class='av-subheading'><p><strong>in Almaty, Kazakhstan, starts in</strong></p></div>
          <div class='av-countdown-timer home-counter'
               data-year=' 2027' data-month='1' data-day=' 27 '
               data-hour='18' data-minute='0' data-timezone='300'></div>
          <a href='https://live.evwsports.com/'><span class='avia_iconbox_title'>Get the PPV</span></a>
          <a href='https://store.evwsports.com/products/evw28-tickets'><span class='avia_iconbox_title'>Get the tickets</span></a>
          <a href='https://evwsports.com/evw28/'><span class='avia_iconbox_title'>Event Details</span></a>
        </div>
    """.trimIndent()

    private val evw29HeroCss = """
        .avia-section.av-mxyxfj2j-test{
        background-image:url(https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg);
        }
    """.trimIndent()

    @Test
    fun parseHomeHeroEventExtractsEvw29AndRejectsStaleLinks() {
        val hero = EvwParsers.parseHomeHeroEvent(evw29HeroHtml, evw29HeroCss)
        assertEquals("EVW 29", hero?.title)
        assertEquals("evw29", hero?.slug)
        assertEquals("evw", hero?.promo)
        assertEquals(29, hero?.number)
        assertEquals("Almaty, Kazakhstan", hero?.location)
        assertEquals(2027, hero?.year)
        assertEquals(1, hero?.month)
        assertEquals(27, hero?.day)
        assertEquals(18, hero?.hour)
        assertEquals(0, hero?.minute)
        assertEquals(300, hero?.tzOffsetMin)
        assertEquals(Instant.parse("2027-01-27T13:00:00Z").toEpochMilli(), hero?.startTimeUtcMs)
        assertEquals("https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg", hero?.bannerUrl)
        assertEquals("https://live.evwsports.com/", hero?.ppvUrl)
        assertEquals("", hero?.ticketsUrl)
        assertEquals("", hero?.detailsUrl)
    }

    @Test
    fun extractAviaHeroCssUrlAndBanner() {
        val cssUrl = "https://evwsports.com/wp-content/uploads/dynamic_avia/avia_posts_css/post-2009.css?ver=123"
        val html = """
            <link rel='stylesheet' id='avia-post-css' href='$cssUrl' media='all' />
            $evw29HeroHtml
        """.trimIndent()
        assertEquals(cssUrl, EvwParsers.extractAviaHeroCssUrl(html))
        assertEquals(
            "https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg",
            EvwParsers.extractHeroBgFromAviaCss(evw29HeroCss, "av-mxyxfj2j-test")
        )
        val hero = EvwParsers.parseHomeHeroEvent(html, evw29HeroCss)
        assertEquals(cssUrl, hero?.aviaCssUrl)
        assertEquals("https://evwsports.com/wp-content/uploads/2026/12/EVW29-Hero.jpg", hero?.bannerUrl)
    }

    @Test
    fun parseEventsListHandlesBroadSlugsAndSortsByRecency() {
        val json = """
            [
              {"id":1,"slug":"evw-29","title":{"rendered":"EVW 29"},"modified":"2026-12-25","link":"https://evwsports.com/evw-29/"},
              {"id":2,"slug":"kott14","title":{"rendered":"KOTT14"},"modified":"2026-12-20","link":"https://evwsports.com/kott14/"},
              {"id":3,"slug":"evw28","title":{"rendered":"EVW28"},"modified":"2026-11-26","link":"https://evwsports.com/evw28/"},
              {"id":4,"slug":"evw27-card","title":{"rendered":"EVW 27 Card"},"modified":"2026-10-13","link":"https://evwsports.com/evw27-card/"},
              {"id":5,"slug":"evw27-prediction-contest","title":{"rendered":"Contest"},"modified":"2027-01-01","link":"https://evwsports.com/contest/"}
            ]
        """.trimIndent()
        val list = EvwParsers.parseEventsList(json)
        assertEquals(listOf("evw-29", "kott14", "evw28", "evw27-card"), list.map { it.slug })
    }

    @Test
    fun mergeHeroEventPrependsSyntheticAndEnrichesExisting() {
        val hero = EvwParsers.parseHomeHeroEvent(evw29HeroHtml, evw29HeroCss)!!
        val nowMs = Instant.parse("2026-12-27T00:00:00Z").toEpochMilli()
        assertTrue(nowMs < hero.startTimeUtcMs)

        val wpEvents = listOf(
            EventSummary(id = 24754, slug = "evw28", title = "EVW28", modifiedIso = "2026-11-26"),
            EventSummary(id = 24600, slug = "kott14", title = "KOTT14", modifiedIso = "2026-12-20")
        )
        val syntheticMerged = EvwParsers.mergeHeroEvent(wpEvents, hero, nowMs)
        assertEquals(wpEvents.size + 1, syntheticMerged.size)
        assertEquals(0, syntheticMerged[0].id)
        assertEquals("evw29", syntheticMerged[0].slug)
        assertEquals("EVW 29", syntheticMerged[0].title)
        assertEquals(true, syntheticMerged[0].isUpcoming)
        assertEquals(hero.startTimeUtcMs, syntheticMerged[0].startTimeUtcMs)
        assertEquals(hero.bannerUrl, syntheticMerged[0].bannerUrl)
        assertEquals(hero.ppvUrl, syntheticMerged[0].ppvUrl)

        val existingEvents = listOf(
            EventSummary(id = 24754, slug = "evw28", title = "EVW28", modifiedIso = "2026-11-26"),
            EventSummary(id = 99999, slug = "evw29", title = "EVW 29", modifiedIso = "2026-12-25"),
            EventSummary(id = 24600, slug = "kott14", title = "KOTT14", modifiedIso = "2026-12-20")
        )
        val enrichedMerged = EvwParsers.mergeHeroEvent(existingEvents, hero, nowMs)
        assertEquals(existingEvents.size, enrichedMerged.size)
        assertEquals(1, enrichedMerged.count { it.id == 99999 })
        assertEquals(0, enrichedMerged.count { it.id == 0 })
        val enriched = enrichedMerged.first { it.id == 99999 }
        assertEquals("evw29", enriched.slug)
        assertEquals(true, enriched.isUpcoming)
        assertEquals(hero.location, enriched.location)
        assertEquals(hero.bannerUrl, enriched.bannerUrl)
        assertEquals(hero.ppvUrl, enriched.ppvUrl)
        assertEquals(hero.startTimeUtcMs, enriched.startTimeUtcMs)
        assertEquals(hero.bannerUrl, enrichedMerged[0].bannerUrl)
    }
}
