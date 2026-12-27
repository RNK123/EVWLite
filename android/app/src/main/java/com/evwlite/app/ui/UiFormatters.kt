package com.evwlite.app.ui

import com.evwlite.app.data.EvwParsers
import java.time.Instant
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.util.Locale

private val FMT_WS_REGEX = Regex("\\s+")
private val TRAILING_TZ_TOKEN_REGEX = Regex("(?:\\s+(?:z|utc|gmt))+$", RegexOption.IGNORE_CASE)
private val INLINE_ISO_Z_REGEX = Regex("(\\d{1,2}:\\d{2}(?::\\d{2})?)\\s*[zZ](?=$|[\\s,·•|\\-–—])")
private val EDGE_SEP_REGEX = Regex("^[\\s·•|,\\-–—]+|[\\s·•|,\\-–—]+$")
private val DUP_SEP_REGEX = Regex("(?:\\s*[·•|]\\s*){2,}")

fun normalizeAthleteNameKey(name: String): String =
    EvwParsers.normalizeAthleteName(name)

fun cleanDateSubtitle(raw: String): String {
    if (raw.isBlank()) return ""
    var text = raw.replace(FMT_WS_REGEX, " ").trim()
    text = INLINE_ISO_Z_REGEX.replace(text, "$1")
    text = text.replace(TRAILING_TZ_TOKEN_REGEX, "")
    text = text.replace(DUP_SEP_REGEX, " · ")
    val stripped = text.replace(EDGE_SEP_REGEX, "")
    // Strip a second time only if a trailing timezone token remains after removing a dangling separator
    val withoutTz = stripped.replace(TRAILING_TZ_TOKEN_REGEX, "")
    return if (withoutTz.length == stripped.length) stripped.trim() else withoutTz.replace(EDGE_SEP_REGEX, "").trim()
}

fun athleteInitials(name: String): String {
    val n = name.length
    var i = 0
    var firstInitial = '\u0000'
    var secondInitial = '\u0000'
    var lastTokenFirst = '\u0000'
    var tokenCount = 0

    while (i < n) {
        while (i < n && name[i].isWhitespace()) i++
        if (i >= n) break
        var tokFirst = '\u0000'
        var tokSecond = '\u0000'
        while (i < n && !name[i].isWhitespace()) {
            val c = name[i++]
            if (c.isLetterOrDigit()) {
                if (tokFirst == '\u0000') tokFirst = c
                else if (tokSecond == '\u0000') tokSecond = c
            }
        }
        if (tokFirst != '\u0000') {
            if (tokenCount == 0) {
                firstInitial = tokFirst
                secondInitial = tokSecond
            }
            lastTokenFirst = tokFirst
            tokenCount++
        }
    }

    if (tokenCount == 0) return "?"
    if (tokenCount == 1) {
        return if (secondInitial != '\u0000') {
            "${firstInitial.uppercaseChar()}${secondInitial.uppercaseChar()}"
        } else {
            firstInitial.uppercaseChar().toString()
        }
    }
    return "${firstInitial.uppercaseChar()}${lastTokenFirst.uppercaseChar()}"
}

fun lookupAthletePhoto(
    name: String,
    photos: Map<String, String>,
    photosByLastInit: Map<String, String>
): String? {
    val norm = normalizeAthleteNameKey(name)
    if (norm.isEmpty()) return null
    photos[norm]?.let { return it }
    val compact = norm.replace(" ", "")
    photos[compact]?.let { return it }
    val parts = norm.split(' ').filter { it.isNotEmpty() }
    if (parts.size >= 2) {
        val shortKey = "${parts.first()}${parts.last().first()}"
        photos[shortKey]?.let { return it }
        if (parts.last().length >= 4) {
            photosByLastInit["${parts.first().first()}_${parts.last()}"]?.let { return it }
        }
    }
    if (parts.isNotEmpty() && parts.first().length >= 5) {
        photos[parts.first()]?.let { return it }
    }
    return null
}

fun formatDivisionWithWeight(division: String, divisionWeights: Map<String, String>): String {
    val trimmed = division.trim()
    if (trimmed.isEmpty()) return ""
    val low = trimmed.lowercase()
    if (low.contains("kg") || low.contains("lb")) return trimmed

    // Prefer exact match first, then longest matching key to avoid "heavyweight" matching "super heavyweight"
    divisionWeights[low]?.takeIf { it.isNotBlank() }?.let { return "$trimmed · ${it.trim()}" }
    val bestMatch = divisionWeights.entries
        .filter { (k, v) -> k.isNotBlank() && v.isNotBlank() && (low.contains(k) || k.contains(low)) }
        .maxByOrNull { (k, _) -> k.length }
    if (bestMatch != null) {
        return "$trimmed · ${bestMatch.value.trim()}"
    }

    val isWomen = low.contains("women") || low.contains("femme")
    val weight = when {
        low.contains("super heavyweight") -> if (isWomen) "80+ kg" else "115+ kg"
        low.contains("light heavyweight") -> "105 kg"
        low.contains("heavyweight") -> if (isWomen) "80+ kg" else "115 kg"
        low.contains("middleweight") -> if (isWomen) "70 kg" else "95 kg"
        low.contains("welterweight") -> "85 kg"
        low.contains("lightweight") -> if (isWomen) "60 kg" else "77 kg"
        low.contains("featherweight") -> "70 kg"
        else -> ""
    }
    return if (weight.isEmpty()) trimmed else "$trimmed · $weight"
}

fun localizePortalActionLabel(label: String, kind: String): String {
    val trimmed = label.trim()
    if (trimmed.isEmpty()) {
        return when (kind) {
            "buy" -> "Acheter le PPV"
            "watch" -> "Regarder"
            "signin" -> "Se connecter"
            else -> ""
        }
    }
    val low = trimmed.lowercase()
    return when {
        low == "buy ticket" || low == "buy tickets" || low == "buy now" || low == "buy ppv" || low == "purchase" ->
            "Acheter le PPV"
        low == "watch now" || low == "watch" || low == "watch live" || low == "enter stream" || low == "play" ->
            "Regarder"
        low == "watch replay" || low == "rewatch" ->
            "Regarder le replay"
        low == "resume" || low == "continue" || low == "continue watching" ->
            "Reprendre"
        low == "sign in" || low == "log in" || low == "login" ->
            "Se connecter"
        low == "sign up" || low == "register" || low == "create account" ->
            "Créer un compte"
        low == "read more" -> "Lire plus"
        low == "read less" -> "Lire moins"
        else -> trimmed
    }
}

enum class RankMovementKind { UP, DOWN, NEW, NONE }

fun classifyRankMovement(movement: String): RankMovementKind {
    val t = movement.trim()
    if (t.isEmpty()) return RankMovementKind.NONE
    val up = t.uppercase()
    return when {
        t.contains('▲') || t.contains('↑') || t.startsWith("+") -> RankMovementKind.UP
        t.contains('▼') || t.contains('↓') || t.startsWith("-") -> RankMovementKind.DOWN
        up == "NEW" || up == "NOUVEAU" || up.contains("NEW") -> RankMovementKind.NEW
        else -> RankMovementKind.NONE
    }
}

/** Compact sports-broadcast countdown pill text, e.g. "31j 16h 38m". */
fun formatCountdown(targetUtcMs: Long, nowUtcMs: Long): String {
    if (targetUtcMs <= nowUtcMs) return ""
    val remaining = (targetUtcMs - nowUtcMs) / 1000L
    val days = remaining / 86_400L
    val hours = (remaining % 86_400L) / 3_600L
    val minutes = (remaining % 3_600L) / 60L
    val seconds = remaining % 60L
    return when {
        days > 0 -> "${days}j ${hours}h ${minutes.toString().padStart(2, '0')}m"
        hours > 0 -> "${hours}h ${minutes.toString().padStart(2, '0')}m ${seconds.toString().padStart(2, '0')}s"
        else -> "${minutes.toString().padStart(2, '0')}m ${seconds.toString().padStart(2, '0')}s"
    }
}

private val EvwFrenchDateTimeFormatter: DateTimeFormatter =
    DateTimeFormatter.ofPattern("d MMM yyyy · HH:mm", Locale.FRENCH)

/** French-local date + time for an UTC epoch-millis timestamp, e.g. "27 janv. 2027 · 14:00". */
fun formatEventLocalDateTime(utcMs: Long, zoneId: ZoneId = ZoneId.systemDefault()): String {
    if (utcMs <= 0L) return ""
    return EvwFrenchDateTimeFormatter.format(Instant.ofEpochMilli(utcMs).atZone(zoneId))
}
