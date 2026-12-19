package com.evwlite.app.ui

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathFillType
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.unit.dp

internal object AppIcons {



    private var _login: ImageVector? = null
    val Login: ImageVector
        get() {
            _login?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Login",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f,
                autoMirror = true
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(10.3f, 7.7f)
                    lineTo(10.3f, 7.7f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.01f, 0f, 1.4f)
                    lineToRelative(1.9f, 1.9f)
                    horizontalLineTo(3f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(9.2f)
                    lineToRelative(-1.9f, 1.9f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.01f, 0f, 1.4f)
                    lineToRelative(0f, 0f)
                    curveToRelative(0.39f, 0.39f, 1.01f, 0.39f, 1.4f, 0f)
                    lineToRelative(3.59f, -3.59f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(11.7f, 7.7f)
                    curveTo(11.31f, 7.31f, 10.69f, 7.31f, 10.3f, 7.7f)
                    close()
                    moveTo(20f, 19f)
                    horizontalLineToRelative(-7f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(7f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    verticalLineTo(5f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    horizontalLineToRelative(-7f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(7f)
                    verticalLineTo(19f)
                    close()
                }
            }.build().also { _login = it }
        }



    private var _logout: ImageVector? = null
    val Logout: ImageVector
        get() {
            _logout?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.Logout",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f,
                autoMirror = true
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(5f, 5f)
                    horizontalLineToRelative(6f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineTo(5f)
                    curveTo(3.9f, 3f, 3f, 3.9f, 3f, 5f)
                    verticalLineToRelative(14f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(6f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineTo(5f)
                    verticalLineTo(5f)
                    close()
                }
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(20.65f, 11.65f)
                    lineToRelative(-2.79f, -2.79f)
                    curveTo(17.54f, 8.54f, 17f, 8.76f, 17f, 9.21f)
                    verticalLineTo(11f)
                    horizontalLineToRelative(-7f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(7f)
                    verticalLineToRelative(1.79f)
                    curveToRelative(0f, 0.45f, 0.54f, 0.67f, 0.85f, 0.35f)
                    lineToRelative(2.79f, -2.79f)
                    curveTo(20.84f, 12.16f, 20.84f, 11.84f, 20.65f, 11.65f)
                    close()
                }
            }.build().also { _logout = it }
        }



    private var _openInNew: ImageVector? = null
    val OpenInNew: ImageVector
        get() {
            _openInNew?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.OpenInNew",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f,
                autoMirror = true
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(18f, 19f)
                    horizontalLineTo(6f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    verticalLineTo(6f)
                    curveToRelative(0f, -0.55f, 0.45f, -1f, 1f, -1f)
                    horizontalLineToRelative(5f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    horizontalLineTo(5f)
                    curveToRelative(-1.11f, 0f, -2f, 0.9f, -2f, 2f)
                    verticalLineToRelative(14f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(14f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    verticalLineToRelative(-6f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(5f)
                    curveToRelative(0f, 0.55f, -0.45f, 1f, -1f, 1f)
                    close()
                    moveTo(14f, 4f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(2.59f)
                    lineToRelative(-9.13f, 9.13f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    lineTo(19f, 6.41f)
                    verticalLineTo(9f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    reflectiveCurveToRelative(1f, -0.45f, 1f, -1f)
                    verticalLineTo(4f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineToRelative(-5f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    close()
                }
            }.build().also { _openInNew = it }
        }



    private var _volumeOff: ImageVector? = null
    val VolumeOff: ImageVector
        get() {
            _volumeOff?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.VolumeOff",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f,
                autoMirror = true
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(3.63f, 3.63f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    lineTo(7.29f, 8.7f)
                    lineTo(7f, 9f)
                    lineTo(4f, 9f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(4f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    lineToRelative(3.29f, 3.29f)
                    curveToRelative(0.63f, 0.63f, 1.71f, 0.18f, 1.71f, -0.71f)
                    verticalLineToRelative(-4.17f)
                    lineToRelative(4.18f, 4.18f)
                    curveToRelative(-0.49f, 0.37f, -1.02f, 0.68f, -1.6f, 0.91f)
                    curveToRelative(-0.36f, 0.15f, -0.58f, 0.53f, -0.58f, 0.92f)
                    curveToRelative(0f, 0.72f, 0.73f, 1.18f, 1.39f, 0.91f)
                    curveToRelative(0.8f, -0.33f, 1.55f, -0.77f, 2.22f, -1.31f)
                    lineToRelative(1.34f, 1.34f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(5.05f, 3.63f)
                    curveToRelative(-0.39f, -0.39f, -1.02f, -0.39f, -1.42f, 0f)
                    close()
                    moveTo(19f, 12f)
                    curveToRelative(0f, 0.82f, -0.15f, 1.61f, -0.41f, 2.34f)
                    lineToRelative(1.53f, 1.53f)
                    curveToRelative(0.56f, -1.17f, 0.88f, -2.48f, 0.88f, -3.87f)
                    curveToRelative(0f, -3.83f, -2.4f, -7.11f, -5.78f, -8.4f)
                    curveToRelative(-0.59f, -0.23f, -1.22f, 0.23f, -1.22f, 0.86f)
                    verticalLineToRelative(0.19f)
                    curveToRelative(0f, 0.38f, 0.25f, 0.71f, 0.61f, 0.85f)
                    curveTo(17.18f, 6.54f, 19f, 9.06f, 19f, 12f)
                    close()
                    moveTo(10.29f, 5.71f)
                    lineToRelative(-0.17f, 0.17f)
                    lineTo(12f, 7.76f)
                    lineTo(12f, 6.41f)
                    curveToRelative(0f, -0.89f, -1.08f, -1.33f, -1.71f, -0.7f)
                    close()
                    moveTo(16.5f, 12f)
                    curveToRelative(0f, -1.77f, -1.02f, -3.29f, -2.5f, -4.03f)
                    verticalLineToRelative(1.79f)
                    lineToRelative(2.48f, 2.48f)
                    curveToRelative(0.01f, -0.08f, 0.02f, -0.16f, 0.02f, -0.24f)
                    close()
                }
            }.build().also { _volumeOff = it }
        }



    private var _volumeUp: ImageVector? = null
    val VolumeUp: ImageVector
        get() {
            _volumeUp?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.VolumeUp",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f,
                autoMirror = true
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(3f, 10f)
                    verticalLineToRelative(4f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    lineToRelative(3.29f, 3.29f)
                    curveToRelative(0.63f, 0.63f, 1.71f, 0.18f, 1.71f, -0.71f)
                    lineTo(12f, 6.41f)
                    curveToRelative(0f, -0.89f, -1.08f, -1.34f, -1.71f, -0.71f)
                    lineTo(7f, 9f)
                    lineTo(4f, 9f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    close()
                    moveTo(16.5f, 12f)
                    curveToRelative(0f, -1.77f, -1.02f, -3.29f, -2.5f, -4.03f)
                    verticalLineToRelative(8.05f)
                    curveToRelative(1.48f, -0.73f, 2.5f, -2.25f, 2.5f, -4.02f)
                    close()
                    moveTo(14f, 4.45f)
                    verticalLineToRelative(0.2f)
                    curveToRelative(0f, 0.38f, 0.25f, 0.71f, 0.6f, 0.85f)
                    curveTo(17.18f, 6.53f, 19f, 9.06f, 19f, 12f)
                    reflectiveCurveToRelative(-1.82f, 5.47f, -4.4f, 6.5f)
                    curveToRelative(-0.36f, 0.14f, -0.6f, 0.47f, -0.6f, 0.85f)
                    verticalLineToRelative(0.2f)
                    curveToRelative(0f, 0.63f, 0.63f, 1.07f, 1.21f, 0.85f)
                    curveTo(18.6f, 19.11f, 21f, 15.84f, 21f, 12f)
                    reflectiveCurveToRelative(-2.4f, -7.11f, -5.79f, -8.4f)
                    curveToRelative(-0.58f, -0.23f, -1.21f, 0.22f, -1.21f, 0.85f)
                    close()
                }
            }.build().also { _volumeUp = it }
        }



    private var _aspectRatio: ImageVector? = null
    val AspectRatio: ImageVector
        get() {
            _aspectRatio?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.AspectRatio",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(18f, 12f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(2f)
                    horizontalLineToRelative(-2f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    reflectiveCurveToRelative(0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(3f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(-3f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    close()
                    moveTo(7f, 9f)
                    horizontalLineToRelative(2f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    lineTo(6f, 7f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(3f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    reflectiveCurveToRelative(1f, -0.45f, 1f, -1f)
                    lineTo(7f, 9f)
                    close()
                    moveTo(21f, 3f)
                    lineTo(3f, 3f)
                    curveToRelative(-1.1f, 0f, -2f, 0.9f, -2f, 2f)
                    verticalLineToRelative(14f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(18f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(23f, 5f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    close()
                    moveTo(20f, 19.01f)
                    lineTo(4f, 19.01f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    lineTo(3f, 5.99f)
                    curveToRelative(0f, -0.55f, 0.45f, -1f, 1f, -1f)
                    horizontalLineToRelative(16f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    verticalLineToRelative(12.02f)
                    curveToRelative(0f, 0.55f, -0.45f, 1f, -1f, 1f)
                    close()
                }
            }.build().also { _aspectRatio = it }
        }



    private var _chevronRight: ImageVector? = null
    val ChevronRight: ImageVector
        get() {
            _chevronRight?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.ChevronRight",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(9.29f, 6.71f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    lineTo(13.17f, 12f)
                    lineToRelative(-3.88f, 3.88f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    lineToRelative(4.59f, -4.59f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(10.7f, 6.7f)
                    curveToRelative(-0.38f, -0.38f, -1.02f, -0.38f, -1.41f, 0.01f)
                    close()
                }
            }.build().also { _chevronRight = it }
        }



    private var _cloudOff: ImageVector? = null
    val CloudOff: ImageVector
        get() {
            _cloudOff?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.CloudOff",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(24f, 15f)
                    curveToRelative(0f, -2.64f, -2.05f, -4.78f, -4.65f, -4.96f)
                    curveTo(18.67f, 6.59f, 15.64f, 4f, 12f, 4f)
                    curveToRelative(-1.33f, 0f, -2.57f, 0.36f, -3.65f, 0.97f)
                    lineToRelative(1.49f, 1.49f)
                    curveTo(10.51f, 6.17f, 11.23f, 6f, 12f, 6f)
                    curveToRelative(3.04f, 0f, 5.5f, 2.46f, 5.5f, 5.5f)
                    verticalLineToRelative(0.5f)
                    horizontalLineTo(19f)
                    curveToRelative(1.66f, 0f, 3f, 1.34f, 3f, 3f)
                    curveToRelative(0f, 0.99f, -0.48f, 1.85f, -1.21f, 2.4f)
                    lineToRelative(1.41f, 1.41f)
                    curveToRelative(1.09f, -0.92f, 1.8f, -2.27f, 1.8f, -3.81f)
                    close()
                    moveTo(3.71f, 4.56f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    lineToRelative(2.06f, 2.06f)
                    horizontalLineToRelative(-0.42f)
                    curveToRelative(-3.28f, 0.35f, -5.76f, 3.34f, -5.29f, 6.79f)
                    curveTo(0.46f, 17.84f, 3.19f, 20f, 6.22f, 20f)
                    horizontalLineToRelative(11.51f)
                    lineToRelative(1.29f, 1.29f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(5.12f, 4.56f)
                    curveToRelative(-0.39f, -0.39f, -1.02f, -0.39f, -1.41f, 0f)
                    close()
                    moveTo(6f, 18f)
                    curveToRelative(-2.21f, 0f, -4f, -1.79f, -4f, -4f)
                    reflectiveCurveToRelative(1.79f, -4f, 4f, -4f)
                    horizontalLineToRelative(1.73f)
                    lineToRelative(8f, 8f)
                    horizontalLineTo(6f)
                    close()
                }
            }.build().also { _cloudOff = it }
        }



    private var _confirmationNumber: ImageVector? = null
    val ConfirmationNumber: ImageVector
        get() {
            _confirmationNumber?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.ConfirmationNumber",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(22f, 8.54f)
                    lineTo(22f, 6f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    lineTo(4f, 4f)
                    curveToRelative(-1.1f, 0f, -1.99f, 0.89f, -1.99f, 2f)
                    verticalLineToRelative(2.54f)
                    curveToRelative(0f, 0.69f, 0.33f, 1.37f, 0.94f, 1.69f)
                    curveTo(3.58f, 10.58f, 4f, 11.24f, 4f, 12f)
                    reflectiveCurveToRelative(-0.43f, 1.43f, -1.06f, 1.76f)
                    curveToRelative(-0.6f, 0.33f, -0.94f, 1.01f, -0.94f, 1.7f)
                    lineTo(2f, 18f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(16f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    verticalLineToRelative(-2.54f)
                    curveToRelative(0f, -0.69f, -0.34f, -1.37f, -0.94f, -1.7f)
                    curveToRelative(-0.63f, -0.34f, -1.06f, -1f, -1.06f, -1.76f)
                    reflectiveCurveToRelative(0.43f, -1.42f, 1.06f, -1.76f)
                    curveToRelative(0.6f, -0.33f, 0.94f, -1.01f, 0.94f, -1.7f)
                    close()
                    moveTo(13f, 17.5f)
                    horizontalLineToRelative(-2f)
                    verticalLineToRelative(-2f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(2f)
                    close()
                    moveTo(13f, 13f)
                    horizontalLineToRelative(-2f)
                    verticalLineToRelative(-2f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(2f)
                    close()
                    moveTo(13f, 8.5f)
                    horizontalLineToRelative(-2f)
                    verticalLineToRelative(-2f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(2f)
                    close()
                }
            }.build().also { _confirmationNumber = it }
        }



    private var _deleteSweep: ImageVector? = null
    val DeleteSweep: ImageVector
        get() {
            _deleteSweep?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.DeleteSweep",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(16f, 16f)
                    horizontalLineToRelative(2f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    reflectiveCurveToRelative(-0.45f, 1f, -1f, 1f)
                    horizontalLineToRelative(-2f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    reflectiveCurveToRelative(0.45f, -1f, 1f, -1f)
                    close()
                    moveTo(16f, 8f)
                    horizontalLineToRelative(5f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    reflectiveCurveToRelative(-0.45f, 1f, -1f, 1f)
                    horizontalLineToRelative(-5f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    reflectiveCurveToRelative(0.45f, -1f, 1f, -1f)
                    close()
                    moveTo(16f, 12f)
                    horizontalLineToRelative(4f)
                    curveToRelative(0.55f, 0f, 1f, 0.45f, 1f, 1f)
                    reflectiveCurveToRelative(-0.45f, 1f, -1f, 1f)
                    horizontalLineToRelative(-4f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    reflectiveCurveToRelative(0.45f, -1f, 1f, -1f)
                    close()
                    moveTo(3f, 18f)
                    curveToRelative(0f, 1.1f, 0.9f, 2f, 2f, 2f)
                    horizontalLineToRelative(6f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(13f, 8f)
                    lineTo(3f, 8f)
                    verticalLineToRelative(10f)
                    close()
                    moveTo(13f, 5f)
                    horizontalLineToRelative(-2f)
                    lineToRelative(-0.71f, -0.71f)
                    curveToRelative(-0.18f, -0.18f, -0.44f, -0.29f, -0.7f, -0.29f)
                    lineTo(6.41f, 4f)
                    curveToRelative(-0.26f, 0f, -0.52f, 0.11f, -0.7f, 0.29f)
                    lineTo(5f, 5f)
                    lineTo(3f, 5f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    reflectiveCurveToRelative(0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(10f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    reflectiveCurveToRelative(-0.45f, -1f, -1f, -1f)
                    close()
                }
            }.build().also { _deleteSweep = it }
        }



    private var _emojiEvents: ImageVector? = null
    val EmojiEvents: ImageVector
        get() {
            _emojiEvents?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.EmojiEvents",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(19f, 5f)
                    horizontalLineToRelative(-2f)
                    verticalLineTo(4f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineTo(8f)
                    curveTo(7.45f, 3f, 7f, 3.45f, 7f, 4f)
                    verticalLineToRelative(1f)
                    horizontalLineTo(5f)
                    curveTo(3.9f, 5f, 3f, 5.9f, 3f, 7f)
                    verticalLineToRelative(1f)
                    curveToRelative(0f, 2.55f, 1.92f, 4.63f, 4.39f, 4.94f)
                    curveToRelative(0.63f, 1.5f, 1.98f, 2.63f, 3.61f, 2.96f)
                    verticalLineTo(19f)
                    horizontalLineTo(8f)
                    curveToRelative(-0.55f, 0f, -1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, 0.55f, 0.45f, 1f, 1f, 1f)
                    horizontalLineToRelative(8f)
                    curveToRelative(0.55f, 0f, 1f, -0.45f, 1f, -1f)
                    verticalLineToRelative(0f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    horizontalLineToRelative(-3f)
                    verticalLineToRelative(-3.1f)
                    curveToRelative(1.63f, -0.33f, 2.98f, -1.46f, 3.61f, -2.96f)
                    curveTo(19.08f, 12.63f, 21f, 10.55f, 21f, 8f)
                    verticalLineTo(7f)
                    curveTo(21f, 5.9f, 20.1f, 5f, 19f, 5f)
                    close()
                    moveTo(5f, 8f)
                    verticalLineTo(7f)
                    horizontalLineToRelative(2f)
                    verticalLineToRelative(3.82f)
                    curveTo(5.84f, 10.4f, 5f, 9.3f, 5f, 8f)
                    close()
                    moveTo(19f, 8f)
                    curveToRelative(0f, 1.3f, -0.84f, 2.4f, -2f, 2.82f)
                    verticalLineTo(7f)
                    horizontalLineToRelative(2f)
                    verticalLineTo(8f)
                    close()
                }
            }.build().also { _emojiEvents = it }
        }



    private var _eventBusy: ImageVector? = null
    val EventBusy: ImageVector
        get() {
            _eventBusy?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.EventBusy",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(9.84f, 16.47f)
                    lineToRelative(1.91f, -1.91f)
                    lineToRelative(1.91f, 1.91f)
                    curveToRelative(0.29f, 0.29f, 0.77f, 0.29f, 1.06f, 0f)
                    curveToRelative(0.29f, -0.29f, 0.29f, -0.77f, 0f, -1.06f)
                    lineToRelative(-1.91f, -1.91f)
                    lineToRelative(1.91f, -1.91f)
                    curveToRelative(0.29f, -0.29f, 0.29f, -0.77f, 0f, -1.06f)
                    curveToRelative(-0.29f, -0.29f, -0.77f, -0.29f, -1.06f, 0f)
                    lineToRelative(-1.91f, 1.91f)
                    lineToRelative(-1.91f, -1.91f)
                    curveToRelative(-0.29f, -0.29f, -0.77f, -0.29f, -1.06f, 0f)
                    curveToRelative(-0.29f, 0.29f, -0.29f, 0.77f, 0f, 1.06f)
                    lineToRelative(1.91f, 1.91f)
                    lineToRelative(-1.91f, 1.91f)
                    curveToRelative(-0.29f, 0.29f, -0.29f, 0.77f, 0f, 1.06f)
                    curveToRelative(0.29f, 0.29f, 0.77f, 0.29f, 1.06f, 0f)
                    close()
                    moveTo(19f, 3f)
                    horizontalLineToRelative(-1f)
                    lineTo(18f, 2f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(1f)
                    lineTo(8f, 3f)
                    lineTo(8f, 2f)
                    curveToRelative(0f, -0.55f, -0.45f, -1f, -1f, -1f)
                    reflectiveCurveToRelative(-1f, 0.45f, -1f, 1f)
                    verticalLineToRelative(1f)
                    lineTo(5f, 3f)
                    curveToRelative(-1.11f, 0f, -1.99f, 0.9f, -1.99f, 2f)
                    lineTo(3f, 19f)
                    curveToRelative(0f, 1.1f, 0.89f, 2f, 2f, 2f)
                    horizontalLineToRelative(14f)
                    curveToRelative(1.1f, 0f, 2f, -0.9f, 2f, -2f)
                    lineTo(21f, 5f)
                    curveToRelative(0f, -1.1f, -0.9f, -2f, -2f, -2f)
                    close()
                    moveTo(18f, 19f)
                    lineTo(6f, 19f)
                    curveToRelative(-0.55f, 0f, -1f, -0.45f, -1f, -1f)
                    lineTo(5f, 8f)
                    horizontalLineToRelative(14f)
                    verticalLineToRelative(10f)
                    curveToRelative(0f, 0.55f, -0.45f, 1f, -1f, 1f)
                    close()
                }
            }.build().also { _eventBusy = it }
        }



    private var _expandLess: ImageVector? = null
    val ExpandLess: ImageVector
        get() {
            _expandLess?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.ExpandLess",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(11.29f, 8.71f)
                    lineTo(6.7f, 13.3f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    lineTo(12f, 10.83f)
                    lineToRelative(3.88f, 3.88f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    lineTo(12.7f, 8.71f)
                    curveToRelative(-0.38f, -0.39f, -1.02f, -0.39f, -1.41f, 0f)
                    close()
                }
            }.build().also { _expandLess = it }
        }



    private var _expandMore: ImageVector? = null
    val ExpandMore: ImageVector
        get() {
            _expandMore?.let { return it }
            return ImageVector.Builder(
                name = "Rounded.ExpandMore",
                defaultWidth = 24.dp,
                defaultHeight = 24.dp,
                viewportWidth = 24f,
                viewportHeight = 24f
            ).apply {
                path(fill = SolidColor(Color.Black), pathFillType = PathFillType.NonZero) {
                    moveTo(15.88f, 9.29f)
                    lineTo(12f, 13.17f)
                    lineTo(8.12f, 9.29f)
                    curveToRelative(-0.39f, -0.39f, -1.02f, -0.39f, -1.41f, 0f)
                    curveToRelative(-0.39f, 0.39f, -0.39f, 1.02f, 0f, 1.41f)
                    lineToRelative(4.59f, 4.59f)
                    curveToRelative(0.39f, 0.39f, 1.02f, 0.39f, 1.41f, 0f)
                    lineToRelative(4.59f, -4.59f)
                    curveToRelative(0.39f, -0.39f, 0.39f, -1.02f, 0f, -1.41f)
                    curveToRelative(-0.39f, -0.38f, -1.03f, -0.39f, -1.42f, 0f)
                    close()
                }
            }.build().also { _expandMore = it }
        }


}
