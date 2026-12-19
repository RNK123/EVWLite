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
        var amp = input.indexOf('&')
        if (amp < 0) return input

        val sb = StringBuilder(input.length)
        var pos = 0
        while (amp >= 0) {
            sb.append(input, pos, amp)
            val semi = input.indexOf(';', amp + 1)
            if (semi > amp + 1 && semi - amp <= 10) {
                val ent = input.substring(amp + 1, semi)
                var replaced = false
                if (ent.startsWith('#')) {
                    val code = if (ent.length >= 2 && (ent[1] == 'x' || ent[1] == 'X')) {
                        ent.substring(2).toIntOrNull(16)
                    } else {
                        ent.substring(1).toIntOrNull(10)
                    }
                    if (code != null && code in 1..0x10FFFF) {
                        sb.append(Character.toChars(code))
                        replaced = true
                    }
                } else {
                    val rep = when (ent) {
                        "amp" -> "&"
                        "lt" -> "<"
                        "gt" -> ">"
                        "quot" -> "\""
                        "apos" -> "'"
                        "nbsp" -> " "
                        "ndash" -> "–"
                        "mdash" -> "—"
                        "rsquo" -> "’"
                        "lsquo" -> "‘"
                        "rdquo" -> "”"
                        "ldquo" -> "“"
                        "hellip" -> "…"
                        else -> null
                    }
                    if (rep != null) {
                        sb.append(rep)
                        replaced = true
                    }
                }
                if (replaced) {
                    pos = semi + 1
                    amp = input.indexOf('&', pos)
                    continue
                }
            }
            sb.append('&')
            pos = amp + 1
            amp = input.indexOf('&', pos)
        }
        sb.append(input, pos, input.length)
        return sb.toString()
    }

    fun stripHtmlTags(html: String): String {
        val firstLt = html.indexOf('<')
        val withoutTags = if (firstLt < 0) {
            html
        } else {
            val n = html.length
            val sb = StringBuilder(n)
            sb.append(html, 0, firstLt)
            var i = firstLt
            while (i < n) {
                if (html[i] == '<') {
                    val gt = html.indexOf('>', i + 1)
                    if (gt >= 0) {
                        if (gt > i + 1) {
                            sb.append(' ')
                            i = gt + 1
                            continue
                        }
                    } else if (i + 1 < n) {
                        val next = html[i + 1]
                        if (next in 'a'..'z' || next in 'A'..'Z' || next == '/') {
                            sb.append(' ')
                            break
                        }
                    }
                }
                sb.append(html[i++])
            }
            sb.toString()
        }
        val decoded = decodeHtmlEntities(withoutTags)
        // Single-pass whitespace collapse + trim
        val out = StringBuilder(decoded.length)
        var inWs = true
        for (i in 0 until decoded.length) {
            val c = decoded[i]
            if (c.isWhitespace()) {
                if (!inWs) {
                    out.append(' ')
                    inWs = true
                }
            } else {
                out.append(c)
                inWs = false
            }
        }
        if (out.isNotEmpty() && out[out.length - 1] == ' ') {
            out.setLength(out.length - 1)
        }
        return out.toString()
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
        val iter = aviaSectionRe.findAll(html).iterator()
        if (!iter.hasNext()) return html

        var cur = iter.next()
        val sb = StringBuilder(html.length)
        sb.append(html, 0, cur.range.first)
        while (true) {
            val next = if (iter.hasNext()) iter.next() else null
            if (!isHiddenOnAllBreakpoints(cur.value)) {
                val end = next?.range?.first ?: html.length
                sb.append(html, cur.range.first, end)
            }
            cur = next ?: break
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
        var headingIdx = 0
        var activeSection = DEFAULT_MATCH_SECTION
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
            while (headingIdx < sectionHeadings.size && sectionHeadings[headingIdx].first < pos) {
                activeSection = sectionHeadings[headingIdx].second
                headingIdx++
            }
            matchups += Matchup(mTitle, imgUrl, activeSection)
        }

        return EventDetail(id, title, dateLine, timings, matchups)
    }

    fun parseRankingsHtml(html: String): List<RankingDivision> {
        val marker = when {
            html.contains("class=\"evw-ranking-block\"") -> "class=\"evw-ranking-block\""
            html.contains("class='evw-ranking-block'") -> "class='evw-ranking-block'"
            else -> return emptyList()
        }

        val divisions = mutableListOf<RankingDivision>()
        var blockPos = html.indexOf(marker)
        while (blockPos >= 0) {
            val blockStart = blockPos + marker.length
            val nextBlock = html.indexOf(marker, blockStart)
            val blockEnd = if (nextBlock >= 0) nextBlock else html.length
            val block = html.substring(blockStart, blockEnd)
            blockPos = nextBlock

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
            val itemMarker = "evw-ranking-item"
            var itemPos = block.indexOf(itemMarker)
            while (itemPos >= 0) {
                val itemStart = itemPos + itemMarker.length
                val nextItem = block.indexOf(itemMarker, itemStart)
                val itemEnd = if (nextItem >= 0) nextItem else block.length
                val item = block.substring(itemStart, itemEnd)
                itemPos = nextItem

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

        val iter = headingRe.findAll(html).iterator()
        if (!iter.hasNext()) return emptyList()

        val events = mutableListOf<ResultEvent>()
        var hm = iter.next()
        while (true) {
            val nextHm = if (iter.hasNext()) iter.next() else null
            val title = stripHtmlTags(hm.groupValues[1])
            if (title.isNotEmpty()) {
                val start = hm.range.first
                val end = nextHm?.range?.first ?: html.length
                val chunk = html.substring(start, end)
                val dateLoc = subheadingRe.find(chunk)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()

                val matches = mutableListOf<MatchResult>()
                for (tb in textblockRe.findAll(chunk)) {
                    val blockHtml = tb.groupValues[1]
                        .replace(brTagRe, "\n")
                        .replace(pCloseRe, "\n")
                    val lines = blockHtml.split('\n').map { stripHtmlTags(it) }.filter { it.isNotEmpty() }
                    var li = 0
                    var curMatch = if (lines.isNotEmpty()) matchLineRe.matchEntire(lines[0]) else null
                    while (li < lines.size) {
                        val mm = curMatch
                        val nextIdx = li + 1
                        val nextMatch = if (nextIdx < lines.size) matchLineRe.matchEntire(lines[nextIdx]) else null
                        if (mm != null) {
                            val winner = mm.groupValues[1].trim()
                            val score = mm.groupValues[2].replace(" ", "")
                            val loser = mm.groupValues[3].trim()
                            var division = ""
                            if (nextIdx < lines.size && nextMatch == null) {
                                division = lines[nextIdx]
                                li = nextIdx + 1
                                curMatch = if (li < lines.size) matchLineRe.matchEntire(lines[li]) else null
                            } else {
                                li = nextIdx
                                curMatch = nextMatch
                            }
                            matches += MatchResult(winner, score, loser, division)
                        } else {
                            li = nextIdx
                            curMatch = nextMatch
                        }
                    }
                }

                if (matches.isNotEmpty() || dateLoc.isNotEmpty()) {
                    events += ResultEvent(title, dateLoc, matches)
                }
            }
            hm = nextHm ?: break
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
