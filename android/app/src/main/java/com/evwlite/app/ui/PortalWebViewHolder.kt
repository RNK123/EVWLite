package com.evwlite.app.ui

import android.annotation.SuppressLint
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color as AndroidColor
import android.os.Bundle
import android.os.Message
import android.view.View
import android.view.ViewGroup
import android.webkit.CookieManager
import android.webkit.JavascriptInterface
import android.webkit.PermissionRequest
import android.webkit.WebChromeClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebStorage
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.core.graphics.createBitmap
import androidx.core.net.toUri
import com.evwlite.app.data.DiskCache
import com.evwlite.app.model.PlayerState
import com.evwlite.app.model.PortalCatalog
import com.evwlite.app.model.PortalDialogAction
import com.evwlite.app.model.PortalDialogState
import com.evwlite.app.model.PortalTile
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.serialization.json.Json
import org.json.JSONObject
import java.io.ByteArrayInputStream
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicReference

enum class PortalMode {
    CATALOG,
    EVENT_NATIVE,
    PLAYER,
    PORTAL_WEB,
    LOGIN
}

private const val LIVE_PORTAL_URL = "https://live.evwsports.com/"

private fun openInCustomTab(context: Context, url: String) {
    val intent = Intent(Intent.ACTION_VIEW, url.toUri()).apply {
        if (context !is android.app.Activity) {
            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        }
        val extras = Bundle().apply {
            putBinder("android.support.customtabs.extra.SESSION", null)
        }
        putExtras(extras)
        putExtra("android.support.customtabs.extra.TOOLBAR_COLOR", 0xFF06080C.toInt())
        putExtra("android.support.customtabs.extra.TITLE_VISIBILITY", 1)
    }
    runCatching { context.startActivity(intent) }
}

private val BLOCKED_HOSTS = arrayOf(
    "tidio.co",
    "google-analytics.com",
    "googletagmanager.com",
    "doubleclick.net",
    "connect.facebook.net",
    "hotjar.com",
    "clarity.ms",
    "zendesk.com",
    "zdassets.com",
    "zopim.com",
    "cookie-script.com",
    "sentry.io",
    "intercom.io",
    "segment.io",
    "mixpanel.com",
    "amplitude.com",
    "hubspot.com",
    "onesignal.com",
    "fullstory.com",
    "newrelic.com"
)

private val EMPTY_BYTES = ByteArray(0)

internal fun matchesHostOrSubdomain(lowerHost: String, domain: String): Boolean =
    lowerHost == domain || (lowerHost.length > domain.length && lowerHost.endsWith(".$domain"))

private fun matchesDomainSet(lowerHost: String, domains: Array<String>): Boolean {
    var end = lowerHost.length
    while (end > 0 && lowerHost[end - 1] == '.') end--
    if (end == 0) return false
    for (domain in domains) {
        val dLen = domain.length
        if (end == dLen) {
            if (lowerHost.regionMatches(0, domain, 0, dLen, ignoreCase = false)) return true
        } else if (end > dLen && lowerHost[end - dLen - 1] == '.') {
            if (lowerHost.regionMatches(end - dLen, domain, 0, dLen, ignoreCase = false)) return true
        }
    }
    return false
}

private fun blockedTrackerResponse(host: String): WebResourceResponse? =
    if (shouldBlockTrackerHost(host)) {
        WebResourceResponse(
            "text/plain",
            "utf-8",
            204,
            "No Content",
            emptyMap(),
            ByteArrayInputStream(EMPTY_BYTES)
        )
    } else {
        null
    }

private fun handleProtectedMediaPermission(request: PermissionRequest?) {
    val req = request ?: return
    val host = req.origin?.host.orEmpty()
    if (isTrustedMediaPermissionHost(host) &&
        req.resources.contains(PermissionRequest.RESOURCE_PROTECTED_MEDIA_ID)
    ) {
        req.grant(arrayOf(PermissionRequest.RESOURCE_PROTECTED_MEDIA_ID))
    } else {
        req.deny()
    }
}

/** Never block EVW, Kiswe, Stripe, Google OAuth, or core auth/payment/video domains. */
internal fun isProtectedPortalHost(rawHost: String): Boolean {
    val host = rawHost.trim().lowercase()
    if (host.isEmpty()) return false
    return matchesHostOrSubdomain(host, "evwsports.com") ||
        matchesHostOrSubdomain(host, "kiswe.com") ||
        matchesHostOrSubdomain(host, "stripe.com") ||
        matchesHostOrSubdomain(host, "accounts.google.com")
}

internal fun isTrustedBridgeOriginHost(rawHost: String?): Boolean {
    val host = rawHost?.trim()?.lowercase().orEmpty()
    if (host.isEmpty()) return false
    return matchesHostOrSubdomain(host, "evwsports.com") ||
        matchesHostOrSubdomain(host, "kiswe.com")
}

internal fun isTrustedMediaPermissionHost(rawHost: String): Boolean {
    val host = rawHost.trim().lowercase()
    if (host.isEmpty()) return false
    return matchesHostOrSubdomain(host, "evwsports.com") ||
        matchesHostOrSubdomain(host, "kiswe.com")
}

internal fun isGoogleOAuthHost(rawHost: String): Boolean {
    val host = rawHost.trim().lowercase()
    return matchesHostOrSubdomain(host, "accounts.google.com")
}

internal fun shouldBlockTrackerHost(rawHost: String): Boolean {
    val host = rawHost.trim().lowercase()
    if (host.isEmpty() || isProtectedPortalHost(host)) return false
    return matchesDomainSet(host, BLOCKED_HOSTS)
}

internal fun shouldPausePolling(hostPaused: Boolean, tabVisible: Boolean): Boolean =
    hostPaused || !tabVisible

class PersistentLiveWebViewHolder(
    private val context: Context,
    private val onEnterFullscreen: (View, WebChromeClient.CustomViewCallback) -> Unit,
    private val onExitFullscreen: () -> Unit,
    private val activityRef: java.lang.ref.WeakReference<android.app.Activity>? = null
) {
    private val appContext: Context = context.applicationContext
    private val json = Json { ignoreUnknownKeys = true }
    private val diskCache = DiskCache(appContext)

    private val _catalog = MutableStateFlow(PortalCatalog())
    val catalog: StateFlow<PortalCatalog> = _catalog.asStateFlow()

    private val _playerState = MutableStateFlow(PlayerState())
    val playerState: StateFlow<PlayerState> = _playerState.asStateFlow()

    private val _mode = MutableStateFlow(PortalMode.CATALOG)
    val mode: StateFlow<PortalMode> = _mode.asStateFlow()

    private val _activeTitle = MutableStateFlow("")
    val activeTitle: StateFlow<String> = _activeTitle.asStateFlow()

    private val _selectedTile = MutableStateFlow<PortalTile?>(null)
    val selectedTile: StateFlow<PortalTile?> = _selectedTile.asStateFlow()

    private val _dialogState = MutableStateFlow(PortalDialogState())
    val dialogState: StateFlow<PortalDialogState> = _dialogState.asStateFlow()

    private val _popupWebView = MutableStateFlow<WebView?>(null)
    val popupWebView: StateFlow<WebView?> = _popupWebView.asStateFlow()

    @Volatile private var seenLoggedOutInLogin = false
    @Volatile private var autoPlaySent = false
    @Volatile private var playerOnlyApplied = false
    @Volatile private var bridgeInjected = false
    @Volatile private var pendingTile: PortalTile? = null
    @Volatile private var lastCatalogRaw: String? = null
    private val initTimestampMs = System.currentTimeMillis()
    private val logoutConfirmCount = AtomicInteger(0)
    private val ioScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val pendingCookieFlushJob = AtomicReference<Job?>(null)
    @Volatile private var currentPageHost: String? = null
    @Volatile private var isHostPaused: Boolean = false
    @Volatile private var isTabVisible: Boolean = true

    init {
        ioScope.launch {
            val cached = loadCachedCatalog()
            if (cached.sections.isNotEmpty() || cached.loggedIn || cached.authKnown) {
                _catalog.compareAndSet(PortalCatalog(), cached)
            }
        }
    }

    var webView: WebView? = null
        private set

    private fun scheduleCookieFlush(delayMs: Long = 2_000L) {
        val next = ioScope.launch {
            delay(delayMs)
            runCatching { CookieManager.getInstance().flush() }
        }
        pendingCookieFlushJob.getAndSet(next)?.cancel()
    }

    private fun flushCookiesNow() {
        pendingCookieFlushJob.getAndSet(null)?.cancel()
        ioScope.launch {
            runCatching { CookieManager.getInstance().flush() }
        }
    }

    private fun loadCachedCatalog(): PortalCatalog {
        val (cached, _) = diskCache.loadText("portal_catalog", 1800)
        if (cached != null) {
            runCatching { return json.decodeFromString<PortalCatalog>(cached) }
        }
        return PortalCatalog()
    }

    private fun applyPollingState() {
        setPollingPaused(shouldPausePolling(isHostPaused, isTabVisible))
    }

    fun setTabVisible(visible: Boolean) {
        isTabVisible = visible
        if (visible && !isHostPaused) {
            webView?.onResume()
        }
        applyPollingState()
    }

    fun onHostPause() {
        isHostPaused = true
        applyPollingState()
        webView?.onPause()
        _popupWebView.value?.onPause()
        flushCookiesNow()
    }

    fun onHostResume() {
        isHostPaused = false
        if (isTabVisible) webView?.onResume()
        _popupWebView.value?.onResume()
        applyPollingState()
    }

    private inner class EvwNativeBridge {
        @JavascriptInterface
        fun onCatalogJson(raw: String) {
            if (!isTrustedBridgeOriginHost(currentPageHost)) return
            runCatching {
                val parsed = json.decodeFromString<PortalCatalog>(raw)
                val prev = _catalog.value
                val stableAuth = if (!parsed.authKnown) {
                    logoutConfirmCount.set(0)
                    parsed.copy(loggedIn = prev.loggedIn, authKnown = prev.authKnown)
                } else if (prev.loggedIn && !parsed.loggedIn) {
                    if (logoutConfirmCount.incrementAndGet() < 3) parsed.copy(loggedIn = true) else parsed
                } else {
                    logoutConfirmCount.set(0)
                    parsed
                }
                val sinceInit = System.currentTimeMillis() - initTimestampMs
                val partialHydration = (stableAuth.sections.size < prev.sections.size) && (sinceInit < 7000L)
                val merged = if ((stableAuth.sections.isEmpty() || partialHydration) && prev.sections.isNotEmpty()) {
                    stableAuth.copy(sections = prev.sections, loading = false)
                } else {
                    if (stableAuth.sections.isNotEmpty() && !partialHydration && raw != lastCatalogRaw) {
                        lastCatalogRaw = raw
                        diskCache.saveText("portal_catalog", raw)
                    }
                    stableAuth
                }
                _catalog.value = merged
                if (merged.loggedIn && !prev.loggedIn) {
                    flushCookiesNow()
                }
                if (_mode.value == PortalMode.LOGIN && merged.authKnown && !merged.loggedIn) {
                    seenLoggedOutInLogin = true
                }
                if (_mode.value == PortalMode.LOGIN && seenLoggedOutInLogin && merged.authKnown && merged.loggedIn && !merged.hasSignInModal) {
                    seenLoggedOutInLogin = false
                    _mode.value = PortalMode.CATALOG
                }
            }
        }

        @JavascriptInterface
        fun onPlayerJson(raw: String) {
            if (!isTrustedBridgeOriginHost(currentPageHost)) return
            runCatching {
                val parsed = json.decodeFromString<PlayerState>(raw)
                _playerState.value = parsed
                if ((_mode.value == PortalMode.EVENT_NATIVE || _mode.value == PortalMode.PLAYER) && parsed.hasVideo) {
                    webView?.post {
                        if (!playerOnlyApplied) {
                            playerOnlyApplied = true
                            eval("window.__evwBridge && window.__evwBridge.setPlayerOnly(true);")
                        }
                        if (!autoPlaySent) {
                            autoPlaySent = true
                            eval("window.__evwBridge && window.__evwBridge.ensurePlaying();")
                        }
                    }
                    _mode.value = PortalMode.PLAYER
                }
            }
        }

        @JavascriptInterface
        fun onDialogJson(raw: String) {
            if (!isTrustedBridgeOriginHost(currentPageHost)) return
            runCatching {
                _dialogState.value = json.decodeFromString<PortalDialogState>(raw)
            }
        }
    }

    @SuppressLint("SetJavaScriptEnabled")
    fun getOrCreate(): WebView {
        webView?.let { wv ->
            (wv.parent as? ViewGroup)?.removeView(wv)
            return wv
        }
        val hostContext = appContext
        val wv = WebView(hostContext).apply {
            layoutParams = ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT
            )
            isFocusable = true
            isFocusableInTouchMode = true
            setLayerType(View.LAYER_TYPE_HARDWARE, null)
            CookieManager.getInstance().setAcceptCookie(true)
            CookieManager.getInstance().setAcceptThirdPartyCookies(this, true)

            settings.apply {
                javaScriptEnabled = true
                domStorageEnabled = true
                useWideViewPort = true
                loadWithOverviewMode = true
                cacheMode = WebSettings.LOAD_DEFAULT
                mediaPlaybackRequiresUserGesture = false
                setSupportMultipleWindows(true)
                javaScriptCanOpenWindowsAutomatically = true
                mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
            }

            addJavascriptInterface(EvwNativeBridge(), "EvwNative")

            webViewClient = object : WebViewClient() {
                override fun shouldInterceptRequest(view: WebView?, request: WebResourceRequest?): WebResourceResponse? =
                    blockedTrackerResponse(request?.url?.host.orEmpty())

                override fun onPageStarted(view: WebView?, url: String?, favicon: Bitmap?) {
                    currentPageHost = runCatching { url?.toUri()?.host }.getOrNull()
                    bridgeInjected = false
                }

                override fun doUpdateVisitedHistory(view: WebView?, url: String?, isReload: Boolean) {
                    currentPageHost = runCatching { url?.toUri()?.host }.getOrNull()
                    super.doUpdateVisitedHistory(view, url, isReload)
                }

                override fun onPageFinished(view: WebView?, url: String?) {
                    scheduleCookieFlush()
                    view?.evaluateJavascript(PORTAL_BRIDGE_JS) {
                        bridgeInjected = true
                        pendingTile?.let { tile ->
                            pendingTile = null
                            evalOpenTile(tile)
                        }
                    }
                }
            }

            webChromeClient = object : WebChromeClient() {
                private val blackPoster: Bitmap by lazy {
                    createBitmap(1, 1).apply { eraseColor(AndroidColor.BLACK) }
                }

                override fun getDefaultVideoPoster(): Bitmap = blackPoster

                override fun onPermissionRequest(request: PermissionRequest?) {
                    handleProtectedMediaPermission(request)
                }

                override fun onShowCustomView(view: View?, callback: CustomViewCallback?) {
                    if (view != null && callback != null) {
                        onEnterFullscreen(view, callback)
                    }
                }

                override fun onHideCustomView() {
                    onExitFullscreen()
                }

                override fun onCreateWindow(
                    view: WebView?,
                    isDialog: Boolean,
                    isUserGesture: Boolean,
                    resultMsg: Message?
                ): Boolean {
                    val transport = resultMsg?.obj as? WebView.WebViewTransport ?: return false
                    closePopup()
                    val popup = WebView(hostContext).apply {
                        isFocusable = true
                        isFocusableInTouchMode = true
                        CookieManager.getInstance().setAcceptCookie(true)
                        CookieManager.getInstance().setAcceptThirdPartyCookies(this, true)
                        settings.apply {
                            javaScriptEnabled = true
                            domStorageEnabled = true
                            javaScriptCanOpenWindowsAutomatically = true
                            mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
                        }
                        var handledGoogle = false
                        webViewClient = object : WebViewClient() {
                            override fun shouldInterceptRequest(view: WebView?, request: WebResourceRequest?): WebResourceResponse? =
                                blockedTrackerResponse(request?.url?.host.orEmpty())

                            override fun onPageStarted(v: WebView?, url: String?, favicon: Bitmap?) {
                                val host = runCatching { url?.toUri()?.host.orEmpty() }.getOrDefault("")
                                if (!handledGoogle && isGoogleOAuthHost(host)) {
                                    handledGoogle = true
                                    val target = webView?.url ?: LIVE_PORTAL_URL
                                    closePopup()
                                    openInCustomTab(activityRef?.get() ?: appContext, target)
                                }
                            }
                        }
                        webChromeClient = object : WebChromeClient() {
                            override fun onPermissionRequest(request: PermissionRequest?) {
                                handleProtectedMediaPermission(request)
                            }

                            override fun onCloseWindow(window: WebView?) {
                                closePopup()
                            }
                        }
                    }
                    _popupWebView.value = popup
                    transport.webView = popup
                    resultMsg.sendToTarget()
                    return true
                }

                override fun onCloseWindow(window: WebView?) {
                    closePopup()
                }
            }

            loadUrl(LIVE_PORTAL_URL)
        }
        webView = wv
        return wv
    }

    private fun eval(js: String) {
        webView?.evaluateJavascript(js, null)
    }

    private fun evalOpenTile(tile: PortalTile) {
        val quoted = JSONObject.quote(tile.title)
        eval("window.__evwBridge && window.__evwBridge.openTile(${tile.sectionIdx}, ${tile.tileIdx}, $quoted);")
    }

    fun playTile(tile: PortalTile) {
        _playerState.value = PlayerState()
        _dialogState.value = PortalDialogState()
        autoPlaySent = false
        playerOnlyApplied = false
        _selectedTile.value = tile
        _activeTitle.value = tile.title
        _mode.value = PortalMode.EVENT_NATIVE
        if (!bridgeInjected) {
            pendingTile = tile
            return
        }
        pendingTile = null
        evalOpenTile(tile)
    }

    fun retryCurrentTile() {
        val tile = _selectedTile.value
        if (tile != null) {
            playTile(tile)
        } else {
            returnToCatalog()
        }
    }

    fun triggerDialogAction(action: PortalDialogAction) {
        when (action.kind) {
            "signin" -> openSignIn()
            "buy" -> {
                eval("window.__evwBridge && window.__evwBridge.clickDialogAction(${action.index});")
                openPortalWeb()
            }
            else -> eval("window.__evwBridge && window.__evwBridge.clickDialogAction(${action.index});")
        }
    }

    fun openSignIn() {
        seenLoggedOutInLogin = _catalog.value.authKnown && !_catalog.value.loggedIn
        _mode.value = PortalMode.LOGIN
        eval("window.__evwBridge && window.__evwBridge.openSignIn();")
    }

    fun closePopup() {
        val p = _popupWebView.value ?: return
        _popupWebView.value = null
        flushCookiesNow()
        (p.parent as? ViewGroup)?.removeView(p)
        p.destroy()
    }

    private fun openPortalWeb() {
        playerOnlyApplied = false
        eval("window.__evwBridge && window.__evwBridge.setPlayerOnly(false);")
        _mode.value = PortalMode.PORTAL_WEB
    }

    fun returnToCatalog() {
        pendingTile = null
        _playerState.value = PlayerState()
        _dialogState.value = PortalDialogState()
        _selectedTile.value = null
        autoPlaySent = false
        playerOnlyApplied = false
        eval("window.__evwBridge && window.__evwBridge.goHome();")
        _mode.value = PortalMode.CATALOG
    }

    fun refreshCatalog() {
        webView?.loadUrl(LIVE_PORTAL_URL)
    }

    fun playPause() {
        _playerState.value = _playerState.value.copy(paused = !_playerState.value.paused)
        eval("window.__evwBridge && window.__evwBridge.playPause();")
    }

    fun seekTo(sec: Double) {
        _playerState.value = _playerState.value.copy(currentTime = sec)
        eval("window.__evwBridge && window.__evwBridge.seekTo($sec);")
    }

    fun seekBy(delta: Double) {
        val cur = _playerState.value
        val next = if (cur.duration > 0.0) {
            (cur.currentTime + delta).coerceIn(0.0, cur.duration)
        } else {
            (cur.currentTime + delta).coerceAtLeast(0.0)
        }
        _playerState.value = cur.copy(currentTime = next)
        eval("window.__evwBridge && window.__evwBridge.seekBy($delta);")
    }

    fun setMuted(muted: Boolean) {
        _playerState.value = _playerState.value.copy(muted = muted)
        eval("window.__evwBridge && window.__evwBridge.setMuted($muted);")
    }

    fun setRate(rate: Double) {
        _playerState.value = _playerState.value.copy(playbackRate = rate)
        eval("window.__evwBridge && window.__evwBridge.setRate($rate);")
    }

    fun setFitCover(cover: Boolean) = eval("window.__evwBridge && window.__evwBridge.setFitCover($cover);")

    fun setPollingPaused(paused: Boolean) {
        if (bridgeInjected) {
            eval("window.__evwBridge && window.__evwBridge.setPollingPaused($paused);")
        }
    }

    fun jumpToLive() = eval("window.__evwBridge && window.__evwBridge.jumpToLive();")

    fun clearCacheKeepSession() {
        webView?.clearCache(true)
    }

    fun fullSignOut() {
        pendingTile = null
        logoutConfirmCount.set(0)
        seenLoggedOutInLogin = false
        autoPlaySent = false
        playerOnlyApplied = false
        _playerState.value = PlayerState()
        _dialogState.value = PortalDialogState()
        _selectedTile.value = null
        _catalog.value = _catalog.value.copy(loggedIn = false, authKnown = true)
        _mode.value = PortalMode.CATALOG
        val mainHandler = android.os.Handler(android.os.Looper.getMainLooper())
        CookieManager.getInstance().removeAllCookies {
            ioScope.launch {
                runCatching { CookieManager.getInstance().flush() }
            }
            mainHandler.post {
                runCatching { WebStorage.getInstance().deleteAllData() }
                webView?.let { wv ->
                    wv.clearCache(true)
                    wv.loadUrl(LIVE_PORTAL_URL)
                }
            }
        }
    }

    fun destroy() {
        pendingTile = null
        val hadPendingFlush = pendingCookieFlushJob.getAndSet(null)?.let {
            it.cancel()
            true
        } ?: false
        val hadPopup = _popupWebView.value != null
        _popupWebView.value?.let { p ->
            _popupWebView.value = null
            (p.parent as? ViewGroup)?.removeView(p)
            p.destroy()
        }
        webView?.let { wv ->
            (wv.parent as? ViewGroup)?.removeView(wv)
            wv.destroy()
        }
        webView = null
        if (hadPopup || hadPendingFlush) {
            runCatching { CookieManager.getInstance().flush() }
        }
        ioScope.cancel()
    }
}
