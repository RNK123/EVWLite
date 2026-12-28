package com.evwlite.app.ui

import androidx.compose.animation.animateColorAsState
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
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.resolveResultMatch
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
    val crossRef by vm.matchCrossRefContext.collectAsState()
    val antiSpoilerDefault by vm.prefs.antiSpoilerDefault.collectAsState()
    LaunchedEffect(Unit) { vm.ensureCrossRefLoaded() }
    var modalState by remember { mutableStateOf<Triple<ResultEvent, Int, Boolean>?>(null) }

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

    val filteredEvents by remember(source, debouncedQuery) {
        derivedStateOf {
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
    }
    val totalVisibleMatches by remember(filteredEvents) {
        derivedStateOf { filteredEvents.sumOf { it.matches.size } }
    }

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
                Column(
                    verticalArrangement = Arrangement.spacedBy(10.dp),
                    modifier = Modifier.padding(top = 4.dp)
                ) {
                    repeat(4) {
                        EvwShimmerCard(modifier = Modifier.fillMaxWidth(), shape = EvwCardShape)
                    }
                }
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
                message = "Aucun combat ou événement ne correspond à « ${debouncedQuery.trim()} ».",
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
                            },
                            onOpenDetails = {
                                val idx = ev.matches.indexOf(m)
                                if (idx >= 0) modalState = Triple(ev, idx, antiSpoiler && !isShown)
                            }
                        )
                    }
                }
            }
        }
    }

    modalState?.let { (ev, idx, isSpoilerSafe) ->
        if (idx in ev.matches.indices) {
            val resolved = remember(ev, crossRef) {
                ev.matches.map { m -> resolveResultMatch(ev, m, crossRef) }
            }
            MatchDetailModal(
                matches = resolved,
                initialIndex = idx,
                repo = vm.repo,
                spoilerSafeDefault = isSpoilerSafe,
                onDismiss = { modalState = null }
            )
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
