package com.evwlite.app.ui

import androidx.compose.animation.AnimatedContent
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
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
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
        0.0f to Color.Transparent,
        0.32f to Color.Transparent,
        0.72f to EvwColors.Bg.copy(alpha = 0.72f),
        1.0f to EvwColors.Bg
    )
)

@Composable
internal fun HomeHero(
    tile: PortalTile,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onPlay: () -> Unit,
    onOpenFightCard: () -> Unit,
    status: TileStatus? = null,
    scrollOffsetProvider: () -> Float = { 0f }
) {
    val scrollOffset = scrollOffsetProvider()
    AnimatedContent(
        targetState = tile,
        contentKey = { "${it.title}|${it.thumbnailUrl}" },
        label = "hero_swap"
    ) { heroTile ->
        val effectiveStatus = if (heroTile == tile && status != null) status else portalTileStatus(heroTile)
        val cleanSub = remember(heroTile.subtitle) { cleanDateSubtitle(heroTile.subtitle) }
        val tileTier = remember(heroTile.title) { portalTileTier(heroTile.title) }
        val included = remember(heroTile.title, fightCard) { includedMatchupsForTile(heroTile.title, fightCard) }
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

        Column(modifier = Modifier.fillMaxWidth().background(EvwColors.Bg)) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .aspectRatio(16f / 9f)
                    .graphicsLayer {
                        translationY = scrollOffset * 0.25f
                        alpha = (1f - scrollOffset / 900f).coerceIn(0.65f, 1f)
                    }
                    .evwPressClickable(pressedScale = 0.97f, haptic = true, onClick = onPlay)
            ) {
                EvwAsyncImage(
                    url = heroTile.thumbnailUrl,
                    contentDescription = heroTile.title,
                    repo = repo,
                    maxDim = 1080,
                    showMonogram = true,
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize()
                )
                Box(Modifier.fillMaxSize().background(HeroScrimBrush))
                if (heroTile.progress > 0f) {
                    EvwFlushProgressBar(progress = heroTile.progress, modifier = Modifier.align(Alignment.BottomStart))
                }
            }

            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .background(EvwColors.Bg)
                    .padding(horizontal = 16.dp)
            ) {
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    TileStatusBadge(tile = heroTile, status = effectiveStatus, showReplay = true)
                    tileTier?.let { EvwTierBadge(it) }
                }
                Spacer(Modifier.height(8.dp))
                Text(
                    text = heroTile.title,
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
                        effectiveStatus == TileStatus.UPCOMING -> "Voir l'événement"
                        effectiveStatus == TileStatus.REPLAY && heroTile.progress > 0.02f -> "Reprendre"
                        else -> "Regarder"
                    }
                    EvwPrimaryButton(
                        text = ctaLabel,
                        icon = Icons.Rounded.PlayArrow,
                        onClick = onPlay,
                        modifier = Modifier.weight(1.35f)
                    )
                    EvwGlassButton(
                        text = "Combats",
                        icon = AppIcons.SportsMma,
                        onClick = onOpenFightCard,
                        modifier = Modifier.weight(1f)
                    )
                }
                Spacer(Modifier.height(6.dp))
            }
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
