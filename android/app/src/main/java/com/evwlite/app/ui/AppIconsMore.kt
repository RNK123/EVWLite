package com.evwlite.app.ui

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathFillType
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.unit.dp

private var _forward10: ImageVector? = null
internal val AppIcons.Forward10: ImageVector
        get() {
            _forward10?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Forward10",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(18.92f, 13f)
                    curveToRelative(-0.5f, 0f, -0.91f, 0.37f, -0.98f, 0.86f)
                    curveToRelative(-0.48f, 3.37f, -3.77f, 5.84f, -7.42f, 4.96f)
                    curveToRelative(-2.25f, -0.54f, -3.91f, -2.27f, -4.39f, -4.53f)
                    curveTo(5.32f, 10.42f, 8.27f, 7f, 12f, 7f)
                    verticalLineToRelative(2.79f)
                    curveToRelative(0f, 0.45f, 0.54f, 0.67f, 0.85f, 0.35f)
                    lineToRelative(3.79f, -3.79f)
                    curveToRelative(0.2f, -0.2f, 0.2f, -0.51f, 0f, -0.71f)
                    lineToRelative(-3.79f, -3.79f)
                    curveToRelative(-0.31f, -0.31f, -0.85f, -0.09f, -0.85f, 0.36f)
                    lineTo(12f, 5f)
                    curveToRelative(-4.94f, 0f, -8.84f, 4.48f, -7.84f, 9.6f)
                    curveToRelative(0.6f, 3.11f, 2.9f, 5.5f, 5.99f, 6.19f)
                    curveToRelative(4.83f, 1.08f, 9.15f, -2.2f, 9.77f, -6.67f)
                    curveToRelative(0.09f, -0.59f, -0.4f, -1.12f, -1f, -1.12f)
                    close()
                    moveTo(10.9f, 16f)
                    verticalLineToRelative(-4.27f)
                    horizontalLineToRelative(-0.09f)
                    lineToRelative(-1.77f, 0.63f)
                    verticalLineToRelative(0.69f)
                    lineToRelative(1.01f, -0.31f)
                    lineTo(10.05f, 16f)
                    close()
                    moveTo(14.32f, 11.78f)
                    curveToRelative(-0.18f, -0.07f, -0.37f, -0.1f, -0.59f, -0.1f)
                    reflectiveCurveToRelative(-0.41f, 0.03f, -0.59f, 0.1f)
                    reflectiveCurveToRelative(-0.33f, 0.18f, -0.45f, 0.33f)
                    reflectiveCurveToRelative(-0.23f, 0.34f, -0.29f, 0.57f)
                    reflectiveCurveToRelative(-0.1f, 0.5f, -0.1f, 0.82f)
                    verticalLineToRelative(0.74f)
                    curveToRelative(0f, 0.32f, 0.04f, 0.6f, 0.11f, 0.82f)
                    reflectiveCurveToRelative(0.17f, 0.42f, 0.3f, 0.57f)
                    reflectiveCurveToRelative(0.28f, 0.26f, 0.46f, 0.33f)
                    reflectiveCurveToRelative(0.37f, 0.1f, 0.59f, 0.1f)
                    reflectiveCurveToRelative(0.41f, -0.03f, 0.59f, -0.1f)
                    reflectiveCurveToRelative(0.33f, -0.18f, 0.45f, -0.33f)
                    reflectiveCurveToRelative(0.22f, -0.34f, 0.29f, -0.57f)
                    reflectiveCurveToRelative(0.1f, -0.5f, 0.1f, -0.82f)
                    verticalLineToRelative(-0.74f)
                    curveToRelative(0f, -0.32f, -0.04f, -0.6f, -0.11f, -0.82f)
                    reflectiveCurveToRelative(-0.17f, -0.42f, -0.3f, -0.57f)
                    reflectiveCurveToRelative(-0.29f, -0.26f, -0.46f, -0.33f)
                    close()
                    moveTo(14.33f, 14.35f)
                    curveToRelative(0f, 0.19f, -0.01f, 0.35f, -0.04f, 0.48f)
                    reflectiveCurveToRelative(-0.06f, 0.24f, -0.11f, 0.32f)
                    reflectiveCurveToRelative(-0.11f, 0.14f, -0.19f, 0.17f)
                    reflectiveCurveToRelative(-0.16f, 0.05f, -0.25f, 0.05f)
                    reflectiveCurveToRelative(-0.18f, -0.02f, -0.25f, -0.05f)
                    reflectiveCurveToRelative(-0.14f, -0.09f, -0.19f, -0.17f)
                    reflectiveCurveToRelative(-0.09f, -0.19f, -0.12f, -0.32f)
                    reflectiveCurveToRelative(-0.04f, -0.29f, -0.04f, -0.48f)
                    verticalLineToRelative(-0.97f)
                    curveToRelative(0f, -0.19f, 0.01f, -0.35f, 0.04f, -0.48f)
                    reflectiveCurveToRelative(0.06f, -0.23f, 0.12f, -0.31f)
                    reflectiveCurveToRelative(0.11f, -0.14f, 0.19f, -0.17f)
                    reflectiveCurveToRelative(0.16f, -0.05f, 0.25f, -0.05f)
                    reflectiveCurveToRelative(0.18f, 0.02f, 0.25f, 0.05f)
                    reflectiveCurveToRelative(0.14f, 0.09f, 0.19f, 0.17f)
                    reflectiveCurveToRelative(0.09f, 0.18f, 0.12f, 0.31f)
                    reflectiveCurveToRelative(0.04f, 0.29f, 0.04f, 0.48f)
                    verticalLineToRelative(0.97f)
                    close()
                }
            }.build().also { _forward10 = it }
        }



private var _fullscreen: ImageVector? = null
internal val AppIcons.Fullscreen: ImageVector
        get() {
            _fullscreen?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Fullscreen",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(6f, 14f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(3f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    lineTo(7f, 17f)
                    verticalLineToRelative(-2f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    close()
                    moveTo(6f, 10f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    lineTo(7f, 7f)
                    horizontalLineToRelative(2f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    lineTo(6f, 5f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(3f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    close()
                    moveTo(17f, 17f)
                    horizontalLineToRelative(-2f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    reflectiveCurveToRelative(0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-3f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(2f)
                    close()
                    moveTo(14f, 6f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(2f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    reflectiveCurveToRelative(1f, -0.45f, 1f, -1f)
                    lineTo(19f, 6f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineToRelative(-3f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    close()
                }
            }.build().also { _fullscreen = it }
        }



private var _fullscreenExit: ImageVector? = null
internal val AppIcons.FullscreenExit: ImageVector
        get() {
            _fullscreenExit?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.FullscreenExit",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(6f, 16f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(2f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    reflectiveCurveToRelative(1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-3f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    lineTo(6f, 14f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    reflectiveCurveToRelative(0.45f, 1f, 1f, 1f)
                    close()
                    moveTo(8f, 8f)
                    lineTo(6f, 8f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    reflectiveCurveToRelative(0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    lineTo(10f, 6f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(2f)
                    close()
                    moveTo(15f, 19f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-2f)
                    horizontalLineToRelative(2f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    horizontalLineToRelative(-3f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(3f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    close()
                    moveTo(16f, 8f)
                    lineTo(16f, 6f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(3f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    horizontalLineToRelative(-2f)
                    close()
                }
            }.build().also { _fullscreenExit = it }
        }



private var _leaderboard: ImageVector? = null
internal val AppIcons.Leaderboard: ImageVector
        get() {
            _leaderboard?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Leaderboard",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(6.5f, 21f)
                    horizontalLineTo(3f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    verticalLineTo(10f)
                    curveToRelative(0f, -0.55f, 0.45f, -1f, 1f, -1f)
                    horizontalLineToRelative(3.5f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    verticalLineToRelative(10f)
                    curveTo(7.5f, 20.55f, 7.05f, 21f, 6.5f, 21f)
                    close()
                    moveTo(13.75f, 3f)
                    horizontalLineToRelative(-3.5f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(16f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3.5f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineTo(4f)
                    curveTo(14.75f, 3.45f, 14.3f, 3f, 13.75f, 3f)
                    close()
                    moveTo(21f, 11f)
                    horizontalLineToRelative(-3.5f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(8f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineTo(21f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-8f)
                    curveTo(22f, 11.45f, 21.55f, 11f, 21f, 11f)
                    close()
                }
            }.build().also { _leaderboard = it }
        }



private var _lockOpen: ImageVector? = null
internal val AppIcons.LockOpen: ImageVector
        get() {
            _lockOpen?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.LockOpen",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(12f, 13f)
                    curveToRelative(-1.1f, 0f, -2f, 0.9f, -2f, 2f)
                    reflectiveCurveToRelative(0.9f, 2f, 2f, 2f)
                    reflectiveCurveToRelative(2f, -0.9f, 2f, -2f)
                    reflectiveCurveToRelative(-0.9f, -2f, -2f, -2f)
                    close()
                    moveTo(18f, 8f)
                    horizontalLineToRelative(-1f)
                    lineTo(17f, 6f)
                    curveToRelative(0f, -2.76f, -2.24f, -5f, -5f, -5f)
                    curveToRelative(-2.28f, 0f, -4.27f, 1.54f, -4.84f, 3.75f)
                    curveToRelative(-0.14f, 0.54f, 0.18f, 1.08f, 0.72f, 1.22f)
                    curveToRelative(0.53f, 0.14f, 1.08f, -0.18f, 1.22f, -0.72f)
                    curveTo(9.44f, 3.93f, 10.63f, 3f, 12f, 3f)
                    curveToRelative(1.65f, 0f, 3f, 1.35f, 3f, 3f)
                    verticalLineToRelative(2f)
                    lineTo(6f, 8f)
                    curveToRelative(-1.1f, 0f, -2f, 0.9f, -2f, 2f)
                    verticalLineToRelative(10f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(12f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(20f, 10f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    close()
                    moveTo(18f, 19f)
                    curveToRelative(0f, 0.55f, -0.45f, 1f, -1f, 1f)
                    lineTo(7f, 20f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    verticalLineToRelative(-8f)
                    curveToRelative(0f, -0.55f, 0.45f, -1f, 1f, -1f)
                    horizontalLineToRelative(10f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    verticalLineToRelative(8f)
                    close()
                }
            }.build().also { _lockOpen = it }
        }



private var _pause: ImageVector? = null
internal val AppIcons.Pause: ImageVector
        get() {
            _pause?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Pause",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(8f, 19f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(10f, 7f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    reflectiveCurveToRelative(-2f, 0.9f, -2f, 2f)
                    verticalLineToRelative(10f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    close()
                    moveTo(14f, 7f)
                    verticalLineToRelative(10f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    reflectiveCurveToRelative(2f, -0.9f, 2f, -2f)
                    lineTo(18f, 7f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    reflectiveCurveToRelative(-2f, 0.9f, -2f, 2f)
                    close()
                }
            }.build().also { _pause = it }
        }



private var _replay10: ImageVector? = null
internal val AppIcons.Replay10: ImageVector
        get() {
            _replay10?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Replay10",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(11.99f, 5f)
                    lineTo(11.99f, 2.21f)
                    curveToRelative(0f, -0.45f, -0.54f, -0.67f, -0.85f, -0.35f)
                    lineTo(7.35f, 5.65f)
                    curveToRelative(-0.2f, 0.2f, -0.2f, 0.51f, 0f, 0.71f)
                    lineToRelative(3.79f, 3.79f)
                    curveToRelative(0.31f, 0.31f, 0.85f, 0.09f, 0.85f, -0.35f)
                    lineTo(11.99f, 7f)
                    curveToRelative(3.73f, 0f, 6.68f, 3.42f, 5.86f, 7.29f)
                    curveToRelative(-0.47f, 2.27f, -2.31f, 4.1f, -4.57f, 4.57f)
                    curveToRelative(-3.57f, 0.75f, -6.75f, -1.7f, -7.23f, -5.01f)
                    curveToRelative(-0.06f, -0.48f, -0.48f, -0.85f, -0.98f, -0.85f)
                    curveToRelative(-0.6f, 0f, -1.08f, 0.53f, -1f, 1.13f)
                    curveToRelative(0.62f, 4.39f, 4.8f, 7.64f, 9.53f, 6.72f)
                    curveToRelative(3.12f, -0.61f, 5.63f, -3.12f, 6.24f, -6.24f)
                    curveToRelative(0.99f, -5.13f, -2.9f, -9.61f, -7.85f, -9.61f)
                    close()
                    moveTo(10.89f, 16f)
                    horizontalLineToRelative(-0.85f)
                    verticalLineToRelative(-3.26f)
                    lineToRelative(-1.01f, 0.31f)
                    verticalLineToRelative(-0.69f)
                    lineToRelative(1.77f, -0.63f)
                    horizontalLineToRelative(0.09f)
                    lineTo(10.89f, 16f)
                    close()
                    moveTo(15.17f, 14.24f)
                    curveToRelative(0f, 0.32f, -0.03f, 0.6f, -0.1f, 0.82f)
                    reflectiveCurveToRelative(-0.17f, 0.42f, -0.29f, 0.57f)
                    reflectiveCurveToRelative(-0.28f, 0.26f, -0.45f, 0.33f)
                    reflectiveCurveToRelative(-0.37f, 0.1f, -0.59f, 0.1f)
                    reflectiveCurveToRelative(-0.41f, -0.03f, -0.59f, -0.1f)
                    reflectiveCurveToRelative(-0.33f, -0.18f, -0.46f, -0.33f)
                    reflectiveCurveToRelative(-0.23f, -0.34f, -0.3f, -0.57f)
                    reflectiveCurveToRelative(-0.11f, -0.5f, -0.11f, -0.82f)
                    verticalLineToRelative(-0.74f)
                    curveToRelative(0f, -0.32f, 0.03f, -0.6f, 0.1f, -0.82f)
                    reflectiveCurveToRelative(0.17f, -0.42f, 0.29f, -0.57f)
                    reflectiveCurveToRelative(0.28f, -0.26f, 0.45f, -0.33f)
                    reflectiveCurveToRelative(0.37f, -0.1f, 0.59f, -0.1f)
                    reflectiveCurveToRelative(0.41f, 0.03f, 0.59f, 0.1f)
                    reflectiveCurveToRelative(0.33f, 0.18f, 0.46f, 0.33f)
                    reflectiveCurveToRelative(0.23f, 0.34f, 0.3f, 0.57f)
                    reflectiveCurveToRelative(0.11f, 0.5f, 0.11f, 0.82f)
                    verticalLineToRelative(0.74f)
                    close()
                    moveTo(14.32f, 13.38f)
                    curveToRelative(0f, -0.19f, -0.01f, -0.35f, -0.04f, -0.48f)
                    reflectiveCurveToRelative(-0.07f, -0.23f, -0.12f, -0.31f)
                    reflectiveCurveToRelative(-0.11f, -0.14f, -0.19f, -0.17f)
                    reflectiveCurveToRelative(-0.16f, -0.05f, -0.25f, -0.05f)
                    reflectiveCurveToRelative(-0.18f, 0.02f, -0.25f, 0.05f)
                    reflectiveCurveToRelative(-0.14f, 0.09f, -0.19f, 0.17f)
                    reflectiveCurveToRelative(-0.09f, 0.18f, -0.12f, 0.31f)
                    reflectiveCurveToRelative(-0.04f, 0.29f, -0.04f, 0.48f)
                    verticalLineToRelative(0.97f)
                    curveToRelative(0f, 0.19f, 0.01f, 0.35f, 0.04f, 0.48f)
                    reflectiveCurveToRelative(0.07f, 0.24f, 0.12f, 0.32f)
                    reflectiveCurveToRelative(0.11f, 0.14f, 0.19f, 0.17f)
                    reflectiveCurveToRelative(0.16f, 0.05f, 0.25f, 0.05f)
                    reflectiveCurveToRelative(0.18f, -0.02f, 0.25f, -0.05f)
                    reflectiveCurveToRelative(0.14f, -0.09f, 0.19f, -0.17f)
                    reflectiveCurveToRelative(0.09f, -0.19f, 0.11f, -0.32f)
                    reflectiveCurveToRelative(0.04f, -0.29f, 0.04f, -0.48f)
                    verticalLineToRelative(-0.97f)
                    close()
                }
            }.build().also { _replay10 = it }
        }


