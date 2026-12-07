package com.evwlite.app.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.animateDpAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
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
import androidx.compose.material.icons.automirrored.rounded.VolumeOff
import androidx.compose.material.icons.automirrored.rounded.VolumeUp
import androidx.compose.material.icons.rounded.AspectRatio
import androidx.compose.material.icons.rounded.Forward10
import androidx.compose.material.icons.rounded.Fullscreen
import androidx.compose.material.icons.rounded.FullscreenExit
import androidx.compose.material.icons.rounded.Lock
import androidx.compose.material.icons.rounded.LockOpen
import androidx.compose.material.icons.rounded.Pause
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Replay10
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
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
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
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.PlayerState
import com.evwlite.app.model.formatPlaybackTime
import kotlinx.coroutines.delay
import kotlin.math.abs

private val PLAYBACK_RATES = listOf(0.5, 0.75, 1.0, 1.25, 1.5, 2.0)

private fun formatSpeedRate(rate: Double): String {
    val clean = when {
        abs(rate - rate.toInt()) < 0.01 -> rate.toInt().toString()
        else -> rate.toString()
    }
    return "${clean}x"
}

private val TopHudGradient = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0xE605070C),
        0.58f to Color(0x8805070C),
        1.0f to Color.Transparent
    )
)

private val BottomHudGradient = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color.Transparent,
        0.35f to Color(0x9905070C),
        0.72f to Color(0xDE05070C),
        1.0f to Color(0xF505070C)
    )
)

private val HudGlassBg = Color(0x990A0D13)
private val HudGlassBorder = Color.White.copy(alpha = 0.16f)
private val HudSecondaryBg = Color.White.copy(alpha = 0.10f)
private val SeekGradientColors = listOf(EvwColors.East, EvwColors.West)

private val SEEK_BAR_INSET = 8.dp

/** Glass meta pill (resolution, speed…). */
@Composable
private fun HudGlassPill(text: String, onClick: (() -> Unit)? = null) {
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
private fun GradientSeekBar(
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

    fun seekFrac(x: Float, width: Int, insetPx: Float): Float =
        ((x - insetPx) / (width - 2f * insetPx).coerceAtLeast(1f)).coerceIn(0f, 1f)

    Canvas(
        modifier = modifier
            .height(36.dp)
            .pointerInput(Unit) {
                val inset = SEEK_BAR_INSET.toPx()
                detectTapGestures(onTap = { o ->
                    scrub(seekFrac(o.x, size.width, inset))
                    scrubEnd()
                })
            }
            .pointerInput(Unit) {
                val inset = SEEK_BAR_INSET.toPx()
                detectHorizontalDragGestures(
                    onDragStart = { o ->
                        dragging = true
                        scrub(seekFrac(o.x, size.width, inset))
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
                        scrub(seekFrac(change.position.x, size.width, inset))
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
            color = Color.White.copy(alpha = 0.22f),
            topLeft = Offset(startX, cy - th / 2f),
            size = Size((endX - startX).coerceAtLeast(0f), th),
            cornerRadius = radius
        )
        val px = startX + (endX - startX) * value.coerceIn(0f, 1f)
        if (px > startX) {
            drawRoundRect(
                brush = Brush.horizontalGradient(
                    colors = SeekGradientColors,
                    startX = startX,
                    endX = px.coerceAtLeast(startX + 1f)
                ),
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
internal fun NativePlayerHudOverlay(
    title: String,
    posterUrl: String,
    repo: EvwRepository,
    state: PlayerState,
    isFullscreen: Boolean,
    onBack: () -> Unit,
    onRetry: () -> Unit,
    onPlayPause: () -> Unit,
    onSeekTo: (Double) -> Unit,
    onSeekBy: (Double) -> Unit,
    onToggleMute: () -> Unit,
    onSetRate: (Double) -> Unit,
    onSetFitCover: (Boolean) -> Unit,
    onJumpToLive: () -> Unit,
    onToggleFullscreen: () -> Unit
) {
    var hudVisible by remember { mutableStateOf(true) }
    var locked by remember { mutableStateOf(false) }
    var lockControlsVisible by remember { mutableStateOf(true) }
    var fitCover by remember { mutableStateOf(false) }
    var speedMenu by remember { mutableStateOf(false) }
    var isScrubbing by remember { mutableStateOf(false) }
    var scrubVal by remember { mutableFloatStateOf(0f) }
    var seekFeedback by remember { mutableStateOf<Pair<Boolean, String>?>(null) }
    var lastSeekFeedback by remember { mutableStateOf(true to "+10s") }
    var statusHint by remember { mutableStateOf<String?>(null) }
    var lastStatusHint by remember { mutableStateOf("") }
    var showNoVideoHint by remember { mutableStateOf(false) }
    var lastTapMs by remember { mutableLongStateOf(0L) }
    var lastTapRight by remember { mutableStateOf(false) }
    var hudBeforeLastTap by remember { mutableStateOf(true) }

    val handleSurfaceTap by rememberUpdatedState<(Boolean) -> Unit> { isRight ->
        if (locked) {
            lockControlsVisible = !lockControlsVisible
            return@rememberUpdatedState
        }
        val now = System.currentTimeMillis()
        if (state.hasVideo && now - lastTapMs < 280L && lastTapRight == isRight) {
            onSeekBy(if (isRight) 10.0 else -10.0)
            val fb = isRight to (if (isRight) "+10s" else "-10s")
            lastSeekFeedback = fb
            seekFeedback = fb
            hudVisible = hudBeforeLastTap
            lastTapMs = 0L
        } else {
            hudBeforeLastTap = hudVisible
            hudVisible = !hudVisible
            lastTapMs = now
            lastTapRight = isRight
        }
    }

    LaunchedEffect(locked, lockControlsVisible) {
        if (locked && lockControlsVisible) {
            delay(3000)
            lockControlsVisible = false
        }
    }

    LaunchedEffect(hudVisible, state.paused, isScrubbing, speedMenu) {
        if (hudVisible && !state.paused && !isScrubbing && !speedMenu) {
            delay(3500)
            hudVisible = false
        }
    }

    LaunchedEffect(state.hasVideo) {
        if (state.hasVideo) {
            showNoVideoHint = false
        } else {
            delay(4500)
            if (!state.hasVideo) showNoVideoHint = true
        }
    }

    LaunchedEffect(seekFeedback) {
        if (seekFeedback != null) {
            delay(750)
            seekFeedback = null
        }
    }

    LaunchedEffect(statusHint) {
        if (statusHint != null) {
            lastStatusHint = statusHint.orEmpty()
            delay(1100)
            statusHint = null
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        // Poster backdrop while first video frame decodes
        AnimatedVisibility(
            visible = state.videoWidth == 0 && posterUrl.isNotEmpty(),
            enter = fadeIn(),
            exit = fadeOut(),
            modifier = Modifier.fillMaxSize()
        ) {
            Box(modifier = Modifier.fillMaxSize().background(Color.Black)) {
                EvwAsyncImage(
                    url = posterUrl,
                    contentDescription = title,
                    repo = repo,
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize()
                )
                Box(modifier = Modifier.fillMaxSize().background(Color.Black.copy(alpha = 0.55f)))
            }
        }

        // Left / Right gesture surface
        Row(modifier = Modifier.fillMaxSize()) {
            Box(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .pointerInput(Unit) {
                        detectTapGestures(onTap = { handleSurfaceTap(false) })
                    }
            )
            Box(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxHeight()
                    .pointerInput(Unit) {
                        detectTapGestures(onTap = { handleSurfaceTap(true) })
                    }
            )
        }

        // Left/Right double-tap seek feedback
        AnimatedVisibility(
            visible = seekFeedback != null,
            enter = fadeIn(tween(110)),
            exit = fadeOut(tween(180)),
            modifier = Modifier
                .align(if (lastSeekFeedback.first) Alignment.CenterEnd else Alignment.CenterStart)
                .padding(horizontal = 36.dp)
        ) {
            val (isForward, label) = seekFeedback ?: lastSeekFeedback
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(6.dp),
                modifier = Modifier
                    .clip(EvwPillShape)
                    .background(Color(0xD606080C))
                    .border(1.dp, HudGlassBorder, EvwPillShape)
                    .padding(horizontal = 16.dp, vertical = 10.dp)
            ) {
                Icon(
                    imageVector = if (isForward) Icons.Rounded.Forward10 else Icons.Rounded.Replay10,
                    contentDescription = label,
                    tint = Color.White,
                    modifier = Modifier.size(22.dp)
                )
                Text(label, color = Color.White, fontWeight = FontWeight.Bold, fontSize = 15.sp)
            }
        }

        AnimatedVisibility(
            visible = statusHint != null,
            enter = fadeIn(tween(120)),
            exit = fadeOut(tween(180)),
            modifier = Modifier
                .align(Alignment.TopCenter)
                .then(
                    if (isFullscreen) {
                        Modifier.windowInsetsPadding(WindowInsets.safeDrawing.only(WindowInsetsSides.Top))
                    } else {
                        Modifier
                    }
                )
                .padding(top = 64.dp)
        ) {
            Text(
                text = statusHint ?: lastStatusHint,
                color = Color.White,
                fontSize = 12.sp,
                fontWeight = FontWeight.SemiBold,
                modifier = Modifier
                    .clip(EvwPillShape)
                    .background(Color(0xD606080C))
                    .border(1.dp, HudGlassBorder, EvwPillShape)
                    .padding(horizontal = 14.dp, vertical = 6.dp)
            )
        }

        // Subtle buffering indicator even when HUD is hidden
        if (state.buffering && state.hasVideo && !hudVisible) {
            Box(
                modifier = Modifier
                    .align(Alignment.Center)
                    .clip(CircleShape)
                    .background(Color.Black.copy(alpha = 0.65f))
                    .padding(12.dp)
            ) {
                CircularProgressIndicator(
                    color = EvwColors.West,
                    modifier = Modifier.size(30.dp),
                    strokeWidth = 3.dp
                )
            }
        }

        if (showNoVideoHint && !state.hasVideo) {
            Card(
                shape = EvwHeroShape,
                border = EvwStrongBorder,
                colors = CardDefaults.cardColors(containerColor = EvwColors.SurfaceHi),
                modifier = Modifier
                    .align(Alignment.Center)
                    .padding(24.dp)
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

        if (locked) {
            AnimatedVisibility(
                visible = lockControlsVisible,
                enter = fadeIn(tween(150)),
                exit = fadeOut(tween(200)),
                modifier = Modifier
                    .align(Alignment.TopEnd)
                    .then(
                        if (isFullscreen) {
                            Modifier.windowInsetsPadding(
                                WindowInsets.safeDrawing.only(WindowInsetsSides.Top + WindowInsetsSides.End)
                            )
                        } else {
                            Modifier
                        }
                    )
                    .padding(12.dp)
            ) {
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    modifier = Modifier
                        .clip(EvwPillShape)
                        .background(HudGlassBg)
                        .border(1.dp, HudGlassBorder, EvwPillShape)
                        .evwPressClickable {
                            locked = false
                            hudVisible = true
                        }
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
            return@Box
        }

        AnimatedVisibility(
            visible = hudVisible,
            enter = fadeIn(tween(120)),
            exit = fadeOut(tween(120)),
            modifier = Modifier.fillMaxSize()
        ) {
            Box(modifier = Modifier.fillMaxSize()) {
                // Top gradient bar
                Row(
                    modifier = Modifier
                        .align(Alignment.TopCenter)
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
                        if (state.isLive) {
                            EvwLiveBadge()
                        }
                        if (state.videoHeight > 0) {
                            HudGlassPill(text = "${state.videoHeight}p")
                        }
                        IconButton(
                            onClick = {
                                locked = true
                                lockControlsVisible = true
                            },
                            modifier = Modifier
                                .size(40.dp)
                                .clip(CircleShape)
                                .background(HudSecondaryBg)
                                .border(1.dp, HudGlassBorder, CircleShape)
                        ) {
                            Icon(
                                Icons.Rounded.LockOpen,
                                contentDescription = "Verrouiller l'écran",
                                tint = Color.White,
                                modifier = Modifier.size(19.dp)
                            )
                        }
                    }
                }

                // Center transport controls
                if (state.hasVideo) {
                    Row(
                        modifier = Modifier.align(Alignment.Center),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(28.dp)
                    ) {
                        IconButton(
                            onClick = {
                                onSeekBy(-10.0)
                                val fb = false to "-10s"
                                lastSeekFeedback = fb
                                seekFeedback = fb
                            },
                            modifier = Modifier
                                .size(54.dp)
                                .clip(CircleShape)
                                .background(HudSecondaryBg)
                                .border(1.dp, HudGlassBorder, CircleShape)
                        ) {
                            Icon(
                                Icons.Rounded.Replay10,
                                contentDescription = "Reculer de 10 secondes",
                                tint = Color.White,
                                modifier = Modifier.size(26.dp)
                            )
                        }

                        if (state.buffering) {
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
                            IconButton(
                                onClick = onPlayPause,
                                modifier = Modifier
                                    .size(70.dp)
                                    .clip(CircleShape)
                                    .background(EvwColors.West)
                                    .border(2.dp, EvwColors.WestBright.copy(alpha = 0.55f), CircleShape)
                            ) {
                                Icon(
                                    imageVector = if (state.paused) Icons.Rounded.PlayArrow else Icons.Rounded.Pause,
                                    contentDescription = if (state.paused) "Lecture" else "Pause",
                                    tint = Color.White,
                                    modifier = Modifier.size(38.dp)
                                )
                            }
                        }

                        IconButton(
                            onClick = {
                                onSeekBy(10.0)
                                val fb = true to "+10s"
                                lastSeekFeedback = fb
                                seekFeedback = fb
                            },
                            modifier = Modifier
                                .size(54.dp)
                                .clip(CircleShape)
                                .background(HudSecondaryBg)
                                .border(1.dp, HudGlassBorder, CircleShape)
                        ) {
                            Icon(
                                Icons.Rounded.Forward10,
                                contentDescription = "Avancer de 10 secondes",
                                tint = Color.White,
                                modifier = Modifier.size(26.dp)
                            )
                        }
                    }
                }

                // Bottom gradient bar
                Column(
                    modifier = Modifier
                        .align(Alignment.BottomCenter)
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
                    if (state.hasVideo && !state.isLive && state.duration > 0) {
                        val sliderPos = if (isScrubbing) {
                            scrubVal
                        } else {
                            (state.currentTime / state.duration).toFloat().coerceIn(0f, 1f)
                        }
                        if (isScrubbing) {
                            Text(
                                text = formatPlaybackTime(scrubVal * state.duration),
                                color = Color.White,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier
                                    .align(Alignment.CenterHorizontally)
                                    .clip(EvwPillShape)
                                    .background(Color(0xE60A0D13))
                                    .border(1.dp, EvwColors.West.copy(alpha = 0.75f), EvwPillShape)
                                    .padding(horizontal = 12.dp, vertical = 4.dp)
                            )
                            Spacer(Modifier.height(4.dp))
                        }

                        GradientSeekBar(
                            value = sliderPos,
                            onScrub = {
                                isScrubbing = true
                                scrubVal = it
                            },
                            onScrubEnd = {
                                if (isScrubbing) {
                                    isScrubbing = false
                                    onSeekTo(scrubVal * state.duration)
                                }
                            },
                            onScrubCancel = {
                                isScrubbing = false
                            },
                            modifier = Modifier.fillMaxWidth()
                        )
                    }

                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            if (state.isLive) {
                                TextButton(onClick = onJumpToLive) {
                                    Text(
                                        text = "● REVENIR AU DIRECT",
                                        style = EvwBadgeTextStyle.copy(fontSize = 11.sp),
                                        color = EvwColors.WestBright
                                    )
                                }
                            } else if (state.duration > 0) {
                                val shownTime = if (isScrubbing) scrubVal * state.duration else state.currentTime
                                Text(
                                    text = buildAnnotatedString {
                                        withStyle(SpanStyle(color = Color.White, fontWeight = FontWeight.Bold)) {
                                            append(formatPlaybackTime(shownTime))
                                        }
                                        withStyle(
                                            SpanStyle(
                                                color = Color.White.copy(alpha = 0.60f),
                                                fontWeight = FontWeight.Medium
                                            )
                                        ) {
                                            append(" / ${formatPlaybackTime(state.duration)}")
                                        }
                                    },
                                    fontSize = 12.sp
                                )
                            }
                        }

                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(4.dp)
                        ) {
                            IconButton(onClick = onToggleMute) {
                                Icon(
                                    imageVector = if (state.muted) {
                                        Icons.AutoMirrored.Rounded.VolumeOff
                                    } else {
                                        Icons.AutoMirrored.Rounded.VolumeUp
                                    },
                                    contentDescription = if (state.muted) "Activer le son" else "Couper le son",
                                    tint = if (state.muted) EvwColors.WestBright else Color.White
                                )
                            }
                            Box {
                                HudGlassPill(
                                    text = formatSpeedRate(state.playbackRate),
                                    onClick = { speedMenu = true }
                                )
                                DropdownMenu(
                                    expanded = speedMenu,
                                    onDismissRequest = { speedMenu = false },
                                    containerColor = EvwColors.SurfaceHi
                                ) {
                                    PLAYBACK_RATES.forEach { r ->
                                        val isActive = abs(state.playbackRate - r) < 0.05
                                        DropdownMenuItem(
                                            text = {
                                                Text(
                                                    text = formatSpeedRate(r),
                                                    color = if (isActive) EvwColors.WestBright else EvwColors.Text,
                                                    fontWeight = if (isActive) FontWeight.Bold else FontWeight.Normal
                                                )
                                            },
                                            onClick = {
                                                speedMenu = false
                                                onSetRate(r)
                                            }
                                        )
                                    }
                                }
                            }
                            IconButton(
                                onClick = {
                                    fitCover = !fitCover
                                    onSetFitCover(fitCover)
                                    statusHint = if (fitCover) "Mode : Remplir" else "Mode : Adapter"
                                }
                            ) {
                                Icon(
                                    imageVector = Icons.Rounded.AspectRatio,
                                    contentDescription = "Format d'image",
                                    tint = if (fitCover) EvwColors.GoldSoft else Color.White
                                )
                            }
                            IconButton(onClick = onToggleFullscreen) {
                                Icon(
                                    imageVector = if (isFullscreen) {
                                        Icons.Rounded.FullscreenExit
                                    } else {
                                        Icons.Rounded.Fullscreen
                                    },
                                    contentDescription = if (isFullscreen) "Quitter le plein écran" else "Plein écran",
                                    tint = Color.White
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}
