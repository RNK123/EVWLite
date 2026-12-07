package com.evwlite.app.ui

import com.evwlite.app.data.EvwParsers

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
    text = text.replace(EDGE_SEP_REGEX, "")
    // Strip a second time in case a dangling separator preceded a trailing timezone token
    text = text.replace(TRAILING_TZ_TOKEN_REGEX, "")
    return text.replace(EDGE_SEP_REGEX, "").trim()
}

fun athleteInitials(name: String): String {
    val cleaned = name.trim()
    if (cleaned.isEmpty()) return "?"
    val parts = cleaned.split(FMT_WS_REGEX).mapNotNull { token ->
        val letters = token.filter { it.isLetterOrDigit() }
        letters.takeIf { it.isNotEmpty() }
    }
    if (parts.isEmpty()) return "?"
    if (parts.size == 1) return parts.first().take(2).uppercase()
    return "${parts.first().first()}${parts.last().first()}".uppercase()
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
