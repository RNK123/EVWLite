package com.evwlite.app.ui

import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateContentSize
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
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AccountCircle
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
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
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.data.MatchCrossRefContext
import com.evwlite.app.data.resolveMatchup
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.PortalDialogAction
import com.evwlite.app.model.PortalDialogState
import com.evwlite.app.model.PortalTile
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.portalTileTier

private val EventHeroScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x5506080C),
        0.35f to Color.Transparent,
        0.70f to EvwColors.Bg.copy(alpha = 0.65f),
        1.0f to EvwColors.Bg.copy(alpha = 0.96f)
    )
)

@Composable
internal fun NativeEventDetailOverlay(
    tile: PortalTile?,
    dialogState: PortalDialogState,
    loggedIn: Boolean,
    fightCard: EventDetail?,
    repo: EvwRepository,
    crossRef: MatchCrossRefContext = MatchCrossRefContext(),
    onBack: () -> Unit,
    onSignIn: () -> Unit,
    onAction: (PortalDialogAction) -> Unit
) {
    val title = dialogState.title.ifEmpty { tile?.title.orEmpty() }
    val imageUrl = tile?.thumbnailUrl.orEmpty().ifEmpty { dialogState.imageUrl }
    val subtitle = remember(tile?.subtitle) { cleanDateSubtitle(tile?.subtitle.orEmpty()) }
    val duration = tile?.duration.orEmpty()
    val isReplay = duration.isNotEmpty()
    val tileTier = remember(tile?.title, title) {
        portalTileTier(tile?.title.orEmpty()) ?: portalTileTier(title)
    }
    val included = remember(title, tile?.title, fightCard) {
        includedMatchupsForTile(tile?.title.orEmpty(), fightCard) ?: includedMatchupsForTile(title, fightCard)
    }
    val isLiveEvent = remember(tile, title, subtitle, dialogState.actions) {
        (tile != null && portalTileStatus(tile) == TileStatus.LIVE) ||
            LIVE_WORD_RE.containsMatchIn(title) ||
            LIVE_WORD_RE.containsMatchIn(subtitle) ||
            dialogState.actions.any { it.kind == "watch" && LIVE_WORD_RE.containsMatchIn(it.label) }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
    ) {
        EvwTopBar(
            title = title.ifEmpty { "Événement" },
            onBack = onBack
        )

        Box(
            modifier = Modifier
                .fillMaxSize()
                .verticalScroll(rememberScrollState()),
            contentAlignment = Alignment.TopCenter
        ) {
            Column(
                modifier = Modifier
                    .widthIn(max = 760.dp)
                    .fillMaxWidth()
                    .padding(16.dp),
                verticalArrangement = Arrangement.spacedBy(14.dp)
            ) {
                // Hero preview (full-bleed poster with badge, title, gold date)
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(EvwHeroShape)
                        .border(1.dp, EvwColors.Border, EvwHeroShape)
                        .aspectRatio(16f / 9f)
                ) {
                    EvwAsyncImage(
                        url = imageUrl,
                        contentDescription = title,
                        repo = repo,
                        showMonogram = true,
                        modifier = Modifier.fillMaxSize(),
                        contentScale = ContentScale.Crop
                    )
                    Box(
                        modifier = Modifier
                            .fillMaxSize()
                            .background(EventHeroScrim)
                    )
                    Row(
                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                        modifier = Modifier
                            .align(Alignment.TopStart)
                            .padding(12.dp)
                    ) {
                        when {
                            isReplay -> EvwBadge(
                                text = "Replay · $duration",
                                container = Color.Black.copy(alpha = 0.72f),
                                content = Color.White,
                                border = Color.White.copy(alpha = 0.18f),
                                leadingIcon = Icons.Rounded.PlayArrow
                            )
                            isLiveEvent -> EvwLiveBadge()
                            else -> EvwUpcomingBadge()
                        }
                        tileTier?.let { EvwTierBadge(it) }
                    }
                    Column(
                        modifier = Modifier
                            .align(Alignment.BottomStart)
                            .padding(16.dp)
                    ) {
                        Text(
                            text = title,
                            style = EvwHeroTitleStyle.copy(fontSize = 21.sp, lineHeight = 25.sp),
                            maxLines = 3,
                            overflow = TextOverflow.Ellipsis
                        )
                        if (subtitle.isNotEmpty()) {
                            Spacer(Modifier.height(4.dp))
                            Text(
                                text = subtitle,
                                fontSize = 13.sp,
                                fontWeight = FontWeight.Bold,
                                color = EvwColors.Gold
                            )
                        }
                    }
                }

                AnimatedContent(
                    targetState = dialogState.open,
                    label = "dialog_reveal"
                ) { isOpen ->
                    Column(verticalArrangement = Arrangement.spacedBy(14.dp)) {
                        if (!isOpen) {
                            Card(
                                shape = EvwCardShape,
                                border = EvwCardBorder,
                                colors = CardDefaults.cardColors(containerColor = EvwColors.Surface),
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Column(
                                    modifier = Modifier.padding(16.dp),
                                    verticalArrangement = Arrangement.spacedBy(10.dp)
                                ) {
                                    Text(
                                        text = if (isReplay) "LANCEMENT DU REPLAY…" else "CHARGEMENT DE L'ÉVÉNEMENT…",
                                        style = EvwSectionTitleStyle.copy(fontSize = 13.sp)
                                    )
                                    LinearProgressIndicator(
                                        color = EvwColors.West,
                                        trackColor = EvwColors.East.copy(alpha = 0.22f),
                                        modifier = Modifier
                                            .fillMaxWidth()
                                            .height(4.dp)
                                            .clip(EvwPillShape)
                                    )
                                    Text(
                                        text = "Vérification de l'accès et préparation du lecteur natif.",
                                        style = MaterialTheme.typography.bodySmall,
                                        color = EvwColors.Muted
                                    )
                                }
                            }
                        } else {
                            if (dialogState.actions.isEmpty()) {
                                Card(
                                    shape = EvwCardShape,
                                    border = EvwCardBorder,
                                    colors = CardDefaults.cardColors(containerColor = EvwColors.Surface),
                                    modifier = Modifier.fillMaxWidth()
                                ) {
                                    Row(
                                        modifier = Modifier.padding(14.dp),
                                        verticalAlignment = Alignment.CenterVertically,
                                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                                    ) {
                                        Icon(
                                            imageVector = AppIcons.Schedule,
                                            contentDescription = null,
                                            tint = EvwColors.Gold,
                                            modifier = Modifier.size(20.dp)
                                        )
                                        Text(
                                            text = "Cet événement n'a pas encore commencé.",
                                            color = EvwColors.TextSecondary,
                                            fontSize = 13.sp
                                        )
                                    }
                                }
                            }

                            // Action buttons always prominently displayed above description
                            dialogState.actions.forEach { act ->
                                val btnLabel = localizePortalActionLabel(act.label, act.kind)
                                val icon = when (act.kind) {
                                    "buy" -> AppIcons.ConfirmationNumber
                                    "watch" -> Icons.Rounded.PlayArrow
                                    "signin" -> Icons.Rounded.AccountCircle
                                    else -> null
                                }
                                if (act.kind == "other") {
                                    OutlinedButton(
                                        onClick = { onAction(act) },
                                        shape = EvwButtonShape,
                                        border = EvwStrongBorder,
                                        colors = ButtonDefaults.outlinedButtonColors(
                                            containerColor = EvwColors.Surface,
                                            contentColor = EvwColors.Text
                                        ),
                                        contentPadding = PaddingValues(vertical = 12.dp, horizontal = 16.dp),
                                        modifier = Modifier.fillMaxWidth()
                                    ) {
                                        Text(btnLabel, fontWeight = FontWeight.SemiBold, fontSize = 14.sp)
                                    }
                                } else {
                                    Button(
                                        onClick = { onAction(act) },
                                        shape = EvwButtonShape,
                                        colors = ButtonDefaults.buttonColors(
                                            containerColor = if (act.kind == "signin") EvwColors.East else EvwColors.West,
                                            contentColor = Color.White
                                        ),
                                        contentPadding = PaddingValues(vertical = 14.dp, horizontal = 16.dp),
                                        modifier = Modifier.fillMaxWidth()
                                    ) {
                                        if (icon != null) {
                                            Icon(
                                                imageVector = icon,
                                                contentDescription = null,
                                                modifier = Modifier.size(18.dp)
                                            )
                                            Spacer(Modifier.width(7.dp))
                                        }
                                        Text(btnLabel, fontWeight = FontWeight.ExtraBold, fontSize = 14.sp)
                                    }
                                }
                            }

                            if (!loggedIn && dialogState.actions.none { it.kind == "signin" }) {
                                OutlinedButton(
                                    onClick = onSignIn,
                                    shape = EvwButtonShape,
                                    border = EvwWestBorder,
                                    colors = ButtonDefaults.outlinedButtonColors(
                                        containerColor = EvwColors.ErrorBg,
                                        contentColor = EvwColors.Text
                                    ),
                                    contentPadding = PaddingValues(vertical = 12.dp, horizontal = 16.dp),
                                    modifier = Modifier.fillMaxWidth()
                                ) {
                                    Icon(
                                        imageVector = Icons.Rounded.AccountCircle,
                                        contentDescription = null,
                                        tint = EvwColors.WestBright,
                                        modifier = Modifier.size(18.dp)
                                    )
                                    Spacer(Modifier.width(7.dp))
                                    Text(
                                        text = "Se connecter à mon compte EVW",
                                        fontWeight = FontWeight.SemiBold,
                                        fontSize = 13.sp
                                    )
                                }
                            }

                            included?.let { (tier, list) ->
                                IncludedMatchupsSection(
                                    tier = tier,
                                    matchups = list,
                                    eventTitle = fightCard?.title.orEmpty().ifEmpty { title },
                                    eventDate = fightCard?.dateLine.orEmpty().ifEmpty { subtitle },
                                    crossRef = crossRef,
                                    repo = repo
                                )
                            }

                            if (dialogState.description.isNotEmpty()) {
                                ExpandableDescriptionCard(description = dialogState.description)
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun IncludedMatchupsSection(
    tier: MatchTier,
    matchups: List<Matchup>,
    eventTitle: String,
    eventDate: String,
    crossRef: MatchCrossRefContext,
    repo: EvwRepository
) {
    var selectedMatchIdx by remember { mutableStateOf<Int?>(null) }
    val resolved = remember(matchups, eventTitle, eventDate, crossRef) {
        matchups.map { mu -> resolveMatchup(mu, eventTitle, eventDate, crossRef) }
    }
    IncludedMatchupsCard(
        tier = tier,
        matchups = matchups,
        subtitles = resolved.map { it.cardSubtitle() },
        repo = repo,
        onMatchupClick = { mu -> selectedMatchIdx = matchups.indexOf(mu) }
    )
    val modalIdx = selectedMatchIdx
    if (modalIdx != null && modalIdx in resolved.indices) {
        MatchDetailModal(
            matches = resolved,
            initialIndex = modalIdx,
            repo = repo,
            spoilerSafeDefault = true,
            onDismiss = { selectedMatchIdx = null }
        )
    }
}

@Composable
private fun ExpandableDescriptionCard(description: String) {
    var expanded by remember(description) { mutableStateOf(false) }
    var isOverflowing by remember(description) { mutableStateOf(description.length > 220 || description.count { it == '\n' } >= 4) }

    Card(
        shape = EvwCardShape,
        border = EvwCardBorder,
        colors = CardDefaults.cardColors(containerColor = EvwColors.Surface),
        modifier = Modifier
            .fillMaxWidth()
            .animateContentSize()
    ) {
        Column(modifier = Modifier.padding(14.dp)) {
            Text(
                text = "À PROPOS DE L'ÉVÉNEMENT",
                style = EvwSectionTitleStyle.copy(fontSize = 12.sp)
            )
            Spacer(Modifier.height(6.dp))
            Text(
                text = description,
                color = EvwColors.Muted,
                fontSize = 13.sp,
                lineHeight = 20.sp,
                maxLines = if (expanded) Int.MAX_VALUE else 4,
                overflow = TextOverflow.Ellipsis,
                onTextLayout = { result ->
                    if (!expanded && result.hasVisualOverflow) {
                        isOverflowing = true
                    }
                }
            )
            if (isOverflowing || expanded) {
                Spacer(Modifier.height(4.dp))
                TextButton(
                    onClick = { expanded = !expanded },
                    contentPadding = PaddingValues(horizontal = 4.dp, vertical = 2.dp)
                ) {
                    Text(
                        text = if (expanded) "Lire moins" else "Lire plus",
                        color = EvwColors.EastBright,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold
                    )
                    Spacer(Modifier.width(2.dp))
                    Icon(
                        imageVector = if (expanded) AppIcons.ExpandLess else AppIcons.ExpandMore,
                        contentDescription = null,
                        tint = EvwColors.EastBright,
                        modifier = Modifier.size(16.dp)
                    )
                }
            }
        }
    }
}

@Composable
private fun IncludedMatchupsCard(
    tier: MatchTier,
    matchups: List<Matchup>,
    subtitles: List<String>,
    repo: EvwRepository,
    onMatchupClick: (Matchup) -> Unit
) {
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, EvwCardShape)
            .padding(14.dp)
    ) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(
                text = "COMBATS INCLUS",
                style = EvwSectionTitleStyle.copy(fontSize = 13.sp),
                modifier = Modifier.weight(1f, fill = false)
            )
            EvwTierBadge(tier)
            Spacer(Modifier.weight(1f))
            Text(
                text = matchupCountLabel(matchups.size),
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.TextSecondary
            )
        }
        if (tier.accessFr.isNotEmpty()) {
            Spacer(Modifier.height(3.dp))
            Text(
                text = tier.accessFr,
                fontSize = 12.sp,
                fontWeight = FontWeight.SemiBold,
                color = tierAccentColor(tier)
            )
        }
        Spacer(Modifier.height(8.dp))
        matchups.forEachIndexed { idx, mu ->
            if (idx > 0) EvwDivider()
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(EvwMediaShape)
                    .evwPressClickable(pressedScale = 0.99f) { onMatchupClick(mu) }
                    .padding(vertical = 7.dp, horizontal = 2.dp)
            ) {
                EvwAsyncImage(
                    url = mu.imageUrl,
                    contentDescription = mu.title,
                    repo = repo,
                    maxDim = 160,
                    contentScale = ContentScale.Crop,
                    modifier = Modifier
                        .width(38.dp)
                        .height(48.dp)
                        .clip(EvwBadgeShape)
                        .border(1.dp, EvwColors.Border, EvwBadgeShape)
                )
                Spacer(Modifier.width(10.dp))
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = mu.title,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold,
                        color = EvwColors.Text,
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis
                    )
                    val subtitle = subtitles.getOrNull(idx).orEmpty()
                    if (subtitle.isNotBlank()) {
                        Spacer(Modifier.height(2.dp))
                        Text(
                            text = subtitle,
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
}
