package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.RectangleShape
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.PortalTile
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.portalTileTier

private val HeroScrimBrush = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x6606080C),
        0.30f to Color.Transparent,
        0.62f to EvwColors.Bg.copy(alpha = 0.55f),
        1.0f to EvwColors.Bg
    )
)

@Composable
internal fun HomeHero(
    tile: PortalTile,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onPlay: () -> Unit,
    onOpenFightCard: () -> Unit
) {
    val cleanSub = remember(tile.subtitle) { cleanDateSubtitle(tile.subtitle) }
    val status = remember(tile.duration, tile.title, tile.subtitle) { portalTileStatus(tile) }
    val tileTier = remember(tile.title) { portalTileTier(tile.title) }
    val included = remember(tile.title, fightCard) { includedMatchupsForTile(tile.title, fightCard) }
    val includedText = remember(included) {
        included?.let { (tier, list) ->
            buildAnnotatedString {
                withStyle(SpanStyle(color = tierAccentColor(tier), fontWeight = FontWeight.ExtraBold)) {
                    append("Inclut ${matchupCountLabel(list.size)} : ")
                }
                append(list.joinToString(" · ") { it.title })
            }
        }
    }

    // Custom single-pass layout overlaps content onto the bottom 64dp of the 16:9 image
    // without triggering BoxWithConstraints subcomposition.
    Layout(
        modifier = Modifier.fillMaxWidth(),
        content = {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .aspectRatio(16f / 9f)
                    .evwPressClickable(pressedScale = 0.99f, onClick = onPlay)
            ) {
                EvwAsyncImage(
                    url = tile.thumbnailUrl,
                    contentDescription = tile.title,
                    repo = repo,
                    maxDim = 1080,
                    showMonogram = true,
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize()
                )
                Box(Modifier.fillMaxSize().background(HeroScrimBrush))
                if (tile.progress > 0f) {
                    EvwFlushProgressBar(progress = tile.progress, modifier = Modifier.align(Alignment.BottomStart))
                }
            }
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 16.dp)
            ) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    TileStatusBadge(tile = tile, showReplay = true)
                    tileTier?.let { EvwTierBadge(it) }
                }
                Spacer(Modifier.height(8.dp))
                Text(
                    text = tile.title,
                    style = EvwHeroTitleStyle,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis
                )
                if (cleanSub.isNotEmpty()) {
                    Spacer(Modifier.height(4.dp))
                    Text(
                        text = cleanSub,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold,
                        color = EvwColors.Gold,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }
                if (includedText != null) {
                    Spacer(Modifier.height(8.dp))
                    Text(
                        text = includedText,
                        fontSize = 12.sp,
                        lineHeight = 16.sp,
                        color = EvwColors.TextSecondary,
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis
                    )
                }
                Spacer(Modifier.height(14.dp))
                Row(horizontalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxWidth()) {
                    val ctaLabel = when {
                        status == TileStatus.UPCOMING -> "Voir l'événement"
                        status == TileStatus.REPLAY && tile.progress > 0.02f -> "Reprendre"
                        else -> "Regarder"
                    }
                    EvwPrimaryButton(
                        text = ctaLabel,
                        icon = Icons.Rounded.PlayArrow,
                        onClick = onPlay,
                        modifier = Modifier.weight(1f)
                    )
                    EvwGlassButton(
                        text = "Combats",
                        icon = AppIcons.SportsMma,
                        onClick = onOpenFightCard,
                        modifier = Modifier.weight(1f)
                    )
                }
            }
        }
    ) { measurables, constraints ->
        val overlapPx = 64.dp.roundToPx()
        val imagePlaceable = measurables[0].measure(constraints.copy(minHeight = 0))
        val contentPlaceable = measurables[1].measure(constraints.copy(minHeight = 0))
        val contentTop = (imagePlaceable.height - overlapPx).coerceAtLeast(0)
        val totalHeight = maxOf(imagePlaceable.height, contentTop + contentPlaceable.height)
        layout(constraints.maxWidth, totalHeight) {
            imagePlaceable.placeRelative(0, 0)
            contentPlaceable.placeRelative(0, contentTop)
        }
    }
}

@Composable
internal fun HeroSkeleton() {
    Column {
        EvwSkeletonBox(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(16f / 9f),
            shape = RectangleShape
        )
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            EvwSkeletonBox(Modifier.fillMaxWidth(0.7f).height(24.dp), shape = EvwBadgeShape)
            EvwSkeletonBox(Modifier.fillMaxWidth(0.4f).height(14.dp), shape = EvwBadgeShape)
            EvwSkeletonBox(Modifier.fillMaxWidth().height(42.dp), shape = EvwButtonShape)
        }
    }
}
