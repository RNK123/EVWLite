package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material3.Button
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import com.evwlite.app.data.AthleteTapeInfo
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.data.HeadToHeadEntry
import com.evwlite.app.data.ResolvedMatchMetadata
import com.evwlite.app.model.MatchTier

@OptIn(ExperimentalLayoutApi::class)
@Composable
internal fun MatchDetailModal(
    matches: List<ResolvedMatchMetadata>,
    initialIndex: Int,
    repo: EvwRepository,
    spoilerSafeDefault: Boolean = true,
    onDismiss: () -> Unit
) {
    var currentIndex by remember(matches, initialIndex) {
        mutableIntStateOf(initialIndex.coerceIn(0, (matches.lastIndex).coerceAtLeast(0)))
    }
    var revealedSet by remember(matches) { mutableStateOf(emptySet<Int>()) }
    val meta = matches.getOrElse(currentIndex) { matches.firstOrNull() } ?: return
    val isRevealed = revealedSet.contains(currentIndex)

    Dialog(onDismissRequest = onDismiss, properties = DialogProperties(usePlatformDefaultWidth = false)) {
        Box(Modifier.fillMaxSize()) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color.Black.copy(alpha = 0.84f))
                    .clickable(onClick = onDismiss)
            )
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier.fillMaxSize()
            ) {
                Surface(
                    color = EvwColors.SurfaceElevated,
                    shape = RoundedCornerShape(20.dp),
                    border = EvwStrongBorder,
                    modifier = Modifier
                        .widthIn(max = 560.dp)
                        .fillMaxWidth(0.94f)
                        .heightIn(max = (0.90f * 1000).dp)
                ) {
                    Column(Modifier.fillMaxWidth()) {
                        Box(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(3.dp)
                                .background(EvwSignatureGradient)
                        )
                        // Header
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(horizontal = 14.dp, vertical = 10.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Column(modifier = Modifier.weight(1f).padding(end = 8.dp)) {
                                Text(
                                    text = meta.eventTitle,
                                    fontSize = 15.sp,
                                    fontWeight = FontWeight.ExtraBold,
                                    color = EvwColors.Text,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                Text(
                                    text = meta.eventDate,
                                    fontSize = 11.sp,
                                    color = EvwColors.Muted,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }
                            if (meta.boutNumber > 0) {
                                EvwBadge(
                                    text = "Combat #${meta.boutNumber}",
                                    container = EvwColors.SurfaceAlt,
                                    content = EvwColors.TextSecondary,
                                    border = EvwColors.Border
                                )
                                Spacer(Modifier.width(6.dp))
                            }
                            if (matches.size > 1) {
                                Text(
                                    text = "${currentIndex + 1}/${matches.size}",
                                    fontSize = 12.sp,
                                    fontWeight = FontWeight.Bold,
                                    color = EvwColors.Muted,
                                    modifier = Modifier.padding(horizontal = 6.dp)
                                )
                                IconButton(onClick = { if (currentIndex > 0) currentIndex-- }) {
                                    Icon(Icons.AutoMirrored.Rounded.ArrowBack, contentDescription = "Précédent", tint = EvwColors.Text)
                                }
                                IconButton(onClick = { if (currentIndex < matches.lastIndex) currentIndex++ }) {
                                    Icon(AppIcons.ChevronRight, contentDescription = "Suivant", tint = EvwColors.Text)
                                }
                            }
                            IconButton(onClick = onDismiss) {
                                Icon(Icons.Rounded.Close, contentDescription = "Fermer", tint = EvwColors.Text)
                            }
                        }
                        EvwGradientBar(modifier = Modifier.fillMaxWidth(), height = 1.dp)
                        Column(
                            modifier = Modifier
                                .fillMaxWidth()
                                .verticalScroll(rememberScrollState())
                                .padding(14.dp),
                            verticalArrangement = Arrangement.spacedBy(12.dp)
                        ) {
                            // Pills
                            FlowRow(
                                horizontalArrangement = Arrangement.spacedBy(6.dp),
                                verticalArrangement = Arrangement.spacedBy(6.dp)
                            ) {
                                val arm = meta.armDisplayFr()
                                if (arm.isNotBlank()) {
                                    val isRight = meta.arm.lowercase() == "right"
                                    EvwInfoChip(
                                        text = arm,
                                        color = Color.White,
                                        container = if (isRight) EvwColors.East.copy(alpha = 0.25f) else EvwColors.West.copy(alpha = 0.25f),
                                        border = if (isRight) EvwColors.East else EvwColors.West
                                    )
                                }
                                val weight = meta.weightDisplayFr()
                                if (weight.isNotBlank()) EvwInfoChip(text = weight)
                                val stakes = meta.stakesDisplayFr()
                                if (stakes.isNotBlank()) {
                                    val stakesLow = stakes.lowercase()
                                    val rawStakesLow = meta.stakes.lowercase()
                                    val isTitle = stakesLow.contains("titre") ||
                                        stakesLow.contains("title") ||
                                        stakesLow.contains("champion") ||
                                        rawStakesLow.contains("title") ||
                                        rawStakesLow.contains("champion")
                                    EvwBadge(
                                        text = stakes,
                                        container = if (isTitle) EvwColors.Gold else EvwColors.SurfaceAlt,
                                        content = if (isTitle) EvwColors.OnGold else EvwColors.TextSecondary,
                                        leadingIcon = if (isTitle) AppIcons.EmojiEvents else null
                                    )
                                }
                                val badge = meta.tier.badgeFr
                                if (badge.isNotBlank()) {
                                    EvwBadge(
                                        text = badge,
                                        container = tierContainerColor(meta.tier),
                                        content = tierContentColor(meta.tier)
                                    )
                                }
                            }
                            // Poster
                            if (meta.imageUrl.isNotBlank()) {
                                Box(
                                    contentAlignment = Alignment.Center,
                                    modifier = Modifier.fillMaxWidth()
                                ) {
                                    EvwAsyncImage(
                                        url = meta.imageUrl,
                                        contentDescription = meta.title,
                                        repo = repo,
                                        maxDim = 480,
                                        showMonogram = true,
                                        contentScale = ContentScale.Crop,
                                        modifier = Modifier
                                            .aspectRatio(3f / 4f)
                                            .heightIn(max = 300.dp)
                                            .clip(RoundedCornerShape(14.dp))
                                    )
                                }
                            }
                            // Title
                            Text(
                                text = meta.title,
                                fontSize = 20.sp,
                                fontWeight = FontWeight.Black,
                                fontStyle = FontStyle.Italic,
                                color = EvwColors.Text,
                                textAlign = TextAlign.Center,
                                modifier = Modifier.fillMaxWidth()
                            )
                            // Tale of tape
                            EvwSectionTitle(title = "TALE OF THE TAPE")
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.spacedBy(8.dp)
                            ) {
                                AthleteTapeCard(
                                    info = meta.athleteA,
                                    accent = EvwColors.East,
                                    border = EvwColors.East,
                                    repo = repo,
                                    modifier = Modifier.weight(1f)
                                )
                                AthleteTapeCard(
                                    info = meta.athleteB,
                                    accent = EvwColors.West,
                                    border = EvwColors.West,
                                    repo = repo,
                                    modifier = Modifier.weight(1f)
                                )
                            }
                            // H2H
                            val visibleH2h = if (meta.hasResult && spoilerSafeDefault && !isRevealed) {
                                meta.headToHead.filter { !it.isCurrentEvent }
                            } else {
                                meta.headToHead
                            }
                            if (visibleH2h.isNotEmpty()) {
                                EvwSectionTitle(title = "FACE-À-FACE (H2H)")
                                Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                                    visibleH2h.forEach { e ->
                                        H2hRow(e)
                                    }
                                }
                            }
                            // Result
                            if (meta.hasResult) {
                                EvwSectionTitle(title = "RÉSULTAT OFFICIEL")
                                if (spoilerSafeDefault && !isRevealed) {
                                    Column(
                                        modifier = Modifier
                                            .fillMaxWidth()
                                            .clip(RoundedCornerShape(12.dp))
                                            .background(EvwColors.Surface)
                                            .border(1.dp, EvwColors.Border, RoundedCornerShape(12.dp))
                                            .padding(16.dp),
                                        horizontalAlignment = Alignment.CenterHorizontally,
                                        verticalArrangement = Arrangement.spacedBy(8.dp)
                                    ) {
                                        Icon(AppIcons.LockOpen, contentDescription = null, tint = EvwColors.Muted, modifier = Modifier.size(28.dp))
                                        Text(
                                            text = "Résultat masqué (anti-spoiler)",
                                            fontWeight = FontWeight.Bold,
                                            color = EvwColors.Muted
                                        )
                                        Button(onClick = { revealedSet = revealedSet + currentIndex }) {
                                            Icon(AppIcons.Visibility, contentDescription = null, modifier = Modifier.size(16.dp))
                                            Spacer(Modifier.width(6.dp))
                                            Text("Révéler le résultat")
                                        }
                                    }
                                } else {
                                    Column(
                                        modifier = Modifier
                                            .fillMaxWidth()
                                            .clip(RoundedCornerShape(12.dp))
                                            .background(EvwColors.Gold.copy(alpha = 0.12f))
                                            .border(1.dp, EvwColors.Gold.copy(alpha = 0.5f), RoundedCornerShape(12.dp))
                                            .padding(16.dp),
                                        verticalArrangement = Arrangement.spacedBy(6.dp)
                                    ) {
                                        Text(
                                            text = "Vainqueur : ${meta.winner}",
                                            fontWeight = FontWeight.ExtraBold,
                                            color = EvwColors.GoldSoft
                                        )
                                        if (meta.score.isNotBlank()) {
                                            Text(
                                                text = meta.score,
                                                fontSize = 18.sp,
                                                fontWeight = FontWeight.Black,
                                                fontStyle = FontStyle.Italic,
                                                color = Color.White,
                                                modifier = Modifier
                                                    .clip(EvwPillShape)
                                                    .background(EvwColors.Bg)
                                                    .border(1.dp, EvwColors.BorderStrong, EvwPillShape)
                                                    .padding(horizontal = 12.dp, vertical = 4.dp)
                                            )
                                        }
                                        Text(text = "Perdant : ${meta.loser}", color = EvwColors.TextSecondary)
                                        if (meta.notes.isNotBlank()) {
                                            Text(text = meta.notes, style = MaterialTheme.typography.bodySmall, color = EvwColors.Muted)
                                        }
                                        if (spoilerSafeDefault) {
                                            Spacer(Modifier.height(4.dp))
                                            Button(onClick = { revealedSet = revealedSet - currentIndex }) {
                                                Icon(AppIcons.VisibilityOff, contentDescription = null, modifier = Modifier.size(16.dp))
                                                Spacer(Modifier.width(6.dp))
                                                Text("Masquer")
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun AthleteTapeCard(
    info: AthleteTapeInfo,
    accent: Color,
    border: Color,
    repo: EvwRepository,
    modifier: Modifier = Modifier
) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(12.dp))
            .background(EvwColors.Surface)
            .border(1.dp, border.copy(alpha = 0.6f), RoundedCornerShape(12.dp))
            .padding(10.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(6.dp)
    ) {
        Box(
            contentAlignment = Alignment.Center,
            modifier = Modifier
                .size(48.dp)
                .clip(CircleShape)
                .border(2.dp, border, CircleShape)
                .background(EvwColors.AvatarBg)
        ) {
            if (info.photoUrl.isNotBlank()) {
                EvwAsyncImage(
                    url = info.photoUrl,
                    contentDescription = info.displayName,
                    repo = repo,
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize()
                )
            } else {
                val initials = info.displayName.split(" ").mapNotNull { it.firstOrNull()?.toString() }.take(2).joinToString("")
                Text(text = initials.uppercase(), fontWeight = FontWeight.Black, color = accent)
            }
        }
        Text(
            text = info.displayName,
            fontWeight = FontWeight.Bold,
            color = EvwColors.Text,
            maxLines = 2,
            textAlign = TextAlign.Center,
            overflow = TextOverflow.Ellipsis
        )
        if (info.country.isNotBlank()) {
            Text(text = info.country, fontSize = 11.sp, color = EvwColors.Muted)
        }
        val rankText = when {
            info.isArmChampion || info.isChampion -> "Champion"
            info.armRank > 0 -> "#${info.armRank}" + (if (info.armRankDivision.isNotBlank()) " ${info.armRankDivision}" else "")
            info.bestRank > 0 -> "#${info.bestRank}" + (if (info.bestRankDivision.isNotBlank()) " ${info.bestRankDivision}" else "")
            else -> "Non classé"
        }
        EvwBadge(text = rankText, container = EvwColors.SurfaceAlt, content = EvwColors.TextSecondary, border = EvwColors.Border)
        if (info.careerWins + info.careerLosses > 0) {
            Text(text = "${info.careerWins}V - ${info.careerLosses}D", fontSize = 11.sp, color = EvwColors.Muted)
        }
    }
}

@Composable
private fun H2hRow(e: HeadToHeadEntry) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(8.dp))
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, RoundedCornerShape(8.dp))
            .padding(8.dp),
        verticalArrangement = Arrangement.spacedBy(2.dp)
    ) {
        Text(text = e.eventTitle, fontWeight = FontWeight.Bold, color = EvwColors.Text, maxLines = 1, overflow = TextOverflow.Ellipsis)
        Text(text = "${e.division} · ${e.score}", fontSize = 11.sp, color = EvwColors.Muted)
        Text(text = "Vainqueur : ${e.winner}", fontSize = 11.sp, color = EvwColors.GoldSoft)
    }
}
