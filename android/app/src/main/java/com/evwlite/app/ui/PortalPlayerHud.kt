package com.evwlite.app.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.WindowInsetsSides
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.only
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.Stable
import androidx.compose.runtime.collectAsState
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
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.PlayerState
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map

@Immutable
private data class PlayerChromeState(
    val hasVideo: Boolean,
    val paused: Boolean,
    val buffering: Boolean,
    val isLive: Boolean,
    val videoWidth: Int,
    val videoHeight: Int,
    val muted: Boolean,
    val playbackRate: Double,
    val hasDuration: Boolean,
    val title: String
)

private fun toChromeState(state: PlayerState): PlayerChromeState = PlayerChromeState(
    hasVideo = state.hasVideo,
    paused = state.paused,
    buffering = state.buffering,
    isLive = state.isLive,
    videoWidth = state.videoWidth,
    videoHeight = state.videoHeight,
    muted = state.muted,
    playbackRate = state.playbackRate,
    hasDuration = state.duration > 0,
    title = state.title
)

@Composable
internal fun NativePlayerHudOverlay(
    title: String,
    posterUrl: String,
    repo: EvwRepository,
    playerStateFlow: StateFlow<PlayerState>,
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
    val chromeFlow = remember(playerStateFlow) {
        playerStateFlow.map(::toChromeState).distinctUntilChanged()
    }
    val chrome by chromeFlow.collectAsState(
        initial = remember(playerStateFlow) { toChromeState(playerStateFlow.value) }
    )
    val resolvedTitle = title.ifEmpty { chrome.title }
    val hud = rememberPlayerHudState()

    val handleSurfaceTap by rememberUpdatedState<(Boolean) -> Unit> { isRight ->
        if (hud.locked) {
            hud.lockControlsVisible = !hud.lockControlsVisible
            return@rememberUpdatedState
        }
        val now = System.currentTimeMillis()
        if (chrome.hasVideo && now - hud.lastTapMs < 280L && hud.lastTapRight == isRight) {
            onSeekBy(if (isRight) 10.0 else -10.0)
            val fb = isRight to (if (isRight) "+10s" else "-10s")
            hud.lastSeekFeedback = fb
            hud.seekFeedback = fb
            hud.hudVisible = hud.hudBeforeLastTap
            hud.lastTapMs = 0L
        } else {
            hud.hudBeforeLastTap = hud.hudVisible
            hud.hudVisible = !hud.hudVisible
            hud.lastTapMs = now
            hud.lastTapRight = isRight
        }
    }

    LaunchedEffect(hud.locked, hud.lockControlsVisible) {
        if (hud.locked && hud.lockControlsVisible) {
            delay(3000)
            hud.lockControlsVisible = false
        }
    }

    LaunchedEffect(hud.hudVisible, chrome.paused, hud.isScrubbing, hud.speedMenu) {
        if (hud.hudVisible && !chrome.paused && !hud.isScrubbing && !hud.speedMenu) {
            delay(3500)
            hud.hudVisible = false
        }
    }

    LaunchedEffect(chrome.hasVideo) {
        if (chrome.hasVideo) {
            hud.showNoVideoHint = false
        } else {
            delay(4500)
            if (!chrome.hasVideo) hud.showNoVideoHint = true
        }
    }

    LaunchedEffect(hud.seekFeedback) {
        if (hud.seekFeedback != null) {
            delay(750)
            hud.seekFeedback = null
        }
    }

    LaunchedEffect(hud.statusHint) {
        if (hud.statusHint != null) {
            hud.lastStatusHint = hud.statusHint.orEmpty()
            delay(1100)
            hud.statusHint = null
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        // Poster backdrop while first video frame decodes
        AnimatedVisibility(
            visible = chrome.videoWidth == 0 && posterUrl.isNotEmpty(),
            enter = fadeIn(),
            exit = fadeOut(),
            modifier = Modifier.fillMaxSize()
        ) {
            Box(modifier = Modifier.fillMaxSize().background(Color.Black)) {
                EvwAsyncImage(
                    url = posterUrl,
                    contentDescription = resolvedTitle,
                    repo = repo,
                    maxDim = 720,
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
            visible = hud.seekFeedback != null,
            enter = fadeIn(tween(110)),
            exit = fadeOut(tween(180)),
            modifier = Modifier
                .align(if (hud.lastSeekFeedback.first) Alignment.CenterEnd else Alignment.CenterStart)
                .padding(horizontal = 36.dp)
        ) {
            val (isForward, label) = hud.seekFeedback ?: hud.lastSeekFeedback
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
                    imageVector = if (isForward) AppIcons.Forward10 else AppIcons.Replay10,
                    contentDescription = label,
                    tint = Color.White,
                    modifier = Modifier.size(22.dp)
                )
                Text(label, color = Color.White, fontWeight = FontWeight.Bold, fontSize = 15.sp)
            }
        }

        AnimatedVisibility(
            visible = hud.statusHint != null,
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
                text = hud.statusHint ?: hud.lastStatusHint,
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
        if (chrome.buffering && chrome.hasVideo && !hud.hudVisible) {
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

        if (hud.showNoVideoHint && !chrome.hasVideo) {
            PlayerNoVideoCard(
                onBack = onBack,
                onRetry = onRetry,
                modifier = Modifier.align(Alignment.Center)
            )
        }

        if (hud.locked) {
            AnimatedVisibility(
                visible = hud.lockControlsVisible,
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
                PlayerLockChip(
                    onUnlock = {
                        hud.locked = false
                        hud.hudVisible = true
                    }
                )
            }
            return@Box
        }

        AnimatedVisibility(
            visible = hud.hudVisible,
            enter = fadeIn(tween(120)),
            exit = fadeOut(tween(120)),
            modifier = Modifier.fillMaxSize()
        ) {
            Box(modifier = Modifier.fillMaxSize()) {
                PlayerTopBar(
                    title = resolvedTitle,
                    isLive = chrome.isLive,
                    videoHeight = chrome.videoHeight,
                    isFullscreen = isFullscreen,
                    onBack = onBack,
                    onLock = {
                        hud.locked = true
                        hud.lockControlsVisible = true
                    },
                    modifier = Modifier.align(Alignment.TopCenter)
                )

                if (chrome.hasVideo) {
                    PlayerCenterTransport(
                        buffering = chrome.buffering,
                        paused = chrome.paused,
                        onPlayPause = onPlayPause,
                        onSeekStep = { forward ->
                            onSeekBy(if (forward) 10.0 else -10.0)
                            val fb = forward to (if (forward) "+10s" else "-10s")
                            hud.lastSeekFeedback = fb
                            hud.seekFeedback = fb
                        },
                        modifier = Modifier.align(Alignment.Center)
                    )
                }

                PlayerBottomBar(
                    playerStateFlow = playerStateFlow,
                    hasVideo = chrome.hasVideo,
                    isLive = chrome.isLive,
                    hasDuration = chrome.hasDuration,
                    muted = chrome.muted,
                    playbackRate = chrome.playbackRate,
                    isFullscreen = isFullscreen,
                    isScrubbing = hud.isScrubbing,
                    scrubVal = hud.scrubVal,
                    speedMenu = hud.speedMenu,
                    fitCover = hud.fitCover,
                    onScrub = {
                        hud.isScrubbing = true
                        hud.scrubVal = it
                    },
                    onScrubEnd = {
                        if (hud.isScrubbing) {
                            hud.isScrubbing = false
                            onSeekTo(hud.scrubVal * playerStateFlow.value.duration)
                        }
                    },
                    onScrubCancel = { hud.isScrubbing = false },
                    onJumpToLive = onJumpToLive,
                    onToggleMute = onToggleMute,
                    onSpeedMenuChange = { hud.speedMenu = it },
                    onSetRate = onSetRate,
                    onToggleFitCover = {
                        hud.fitCover = !hud.fitCover
                        onSetFitCover(hud.fitCover)
                        hud.statusHint = if (hud.fitCover) "Mode : Remplir" else "Mode : Adapter"
                    },
                    onToggleFullscreen = onToggleFullscreen,
                    modifier = Modifier.align(Alignment.BottomCenter)
                )
            }
        }
    }
}

@Stable
internal class PlayerHudState {
    var hudVisible by mutableStateOf(true)
    var locked by mutableStateOf(false)
    var lockControlsVisible by mutableStateOf(true)
    var fitCover by mutableStateOf(false)
    var speedMenu by mutableStateOf(false)
    var isScrubbing by mutableStateOf(false)
    var scrubVal by mutableFloatStateOf(0f)
    var seekFeedback by mutableStateOf<Pair<Boolean, String>?>(null)
    var lastSeekFeedback by mutableStateOf(true to "+10s")
    var statusHint by mutableStateOf<String?>(null)
    var lastStatusHint by mutableStateOf("")
    var showNoVideoHint by mutableStateOf(false)
    var lastTapMs by mutableLongStateOf(0L)
    var lastTapRight by mutableStateOf(false)
    var hudBeforeLastTap by mutableStateOf(true)
}

@Composable
private fun rememberPlayerHudState(): PlayerHudState = remember { PlayerHudState() }
