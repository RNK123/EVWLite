package com.evwlite.app.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.animation.expandVertically
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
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

/** Calm dark neutral surface for spoiler-hidden matches. */
private val HiddenMatchBrush: Brush = Brush.verticalGradient(
    listOf(EvwColors.Surface, EvwColors.Bg.copy(alpha = 0.55f), EvwColors.Surface)
)

/** East/West subtle winner glow tint over the base surface for revealed matches. */
private val RevealedMatchBrush: Brush = Brush.horizontalGradient(
    listOf(EvwColors.EastGlow, EvwColors.Surface, EvwColors.WestGlow)
)

@Composable
internal fun MatchResultCard(
    match: MatchResult,
    isShown: Boolean,
    canToggleSpoiler: Boolean,
    photoIndex: AthletePhotoIndex,
    divisionWeights: Map<String, String>,
    repo: EvwRepository,
    onToggleReveal: () -> Unit,
    onOpenDetails: () -> Unit = {}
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
        if (isShown) EvwColors.Gold.copy(alpha = 0.5f) else EvwColors.Border,
        label = "matchBorder"
    )

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .background(if (isShown) RevealedMatchBrush else HiddenMatchBrush)
            .border(1.dp, borderColor, EvwCardShape)
            .evwPressClickable(
                enabled = canToggleSpoiler,
                pressedScale = 0.985f,
                haptic = true,
                onClick = onToggleReveal
            )
            .padding(12.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        AnimatedContent(
            targetState = isShown,
            transitionSpec = {
                (expandVertically(tween(220)) +
                    slideInVertically(tween(200)) { it / 6 } +
                    fadeIn(tween(200))) togetherWith fadeOut(tween(120))
            },
            label = "spoilerReveal"
        ) { shown ->
            if (shown) {
                RevealedMatchBody(match, winnerPhoto, loserPhoto, repo)
            } else {
                HiddenMatchBody(match, winnerPhoto, loserPhoto, repo)
            }
        }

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
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(4.dp),
                    modifier = Modifier
                        .clip(EvwPillShape)
                        .background(EvwColors.SurfaceAlt)
                        .border(1.dp, EvwColors.Border, EvwPillShape)
                        .evwPressClickable(pressedScale = 0.985f, haptic = true, onClick = onOpenDetails)
                        .padding(horizontal = 10.dp, vertical = 5.dp)
                ) {
                    Text(
                        text = "Détails",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        color = EvwColors.TextSecondary
                    )
                }
                if (canToggleSpoiler) {
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(4.dp),
                        modifier = Modifier
                            .clip(EvwPillShape)
                            .background(if (isShown) EvwColors.SurfaceAlt else EvwColors.East.copy(alpha = 0.16f))
                            .border(1.dp, if (isShown) EvwColors.Border else EvwColors.East.copy(alpha = 0.55f), EvwPillShape)
                            .evwPressClickable(pressedScale = 0.985f, haptic = true, onClick = onToggleReveal)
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
