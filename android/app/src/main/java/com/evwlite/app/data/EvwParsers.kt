package com.evwlite.app.data

import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.MatchResult
import com.evwlite.app.model.DEFAULT_MATCH_SECTION
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.RankedAthlete
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.intOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import java.text.Normalizer

object EvwParsers {
    private val json = Json { ignoreUnknownKeys = true }
    private val htmlBlockOpts = setOf(RegexOption.IGNORE_CASE, RegexOption.DOT_MATCHES_ALL)

    private val decEntityRe = Regex("&#(\\d+);")
    private val hexEntityRe = Regex("&#x([0-9a-fA-F]+);")
    private val htmlTagRe = Regex("<[^>]+>")
    private val danglingTagRe = Regex("<[a-zA-Z/][^>]*$")
    private val wsRe = Regex("\\s+")
    private val brTagRe = Regex("<br\\s*/?>", RegexOption.IGNORE_CASE)
    private val pCloseRe = Regex("</p>", RegexOption.IGNORE_CASE)

    private val slugRe = Regex("^(evw|kot)(\\d+)(?:-matches)?$", RegexOption.IGNORE_CASE)
    private val aviaSectionRe = Regex("<div\\b[^>]*class=[\"'][^\"']*avia-section[^\"']*[\"'][^>]*>", RegexOption.IGNORE_CASE)
    private val dateLineRe = Regex("Live on\\s+[^<\\n\\.]+", RegexOption.IGNORE_CASE)
    private val timingRe = Regex("<h[1-6][^>]*>\\s*(\\d{1,2}:\\d{2}\\s*(?:AM|PM)\\s*[A-Za-z]+)\\s*</h[1-6]>", RegexOption.IGNORE_CASE)
    private val masonryRe = Regex("<a\\b[^>]*class=[\"'][^\"']*av-masonry-entry[^\"']*[\"'][^>]*>(.*?)</a>", htmlBlockOpts)
    private val imgSrcRe = Regex("<img\\b[^>]*src=[\"']([^\"']+)[\"']", RegexOption.IGNORE_CASE)
    private val hrefRe = Regex("href=[\"']([^\"']+)[\"']", RegexOption.IGNORE_CASE)
    private val titleAttrRe = Regex("title=[\"']([^\"']+)[\"']", RegexOption.IGNORE_CASE)
    private val ariaRe = Regex("aria-label=[\"']image\\s+([^\"']+)[\"']", RegexOption.IGNORE_CASE)

    private val champTitleRe = Regex("class=[\"']evw-champ-title[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val champSubRe = Regex("<span[^>]*class=[\"'][^\"']*evw-champ-sub[^\"']*[\"'][^>]*>(.*?)</span>", htmlBlockOpts)
    private val champNameRe = Regex("class=[\"']evw-champ-name[\"'][^>]*>(.*?)</h3>", htmlBlockOpts)
    private val champCountryRe = Regex("class=[\"']evw-champ-country[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val moveRe = Regex("<span[^>]*class=[\"'][^\"']*evw-rank-move[^\"']*[\"'][^>]*>(.*?)</span>", htmlBlockOpts)
    private val labelRe = Regex("<span[^>]*class=[\"'][^\"']*evw-champ-label[^\"']*[\"'][^>]*>.*?</span>", htmlBlockOpts)
    private val rankRe = Regex("class=[\"']evw-rank[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val nameRe = Regex("class=[\"']evw-athlete-name[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val countryRe = Regex("class=[\"']evw-country[\"'][^>]*>(.*?)</div>", htmlBlockOpts)

    private val sectionHeadingRe = Regex("<h([1-6])\\b[^>]*class=[\"'][^\"']*av-special-heading-tag[^\"']*[\"'][^>]*>(.*?)</h\\1>", htmlBlockOpts)
    private val headingTimeRe = Regex("^\\d{1,2}:\\d{2}")
    private val headingRe = Regex("<h3\\b[^>]*class=[\"'][^\"']*av-special-heading-tag[^\"']*[\"'][^>]*>(.*?)</h3>", htmlBlockOpts)
    private val subheadingRe = Regex("<div\\b[^>]*class=[\"'][^\"']*av-subheading[^\"']*[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val textblockRe = Regex("<div\\b[^>]*class=[\"'][^\"']*avia_textblock[^\"']*[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val matchLineRe = Regex("^(.+?)\\s+(\\d+\\s*-\\s*\\d+)\\s+(.+)$")

    private val mediaPrefixRe = Regex("^(?:evw|kott)\\d*-?athletes?-", RegexOption.IGNORE_CASE)
    private val mediaSuffixRe = Regex("(?:-\\d+x\\d+|[-_]\\d+)$", RegexOption.IGNORE_CASE)
    private val mediaExcludeTokens = listOf(
        " vs ", "evw", "kott", "banner", "logo", "sponsor",
        "poster", "ticket", "pass", "card", "shirt", "merch"
    )

    private fun parseFirstJsonObject(wpJson: String): JsonObject? {
        val el = runCatching { json.parseToJsonElement(wpJson) }.getOrNull() ?: return null
        return (el as? JsonArray)?.firstOrNull() as? JsonObject ?: (el as? JsonObject)
    }

    private fun isHiddenOnAllBreakpoints(tag: String): Boolean =
        tag.contains("av-desktop-hide", ignoreCase = true) &&
            tag.contains("av-medium-hide", ignoreCase = true) &&
            tag.contains("av-small-hide", ignoreCase = true) &&
            tag.contains("av-mini-hide", ignoreCase = true)

    fun normalizeAthleteName(name: String): String {
        val decomp = Normalizer.normalize(name, Normalizer.Form.NFD)
        return buildString(decomp.length) {
            for (c in decomp) {
                if (c.isLetterOrDigit() || c.isWhitespace()) append(c.lowercaseChar())
            }
        }.trim().replace(wsRe, " ")
    }

    fun decodeHtmlEntities(input: String): String {
        if (!input.contains('&')) return input
        var text = input
            .replace("&amp;", "&")
            .replace("&lt;", "<")
            .replace("&gt;", ">")
            .replace("&quot;", "\"")
            .replace("&#039;", "'")
            .replace("&apos;", "'")
            .replace("&nbsp;", " ")
            .replace("&ndash;", "–")
            .replace("&mdash;", "—")
            .replace("&rsquo;", "’")
            .replace("&lsquo;", "‘")
            .replace("&rdquo;", "”")
            .replace("&ldquo;", "“")
            .replace("&hellip;", "…")

        if (text.contains("&#")) {
            text = decEntityRe.replace(text) { m ->
                val code = m.groupValues[1].toIntOrNull() ?: return@replace m.value
                if (code in 1..0x10FFFF) String(Character.toChars(code)) else m.value
            }
            text = hexEntityRe.replace(text) { m ->
                val code = m.groupValues[1].toIntOrNull(16) ?: return@replace m.value
                if (code in 1..0x10FFFF) String(Character.toChars(code)) else m.value
            }
        }
        return text
    }

    fun stripHtmlTags(html: String): String {
        val withoutTags = if (html.contains('<')) {
            html.replace(htmlTagRe, " ").replace(danglingTagRe, " ")
        } else {
            html
        }
        return decodeHtmlEntities(withoutTags).replace(wsRe, " ").trim()
    }

    fun parseEventsList(wpJson: String): List<EventSummary> {
        val arr = runCatching { json.parseToJsonElement(wpJson).jsonArray }.getOrNull() ?: return emptyList()
        val out = mutableListOf<EventSummary>()

        for (el in arr) {
            val obj = el as? JsonObject ?: continue
            val slug = obj["slug"]?.jsonPrimitive?.content?.trim() ?: continue
            val m = slugRe.matchEntire(slug) ?: continue
            val id = obj["id"]?.jsonPrimitive?.intOrNull ?: continue
            val title = decodeHtmlEntities(
                obj["title"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content?.trim().orEmpty()
            )
            val promo = m.groupValues[1].lowercase()
            val num = m.groupValues[2].toIntOrNull() ?: 0
            val sortOrder = (if (promo == "evw") 10000 else 0) + num
            out += EventSummary(id, slug, title, sortOrder)
        }
        return out.sortedByDescending { it.sortOrder }
    }

    private fun stripHiddenAviaSections(html: String): String {
        val matches = aviaSectionRe.findAll(html).toList()
        if (matches.isEmpty()) return html

        val sb = StringBuilder(html.length)
        sb.append(html, 0, matches.first().range.first)
        for (i in matches.indices) {
            if (isHiddenOnAllBreakpoints(matches[i].value)) continue
            val start = matches[i].range.first
            val end = if (i + 1 < matches.size) matches[i + 1].range.first else html.length
            sb.append(html, start, end)
        }
        return sb.toString()
    }

    fun parseEventDetail(wpJson: String): EventDetail {
        val obj = parseFirstJsonObject(wpJson) ?: return EventDetail(0, "")

        val id = obj["id"]?.jsonPrimitive?.intOrNull ?: 0
        val title = decodeHtmlEntities(
            obj["title"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content?.trim().orEmpty()
        )
        val rawHtml = obj["content"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content.orEmpty()
        val html = stripHiddenAviaSections(rawHtml)

        val dateLine = dateLineRe.find(html)?.value?.let { stripHtmlTags(it) }.orEmpty()
        val timings = timingRe.findAll(html).map { stripHtmlTags(it.groupValues[1]) }.distinct().toList()

        // Section headings (« Main Card Matches », « Extended Pass », « Preliminary Matches »…)
        // in document order; time headings and the event title itself are ignored.
        val titleKey = title.trim().lowercase()
        val sectionHeadings = sectionHeadingRe.findAll(html).mapNotNull { h ->
            val text = stripHtmlTags(h.groupValues[2]).trim()
            when {
                text.isEmpty() -> null
                headingTimeRe.containsMatchIn(text) -> null
                text.lowercase() == titleKey -> null
                else -> h.range.first to text
            }
        }.toList()

        val matchups = mutableListOf<Matchup>()
        for (m in masonryRe.findAll(html)) {
            val fullTag = m.value
            if (isHiddenOnAllBreakpoints(fullTag)) continue
            val inner = m.groupValues[1]
            val imgUrl = imgSrcRe.find(inner)?.groupValues?.get(1)
                ?: hrefRe.find(fullTag)?.groupValues?.get(1)
                ?: continue
            val mTitle = titleAttrRe.find(fullTag)?.groupValues?.get(1)?.let { decodeHtmlEntities(it.trim()) }
                ?: ariaRe.find(fullTag)?.groupValues?.get(1)?.let { decodeHtmlEntities(it.trim()) }
                ?: continue
            val pos = m.range.first
            val section = sectionHeadings.lastOrNull { it.first < pos }?.second ?: DEFAULT_MATCH_SECTION
            matchups += Matchup(mTitle, imgUrl, section)
        }

        return EventDetail(id, title, dateLine, timings, matchups)
    }

    fun parseRankingsHtml(html: String): List<RankingDivision> {
        val marker = when {
            html.contains("class=\"evw-ranking-block\"") -> "class=\"evw-ranking-block\""
            html.contains("class='evw-ranking-block'") -> "class='evw-ranking-block'"
            else -> return emptyList()
        }

        val parts = html.split(marker)
        val divisions = mutableListOf<RankingDivision>()
        for (i in 1 until parts.size) {
            val block = parts[i]
            var title = ""
            var weightSub = ""
            champTitleRe.find(block)?.let { m ->
                var raw = m.groupValues[1]
                champSubRe.find(raw)?.let { sm ->
                    weightSub = stripHtmlTags(sm.groupValues[1])
                    raw = raw.replace(sm.value, "")
                }
                title = stripHtmlTags(raw)
            }
            val arm = when {
                title.contains("Right Arm", ignoreCase = true) -> "Right"
                title.contains("Left Arm", ignoreCase = true) -> "Left"
                else -> "Other"
            }

            val listPos = block.indexOf("evw-ranking-list")
            val champSec = if (listPos > 0) block.substring(0, listPos) else block
            val champPhoto = imgSrcRe.find(champSec)?.groupValues?.get(1).orEmpty()
            var champMove = ""
            var champName = ""
            champNameRe.find(champSec)?.let { nm ->
                var raw = nm.groupValues[1]
                moveRe.find(raw)?.let { mm ->
                    champMove = stripHtmlTags(mm.groupValues[1])
                    raw = raw.replace(mm.value, "")
                }
                raw = raw.replace(labelRe, "")
                champName = stripHtmlTags(raw)
            }
            val champCountry = champCountryRe.find(champSec)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()
            val champion = RankedAthlete(1, champName, champCountry, champPhoto, champMove)

            val athletes = mutableListOf<RankedAthlete>()
            val items = block.split("evw-ranking-item")
            for (j in 1 until items.size) {
                val item = items[j]
                var rank = 0
                var move = ""
                rankRe.find(item)?.let { rm ->
                    var raw = rm.groupValues[1]
                    moveRe.find(raw)?.let { mm ->
                        move = stripHtmlTags(mm.groupValues[1])
                        raw = raw.replace(mm.value, "")
                    }
                    rank = stripHtmlTags(raw).toIntOrNull() ?: 0
                }
                val photo = imgSrcRe.find(item)?.groupValues?.get(1).orEmpty()
                val name = nameRe.find(item)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()
                val country = countryRe.find(item)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()
                if (name.isNotEmpty()) {
                    athletes += RankedAthlete(rank, name, country, photo, move)
                }
            }

            if (title.isNotEmpty() && (champion.name.isNotEmpty() || athletes.isNotEmpty())) {
                divisions += RankingDivision(title, weightSub, arm, champion, athletes)
            }
        }
        return divisions
    }

    fun parseResultsWpJson(wpJson: String): List<ResultEvent> {
        val obj = parseFirstJsonObject(wpJson) ?: return emptyList()
        val rawHtml = obj["content"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content.orEmpty()
        val html = stripHiddenAviaSections(rawHtml)
        if (html.isEmpty()) return emptyList()

        val headings = headingRe.findAll(html).toList()
        val events = mutableListOf<ResultEvent>()

        for (i in headings.indices) {
            val hm = headings[i]
            val title = stripHtmlTags(hm.groupValues[1])
            if (title.isEmpty()) continue

            val start = hm.range.first
            val end = if (i + 1 < headings.size) headings[i + 1].range.first else html.length
            val chunk = html.substring(start, end)
            val dateLoc = subheadingRe.find(chunk)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()

            val matches = mutableListOf<MatchResult>()
            for (tb in textblockRe.findAll(chunk)) {
                val blockHtml = tb.groupValues[1]
                    .replace(brTagRe, "\n")
                    .replace(pCloseRe, "\n")
                val lines = blockHtml.split('\n').map { stripHtmlTags(it) }.filter { it.isNotEmpty() }
                var li = 0
                while (li < lines.size) {
                    val mm = matchLineRe.matchEntire(lines[li])
                    if (mm != null) {
                        val winner = mm.groupValues[1].trim()
                        val score = mm.groupValues[2].replace(" ", "")
                        val loser = mm.groupValues[3].trim()
                        var division = ""
                        if (li + 1 < lines.size && matchLineRe.matchEntire(lines[li + 1]) == null) {
                            division = lines[li + 1]
                            li++
                        }
                        matches += MatchResult(winner, score, loser, division)
                    }
                    li++
                }
            }

            if (matches.isNotEmpty() || dateLoc.isNotEmpty()) {
                events += ResultEvent(title, dateLoc, matches)
            }
        }
        return events
    }

    fun parseAthleteMediaJson(wpJson: String): Map<String, String> {
        val arr = runCatching { json.parseToJsonElement(wpJson).jsonArray }.getOrNull() ?: return emptyMap()
        val map = LinkedHashMap<String, String>()
        for (el in arr) {
            val obj = el as? JsonObject ?: continue
            var title = decodeHtmlEntities(
                obj["title"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content?.trim().orEmpty()
            )
            val url = obj["source_url"]?.jsonPrimitive?.content?.trim().orEmpty()
            if (title.isEmpty() || url.isEmpty()) continue

            if (!mediaPrefixRe.containsMatchIn(title)) {
                val low = title.lowercase()
                if (mediaExcludeTokens.any { low.contains(it) }) continue
            }

            title = title.replace(mediaPrefixRe, "").replace(mediaSuffixRe, "")
            val norm = normalizeAthleteName(title)
            if (norm.isEmpty()) continue

            map.putIfAbsent(norm, url)
            val compact = norm.replace(" ", "")
            if (compact.isNotEmpty()) map.putIfAbsent(compact, url)

            val parts = norm.split(' ').filter { it.isNotEmpty() }
            if (parts.size in 2..4) {
                map.putIfAbsent("${parts.first()}${parts.last().first()}", url)
            }
        }
        return map
    }
}
