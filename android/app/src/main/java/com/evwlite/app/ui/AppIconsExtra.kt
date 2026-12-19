package com.evwlite.app.ui

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathFillType
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.unit.dp

private var _schedule: ImageVector? = null
internal val AppIcons.Schedule: ImageVector
        get() {
            _schedule?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Schedule",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(11.99f, 2f)
                    curveTo(6.47f, 2f, 2f, 6.48f, 2f, 12f)
                    reflectiveCurveToRelative(4.47f, 10f, 9.99f, 10f)
                    curveTo(17.52f, 22f, 22f, 17.52f, 22f, 12f)
                    reflectiveCurveTo(17.52f, 2f, 11.99f, 2f)
                    close()
                    moveTo(12f, 20f)
                    curveToRelative(-4.42f, 0f, -8f, -3.58f, -8f, -8f)
                    reflectiveCurveToRelative(3.58f, -8f, 8f, -8f)
                    reflectiveCurveToRelative(8f, 3.58f, 8f, 8f)
                    reflectiveCurveToRelative(-3.58f, 8f, -8f, 8f)
                    close()
                    moveTo(11.78f, 7f)
                    horizontalLineToRelative(-0.06f)
                    curveToRelative(-0.4f, 0f, -0.72f, 0.32f, -0.72f, 0.72f)
                    verticalLineToRelative(4.72f)
                    curveToRelative(0f, 0.35f, 0.18f, 0.68f, 0.49f, 0.86f)
                    lineToRelative(4.15f, 2.49f)
                    curveToRelative(0.34f, 0.2f, 0.78f, 0.1f, 0.98f, -0.24f)
                    curveToRelative(0.21f, -0.34f, 0.1f, -0.79f, -0.25f, -0.99f)
                    lineToRelative(-3.87f, -2.3f)
                    lineTo(12.5f, 7.72f)
                    curveToRelative(0f, -0.4f, -0.32f, -0.72f, -0.72f, -0.72f)
                    close()
                }
            }.build().also { _schedule = it }
        }



private var _searchOff: ImageVector? = null
internal val AppIcons.SearchOff: ImageVector
        get() {
            _searchOff?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.SearchOff",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(15.5f, 14f)
                    horizontalLineToRelative(-0.79f)
                    lineToRelative(-0.28f, -0.27f)
                    curveToRelative(1.2f, -1.4f, 1.82f, -3.31f, 1.48f, -5.34f)
                    curveToRelative(-0.47f, -2.78f, -2.79f, -4.99f, -5.58f, -5.34f)
                    curveTo(6.54f, 2.58f, 3.3f, 5.38f, 3.03f, 9f)
                    horizontalLineToRelative(2.02f)
                    curveToRelative(0.24f, -2.12f, 1.92f, -3.8f, 4.06f, -3.98f)
                    curveTo(11.65f, 4.8f, 14f, 6.95f, 14f, 9.5f)
                    curveToRelative(0f, 2.49f, -2.01f, 4.5f, -4.5f, 4.5f)
                    curveToRelative(-0.17f, 0f, -0.33f, -0.03f, -0.5f, -0.05f)
                    lineToRelative(0f, 2.02f)
                    curveToRelative(0f, 0f, 0f, 0f, 0.01f, 0.01f)
                    curveToRelative(1.8f, 0.13f, 3.47f, -0.47f, 4.72f, -1.55f)
                    lineTo(14f, 14.71f)
                    verticalLineToRelative(0.79f)
                    lineToRelative(4.25f, 4.25f)
                    curveToRelative(0.41f, 0.41f, 1.08f, 0.41f, 1.49f, 0f)
                    lineToRelative(0f, 0f)
                    curveToRelative(0.41f, -0.41f, 0.41f, -1.08f, 0f, -1.49f)
                    lineTo(15.5f, 14f)
                    close()
                }
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(6.12f, 11.17f)
                    lineTo(4f, 13.29f)
                    lineToRelative(-2.12f, -2.12f)
                    curveToRelative(-0.2f, -0.2f, -0.51f, -0.2f, -0.71f, 0f)
                    lineToRelative(0f, 0f)
                    curveToRelative(-0.2f, 0.2f, -0.2f, 0.51f, 0f, 0.71f)
                    lineTo(3.29f, 14f)
                    lineToRelative(-2.12f, 2.12f)
                    curveToRelative(-0.2f, 0.2f, -0.2f, 0.51f, 0f, 0.71f)
                    lineToRelative(0f, 0f)
                    curveToRelative(0.2f, 0.2f, 0.51f, 0.2f, 0.71f, 0f)
                    lineTo(4f, 14.71f)
                    lineToRelative(2.12f, 2.12f)
                    curveToRelative(0.2f, 0.2f, 0.51f, 0.2f, 0.71f, 0f)
                    lineToRelative(0f, 0f)
                    curveToRelative(0.2f, -0.2f, 0.2f, -0.51f, 0f, -0.71f)
                    lineTo(4.71f, 14f)
                    lineToRelative(2.12f, -2.12f)
                    curveToRelative(0.2f, -0.2f, 0.2f, -0.51f, 0f, -0.71f)
                    lineToRelative(0f, 0f)
                    curveTo(6.63f, 10.98f, 6.32f, 10.98f, 6.12f, 11.17f)
                    close()
                }
            }.build().also { _searchOff = it }
        }



private var _shield: ImageVector? = null
internal val AppIcons.Shield: ImageVector
        get() {
            _shield?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Shield",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(11.3f, 2.26f)
                    lineToRelative(-6f, 2.25f)
                    curveTo(4.52f, 4.81f, 4f, 5.55f, 4f, 6.39f)
                    verticalLineToRelative(4.7f)
                    curveToRelative(0f, 4.83f, 3.13f, 9.37f, 7.43f, 10.75f)
                    curveToRelative(0.37f, 0.12f, 0.77f, 0.12f, 1.14f, 0f)
                    curveToRelative(4.3f, -1.38f, 7.43f, -5.91f, 7.43f, -10.75f)
                    verticalLineToRelative(-4.7f)
                    curveToRelative(0f, -0.83f, -0.52f, -1.58f, -1.3f, -1.87f)
                    lineToRelative(-6f, -2.25f)
                    curveTo(12.25f, 2.09f, 11.75f, 2.09f, 11.3f, 2.26f)
                    close()
                }
            }.build().also { _shield = it }
        }



private var _sportsMma: ImageVector? = null
internal val AppIcons.SportsMma: ImageVector
        get() {
            _sportsMma?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.SportsMma",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(7f, 20f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(8f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-3f)
                    horizontalLineTo(7f)
                    verticalLineTo(20f)
                    close()
                }
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(18f, 7f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineTo(5f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    horizontalLineTo(7f)
                    curveTo(5.9f, 3f, 5f, 3.9f, 5f, 5f)
                    verticalLineToRelative(5.8f)
                    curveToRelative(0f, 0.13f, 0.01f, 0.26f, 0.04f, 0.39f)
                    lineToRelative(0.8f, 4f)
                    curveToRelative(0.09f, 0.47f, 0.5f, 0.8f, 0.98f, 0.8f)
                    horizontalLineToRelative(10.36f)
                    curveToRelative(0.45f, 0f, 0.89f, -0.36f, 0.98f, -0.8f)
                    lineToRelative(0.8f, -4f)
                    curveTo(18.99f, 11.06f, 19f, 10.93f, 19f, 10.8f)
                    verticalLineTo(8f)
                    curveTo(19f, 7.45f, 18.55f, 7f, 18f, 7f)
                    close()
                    moveTo(14f, 10f)
                    horizontalLineTo(8f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    verticalLineTo(8f)
                    curveToRelative(0f, -0.55f, 0.45f, -1f, 1f, -1f)
                    horizontalLineToRelative(6f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    verticalLineToRelative(1f)
                    curveTo(15f, 9.55f, 14.55f, 10f, 14f, 10f)
                    close()
                }
            }.build().also { _sportsMma = it }
        }



private var _systemUpdate: ImageVector? = null
internal val AppIcons.SystemUpdate: ImageVector
        get() {
            _systemUpdate?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.SystemUpdate",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(17f, 1.01f)
                    lineTo(7f, 1f)
                    curveToRelative(-1.1f, 0f, -2f, 0.9f, -2f, 2f)
                    verticalLineToRelative(18f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(10f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(19f, 3f)
                    curveToRelative(0f, -1.1f, -0.9f, -1.99f, -2f, -1.99f)
                    close()
                    moveTo(17f, 19f)
                    lineTo(7f, 19f)
                    lineTo(7f, 5f)
                    horizontalLineToRelative(10f)
                    verticalLineToRelative(14f)
                    close()
                    moveTo(14.79f, 13f)
                    lineTo(13f, 13f)
                    lineTo(13f, 9f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(4f)
                    lineTo(9.21f, 13f)
                    curveToRelative(-0.45f, 0f, -0.67f, 0.54f, -0.35f, 0.85f)
                    lineToRelative(2.79f, 2.79f)
                    curveToRelative(0.2f, 0.2f, 0.51f, 0.2f, 0.71f, 0f)
                    lineToRelative(2.79f, -2.79f)
                    curveToRelative(0.31f, -0.31f, 0.09f, -0.85f, -0.36f, -0.85f)
                    close()
                }
            }.build().also { _systemUpdate = it }
        }



private var _visibility: ImageVector? = null
internal val AppIcons.Visibility: ImageVector
        get() {
            _visibility?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Visibility",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(12f, 4f)
                    curveTo(7f, 4f, 2.73f, 7.11f, 1f, 11.5f)
                    curveTo(2.73f, 15.89f, 7f, 19f, 12f, 19f)
                    reflectiveCurveToRelative(9.27f, -3.11f, 11f, -7.5f)
                    curveTo(21.27f, 7.11f, 17f, 4f, 12f, 4f)
                    close()
                    moveTo(12f, 16.5f)
                    curveToRelative(-2.76f, 0f, -5f, -2.24f, -5f, -5f)
                    reflectiveCurveToRelative(2.24f, -5f, 5f, -5f)
                    reflectiveCurveToRelative(5f, 2.24f, 5f, 5f)
                    reflectiveCurveToRelative(-2.24f, 5f, -5f, 5f)
                    close()
                    moveTo(12f, 8.5f)
                    curveToRelative(-1.66f, 0f, -3f, 1.34f, -3f, 3f)
                    reflectiveCurveToRelative(1.34f, 3f, 3f, 3f)
                    reflectiveCurveToRelative(3f, -1.34f, 3f, -3f)
                    reflectiveCurveToRelative(-1.34f, -3f, -3f, -3f)
                    close()
                }
            }.build().also { _visibility = it }
        }



private var _visibilityOff: ImageVector? = null
internal val AppIcons.VisibilityOff: ImageVector
        get() {
            _visibilityOff?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.VisibilityOff",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(12f, 6.5f)
                    curveToRelative(2.76f, 0f, 5f, 2.24f, 5f, 5f)
                    curveToRelative(0f, 0.51f, -0.1f, 1f, -0.24f, 1.46f)
                    lineToRelative(3.06f, 3.06f)
                    curveToRelative(1.39f, -1.23f, 2.49f, -2.77f, 3.18f, -4.53f)
                    curveTo(21.27f, 7.11f, 17f, 4f, 12f, 4f)
                    curveToRelative(-1.27f, 0f, -2.49f, 0.2f, -3.64f, 0.57f)
                    lineToRelative(2.17f, 2.17f)
                    curveToRelative(0.47f, -0.14f, 0.96f, -0.24f, 1.47f, -0.24f)
                    close()
                    moveTo(2.71f, 3.16f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    lineToRelative(1.97f, 1.97f)
                    curveTo(3.06f, 7.83f, 1.77f, 9.53f, 1f, 11.5f)
                    curveTo(2.73f, 15.89f, 7f, 19f, 12f, 19f)
                    curveToRelative(1.52f, 0f, 2.97f, -0.3f, 4.31f, -0.82f)
                    lineToRelative(2.72f, 2.72f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(4.13f, 3.16f)
                    curveToRelative(-0.39f, -0.39f, -1.03f, -0.39f, -1.42f, 0f)
                    close()
                    moveTo(12f, 16.5f)
                    curveToRelative(-2.76f, 0f, -5f, -2.24f, -5f, -5f)
                    curveToRelative(0f, -0.77f, 0.18f, -1.5f, 0.49f, -2.14f)
                    lineToRelative(1.57f, 1.57f)
                    curveToRelative(-0.03f, 0.18f, -0.06f, 0.37f, -0.06f, 0.57f)
                    curveToRelative(0f, 1.66f, 1.34f, 3f, 3f, 3f)
                    curveToRelative(0.2f, 0f, 0.38f, -0.03f, 0.57f, -0.07f)
                    lineTo(14.14f, 16f)
                    curveToRelative(-0.65f, 0.32f, -1.37f, 0.5f, -2.14f, 0.5f)
                    close()
                    moveTo(14.97f, 11.17f)
                    curveToRelative(-0.15f, -1.4f, -1.25f, -2.49f, -2.64f, -2.64f)
                    lineToRelative(2.64f, 2.64f)
                    close()
                }
            }.build().also { _visibilityOff = it }
        }



private var _workspacePremium: ImageVector? = null
internal val AppIcons.WorkspacePremium: ImageVector
        get() {
            _workspacePremium?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.WorkspacePremium",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(10.92f, 12.75f)
                    lineTo(12f, 11.93f)
                    lineToRelative(1.07f, 0.81f)
                    curveToRelative(0.39f, 0.29f, 0.92f, -0.08f, 0.78f, -0.55f)
                    lineToRelative(-0.42f, -1.36f)
                    lineToRelative(1.2f, -0.95f)
                    curveTo(15f, 9.6f, 14.79f, 9f, 14.31f, 9f)
                    horizontalLineToRelative(-1.4f)
                    lineToRelative(-0.43f, -1.34f)
                    curveToRelative(-0.15f, -0.46f, -0.8f, -0.46f, -0.95f, 0f)
                    lineTo(11.09f, 9f)
                    horizontalLineTo(9.68f)
                    curveTo(9.21f, 9f, 9f, 9.6f, 9.37f, 9.89f)
                    lineToRelative(1.19f, 0.95f)
                    lineToRelative(-0.42f, 1.36f)
                    curveTo(10f, 12.67f, 10.53f, 13.04f, 10.92f, 12.75f)
                    close()
                    moveTo(6f, 21.61f)
                    curveToRelative(0f, 0.68f, 0.67f, 1.16f, 1.32f, 0.95f)
                    lineTo(12f, 21f)
                    lineToRelative(4.68f, 1.56f)
                    curveTo(17.33f, 22.78f, 18f, 22.3f, 18f, 21.61f)
                    verticalLineToRelative(-6.33f)
                    curveToRelative(1.24f, -1.41f, 2f, -3.25f, 2f, -5.28f)
                    curveToRelative(0f, -4.42f, -3.58f, -8f, -8f, -8f)
                    reflectiveCurveToRelative(-8f, 3.58f, -8f, 8f)
                    curveToRelative(0f, 2.03f, 0.76f, 3.87f, 2f, 5.28f)
                    verticalLineTo(21.61f)
                    close()
                    moveTo(12f, 4f)
                    curveToRelative(3.31f, 0f, 6f, 2.69f, 6f, 6f)
                    reflectiveCurveToRelative(-2.69f, 6f, -6f, 6f)
                    reflectiveCurveToRelative(-6f, -2.69f, -6f, -6f)
                    reflectiveCurveTo(8.69f, 4f, 12f, 4f)
                    close()
                }
            }.build().also { _workspacePremium = it }
        }


