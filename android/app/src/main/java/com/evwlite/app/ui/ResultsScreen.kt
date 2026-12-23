package com.evwlite.app.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.minimumInteractiveComponentSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import kotlinx.coroutines.delay
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.MatchResult
import com.evwlite.app.model.ResultEvent

@Immutable
private data class FilteredResultEvent(
    val event: ResultEvent,
    val matches: List<MatchResult>
)

private fun matchRevealKey(eventTitle: String, match: MatchResult): String =
    "${eventTitle}_${match.division}_${match.winner}_${match.loser}_${match.score}"

private val PROMOS = listOf("EVW" to "East vs West", "KOTT" to "King of the Table")
private val PROMO_LABELS = PROMOS.map { it.second }
private val SpoilerBadgeStyle = EvwBadgeTextStyle.copy(fontSize = 11.sp)
private val ResultEventHeaderStyle = EvwSectionTitleStyle.copy(fontSize = 14.sp)
private val WinnerCardBrush = Brush.horizontalGradient(
    listOf(EvwColors.Gold.copy(alpha = 0.08f), EvwColors.Surface, EvwColors.Surface)
)

@Composable
fun ResultsScreen(
    vm: EvwViewModel,
    evwListState: LazyListState = rememberLazyListState(),
    kottListState: LazyListState = rememberLazyListState()
) {
    val evwEvents by vm.evwResults.collectAsState()
    val kottEvents by vm.kottResults.collectAsState()
    val photoIndex by vm.athletePhotoIndex.collectAsState()
    val divisionWeights by vm.divisionWeights.collectAsState()
    val resultsLoading by vm.resultsLoading.collectAsState()
    val antiSpoilerDefault by vm.prefs.antiSpoilerDefault.collectAsState()

    var promo by rememberSaveable { mutableStateOf("EVW") }
    var antiSpoiler by rememberSaveable(antiSpoilerDefault) { mutableStateOf(antiSpoilerDefault) }
    var query by rememberSaveable { mutableStateOf("") }
    var debouncedQuery by remember { mutableStateOf(query) }
    LaunchedEffect(query) {
        if (query.isBlank()) {
            debouncedQuery = ""
        } else {
            delay(120)
            debouncedQuery = query
        }
    }
    val revealed = remember { mutableStateMapOf<String, Boolean>() }

    val source = if (promo == "KOTT") kottEvents else evwEvents
    val activeListState = if (promo == "KOTT") kottListState else evwListState

    val filteredEvents = remember(source, debouncedQuery) {
        val q = debouncedQuery.trim()
        source.mapNotNull { ev ->
            val eventMatches = q.isEmpty() ||
                ev.title.contains(q, ignoreCase = true) ||
                ev.dateLocation.contains(q, ignoreCase = true)
            val matches = if (eventMatches) {
                ev.matches
            } else {
                ev.matches.filter {
                    it.winner.contains(q, ignoreCase = true) ||
                        it.loser.contains(q, ignoreCase = true) ||
                        it.division.contains(q, ignoreCase = true)
                }
            }
            if (matches.isNotEmpty() || eventMatches) FilteredResultEvent(ev, matches) else null
        }
    }
    val totalVisibleMatches = remember(filteredEvents) { filteredEvents.sumOf { it.matches.size } }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
            .padding(horizontal = 16.dp)
            .padding(top = 12.dp)
    ) {
        EvwScreenHeader(
            title = "Résultats",
            subtitle = if (promo == "KOTT") "King of the Table" else "East vs West",
            badgeText = if (source.isNotEmpty()) "${filteredEvents.size} éd." else null,
            actions = {
                IconButton(onClick = { vm.loadResults(promo, force = true) }) {
                    Icon(Icons.Rounded.Refresh, contentDescription = "Actualiser les résultats", tint = EvwColors.TextSecondary)
                }
            }
        )

        Spacer(Modifier.height(12.dp))

        EvwSegmentedControl(
            options = PROMO_LABELS,
            selectedIndex = PROMOS.indexOfFirst { it.first == promo }.coerceAtLeast(0),
            onSelect = { promo = PROMOS[it].first },
            modifier = Modifier.fillMaxWidth()
        )

        Spacer(Modifier.height(8.dp))

        AntiSpoilerToggle(
            enabled = antiSpoiler,
            onToggle = { antiSpoiler = it },
            trailing = if (totalVisibleMatches > 0) matchupCountLabel(totalVisibleMatches) else null
        )

        Spacer(Modifier.height(8.dp))

        EvwSearchBar(
            query = query,
            onQueryChange = { query = it },
            placeholder = "Athlète, division ou événement…"
        )

        Box(Modifier.fillMaxWidth().height(8.dp), contentAlignment = Alignment.Center) {
            if (source.isNotEmpty() && resultsLoading) EvwThinProgressBar()
        }

        if (source.isEmpty()) {
            if (resultsLoading) {
                ResultsSkeletonContent()
            } else {
                EvwStateCard(
                    icon = AppIcons.CloudOff,
                    title = "Résultats indisponibles",
                    message = "Impossible de charger les résultats officiels. Vérifie ta connexion puis réessaie.",
                    actionLabel = "Réessayer",
                    onAction = { vm.loadResults(promo, force = true) },
                    isError = true
                )
            }
        } else if (filteredEvents.isEmpty()) {
            EvwStateCard(
                icon = AppIcons.SearchOff,
                title = "Aucun résultat trouvé",
                message = "Aucun combat ou événement ne correspond à « ${query.trim()} ».",
                actionLabel = "Effacer la recherche",
                onAction = { query = "" }
            )
        } else {
            val keyedEvents = remember(filteredEvents, promo) {
                val evCounts = mutableMapOf<String, Int>()
                filteredEvents.map { entry ->
                    val ev = entry.event
                    val evBase = "ev_${promo}_${ev.title}_${ev.dateLocation}"
                    val evSeen = evCounts.getOrDefault(evBase, 0)
                    evCounts[evBase] = evSeen + 1
                    val evKey = if (evSeen == 0) evBase else "${evBase}#$evSeen"
                    val mCounts = mutableMapOf<String, Int>()
                    val keyedMatches = entry.matches.map { m ->
                        val mBase = "${evKey}_${m.division}_${m.winner}_${m.loser}_${m.score}"
                        val mSeen = mCounts.getOrDefault(mBase, 0)
                        mCounts[mBase] = mSeen + 1
                        val mKey = if (mSeen == 0) mBase else "${mBase}#$mSeen"
                        mKey to m
                    }
                    Triple(evKey, entry, keyedMatches)
                }
            }
            LazyColumn(
                state = activeListState,
                verticalArrangement = Arrangement.spacedBy(8.dp),
                contentPadding = PaddingValues(top = 4.dp, bottom = 20.dp),
                modifier = Modifier.fillMaxSize()
            ) {
                keyedEvents.forEachIndexed { evIdx, (evKey, entry, keyedMatches) ->
                    val ev = entry.event
                    item(key = "${evKey}_hdr", contentType = "event_header") {
                        val allRevealed by remember(ev.title, entry.matches) {
                            derivedStateOf {
                                entry.matches.isNotEmpty() &&
                                    entry.matches.all { revealed[matchRevealKey(ev.title, it)] == true }
                            }
                        }
                        EventResultHeader(
                            event = ev,
                            matchCount = entry.matches.size,
                            showRevealAll = antiSpoiler && entry.matches.isNotEmpty(),
                            allRevealed = allRevealed,
                            onRevealAll = {
                                val next = !allRevealed
                                entry.matches.forEach { m ->
                                    val k = matchRevealKey(ev.title, m)
                                    if (next) revealed[k] = true else revealed.remove(k)
                                }
                            },
                            modifier = Modifier.padding(top = if (evIdx == 0) 0.dp else 14.dp)
                        )
                    }

                    itemsIndexed(
                        items = keyedMatches,
                        key = { _, (mKey, _) -> mKey },
                        contentType = { _, _ -> "match_card" }
                    ) { _, (_, m) ->
                        val revealKey = remember(ev.title, m) { matchRevealKey(ev.title, m) }
                        val isShown by remember(antiSpoiler, revealKey) {
                            derivedStateOf { !antiSpoiler || (revealed[revealKey] == true) }
                        }
                        MatchResultCard(
                            match = m,
                            isShown = isShown,
                            canToggleSpoiler = antiSpoiler,
                            photoIndex = photoIndex,
                            divisionWeights = divisionWeights,
                            repo = vm.repo,
                            onToggleReveal = {
                                if (revealed[revealKey] == true) revealed.remove(revealKey) else revealed[revealKey] = true
                            }
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun AntiSpoilerToggle(
    enabled: Boolean,
    onToggle: (Boolean) -> Unit,
    trailing: String?
) {
    val border by animateColorAsState(
        if (enabled) EvwColors.Success.copy(alpha = 0.55f) else EvwColors.Border,
        label = "spoilerBorder"
    )
    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .background(if (enabled) EvwColors.SuccessContainer else EvwColors.Surface)
            .border(1.dp, border, EvwCardShape)
            .clickable { onToggle(!enabled) }
            .padding(start = 12.dp, end = 8.dp, top = 4.dp, bottom = 4.dp)
    ) {
        Icon(
            imageVector = if (enabled) AppIcons.Shield else AppIcons.Visibility,
            contentDescription = null,
            tint = if (enabled) EvwColors.SuccessBright else EvwColors.Muted,
            modifier = Modifier.size(18.dp)
        )
        Spacer(Modifier.width(8.dp))
        Column(Modifier.weight(1f)) {
            Text(
                text = "ANTI-SPOILER",
                style = SpoilerBadgeStyle,
                color = if (enabled) EvwColors.SuccessBright else EvwColors.TextSecondary
            )
            Text(
                text = if (enabled) "Vainqueurs masqués" + (trailing?.let { " · $it" } ?: "") else "Résultats visibles" + (trailing?.let { " · $it" } ?: ""),
                fontSize = 11.sp,
                color = EvwColors.Muted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }
        Switch(
            checked = enabled,
            onCheckedChange = onToggle,
            colors = evwSwitchColors()
        )
    }
}

@Composable
private fun EventResultHeader(
    event: ResultEvent,
    matchCount: Int,
    showRevealAll: Boolean,
    allRevealed: Boolean,
    onRevealAll: () -> Unit,
    modifier: Modifier = Modifier
) {
    val date = remember(event.dateLocation) { cleanDateSubtitle(event.dateLocation) }
    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = modifier
            .fillMaxWidth()
            .height(IntrinsicSize.Min)
            .clip(EvwCardShape)
            .background(EvwColors.SurfaceAlt)
            .border(1.dp, EvwColors.Border, EvwCardShape)
    ) {
        Box(
            Modifier
                .width(4.dp)
                .fillMaxHeight()
                .background(EvwVerticalSignatureGradient)
        )
        Column(
            Modifier
                .weight(1f)
                .padding(horizontal = 12.dp, vertical = 9.dp)
        ) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Text(
                    text = event.title.uppercase(),
                    style = ResultEventHeaderStyle,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.weight(1f, fill = false)
                )
                EvwBadge(text = "$matchCount", container = EvwColors.Bg, content = EvwColors.Muted, border = EvwColors.Border)
            }
            if (date.isNotEmpty()) {
                Spacer(Modifier.height(2.dp))
                Text(
                    text = date,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = EvwColors.Gold,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }
        }
        if (showRevealAll) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(4.dp),
                modifier = Modifier
                    .padding(end = 4.dp)
                    .minimumInteractiveComponentSize()
                    .clip(EvwPillShape)
                    .evwPressClickable(onClick = onRevealAll)
                    .padding(horizontal = 10.dp, vertical = 8.dp)
            ) {
                Icon(
                    imageVector = if (allRevealed) AppIcons.VisibilityOff else AppIcons.Visibility,
                    contentDescription = null,
                    tint = EvwColors.GoldSoft,
                    modifier = Modifier.size(15.dp)
                )
                Text(
                    text = if (allRevealed) "Masquer" else "Tout révéler",
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Bold,
                    color = EvwColors.GoldSoft
                )
            }
        }
    }
}

@Composable
private fun MatchResultCard(
    match: MatchResult,
    isShown: Boolean,
    canToggleSpoiler: Boolean,
    photoIndex: AthletePhotoIndex,
    divisionWeights: Map<String, String>,
    repo: EvwRepository,
    onToggleReveal: () -> Unit
) {
    val winnerPhoto = remember(match.winner, photoIndex) {
        lookupAthletePhoto(match.winner, photoIndex.byKey, photoIndex.byLastInit)
    }
    val loserPhoto = remember(match.loser, photoIndex) {
        lookupAthletePhoto(match.loser, photoIndex.byKey, photoIndex.byLastInit)
    }
    val formattedDivision = remember(match.division, divisionWeights) {
        formatDivisionWithWeight(match.division, divisionWeights)
    }
    val borderColor by animateColorAsState(
        if (isShown) EvwColors.Gold.copy(alpha = 0.35f) else EvwColors.Border,
        label = "matchBorder"
    )

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .then(if (isShown) Modifier.background(WinnerCardBrush) else Modifier.background(EvwColors.Surface))
            .border(1.dp, borderColor, EvwCardShape)
            .clickable(enabled = canToggleSpoiler, onClick = onToggleReveal)
            .padding(12.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        AnimatedContent(
            targetState = isShown,
            transitionSpec = { fadeIn(tween(180)) togetherWith fadeOut(tween(120)) },
            label = "spoilerReveal"
        ) { shown ->
            if (shown) {
                RevealedMatchBody(match, winnerPhoto, loserPhoto, repo)
            } else {
                HiddenMatchBody(match, winnerPhoto, loserPhoto, repo)
            }
        }

        if (formattedDivision.isNotEmpty() || canToggleSpoiler) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                if (formattedDivision.isNotEmpty()) {
                    EvwInfoChip(text = formattedDivision, modifier = Modifier.weight(1f, fill = false))
                } else {
                    Spacer(Modifier.width(1.dp))
                }
                if (canToggleSpoiler) {
                    Spacer(Modifier.width(8.dp))
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(4.dp),
                        modifier = Modifier
                            .clip(EvwPillShape)
                            .background(if (isShown) EvwColors.SurfaceAlt else EvwColors.East.copy(alpha = 0.16f))
                            .border(1.dp, if (isShown) EvwColors.Border else EvwColors.East.copy(alpha = 0.55f), EvwPillShape)
                            .evwPressClickable(onClick = onToggleReveal)
                            .padding(horizontal = 10.dp, vertical = 5.dp)
                    ) {
                        Icon(
                            imageVector = if (isShown) AppIcons.VisibilityOff else AppIcons.Visibility,
                            contentDescription = null,
                            tint = if (isShown) EvwColors.Muted else EvwColors.EastBright,
                            modifier = Modifier.size(14.dp)
                        )
                        Text(
                            text = if (isShown) "Masquer" else "Révéler",
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            color = if (isShown) EvwColors.Muted else EvwColors.EastBright
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun RevealedMatchBody(
    match: MatchResult,
    winnerPhoto: String?,
    loserPhoto: String?,
    repo: EvwRepository
) {
    val score = remember(match.score) {
        val parts = match.score.split('-').map { it.trim() }
        if (parts.size == 2) "${parts[0]} – ${parts[1]}" else match.score
    }
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
        // Winner (left) gets more room so the VAINQUEUR badge is never clipped
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.weight(1.4f)) {
            AthleteAvatar(
                name = match.winner,
                photoUrl = winnerPhoto,
                repo = repo,
                size = 46.dp,
                ringColor = EvwColors.Gold,
                ringWidth = 2.dp,
                initialsColor = EvwColors.GoldSoft
            )
            Spacer(Modifier.width(8.dp))
            Column {
                Text(
                    text = match.winner,
                    fontSize = 13.sp,
                    lineHeight = 16.sp,
                    fontWeight = FontWeight.ExtraBold,
                    color = Color.White,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis
                )
                Spacer(Modifier.height(3.dp))
                EvwBadge(
                    text = "Vainqueur",
                    container = EvwColors.Gold,
                    content = EvwColors.OnGold,
                    leadingIcon = AppIcons.EmojiEvents
                )
            }
        }
        // Score
        if (score.isNotBlank()) {
            Text(
                text = score,
                fontSize = 14.sp,
                fontWeight = FontWeight.Black,
                fontStyle = FontStyle.Italic,
                color = Color.White,
                maxLines = 1,
                softWrap = false,
                modifier = Modifier
                    .padding(horizontal = 4.dp)
                    .clip(EvwPillShape)
                    .background(EvwColors.Bg)
                    .border(1.dp, EvwColors.BorderStrong, EvwPillShape)
                    .padding(horizontal = 9.dp, vertical = 4.dp)
            )
        }
        // Loser (right, dimmed)
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.End,
            modifier = Modifier.weight(1f)
        ) {
            Text(
                text = match.loser,
                fontSize = 12.sp,
                lineHeight = 15.sp,
                fontWeight = FontWeight.Medium,
                color = EvwColors.TextSecondary.copy(alpha = 0.5f),
                textAlign = TextAlign.End,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.weight(1f, fill = false)
            )
            Spacer(Modifier.width(8.dp))
            AthleteAvatar(
                name = match.loser,
                photoUrl = loserPhoto,
                repo = repo,
                size = 36.dp,
                ringColor = EvwColors.BorderStrong.copy(alpha = 0.5f),
                ringWidth = 1.dp,
                initialsColor = EvwColors.TextSecondary.copy(alpha = 0.5f)
            )
        }
    }
}

@Composable
private fun HiddenMatchBody(
    match: MatchResult,
    winnerPhoto: String?,
    loserPhoto: String?,
    repo: EvwRepository
) {
    // Alphabetical order so the layout never leaks the winner.
    val winnerFirst = match.winner.compareTo(match.loser, ignoreCase = true) <= 0
    val leftName = if (winnerFirst) match.winner else match.loser
    val leftPhoto = if (winnerFirst) winnerPhoto else loserPhoto
    val rightName = if (winnerFirst) match.loser else match.winner
    val rightPhoto = if (winnerFirst) loserPhoto else winnerPhoto

    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
        Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.weight(1f)) {
            AthleteAvatar(
                name = leftName,
                photoUrl = leftPhoto,
                repo = repo,
                size = 44.dp,
                ringColor = EvwColors.East,
                ringWidth = 2.dp,
                initialsColor = EvwColors.EastBright
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = leftName,
                fontSize = 12.sp,
                lineHeight = 15.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.Text,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis
            )
        }
        EvwVsBadge(modifier = Modifier.padding(horizontal = 6.dp))
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.End,
            modifier = Modifier.weight(1f)
        ) {
            Text(
                text = rightName,
                fontSize = 12.sp,
                lineHeight = 15.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.Text,
                textAlign = TextAlign.End,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.weight(1f, fill = false)
            )
            Spacer(Modifier.width(8.dp))
            AthleteAvatar(
                name = rightName,
                photoUrl = rightPhoto,
                repo = repo,
                size = 44.dp,
                ringColor = EvwColors.West,
                ringWidth = 2.dp,
                initialsColor = EvwColors.WestBright
            )
        }
    }
}

@Composable
private fun ResultsSkeletonContent() {
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.padding(top = 4.dp)) {
        EvwSkeletonBox(modifier = Modifier.fillMaxWidth().height(58.dp), shape = EvwCardShape)
        repeat(5) {
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(EvwCardShape)
                    .background(EvwColors.Surface)
                    .border(1.dp, EvwColors.Border, EvwCardShape)
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    EvwSkeletonBox(modifier = Modifier.size(44.dp), shape = CircleShape)
                    Spacer(Modifier.width(10.dp))
                    EvwSkeletonBox(modifier = Modifier.weight(1f).height(14.dp), shape = EvwBadgeShape)
                    Spacer(Modifier.width(10.dp))
                    EvwSkeletonBox(modifier = Modifier.size(44.dp), shape = CircleShape)
                }
                EvwSkeletonBox(modifier = Modifier.fillMaxWidth(0.45f).height(12.dp), shape = EvwBadgeShape)
            }
        }
    }
}
