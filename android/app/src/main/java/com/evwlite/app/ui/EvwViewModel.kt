package com.evwlite.app.ui

import android.app.Application
import androidx.compose.runtime.Immutable
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.evwlite.app.data.EvwRepository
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

@Immutable
data class AthletePhotoIndex(
    val byKey: Map<String, String> = emptyMap(),
    val byLastInit: Map<String, String> = emptyMap()
)

class EvwViewModel(app: Application) : AndroidViewModel(app) {
    val repo = EvwRepository(app)
    val prefs = EvwPrefs(app)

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

    private var eventsLoaded = false
    private var rankingsLoaded = false
    private var resultsLoaded = false
    private var prefetchedSecondary = false
    private var selectEventJob: Job? = null
    @Volatile private var selectedEventId: Int? = null
    private var activeResultsLoads = 0

    fun prefetchSecondaryTabs() {
        if (prefetchedSecondary) return
        prefetchedSecondary = true
        ensureEventsLoaded()
        ensureRankingsLoaded()
        ensureResultsLoaded()
    }

    fun ensureEventsLoaded() {
        if (!eventsLoaded) {
            eventsLoaded = true
            loadEvents()
        }
    }

    fun ensureRankingsLoaded() {
        if (!rankingsLoaded) {
            rankingsLoaded = true
            loadRankings()
        }
    }

    fun ensureResultsLoaded() {
        if (!resultsLoaded) {
            resultsLoaded = true
            loadResults("EVW")
            loadResults("KOTT")
            viewModelScope.launch {
                athleteMedia = repo.getAthleteMedia()
                rebuildPhotoAndWeightIndices()
            }
        }
    }

    private fun rebuildPhotoAndWeightIndices() = viewModelScope.launch {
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
            val res = repo.getRankings(force) { cached ->
                if (_rankings.value.isEmpty()) {
                    _rankings.value = cached
                    rebuildPhotoAndWeightIndices()
                }
            }
            if (res.isNotEmpty()) {
                _rankings.value = res
                rebuildPhotoAndWeightIndices()
            }
        } finally {
            _rankingsLoading.value = false
        }
    }

    fun loadResults(promo: String, force: Boolean = false) = viewModelScope.launch {
        activeResultsLoads++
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
            activeResultsLoads = (activeResultsLoads - 1).coerceAtLeast(0)
            _resultsLoading.value = activeResultsLoads > 0
        }
    }
}
