package com.evwlite.app.data

import androidx.compose.runtime.Immutable
import com.evwlite.app.model.*
import java.text.Normalizer

@Immutable
data class AthleteTapeInfo(
    val displayName: String = "",
    val canonicalName: String = "",
    val country: String = "",
    val photoUrl: String = "",
    val bestRank: Int = 0,
    val bestRankDivision: String = "",
    val isChampion: Boolean = false,
    val armRank: Int = 0,
    val armRankDivision: String = "",
    val isArmChampion: Boolean = false,
    val careerWins: Int = 0,
    val careerLosses: Int = 0
)

@Immutable
data class HeadToHeadEntry(
    val eventTitle: String,
    val dateLocation: String,
    val winner: String,
    val loser: String,
    val score: String,
    val division: String,
    val isCurrentEvent: Boolean = false
)

@Immutable
data class ResolvedMatchMetadata(
    val eventTitle: String,
    val eventDate: String,
    val title: String,
    val imageUrl: String,
    val section: String,
    val tier: MatchTier,
    val boutNumber: Int,
    val arm: String,
    val weightClass: String,
    val weightLimit: String,
    val stakes: String,
    val rawDivision: String,
    val notes: String,
    val isWomens: Boolean,
    val athleteA: AthleteTapeInfo,
    val athleteB: AthleteTapeInfo,
    val hasResult: Boolean,
    val winner: String,
    val loser: String,
    val score: String,
    val resultEventTitle: String,
    val headToHead: List<HeadToHeadEntry>,
    val winsA: Int,
    val winsB: Int
) {
    fun armDisplayFr(): String = when (arm.lowercase()) {
        "right" -> "Bras droit"
        "left" -> "Bras gauche"
        else -> ""
    }
    fun weightDisplayFr(): String {
        var base = weightClass
        if (isWomens && base.isNotBlank() &&
            !base.contains("Women", ignoreCase = true) &&
            !base.contains("Femmes", ignoreCase = true)
        ) {
            base = "Femmes · $base"
        }
        val rawLimit = weightLimit.trim()
        val cleanedLimit = Regex("^\\(([^()]+)\\)\\s*PLUS$", RegexOption.IGNORE_CASE).matchEntire(rawLimit)
            ?.let { "${it.groupValues[1].trim()}+" }
            ?: Regex("^\\(([^()]+)\\)$").matchEntire(rawLimit)?.groupValues?.get(1)?.trim()
            ?: rawLimit
        if (base.isBlank()) return cleanedLimit
        if (cleanedLimit.isNotBlank() && !base.contains("kg", ignoreCase = true)) {
            return "$base ($cleanedLimit)"
        }
        return base
    }
    fun stakesDisplayFr(): String = when (stakes.lowercase()) {
        "world title" -> "Titre Mondial"
        "interim world title" -> "Titre Mondial Intérimaire"
        "title match" -> "Match pour le Titre"
        "qualifier" -> "Qualification"
        else -> stakes
    }
    fun cardSubtitle(): String {
        val parts = mutableListOf<String>()
        val armFr = armDisplayFr()
        if (armFr.isNotBlank()) parts.add(armFr)
        val wFr = weightDisplayFr()
        if (wFr.isNotBlank()) parts.add(wFr)
        if (stakes.isNotBlank() && !stakes.equals(weightClass, ignoreCase = true) &&
            !stakes.equals("Supermatch", ignoreCase = true)
        ) {
            parts.add(stakesDisplayFr())
        }
        return parts.joinToString(" · ")
    }
}

@Immutable
data class MatchCrossRefContext(
    val rankings: List<RankingDivision> = emptyList(),
    val evwResults: List<ResultEvent> = emptyList(),
    val kottResults: List<ResultEvent> = emptyList(),
    val athleteMedia: Map<String, String> = emptyMap(),
    val divisionWeights: Map<String, String> = emptyMap()
)

object MatchMetadata {

    fun normalizeAthleteNameFuzzy(name: String): String {
        var s = name
        // strip quoted nicknames
        s = Regex("\"[^\"]*\"|'[^']*'").replace(s, "")
        // fold special chars
        val foldMap = mapOf(
            'Ł' to 'L', 'ł' to 'l', 'Ø' to 'O', 'ø' to 'o',
            'Đ' to 'D', 'đ' to 'd', 'ı' to 'i', 'ß' to "ss",
            'Æ' to "AE", 'æ' to "ae", 'Œ' to "OE", 'œ' to "oe"
        )
        val folded = StringBuilder()
        for (c in s) {
            val r = foldMap[c]
            if (r != null) folded.append(r) else folded.append(c)
        }
        s = folded.toString()
        val decomp = Normalizer.normalize(s, Normalizer.Form.NFD)
        val out = StringBuilder()
        for (c in decomp) {
            if (c.code in 0x0300..0x036F) continue
            if (c.isLetterOrDigit() || c.isWhitespace()) out.append(c.lowercaseChar())
        }
        return out.toString().trim().replace(Regex("\\s+"), " ")
    }

    private fun splitTokens(name: String): List<String> =
        normalizeAthleteNameFuzzy(name).split(' ').filter { it.isNotBlank() }

    fun athletesMatchFuzzy(nameA: String, nameB: String): Boolean {
        val a = normalizeAthleteNameFuzzy(nameA)
        val b = normalizeAthleteNameFuzzy(nameB)
        if (a.isEmpty() || b.isEmpty()) return false
        if (a == b) return true
        val ta = a.split(' ')
        val tb = b.split(' ')
        // never collide Devon Larratt vs Auden Larratt
        if (ta.size >= 2 && tb.size >= 2) {
            if (ta.last() == tb.last() && ta.first() != tb.first()) {
                if (ta.first() == "devon" && tb.first() == "auden") return false
                if (ta.first() == "auden" && tb.first() == "devon") return false
            }
        }
        // strict surname + fuzzy first name
        if (ta.size >= 2 && tb.size >= 2 && ta.last() == tb.last()) {
            val f1 = ta.first(); val f2 = tb.first()
            if (f1 == f2) return true
            if (f1.first() == f2.first() && (f1.length <= 2 || f2.length <= 2)) return true
        }
        // reversed 2-token
        if (ta.size == 2 && tb.size == 2) {
            if (ta[0] == tb[1] && ta[1] == tb[0]) return true
        }
        // multi-token subset
        if (ta.size >= 2 && tb.size >= 2) {
            if (ta.toSet().intersect(tb.toSet()).size >= 2) return true
            if (ta.all { it in tb } || tb.all { it in ta }) return true
        }
        return false
    }

    fun splitMatchupAthletes(title: String): Pair<String, String> {
        val parts = title.split(Regex("\\s+vs\\.?\\s+", RegexOption.IGNORE_CASE), limit = 2)
        if (parts.size == 2) return parts[0].trim() to parts[1].trim()
        return title.trim() to ""
    }

    data class ParsedDivision(
        val arm: String,
        val weightClass: String,
        val weightLimit: String,
        val stakes: String,
        val notes: String,
        val isWomens: Boolean
    )

    fun parseDivisionText(
        text: String,
        initialArm: String = "",
        initialWeightClass: String = "",
        initialWeightLimit: String = "",
        initialStakes: String = "",
        initialNotes: String = "",
        initialWomens: Boolean = false
    ): ParsedDivision {
        var arm = initialArm
        var weightClass = initialWeightClass
        var weightLimit = initialWeightLimit
        var stakes = initialStakes
        var notes = initialNotes
        var isWomens = initialWomens
        val low = text.lowercase()
        if (low.contains("right")) arm = "Right"
        if (low.contains("left")) arm = "Left"
        if (low.contains("women")) isWomens = true
        val kgMatch = Regex("(\\d+\\s*kg)").find(text)
        if (kgMatch != null) weightLimit = kgMatch.value.replace(" ", "")
        if (weightClass.isBlank()) weightClass = when {
            low.contains("super heavy") -> "Super Heavyweight"
            low.contains("heavy") -> "Heavyweight"
            low.contains("middle") -> "Middleweight"
            low.contains("welter") -> "Welterweight"
            low.contains("light") -> "Lightweight"
            low.contains("feather") -> "Featherweight"
            else -> weightClass
        }
        if (low.contains("title") || low.contains("champion")) stakes = if (stakes.isBlank()) "Title" else stakes
        if (notes.isBlank() && text.isNotBlank()) notes = text.trim()
        return ParsedDivision(arm, weightClass, weightLimit, stakes, notes, isWomens)
    }

    fun parseFilenameMetadata(imageUrl: String): Triple<Int, String, String> {
        val name = imageUrl.substringAfterLast('/').substringBeforeLast('.')
        var bout = 0
        Regex("-(\\d+)-").find(name)?.groupValues?.get(1)?.toIntOrNull()?.let { bout = it }
        var arm = ""
        if (name.contains("RIGHT", ignoreCase = true)) arm = "Right"
        if (name.contains("LEFT", ignoreCase = true)) arm = "Left"
        var weight = ""
        Regex("(\\d+\\s*kg)").find(name)?.groupValues?.get(1)?.let { weight = it.replace(" ", "") }
        return Triple(bout, arm, weight)
    }

    fun buildDivisionWeightsMap(rankings: List<RankingDivision>): Map<String, String> {
        val map = LinkedHashMap<String, String>()
        for (r in rankings) {
            val key = r.title.lowercase().trim()
            val w = r.weightSubtitle.trim()
            if (key.isNotEmpty() && w.isNotEmpty()) map[key] = w
        }
        return map
    }

    private fun parseEventTitlePromoNum(text: String): Pair<Boolean, Int>? {
        val re = Regex("(evw|kott?|east\\s+vs\\.?\\s+west|king\\s+of\\s+the\\s+table)\\s*[-#]?\\s*(\\d+|[ivxlcdm]+)", RegexOption.IGNORE_CASE)
        val m = re.find(text) ?: return null
        val promo = m.groupValues[1].lowercase()
        val isEvw = promo.startsWith("evw") || promo.startsWith("east")
        val numStr = m.groupValues[2]
        val num = numStr.toIntOrNull() ?: romanToInt(numStr.uppercase())
        return isEvw to num
    }

    private fun romanToInt(s: String): Int {
        val map = mapOf('I' to 1, 'V' to 5, 'X' to 10, 'L' to 50, 'C' to 100, 'D' to 500, 'M' to 1000)
        var total = 0; var prev = 0
        for (c in s.reversed()) {
            val v = map[c] ?: 0
            if (v < prev) total -= v else total += v
            prev = v
        }
        return total
    }

    private fun eventsRepresentSameCard(titleA: String, titleB: String): Boolean {
        val pa = parseEventTitlePromoNum(titleA)
        val pb = parseEventTitlePromoNum(titleB)
        if (pa != null && pb != null) return pa == pb
        val na = normalizeAthleteNameFuzzy(titleA)
        val nb = normalizeAthleteNameFuzzy(titleB)
        return na.isNotEmpty() && na == nb
    }

    // ── scan results for athletes (H2H + career W-L) ──
    private data class Candidate(val ev: ResultEvent, val match: MatchResult, val bonus: Int)

    private fun scanResultsForAthletes(
        meta: ResolvedMatchMetadata,
        allResults: List<ResultEvent>,
        targetEventTitle: String,
        fillCurrentResult: Boolean
    ): ResolvedMatchMetadata {
        val nameA = meta.athleteA.displayName
        val nameB = meta.athleteB.displayName
        if (nameA.isEmpty() && nameB.isEmpty()) return meta

        var athleteA = meta.athleteA
        var athleteB = meta.athleteB
        var careerWinsA = athleteA.careerWins
        var careerLossesA = athleteA.careerLosses
        var careerWinsB = athleteB.careerWins
        var careerLossesB = athleteB.careerLosses

        val headToHead = mutableListOf<HeadToHeadEntry>()
        var winsA = meta.winsA
        var winsB = meta.winsB

        var hasResult = meta.hasResult
        var winner = meta.winner
        var loser = meta.loser
        var score = meta.score
        var resultEventTitle = meta.resultEventTitle
        var rawDivision = meta.rawDivision
        var arm = meta.arm
        var weightClass = meta.weightClass
        var weightLimit = meta.weightLimit
        var stakes = meta.stakes
        var notes = meta.notes
        var isWomens = meta.isWomens

        var bestCurrent: Candidate? = null

        for (rev in allResults) {
            val isTargetEv = targetEventTitle.isNotEmpty() && eventsRepresentSameCard(rev.title, targetEventTitle)
            for (m in rev.matches) {
                val aIsWinner = nameA.isNotEmpty() && athletesMatchFuzzy(nameA, m.winner)
                val aIsLoser = nameA.isNotEmpty() && !aIsWinner && athletesMatchFuzzy(nameA, m.loser)
                val bIsWinner = nameB.isNotEmpty() && athletesMatchFuzzy(nameB, m.winner)
                val bIsLoser = nameB.isNotEmpty() && !bIsWinner && athletesMatchFuzzy(nameB, m.loser)

                if (aIsWinner) careerWinsA++
                else if (aIsLoser) careerLossesA++

                if (bIsWinner) careerWinsB++
                else if (bIsLoser) careerLossesB++

                val isPair = (aIsWinner && bIsLoser) || (bIsWinner && aIsLoser)
                if (!isPair) continue

                headToHead.add(
                    HeadToHeadEntry(
                        eventTitle = rev.title,
                        dateLocation = rev.dateLocation,
                        winner = m.winner,
                        loser = m.loser,
                        score = m.score,
                        division = m.division,
                        isCurrentEvent = isTargetEv
                    )
                )
                if (aIsWinner) winsA++
                else if (bIsWinner) winsB++

                if (fillCurrentResult && isTargetEv) {
                    var bonus = 1
                    if (arm.isNotEmpty()) {
                        val parsedDiv = parseDivisionText(m.division)
                        if (parsedDiv.arm.isNotEmpty()) {
                            if (parsedDiv.arm.equals(arm, ignoreCase = true)) bonus += 10
                            else bonus = 0
                        }
                    }
                    val currentBest = bestCurrent
                    if (currentBest == null || bonus > currentBest.bonus) {
                        bestCurrent = Candidate(rev, m, bonus)
                    }
                }
            }
        }

        val resolvedBest = bestCurrent
        if (fillCurrentResult && resolvedBest != null && resolvedBest.bonus > 0) {
            val m = resolvedBest.match
            hasResult = true
            winner = m.winner
            loser = m.loser
            score = m.score
            resultEventTitle = resolvedBest.ev.title
            if (rawDivision.isEmpty()) rawDivision = m.division

            val parsedDiv = parseDivisionText(m.division)
            if (arm.isEmpty() && parsedDiv.arm.isNotEmpty()) arm = parsedDiv.arm
            if (weightClass.isEmpty() && parsedDiv.weightClass.isNotEmpty()) weightClass = parsedDiv.weightClass
            if (weightLimit.isEmpty() && parsedDiv.weightLimit.isNotEmpty()) weightLimit = parsedDiv.weightLimit
            if (stakes.isEmpty() && parsedDiv.stakes.isNotEmpty()) stakes = parsedDiv.stakes
            if (notes.isEmpty() && parsedDiv.notes.isNotEmpty()) notes = parsedDiv.notes
            if (parsedDiv.isWomens) isWomens = true
        }

        athleteA = athleteA.copy(careerWins = careerWinsA, careerLosses = careerLossesA)
        athleteB = athleteB.copy(careerWins = careerWinsB, careerLosses = careerLossesB)

        return meta.copy(
            athleteA = athleteA,
            athleteB = athleteB,
            headToHead = headToHead,
            winsA = winsA,
            winsB = winsB,
            hasResult = hasResult,
            winner = winner,
            loser = loser,
            score = score,
            resultEventTitle = resultEventTitle,
            rawDivision = rawDivision,
            arm = arm,
            weightClass = weightClass,
            weightLimit = weightLimit,
            stakes = stakes,
            notes = notes,
            isWomens = isWomens
        )
    }

    private fun enrichAthlete(info: AthleteTapeInfo, matchArm: String, ctx: MatchCrossRefContext): AthleteTapeInfo {
        if (info.displayName.isEmpty()) return info
        var info = info.copy(canonicalName = normalizeAthleteNameFuzzy(info.displayName))

        var country = info.country
        var photoUrl = info.photoUrl
        var bestRank = info.bestRank
        var bestRankDivision = info.bestRankDivision
        var isChampion = info.isChampion
        var armRank = info.armRank
        var armRankDivision = info.armRankDivision
        var isArmChampion = info.isArmChampion

        fun considerRanked(ra: RankedAthlete, div: RankingDivision, isChamp: Boolean) {
            if (!athletesMatchFuzzy(info.displayName, ra.name)) return
            val rank = if (isChamp) 1 else (if (ra.rank > 0) ra.rank else 2)
            if (country.isEmpty() && ra.country.isNotEmpty()) country = ra.country
            if (photoUrl.isEmpty() && ra.photoUrl.isNotEmpty()) photoUrl = ra.photoUrl
            if (bestRank == 0 || rank < bestRank) {
                bestRank = rank
                bestRankDivision = div.title
                isChampion = isChamp || (rank == 1)
            }
            if (matchArm.isNotEmpty() && div.arm.equals(matchArm, ignoreCase = true)) {
                if (armRank == 0 || rank < armRank) {
                    armRank = rank
                    armRankDivision = div.title
                    isArmChampion = isChamp || (rank == 1)
                }
            }
        }

        for (div in ctx.rankings) {
            if (div.champion.name.isNotEmpty()) considerRanked(div.champion, div, true)
            for (ra in div.athletes) considerRanked(ra, div, false)
        }

        if (photoUrl.isEmpty() && ctx.athleteMedia.isNotEmpty()) {
            val exactKey = normalizeAthleteNameFuzzy(info.displayName)
            val media = ctx.athleteMedia
            if (media.containsKey(exactKey)) photoUrl = media[exactKey]!!
            else if (media.containsKey(info.canonicalName)) photoUrl = media[info.canonicalName]!!
            else {
                for ((k, v) in media) {
                    if (athletesMatchFuzzy(info.displayName, k)) { photoUrl = v; break }
                }
            }
        }

        return info.copy(
            country = country,
            photoUrl = photoUrl,
            bestRank = bestRank,
            bestRankDivision = bestRankDivision,
            isChampion = isChampion,
            armRank = armRank,
            armRankDivision = armRankDivision,
            isArmChampion = isArmChampion
        )
    }

    private fun lookupWeightLimitFromMap(weightClass: String, isWomens: Boolean, weights: Map<String, String>): String {
        if (weightClass.isEmpty() || weights.isEmpty()) return ""
        val target = weightClass.lowercase()
        var best = ""
        var bestLen = 0
        for ((key, value) in weights) {
            val keyWomens = key.contains("women") || key.contains("female")
            if (keyWomens != isWomens) continue
            if (key.contains(target) || target.contains(key)) {
                if (key.length > bestLen) {
                    bestLen = key.length
                    best = value
                }
            }
        }
        return best
    }

    private fun lookupWeightLimitFallback(weightClass: String, isWomens: Boolean): String {
        val low = weightClass.lowercase()
        if (low.isEmpty() || low.contains("open") || low.contains("supermatch") ||
            low.contains("catchweight") || low == "cw"
        ) return ""
        if (low.contains("super heavyweight") || low.contains("superheavyweight")) return if (isWomens) "80+ kg" else "115+ kg"
        if (low.contains("light heavyweight") || low.contains("lightheavyweight")) return if (isWomens) "75 kg" else "105 kg"
        if (low.contains("heavyweight")) return if (isWomens) "80+ kg" else "115 kg"
        if (low.contains("middleweight")) return if (isWomens) "70 kg" else "95 kg"
        if (low.contains("welterweight")) return if (isWomens) "65 kg" else "85 kg"
        if (low.contains("lightweight")) return if (isWomens) "60 kg" else "77 kg"
        if (low.contains("featherweight")) return if (isWomens) "55 kg" else "70 kg"
        return ""
    }

    private fun finalize(meta: ResolvedMatchMetadata, ctx: MatchCrossRefContext): ResolvedMatchMetadata {
        var isWomens = meta.isWomens
        if (!isWomens) {
            fun divIsWomens(d: String) = d.contains("women", ignoreCase = true) || d.contains("female", ignoreCase = true)
            if (divIsWomens(meta.athleteA.armRankDivision) || divIsWomens(meta.athleteA.bestRankDivision) ||
                divIsWomens(meta.athleteB.armRankDivision) || divIsWomens(meta.athleteB.bestRankDivision)
            ) {
                isWomens = true
            }
        }
        var weightLimit = meta.weightLimit
        if (weightLimit.isEmpty() && meta.weightClass.isNotEmpty()) {
            val weights = if (ctx.divisionWeights.isNotEmpty()) ctx.divisionWeights else buildDivisionWeightsMap(ctx.rankings)
            weightLimit = lookupWeightLimitFromMap(meta.weightClass, isWomens, weights)
            if (weightLimit.isEmpty()) weightLimit = lookupWeightLimitFallback(meta.weightClass, isWomens)
        }
        return meta.copy(isWomens = isWomens, weightLimit = weightLimit)
    }

    fun resolveMatchup(matchup: Matchup, eventTitle: String, eventDate: String, ctx: MatchCrossRefContext): ResolvedMatchMetadata {
        val (leftName, rightName) = if (matchup.athleteA.isNotEmpty()) {
            matchup.athleteA to matchup.athleteB
        } else {
            splitMatchupAthletes(matchup.title)
        }
        val (bout, armHint, weightHint) = parseFilenameMetadata(matchup.imageUrl)
        val parsed = parseDivisionText(matchup.title, armHint, "", weightHint)

        var arm = if (matchup.arm.isNotEmpty()) matchup.arm else parsed.arm
        var weightClass = if (matchup.weightClass.isNotEmpty()) matchup.weightClass else parsed.weightClass
        var weightLimit = parsed.weightLimit
        var stakes = if (matchup.stakes.isNotEmpty()) matchup.stakes else parsed.stakes
        var notes = parsed.notes
        var isWomens = parsed.isWomens

        if (matchup.caption.isNotEmpty()) {
            val p2 = parseDivisionText(matchup.caption, arm, weightClass, weightLimit, stakes, notes, isWomens)
            arm = p2.arm
            weightClass = p2.weightClass
            if (p2.weightLimit.isNotEmpty()) weightLimit = p2.weightLimit
            if (p2.stakes.isNotEmpty()) stakes = p2.stakes
            if (p2.notes.isNotEmpty()) notes = p2.notes
            if (p2.isWomens) isWomens = true
        }

        val aInfo = AthleteTapeInfo(displayName = leftName, canonicalName = normalizeAthleteNameFuzzy(leftName))
        val bInfo = AthleteTapeInfo(displayName = rightName, canonicalName = normalizeAthleteNameFuzzy(rightName))

        var meta = ResolvedMatchMetadata(
            eventTitle = eventTitle,
            eventDate = eventDate,
            title = matchup.title,
            imageUrl = matchup.imageUrl,
            section = matchup.section,
            tier = matchup.tier,
            boutNumber = bout,
            arm = arm,
            weightClass = weightClass,
            weightLimit = weightLimit,
            stakes = stakes,
            rawDivision = matchup.caption,
            notes = notes,
            isWomens = isWomens,
            athleteA = aInfo,
            athleteB = bInfo,
            hasResult = false,
            winner = "",
            loser = "",
            score = "",
            resultEventTitle = "",
            headToHead = emptyList(),
            winsA = 0,
            winsB = 0
        )

        val allResults = ctx.evwResults + ctx.kottResults
        meta = scanResultsForAthletes(meta, allResults, eventTitle, true)

        val aEnriched = enrichAthlete(meta.athleteA, meta.arm, ctx)
        val bEnriched = enrichAthlete(meta.athleteB, meta.arm, ctx)
        meta = meta.copy(athleteA = aEnriched, athleteB = bEnriched)

        meta = finalize(meta, ctx)
        return meta
    }

    fun resolveResultMatch(resultEvent: ResultEvent, match: MatchResult, ctx: MatchCrossRefContext, posterUrl: String = ""): ResolvedMatchMetadata {
        val normW = normalizeAthleteNameFuzzy(match.winner)
        val normL = normalizeAthleteNameFuzzy(match.loser)
        val (aName, bName) = if (normW <= normL) {
            match.winner to match.loser
        } else {
            match.loser to match.winner
        }
        val parsed = parseDivisionText(match.division)
        val aInfo = AthleteTapeInfo(displayName = aName, canonicalName = normalizeAthleteNameFuzzy(aName))
        val bInfo = AthleteTapeInfo(displayName = bName, canonicalName = normalizeAthleteNameFuzzy(bName))

        var meta = ResolvedMatchMetadata(
            eventTitle = resultEvent.title,
            eventDate = resultEvent.dateLocation,
            title = "$aName vs $bName",
            imageUrl = posterUrl,
            section = "",
            tier = MatchTier.OTHER,
            boutNumber = 0,
            arm = parsed.arm,
            weightClass = parsed.weightClass,
            weightLimit = parsed.weightLimit,
            stakes = parsed.stakes,
            rawDivision = match.division,
            notes = parsed.notes,
            isWomens = parsed.isWomens,
            athleteA = aInfo,
            athleteB = bInfo,
            hasResult = true,
            winner = match.winner,
            loser = match.loser,
            score = match.score,
            resultEventTitle = resultEvent.title,
            headToHead = emptyList(),
            winsA = 0,
            winsB = 0
        )

        val allResults = ctx.evwResults + ctx.kottResults
        meta = scanResultsForAthletes(meta, allResults, resultEvent.title, false)

        val aEnriched = enrichAthlete(meta.athleteA, meta.arm, ctx)
        val bEnriched = enrichAthlete(meta.athleteB, meta.arm, ctx)
        meta = meta.copy(athleteA = aEnriched, athleteB = bEnriched)

        meta = finalize(meta, ctx)
        return meta
    }
}

fun normalizeAthleteNameFuzzy(name: String): String =
    MatchMetadata.normalizeAthleteNameFuzzy(name)

fun athletesMatchFuzzy(nameA: String, nameB: String): Boolean =
    MatchMetadata.athletesMatchFuzzy(nameA, nameB)

fun buildDivisionWeightsMap(rankings: List<RankingDivision>): Map<String, String> =
    MatchMetadata.buildDivisionWeightsMap(rankings)

fun resolveMatchup(
    matchup: Matchup,
    eventTitle: String,
    eventDate: String,
    ctx: MatchCrossRefContext
): ResolvedMatchMetadata = MatchMetadata.resolveMatchup(matchup, eventTitle, eventDate, ctx)

fun resolveResultMatch(
    resultEvent: ResultEvent,
    match: MatchResult,
    ctx: MatchCrossRefContext,
    posterUrl: String = ""
): ResolvedMatchMetadata = MatchMetadata.resolveResultMatch(resultEvent, match, ctx, posterUrl)