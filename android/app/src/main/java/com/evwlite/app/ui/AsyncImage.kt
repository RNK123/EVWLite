package com.evwlite.app.ui

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import com.evwlite.app.data.EvwRepository

@Composable
fun EvwAsyncImage(
    url: String,
    contentDescription: String?,
    repo: EvwRepository,
    modifier: Modifier = Modifier,
    contentScale: ContentScale = ContentScale.Crop,
    alignment: Alignment = Alignment.Center,
    maxDim: Int = 1080,
    showPlaceholder: Boolean = true,
    showMonogram: Boolean = false
) {
    val initial = remember(url, maxDim) { repo.getCachedBitmap(url, maxDim) }
    var bmp by remember(url, maxDim) { mutableStateOf(initial) }
    val loadedFromCache = initial != null

    LaunchedEffect(url, maxDim) {
        if (url.isNotEmpty() && bmp == null) {
            bmp = repo.loadBitmap(url, maxDim)
        }
    }

    val imageBitmap = remember(bmp) { bmp?.asImageBitmap() }
    val alphaState = if (loadedFromCache) {
        null
    } else {
        animateFloatAsState(
            targetValue = if (imageBitmap != null) 1f else 0f,
            animationSpec = tween(durationMillis = 180),
            label = "evwImageFade"
        )
    }
    val needPlaceholder by remember(showPlaceholder, loadedFromCache, imageBitmap) {
        derivedStateOf {
            if (!showPlaceholder) false
            else if (loadedFromCache) imageBitmap == null
            else imageBitmap == null || (alphaState?.value ?: 0f) < 0.99f
        }
    }

    Box(modifier = modifier) {
        if (needPlaceholder) {
            EvwMediaPlaceholder(
                modifier = Modifier.matchParentSize(),
                showMonogram = showMonogram
            )
        }
        if (imageBitmap != null) {
            Image(
                bitmap = imageBitmap,
                contentDescription = contentDescription,
                modifier = Modifier
                    .matchParentSize()
                    .then(
                        if (alphaState != null) {
                            Modifier.graphicsLayer { alpha = alphaState.value }
                        } else {
                            Modifier
                        }
                    ),
                contentScale = contentScale,
                alignment = alignment
            )
        }
    }
}
