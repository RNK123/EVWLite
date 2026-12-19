package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.PortalTile
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.portalTileTier
import com.evwlite.app.model.tier

private val TileBottomScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color.Transparent,
        0.55f to Color.Transparent,
        1.0f to Color(0xB806080C)
    )
)

private val PosterTopScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x9906080C),
        0.38f to Color.Transparent
    )
)

@Composable
internal fun FightCardRow(
    detail: EventDetail?,
    loading: Boolean,
    repo: EvwRepository,
    onSeeAll: () -> Unit,
    onPosterClick: (Matchup) -> Unit
) {
    val subtitle = remember(detail?.title, detail?.dateLine) {
        val d = detail ?: return@remember null
        listOf(d.title, cleanDateSubtitle(d.dateLine)).filter { it.isNotBlank() }.joinToString(" · ")
    }
    Column(modifier = Modifier.fillMaxWidth()) {
        EvwSectionTitle(
            title = "Carte des combats",
            subtitle = subtitle,
            actionLabel = "Tout voir",
            onAction = onSeeAll,
            modifier = Modifier.padding(start = 16.dp, end = 8.dp)
        )
        Spacer(Modifier.height(10.dp))
        val matchups = detail?.matchups.orEmpty()
        if (matchups.isEmpty()) {
            if (loading || detail == null) {
                LazyRow(
                    contentPadding = PaddingValues(horizontal = 16.dp),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                    userScrollEnabled = false
                ) {
                    items(count = 4, key = { "fc_skel_$it" }, contentType = { "skeleton" }) {
                        EvwSkeletonBox(Modifier.width(128.dp).aspectRatio(0.8f), shape = EvwCardShape)
                    }
                }
            } else {
                Text(
                    "Les affiches de cet événement n'ont pas encore été publiées.",
                    style = MaterialTheme.typography.bodySmall,
                    modifier = Modifier.padding(horizontal = 16.dp)
                )
            }
        } else {
            val groups = remember(matchups) { matchups.groupBy { it.tier }.toList() }
            LazyRow(
                contentPadding = PaddingValues(horizontal = 16.dp),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                groups.forEachIndexed { gIdx, (tier, list) ->
                    item(key = "tiersep_${detail?.id}_${gIdx}_${tier.name}", contentType = "tier_sep") {
                        TierSeparatorCard(tier = tier, count = list.size, onClick = onSeeAll)
                    }
                    itemsIndexed(
                        items = list,
                        key = { idx, mu -> "mu_${detail?.id}_${gIdx}_${idx}_${mu.imageUrl}" },
                        contentType = { _, _ -> "matchup_poster" }
                    ) { _, mu ->
                        Column(
                            modifier = Modifier
                                .width(128.dp)
                                .evwPressClickable { onPosterClick(mu) }
                        ) {
                            Box(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .aspectRatio(0.8f)
                                    .clip(EvwCardShape)
                                    .border(1.dp, EvwColors.Border, EvwCardShape)
                            ) {
                                EvwAsyncImage(
                                    url = mu.imageUrl,
                                    contentDescription = mu.title,
                                    repo = repo,
                                    maxDim = 480,
                                    showMonogram = true,
                                    contentScale = ContentScale.Crop,
                                    modifier = Modifier.fillMaxSize()
                                )
                                Box(Modifier.fillMaxSize().background(PosterTopScrim))
                                EvwTierBadge(tier, modifier = Modifier.align(Alignment.TopStart).padding(6.dp))
                            }
                            Spacer(Modifier.height(6.dp))
                            Text(
                                text = mu.title,
                                fontSize = 11.sp,
                                lineHeight = 14.sp,
                                fontWeight = FontWeight.Bold,
                                color = EvwColors.TextSecondary,
                                textAlign = TextAlign.Start,
                                minLines = 2,
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis
                            )
                        }
                    }
                }
            }
        }
    }
}

/** Small card opening each tier group in the home fight-card row. */
@Composable
private fun TierSeparatorCard(tier: MatchTier, count: Int, onClick: () -> Unit) {
    val tierBrush = remember(tier) {
        Brush.verticalGradient(listOf(tierContainerColor(tier).copy(alpha = 0.28f), EvwColors.Surface))
    }
    Column(
        verticalArrangement = Arrangement.SpaceBetween,
        modifier = Modifier
            .width(124.dp)
            .height(160.dp)
            .clip(EvwCardShape)
            .background(tierBrush)
            .border(1.dp, tierAccentColor(tier).copy(alpha = 0.45f), EvwCardShape)
            .evwPressClickable(onClick = onClick)
            .padding(10.dp)
    ) {
        EvwTierBadge(tier)
        Column {
            Text(
                text = tier.labelFr.uppercase(),
                style = EvwSectionTitleStyle.copy(fontSize = 12.sp, lineHeight = 15.sp, letterSpacing = 0.3.sp),
                maxLines = 3,
                overflow = TextOverflow.Ellipsis
            )
            Spacer(Modifier.height(4.dp))
            Text(
                text = matchupCountLabel(count),
                fontSize = 11.sp,
                fontWeight = FontWeight.Bold,
                color = tierAccentColor(tier)
            )
        }
    }
}

@Composable
internal fun PortalSectionRow(
    entry: FilteredCatalogSection,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onPlayTile: (PortalTile) -> Unit
) {
    Column(modifier = Modifier.fillMaxWidth()) {
        EvwSectionTitle(
            title = entry.section.title,
            count = entry.tiles.size,
            modifier = Modifier.padding(horizontal = 16.dp)
        )
        Spacer(Modifier.height(10.dp))
        LazyRow(
            contentPadding = PaddingValues(horizontal = 16.dp),
            horizontalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            items(
                items = entry.tiles,
                key = { "t_${it.sectionIdx}_${it.tileIdx}_${it.title}" },
                contentType = { "portal_tile" }
            ) { tile ->
                PortalTileCard(tile = tile, fightCard = fightCard, repo = repo, onClick = { onPlayTile(tile) })
            }
        }
    }
}

@Composable
private fun PortalTileCard(
    tile: PortalTile,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onClick: () -> Unit
) {
    val cleanSub = remember(tile.subtitle) { cleanDateSubtitle(tile.subtitle) }
    val status = remember(tile.duration, tile.title, tile.subtitle) { portalTileStatus(tile) }
    val tileTier = remember(tile.title) { portalTileTier(tile.title) }
    val included = remember(tile.title, fightCard) { includedMatchupsForTile(tile.title, fightCard) }
    val cardBorderColor = if (status == TileStatus.LIVE) EvwColors.West.copy(alpha = 0.55f) else EvwColors.Border
    Column(
        modifier = Modifier
            .width(236.dp)
            .clip(EvwCardShape)
            .background(EvwColors.Surface)
            .border(1.dp, cardBorderColor, EvwCardShape)
            .evwPressClickable(onClick = onClick)
    ) {
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(16f / 9f)
        ) {
            EvwAsyncImage(
                url = tile.thumbnailUrl,
                contentDescription = tile.title,
                repo = repo,
                maxDim = 480,
                showMonogram = true,
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
            Box(Modifier.fillMaxSize().background(TileBottomScrim))
            if (tile.duration.isNotEmpty()) {
                Text(
                    text = tile.duration,
                    color = Color.White,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.ExtraBold,
                    modifier = Modifier
                        .align(Alignment.BottomEnd)
                        .padding(end = 6.dp, bottom = if (tile.progress > 0f) 9.dp else 6.dp)
                        .clip(EvwBadgeShape)
                        .background(Color.Black.copy(alpha = 0.80f))
                        .padding(horizontal = 6.dp, vertical = 2.dp)
                )
            } else {
                TileStatusBadge(tile = tile, modifier = Modifier.align(Alignment.TopStart).padding(7.dp))
            }
            if (tileTier != null) {
                EvwTierBadge(tileTier, modifier = Modifier.align(Alignment.TopEnd).padding(7.dp))
            }
            if (tile.progress > 0f) {
                EvwFlushProgressBar(progress = tile.progress, modifier = Modifier.align(Alignment.BottomStart))
            }
        }
        Column(modifier = Modifier.padding(horizontal = 10.dp, vertical = 9.dp)) {
            Text(
                text = tile.title,
                fontSize = 13.sp,
                lineHeight = 17.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.Text,
                minLines = 2,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis
            )
            Spacer(Modifier.height(3.dp))
            Text(
                text = cleanSub.ifEmpty { " " },
                fontSize = 11.sp,
                fontWeight = FontWeight.Medium,
                color = EvwColors.Muted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            included?.let { (tier, list) ->
                Spacer(Modifier.height(3.dp))
                Text(
                    text = "${matchupCountLabel(list.size)} inclus",
                    fontSize = 11.sp,
                    fontWeight = FontWeight.ExtraBold,
                    color = tierAccentColor(tier),
                    maxLines = 1
                )
            }
        }
    }
}

@Composable
internal fun RowSkeleton() {
    Column(Modifier.padding(horizontal = 16.dp)) {
        EvwSkeletonBox(Modifier.fillMaxWidth(0.4f).height(16.dp), shape = EvwBadgeShape)
        Spacer(Modifier.height(10.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            repeat(2) {
                EvwSkeletonBox(Modifier.width(236.dp).aspectRatio(16f / 9f), shape = EvwCardShape)
            }
        }
    }
}
