package com.evwlite.app.ui

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

/**
 * « Sportif dynamique » design tokens — East (blue) vs West (red).
 */
object EvwColors {
    // Backgrounds & surfaces
    val Bg = Color(0xFF06080C)
    val BgBar = Color(0xFF0A0D13)
    val Surface = Color(0xFF10141C)
    val SurfaceAlt = Color(0xFF161B25)
    val SurfaceHi = Color(0xFF1E2532)
    val Border = Color(0xFF232A37)
    val BorderStrong = Color(0xFF333D4F)

    // West — red (primary CTA, live, accent)
    val West = Color(0xFFE8112D)
    val WestBright = Color(0xFFFF3B4E)
    val WestDark = Color(0xFFB00D22)
    val WestContainer = Color(0xFF2A0A11)

    // East — blue (secondary accent, selection, links)
    val East = Color(0xFF1E6BFF)
    val EastBright = Color(0xFF4C8DFF)
    val EastContainer = Color(0xFF0B1A38)

    // Gold — champion / winner / upcoming
    val Gold = Color(0xFFFFB81C)
    val GoldSoft = Color(0xFFFFD15C)
    val OnGold = Color(0xFF1A1200)
    val GoldBgStart = Color(0xFF2A1F07)
    val GoldBgEnd = Color(0xFF12151D)
    val Silver = Color(0xFFD3DAE6)
    val Bronze = Color(0xFFE08A3C)

    // Success — connected / ▲
    val Success = Color(0xFF22C55E)
    val SuccessBright = Color(0xFF4ADE80)
    val SuccessContainer = Color(0xFF0D2618)

    // Text
    val Text = Color(0xFFF5F7FA)
    val TextSecondary = Color(0xFFC3CAD6)
    val Muted = Color(0xFF8A94A6)
    val MutedDim = Color(0xFF5C6678)
    val ErrorBg = Color(0xFF240C12)
    val AvatarBg = Color(0xFF131824)

    // Broadcast-sports dark surface tokens
    val SurfaceElevated = Color(0xFF1A212E)
    val BorderSpecular = Color(0x1FFFFFFF)
    val WestGlow = Color(0x38E8112D)
    val EastGlow = Color(0x381E6BFF)
}

/** Signature East → West gradient (left → right). */
val EvwSignatureGradient: Brush = Brush.horizontalGradient(listOf(EvwColors.East, EvwColors.West))

/** Subtle East → West hairline gradient for bars and dividers. */
val EvwSubtleSignatureGradient: Brush = Brush.horizontalGradient(
    listOf(EvwColors.East.copy(alpha = 0.55f), EvwColors.West.copy(alpha = 0.55f))
)

/** Signature East → West vertical accent bar gradient (top → bottom). */
val EvwVerticalSignatureGradient: Brush = Brush.verticalGradient(listOf(EvwColors.East, EvwColors.West))

/** Gold gradient used by the champion banner. */
val EvwGoldGradient: Brush = Brush.horizontalGradient(listOf(EvwColors.GoldBgStart, EvwColors.GoldBgEnd))

/** Specular highlight hairline for broadcast-sports cards (top → bottom). */
val EvwSpecularBorderGradient: Brush = Brush.verticalGradient(listOf(Color(0x28FFFFFF), Color(0x0AFFFFFF)))

/** East ⇄ West ambient glow for hero backdrops (left → right). */
val EvwBroadcastGlowGradient: Brush = Brush.horizontalGradient(listOf(EvwColors.EastGlow, Color.Transparent, EvwColors.WestGlow))

/** Section titles: CAPITALS, italic, 900, letter-spacing 0.8. */
val EvwSectionTitleStyle = TextStyle(
    fontSize = 15.sp,
    lineHeight = 19.sp,
    fontWeight = FontWeight.Black,
    fontStyle = FontStyle.Italic,
    letterSpacing = 0.8.sp,
    color = EvwColors.Text
)

/** Badges: CAPITALS, italic, 800-900, 10-11 sp, letter-spacing 0.6. */
val EvwBadgeTextStyle = TextStyle(
    fontSize = 10.sp,
    lineHeight = 13.sp,
    fontWeight = FontWeight.Black,
    fontStyle = FontStyle.Italic,
    letterSpacing = 0.6.sp
)

/** Page / hero titles: 900, slight negative tracking. */
val EvwHeroTitleStyle = TextStyle(
    fontSize = 26.sp,
    lineHeight = 30.sp,
    fontWeight = FontWeight.Black,
    letterSpacing = (-0.4).sp,
    color = Color.White
)

private val EvwScheme = darkColorScheme(
    primary = EvwColors.West,
    onPrimary = Color.White,
    primaryContainer = EvwColors.WestContainer,
    onPrimaryContainer = Color(0xFFFFD9DE),
    inversePrimary = EvwColors.WestDark,
    secondary = EvwColors.East,
    onSecondary = Color.White,
    secondaryContainer = EvwColors.EastContainer,
    onSecondaryContainer = Color(0xFFD6E3FF),
    tertiary = EvwColors.Gold,
    onTertiary = Color(0xFF1C1302),
    tertiaryContainer = EvwColors.GoldBgStart,
    onTertiaryContainer = EvwColors.GoldSoft,
    background = EvwColors.Bg,
    onBackground = EvwColors.Text,
    surface = EvwColors.Surface,
    onSurface = EvwColors.Text,
    surfaceVariant = EvwColors.SurfaceAlt,
    onSurfaceVariant = EvwColors.Muted,
    surfaceTint = Color.Transparent,
    inverseSurface = EvwColors.Text,
    inverseOnSurface = EvwColors.Bg,
    error = EvwColors.WestBright,
    onError = Color.White,
    errorContainer = EvwColors.ErrorBg,
    onErrorContainer = Color(0xFFFECDD3),
    outline = EvwColors.BorderStrong,
    outlineVariant = EvwColors.Border,
    scrim = Color(0xCC000000),
    surfaceBright = EvwColors.SurfaceHi,
    surfaceDim = EvwColors.Bg,
    surfaceContainerLowest = EvwColors.Bg,
    surfaceContainerLow = EvwColors.BgBar,
    surfaceContainer = EvwColors.Surface,
    surfaceContainerHigh = EvwColors.SurfaceAlt,
    surfaceContainerHighest = EvwColors.SurfaceHi
)

private val EvwTypography = Typography(
    displaySmall = TextStyle(
        fontSize = 28.sp,
        lineHeight = 34.sp,
        fontWeight = FontWeight.Black,
        letterSpacing = (-0.5).sp,
        color = EvwColors.Text
    ),
    headlineMedium = TextStyle(
        fontSize = 24.sp,
        lineHeight = 29.sp,
        fontWeight = FontWeight.Black,
        letterSpacing = (-0.4).sp,
        color = EvwColors.Text
    ),
    headlineSmall = TextStyle(
        fontSize = 20.sp,
        lineHeight = 25.sp,
        fontWeight = FontWeight.ExtraBold,
        letterSpacing = (-0.2).sp,
        color = EvwColors.Text
    ),
    titleLarge = TextStyle(
        fontSize = 18.sp,
        lineHeight = 23.sp,
        fontWeight = FontWeight.ExtraBold,
        color = EvwColors.Text
    ),
    titleMedium = TextStyle(
        fontSize = 15.sp,
        lineHeight = 20.sp,
        fontWeight = FontWeight.Bold,
        color = EvwColors.Text
    ),
    titleSmall = TextStyle(
        fontSize = 13.sp,
        lineHeight = 18.sp,
        fontWeight = FontWeight.SemiBold,
        color = EvwColors.Text
    ),
    bodyLarge = TextStyle(
        fontSize = 14.sp,
        lineHeight = 20.sp,
        fontWeight = FontWeight.Normal,
        color = EvwColors.Text
    ),
    bodyMedium = TextStyle(
        fontSize = 13.sp,
        lineHeight = 19.sp,
        fontWeight = FontWeight.Normal,
        color = EvwColors.TextSecondary
    ),
    bodySmall = TextStyle(
        fontSize = 12.sp,
        lineHeight = 16.sp,
        fontWeight = FontWeight.Normal,
        color = EvwColors.Muted
    ),
    labelLarge = TextStyle(
        fontSize = 13.sp,
        lineHeight = 18.sp,
        fontWeight = FontWeight.Bold,
        color = EvwColors.Text
    ),
    labelMedium = TextStyle(
        fontSize = 11.sp,
        lineHeight = 15.sp,
        fontWeight = FontWeight.SemiBold,
        color = EvwColors.Muted
    ),
    labelSmall = TextStyle(
        fontSize = 10.sp,
        lineHeight = 13.sp,
        fontWeight = FontWeight.Bold,
        letterSpacing = 0.5.sp,
        color = EvwColors.Muted
    )
)

private val EvwShapes = Shapes(
    extraSmall = RoundedCornerShape(4.dp),
    small = RoundedCornerShape(10.dp),
    medium = RoundedCornerShape(12.dp),
    large = RoundedCornerShape(16.dp),
    extraLarge = RoundedCornerShape(22.dp)
)

@Composable
fun EvwTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = EvwScheme,
        typography = EvwTypography,
        shapes = EvwShapes,
        content = content
    )
}
