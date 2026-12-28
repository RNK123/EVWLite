package com.evwlite.app.model

import androidx.compose.runtime.Immutable
import kotlinx.serialization.Serializable

@Immutable
@Serializable
data class EventSummary(
    val id: Int,
    val slug: String,
    val title: String,
    val sortOrder: Int = 0,
    val location: String = "",
    val bannerUrl: String = "",
    val ppvUrl: String = "",
    val ticketsUrl: String = "",
    val link: String = "",
    val startTimeUtcMs: Long = 0L,
    val isUpcoming: Boolean = false,
    val modifiedIso: String = ""
)

@Immutable
data class HomeHeroEvent(
    val title: String,
    val slug: String = "",
    val promo: String = "",
    val number: Int = 0,
    val location: String = "",
    val year: Int = 0,
    val month: Int = 0,
    val day: Int = 0,
    val hour: Int = 0,
    val minute: Int = 0,
    val tzOffsetMin: Int = 0,
    val startTimeUtcMs: Long = 0L,
    val bannerUrl: String = "",
    val heroSectionClass: String = "",
    val aviaCssUrl: String = "",
    val ppvUrl: String = "",
    val ticketsUrl: String = "",
    val detailsUrl: String = ""
)

@Immutable
data class Matchup(
    val title: String,
    val imageUrl: String,
    val section: String = DEFAULT_MATCH_SECTION,
    val caption: String = "",
    val arm: String = "",
    val weightClass: String = "",
    val stakes: String = "",
    val boutNumber: Int = 0,
    val athleteA: String = "",
    val athleteB: String = ""
)

@Immutable
data class EventDetail(
    val id: Int,
    val slug: String = "",
    val title: String,
    val dateLine: String = "",
    val timings: List<String> = emptyList(),
    val matchups: List<Matchup> = emptyList()
)

@Immutable
data class RankedAthlete(
    val rank: Int,
    val name: String,
    val country: String = "",
    val photoUrl: String = "",
    val movement: String = ""
)

@Immutable
data class RankingDivision(
    val title: String,
    val weightSubtitle: String = "",
    val arm: String = "Other",
    val champion: RankedAthlete,
    val athletes: List<RankedAthlete> = emptyList()
)

@Immutable
data class MatchResult(
    val winner: String,
    val score: String,
    val loser: String,
    val division: String = ""
)

@Immutable
data class ResultEvent(
    val title: String,
    val dateLocation: String = "",
    val matches: List<MatchResult> = emptyList()
)

@Immutable
@Serializable
data class PortalTile(
    val sectionIdx: Int,
    val tileIdx: Int,
    val title: String,
    val subtitle: String = "",
    val duration: String = "",
    val thumbnailUrl: String = "",
    val progress: Float = 0f,
    val status: String = ""
)

@Immutable
@Serializable
data class PortalSection(
    val title: String,
    val tiles: List<PortalTile> = emptyList()
)

@Immutable
@Serializable
data class PortalCatalog(
    val loggedIn: Boolean = false,
    val authKnown: Boolean = false,
    val hasSignInModal: Boolean = false,
    val loading: Boolean = true,
    val sections: List<PortalSection> = emptyList()
)

@Immutable
@Serializable
data class PortalDialogAction(
    val index: Int,
    val label: String,
    val kind: String = "other"
)

@Immutable
@Serializable
data class PortalDialogState(
    val open: Boolean = false,
    val title: String = "",
    val description: String = "",
    val imageUrl: String = "",
    val actions: List<PortalDialogAction> = emptyList()
)

@Immutable
@Serializable
data class PlayerState(
    val hasVideo: Boolean = false,
    val paused: Boolean = true,
    val buffering: Boolean = false,
    val currentTime: Double = 0.0,
    val duration: Double = 0.0,
    val isLive: Boolean = false,
    val muted: Boolean = false,
    val playbackRate: Double = 1.0,
    val videoWidth: Int = 0,
    val videoHeight: Int = 0,
    val title: String = ""
)

fun formatPlaybackTime(seconds: Double): String {
    if (!seconds.isFinite() || seconds < 0.0) return "0:00"
    val total = seconds.toLong()
    val h = total / 3600
    val m = (total % 3600) / 60
    val s = total % 60
    return if (h > 0) "%d:%02d:%02d".format(h, m, s) else "%d:%02d".format(m, s)
}

const val DEFAULT_MATCH_SECTION = "Main Card"

/** Which pass a matchup belongs to (derived from the event page section headings). */
enum class MatchTier(
    val labelFr: String,
    val accessFr: String,
    val badgeFr: String
) {
    MAIN("Carte principale", "Inclus dans le PPV Main Card", "MAIN CARD"),
    EXTENDED("Extended Pass", "Inclus dans l'Extended Pass", "EXTENDED"),
    PRELIM("Préliminaires", "Gratuit sur la chaîne YouTube", "GRATUIT"),
    OTHER("Autres combats", "", "AUTRES")
}

fun matchTierOf(section: String): MatchTier {
    val s = section.lowercase()
    return when {
        s.contains("extended") -> MatchTier.EXTENDED
        s.contains("prelim") || s.contains("undercard") || s.contains("youtube") || s.contains("free") -> MatchTier.PRELIM
        s.contains("main") -> MatchTier.MAIN
        else -> MatchTier.OTHER
    }
}

val Matchup.tier: MatchTier get() = matchTierOf(section)

/** Tier advertised by a portal tile title (« … Extended Pass », « … Main Card »), if any. */
fun portalTileTier(title: String): MatchTier? {
    val t = title.lowercase()
    return when {
        t.contains("extended pass") -> MatchTier.EXTENDED
        t.contains("main card") -> MatchTier.MAIN
        else -> null
    }
}

private val eventNumberRe = Regex("""\d+""")

/**
 * Matchups of [detail] included in a portal tile, when the tile names a tier and refers
 * to the same event number (e.g. tile « East vs West 28 - Extended Pass » ↔ event « EVW28 »).
 */
fun includedMatchupsForTile(tileTitle: String, detail: EventDetail?): Pair<MatchTier, List<Matchup>>? {
    val d = detail ?: return null
    val tier = portalTileTier(tileTitle) ?: return null
    val eventNumber = eventNumberRe.find(d.title)?.value
    if (eventNumber != null) {
        val tileNumbers = eventNumberRe.findAll(tileTitle).map { it.value }.toList()
        if (eventNumber !in tileNumbers) return null
    }
    val list = d.matchups.filter { it.tier == tier }
    return if (list.isEmpty()) null else tier to list
}
