package com.evwlite.app.ui

import android.app.Application
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import androidx.compose.runtime.Immutable
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import com.evwlite.app.data.AppUpdater
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.data.InstallLaunchResult
import com.evwlite.app.data.UpdateState
import com.evwlite.app.data.UpdateVersionUtils
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class AthletePhotoIndex(
    val byKey: Map<String, String> = emptyMap(),
    val byLastInit: Map<String, String> = emptyMap()
)

class EvwViewModel(app: Application) : AndroidViewModel(app) {
    val repo = EvwRepository(app)
    val prefs = EvwPrefs(app)
    val updater = AppUpdater(app)
    val updateState: StateFlow<UpdateState> = updater.state

    private val _updateBannerDismissed = MutableStateFlow(false)
    val updateBannerDismissed: StateFlow<Boolean> = _updateBannerDismissed.asStateFlow()

    private var updateCheckJob: Job? = null
    private var updateDownloadJob: Job? = null

    private val cachedVersionName: String by lazy {
        runCatching {
            val ctx = getApplication<Application>()
            val pm = ctx.packageManager
            val info = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                pm.getPackageInfo(ctx.packageName, PackageManager.PackageInfoFlags.of(0))
            } else {
                @Suppress("DEPRECATION")
                pm.getPackageInfo(ctx.packageName, 0)
            }
            info.versionName.orEmpty().ifEmpty { "1.0.0" }
        }.getOrDefault("1.0.0")
    }

    private fun installedVersionName(): String = cachedVersionName

    fun checkForUpdates(userInitiated: Boolean) {
        if (updateCheckJob?.isActive == true) return
        if (userInitiated) _updateBannerDismissed.value = false
        updateCheckJob = viewModelScope.launch {
            updater.checkForUpdates(installedVersionName(), userInitiated)
            if (updater.state.value is UpdateState.Available) {
                _updateBannerDismissed.value = false
            }
        }
    }

    fun startUpdateDownload() {
        val st = updater.state.value
        val (rel, apk, sha) = when (st) {
            is UpdateState.Available -> Triple(st.release, st.apkAsset, st.shaAsset)
            is UpdateState.Error -> {
                val r = st.release ?: return
                val a = UpdateVersionUtils.selectAndroidApkAsset(r) ?: return
                Triple(r, a, UpdateVersionUtils.findSha256SumsAsset(r))
            }
            else -> return
        }
        if (updateDownloadJob?.isActive == true) return
        _updateBannerDismissed.value = false
        updateDownloadJob = viewModelScope.launch {
            updater.downloadUpdate(installedVersionName(), rel, apk, sha)
        }
    }

    fun cancelUpdateDownload() {
        updateDownloadJob?.cancel()
        updateDownloadJob = null
    }

    fun dismissUpdateBanner() {
        _updateBannerDismissed.value = true
    }

    fun installDownloadedUpdate(activityContext: Context): InstallLaunchResult {
        val ready = updater.state.value as? UpdateState.ReadyToInstall ?: return InstallLaunchResult.FAILED
        val res = updater.launchApkInstaller(activityContext, ready.apkFile)
        if (res == InstallLaunchResult.NEEDS_PERMISSION) {
            updater.markAwaitingPermission(ready.release, ready.apkFile, awaiting = true)
        } else if (res == InstallLaunchResult.LAUNCHED && ready.awaitingUnknownSourcesPermission) {
            updater.markAwaitingPermission(ready.release, ready.apkFile, awaiting = false)
        }
        return res
    }

    private val _events = MutableStateFlow<List<EventSummary>>(emptyList())
    val events: StateFlow<List<EventSummary>> = _events.asStateFlow()

    private val _selectedEventDetail = MutableStateFlow<EventDetail?>(null)
    val selectedEventDetail: StateFlow<EventDetail?> = _selectedEventDetail.asStateFlow()

    private val _eventDetailLoading = MutableStateFlow(false)
    val eventDetailLoading: StateFlow<Boolean> = _eventDetailLoading.asStateFlow()

    private val _rankings = MutableStateFlow<List<RankingDivision>>(emptyList())
    val rankings: StateFlow<List<RankingDivision>> = _rankings.asStateFlow()

    private val _evwResults = MutableStateFlow<List<ResultEvent>>(emptyList())
    val evwResults: StateFlow<List<ResultEvent>> = _evwResults.asStateFlow()

    private val _kottResults = MutableStateFlow<List<ResultEvent>>(emptyList())
    val kottResults: StateFlow<List<ResultEvent>> = _kottResults.asStateFlow()

    private var athleteMedia: Map<String, String> = emptyMap()

    private val _athletePhotoIndex = MutableStateFlow(AthletePhotoIndex())
    val athletePhotoIndex: StateFlow<AthletePhotoIndex> = _athletePhotoIndex.asStateFlow()

    private val _divisionWeights = MutableStateFlow<Map<String, String>>(emptyMap())
    val divisionWeights: StateFlow<Map<String, String>> = _divisionWeights.asStateFlow()

    private val _eventsLoading = MutableStateFlow(false)
    val eventsLoading: StateFlow<Boolean> = _eventsLoading.asStateFlow()

    private val _rankingsLoading = MutableStateFlow(false)
    val rankingsLoading: StateFlow<Boolean> = _rankingsLoading.asStateFlow()

    private val _resultsLoading = MutableStateFlow(false)
    val resultsLoading: StateFlow<Boolean> = _resultsLoading.asStateFlow()

    private val eventsLoaded = AtomicBoolean(false)
    private val rankingsLoaded = AtomicBoolean(false)
    private val resultsLoaded = AtomicBoolean(false)
    private val prefetchedSecondary = AtomicBoolean(false)
    @Volatile private var selectEventJob: Job? = null
    @Volatile private var rebuildIndicesJob: Job? = null
    @Volatile private var selectedEventId: Int? = null
    private val activeResultsLoads = AtomicInteger(0)

    fun prefetchSecondaryTabs() {
        if (!prefetchedSecondary.compareAndSet(false, true)) return
        ensureEventsLoaded()
        ensureRankingsLoaded()
        ensureResultsLoaded()
    }

    fun ensureEventsLoaded() {
        if (eventsLoaded.compareAndSet(false, true)) {
            loadEvents()
        }
    }

    fun ensureRankingsLoaded() {
        if (rankingsLoaded.compareAndSet(false, true)) {
            loadRankings()
        }
    }

    fun ensureResultsLoaded() {
        if (resultsLoaded.compareAndSet(false, true)) {
            loadResults("EVW")
            loadResults("KOTT")
            viewModelScope.launch {
                athleteMedia = repo.getAthleteMedia()
                rebuildPhotoAndWeightIndices()
            }
        }
    }

    private fun rebuildPhotoAndWeightIndices() {
        rebuildIndicesJob?.cancel()
        rebuildIndicesJob = viewModelScope.launch {
            val divs = _rankings.value
            val media = athleteMedia
            val (idx, weights) = withContext(Dispatchers.Default) {
                val photos = LinkedHashMap<String, String>()
                val byLast = HashMap<String, String>()
                val divWeights = HashMap<String, String>()
                fun addPhoto(key: String, url: String) {
                    if (key.isEmpty() || url.isEmpty()) return
                    photos.putIfAbsent(key, url)
                    val parts = key.split(' ').filter { it.isNotEmpty() }
                    if (parts.size >= 2 && parts.last().length >= 4) {
                        byLast.putIfAbsent("${parts.first().first()}_${parts.last()}", url)
                    }
                }
                for (div in divs) {
                    if (div.title.isNotEmpty() && div.weightSubtitle.isNotEmpty()) {
                        divWeights.putIfAbsent(div.title.lowercase().trim(), div.weightSubtitle)
                    }
                    if (div.champion.name.isNotEmpty() && div.champion.photoUrl.isNotEmpty()) {
                        addPhoto(normalizeAthleteNameKey(div.champion.name), div.champion.photoUrl)
                    }
                    for (a in div.athletes) {
                        if (a.name.isNotEmpty() && a.photoUrl.isNotEmpty()) {
                            addPhoto(normalizeAthleteNameKey(a.name), a.photoUrl)
                        }
                    }
                }
                for ((k, v) in media) {
                    addPhoto(k, v)
                }
                AthletePhotoIndex(photos, byLast) to divWeights
            }
            _athletePhotoIndex.value = idx
            _divisionWeights.value = weights
        }
    }

    fun loadEvents(force: Boolean = false) = viewModelScope.launch {
        _eventsLoading.value = true
        try {
            val list = repo.getEventsList(force) { cached ->
                viewModelScope.launch {
                    if (_events.value.isEmpty()) {
                        _events.value = cached
                        val targetId = selectedEventId?.takeIf { id -> cached.any { it.id == id } } ?: cached.first().id
                        selectEvent(targetId, false)
                    }
                }
            }
            if (list.isNotEmpty()) {
                _events.value = list
                val targetId = selectedEventId?.takeIf { id -> list.any { it.id == id } } ?: list.first().id
                selectEvent(targetId, force)
            }
        } finally {
            _eventsLoading.value = false
        }
    }

    fun selectEvent(eventId: Int, force: Boolean = false) {
        selectedEventId = eventId
        selectEventJob?.cancel()
        selectEventJob = viewModelScope.launch {
            _eventDetailLoading.value = true
            try {
                val detail = repo.getEventDetail(eventId, force) { cached ->
                    if (selectedEventId == eventId) _selectedEventDetail.value = cached
                }
                if (selectedEventId == eventId && detail != null) {
                    _selectedEventDetail.value = detail
                }
            } finally {
                if (selectedEventId == eventId) {
                    _eventDetailLoading.value = false
                }
            }
        }
    }

    fun loadRankings(force: Boolean = false) = viewModelScope.launch {
        _rankingsLoading.value = true
        try {
            var rebuilt = false
            val res = repo.getRankings(force) { cached ->
                if (_rankings.value.isEmpty()) {
                    _rankings.value = cached
                    rebuilt = true
                    rebuildPhotoAndWeightIndices()
                }
            }
            if (res.isNotEmpty()) {
                val changed = res != _rankings.value
                _rankings.value = res
                if (changed || !rebuilt) {
                    rebuildPhotoAndWeightIndices()
                }
            }
        } finally {
            _rankingsLoading.value = false
        }
    }

    fun loadResults(promo: String, force: Boolean = false) = viewModelScope.launch {
        activeResultsLoads.incrementAndGet()
        _resultsLoading.value = true
        try {
            val res = repo.getResults(promo, force) { cached ->
                if (promo == "KOTT" && _kottResults.value.isEmpty()) _kottResults.value = cached
                else if (promo != "KOTT" && _evwResults.value.isEmpty()) _evwResults.value = cached
            }
            if (res.isNotEmpty()) {
                if (promo == "KOTT") _kottResults.value = res else _evwResults.value = res
            }
        } finally {
            val remaining = activeResultsLoads.decrementAndGet().coerceAtLeast(0)
            _resultsLoading.value = remaining > 0
        }
    }
}
