package com.evwlite.app.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateDpAsState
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
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.ArrowBack
import androidx.compose.material.icons.rounded.Check
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.KeyboardArrowDown
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.SwitchColors
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.ripple
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.BiasAlignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.MatchTier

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

private val ShimmerColors = listOf(EvwColors.Surface, EvwColors.SurfaceHi, EvwColors.Surface)

// ───────────────────────── Interaction ─────────────────────────

/** Clickable with a subtle 0.97 press-scale (fluid « sport » feel, draw-phase only). */
fun Modifier.evwPressClickable(
    enabled: Boolean = true,
    pressedScale: Float = 0.97f,
    role: Role = Role.Button,
    onClick: () -> Unit
): Modifier = composed {
    val interaction = remember { MutableInteractionSource() }
    val pressed by interaction.collectIsPressedAsState()
    val scaleState = animateFloatAsState(
        targetValue = if (pressed && enabled) pressedScale else 1f,
        animationSpec = spring(dampingRatio = 0.7f, stiffness = 900f),
        label = "evwPressScale"
    )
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
            onClick = onClick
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
            Row(
                verticalAlignment = Alignment.CenterVertically,
                modifier = Modifier.alpha(0.22f)
            ) {
                Text("EVW", fontSize = 18.sp, fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, color = EvwColors.EastBright)
                Text("LITE", fontSize = 18.sp, fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, color = EvwColors.WestBright)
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
    val transition = rememberInfiniteTransition(label = "evwLivePulse")
    val dotAlpha = transition.animateFloat(
        initialValue = 1f,
        targetValue = 0.3f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 850, easing = LinearEasing),
            repeatMode = RepeatMode.Reverse
        ),
        label = "evwLiveDotAlpha"
    )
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
                .graphicsLayer { alpha = dotAlpha.value }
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

// ───────────────────────── Controls ─────────────────────────

/** Pill segmented control with animated sliding selection. */
@Composable
fun EvwSegmentedControl(
    options: List<String>,
    selectedIndex: Int,
    onSelect: (Int) -> Unit,
    modifier: Modifier = Modifier
) {
    if (options.isEmpty()) return
    BoxWithConstraints(
        modifier = modifier
            .clip(EvwPillShape)
            .background(EvwColors.Surface)
            .border(1.dp, EvwColors.Border, EvwPillShape)
            .padding(3.dp)
    ) {
        val segWidth = maxWidth / options.size
        val offsetState = animateDpAsState(
            targetValue = segWidth * selectedIndex.coerceIn(0, options.lastIndex),
            animationSpec = spring(dampingRatio = 0.8f, stiffness = 700f),
            label = "segOffset"
        )
        Box(
            modifier = Modifier
                .offset { IntOffset(offsetState.value.roundToPx(), 0) }
                .width(segWidth)
                .height(34.dp)
                .clip(EvwPillShape)
                .background(EvwSignatureGradient)
        )
        Row(modifier = Modifier.fillMaxWidth()) {
            options.forEachIndexed { idx, label ->
                val selected = idx == selectedIndex
                Box(
                    contentAlignment = Alignment.Center,
                    modifier = Modifier
                        .weight(1f)
                        .height(34.dp)
                        .clip(EvwPillShape)
                        .clickable(role = Role.Tab) { onSelect(idx) }
                ) {
                    Text(
                        text = label,
                        fontSize = 12.sp,
                        fontWeight = if (selected) FontWeight.ExtraBold else FontWeight.SemiBold,
                        fontStyle = if (selected) FontStyle.Italic else FontStyle.Normal,
                        color = if (selected) Color.White else EvwColors.Muted,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        modifier = Modifier.padding(horizontal = 6.dp)
                    )
                }
            }
        }
    }
}

@Composable
fun evwSwitchColors(): SwitchColors = SwitchDefaults.colors(
    checkedThumbColor = Color.White,
    checkedTrackColor = EvwColors.Success,
    uncheckedThumbColor = EvwColors.Muted,
    uncheckedTrackColor = EvwColors.SurfaceAlt,
    uncheckedBorderColor = EvwColors.BorderStrong
)

@Composable
fun EvwPrimaryButton(
    text: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    icon: ImageVector? = null,
    container: Color = EvwColors.West,
    contentPadding: PaddingValues = PaddingValues(horizontal = 18.dp, vertical = 11.dp)
) {
    Button(
        onClick = onClick,
        shape = EvwButtonShape,
        colors = ButtonDefaults.buttonColors(containerColor = container, contentColor = Color.White),
        contentPadding = contentPadding,
        modifier = modifier
    ) {
        if (icon != null) {
            Icon(icon, contentDescription = null, modifier = Modifier.size(18.dp))
            Spacer(Modifier.width(6.dp))
        }
        Text(text, fontWeight = FontWeight.ExtraBold, fontSize = 13.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

/** Translucent « glass » button used over imagery. */
@Composable
fun EvwGlassButton(
    text: String,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
    icon: ImageVector? = null
) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.Center,
        modifier = modifier
            .clip(EvwButtonShape)
            .background(Color.White.copy(alpha = 0.12f))
            .border(1.dp, Color.White.copy(alpha = 0.22f), EvwButtonShape)
            .evwPressClickable(onClick = onClick)
            .padding(horizontal = 16.dp, vertical = 11.dp)
    ) {
        if (icon != null) {
            Icon(icon, contentDescription = null, tint = Color.White, modifier = Modifier.size(18.dp))
            Spacer(Modifier.width(6.dp))
        }
        Text(text, color = Color.White, fontWeight = FontWeight.Bold, fontSize = 13.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
    }
}

@Composable
fun EvwSearchBar(
    query: String,
    onQueryChange: (String) -> Unit,
    placeholder: String,
    modifier: Modifier = Modifier
) {
    OutlinedTextField(
        value = query,
        onValueChange = onQueryChange,
        placeholder = {
            Text(
                text = placeholder,
                fontSize = 13.sp,
                color = EvwColors.Muted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        },
        leadingIcon = {
            Icon(
                imageVector = Icons.Rounded.Search,
                contentDescription = null,
                tint = EvwColors.Muted,
                modifier = Modifier.size(20.dp)
            )
        },
        trailingIcon = {
            if (query.isNotEmpty()) {
                IconButton(onClick = { onQueryChange("") }) {
                    Icon(
                        imageVector = Icons.Rounded.Close,
                        contentDescription = "Effacer la recherche",
                        tint = EvwColors.Muted,
                        modifier = Modifier.size(18.dp)
                    )
                }
            }
        },
        singleLine = true,
        textStyle = MaterialTheme.typography.bodyLarge.copy(color = EvwColors.Text),
        shape = EvwCardShape,
        colors = OutlinedTextFieldDefaults.colors(
            focusedContainerColor = EvwColors.SurfaceAlt,
            unfocusedContainerColor = EvwColors.Surface,
            focusedBorderColor = EvwColors.East,
            unfocusedBorderColor = EvwColors.Border,
            cursorColor = EvwColors.EastBright,
            focusedTextColor = EvwColors.Text,
            unfocusedTextColor = EvwColors.Text
        ),
        modifier = modifier.fillMaxWidth()
    )
}

@Composable
fun EvwStateCard(
    icon: ImageVector,
    title: String,
    message: String,
    modifier: Modifier = Modifier,
    actionLabel: String? = null,
    onAction: (() -> Unit)? = null,
    isError: Boolean = false
) {
    val iconTint = if (isError) EvwColors.WestBright else EvwColors.EastBright
    val iconBg = if (isError) EvwColors.West.copy(alpha = 0.16f) else EvwColors.East.copy(alpha = 0.14f)

    Box(
        modifier = modifier.fillMaxSize(),
        contentAlignment = Alignment.Center
    ) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp)
                .clip(EvwHeroShape)
                .background(if (isError) EvwColors.ErrorBg else EvwColors.Surface)
                .border(1.dp, if (isError) EvwColors.West.copy(alpha = 0.45f) else EvwColors.Border, EvwHeroShape)
                .padding(horizontal = 24.dp, vertical = 28.dp),
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier
                    .size(54.dp)
                    .clip(CircleShape)
                    .background(iconBg)
            ) {
                Icon(icon, contentDescription = null, tint = iconTint, modifier = Modifier.size(26.dp))
            }
            Spacer(Modifier.height(14.dp))
            Text(
                text = title.uppercase(),
                style = EvwSectionTitleStyle,
                textAlign = TextAlign.Center
            )
            Spacer(Modifier.height(6.dp))
            Text(
                text = message,
                style = MaterialTheme.typography.bodySmall,
                color = EvwColors.Muted,
                textAlign = TextAlign.Center
            )
            if (actionLabel != null && onAction != null) {
                Spacer(Modifier.height(16.dp))
                EvwPrimaryButton(text = actionLabel, onClick = onAction)
            }
        }
    }
}

@Composable
fun EvwSkeletonBox(
    modifier: Modifier = Modifier,
    shape: Shape = EvwMediaShape
) {
    val transition = rememberInfiniteTransition(label = "evwShimmer")
    val translateState = transition.animateFloat(
        initialValue = -320f,
        targetValue = 960f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 1150, easing = LinearEasing),
            repeatMode = RepeatMode.Restart
        ),
        label = "evwShimmerOffset"
    )
    Box(
        modifier = modifier
            .clip(shape)
            .drawBehind {
                val x = translateState.value
                drawRect(
                    brush = Brush.linearGradient(
                        colors = ShimmerColors,
                        start = Offset(x, 0f),
                        end = Offset(x + 320f, 180f)
                    )
                )
            }
    )
}

@Composable
fun AthleteAvatar(
    name: String,
    photoUrl: String?,
    repo: EvwRepository,
    modifier: Modifier = Modifier,
    size: Dp = 44.dp,
    ringColor: Color = EvwColors.Border,
    ringWidth: Dp = 1.dp,
    initialsColor: Color = EvwColors.Muted
) {
    val fontSize = when {
        size >= 48.dp -> 14.sp
        size >= 40.dp -> 12.sp
        else -> 11.sp
    }
    Box(
        contentAlignment = Alignment.Center,
        modifier = modifier
            .size(size)
            .clip(CircleShape)
            .background(EvwColors.AvatarBg)
            .border(ringWidth, ringColor, CircleShape)
            .padding(ringWidth)
            .clip(CircleShape)
    ) {
        Text(
            text = athleteInitials(name),
            fontSize = fontSize,
            fontWeight = FontWeight.Black,
            fontStyle = FontStyle.Italic,
            color = initialsColor
        )
        if (!photoUrl.isNullOrEmpty()) {
            EvwAsyncImage(
                url = photoUrl,
                contentDescription = name,
                repo = repo,
                contentScale = ContentScale.Crop,
                alignment = BiasAlignment(0f, -0.35f),
                maxDim = 256,
                showPlaceholder = false,
                modifier = Modifier.fillMaxSize()
            )
        }
    }
}

@Composable
fun EvwThinProgressBar(modifier: Modifier = Modifier) {
    LinearProgressIndicator(
        color = EvwColors.West,
        trackColor = EvwColors.East.copy(alpha = 0.25f),
        modifier = modifier
            .fillMaxWidth()
            .height(2.dp)
            .clip(EvwPillShape)
    )
}

/** Flush progress bar at the bottom of a thumbnail (East→West signature gradient). */
@Composable
fun EvwFlushProgressBar(progress: Float, modifier: Modifier = Modifier) {
    val clamped = progress.coerceIn(0f, 1f)
    Box(
        modifier = modifier
            .fillMaxWidth()
            .height(3.dp)
            .background(Color.White.copy(alpha = 0.22f))
    ) {
        Box(
            modifier = Modifier
                .fillMaxWidth(clamped)
                .fillMaxHeight()
                .background(EvwSignatureGradient)
        )
    }
}

@Composable
fun <T> EvwDropdownSelector(
    selectedLabel: String,
    items: List<T>,
    isSelected: (T) -> Boolean,
    itemLabel: (T) -> String,
    onSelect: (T) -> Unit,
    contentDescription: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = items.isNotEmpty(),
    isMutedLabel: Boolean = false
) {
    var expanded by remember { mutableStateOf(false) }
    val chevronRotation = animateFloatAsState(
        targetValue = if (expanded) 180f else 0f,
        animationSpec = tween(durationMillis = 180),
        label = "dropdownChevron"
    )

    Box(modifier = modifier) {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            modifier = Modifier
                .fillMaxWidth()
                .clip(EvwCardShape)
                .background(EvwColors.Surface)
                .border(1.dp, if (expanded) EvwColors.East else EvwColors.Border, EvwCardShape)
                .clickable(enabled = enabled) { expanded = true }
                .padding(horizontal = 14.dp, vertical = 12.dp)
        ) {
            Text(
                text = selectedLabel,
                color = if (isMutedLabel) EvwColors.TextSecondary else EvwColors.Text,
                fontSize = 13.sp,
                fontWeight = if (isMutedLabel) FontWeight.Medium else FontWeight.Bold,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.weight(1f)
            )
            Spacer(Modifier.width(8.dp))
            Icon(
                imageVector = Icons.Rounded.KeyboardArrowDown,
                contentDescription = contentDescription,
                tint = if (enabled) EvwColors.Muted else EvwColors.MutedDim,
                modifier = Modifier
                    .size(20.dp)
                    .graphicsLayer { rotationZ = chevronRotation.value }
            )
        }
        DropdownMenu(
            expanded = expanded,
            onDismissRequest = { expanded = false },
            containerColor = EvwColors.SurfaceHi,
            shape = EvwCardShape,
            modifier = Modifier.heightIn(max = 360.dp)
        ) {
            items.forEach { item ->
                val selected = isSelected(item)
                DropdownMenuItem(
                    text = {
                        Text(
                            text = itemLabel(item),
                            color = if (selected) EvwColors.EastBright else EvwColors.Text,
                            fontWeight = if (selected) FontWeight.Bold else FontWeight.Normal,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis
                        )
                    },
                    trailingIcon = if (selected) {
                        {
                            Icon(
                                imageVector = Icons.Rounded.Check,
                                contentDescription = null,
                                tint = EvwColors.EastBright,
                                modifier = Modifier.size(18.dp)
                            )
                        }
                    } else null,
                    onClick = {
                        expanded = false
                        onSelect(item)
                    }
                )
            }
        }
    }
}

@Composable
fun EvwDivider(modifier: Modifier = Modifier) {
    HorizontalDivider(modifier = modifier, thickness = 1.dp, color = EvwColors.Border)
}

// ───────────────────────── Match tiers (Main card / Extended / Prelims) ─────────────────────────

fun tierContainerColor(tier: MatchTier): Color = when (tier) {
    MatchTier.MAIN -> EvwColors.West
    MatchTier.EXTENDED -> EvwColors.Gold
    MatchTier.PRELIM -> EvwColors.East
    MatchTier.OTHER -> EvwColors.SurfaceHi
}

fun tierContentColor(tier: MatchTier): Color = when (tier) {
    MatchTier.EXTENDED -> EvwColors.OnGold
    MatchTier.OTHER -> EvwColors.TextSecondary
    else -> Color.White
}

/** Accent used for text / borders on dark backgrounds. */
fun tierAccentColor(tier: MatchTier): Color = when (tier) {
    MatchTier.MAIN -> EvwColors.WestBright
    MatchTier.EXTENDED -> EvwColors.GoldSoft
    MatchTier.PRELIM -> EvwColors.EastBright
    MatchTier.OTHER -> EvwColors.TextSecondary
}

@Composable
fun EvwTierBadge(tier: MatchTier, modifier: Modifier = Modifier) {
    EvwBadge(
        text = tier.badgeFr,
        container = tierContainerColor(tier),
        content = tierContentColor(tier),
        modifier = modifier
    )
}

fun matchupCountLabel(n: Int): String = if (n == 1) "1 combat" else "$n combats"

/** Section header for a tier group: gradient bar + CAPS italic title + badge + count + access line. */
@Composable
fun EvwTierSectionHeader(
    tier: MatchTier,
    count: Int,
    modifier: Modifier = Modifier
) {
    val headerBrush = remember(tier) {
        Brush.horizontalGradient(
            listOf(tierContainerColor(tier).copy(alpha = 0.16f), EvwColors.Surface)
        )
    }
    Column(
        modifier = modifier
            .fillMaxWidth()
            .clip(EvwCardShape)
            .background(headerBrush)
            .border(1.dp, tierAccentColor(tier).copy(alpha = 0.35f), EvwCardShape)
            .padding(horizontal = 12.dp, vertical = 10.dp)
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(
                modifier = Modifier
                    .width(4.dp)
                    .height(18.dp)
                    .clip(RoundedCornerShape(2.dp))
                    .background(EvwVerticalSignatureGradient)
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = tier.labelFr.uppercase(),
                style = EvwSectionTitleStyle,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.weight(1f)
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = matchupCountLabel(count),
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.TextSecondary,
                maxLines = 1
            )
        }
        Spacer(Modifier.height(6.dp))
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            modifier = Modifier.padding(start = 12.dp)
        ) {
            EvwTierBadge(tier)
            if (tier.accessFr.isNotEmpty()) {
                Text(
                    text = tier.accessFr,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = tierAccentColor(tier),
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis
                )
            }
        }
    }
}
