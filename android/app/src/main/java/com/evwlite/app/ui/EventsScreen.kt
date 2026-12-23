package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.GridItemSpan
import androidx.compose.foundation.lazy.grid.LazyGridState
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.tier

private val ZoomDialogTitleStyle = EvwSectionTitleStyle.copy(fontSize = 13.sp)
private val MatchupPosterTopScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x9906080C),
        0.42f to Color.Transparent
    )
)

/** « Carte des combats » sub-page, opened from the Home screen. */
@Composable
fun EventsScreen(
    vm: EvwViewModel,
    onBack: () -> Unit,
    onOpenLive: () -> Unit,
    gridState: LazyGridState = rememberLazyGridState()
) {
    val events by vm.events.collectAsState()
    val detail by vm.selectedEventDetail.collectAsState()
    val eventsLoading by vm.eventsLoading.collectAsState()
    val detailLoading by vm.eventDetailLoading.collectAsState()
    var zoomedMatchup by remember { mutableStateOf<Matchup?>(null) }

    val isLoading = eventsLoading || detailLoading
    val selectedTitle = detail?.title?.takeIf { it.isNotEmpty() }
        ?: events.firstOrNull()?.title
        ?: "Sélectionner un événement"

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
    ) {
        EvwTopBar(
            title = "Carte des combats",
            onBack = onBack,
            actions = {
                IconButton(onClick = { vm.loadEvents(force = true) }) {
                    Icon(Icons.Rounded.Refresh, contentDescription = "Actualiser les événements", tint = EvwColors.TextSecondary)
                }
            }
        )

        Column(modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp)) {
            EvwDropdownSelector(
                selectedLabel = selectedTitle,
                items = events,
                isSelected = { it.id == detail?.id },
                itemLabel = { it.title },
                onSelect = { vm.selectEvent(it.id) },
                contentDescription = "Choisir un événement",
                modifier = Modifier.fillMaxWidth()
            )
            if (detail != null && isLoading) {
                Spacer(Modifier.height(6.dp))
                EvwThinProgressBar()
            }
        }

        val currentDetail = detail
        if (currentDetail == null) {
            Box(Modifier.padding(horizontal = 16.dp)) {
                if (isLoading) {
                    EventsSkeletonContent()
                } else {
                    EvwStateCard(
                        icon = AppIcons.CloudOff,
                        title = "Événements indisponibles",
                        message = "Impossible de charger la carte officielle. Vérifie ta connexion puis réessaie.",
                        actionLabel = "Réessayer",
                        onAction = { vm.loadEvents(force = true) },
                        isError = true
                    )
                }
            }
        } else {
            val groupedByTier = remember(currentDetail.matchups) {
                currentDetail.matchups.groupBy { it.tier }.toList()
            }
            LazyVerticalGrid(
                state = gridState,
                columns = GridCells.Adaptive(minSize = 152.dp),
                contentPadding = PaddingValues(start = 16.dp, end = 16.dp, bottom = 20.dp),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalArrangement = Arrangement.spacedBy(14.dp),
                modifier = Modifier.fillMaxSize()
            ) {
                item(key = "hero_${currentDetail.id}", span = { GridItemSpan(maxLineSpan) }, contentType = "event_hero") {
                    EventHeroCard(detail = currentDetail, onOpenLive = onOpenLive)
                }
                if (currentDetail.matchups.isEmpty()) {
                    item(key = "empty_${currentDetail.id}", span = { GridItemSpan(maxLineSpan) }, contentType = "empty_state") {
                        Box(Modifier.padding(top = 24.dp)) {
                            EvwStateCard(
                                icon = AppIcons.EventBusy,
                                title = "Aucune affiche",
                                message = "Les affiches officielles de cet événement n'ont pas encore été publiées.",
                                actionLabel = "Actualiser",
                                onAction = { vm.selectEvent(currentDetail.id, force = true) }
                            )
                        }
                    }
                } else {
                    val keyedGroups = remember(currentDetail.id, groupedByTier) {
                        groupedByTier.map { (tier, list) ->
                            val counts = mutableMapOf<String, Int>()
                            val keyedMatchups = list.map { mu ->
                                val base = "${currentDetail.id}_${tier.name}_${mu.title}_${mu.imageUrl}"
                                val seen = counts.getOrDefault(base, 0)
                                counts[base] = seen + 1
                                val key = if (seen == 0) base else "${base}#$seen"
                                key to mu
                            }
                            tier to keyedMatchups
                        }
                    }
                    keyedGroups.forEachIndexed { gIdx, (tier, list) ->
                        item(
                            key = "tier_${currentDetail.id}_${tier.name}",
                            span = { GridItemSpan(maxLineSpan) },
                            contentType = "tier_header"
                        ) {
                            EvwTierSectionHeader(
                                tier = tier,
                                count = list.size,
                                modifier = Modifier.padding(top = if (gIdx == 0) 2.dp else 12.dp)
                            )
                        }
                        itemsIndexed(
                            items = list,
                            key = { _, (muKey, _) -> muKey },
                            contentType = { _, _ -> "matchup_card" }
                        ) { idx, (_, mu) ->
                            MatchupPosterCard(
                                matchup = mu,
                                tier = tier,
                                isMainEvent = gIdx == 0 && idx == 0 && tier == MatchTier.MAIN,
                                repo = vm.repo,
                                onClick = { zoomedMatchup = mu }
                            )
                        }
                    }
                }
            }
        }
    }

    zoomedMatchup?.let { mu ->
        MatchupZoomDialog(matchup = mu, repo = vm.repo, onDismiss = { zoomedMatchup = null })
    }
}

@Composable
private fun EventHeroCard(detail: EventDetail, onOpenLive: () -> Unit) {
    val cleanDate = remember(detail.dateLine) { cleanDateSubtitle(detail.dateLine) }
    val countLabel = matchupCountLabel(detail.matchups.size)

    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(IntrinsicSize.Min)
            .clip(EvwHeroShape)
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, EvwHeroShape)
    ) {
        Box(
            modifier = Modifier
                .width(5.dp)
                .fillMaxHeight()
                .background(EvwVerticalSignatureGradient)
        )
        Column(
            modifier = Modifier
                .weight(1f)
                .padding(horizontal = 14.dp, vertical = 14.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            if (detail.matchups.isNotEmpty()) {
                val tierCounts = remember(detail.matchups) {
                    detail.matchups.groupingBy { it.tier }.eachCount().toList()
                }
                FlowRow(
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    EvwBadge(text = countLabel, container = EvwColors.SurfaceHi, content = EvwColors.Text)
                    tierCounts.forEach { (tier, n) ->
                        EvwBadge(
                            text = "${tier.badgeFr} · $n",
                            container = tierContainerColor(tier),
                            content = tierContentColor(tier)
                        )
                    }
                }
            }
            Text(
                text = detail.title.uppercase(),
                fontSize = 20.sp,
                lineHeight = 24.sp,
                fontWeight = FontWeight.Black,
                fontStyle = FontStyle.Italic,
                color = EvwColors.Text,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis
            )
            if (cleanDate.isNotEmpty()) {
                Text(text = cleanDate, fontSize = 13.sp, fontWeight = FontWeight.Bold, color = EvwColors.Gold)
            }
            if (detail.timings.isNotEmpty()) {
                val timingsText = remember(detail.timings) { detail.timings.joinToString(" · ") }
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(5.dp)) {
                    Icon(AppIcons.Schedule, contentDescription = null, tint = EvwColors.Muted, modifier = Modifier.size(14.dp))
                    Text(
                        text = timingsText,
                        style = MaterialTheme.typography.bodySmall,
                        color = EvwColors.Muted,
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis
                    )
                }
            }
            Spacer(Modifier.height(4.dp))
            EvwPrimaryButton(
                text = "Regarder sur EVW PPV",
                icon = Icons.Rounded.PlayArrow,
                onClick = onOpenLive,
                contentPadding = PaddingValues(horizontal = 14.dp, vertical = 9.dp)
            )
        }
    }
}

@Composable
private fun MatchupPosterCard(
    matchup: Matchup,
    tier: MatchTier,
    isMainEvent: Boolean,
    repo: EvwRepository,
    onClick: () -> Unit
) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .evwPressClickable(onClick = onClick)
    ) {
        val borderColor = if (isMainEvent) EvwColors.Gold.copy(alpha = 0.55f) else EvwColors.Border
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(0.8f)
                .clip(EvwCardShape)
                .border(1.dp, borderColor, EvwCardShape)
        ) {
            EvwAsyncImage(
                url = matchup.imageUrl,
                contentDescription = matchup.title,
                repo = repo,
                maxDim = 480,
                showMonogram = true,
                modifier = Modifier.fillMaxSize(),
                contentScale = ContentScale.Crop
            )
            Box(Modifier.fillMaxSize().background(MatchupPosterTopScrim))
            Column(
                verticalArrangement = Arrangement.spacedBy(4.dp),
                modifier = Modifier.align(Alignment.TopStart).padding(7.dp)
            ) {
                EvwTierBadge(tier)
                if (isMainEvent) {
                    EvwBadge(
                        text = "Main event",
                        container = EvwColors.Gold,
                        content = EvwColors.OnGold
                    )
                }
            }
        }
        Spacer(Modifier.height(7.dp))
        Text(
            text = matchup.title,
            fontSize = 12.sp,
            lineHeight = 16.sp,
            fontWeight = FontWeight.Bold,
            color = EvwColors.Text,
            minLines = 2,
            maxLines = 2,
            overflow = TextOverflow.Ellipsis,
            modifier = Modifier.padding(horizontal = 2.dp)
        )
    }
}

@Composable
internal fun MatchupZoomDialog(
    matchup: Matchup,
    repo: EvwRepository,
    onDismiss: () -> Unit
) {
    Dialog(
        onDismissRequest = onDismiss,
        properties = DialogProperties(usePlatformDefaultWidth = false)
    ) {
        Column(
            modifier = Modifier
                .padding(horizontal = 20.dp, vertical = 24.dp)
                .widthIn(max = 520.dp)
                .fillMaxWidth()
                .clip(EvwHeroShape)
                .background(EvwColors.SurfaceHi)
                .border(1.dp, EvwColors.BorderStrong, EvwHeroShape)
        ) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(start = 16.dp, end = 6.dp, top = 8.dp, bottom = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Column(
                    verticalArrangement = Arrangement.spacedBy(4.dp),
                    modifier = Modifier.weight(1f).padding(end = 8.dp)
                ) {
                    EvwTierBadge(matchup.tier)
                    Text(
                        text = matchup.title.uppercase(),
                        style = ZoomDialogTitleStyle,
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis
                    )
                }
                IconButton(onClick = onDismiss) {
                    Icon(Icons.Rounded.Close, contentDescription = "Fermer", tint = EvwColors.Text)
                }
            }
            EvwGradientBar(modifier = Modifier.fillMaxWidth(), height = 1.dp)
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier
                    .weight(1f, fill = false)
                    .fillMaxWidth()
                    .padding(12.dp)
            ) {
                EvwAsyncImage(
                    url = matchup.imageUrl,
                    contentDescription = matchup.title,
                    repo = repo,
                    showMonogram = true,
                    modifier = Modifier
                        .aspectRatio(0.8f)
                        .clip(EvwMediaShape)
                        .clickable(onClick = onDismiss),
                    contentScale = ContentScale.Fit
                )
            }
        }
    }
}

@Composable
private fun EventsSkeletonContent() {
    Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
        EvwSkeletonBox(modifier = Modifier.fillMaxWidth().height(120.dp), shape = EvwHeroShape)
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            repeat(2) {
                Column(Modifier.weight(1f)) {
                    EvwSkeletonBox(modifier = Modifier.fillMaxWidth().aspectRatio(0.8f), shape = EvwCardShape)
                    Spacer(Modifier.height(8.dp))
                    EvwSkeletonBox(modifier = Modifier.fillMaxWidth(0.85f).height(12.dp), shape = EvwBadgeShape)
                }
            }
        }
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            repeat(2) {
                EvwSkeletonBox(modifier = Modifier.weight(1f).aspectRatio(0.8f), shape = EvwCardShape)
            }
        }
    }
}

