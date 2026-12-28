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
import java.util.concurrent.atomic.AtomicLong
import com.evwlite.app.data.AppUpdater
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.data.InstallLaunchResult
import com.evwlite.app.data.MatchCrossRefContext
import com.evwlite.app.data.UpdateState
import com.evwlite.app.data.UpdateVersionUtils
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

private const val EVENTS_TTL_MS = 300_000L
private const val RANKINGS_TTL_MS = 900_000L
private const val RESULTS_TTL_MS = 300_000L
private const val MEDIA_TTL_MS = 86_400_000L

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
    val upcomingHeroEvent: StateFlow<EventSummary?> = events
        .map { list -> list.firstOrNull { it.isUpcoming } }
        .stateIn(viewModelScope, SharingStarted.WhileSubscribed(5_000), null)

    private val _selectedEventDetail = MutableStateFlow<EventDetail?>(null)
    val selectedEventDetail: StateFlow<EventDetail?> = _selectedEventDetail.asStateFlow()

    private val _eventDetailLoading = MutableStateFlow(false)
    val eventDetailLoading: StateFlow<Boolean> = _eventDetailLoading.asStateFlow()

    // Home fight card state (separate from EventsScreen selection)
    private val _homeEventDetail = MutableStateFlow<EventDetail?>(null)
    val homeEventDetail: StateFlow<EventDetail?> = _homeEventDetail.asStateFlow()

    private val _homeEventLoading = MutableStateFlow(false)
    val homeEventLoading: StateFlow<Boolean> = _homeEventLoading.asStateFlow()

    private var homeEventId: Int? = null
    private var homeEventJob: Job? = null
    private val homeEventGen = AtomicLong(0)

    // EventsScreen selection state (survives config changes)
    private val _selectedEventId = MutableStateFlow<Int?>(null)
    val selectedEventId: StateFlow<Int?> = _selectedEventId.asStateFlow()

    private val _selectedUpcomingEvent = MutableStateFlow<EventSummary?>(null)
    val selectedUpcomingEvent: StateFlow<EventSummary?> = _selectedUpcomingEvent.asStateFlow()

    private var pendingOpenEventId: Int? = null
    private var pendingOpenEventSlug: String? = null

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

    private val _matchCrossRefContext = MutableStateFlow(MatchCrossRefContext())
    val matchCrossRefContext: StateFlow<MatchCrossRefContext> = _matchCrossRefContext.asStateFlow()

    private fun rebuildCrossRefContext() {
        _matchCrossRefContext.value = MatchCrossRefContext(
            rankings = _rankings.value,
            evwResults = _evwResults.value,
            kottResults = _kottResults.value,
            athleteMedia = athleteMedia,
            divisionWeights = _divisionWeights.value
        )
    }

    private val _eventsLoading = MutableStateFlow(false)
    val eventsLoading: StateFlow<Boolean> = _eventsLoading.asStateFlow()

    private val _rankingsLoading = MutableStateFlow(false)
    val rankingsLoading: StateFlow<Boolean> = _rankingsLoading.asStateFlow()

    private val _resultsLoading = MutableStateFlow(false)
    val resultsLoading: StateFlow<Boolean> = _resultsLoading.asStateFlow()

    private val eventsInFlight = AtomicBoolean(false)
    private val rankingsInFlight = AtomicBoolean(false)
    private val resultsInFlight = AtomicBoolean(false)
    @Volatile private var eventsLastSuccessMs = 0L
    @Volatile private var rankingsLastSuccessMs = 0L
    @Volatile private var resultsLastSuccessMs = 0L
    @Volatile private var mediaLastSuccessMs = 0L
    private val prefetchedSecondary = AtomicBoolean(false)
    @Volatile private var selectEventJob: Job? = null
    @Volatile private var rebuildIndicesJob: Job? = null
    private val selectEventGen = AtomicLong(0)
    private val activeResultsLoads = AtomicInteger(0)

    override fun onCleared() {
        super.onCleared()
        repo.close()
    }

    fun prefetchSecondaryTabs() {
        if (!prefetchedSecondary.compareAndSet(false, true)) return
        ensureEventsLoaded()
        ensureRankingsLoaded()
        ensureResultsLoaded()
    }

    fun ensureEventsLoaded() {
        val now = System.currentTimeMillis()
        val stale = _events.value.isEmpty() || now - eventsLastSuccessMs >= EVENTS_TTL_MS
        if (stale && eventsInFlight.compareAndSet(false, true)) {
            loadEvents()
        }
    }

    fun ensureRankingsLoaded() {
        val now = System.currentTimeMillis()
        val stale = _rankings.value.isEmpty() || now - rankingsLastSuccessMs >= RANKINGS_TTL_MS
        if (stale && rankingsInFlight.compareAndSet(false, true)) {
            loadRankings()
        }
    }

    fun ensureCrossRefLoaded() {
        ensureRankingsLoaded()
        ensureResultsLoaded()
    }

    fun ensureResultsLoaded() {
        val now = System.currentTimeMillis()
        val hasAnyResults = _evwResults.value.isNotEmpty() || _kottResults.value.isNotEmpty()
        val stale = !hasAnyResults || now - resultsLastSuccessMs >= RESULTS_TTL_MS
        if (stale && resultsInFlight.compareAndSet(false, true)) {
            loadResults("EVW")
            loadResults("KOTT")
            if (athleteMedia.isEmpty() || now - mediaLastSuccessMs >= MEDIA_TTL_MS) {
                viewModelScope.launch {
                    val fetched = repo.getAthleteMedia()
                    if (fetched.isNotEmpty()) {
                        athleteMedia = fetched
                        mediaLastSuccessMs = System.currentTimeMillis()
                        rebuildCrossRefContext()
                        rebuildPhotoAndWeightIndices()
                    }
                }
            }
        }
    }

    private fun rebuildPhotoAndWeightIndices() {
        rebuildIndicesJob?.cancel()
        rebuildIndicesJob = viewModelScope.launch {
            kotlinx.coroutines.delay(50)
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
            rebuildCrossRefContext()
        }
    }

    fun loadEvents(force: Boolean = false) = viewModelScope.launch {
        _eventsLoading.value = true
        try {
            val list = repo.getEventsList(force) { cached ->
                viewModelScope.launch {
                    if (_events.value.isEmpty()) {
                        _events.value = cached
                        loadHomeEventDetailFromEvents(cached, false)
                        applyPendingOrPreserveSelection(cached, force = false, fromCache = true)
                    }
                }
            }
            if (list.isNotEmpty()) {
                eventsLastSuccessMs = System.currentTimeMillis()
                _events.value = list
                loadHomeEventDetailFromEvents(list, force)
                applyPendingOrPreserveSelection(list, force = force, fromCache = false)
            }
        } finally {
            eventsInFlight.set(false)
            _eventsLoading.value = false
        }
    }

    private fun loadHomeEventDetailFromEvents(events: List<EventSummary>, force: Boolean = false) {
        val targetId = events.firstOrNull { it.id > 0 }?.id
        if (targetId != null) loadHomeEventDetail(targetId, force)
    }

    private fun loadHomeEventDetail(targetId: Int, force: Boolean) {
        if (targetId <= 0) return
        if (homeEventId == targetId && !force && _homeEventDetail.value != null) return
        homeEventJob?.cancel()
        val myGen = homeEventGen.incrementAndGet()
        homeEventId = targetId
        homeEventJob = viewModelScope.launch {
            _homeEventLoading.value = true
            try {
                val detail = repo.getEventDetail(targetId, force) { cached ->
                    if (homeEventGen.get() == myGen) _homeEventDetail.value = cached
                }
                if (detail != null && homeEventGen.get() == myGen) _homeEventDetail.value = detail
            } finally {
                if (homeEventGen.get() == myGen) _homeEventLoading.value = false
            }
        }
    }

    private fun applyPendingOrPreserveSelection(
        events: List<EventSummary>,
        force: Boolean = false,
        fromCache: Boolean = false
    ) {
        val pendingId = pendingOpenEventId
        val pendingSlug = pendingOpenEventSlug
        if (pendingId != null || !pendingSlug.isNullOrBlank()) {
            val match = events.firstOrNull { ev ->
                (pendingId != null && pendingId > 0 && ev.id == pendingId) ||
                    (!pendingSlug.isNullOrBlank() && ev.slug.equals(pendingSlug, ignoreCase = true)) ||
                    (pendingId == 0 && pendingSlug.isNullOrBlank() && ev.id == 0)
            }
            if (match != null) {
                pendingOpenEventId = null
                pendingOpenEventSlug = null
                if (match.id <= 0) selectUpcomingEvent(match)
                else selectEvent(match.id, false)
                return
            }
            if (!fromCache) {
                pendingOpenEventId = null
                pendingOpenEventSlug = null
            }
        }
        val upcoming = _selectedUpcomingEvent.value
        if (upcoming != null) {
            val upgraded = events.firstOrNull { ev ->
                ev.id > 0 && !upcoming.slug.isNullOrBlank() && ev.slug.equals(upcoming.slug, ignoreCase = true)
            }
            if (upgraded != null) {
                selectEvent(upgraded.id, false)
                return
            }
            if (events.any { it.id == upcoming.id && it.slug == upcoming.slug }) return
        }
        val currentId = _selectedEventId.value
        if (currentId != null && currentId > 0 && events.any { it.id == currentId }) {
            if (force) selectEvent(currentId, true)
            return
        }
        val targetId = events.firstOrNull { it.id > 0 }?.id
        if (targetId != null) selectEvent(targetId, force)
        else {
            val syn = events.firstOrNull { it.id <= 0 }
            if (syn != null) selectUpcomingEvent(syn)
        }
    }

    fun openEvent(eventId: Int?, slug: String? = null) {
        val match = _events.value.firstOrNull { ev ->
            (eventId != null && eventId > 0 && ev.id == eventId) ||
                (!slug.isNullOrBlank() && ev.slug.equals(slug, ignoreCase = true)) ||
                (eventId == 0 && slug.isNullOrBlank() && ev.id == 0)
        }
        if (match != null) {
            pendingOpenEventId = null
            pendingOpenEventSlug = null
            if (match.id <= 0) selectUpcomingEvent(match) else selectEvent(match.id, false)
        } else if (eventId != null || !slug.isNullOrBlank()) {
            pendingOpenEventId = eventId
            pendingOpenEventSlug = slug
            ensureEventsLoaded()
        } else {
            val targetId = homeEventId ?: _events.value.firstOrNull { it.id > 0 }?.id
            if (targetId != null && (_selectedUpcomingEvent.value != null || _selectedEventId.value != targetId)) {
                selectEvent(targetId, false)
            }
        }
    }

    fun selectUpcomingEvent(event: EventSummary) {
        selectEventJob?.cancel()
        selectEventGen.incrementAndGet()
        _eventDetailLoading.value = false
        _selectedUpcomingEvent.value = event
        _selectedEventId.value = null
    }

    fun selectEvent(eventId: Int, force: Boolean = false) {
        if (eventId <= 0) return
        selectEventJob?.cancel()
        val myGen = selectEventGen.incrementAndGet()
        _selectedUpcomingEvent.value = null
        if (_selectedEventId.value != eventId) {
            _selectedEventDetail.value = null
        }
        _selectedEventId.value = eventId
        selectEventJob = viewModelScope.launch {
            _eventDetailLoading.value = true
            try {
                val detail = repo.getEventDetail(eventId, force) { cached ->
                    if (selectEventGen.get() == myGen) {
                        _selectedEventDetail.value = cached
                        if (eventId == homeEventId) {
                            _homeEventDetail.value = cached
                        }
                    }
                }
                if (selectEventGen.get() == myGen && detail != null) {
                    _selectedEventDetail.value = detail
                    if (eventId == homeEventId) {
                        _homeEventDetail.value = detail
                    }
                }
            } finally {
                if (selectEventGen.get() == myGen) {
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
                    rebuildCrossRefContext()
                    rebuildPhotoAndWeightIndices()
                }
            }
            if (res.isNotEmpty()) {
                rankingsLastSuccessMs = System.currentTimeMillis()
                val changed = res != _rankings.value
                _rankings.value = res
                if (changed || !rebuilt) {
                    rebuildCrossRefContext()
                    rebuildPhotoAndWeightIndices()
                }
            }
        } finally {
            rankingsInFlight.set(false)
            _rankingsLoading.value = false
        }
    }

    fun loadResults(promo: String, force: Boolean = false) = viewModelScope.launch {
        activeResultsLoads.incrementAndGet()
        _resultsLoading.value = true
        try {
            val res = repo.getResults(promo, force) { cached ->
                if (promo == "KOTT" && _kottResults.value.isEmpty()) {
                    _kottResults.value = cached
                    rebuildCrossRefContext()
                } else if (promo != "KOTT" && _evwResults.value.isEmpty()) {
                    _evwResults.value = cached
                    rebuildCrossRefContext()
                }
            }
            if (res.isNotEmpty()) {
                resultsLastSuccessMs = System.currentTimeMillis()
                if (promo == "KOTT") _kottResults.value = res else _evwResults.value = res
                rebuildCrossRefContext()
            }
        } finally {
            val remaining = activeResultsLoads.decrementAndGet().coerceAtLeast(0)
            if (remaining == 0) {
                resultsInFlight.set(false)
            }
            _resultsLoading.value = remaining > 0
        }
    }
}
