package com.evwlite.app.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsPressedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.ripple
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import com.evwlite.app.data.EvwRepository
import kotlinx.coroutines.delay

// ───────────────────────── Shapes & borders ─────────────────────────

val EvwCardBorder = BorderStroke(1.dp, EvwColors.Border)
val EvwStrongBorder = BorderStroke(1.dp, EvwColors.BorderStrong)
val EvwWestBorder = BorderStroke(1.dp, EvwColors.West.copy(alpha = 0.50f))

val EvwPillShape = RoundedCornerShape(999.dp)
val EvwCardShape = RoundedCornerShape(12.dp)
val EvwHeroShape = RoundedCornerShape(16.dp)
val EvwMediaShape = RoundedCornerShape(10.dp)
val EvwButtonShape = RoundedCornerShape(10.dp)
val EvwBadgeShape = RoundedCornerShape(4.dp)

private val PlaceholderBrush = Brush.linearGradient(
    colors = listOf(Color(0xFF131A28), Color(0xFF0D121C), Color(0xFF080B11))
)

// ───────────────────────── Lifecycle helpers ─────────────────────────

/** True while the host is RESUMED — gates infinite animations to zero cost when paused. */
@Composable
internal fun rememberEvwIsResumed(): Boolean {
    val lifecycleOwner = LocalLifecycleOwner.current
    var isResumed by remember(lifecycleOwner) { mutableStateOf(lifecycleOwner.lifecycle.currentState.isAtLeast(Lifecycle.State.RESUMED)) }
    DisposableEffect(lifecycleOwner) {
        val observer = LifecycleEventObserver { _, event ->
            if (event == Lifecycle.Event.ON_RESUME) isResumed = true
            else if (event == Lifecycle.Event.ON_PAUSE) isResumed = false
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }
    return isResumed
}

// ───────────────────────── Interaction ─────────────────────────

/** Clickable with a subtle press-scale (fluid « sport » feel, draw-phase only). */
fun Modifier.evwPressClickable(
    enabled: Boolean = true,
    pressedScale: Float = 0.97f,
    role: Role = Role.Button,
    haptic: Boolean = false,
    onClick: () -> Unit
): Modifier = composed {
    val interaction = remember { MutableInteractionSource() }
    val pressed by interaction.collectIsPressedAsState()
    val scaleState = animateFloatAsState(
        targetValue = if (pressed && enabled) pressedScale else 1f,
        animationSpec = spring(dampingRatio = 0.7f, stiffness = 900f),
        label = "evwPressScale"
    )
    val haptics = LocalHapticFeedback.current
    this
        .graphicsLayer {
            val s = scaleState.value
            scaleX = s
            scaleY = s
        }
        .clickable(
            interactionSource = interaction,
            indication = ripple(),
            enabled = enabled,
            role = role,
            onClick = {
                if (haptic && enabled) haptics.performHapticFeedback(HapticFeedbackType.TextHandleMove)
                onClick()
            }
        )
}

// ───────────────────────── Brand ─────────────────────────

@Composable
fun EvwMediaPlaceholder(
    modifier: Modifier = Modifier,
    showMonogram: Boolean = true
) {
    Box(
        contentAlignment = Alignment.Center,
        modifier = modifier.background(PlaceholderBrush)
    ) {
        if (showMonogram) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("EVW", fontSize = 18.sp, fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, color = EvwColors.EastBright.copy(alpha = 0.22f))
                Text("LITE", fontSize = 18.sp, fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, color = EvwColors.WestBright.copy(alpha = 0.22f))
            }
        }
    }
}

@Composable
fun EvwBrandMark(modifier: Modifier = Modifier, fontSizeSp: Int = 22) {
    Column(modifier = modifier) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(
                "EVW",
                fontSize = fontSizeSp.sp,
                fontWeight = FontWeight.Black,
                fontStyle = FontStyle.Italic,
                letterSpacing = (-0.3).sp,
                color = EvwColors.Text
            )
            Text(
                "LITE",
                fontSize = fontSizeSp.sp,
                fontWeight = FontWeight.Black,
                fontStyle = FontStyle.Italic,
                letterSpacing = (-0.3).sp,
                color = EvwColors.West
            )
        }
        Spacer(Modifier.height(2.dp))
        EvwGradientBar(modifier = Modifier.width((fontSizeSp * 3.3f).dp), height = 3.dp)
    }
}

@Composable
fun EvwGradientBar(modifier: Modifier = Modifier, height: Dp = 2.dp) {
    Box(
        modifier = modifier
            .height(height)
            .clip(EvwPillShape)
            .background(EvwSignatureGradient)
    )
}

// ───────────────────────── Headers ─────────────────────────

@Composable
fun EvwScreenHeader(
    title: String,
    modifier: Modifier = Modifier,
    subtitle: String? = null,
    badgeText: String? = null,
    actions: @Composable RowScope.() -> Unit = {}
) {
    Row(
        modifier = modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Column(modifier = Modifier.weight(1f).padding(end = 8.dp)) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Column {
                    Text(
                        text = title.uppercase(),
                        fontSize = 24.sp,
                        lineHeight = 28.sp,
                        fontWeight = FontWeight.Black,
                        fontStyle = FontStyle.Italic,
                        letterSpacing = (-0.2).sp,
                        color = EvwColors.Text,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                    Spacer(Modifier.height(3.dp))
                    EvwGradientBar(modifier = Modifier.width(42.dp), height = 3.dp)
                }
                if (!badgeText.isNullOrEmpty()) {
                    EvwBadge(
                        text = badgeText,
                        container = EvwColors.SurfaceAlt,
                        content = EvwColors.TextSecondary,
                        border = EvwColors.Border
                    )
                }
            }
            if (!subtitle.isNullOrEmpty()) {
                Spacer(Modifier.height(5.dp))
                Text(
                    text = subtitle,
                    style = MaterialTheme.typography.bodySmall,
                    color = EvwColors.Muted,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }
        }
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(2.dp),
            content = actions
        )
    }
}

@Composable
fun EvwSectionTitle(
    title: String,
    modifier: Modifier = Modifier,
    count: Int? = null,
    subtitle: String? = null,
    actionLabel: String? = null,
    onAction: (() -> Unit)? = null
) {
    Column(modifier = modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.weight(1f)
            ) {
                Box(
                    modifier = Modifier
                        .width(4.dp)
                        .height(16.dp)
                        .clip(RoundedCornerShape(2.dp))
                        .background(EvwVerticalSignatureGradient)
                )
                Spacer(Modifier.width(8.dp))
                Text(
                    text = title.uppercase(),
                    style = EvwSectionTitleStyle,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.weight(1f, fill = false)
                )
                if (count != null) {
                    Spacer(Modifier.width(8.dp))
                    EvwBadge(
                        text = "$count",
                        container = EvwColors.SurfaceAlt,
                        content = EvwColors.Muted,
                        border = EvwColors.Border
                    )
                }
            }
            if (actionLabel != null && onAction != null) {
                Text(
                    text = "$actionLabel ›",
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Bold,
                    color = EvwColors.EastBright,
                    modifier = Modifier
                        .clip(EvwPillShape)
                        .evwPressClickable(onClick = onAction)
                        .padding(horizontal = 8.dp, vertical = 4.dp)
                )
            }
        }
        if (!subtitle.isNullOrEmpty()) {
            Spacer(Modifier.height(3.dp))
            Text(
                text = subtitle,
                style = MaterialTheme.typography.bodySmall,
                color = EvwColors.Gold,
                fontWeight = FontWeight.SemiBold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.padding(start = 12.dp)
            )
        }
    }
}

@Composable
fun EvwTopBar(
    title: String,
    onBack: () -> Unit,
    modifier: Modifier = Modifier,
    actions: @Composable RowScope.() -> Unit = {}
) {
    Column(modifier = modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(EvwColors.BgBar)
                .padding(horizontal = 6.dp, vertical = 6.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.weight(1f)
            ) {
                IconButton(onClick = onBack) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Rounded.ArrowBack,
                        contentDescription = "Retour",
                        tint = EvwColors.Text
                    )
                }
                Text(
                    text = title.uppercase(),
                    style = EvwSectionTitleStyle,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.padding(end = 8.dp)
                )
            }
            Row(verticalAlignment = Alignment.CenterVertically, content = actions)
        }
        EvwGradientBar(modifier = Modifier.fillMaxWidth(), height = 1.dp)
    }
}

// ───────────────────────── Badges & chips ─────────────────────────

@Composable
fun EvwBadge(
    text: String,
    modifier: Modifier = Modifier,
    container: Color = EvwColors.West,
    content: Color = Color.White,
    border: Color? = null,
    leadingIcon: ImageVector? = null
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(4.dp),
        modifier = modifier
            .clip(EvwBadgeShape)
            .background(container)
            .then(if (border != null) Modifier.border(1.dp, border, EvwBadgeShape) else Modifier)
            .padding(horizontal = 6.dp, vertical = 3.dp)
    ) {
        if (leadingIcon != null) {
            Icon(leadingIcon, contentDescription = null, tint = content, modifier = Modifier.size(11.dp))
        }
        Text(
            text = text.uppercase(),
            style = EvwBadgeTextStyle,
            color = content,
            maxLines = 1,
            softWrap = false
        )
    }
}

@Composable
fun EvwLiveBadge(modifier: Modifier = Modifier, label: String = "EN DIRECT") {
    val isResumed = rememberEvwIsResumed()
    val transition = if (isResumed) rememberInfiniteTransition(label = "evwLivePulse") else null
    val dotAlpha = transition?.animateFloat(
        initialValue = 1f,
        targetValue = 0.3f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 850, easing = LinearEasing),
            repeatMode = RepeatMode.Reverse
        ),
        label = "evwLiveDotAlpha"
    )
    val effectiveAlpha = if (isResumed) (dotAlpha?.value ?: 1f) else 1f
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(5.dp),
        modifier = modifier
            .clip(EvwBadgeShape)
            .background(EvwColors.West)
            .padding(horizontal = 7.dp, vertical = 3.dp)
    ) {
        Box(
            modifier = Modifier
                .size(6.dp)
                .graphicsLayer { alpha = effectiveAlpha }
                .clip(CircleShape)
                .background(Color.White)
        )
        Text(
            text = label.uppercase(),
            style = EvwBadgeTextStyle,
            color = Color.White,
            maxLines = 1,
            softWrap = false
        )
    }
}

@Composable
fun EvwUpcomingBadge(modifier: Modifier = Modifier, label: String = "À VENIR") {
    EvwBadge(text = label, container = EvwColors.Gold, content = EvwColors.OnGold, modifier = modifier)
}

/** Event broadcast state — drives which status badge is rendered. */
enum class EvwEventStatus { LIVE, UPCOMING, REPLAY }

@Composable
fun EvwStatusBadge(status: EvwEventStatus, modifier: Modifier = Modifier) {
    when (status) {
        EvwEventStatus.LIVE -> EvwLiveBadge(modifier = modifier)
        EvwEventStatus.UPCOMING -> EvwUpcomingBadge(modifier = modifier)
        EvwEventStatus.REPLAY -> EvwBadge(
            text = "REPLAY",
            container = EvwColors.SurfaceHi,
            content = EvwColors.TextSecondary,
            border = EvwColors.BorderStrong,
            modifier = modifier
        )
    }
}

/** Dark-glass broadcast countdown pill; ticks 1 Hz only while RESUMED and in the future. */
@Composable
fun EvwCountdownPill(
    startTimeUtcMs: Long,
    modifier: Modifier = Modifier,
    labelPrefix: String = ""
) {
    val isResumed = rememberEvwIsResumed()
    var nowMs by remember(startTimeUtcMs) {
        mutableStateOf(System.currentTimeMillis())
    }
    LaunchedEffect(startTimeUtcMs, isResumed) {
        while (isResumed && startTimeUtcMs > nowMs) {
            nowMs = System.currentTimeMillis()
            delay(1000L)
        }
    }
    val text = formatCountdown(startTimeUtcMs, nowMs)
    if (text.isEmpty()) return
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(4.dp),
        modifier = modifier
            .clip(EvwPillShape)
            .background(EvwColors.Surface.copy(alpha = 0.82f))
            .border(1.dp, EvwColors.Gold.copy(alpha = 0.55f), EvwPillShape)
            .padding(horizontal = 8.dp, vertical = 3.dp)
    ) {
        if (labelPrefix.isNotEmpty()) {
            Text(
                text = labelPrefix.uppercase(),
                style = EvwBadgeTextStyle,
                color = EvwColors.GoldSoft.copy(alpha = 0.85f),
                maxLines = 1,
                softWrap = false
            )
        }
        Text(
            text = text,
            style = EvwBadgeTextStyle,
            color = EvwColors.GoldSoft,
            maxLines = 1,
            softWrap = false
        )
    }
}

/** Neutral pill chip (division, weight, arm…). */
@Composable
fun EvwInfoChip(
    text: String,
    modifier: Modifier = Modifier,
    color: Color = EvwColors.TextSecondary,
    container: Color = EvwColors.SurfaceAlt,
    border: Color = EvwColors.Border
) {
    Text(
        text = text,
        fontSize = 11.sp,
        fontWeight = FontWeight.SemiBold,
        color = color,
        maxLines = 1,
        overflow = TextOverflow.Ellipsis,
        modifier = modifier
            .clip(EvwPillShape)
            .background(container)
            .border(1.dp, border, EvwPillShape)
            .padding(horizontal = 9.dp, vertical = 3.dp)
    )
}

/** Half-blue / half-red « VS » badge. */
@Composable
fun EvwVsBadge(modifier: Modifier = Modifier) {
    Box(
        contentAlignment = Alignment.Center,
        modifier = modifier
            .clip(EvwBadgeShape)
            .background(EvwSignatureGradient)
            .padding(horizontal = 8.dp, vertical = 4.dp)
    ) {
        Text(
            text = "VS",
            fontSize = 12.sp,
            fontWeight = FontWeight.Black,
            fontStyle = FontStyle.Italic,
            letterSpacing = 0.6.sp,
            color = Color.White
        )
    }
}
