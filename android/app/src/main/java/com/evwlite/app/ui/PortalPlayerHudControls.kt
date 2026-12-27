package com.evwlite.app.ui

import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.rounded.Lock
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.model.PlayerState
import com.evwlite.app.model.formatPlaybackTime
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlin.math.abs

private val SeekTrackColor = Color.White.copy(alpha = 0.22f)

internal val PLAYBACK_RATES = listOf(0.5, 0.75, 1.0, 1.25, 1.5, 2.0)

internal fun formatSpeedRate(rate: Double): String {
    val clean = when {
        abs(rate - rate.toInt()) < 0.01 -> rate.toInt().toString()
        else -> rate.toString()
    }
    return "${clean}x"
}

internal fun seekFraction(x: Float, width: Int, insetPx: Float): Float =
    ((x - insetPx) / (width - 2f * insetPx).coerceAtLeast(1f)).coerceIn(0f, 1f)

internal val TopHudGradient = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0xE605070C),
        0.58f to Color(0x8805070C),
        1.0f to Color.Transparent
    )
)

internal val BottomHudGradient = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color.Transparent,
        0.35f to Color(0x9905070C),
        0.72f to Color(0xDE05070C),
        1.0f to Color(0xF505070C)
    )
)

internal val HudGlassBg = Color(0x990A0D13)
internal val HudGlassBorder = Color.White.copy(alpha = 0.16f)
internal val HudSecondaryBg = Color.White.copy(alpha = 0.10f)
private val SeekGradientColors = listOf(EvwColors.East, EvwColors.West)
private val SeekGradientBrush = Brush.horizontalGradient(colors = SeekGradientColors)
private val TimeTotalSpanStyle = SpanStyle(
    color = Color.White.copy(alpha = 0.60f),
    fontWeight = FontWeight.Medium
)
private val SEEK_BAR_INSET = 8.dp

/** Glass meta pill (resolution, speed…). */
@Composable
internal fun HudGlassPill(text: String, onClick: (() -> Unit)? = null) {
    Text(
        text = text,
        color = Color.White,
        fontSize = 11.sp,
        fontWeight = FontWeight.ExtraBold,
        modifier = Modifier
            .clip(EvwPillShape)
            .background(Color.White.copy(alpha = 0.12f))
            .border(1.dp, HudGlassBorder, EvwPillShape)
            .then(if (onClick != null) Modifier.clickable(onClick = onClick) else Modifier)
            .padding(horizontal = 10.dp, vertical = 5.dp)
    )
}

/**
 * Seek bar « sport »: 20 % white track, East→West gradient progress, white handle.
 * Reports scrub positions continuously and commits on release (tap = immediate seek).
 */
@Composable
internal fun GradientSeekBar(
    value: Float,
    onScrub: (Float) -> Unit,
    onScrubEnd: () -> Unit,
    onScrubCancel: () -> Unit,
    modifier: Modifier = Modifier
) {
    val scrub by rememberUpdatedState(onScrub)
    val scrubEnd by rememberUpdatedState(onScrubEnd)
    val scrubCancel by rememberUpdatedState(onScrubCancel)
    var dragging by remember { mutableStateOf(false) }
    val thumbRadius by animateDpAsState(if (dragging) 9.5.dp else 6.5.dp, label = "seekThumb")
    val trackHeight by animateDpAsState(if (dragging) 6.dp else 4.dp, label = "seekTrack")

    Canvas(
        modifier = modifier
            .height(36.dp)
            .pointerInput(Unit) {
                val inset = SEEK_BAR_INSET.toPx()
                detectTapGestures(onTap = { o ->
                    scrub(seekFraction(o.x, size.width, inset))
                    scrubEnd()
                })
            }
            .pointerInput(Unit) {
                val inset = SEEK_BAR_INSET.toPx()
                detectHorizontalDragGestures(
                    onDragStart = { o ->
                        dragging = true
                        scrub(seekFraction(o.x, size.width, inset))
                    },
                    onDragEnd = {
                        dragging = false
                        scrubEnd()
                    },
                    onDragCancel = {
                        dragging = false
                        scrubCancel()
                    },
                    onHorizontalDrag = { change, _ ->
                        change.consume()
                        scrub(seekFraction(change.position.x, size.width, inset))
                    }
                )
            }
    ) {
        val inset = SEEK_BAR_INSET.toPx()
        val startX = inset
        val endX = size.width - inset
        val cy = size.height / 2f
        val th = trackHeight.toPx()
        val radius = CornerRadius(th / 2f, th / 2f)
        drawRoundRect(
            color = SeekTrackColor,
            topLeft = Offset(startX, cy - th / 2f),
            size = Size((endX - startX).coerceAtLeast(0f), th),
            cornerRadius = radius
        )
        val px = startX + (endX - startX) * value.coerceIn(0f, 1f)
        if (px > startX) {
            drawRoundRect(
                brush = SeekGradientBrush,
                topLeft = Offset(startX, cy - th / 2f),
                size = Size(px - startX, th),
                cornerRadius = radius
            )
        }
        val tr = thumbRadius.toPx()
        if (dragging) {
            drawCircle(color = EvwColors.West.copy(alpha = 0.28f), radius = tr + 5f, center = Offset(px, cy))
        }
        drawCircle(color = Color.Black.copy(alpha = 0.28f), radius = tr + 1.5f, center = Offset(px, cy))
        drawCircle(color = Color.White, radius = tr, center = Offset(px, cy))
    }
}

@Composable
internal fun PlayerNoVideoCard(
    onBack: () -> Unit,
    onRetry: () -> Unit,
    modifier: Modifier = Modifier
) {
    Card(
        shape = EvwHeroShape,
        border = EvwStrongBorder,
        colors = CardDefaults.cardColors(containerColor = EvwColors.SurfaceHi),
        modifier = modifier.padding(24.dp)
    ) {
        Column(
            modifier = Modifier.padding(18.dp),
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            Text(
                text = "Aucun flux vidéo actif",
                fontWeight = FontWeight.Bold,
                color = EvwColors.Text,
                fontSize = 15.sp
            )
            Spacer(Modifier.height(6.dp))
            Text(
                text = "Cet événement nécessite peut-être une connexion, un achat PPV ou n'a pas encore démarré.",
                color = EvwColors.Muted,
                fontSize = 12.sp,
                textAlign = TextAlign.Center
            )
            Spacer(Modifier.height(14.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                OutlinedButton(
                    onClick = onBack,
                    shape = EvwButtonShape,
                    border = EvwStrongBorder
                ) {
                    Text("Retour", color = EvwColors.Text)
                }
                Button(
                    onClick = onRetry,
                    shape = EvwButtonShape,
                    colors = ButtonDefaults.buttonColors(
                        containerColor = EvwColors.West,
                        contentColor = Color.White
                    )
                ) {
                    Text("Réessayer", fontWeight = FontWeight.Bold)
                }
            }
        }
    }
}

@Composable
internal fun PlayerLockChip(
    onUnlock: () -> Unit,
    modifier: Modifier = Modifier
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(6.dp),
        modifier = modifier
            .clip(EvwPillShape)
            .background(HudGlassBg)
            .border(1.dp, HudGlassBorder, EvwPillShape)
            .evwPressClickable(onClick = onUnlock)
            .padding(horizontal = 14.dp, vertical = 10.dp)
    ) {
        Icon(
            Icons.Rounded.Lock,
            contentDescription = "Déverrouiller l'écran",
            tint = EvwColors.GoldSoft,
            modifier = Modifier.size(18.dp)
        )
        Text(
            text = "Déverrouiller",
            color = Color.White,
            fontSize = 12.sp,
            fontWeight = FontWeight.Bold
        )
    }
}

@Composable
internal fun PlayerTopBar(
    title: String,
    isLive: Boolean,
    videoHeight: Int,
    isFullscreen: Boolean,
    onBack: () -> Unit,
    onLock: () -> Unit,
    modifier: Modifier = Modifier
) {
    Row(
        modifier = modifier
            .fillMaxWidth()
            .background(TopHudGradient)
            .then(
                if (isFullscreen) {
                    Modifier.windowInsetsPadding(
                        WindowInsets.safeDrawing.only(WindowInsetsSides.Top + WindowInsetsSides.Horizontal)
                    )
                } else {
                    Modifier
                }
            )
            .padding(horizontal = 12.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp),
            modifier = Modifier.weight(1f)
        ) {
            IconButton(
                onClick = onBack,
                modifier = Modifier
                    .size(40.dp)
                    .clip(CircleShape)
                    .background(HudSecondaryBg)
                    .border(1.dp, HudGlassBorder, CircleShape)
            ) {
                Icon(
                    Icons.AutoMirrored.Rounded.ArrowBack,
                    contentDescription = "Retour",
                    tint = Color.White,
                    modifier = Modifier.size(20.dp)
                )
            }
            Text(
                text = title,
                color = Color.White,
                fontWeight = FontWeight.ExtraBold,
                fontStyle = FontStyle.Italic,
                fontSize = 15.sp,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            if (isLive) {
                EvwLiveBadge()
            }
            if (videoHeight > 0) {
                HudGlassPill(text = "${videoHeight}p")
            }
            IconButton(
                onClick = onLock,
                modifier = Modifier
                    .size(40.dp)
                    .clip(CircleShape)
                    .background(HudSecondaryBg)
                    .border(1.dp, HudGlassBorder, CircleShape)
            ) {
                Icon(
                    AppIcons.LockOpen,
                    contentDescription = "Verrouiller l'écran",
                    tint = Color.White,
                    modifier = Modifier.size(19.dp)
                )
            }
        }
    }
}

@Composable
private fun HudTransportButton(
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    content: @Composable () -> Unit
) {
    val interactionSource = remember { MutableInteractionSource() }
    val pressed by interactionSource.collectIsPressedAsState()
    val haptics = LocalHapticFeedback.current
    val scale by animateFloatAsState(
        targetValue = if (pressed) 0.88f else 1f,
        animationSpec = spring(
            stiffness = Spring.StiffnessMediumLow,
            dampingRatio = Spring.DampingRatioMediumBouncy
        ),
        label = "hud_transport_scale"
    )
    IconButton(
        onClick = {
            haptics.performHapticFeedback(HapticFeedbackType.TextHandleMove)
            onClick()
        },
        interactionSource = interactionSource,
        modifier = modifier.graphicsLayer {
            scaleX = scale
            scaleY = scale
        },
        content = content
    )
}

@Composable
internal fun PlayerCenterTransport(
    buffering: Boolean,
    paused: Boolean,
    onPlayPause: () -> Unit,
    onSeekStep: (Boolean) -> Unit,
    modifier: Modifier = Modifier
) {
    Row(
        modifier = modifier,
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(28.dp)
    ) {
        HudTransportButton(
            onClick = { onSeekStep(false) },
            modifier = Modifier
                .size(54.dp)
                .clip(CircleShape)
                .background(HudSecondaryBg)
                .border(1.dp, HudGlassBorder, CircleShape)
        ) {
            Icon(
                AppIcons.Replay10,
                contentDescription = "Reculer de 10 secondes",
                tint = Color.White,
                modifier = Modifier.size(26.dp)
            )
        }

        if (buffering) {
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier
                    .size(70.dp)
                    .clip(CircleShape)
                    .background(HudGlassBg)
            ) {
                CircularProgressIndicator(
                    color = EvwColors.West,
                    trackColor = EvwColors.East.copy(alpha = 0.25f),
                    modifier = Modifier.size(38.dp),
                    strokeWidth = 3.dp
                )
            }
        } else {
            HudTransportButton(
                onClick = onPlayPause,
                modifier = Modifier
                    .size(70.dp)
                    .clip(CircleShape)
                    .background(EvwColors.West)
                    .border(2.dp, EvwColors.WestBright.copy(alpha = 0.55f), CircleShape)
            ) {
                Icon(
                    imageVector = if (paused) Icons.Rounded.PlayArrow else AppIcons.Pause,
                    contentDescription = if (paused) "Lecture" else "Pause",
                    tint = Color.White,
                    modifier = Modifier.size(38.dp)
                )
            }
        }

        HudTransportButton(
            onClick = { onSeekStep(true) },
            modifier = Modifier
                .size(54.dp)
                .clip(CircleShape)
                .background(HudSecondaryBg)
                .border(1.dp, HudGlassBorder, CircleShape)
        ) {
            Icon(
                AppIcons.Forward10,
                contentDescription = "Avancer de 10 secondes",
                tint = Color.White,
                modifier = Modifier.size(26.dp)
            )
        }
    }
}

@Composable
internal fun PlayerBottomBar(
    playerStateFlow: StateFlow<PlayerState>,
    hasVideo: Boolean,
    isLive: Boolean,
    hasDuration: Boolean,
    muted: Boolean,
    playbackRate: Double,
    isFullscreen: Boolean,
    isScrubbing: Boolean,
    scrubVal: Float,
    speedMenu: Boolean,
    fitCover: Boolean,
    onScrub: (Float) -> Unit,
    onScrubEnd: () -> Unit,
    onScrubCancel: () -> Unit,
    onJumpToLive: () -> Unit,
    onToggleMute: () -> Unit,
    onSpeedMenuChange: (Boolean) -> Unit,
    onSetRate: (Double) -> Unit,
    onToggleFitCover: () -> Unit,
    onToggleFullscreen: () -> Unit,
    modifier: Modifier = Modifier
) {
    Column(
        modifier = modifier
            .fillMaxWidth()
            .background(BottomHudGradient)
            .then(
                if (isFullscreen) {
                    Modifier.windowInsetsPadding(
                        WindowInsets.safeDrawing.only(WindowInsetsSides.Bottom + WindowInsetsSides.Horizontal)
                    )
                } else {
                    Modifier
                }
            )
            .padding(horizontal = 12.dp, vertical = 8.dp)
    ) {
        if (hasVideo && !isLive && hasDuration) {
            PlayerSeekBarSection(
                playerStateFlow = playerStateFlow,
                isScrubbing = isScrubbing,
                scrubVal = scrubVal,
                onScrub = onScrub,
                onScrubEnd = onScrubEnd,
                onScrubCancel = onScrubCancel,
                modifier = Modifier.fillMaxWidth()
            )
        }

        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                if (isLive) {
                    val isResumed = rememberEvwIsResumed()
                    val dotAlpha = if (isResumed) {
                        val pulse by rememberInfiniteTransition(label = "hud_live_dot")
                            .animateFloat(
                                initialValue = 1f,
                                targetValue = 0.35f,
                                animationSpec = infiniteRepeatable(tween(900), RepeatMode.Reverse),
                                label = "hud_live_dot_alpha"
                            )
                        pulse
                    } else {
                        1f
                    }
                    TextButton(onClick = onJumpToLive) {
                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            Box(
                                modifier = Modifier
                                    .size(7.dp)
                                    .graphicsLayer { alpha = dotAlpha }
                                    .clip(CircleShape)
                                    .background(EvwColors.WestBright)
                            )
                            Text(
                                text = "REVENIR AU DIRECT",
                                style = EvwBadgeTextStyle.copy(fontSize = 11.sp),
                                color = EvwColors.WestBright
                            )
                        }
                    }
                } else if (hasDuration) {
                    PlayerTimeReadout(
                        playerStateFlow = playerStateFlow,
                        isScrubbing = isScrubbing,
                        scrubVal = scrubVal
                    )
                }
            }

            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                IconButton(onClick = onToggleMute) {
                    Icon(
                        imageVector = if (muted) {
                            AppIcons.VolumeOff
                        } else {
                            AppIcons.VolumeUp
                        },
                        contentDescription = if (muted) "Activer le son" else "Couper le son",
                        tint = if (muted) EvwColors.WestBright else Color.White
                    )
                }
                Box {
                    HudGlassPill(
                        text = formatSpeedRate(playbackRate),
                        onClick = { onSpeedMenuChange(true) }
                    )
                    DropdownMenu(
                        expanded = speedMenu,
                        onDismissRequest = { onSpeedMenuChange(false) },
                        containerColor = EvwColors.SurfaceHi
                    ) {
                        PLAYBACK_RATES.forEach { r ->
                            val isActive = abs(playbackRate - r) < 0.05
                            DropdownMenuItem(
                                text = {
                                    Text(
                                        text = formatSpeedRate(r),
                                        color = if (isActive) EvwColors.WestBright else EvwColors.Text,
                                        fontWeight = if (isActive) FontWeight.Bold else FontWeight.Normal
                                    )
                                },
                                onClick = {
                                    onSpeedMenuChange(false)
                                    onSetRate(r)
                                }
                            )
                        }
                    }
                }
                IconButton(onClick = onToggleFitCover) {
                    Icon(
                        imageVector = AppIcons.AspectRatio,
                        contentDescription = "Format d'image",
                        tint = if (fitCover) EvwColors.GoldSoft else Color.White
                    )
                }
                IconButton(onClick = onToggleFullscreen) {
                    Icon(
                        imageVector = if (isFullscreen) {
                            AppIcons.FullscreenExit
                        } else {
                            AppIcons.Fullscreen
                        },
                        contentDescription = if (isFullscreen) "Quitter le plein écran" else "Plein écran",
                        tint = Color.White
                    )
                }
            }
        }
    }
}

@Composable
private fun PlayerSeekBarSection(
    playerStateFlow: StateFlow<PlayerState>,
    isScrubbing: Boolean,
    scrubVal: Float,
    onScrub: (Float) -> Unit,
    onScrubEnd: () -> Unit,
    onScrubCancel: () -> Unit,
    modifier: Modifier = Modifier
) {
    val timeFlow = remember(playerStateFlow) {
        playerStateFlow.map { it.currentTime to it.duration }.distinctUntilChanged()
    }
    val (currentTime, duration) = timeFlow.collectAsState(
        initial = remember(playerStateFlow) {
            val s = playerStateFlow.value
            s.currentTime to s.duration
        }
    ).value
    if (duration <= 0) return

    val sliderPos = if (isScrubbing) {
        scrubVal
    } else {
        (currentTime / duration).toFloat().coerceIn(0f, 1f)
    }
    Column(
        modifier = modifier,
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        if (isScrubbing) {
            Text(
                text = formatPlaybackTime(scrubVal * duration),
                color = Color.White,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                modifier = Modifier
                    .clip(EvwPillShape)
                    .background(Color(0xE60A0D13))
                    .border(1.dp, EvwColors.West.copy(alpha = 0.75f), EvwPillShape)
                    .padding(horizontal = 12.dp, vertical = 4.dp)
            )
            Spacer(Modifier.height(4.dp))
        }

        GradientSeekBar(
            value = sliderPos,
            onScrub = onScrub,
            onScrubEnd = onScrubEnd,
            onScrubCancel = onScrubCancel,
            modifier = Modifier.fillMaxWidth()
        )
    }
}

@Composable
private fun PlayerTimeReadout(
    playerStateFlow: StateFlow<PlayerState>,
    isScrubbing: Boolean,
    scrubVal: Float
) {
    val timeFlow = remember(playerStateFlow) {
        playerStateFlow.map { it.currentTime to it.duration }.distinctUntilChanged()
    }
    val (currentTime, duration) = timeFlow.collectAsState(
        initial = remember(playerStateFlow) {
            val s = playerStateFlow.value
            s.currentTime to s.duration
        }
    ).value
    if (duration <= 0) return

    val shownTime = if (isScrubbing) scrubVal * duration else currentTime
    val shownSec = shownTime.toLong()
    val durationSec = duration.toLong()
    val timeText = remember(shownSec, durationSec) {
        buildAnnotatedString {
            withStyle(SpanStyle(color = Color.White, fontWeight = FontWeight.Bold)) {
                append(formatPlaybackTime(shownSec.toDouble()))
            }
            withStyle(TimeTotalSpanStyle) {
                append(" / ${formatPlaybackTime(durationSec.toDouble())}")
            }
        }
    }
    Text(
        text = timeText,
        fontSize = 12.sp
    )
}
