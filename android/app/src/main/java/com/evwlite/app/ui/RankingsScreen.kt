package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.defaultMinSize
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
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import kotlinx.coroutines.delay
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.RankedAthlete
import com.evwlite.app.model.RankingDivision

private val ARM_FILTERS = listOf(
    "All" to "Tous",
    "Right" to "Bras droit",
    "Left" to "Bras gauche"
)

private val ARM_FILTER_LABELS = ARM_FILTERS.map { it.second }

private const val ALL_DIVISIONS_KEY = "__ALL__"

private fun armLabel(arm: String): String? = when (arm) {
    "Right" -> "Bras droit"
    "Left" -> "Bras gauche"
    else -> null
}

@Immutable
private data class FilteredDivision(
    val division: RankingDivision,
    val athletes: List<RankedAthlete>,
    val showChampion: Boolean
)

@Composable
fun RankingsScreen(
    vm: EvwViewModel,
    listState: LazyListState = rememberLazyListState()
) {
    val divisions by vm.rankings.collectAsState()
    val rankingsLoading by vm.rankingsLoading.collectAsState()
    var armFilter by rememberSaveable { mutableStateOf("All") }
    var selectedDivision by rememberSaveable { mutableStateOf(ALL_DIVISIONS_KEY) }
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

    val availableDivisions = remember(divisions, armFilter) {
        divisions.filter { armFilter == "All" || it.arm == armFilter }
    }

    val activeDivisionKey = remember(availableDivisions, selectedDivision) {
        if (selectedDivision == ALL_DIVISIONS_KEY || availableDivisions.any { it.title == selectedDivision }) {
            selectedDivision
        } else {
            ALL_DIVISIONS_KEY
        }
    }

    val filtered = remember(availableDivisions, activeDivisionKey, debouncedQuery) {
        val q = debouncedQuery.trim()
        availableDivisions.mapNotNull { div ->
            if (activeDivisionKey != ALL_DIVISIONS_KEY && div.title != activeDivisionKey) {
                return@mapNotNull null
            }
            if (q.isEmpty()) {
                return@mapNotNull FilteredDivision(div, div.athletes, div.champion.name.isNotEmpty())
            }
            val titleMatches = div.title.contains(q, ignoreCase = true) ||
                div.weightSubtitle.contains(q, ignoreCase = true)
            val champMatches = div.champion.name.isNotEmpty() && (
                div.champion.name.contains(q, ignoreCase = true) ||
                    div.champion.country.contains(q, ignoreCase = true)
                )
            val matchedAthletes = if (titleMatches) {
                div.athletes
            } else {
                div.athletes.filter {
                    it.name.contains(q, ignoreCase = true) || it.country.contains(q, ignoreCase = true)
                }
            }
            if (titleMatches || champMatches || matchedAthletes.isNotEmpty()) {
                FilteredDivision(div, matchedAthletes, div.champion.name.isNotEmpty())
            } else {
                null
            }
        }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
            .padding(horizontal = 16.dp)
            .padding(top = 12.dp)
    ) {
        EvwScreenHeader(
            title = "Classements",
            subtitle = "Top mondial officiel par catégorie",
            badgeText = if (divisions.isNotEmpty()) "${filtered.size} div." else null,
            actions = {
                IconButton(onClick = { vm.loadRankings(force = true) }) {
                    Icon(Icons.Rounded.Refresh, contentDescription = "Actualiser les classements", tint = EvwColors.TextSecondary)
                }
            }
        )

        Spacer(Modifier.height(12.dp))

        EvwSegmentedControl(
            options = ARM_FILTER_LABELS,
            selectedIndex = ARM_FILTERS.indexOfFirst { it.first == armFilter }.coerceAtLeast(0),
            onSelect = { armFilter = ARM_FILTERS[it].first },
            modifier = Modifier.fillMaxWidth()
        )

        Spacer(Modifier.height(8.dp))

        val divisionOptions = remember(availableDivisions) {
            buildList {
                add(ALL_DIVISIONS_KEY to "Toutes les divisions")
                availableDivisions.forEach { div ->
                    val label = if (div.weightSubtitle.isNotEmpty()) "${div.title} · ${div.weightSubtitle}" else div.title
                    add(div.title to label)
                }
            }
        }
        EvwDropdownSelector(
            selectedLabel = if (activeDivisionKey == ALL_DIVISIONS_KEY) "Toutes les divisions" else activeDivisionKey,
            items = divisionOptions,
            isSelected = { it.first == activeDivisionKey },
            itemLabel = { it.second },
            onSelect = { selectedDivision = it.first },
            contentDescription = "Filtrer par division",
            enabled = availableDivisions.isNotEmpty(),
            isMutedLabel = activeDivisionKey == ALL_DIVISIONS_KEY,
            modifier = Modifier.fillMaxWidth()
        )

        Spacer(Modifier.height(8.dp))

        EvwSearchBar(
            query = query,
            onQueryChange = { query = it },
            placeholder = "Rechercher un athlète ou un pays…"
        )

        Box(Modifier.fillMaxWidth().height(8.dp), contentAlignment = Alignment.Center) {
            if (divisions.isNotEmpty() && rankingsLoading) EvwThinProgressBar()
        }

        if (divisions.isEmpty()) {
            if (rankingsLoading) {
                Column(
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    modifier = Modifier.padding(top = 4.dp)
                ) {
                    repeat(3) {
                        EvwShimmerCard(modifier = Modifier.fillMaxWidth(), shape = EvwCardShape)
                    }
                }
            } else {
                EvwStateCard(
                    icon = AppIcons.CloudOff,
                    title = "Classements indisponibles",
                    message = "Impossible de charger les classements mondiaux. Vérifie ta connexion puis réessaie.",
                    actionLabel = "Réessayer",
                    onAction = { vm.loadRankings(force = true) },
                    isError = true
                )
            }
        } else if (filtered.isEmpty()) {
            EvwStateCard(
                icon = AppIcons.SearchOff,
                title = "Aucun athlète trouvé",
                message = "Aucun résultat ne correspond aux filtres actuels.",
                actionLabel = "Réinitialiser les filtres",
                onAction = {
                    query = ""
                    armFilter = "All"
                    selectedDivision = ALL_DIVISIONS_KEY
                }
            )
        } else {
            val keyedDivisions = remember(filtered) {
                val divCounts = mutableMapOf<String, Int>()
                filtered.map { entry ->
                    val div = entry.division
                    val divBase = "div_${div.arm}_${div.title}_${div.weightSubtitle}"
                    val divSeen = divCounts.getOrDefault(divBase, 0)
                    divCounts[divBase] = divSeen + 1
                    val divKey = if (divSeen == 0) divBase else "${divBase}#$divSeen"
                    val athCounts = mutableMapOf<String, Int>()
                    val keyedAthletes = entry.athletes.map { ath ->
                        val athBase = "${divKey}_ath_${ath.rank}_${ath.name}"
                        val athSeen = athCounts.getOrDefault(athBase, 0)
                        athCounts[athBase] = athSeen + 1
                        val athKey = if (athSeen == 0) athBase else "${athBase}#$athSeen"
                        athKey to ath
                    }
                    Triple(divKey, entry, keyedAthletes)
                }
            }
            LazyColumn(
                state = listState,
                verticalArrangement = Arrangement.spacedBy(0.dp),
                contentPadding = PaddingValues(top = 4.dp, bottom = 20.dp),
                modifier = Modifier.fillMaxSize()
            ) {
                keyedDivisions.forEachIndexed { divIdx, (divKey, entry, keyedAthletes) ->
                    val div = entry.division
                    val hasBody = entry.showChampion || keyedAthletes.isNotEmpty()
                    item(key = "${divKey}_hdr", contentType = "division_header") {
                        val headerShape = if (hasBody) DivisionTopShape else EvwCardShape
                        Column(
                            modifier = Modifier
                                .padding(top = if (divIdx == 0) 0.dp else 14.dp)
                                .fillMaxWidth()
                                .clip(headerShape)
                                .background(EvwColors.Surface)
                                .divisionCardBorder(drawTop = true, drawBottom = !hasBody)
                                .padding(start = 14.dp, end = 14.dp, top = 12.dp, bottom = 10.dp)
                        ) {
                            Text(
                                text = div.title.uppercase(),
                                style = EvwSectionTitleStyle,
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis
                            )
                            Spacer(Modifier.height(6.dp))
                            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                                if (div.weightSubtitle.isNotEmpty()) {
                                    EvwInfoChip(
                                        text = div.weightSubtitle,
                                        color = EvwColors.GoldSoft,
                                        container = EvwColors.Gold.copy(alpha = 0.10f),
                                        border = EvwColors.Gold.copy(alpha = 0.35f)
                                    )
                                }
                                armLabel(div.arm)?.let { arm ->
                                    EvwInfoChip(
                                        text = arm,
                                        color = EvwColors.EastBright,
                                        container = EvwColors.East.copy(alpha = 0.10f),
                                        border = EvwColors.East.copy(alpha = 0.40f)
                                    )
                                }
                            }
                        }
                    }

                    if (entry.showChampion) {
                        val isLast = keyedAthletes.isEmpty()
                        item(key = "${divKey}_champ", contentType = "champion_banner") {
                            Box(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .then(if (isLast) Modifier.clip(DivisionBottomShape) else Modifier)
                                    .background(EvwColors.Surface)
                                    .divisionCardBorder(drawTop = false, drawBottom = isLast)
                            ) {
                                ChampionBanner(champion = div.champion, repo = vm.repo)
                            }
                        }
                    }

                    itemsIndexed(
                        items = keyedAthletes,
                        key = { _, (athKey, _) -> athKey },
                        contentType = { _, _ -> "contender_row" }
                    ) { idx, (_, ath) ->
                        val isLast = idx == keyedAthletes.lastIndex
                        Column(
                            modifier = Modifier
                                .fillMaxWidth()
                                .then(if (isLast) Modifier.clip(DivisionBottomShape) else Modifier)
                                .background(EvwColors.Surface)
                                .divisionCardBorder(drawTop = false, drawBottom = isLast)
                                .padding(
                                    top = if (idx == 0) 4.dp else 0.dp,
                                    bottom = if (isLast) 4.dp else 0.dp
                                )
                        ) {
                            if (idx > 0) EvwDivider(Modifier.padding(start = 60.dp))
                            ContenderRow(athlete = ath, repo = vm.repo)
                        }
                    }
                }
            }
        }
    }
}

private val DivisionTopShape = RoundedCornerShape(topStart = 12.dp, topEnd = 12.dp)
private val DivisionBottomShape = RoundedCornerShape(bottomStart = 12.dp, bottomEnd = 12.dp)

private fun Modifier.divisionCardBorder(
    drawTop: Boolean,
    drawBottom: Boolean
): Modifier = drawWithCache {
    val stroke = 1.dp.toPx()
    val half = stroke / 2f
    val color = EvwColors.Border
    onDrawBehind {
        drawLine(color, Offset(half, 0f), Offset(half, size.height), strokeWidth = stroke)
        drawLine(color, Offset(size.width - half, 0f), Offset(size.width - half, size.height), strokeWidth = stroke)
        if (drawTop) {
            drawLine(color, Offset(0f, half), Offset(size.width, half), strokeWidth = stroke)
        }
        if (drawBottom) {
            drawLine(color, Offset(0f, size.height - half), Offset(size.width, size.height - half), strokeWidth = stroke)
        }
    }
}

@Composable
private fun ChampionBanner(
    champion: RankedAthlete,
    repo: EvwRepository
) {
    Column(modifier = Modifier.fillMaxWidth()) {
        Box(Modifier.fillMaxWidth().height(1.dp).background(EvwSpecularBorderGradient))
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .height(IntrinsicSize.Min)
                .background(EvwGoldGradient)
                .padding(horizontal = 14.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Box(Modifier.width(3.dp).fillMaxHeight().background(EvwColors.Gold))
            Spacer(Modifier.width(10.dp))
            Box {
                AthleteAvatar(
                    name = champion.name,
                    photoUrl = champion.photoUrl,
                    repo = repo,
                    size = 54.dp,
                    ringColor = EvwColors.Gold,
                    ringWidth = 2.dp,
                    initialsColor = EvwColors.GoldSoft
                )
                Box(
                    contentAlignment = Alignment.Center,
                    modifier = Modifier
                        .align(Alignment.BottomEnd)
                        .size(20.dp)
                        .clip(CircleShape)
                        .background(EvwColors.Gold)
                        .border(2.dp, EvwColors.Surface, CircleShape)
                ) {
                    Icon(
                        AppIcons.WorkspacePremium,
                        contentDescription = null,
                        tint = EvwColors.OnGold,
                        modifier = Modifier.size(12.dp)
                    )
                }
            }
            Spacer(Modifier.width(12.dp))
            Column(modifier = Modifier.weight(1f)) {
                EvwBadge(text = "Champion", container = EvwColors.Gold, content = EvwColors.OnGold)
                Spacer(Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text(
                        text = champion.name,
                        fontSize = 16.sp,
                        fontWeight = FontWeight.Black,
                        color = Color.White,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        modifier = Modifier.weight(1f, fill = false)
                    )
                    MovementBadge(champion.movement)
                }
                if (champion.country.isNotEmpty()) {
                    Text(
                        text = champion.country,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = EvwColors.TextSecondary,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }
            }
        }
        Box(Modifier.fillMaxWidth().height(1.dp).background(EvwColors.Gold.copy(alpha = 0.22f)))
    }
}

@Composable
private fun ContenderRow(
    athlete: RankedAthlete,
    repo: EvwRepository
) {
    val medal = when (athlete.rank) {
        1 -> EvwColors.Gold
        2 -> EvwColors.Silver
        3 -> EvwColors.Bronze
        else -> null
    }
    val podiumGlow = remember(medal) {
        medal?.let { accent ->
            Brush.horizontalGradient(
                listOf(accent.copy(alpha = 0.16f), accent.copy(alpha = 0.05f), Color.Transparent)
            )
        }
    }
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(IntrinsicSize.Min)
            .then(if (podiumGlow != null) Modifier.background(podiumGlow) else Modifier),
        verticalAlignment = Alignment.CenterVertically
    ) {
        if (medal != null) {
            Box(Modifier.width(3.dp).fillMaxHeight().background(medal))
        }
        Row(
            modifier = Modifier
                .weight(1f)
                .padding(horizontal = 12.dp, vertical = 8.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            RankBadge(rank = athlete.rank, medal = medal)
            Spacer(Modifier.width(10.dp))
            AthleteAvatar(
                name = athlete.name,
                photoUrl = athlete.photoUrl,
                repo = repo,
                size = 38.dp,
                ringColor = medal?.copy(alpha = 0.85f) ?: EvwColors.Border,
                ringWidth = if (medal != null) 1.5.dp else 1.dp
            )
            Spacer(Modifier.width(10.dp))
            Column(Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text(
                        text = athlete.name,
                        fontSize = 14.sp,
                        fontWeight = if (medal != null) FontWeight.ExtraBold else FontWeight.SemiBold,
                        color = EvwColors.Text,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        modifier = Modifier.weight(1f, fill = false)
                    )
                    MovementBadge(athlete.movement)
                }
                if (athlete.country.isNotEmpty()) {
                    Text(
                        text = athlete.country,
                        fontSize = 11.sp,
                        color = EvwColors.Muted,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }
            }
        }
    }
}

@Composable
private fun RankBadge(rank: Int, medal: Color?) {
    val label = if (rank > 0) "#$rank" else "—"
    Box(
        contentAlignment = Alignment.Center,
        modifier = Modifier
            .defaultMinSize(minWidth = 36.dp)
            .clip(EvwBadgeShape)
            .background(medal?.copy(alpha = 0.16f) ?: EvwColors.SurfaceAlt)
            .border(1.dp, medal?.copy(alpha = 0.6f) ?: EvwColors.Border, EvwBadgeShape)
            .padding(horizontal = 6.dp, vertical = 4.dp)
    ) {
        Text(
            text = label,
            fontSize = 12.sp,
            fontWeight = FontWeight.Black,
            fontStyle = FontStyle.Italic,
            color = medal ?: EvwColors.Muted,
            maxLines = 1,
            softWrap = false
        )
    }
}

@Composable
private fun MovementBadge(movement: String) {
    val trimmed = movement.trim()
    if (trimmed.isEmpty()) return
    val (bg, fg) = when (classifyRankMovement(trimmed)) {
        RankMovementKind.UP -> EvwColors.SuccessContainer to EvwColors.SuccessBright
        RankMovementKind.DOWN -> EvwColors.WestContainer to EvwColors.WestBright
        RankMovementKind.NEW -> EvwColors.GoldBgStart to EvwColors.GoldSoft
        RankMovementKind.NONE -> EvwColors.SurfaceAlt to EvwColors.Muted
    }
    EvwBadge(text = trimmed, container = bg, content = fg)
}

