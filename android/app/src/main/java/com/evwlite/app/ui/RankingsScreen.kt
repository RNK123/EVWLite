package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.defaultMinSize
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
import androidx.compose.material.icons.rounded.CloudOff
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.SearchOff
import androidx.compose.material.icons.rounded.WorkspacePremium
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
                RankingsSkeletonContent()
            } else {
                EvwStateCard(
                    icon = Icons.Rounded.CloudOff,
                    title = "Classements indisponibles",
                    message = "Impossible de charger les classements mondiaux. Vérifie ta connexion puis réessaie.",
                    actionLabel = "Réessayer",
                    onAction = { vm.loadRankings(force = true) },
                    isError = true
                )
            }
        } else if (filtered.isEmpty()) {
            EvwStateCard(
                icon = Icons.Rounded.SearchOff,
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
            LazyColumn(
                state = listState,
                verticalArrangement = Arrangement.spacedBy(14.dp),
                contentPadding = PaddingValues(top = 4.dp, bottom = 20.dp),
                modifier = Modifier.fillMaxSize()
            ) {
                itemsIndexed(
                    items = filtered,
                    key = { idx, it -> "div_${idx}_${it.division.arm}_${it.division.title}" },
                    contentType = { _, _ -> "division_card" }
                ) { _, entry ->
                    DivisionCard(entry = entry, repo = vm.repo)
                }
            }
        }
    }
}

@Composable
private fun DivisionCard(entry: FilteredDivision, repo: EvwRepository) {
    val div = entry.division
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, EvwCardShape)
    ) {
        // Header
        Column(Modifier.padding(start = 14.dp, end = 14.dp, top = 12.dp, bottom = 10.dp)) {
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

        if (entry.showChampion) {
            ChampionBanner(champion = div.champion, repo = repo)
        }

        if (entry.athletes.isNotEmpty()) {
            Column(Modifier.padding(vertical = 4.dp)) {
                entry.athletes.forEachIndexed { idx, ath ->
                    if (idx > 0) EvwDivider(Modifier.padding(start = 60.dp))
                    ContenderRow(athlete = ath, repo = repo)
                }
            }
        }
    }
}

@Composable
private fun ChampionBanner(
    champion: RankedAthlete,
    repo: EvwRepository
) {
    Column(modifier = Modifier.fillMaxWidth()) {
        Box(Modifier.fillMaxWidth().height(1.dp).background(EvwColors.Gold.copy(alpha = 0.28f)))
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(EvwGoldGradient)
                .padding(horizontal = 14.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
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
                        Icons.Rounded.WorkspacePremium,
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
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .then(if (medal != null) Modifier.background(medal.copy(alpha = 0.045f)) else Modifier)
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

@Composable
private fun RankingsSkeletonContent() {
    Column(
        verticalArrangement = Arrangement.spacedBy(8.dp),
        modifier = Modifier
            .padding(top = 4.dp)
            .clip(EvwCardShape)
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, EvwCardShape)
            .padding(12.dp)
    ) {
        EvwSkeletonBox(modifier = Modifier.fillMaxWidth(0.58f).height(18.dp), shape = EvwBadgeShape)
        EvwSkeletonBox(modifier = Modifier.fillMaxWidth().height(74.dp), shape = EvwCardShape)
        repeat(6) {
            Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 4.dp)) {
                EvwSkeletonBox(modifier = Modifier.size(width = 36.dp, height = 24.dp), shape = EvwBadgeShape)
                Spacer(Modifier.width(10.dp))
                EvwSkeletonBox(modifier = Modifier.size(38.dp), shape = CircleShape)
                Spacer(Modifier.width(10.dp))
                EvwSkeletonBox(modifier = Modifier.weight(1f).height(14.dp), shape = EvwBadgeShape)
            }
        }
    }
}
