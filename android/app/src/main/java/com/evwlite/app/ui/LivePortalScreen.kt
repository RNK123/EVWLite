package com.evwlite.app.ui

import androidx.compose.runtime.DisposableEffect
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.LifecycleEventObserver
import androidx.lifecycle.compose.LocalLifecycleOwner
import android.view.ViewGroup
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.compose.foundation.lazy.LazyListState

@Composable
fun LivePortalScreen(
    holder: PersistentLiveWebViewHolder,
    vm: EvwViewModel,
    isFullscreen: Boolean,
    onToggleFullscreen: () -> Unit,
    onOpenFightCard: (eventId: Int?, slug: String?) -> Unit,
    onOpenAccount: () -> Unit,
    catalogListState: LazyListState
) {
    val repo = vm.repo
    val lifecycleOwner = LocalLifecycleOwner.current
    DisposableEffect(lifecycleOwner, holder) {
        val observer = LifecycleEventObserver { _, event ->
            when (event) {
                Lifecycle.Event.ON_PAUSE -> holder.onHostPause()
                Lifecycle.Event.ON_RESUME -> holder.onHostResume()
                else -> Unit
            }
        }
        lifecycleOwner.lifecycle.addObserver(observer)
        onDispose { lifecycleOwner.lifecycle.removeObserver(observer) }
    }

    val mode by holder.mode.collectAsState()
    val popupWv by holder.popupWebView.collectAsState()
    val crossRef by vm.matchCrossRefContext.collectAsState()
    LaunchedEffect(Unit) { vm.ensureCrossRefLoaded() }

    val showTopBarAboveWebView = mode == PortalMode.LOGIN || mode == PortalMode.PORTAL_WEB

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(Color.Black)
    ) {
        if (showTopBarAboveWebView) {
            EvwTopBar(
                title = if (mode == PortalMode.LOGIN) "Connexion EVW Sports" else "Paiement",
                onBack = { holder.returnToCatalog() },
                actions = {
                    IconButton(onClick = { holder.webView?.reload() }) {
                        Icon(
                            imageVector = Icons.Rounded.Refresh,
                            contentDescription = "Recharger",
                            tint = EvwColors.Muted
                        )
                    }
                }
            )
        }

        Box(
            modifier = Modifier
                .weight(1f)
                .fillMaxWidth()
        ) {
            // Layer 0: Persistent WebView (Widevine DRM + Kiswe/Bitmovin player)
            AndroidView(
                factory = { holder.getOrCreate() },
                modifier = Modifier.fillMaxSize()
            )

            // Layer 1: Native Material 3 overlays (each branch scopes its own StateFlow collection
            // so 250ms player ticks never recompose the AndroidView or Catalog overlay).
            when (mode) {
                PortalMode.CATALOG -> {
                    val catalog by holder.catalog.collectAsState()
                    NativeCatalogOverlay(
                        catalog = catalog,
                        repo = repo,
                        vm = vm,
                        onPlayTile = { holder.playTile(it) },
                        onSignIn = { holder.openSignIn() },
                        onRefresh = { holder.refreshCatalog() },
                        onOpenFightCard = onOpenFightCard,
                        onOpenAccount = onOpenAccount,
                        listState = catalogListState
                    )
                }

                PortalMode.EVENT_NATIVE -> {
                    val catalog by holder.catalog.collectAsState()
                    val selectedTile by holder.selectedTile.collectAsState()
                    val dialogState by holder.dialogState.collectAsState()
                    val fightCard by vm.homeEventDetail.collectAsState()
                    NativeEventDetailOverlay(
                        tile = selectedTile,
                        dialogState = dialogState,
                        loggedIn = catalog.loggedIn,
                        fightCard = fightCard,
                        repo = repo,
                        crossRef = crossRef,
                        onBack = { holder.returnToCatalog() },
                        onSignIn = { holder.openSignIn() },
                        onAction = { holder.triggerDialogAction(it) }
                    )
                }

                PortalMode.PLAYER -> {
                    val activeTitle by holder.activeTitle.collectAsState()
                    val selectedTile by holder.selectedTile.collectAsState()
                    NativePlayerHudOverlay(
                        title = activeTitle,
                        posterUrl = selectedTile?.thumbnailUrl.orEmpty(),
                        repo = repo,
                        playerStateFlow = holder.playerState,
                        isFullscreen = isFullscreen,
                        onBack = {
                            if (isFullscreen) onToggleFullscreen()
                            holder.returnToCatalog()
                        },
                        onRetry = { holder.retryCurrentTile() },
                        onPlayPause = { holder.playPause() },
                        onSeekTo = { holder.seekTo(it) },
                        onSeekBy = { holder.seekBy(it) },
                        onToggleMute = { holder.setMuted(!holder.playerState.value.muted) },
                        onSetRate = { holder.setRate(it) },
                        onSetFitCover = { holder.setFitCover(it) },
                        onJumpToLive = { holder.jumpToLive() },
                        onToggleFullscreen = onToggleFullscreen
                    )
                }

                PortalMode.LOGIN, PortalMode.PORTAL_WEB -> Unit
            }

            // Layer 2: OAuth / Sign-In Popup WebView
            popupWv?.let { pwv ->
                Column(
                    modifier = Modifier
                        .fillMaxSize()
                        .background(EvwColors.Bg)
                ) {
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .background(EvwColors.BgBar)
                            .padding(start = 16.dp, end = 6.dp, top = 6.dp, bottom = 6.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Text(
                            text = "CONNEXION SÉCURISÉE",
                            style = EvwSectionTitleStyle
                        )
                        IconButton(onClick = { holder.closePopup() }) {
                            Icon(
                                imageVector = Icons.Rounded.Close,
                                contentDescription = "Fermer",
                                tint = EvwColors.Text
                            )
                        }
                    }
                    EvwGradientBar(modifier = Modifier.fillMaxWidth(), height = 1.dp)
                    key(pwv) {
                        AndroidView(
                            factory = {
                                (pwv.parent as? ViewGroup)?.removeView(pwv)
                                pwv
                            },
                            modifier = Modifier
                                .weight(1f)
                                .fillMaxWidth()
                        )
                    }
                }
            }
        }
    }
}
