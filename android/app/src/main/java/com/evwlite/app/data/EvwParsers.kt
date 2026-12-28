package com.evwlite.app.data

import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.HomeHeroEvent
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
import java.util.Calendar
import java.util.TimeZone

object EvwParsers {
    private val json = Json { ignoreUnknownKeys = true }
    private val htmlBlockOpts = setOf(RegexOption.IGNORE_CASE, RegexOption.DOT_MATCHES_ALL)

    private val wsRe = Regex("\\s+")
    private val brTagRe = Regex("<br\\s*/?>", RegexOption.IGNORE_CASE)
    private val pCloseRe = Regex("</p>", RegexOption.IGNORE_CASE)

    private val slugRe = Regex("^(evw|kott?)-?(\\d+)(?:-(?:matches|card|event))?$", RegexOption.IGNORE_CASE)
    private val heroTitleNumRe = Regex("\\b(evw|kott?|east\\s+vs\\.?\\s+west|king\\s+of\\s+the\\s+table)\\s*[-#]?\\s*(\\d+)\\b", RegexOption.IGNORE_CASE)
    private val eventTitleOrSlugRe = Regex(
        "(?:east\\s+vs\\.?\\s+west|east-vs-west|evw|king\\s+of\\s+the\\s+table|king-of-the-table|kott?)[\\s#-]+(\\d+|[IVXLC]+)\\b",
        RegexOption.IGNORE_CASE
    )
    private val boutFilenameRe = Regex("(?:evw|kott?)\\d*[-_](\\d{1,2})[-_]", RegexOption.IGNORE_CASE)
    private val armRightFilenameRe = Regex("(?:^|[-_/])(right|rh)(?:[-_./]|$)", RegexOption.IGNORE_CASE)
    private val armLeftFilenameRe = Regex("(?:^|[-_/])(left|lh)(?:[-_./]|$)", RegexOption.IGNORE_CASE)
    private val weightFilenameRe = Regex("(115kg|105kg|95kg|85kg|77kg|70kg|shw|lhw)", RegexOption.IGNORE_CASE)
    private val masonryContentRe = Regex("class=[\"'][^\"']*av-masonry-entry-content[^\"']*[\"'][^>]*>(.*?)</div>", htmlBlockOpts)
    private val embeddedEventNumRe = Regex("(evw|kott?)-?(\\d+)", RegexOption.IGNORE_CASE)
    private val aviaCssLinkRe = Regex("<link\\b[^>]*href=[\"']([^\"']*dynamic_avia/avia_posts_css/post-\\d+\\.css[^\"']*)[\"'][^>]*>", RegexOption.IGNORE_CASE)
    private val avTokenRe = Regex("\\b(av-[a-z0-9-]+)\\b", RegexOption.IGNORE_CASE)
    private val heroSectionStartRe = Regex("<div\\b[^>]*id=[\"']av_section_1[\"'][^>]*>|<div\\b[^>]*class=[\"'][^\"']*home-hero[^\"']*[\"'][^>]*>", RegexOption.IGNORE_CASE)
    private val h1Re = Regex("<h1\\b[^>]*>(.*?)</h1>", htmlBlockOpts)
    private val countdownDivRe = Regex("<div\\b[^>]*class=[\"'][^\"']*av-countdown-timer[^\"']*[\"'][^>]*>", RegexOption.IGNORE_CASE)
    private val anchorRe = Regex("<a\\b[^>]*href=[\"']([^\"']+)[\"'][^>]*>(.*?)</a>", htmlBlockOpts)
    private val bgUrlRe = Regex("background-image\\s*:\\s*url\\(\\s*[\"']?([^\"')\\s]+)[\"']?\\s*\\)", RegexOption.IGNORE_CASE)
    private val isoDatePrefixRe = Regex("^(\\d{4})-(\\d{2})-(\\d{2})(?:[T ](\\d{2}):(\\d{2})(?::(\\d{2}))?)?")
    private val subheadingStartsInRe = Regex("[,\\s]*starts\\s+in\\s*$", RegexOption.IGNORE_CASE)
    private val subheadingLeadingInRe = Regex("^in\\s+", RegexOption.IGNORE_CASE)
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

    private fun parseHtmlAttr(tag: String, attrName: String): String? {
        val re = Regex("\\b${Regex.escape(attrName)}\\s*=\\s*[\"']([^\"']*)[\"']", RegexOption.IGNORE_CASE)
        return re.find(tag)?.groupValues?.get(1)?.trim()
    }

    private fun parseIsoToUtcMs(iso: String): Long {
        val m = isoDatePrefixRe.find(iso.trim()) ?: return 0L
        val year = m.groupValues[1].toIntOrNull() ?: return 0L
        val month = m.groupValues[2].toIntOrNull() ?: return 0L
        val day = m.groupValues[3].toIntOrNull() ?: return 0L
        val hour = m.groupValues[4].toIntOrNull() ?: 0
        val minute = m.groupValues[5].toIntOrNull() ?: 0
        val second = m.groupValues[6].toIntOrNull() ?: 0
        return runCatching {
            val cal = Calendar.getInstance(TimeZone.getTimeZone("UTC"))
            cal.isLenient = false
            cal.clear()
            cal.set(year, month - 1, day, hour, minute, second)
            cal.timeInMillis
        }.getOrDefault(0L)
    }

    private fun computeCountdownUtcMs(
        year: Int,
        month: Int,
        day: Int,
        hour: Int,
        minute: Int,
        tzOffsetMin: Int
    ): Long {
        if (year <= 0 || month !in 1..12 || day !in 1..31) return 0L
        if (hour !in 0..23 || minute !in 0..59) return 0L
        return runCatching {
            val cal = Calendar.getInstance(TimeZone.getTimeZone("UTC"))
            cal.isLenient = false
            cal.clear()
            cal.set(year, month - 1, day, hour, minute, 0)
            cal.timeInMillis - tzOffsetMin * 60_000L
        }.getOrDefault(0L)
    }

    fun wpJsonArraySize(wpJson: String): Int =
        runCatching { json.parseToJsonElement(wpJson).jsonArray.size }.getOrDefault(0)

    private fun isAllowedEvwHttpsUrl(rawUrl: String): Boolean {
        val uri = runCatching { java.net.URI(rawUrl.trim()) }.getOrNull() ?: return false
        if (!uri.scheme.equals("https", ignoreCase = true)) return false
        val host = uri.host?.lowercase() ?: return false
        return host == "evwsports.com" || host.endsWith(".evwsports.com")
    }

    private fun canonicalPromo(raw: String): String {
        val low = raw.lowercase()
        return if (low.startsWith("evw") || low.startsWith("east")) "evw" else "kott"
    }

    private fun isUrlStaleForEvent(url: String, expectedPromo: String, expectedNum: Int): Boolean {
        if (url.isBlank() || expectedNum <= 0) return false
        for (m in embeddedEventNumRe.findAll(url)) {
            val foundPromo = canonicalPromo(m.groupValues[1])
            val foundNum = m.groupValues[2].toIntOrNull() ?: continue
            if (foundPromo == expectedPromo && foundNum != expectedNum) {
                return true
            }
        }
        return false
    }

    fun extractAviaHeroCssUrl(html: String): String? =
        aviaCssLinkRe.find(html)
            ?.groupValues?.get(1)
            ?.let { decodeHtmlEntities(it).trim() }
            ?.takeIf { isAllowedEvwHttpsUrl(it) }

    fun extractHeroBgFromAviaCss(css: String, sectionClass: String): String {
        if (css.isBlank() || sectionClass.isBlank()) return ""
        val escaped = Regex.escape(sectionClass.trim())
        val ruleRe = Regex("[^}]*$escaped[^}]*\\{([^}]*)\\}", htmlBlockOpts)
        for (m in ruleRe.findAll(css)) {
            val body = m.groupValues[1]
            val urlMatch = bgUrlRe.find(body)
            if (urlMatch != null) {
                return decodeHtmlEntities(urlMatch.groupValues[1]).trim()
            }
        }
        return ""
    }

    private fun isRomanChar(c: Char): Boolean = when (c.lowercaseChar()) {
        'i', 'v', 'x', 'l', 'c' -> true
        else -> false
    }

    private fun romanCharValue(c: Char): Int = when (c.lowercaseChar()) {
        'i' -> 1
        'v' -> 5
        'x' -> 10
        'l' -> 50
        'c' -> 100
        else -> 0
    }

    private fun intToRomanCanonical(n: Int): String {
        if (n !in 1..99) return ""
        val tens = arrayOf("", "X", "XX", "XXX", "XL", "L", "LX", "LXX", "LXXX", "XC")
        val ones = arrayOf("", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX")
        return tens[n / 10] + ones[n % 10]
    }

    fun romanToInt(roman: String): Int {
        var total = 0
        var prev = 0
        for (i in roman.length - 1 downTo 0) {
            val v = romanCharValue(roman[i])
            if (v < prev) total -= v else total += v
            prev = v
        }
        return total
    }

    private fun parseRomanStrict(roman: String): Int {
        if (roman.isEmpty() || roman.any { !isRomanChar(it) }) return -1
        val valNum = romanToInt(roman)
        if (valNum !in 1..99) return -1
        val canon = intToRomanCanonical(valNum)
        return if (canon.equals(roman, ignoreCase = true)) valNum else -1
    }

    private val allowedSlugSuffixes = setOf("matches", "card", "event", "fight-card")

    /**
     * Parses canonical event slugs like `evw-29`, `east-vs-west-xviii`, `kott-14`,
     * `king-of-the-table-xiv`. Returns `Pair(promo, number)` where promo is `"evw"` or `"kot"`.
     */
    fun parseEventSlug(slug: String): Pair<String, Int>? {
        val s = slug.trim()
        if (s.length < 2) return null
        val low = s.lowercase()
        val (promo, startIdx) = when {
            low.startsWith("east-vs-west") -> "evw" to 12
            low.startsWith("king-of-the-table") -> "kot" to 17
            low.startsWith("evw") -> "evw" to 3
            low.startsWith("kott") -> "kot" to 4
            low.startsWith("kot") -> "kot" to 3
            else -> return null
        }
        var i = startIdx
        if (i < s.length && s[i] == '-') i++
        if (i >= s.length) return null
        val numStart = i
        val num: Int
        if (s[i].isDigit()) {
            var acc = 0L
            while (i < s.length && s[i].isDigit()) {
                acc = acc * 10 + (s[i] - '0')
                if (acc > Int.MAX_VALUE) return null
                i++
            }
            num = acc.toInt()
        } else {
            while (i < s.length && isRomanChar(s[i])) i++
            if (i == numStart) return null
            num = parseRomanStrict(s.substring(numStart, i))
            if (num < 0) return null
        }
        if (i == numStart || num < 1) return null
        if (i < s.length) {
            if (s[i] != '-') return null
            val rest = s.substring(i + 1).lowercase()
            if (rest !in allowedSlugSuffixes) return null
        }
        return promo to num
    }

    /**
     * Parses event titles or slugs like `"East vs. West XVIII"`, `"King of the Table 14"`,
     * `"evw-29"`, `"kott-14"`. Returns `Pair(promo, number)` where promo is `"evw"` or `"kot"`.
     */
    fun parseEventTitleOrSlug(text: String): Pair<String, Int>? {
        val t = text.trim()
        parseEventSlug(t)?.let { return it }
        val m = eventTitleOrSlugRe.find(t) ?: return null
        val numStr = m.groupValues[1]
        val num = if (numStr.isNotEmpty() && numStr[0].isDigit()) {
            numStr.toIntOrNull() ?: return null
        } else {
            parseRomanStrict(numStr).takeIf { it > 0 } ?: return null
        }
        if (num < 1) return null
        val matched = m.value.lowercase()
        val promo = if (matched.contains("evw") || matched.contains("east")) "evw" else "kot"
        return promo to num
    }

    private fun buildFutureHeroSlug(title: String): String {
        val sb = StringBuilder(title.length)
        for (c in title) {
            when {
                c in 'a'..'z' || c in '0'..'9' -> sb.append(c)
                c in 'A'..'Z' -> sb.append(c.lowercaseChar())
                c == ' ' || c == '-' || c == '_' -> {
                    if (sb.isNotEmpty() && sb[sb.length - 1] != '-') sb.append('-')
                }
            }
        }
        val cleaned = sb.toString().trim('-')
        return if (cleaned.isNotEmpty()) "hero-$cleaned" else ""
    }

    fun parseMatchCaptionAndUrl(
        title: String,
        imageUrl: String,
        section: String,
        caption: String
    ): Matchup {
        val (athleteA, athleteB) = MatchMetadata.splitMatchupAthletes(title)
        val filename = imageUrl.substringAfterLast('/')
        var boutNumber = boutFilenameRe.find(filename)?.groupValues?.get(1)?.toIntOrNull() ?: 0
        val parsed = MatchMetadata.parseDivisionText(caption)
        var arm = parsed.arm
        var weightClass = parsed.weightClass
        val stakes = parsed.stakes
        if (boutNumber == 0 || arm.isEmpty() || weightClass.isEmpty()) {
            val (fnBout, fnArm, fnWeight) = MatchMetadata.parseFilenameMetadata(imageUrl)
            if (boutNumber == 0 && fnBout > 0) boutNumber = fnBout
            if (arm.isEmpty() && fnArm.isNotEmpty()) arm = fnArm
            if (weightClass.isEmpty() && fnWeight.isNotEmpty()) weightClass = fnWeight
        }
        if (arm.isEmpty()) {
            arm = when {
                armRightFilenameRe.containsMatchIn(filename) -> "Right"
                armLeftFilenameRe.containsMatchIn(filename) -> "Left"
                else -> ""
            }
        }
        if (weightClass.isEmpty()) {
            weightFilenameRe.find(filename)?.groupValues?.get(1)?.let { weightClass = it.lowercase() }
        }
        return Matchup(
            title = title,
            imageUrl = imageUrl,
            section = section,
            caption = caption,
            arm = arm,
            weightClass = weightClass,
            stakes = stakes,
            boutNumber = boutNumber,
            athleteA = athleteA,
            athleteB = athleteB
        )
    }

    fun parseHomeHeroEvent(
        html: String,
        cssOpt: String? = null,
        nowUtcMs: Long = System.currentTimeMillis()
    ): HomeHeroEvent? {
        if (html.isBlank()) return null
        val startMatch = heroSectionStartRe.find(html) ?: return null
        val sectionTag = startMatch.value
        val sectionStart = startMatch.range.first
        val nextSection = aviaSectionRe.find(html, startMatch.range.last + 1)
        val sectionHtml = html.substring(sectionStart, nextSection?.range?.first ?: html.length)

        val title = h1Re.find(sectionHtml)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()
        if (title.isBlank()) return null

        val promoNum = parseEventTitleOrSlug(title)
        val promo = promoNum?.first.orEmpty()
        val num = promoNum?.second ?: 0

        val rawSubheading = subheadingRe.find(sectionHtml)?.groupValues?.get(1)?.let { stripHtmlTags(it) }.orEmpty()
        val location = rawSubheading
            .replace(subheadingLeadingInRe, "")
            .replace(subheadingStartsInRe, "")
            .trim()
            .trimEnd(',', '.', ' ')

        val cdTag = countdownDivRe.find(sectionHtml)?.value
        val year = cdTag?.let { parseHtmlAttr(it, "data-year")?.toIntOrNull() } ?: 0
        val month = cdTag?.let { parseHtmlAttr(it, "data-month")?.toIntOrNull() } ?: 0
        val day = cdTag?.let { parseHtmlAttr(it, "data-day")?.toIntOrNull() } ?: 0
        val hour = cdTag?.let { parseHtmlAttr(it, "data-hour")?.toIntOrNull() } ?: 0
        val minute = cdTag?.let { parseHtmlAttr(it, "data-minute")?.toIntOrNull() } ?: 0
        val tzOffsetMin = cdTag?.let { parseHtmlAttr(it, "data-timezone")?.toIntOrNull() } ?: 0
        val startTimeUtcMs = computeCountdownUtcMs(year, month, day, hour, minute, tzOffsetMin)
        val isUpcoming = startTimeUtcMs > 0L && startTimeUtcMs > nowUtcMs

        val slug = when {
            promo.isNotEmpty() && num > 0 -> "$promo$num"
            isUpcoming -> buildFutureHeroSlug(title)
            else -> ""
        }

        var ppvUrl = ""
        var ticketsUrl = ""
        var detailsUrl = ""
        if (promo.isNotEmpty() && num > 0 || isUpcoming) {
            for (a in anchorRe.findAll(sectionHtml)) {
                val href = decodeHtmlEntities(a.groupValues[1]).trim()
                val label = stripHtmlTags(a.groupValues[2]).lowercase()
                if (href.isEmpty()) continue
                if (promo.isNotEmpty() && num > 0 && isUrlStaleForEvent(href, promo, num)) continue
                when {
                    ppvUrl.isEmpty() && label.contains("ppv") -> ppvUrl = href
                    ticketsUrl.isEmpty() && label.contains("ticket") -> ticketsUrl = href
                    detailsUrl.isEmpty() && (label.contains("event detail") || label.contains("details")) -> detailsUrl = href
                }
            }
        }

        val heroSectionClass = avTokenRe.findAll(sectionTag)
            .map { it.groupValues[1] }
            .firstOrNull { tok ->
                !tok.equals("av-section", ignoreCase = true) &&
                    !tok.startsWith("av-mini-", ignoreCase = true) &&
                    !tok.startsWith("av-small-", ignoreCase = true) &&
                    !tok.startsWith("av-medium-", ignoreCase = true) &&
                    !tok.startsWith("av-desktop-", ignoreCase = true)
            }.orEmpty()
        val aviaCssUrl = extractAviaHeroCssUrl(html).orEmpty()
        val bannerUrl = if (!cssOpt.isNullOrBlank() && heroSectionClass.isNotEmpty()) {
            extractHeroBgFromAviaCss(cssOpt, heroSectionClass)
        } else {
            ""
        }

        return HomeHeroEvent(
            title = title,
            slug = slug,
            promo = promo,
            number = num,
            location = location,
            year = year,
            month = month,
            day = day,
            hour = hour,
            minute = minute,
            tzOffsetMin = tzOffsetMin,
            startTimeUtcMs = startTimeUtcMs,
            bannerUrl = bannerUrl,
            heroSectionClass = heroSectionClass,
            aviaCssUrl = aviaCssUrl,
            ppvUrl = ppvUrl,
            ticketsUrl = ticketsUrl,
            detailsUrl = detailsUrl
        )
    }

    private fun eventRecencySortKey(ev: EventSummary): Long {
        if (ev.startTimeUtcMs > 0L) return ev.startTimeUtcMs
        return parseIsoToUtcMs(ev.modifiedIso)
    }

    fun sortEvents(events: List<EventSummary>): List<EventSummary> =
        events.sortedWith(
            compareByDescending<EventSummary> { it.isUpcoming }
                .thenByDescending { eventRecencySortKey(it) }
                .thenByDescending { it.sortOrder }
        )

    private fun isEvwHomepageRootUrl(rawUrl: String): Boolean {
        val trimmed = rawUrl.trim()
        if (trimmed.isEmpty()) return true
        val noQuery = trimmed.substringBefore('#').substringBefore('?').trimEnd('/')
        return noQuery.equals("https://evwsports.com", ignoreCase = true) ||
            noQuery.equals("https://www.evwsports.com", ignoreCase = true)
    }

    fun mergeHeroEvent(
        events: List<EventSummary>,
        hero: HomeHeroEvent?,
        nowMs: Long = System.currentTimeMillis()
    ): List<EventSummary> {
        if (hero == null) return sortEvents(events)
        val heroUpcoming = hero.startTimeUtcMs > nowMs
        val matchIdx = events.indexOfFirst { ev ->
            if (hero.slug.isNotEmpty() && ev.slug.equals(hero.slug, ignoreCase = true)) return@indexOfFirst true
            val parsed = parseEventSlug(ev.slug) ?: parseEventTitleOrSlug(ev.title) ?: return@indexOfFirst false
            hero.promo.isNotEmpty() && hero.number > 0 && parsed.first == hero.promo && parsed.second == hero.number
        }
        val merged = if (matchIdx >= 0) {
            events.mapIndexed { idx, ev ->
                if (idx != matchIdx) ev
                else ev.copy(
                    location = hero.location.ifEmpty { ev.location },
                    bannerUrl = hero.bannerUrl.ifEmpty { ev.bannerUrl },
                    ppvUrl = hero.ppvUrl.ifEmpty { ev.ppvUrl },
                    ticketsUrl = hero.ticketsUrl.ifEmpty { ev.ticketsUrl },
                    link = if (!isEvwHomepageRootUrl(hero.detailsUrl)) hero.detailsUrl else ev.link,
                    startTimeUtcMs = if (hero.startTimeUtcMs > 0L) hero.startTimeUtcMs else ev.startTimeUtcMs,
                    isUpcoming = heroUpcoming || ev.isUpcoming
                )
            }
        } else {
            val synthetic = EventSummary(
                id = 0,
                slug = hero.slug.ifEmpty { "hero-event" },
                title = hero.title,
                sortOrder = (if (hero.promo == "evw") 1 else 0) + hero.number * 10,
                location = hero.location,
                bannerUrl = hero.bannerUrl,
                ppvUrl = hero.ppvUrl,
                ticketsUrl = hero.ticketsUrl,
                link = if (!isEvwHomepageRootUrl(hero.detailsUrl)) hero.detailsUrl else "https://evwsports.com/",
                startTimeUtcMs = hero.startTimeUtcMs,
                isUpcoming = heroUpcoming
            )
            listOf(synthetic) + events
        }
        return sortEvents(merged)
    }

    private fun parseTribeDateMs(el: kotlinx.serialization.json.JsonElement?): Long {
        if (el == null) return 0L
        val prim = el as? kotlinx.serialization.json.JsonPrimitive ?: return 0L
        val raw = prim.content.trim()
        if (raw.isEmpty()) return 0L
        raw.toLongOrNull()?.let { n ->
            if (n > 1_000_000_000_000L) return n
            if (n > 1_000_000_000L) return n * 1000L
        }
        return parseIsoToUtcMs(raw)
    }

    fun parseTribeEventsJson(
        tribeJson: String,
        nowUtcMs: Long = System.currentTimeMillis()
    ): List<EventSummary> {
        val root = runCatching { json.parseToJsonElement(tribeJson) }.getOrNull() ?: return emptyList()
        val arr = when (root) {
            is JsonArray -> root
            is JsonObject -> (root["events"] as? JsonArray) ?: (root["data"] as? JsonArray)
            else -> null
        } ?: return emptyList()

        val now = if (nowUtcMs > 0L) nowUtcMs else System.currentTimeMillis()
        val out = mutableListOf<EventSummary>()

        for (el in arr) {
            val o = el as? JsonObject ?: continue
            val tribeId = o["id"]?.jsonPrimitive?.let { p ->
                p.intOrNull ?: p.content.trim().toIntOrNull()
            } ?: 0

            val titleEl = o["title"]
            val rawTitle = when (titleEl) {
                is JsonObject -> titleEl["rendered"]?.jsonPrimitive?.content.orEmpty()
                is kotlinx.serialization.json.JsonPrimitive -> titleEl.content
                else -> ""
            }
            val title = decodeHtmlEntities(rawTitle.trim())

            var slug = o["slug"]?.jsonPrimitive?.content?.trim().orEmpty()
            if (slug.isEmpty()) {
                parseEventTitleOrSlug(title)?.let { (p, n) -> slug = "$p$n" }
            }

            var startMs = 0L
            for (key in listOf("utc_start_date", "start_date_utc", "start_utc", "start", "start_date", "date", "dateTime")) {
                startMs = parseTribeDateMs(o[key])
                if (startMs > 0L) break
            }
            val isUpcoming = startMs > 0L && startMs > now

            var location = ""
            when (val loc = o["location"]) {
                is kotlinx.serialization.json.JsonPrimitive -> location = loc.content.trim()
                is JsonObject -> {
                    location = loc["full"]?.jsonPrimitive?.content?.trim().orEmpty()
                        .ifEmpty { loc["city"]?.jsonPrimitive?.content?.trim().orEmpty() }
                }
                else -> Unit
            }
            if (location.isEmpty()) {
                when (val venueEl = o["venue"]) {
                    is kotlinx.serialization.json.JsonPrimitive -> location = venueEl.content.trim()
                    is JsonObject -> {
                        val parts = listOf("venue", "city", "country").mapNotNull { k ->
                            (venueEl[k] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim()?.takeIf { it.isNotEmpty() }
                        }
                        location = parts.joinToString(", ")
                    }
                    else -> Unit
                }
            }
            if (location.isEmpty()) {
                location = (o["city"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim().orEmpty()
            }

            val link = (o["url"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim().orEmpty()
                .ifEmpty { (o["link"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim().orEmpty() }
                .ifEmpty { "https://evwsports.com/" }

            val bannerUrl = when (val img = o["image"]) {
                is kotlinx.serialization.json.JsonPrimitive -> img.content.trim()
                is JsonObject -> (img["url"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim().orEmpty()
                else -> ""
            }.ifEmpty { (o["bannerUrl"] as? kotlinx.serialization.json.JsonPrimitive)?.content?.trim().orEmpty() }

            val parsed = parseEventSlug(slug) ?: parseEventTitleOrSlug(title) ?: parseEventTitleOrSlug(slug)
            if (parsed == null && !isUpcoming) continue
            val sortOrder = parsed?.let { (p, n) -> n * 10 + if (p == "evw") 1 else 0 } ?: 0

            out += EventSummary(
                id = tribeId,
                slug = slug,
                title = title,
                sortOrder = sortOrder,
                location = location,
                bannerUrl = bannerUrl,
                link = link,
                startTimeUtcMs = startMs,
                isUpcoming = isUpcoming
            )
        }
        return out
    }

    fun mergeTribeEventsIntoList(
        events: MutableList<EventSummary>,
        tribeEvents: List<EventSummary>,
        nowUtcMs: Long = System.currentTimeMillis()
    ) {
        val now = if (nowUtcMs > 0L) nowUtcMs else System.currentTimeMillis()
        for (tribe in tribeEvents) {
            val tribeParsed = parseEventSlug(tribe.slug) ?: parseEventTitleOrSlug(tribe.title)
            val matchIdx = events.indexOfFirst { ev ->
                val sameSlug = tribe.slug.isNotEmpty() && ev.slug.equals(tribe.slug, ignoreCase = true)
                val evParsed = parseEventSlug(ev.slug) ?: parseEventTitleOrSlug(ev.title)
                val sameNum = tribeParsed != null && evParsed != null &&
                    tribeParsed.first == evParsed.first && tribeParsed.second == evParsed.second
                sameSlug || sameNum
            }
            if (matchIdx >= 0) {
                val ev = events[matchIdx]
                val nextStart = if (tribe.startTimeUtcMs > 0L) tribe.startTimeUtcMs else ev.startTimeUtcMs
                events[matchIdx] = ev.copy(
                    title = tribe.title.ifEmpty { ev.title },
                    location = tribe.location.ifEmpty { ev.location },
                    bannerUrl = tribe.bannerUrl.ifEmpty { ev.bannerUrl },
                    ppvUrl = tribe.ppvUrl.ifEmpty { ev.ppvUrl },
                    ticketsUrl = tribe.ticketsUrl.ifEmpty { ev.ticketsUrl },
                    link = if (tribe.link.isNotEmpty() && tribe.link != "https://evwsports.com/") tribe.link else ev.link,
                    startTimeUtcMs = nextStart,
                    isUpcoming = if (tribe.startTimeUtcMs > 0L) tribe.startTimeUtcMs > now else ev.isUpcoming
                )
            } else {
                val syntheticId = when {
                    tribe.id < 0 -> tribe.id
                    tribe.id > 0 -> -100_000 - tribe.id
                    else -> -100_000
                }
                events.add(
                    0,
                    tribe.copy(
                        id = syntheticId,
                        isUpcoming = if (tribe.startTimeUtcMs > 0L) tribe.startTimeUtcMs > now else tribe.isUpcoming,
                        link = tribe.link.ifEmpty { "https://evwsports.com/" }
                    )
                )
            }
        }
        val sorted = sortEvents(events)
        events.clear()
        events.addAll(sorted)
    }

    fun combineDiscoveredEvents(
        wpEvents: List<EventSummary>,
        hero: EventSummary?,
        tribeEvents: List<EventSummary>,
        nowUtcMs: Long = System.currentTimeMillis()
    ): List<EventSummary> {
        val now = if (nowUtcMs > 0L) nowUtcMs else System.currentTimeMillis()
        val list = wpEvents.toMutableList()
        if (hero != null) {
            val heroModel = HomeHeroEvent(
                title = hero.title,
                slug = hero.slug,
                promo = parseEventSlug(hero.slug)?.first ?: parseEventTitleOrSlug(hero.title)?.first.orEmpty(),
                number = parseEventSlug(hero.slug)?.second ?: parseEventTitleOrSlug(hero.title)?.second ?: 0,
                location = hero.location,
                startTimeUtcMs = hero.startTimeUtcMs,
                bannerUrl = hero.bannerUrl,
                ppvUrl = hero.ppvUrl,
                ticketsUrl = hero.ticketsUrl,
                detailsUrl = hero.link
            )
            val merged = mergeHeroEvent(list, heroModel, now)
            list.clear()
            list.addAll(merged)
        }
        if (tribeEvents.isNotEmpty()) {
            mergeTribeEventsIntoList(list, tribeEvents, now)
        }
        return sortEvents(list)
    }

    fun parseEventsList(wpJson: String): List<EventSummary> {
        val arr = runCatching { json.parseToJsonElement(wpJson).jsonArray }.getOrNull() ?: return emptyList()
        val out = mutableListOf<EventSummary>()

        for (el in arr) {
            val obj = el as? JsonObject ?: continue
            val slug = obj["slug"]?.jsonPrimitive?.content?.trim() ?: continue
            val id = obj["id"]?.jsonPrimitive?.intOrNull ?: continue
            val title = decodeHtmlEntities(
                obj["title"]?.jsonObject?.get("rendered")?.jsonPrimitive?.content?.trim().orEmpty()
            )
            val parsed = parseEventSlug(slug) ?: continue
            val modifiedIso = obj["modified"]?.jsonPrimitive?.content?.trim().orEmpty()
            val link = obj["link"]?.jsonPrimitive?.content?.trim().orEmpty()
            val promo = parsed.first
            val num = parsed.second
            val sortOrder = num * 10 + if (promo == "evw") 1 else 0
            out += EventSummary(
                id = id,
                slug = slug,
                title = title,
                sortOrder = sortOrder,
                link = link,
                modifiedIso = modifiedIso
            )
        }
        return sortEvents(out)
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
        val obj = parseFirstJsonObject(wpJson) ?: return EventDetail(0, "", "")

        val id = obj["id"]?.jsonPrimitive?.intOrNull ?: 0
        val slug = obj["slug"]?.jsonPrimitive?.content?.trim().orEmpty()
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
            val caption = masonryContentRe.find(inner)?.groupValues?.get(1)
                ?.let { stripHtmlTags(it).trim() }
                .orEmpty()
            matchups += parseMatchCaptionAndUrl(mTitle, imgUrl, activeSection, caption)
        }

        return EventDetail(id = id, slug = slug, title = title, dateLine = dateLine, timings = timings, matchups = matchups)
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
