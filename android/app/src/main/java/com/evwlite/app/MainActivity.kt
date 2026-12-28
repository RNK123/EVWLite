package com.evwlite.app

import android.content.pm.ActivityInfo
import android.graphics.Color as AndroidColor
import android.os.Build
import android.os.Bundle
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.webkit.CookieManager
import android.webkit.WebChromeClient
import android.widget.FrameLayout
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.viewModels
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.lazy.grid.rememberLazyGridState
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Home
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material3.Icon
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarDefaults
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import androidx.lifecycle.lifecycleScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import com.evwlite.app.data.UpdateState
import com.evwlite.app.ui.AccountScreen
import com.evwlite.app.ui.AppIcons
import com.evwlite.app.ui.Leaderboard
import com.evwlite.app.ui.EventsScreen
import com.evwlite.app.ui.EvwColors
import com.evwlite.app.ui.EvwGradientBar
import com.evwlite.app.ui.EvwTheme
import com.evwlite.app.ui.EvwViewModel
import com.evwlite.app.ui.LivePortalScreen
import com.evwlite.app.ui.PersistentLiveWebViewHolder
import com.evwlite.app.ui.PortalMode
import com.evwlite.app.ui.RankingsScreen
import com.evwlite.app.ui.ResultsScreen
import com.evwlite.app.ui.UpdateBanner
import com.evwlite.app.util.DiagnosticLog

private data class NavDestination(
    val label: String,
    val icon: ImageVector,
    val index: Int
)

private val NAV_ITEMS = listOf(
    NavDestination("Accueil", Icons.Rounded.Home, 0),
    NavDestination("Classements", AppIcons.Leaderboard, 1),
    NavDestination("Résultats", AppIcons.EmojiEvents, 2),
    NavDestination("Compte", Icons.Rounded.Person, 3)
)

@Composable
private fun EvwBottomBar(selectedTab: Int, onSelect: (Int) -> Unit) {
    val haptic = LocalHapticFeedback.current
    Column(modifier = Modifier.background(EvwColors.BgBar)) {
        EvwGradientBar(
            modifier = Modifier
                .fillMaxWidth()
                .alpha(0.65f),
            height = 1.dp
        )
        NavigationBar(
            containerColor = EvwColors.BgBar,
            tonalElevation = 0.dp,
            windowInsets = NavigationBarDefaults.windowInsets
        ) {
            NAV_ITEMS.forEach { dest ->
                val selected = selectedTab == dest.index
                val iconScale by animateFloatAsState(
                    targetValue = if (selected) 1.12f else 1f,
                    animationSpec = spring(
                        dampingRatio = Spring.DampingRatioMediumBouncy,
                        stiffness = Spring.StiffnessMedium
                    ),
                    label = "navIconScale"
                )
                NavigationBarItem(
                    selected = selected,
                    onClick = {
                        haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
                        onSelect(dest.index)
                    },
                    icon = {
                        Icon(
                            imageVector = dest.icon,
                            contentDescription = dest.label,
                            modifier = Modifier.graphicsLayer {
                                scaleX = iconScale
                                scaleY = iconScale
                            }
                        )
                    },
                    label = {
                        Text(
                            text = dest.label,
                            fontSize = 11.sp,
                            fontWeight = if (selected) FontWeight.ExtraBold else FontWeight.Medium,
                            fontStyle = if (selected) FontStyle.Italic else FontStyle.Normal,
                            maxLines = 1,
                            softWrap = false,
                            overflow = TextOverflow.Ellipsis
                        )
                    },
                    colors = NavigationBarItemDefaults.colors(
                        selectedIconColor = EvwColors.WestBright,
                        selectedTextColor = EvwColors.Text,
                        indicatorColor = EvwColors.West.copy(alpha = 0.22f),
                        unselectedIconColor = EvwColors.Muted,
                        unselectedTextColor = EvwColors.Muted
                    )
                )
            }
        }
    }
}

class MainActivity : ComponentActivity() {
    private val vm: EvwViewModel by viewModels()
    private var customView: View? = null
    private var customCallback: WebChromeClient.CustomViewCallback? = null
    private val hasCustomViewState = mutableStateOf(false)
    private lateinit var liveHolder: PersistentLiveWebViewHolder
    private val nativeFullscreenState = mutableStateOf(false)

    override fun onTrimMemory(level: Int) {
        super.onTrimMemory(level)
        if (level >= TRIM_MEMORY_BACKGROUND) {
            vm.repo.clearMemoryCache()
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.dark(AndroidColor.TRANSPARENT),
            navigationBarStyle = SystemBarStyle.dark(AndroidColor.TRANSPARENT)
        )
        super.onCreate(savedInstanceState)
        DiagnosticLog.install(applicationContext)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            window.isNavigationBarContrastEnforced = false
        }

        liveHolder = PersistentLiveWebViewHolder(
            context = applicationContext,
            onEnterFullscreen = { view, callback -> enterCustomFullscreen(view, callback) },
            onExitFullscreen = { exitCustomFullscreen() },
            activityRef = java.lang.ref.WeakReference(this)
        )

        setContent {
            EvwTheme {
                var selectedTab by rememberSaveable { mutableIntStateOf(0) }
                var showFightCard by rememberSaveable { mutableStateOf(false) }
                var lastOverlayTab by rememberSaveable { mutableIntStateOf(1) }
                val isNativeFs by nativeFullscreenState
                val hasCustomView by hasCustomViewState
                val portalMode by liveHolder.mode.collectAsState()
                val popupWv by liveHolder.popupWebView.collectAsState()
                val updateState by vm.updateState.collectAsState()
                val updateBannerDismissed by vm.updateBannerDismissed.collectAsState()
                val scope = rememberCoroutineScope()
                val catalogListState = rememberLazyListState()
                val fightCardGridState = rememberLazyGridState()
                val rankingsListState = rememberLazyListState()
                val evwResultsListState = rememberLazyListState()
                val kottResultsListState = rememberLazyListState()

                LaunchedEffect(Unit) {
                    // Defer secondary tab prefetch so cold-start Home/portal rendering stays uncontested.
                    delay(2000)
                    vm.prefetchSecondaryTabs()
                    if (vm.prefs.autoUpdateCheck.value) {
                        delay(1500)
                        vm.checkForUpdates(userInitiated = false)
                    }
                }

                var autoLaunchedApkPath by rememberSaveable { mutableStateOf<String?>(null) }
                LaunchedEffect(updateState) {
                    val ready = updateState as? UpdateState.ReadyToInstall
                    if (ready != null && !ready.awaitingUnknownSourcesPermission &&
                        autoLaunchedApkPath != ready.apkFile.absolutePath
                    ) {
                        autoLaunchedApkPath = ready.apkFile.absolutePath
                        vm.installDownloadedUpdate(this@MainActivity)
                    }
                }

                LaunchedEffect(selectedTab) {
                    if (selectedTab != 0) lastOverlayTab = selectedTab
                    when (selectedTab) {
                        0 -> vm.ensureEventsLoaded()
                        1 -> vm.ensureRankingsLoaded()
                        2 -> {
                            vm.ensureRankingsLoaded()
                            vm.ensureResultsLoaded()
                        }
                    }
                }

                LaunchedEffect(portalMode, isNativeFs) {
                    if (portalMode == PortalMode.PLAYER || isNativeFs) {
                        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    } else {
                        window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                    }
                }

                LaunchedEffect(portalMode, hasCustomView) {
                    if (portalMode != PortalMode.PLAYER && !hasCustomView && nativeFullscreenState.value) {
                        setNativeFullscreen(false)
                    }
                }

                BackHandler(
                    enabled = hasCustomView ||
                        isNativeFs ||
                        selectedTab != 0 ||
                        popupWv != null ||
                        portalMode != PortalMode.CATALOG ||
                        showFightCard
                ) {
                    when {
                        hasCustomView -> exitCustomFullscreen()
                        isNativeFs -> setNativeFullscreen(false)
                        selectedTab == 0 && showFightCard -> showFightCard = false
                        selectedTab == 0 && popupWv != null -> liveHolder.closePopup()
                        selectedTab == 0 && portalMode != PortalMode.CATALOG -> liveHolder.returnToCatalog()
                        selectedTab != 0 -> selectedTab = 0
                    }
                }

                Scaffold(
                    containerColor = EvwColors.Bg,
                    contentWindowInsets = if (isNativeFs) WindowInsets(0, 0, 0, 0) else WindowInsets.safeDrawing,
                    bottomBar = {
                        if (!isNativeFs) {
                            EvwBottomBar(
                                selectedTab = selectedTab,
                                onSelect = { idx ->
                                    if (idx == selectedTab) {
                                        when (idx) {
                                            0 -> when {
                                                showFightCard -> showFightCard = false
                                                popupWv != null -> liveHolder.closePopup()
                                                portalMode != PortalMode.CATALOG -> liveHolder.returnToCatalog()
                                                else -> scope.launch { catalogListState.animateScrollToItem(0) }
                                            }
                                            1 -> scope.launch { rankingsListState.animateScrollToItem(0) }
                                            2 -> scope.launch {
                                                evwResultsListState.animateScrollToItem(0)
                                                kottResultsListState.animateScrollToItem(0)
                                            }
                                        }
                                    } else {
                                        selectedTab = idx
                                    }
                                }
                            )
                        }
                    }
                ) { padding ->
                    LaunchedEffect(selectedTab, portalMode, showFightCard) {
                        val visible = (selectedTab == 0 && !showFightCard) || portalMode == PortalMode.PLAYER
                        liveHolder.webView?.visibility = if (visible) View.VISIBLE else View.INVISIBLE
                        liveHolder.setTabVisible(visible)
                    }

                    Box(
                        modifier = Modifier
                            .fillMaxSize()
                            .background(EvwColors.Bg)
                            .then(if (isNativeFs) Modifier else Modifier.padding(padding))
                    ) {
                        LivePortalScreen(
                            holder = liveHolder,
                            vm = vm,
                            isFullscreen = isNativeFs,
                            onToggleFullscreen = { setNativeFullscreen(!isNativeFs) },
                            onOpenFightCard = { eventId, slug ->
                                vm.openEvent(eventId, slug)
                                showFightCard = true
                            },
                            onOpenAccount = { selectedTab = 3 },
                            catalogListState = catalogListState
                        )

                        // « Carte des combats » sub-page (Home → Tout voir)
                        AnimatedVisibility(
                            visible = selectedTab == 0 && showFightCard,
                            enter = slideInHorizontally(tween(240)) { it / 4 } + fadeIn(tween(200)),
                            exit = slideOutHorizontally(tween(190)) { it / 4 } + fadeOut(tween(160)),
                            modifier = Modifier.fillMaxSize()
                        ) {
                            EventsScreen(
                                vm = vm,
                                onBack = { showFightCard = false },
                                onOpenLive = {
                                    showFightCard = false
                                    selectedTab = 0
                                },
                                gridState = fightCardGridState
                            )
                        }

                        AnimatedVisibility(
                            visible = selectedTab != 0,
                            enter = slideInHorizontally(tween(220)) { it / 6 } + fadeIn(tween(180)),
                            exit = slideOutHorizontally(tween(180)) { it / 6 } + fadeOut(tween(150)),
                            modifier = Modifier.fillMaxSize()
                        ) {
                            Box(modifier = Modifier.fillMaxSize().background(EvwColors.Bg)) {
                                AnimatedContent(
                                    targetState = if (selectedTab != 0) selectedTab else lastOverlayTab,
                                    transitionSpec = {
                                        val forward = targetState > initialState
                                        val dir = if (forward) 1 else -1
                                        (slideInHorizontally(tween(220)) { dir * it / 5 } + fadeIn(tween(190))) togetherWith
                                            (slideOutHorizontally(tween(180)) { -dir * it / 6 } + fadeOut(tween(150)))
                                    },
                                    label = "overlayTabContent"
                                ) { tab ->
                                    when (tab) {
                                        1 -> RankingsScreen(
                                            vm = vm,
                                            listState = rankingsListState
                                        )
                                        2 -> ResultsScreen(
                                            vm = vm,
                                            evwListState = evwResultsListState,
                                            kottListState = kottResultsListState
                                        )
                                        3 -> {
                                            val catalog by liveHolder.catalog.collectAsState()
                                            AccountScreen(
                                                catalog = catalog,
                                                prefs = vm.prefs,
                                                updateState = updateState,
                                                onCheckUpdates = { vm.checkForUpdates(userInitiated = true) },
                                                onDownloadUpdate = { vm.startUpdateDownload() },
                                                onInstallUpdate = { vm.installDownloadedUpdate(this@MainActivity) },
                                                onCancelUpdate = { vm.cancelUpdateDownload() },
                                                onSignIn = {
                                                    showFightCard = false
                                                    liveHolder.openSignIn()
                                                    selectedTab = 0
                                                },
                                                onSignOut = { liveHolder.fullSignOut() },
                                                onClearCache = {
                                                    liveHolder.clearCacheKeepSession()
                                                    vm.repo.clearMemoryCache()
                                                }
                                            )
                                        }
                                    }
                                }
                            }
                        }

                        if (!isNativeFs && portalMode != PortalMode.PLAYER) {
                            UpdateBanner(
                                state = updateState,
                                dismissed = updateBannerDismissed,
                                onDownload = { vm.startUpdateDownload() },
                                onInstall = { vm.installDownloadedUpdate(this@MainActivity) },
                                onCancel = { vm.cancelUpdateDownload() },
                                onDismiss = { vm.dismissUpdateBanner() },
                                modifier = Modifier.align(Alignment.TopCenter)
                            )
                        }
                    }
                }
            }
        }
    }

    private fun setNativeFullscreen(enter: Boolean) {
        nativeFullscreenState.value = enter
        val controller = WindowCompat.getInsetsController(window, window.decorView)
        if (enter) {
            requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
            controller.systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            controller.hide(WindowInsetsCompat.Type.systemBars())
        } else {
            requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
            controller.show(WindowInsetsCompat.Type.systemBars())
        }
    }

    private fun enterCustomFullscreen(view: View, callback: WebChromeClient.CustomViewCallback) {
        if (customView != null) {
            callback.onCustomViewHidden()
            return
        }
        customView = view
        customCallback = callback
        hasCustomViewState.value = true
        (window.decorView as FrameLayout).addView(
            view,
            FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
        )
        setNativeFullscreen(true)
    }

    private fun exitCustomFullscreen() {
        val view = customView ?: return
        (window.decorView as FrameLayout).removeView(view)
        customView = null
        hasCustomViewState.value = false
        customCallback?.onCustomViewHidden()
        customCallback = null
        setNativeFullscreen(false)
    }

    override fun onResume() {
        super.onResume()
        val ready = vm.updateState.value as? UpdateState.ReadyToInstall
        if (ready != null && ready.awaitingUnknownSourcesPermission &&
            packageManager.canRequestPackageInstalls()
        ) {
            vm.installDownloadedUpdate(this)
        }
    }

    override fun onPause() {
        super.onPause()
        lifecycleScope.launch(Dispatchers.IO) {
            runCatching { CookieManager.getInstance().flush() }
        }
    }

    override fun onDestroy() {
        exitCustomFullscreen()
        customCallback?.onCustomViewHidden()
        customCallback = null
        liveHolder.destroy()
        super.onDestroy()
    }
}
