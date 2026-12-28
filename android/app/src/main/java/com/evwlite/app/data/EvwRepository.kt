package com.evwlite.app.data

import android.app.ActivityManager
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.LruCache
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.EventSummary
import com.evwlite.app.model.HomeHeroEvent
import com.evwlite.app.model.RankingDivision
import com.evwlite.app.model.ResultEvent
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.cancel
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Semaphore
import kotlinx.coroutines.sync.withPermit
import kotlinx.coroutines.withContext
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger

private const val WP_BASE_URL = "https://evwsports.com/wp-json/wp/v2"
private const val HOME_URL = "https://evwsports.com/"
private const val TRIBE_EVENTS_URL = "https://evwsports.com/wp-json/tribe/events/v1/events?per_page=20&status=publish"
private const val EVENTS_CACHE_KEY = "events_list_v2"
private const val TRIBE_EVENTS_CACHE_KEY = "tribe_events_v1"
private const val MAX_WP_PAGES = 5
private const val TRIM_INTERVAL_SAVES = 25
private const val MAX_JSON_BYTES = 4 * 1024 * 1024
private const val MAX_IMAGE_BYTES = 16 * 1024 * 1024

internal fun quantizeMaxDim(maxDim: Int): Int = when {
    maxDim <= 320 -> 320
    maxDim <= 640 -> 640
    maxDim <= 960 -> 960
    else -> 1600
}

internal fun computeInSampleSize(height: Int, width: Int, maxDim: Int): Int {
    if (height <= 0 || width <= 0 || maxDim <= 0) return 1
    var inSampleSize = 1
    while (height / inSampleSize > maxDim || width / inSampleSize > maxDim) {
        inSampleSize *= 2
    }
    return inSampleSize
}

class EvwRepository(
    context: Context,
    private val wpBaseUrl: String = WP_BASE_URL,
    private val homeUrl: String = HOME_URL,
    private val tribeUrl: String = TRIBE_EVENTS_URL
) {
    companion object {
        const val DEFAULT_MAX_DIM = 1080
    }

    private class InFlightImage(
        val deferred: CompletableDeferred<Bitmap?> = CompletableDeferred(),
        val waiters: AtomicInteger = AtomicInteger(1),
        @Volatile var job: Job? = null
    )

    private sealed class HttpFetchResult {
        class Ok(
            val bytes: ByteArray,
            val etag: String?,
            val lastModified: String?,
            val headers: Map<String, String> = emptyMap()
        ) : HttpFetchResult()
        data object NotModified : HttpFetchResult()
    }

    private val cache = DiskCache(context.applicationContext)
    private val memImages = object : LruCache<String, Bitmap>(
        computeImageCacheKb(context)
    ) {
        override fun sizeOf(key: String, value: Bitmap): Int =
            (value.allocationByteCount / 1024).coerceAtLeast(1)
    }

    private fun computeImageCacheKb(context: Context): Int {
        val am = context.getSystemService(Context.ACTIVITY_SERVICE) as? ActivityManager
        val memClassKb = if (am != null && am.memoryClass > 0) am.memoryClass * 1024 else (Runtime.getRuntime().maxMemory() / 1024).toInt()
        return (memClassKb / 6).coerceIn(1, 48 * 1024)
    }

    private val inFlightImages = ConcurrentHashMap<String, InFlightImage>()
    private val decodeSemaphore = Semaphore(4)
    private val diskWriteScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val imageSaveCount = AtomicInteger(0)

    @Volatile private var eventsMem: Pair<Long, List<EventSummary>>? = null
    @Volatile private var tribeEventsMem: Pair<Long, List<EventSummary>>? = null
    @Volatile private var homeHeroHtmlMem: Pair<Long, String>? = null
    @Volatile private var homeHeroCssMem: Pair<Long, String>? = null
    @Volatile private var homeHeroMem: Pair<Long, HomeHeroEvent>? = null
    private val eventDetailMem = ConcurrentHashMap<Int, Pair<Long, EventDetail>>()
    @Volatile private var rankingsMem: Pair<Long, List<RankingDivision>>? = null
    private val resultsMem = ConcurrentHashMap<String, Pair<Long, List<ResultEvent>>>()
    @Volatile private var athleteMediaMem: Pair<Long, Map<String, String>>? = null

    fun close() {
        diskWriteScope.cancel()
    }

    fun clearMemoryCache() {
        memImages.evictAll()
        eventsMem = null
        tribeEventsMem = null
        homeHeroHtmlMem = null
        homeHeroCssMem = null
        homeHeroMem = null
        eventDetailMem.clear()
        rankingsMem = null
        resultsMem.clear()
        athleteMediaMem = null
    }

    private fun bitmapMemKey(url: String, maxDim: Int): String {
        val q = quantizeMaxDim(maxDim)
        return if (q == quantizeMaxDim(DEFAULT_MAX_DIM)) url else "$url#$q"
    }

    fun getCachedBitmap(url: String, maxDim: Int = DEFAULT_MAX_DIM): Bitmap? {
        if (url.isEmpty()) return null
        val q = quantizeMaxDim(maxDim)
        val key = bitmapMemKey(url, q)
        return memImages.get(key)
            ?: if (q < 1600) memImages.get(bitmapMemKey(url, 1600)) else null
    }

    private fun InputStream.readBytesCapped(maxBytes: Int): ByteArray {
        val out = ByteArrayOutputStream()
        val buf = ByteArray(16 * 1024)
        var total = 0
        while (true) {
            val n = read(buf)
            if (n < 0) break
            total += n
            if (total > maxBytes) {
                throw IOException("HTTP response exceeds $maxBytes bytes")
            }
            out.write(buf, 0, n)
        }
        return out.toByteArray()
    }

    private fun httpGetConditional(
        urlStr: String,
        etag: String? = null,
        lastModified: String? = null,
        bypassCache: Boolean = false,
        maxBytes: Int = MAX_JSON_BYTES
    ): HttpFetchResult {
        val finalUrl = if (bypassCache) {
            val sep = if ('?' in urlStr) '&' else '?'
            "$urlStr${sep}_ts=${System.currentTimeMillis() / 1000L}"
        } else {
            urlStr
        }
        val conn = (URL(finalUrl).openConnection() as HttpURLConnection).apply {
            connectTimeout = 6_000
            readTimeout = 8_000
            instanceFollowRedirects = true
            useCaches = !bypassCache
            setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android) EVWLite/1.0")
            if (bypassCache) {
                setRequestProperty("Cache-Control", "no-cache")
                setRequestProperty("Pragma", "no-cache")
            } else {
                if (!etag.isNullOrBlank()) setRequestProperty("If-None-Match", etag)
                if (!lastModified.isNullOrBlank()) setRequestProperty("If-Modified-Since", lastModified)
            }
        }
        return try {
            val code = conn.responseCode
            if (code == HttpURLConnection.HTTP_NOT_MODIFIED) {
                runCatching { conn.inputStream?.close() }
                return HttpFetchResult.NotModified
            }
            if (code !in 200..299) {
                runCatching { conn.errorStream?.close() }
                conn.disconnect()
                throw IOException("HTTP $code")
            }
            val respEtag = conn.getHeaderField("ETag")?.trim()?.takeIf { it.isNotEmpty() }
            val respMod = conn.getHeaderField("Last-Modified")?.trim()?.takeIf { it.isNotEmpty() }
            val respHeaders = mutableMapOf<String, String>()
            conn.headerFields?.forEach { (k, vals) ->
                if (!k.isNullOrBlank() && !vals.isNullOrEmpty()) {
                    respHeaders[k.lowercase()] = vals.lastOrNull().orEmpty().trim()
                }
            }
            // Do not call disconnect() on success so Android's HTTP/2 & Keep-Alive pool reuses the socket.
            val bytes = conn.inputStream.use { it.readBytesCapped(maxBytes) }
            HttpFetchResult.Ok(bytes, respEtag, respMod, respHeaders)
        } catch (t: Throwable) {
            runCatching { conn.disconnect() }
            throw t
        }
    }

    private fun httpGetBytes(
        urlStr: String,
        bypassCache: Boolean = false,
        maxBytes: Int = MAX_IMAGE_BYTES
    ): ByteArray {
        return when (val res = httpGetConditional(urlStr, bypassCache = bypassCache, maxBytes = maxBytes)) {
            is HttpFetchResult.Ok -> res.bytes
            HttpFetchResult.NotModified -> throw IOException("Unexpected HTTP 304")
        }
    }

    private inline fun <T> fetchWithStaleCache(
        cacheKey: String,
        url: String,
        maxAgeSeconds: Long,
        force: Boolean,
        readMem: () -> Pair<Long, T>?,
        writeMem: (Pair<Long, T>) -> Unit,
        parse: (String) -> T,
        isValid: (T) -> Boolean,
        noinline onCached: ((T) -> Unit)?
    ): T? {
        val now = System.currentTimeMillis()
        val maxAgeMs = maxAgeSeconds * 1000L
        readMem()?.let { (ts, value) ->
            if (!force && now - ts < maxAgeMs) return value
        }
        val entry = cache.loadEntry(cacheKey, maxAgeSeconds)
        var reqEtag = entry.etag
        var reqLastMod = entry.lastModified
        val cachedParsed = if (!force && entry.text != null) {
            val parsed = runCatching { parse(entry.text) }.getOrNull()
            if (parsed != null && isValid(parsed)) {
                writeMem(now to parsed)
                if (!entry.stale) return parsed
                onCached?.invoke(parsed)
                parsed
            } else {
                cache.delete(cacheKey)
                reqEtag = null
                reqLastMod = null
                null
            }
        } else null
        val fetchResult = runCatching {
            httpGetConditional(
                urlStr = url,
                etag = if (cachedParsed != null) reqEtag else null,
                lastModified = if (cachedParsed != null) reqLastMod else null,
                bypassCache = force,
                maxBytes = MAX_JSON_BYTES
            )
        }.getOrNull()
        when (fetchResult) {
            HttpFetchResult.NotModified -> {
                if (cachedParsed != null) {
                    cache.touch(cacheKey)
                    writeMem(now to cachedParsed)
                    return cachedParsed
                }
            }
            is HttpFetchResult.Ok -> {
                val fresh = String(fetchResult.bytes, Charsets.UTF_8)
                val parsed = runCatching { parse(fresh) }.getOrNull()
                if (parsed != null && isValid(parsed)) {
                    cache.saveText(cacheKey, fresh, fetchResult.etag, fetchResult.lastModified)
                    writeMem(now to parsed)
                    return parsed
                }
            }
            null -> Unit
        }
        return cachedParsed
    }

    private val heroFetchLock = Any()

    private fun readCachedHeroFromDisk(): HomeHeroEvent? {
        val cachedHtml = cache.loadEntry("home_hero_html", 300).text ?: return null
        val base = EvwParsers.parseHomeHeroEvent(cachedHtml) ?: return null
        val cachedCss = if (base.aviaCssUrl.isNotEmpty() && base.heroSectionClass.isNotEmpty()) {
            cache.loadEntry("home_hero_css", 900).text
        } else null
        val banner = if (!cachedCss.isNullOrBlank() && base.heroSectionClass.isNotEmpty()) {
            EvwParsers.extractHeroBgFromAviaCss(cachedCss, base.heroSectionClass)
        } else ""
        return if (banner.isNotEmpty()) base.copy(bannerUrl = banner) else base
    }

    private fun fetchHomeHeroEvent(force: Boolean): HomeHeroEvent? = synchronized(heroFetchLock) {
        val html = fetchWithStaleCache(
            cacheKey = "home_hero_html",
            url = homeUrl,
            maxAgeSeconds = 300,
            force = force,
            readMem = { homeHeroHtmlMem },
            writeMem = { homeHeroHtmlMem = it },
            parse = { it },
            isValid = { it.contains("av_section_1") || it.contains("home-hero") || it.contains("EVW", ignoreCase = true) },
            onCached = null
        ) ?: return@synchronized (homeHeroMem?.second ?: readCachedHeroFromDisk())

        val baseHero = EvwParsers.parseHomeHeroEvent(html) ?: return@synchronized (homeHeroMem?.second ?: readCachedHeroFromDisk())
        val cssOpt = if (baseHero.aviaCssUrl.isNotEmpty() && baseHero.heroSectionClass.isNotEmpty()) {
            fetchWithStaleCache(
                cacheKey = "home_hero_css",
                url = baseHero.aviaCssUrl,
                maxAgeSeconds = 900,
                force = force,
                readMem = { homeHeroCssMem },
                writeMem = { homeHeroCssMem = it },
                parse = { it },
                isValid = { it.contains("background-image", ignoreCase = true) },
                onCached = null
            )
        } else null

        val resolvedBanner = if (!cssOpt.isNullOrBlank() && baseHero.heroSectionClass.isNotEmpty()) {
            EvwParsers.extractHeroBgFromAviaCss(cssOpt, baseHero.heroSectionClass)
        } else ""
        val hero = if (resolvedBanner.isNotEmpty()) baseHero.copy(bannerUrl = resolvedBanner) else baseHero
        homeHeroMem = System.currentTimeMillis() to hero
        hero
    }

    private fun heroToEventSummary(hero: HomeHeroEvent?): EventSummary? {
        hero ?: return null
        val now = System.currentTimeMillis()
        return EventSummary(
            id = 0,
            slug = hero.slug.ifEmpty { "hero-event" },
            title = hero.title,
            sortOrder = (if (hero.promo == "evw") 1 else 0) + hero.number * 10,
            location = hero.location,
            bannerUrl = hero.bannerUrl,
            ppvUrl = hero.ppvUrl,
            ticketsUrl = hero.ticketsUrl,
            link = hero.detailsUrl.ifEmpty { homeUrl },
            startTimeUtcMs = hero.startTimeUtcMs,
            isUpcoming = hero.startTimeUtcMs > now
        )
    }

    private fun readCachedTribeEventsFromDisk(): List<EventSummary> {
        val entry = cache.loadEntry(TRIBE_EVENTS_CACHE_KEY, 300)
        return if (!entry.text.isNullOrBlank()) {
            runCatching { EvwParsers.parseTribeEventsJson(entry.text) }.getOrDefault(emptyList())
        } else {
            emptyList()
        }
    }

    private fun fetchTribeEvents(force: Boolean): List<EventSummary> {
        if (tribeUrl.isBlank()) return emptyList()
        return runCatching {
            fetchWithStaleCache(
                cacheKey = TRIBE_EVENTS_CACHE_KEY,
                url = tribeUrl,
                maxAgeSeconds = 300,
                force = force,
                readMem = { tribeEventsMem },
                writeMem = { tribeEventsMem = it },
                parse = EvwParsers::parseTribeEventsJson,
                isValid = { it.isNotEmpty() },
                onCached = null
            )
        }.getOrNull() ?: tribeEventsMem?.second ?: emptyList()
    }

    private fun fetchWpEventsList(
        force: Boolean,
        onCached: ((List<EventSummary>) -> Unit)?
    ): List<EventSummary> {
        val now = System.currentTimeMillis()
        val maxAgeMs = 300_000L
        eventsMem?.let { (ts, value) ->
            if (!force && now - ts < maxAgeMs) return value
        }
        val entry = cache.loadEntry(EVENTS_CACHE_KEY, 300)
        var reqEtag = entry.etag
        var reqLastMod = entry.lastModified
        val cachedParsed = if (!force && entry.text != null) {
            val parsed = runCatching { EvwParsers.parseEventsList(entry.text) }.getOrNull()
            if (parsed != null && parsed.isNotEmpty()) {
                eventsMem = now to parsed
                if (!entry.stale) return parsed
                onCached?.invoke(parsed)
                parsed
            } else {
                cache.delete(EVENTS_CACHE_KEY)
                reqEtag = null
                reqLastMod = null
                null
            }
        } else null

        val page1Url = "$wpBaseUrl/pages?per_page=100&orderby=date&order=desc&_fields=id,slug,title,modified,link"
        val fetchResult = runCatching {
            httpGetConditional(
                urlStr = page1Url,
                etag = if (cachedParsed != null) reqEtag else null,
                lastModified = if (cachedParsed != null) reqLastMod else null,
                bypassCache = force,
                maxBytes = MAX_JSON_BYTES
            )
        }.getOrNull()

        return when (fetchResult) {
            HttpFetchResult.NotModified -> {
                if (cachedParsed != null) {
                    cache.touch(EVENTS_CACHE_KEY)
                    eventsMem = now to cachedParsed
                    cachedParsed
                } else {
                    emptyList()
                }
            }
            is HttpFetchResult.Ok -> {
                val page1Raw = String(fetchResult.bytes, Charsets.UTF_8)
                val page1 = runCatching { EvwParsers.parseEventsList(page1Raw) }.getOrDefault(emptyList())
                val totalPagesHeader = fetchResult.headers["x-wp-totalpages"]?.toIntOrNull()
                val lastPageToFetch = when {
                    totalPagesHeader != null && totalPagesHeader >= 2 -> minOf(totalPagesHeader, MAX_WP_PAGES)
                    totalPagesHeader == null && EvwParsers.wpJsonArraySize(page1Raw) >= 100 -> 2
                    else -> 1
                }
                val combined = if (lastPageToFetch <= 1) {
                    page1
                } else {
                    val all = page1.toMutableList()
                    for (page in 2..lastPageToFetch) {
                        val pageRaw = runCatching {
                            val res = httpGetConditional(
                                urlStr = "$wpBaseUrl/pages?per_page=100&page=$page&orderby=date&order=desc&_fields=id,slug,title,modified,link",
                                etag = null,
                                lastModified = null,
                                bypassCache = force,
                                maxBytes = MAX_JSON_BYTES
                            )
                            (res as? HttpFetchResult.Ok)?.let { String(it.bytes, Charsets.UTF_8) }
                        }.getOrNull()
                        if (pageRaw.isNullOrBlank()) break
                        all.addAll(EvwParsers.parseEventsList(pageRaw))
                    }
                    EvwParsers.sortEvents(
                        all.distinctBy { if (it.id > 0) "id:${it.id}" else "slug:${it.slug}" }
                    )
                }
                if (combined.isNotEmpty()) {
                    // Persist page 1 JSON with ETag/Last-Modified if single-page; for multi-page
                    // we store page 1 raw and re-check on staleness, or keep cachedCombined in memory.
                    if (lastPageToFetch <= 1) {
                        cache.saveText(EVENTS_CACHE_KEY, page1Raw, fetchResult.etag, fetchResult.lastModified)
                    } else {
                        cache.saveText(EVENTS_CACHE_KEY, page1Raw, null, null)
                    }
                    eventsMem = now to combined
                    combined
                } else {
                    cachedParsed ?: emptyList()
                }
            }
            null -> cachedParsed ?: emptyList()
        }
    }

    suspend fun getEventsList(
        force: Boolean = false,
        onCached: ((List<EventSummary>) -> Unit)? = null
    ): List<EventSummary> = withContext(Dispatchers.IO) {
        val wpEvents = fetchWpEventsList(force = force) { cachedWp ->
            val heroCached = homeHeroMem?.second ?: readCachedHeroFromDisk()
            val tribeCached = tribeEventsMem?.second ?: readCachedTribeEventsFromDisk()
            val combinedCached = EvwParsers.combineDiscoveredEvents(
                wpEvents = cachedWp,
                hero = heroToEventSummary(heroCached),
                tribeEvents = tribeCached
            )
            onCached?.invoke(combinedCached)
        }

        // Always run independent Home Hero and Tribe Events discovery, even when WP cache is fresh
        // or returned HTTP 304 Not Modified (each respects its own 5-min TTL / ETag unless force=true).
        val hero = runCatching { fetchHomeHeroEvent(force) }.getOrNull() ?: homeHeroMem?.second
        val tribeEvents = runCatching { fetchTribeEvents(force) }.getOrDefault(emptyList())
        EvwParsers.combineDiscoveredEvents(
            wpEvents = wpEvents,
            hero = heroToEventSummary(hero),
            tribeEvents = tribeEvents
        )
    }

    suspend fun getEventDetail(
        eventId: Int,
        force: Boolean = false,
        onCached: ((EventDetail) -> Unit)? = null
    ): EventDetail? = withContext(Dispatchers.IO) {
        if (eventId <= 0) return@withContext null
        fetchWithStaleCache(
            cacheKey = "event_detail_$eventId",
            url = "$wpBaseUrl/pages/$eventId?_fields=id,slug,title,link,modified,content",
            maxAgeSeconds = 300,
            force = force,
            readMem = { eventDetailMem[eventId] },
            writeMem = { eventDetailMem[eventId] = it },
            parse = EvwParsers::parseEventDetail,
            isValid = { it.id > 0 },
            onCached = onCached
        )
    }

    suspend fun getRankings(
        force: Boolean = false,
        onCached: ((List<RankingDivision>) -> Unit)? = null
    ): List<RankingDivision> = withContext(Dispatchers.IO) {
        fetchWithStaleCache(
            cacheKey = "rankings_html",
            url = "https://evwsports.com/rankings/",
            maxAgeSeconds = 900,
            force = force,
            readMem = { rankingsMem },
            writeMem = { rankingsMem = it },
            parse = EvwParsers::parseRankingsHtml,
            isValid = { it.isNotEmpty() },
            onCached = onCached
        ) ?: emptyList()
    }

    suspend fun getResults(
        promotion: String,
        force: Boolean = false,
        onCached: ((List<ResultEvent>) -> Unit)? = null
    ): List<ResultEvent> = withContext(Dispatchers.IO) {
        val slug = if (promotion == "KOTT") "kott-results" else "evw-results"
        fetchWithStaleCache(
            cacheKey = "results_$promotion",
            url = "$wpBaseUrl/pages?slug=$slug&_fields=id,modified,content",
            maxAgeSeconds = 300,
            force = force,
            readMem = { resultsMem[promotion] },
            writeMem = { resultsMem[promotion] = it },
            parse = EvwParsers::parseResultsWpJson,
            isValid = { it.isNotEmpty() },
            onCached = onCached
        ) ?: emptyList()
    }

    suspend fun getAthleteMedia(force: Boolean = false): Map<String, String> = withContext(Dispatchers.IO) {
        val now = System.currentTimeMillis()
        athleteMediaMem?.let { (ts, map) ->
            if (!force && now - ts < 86_400_000L) return@withContext map
        }
        val reqs = buildList {
            add("athlete_media_p1" to "$wpBaseUrl/media?search=Athletes&per_page=100&page=1&_fields=title,source_url")
            for (page in 1..4) {
                add("athlete_media_all_p$page" to "$wpBaseUrl/media?per_page=100&page=$page&_fields=title,source_url")
            }
        }
        val results = coroutineScope {
            reqs.map { (key, url) ->
                async {
                    val entry = cache.loadEntry(key, 86400)
                    val cachedParsed = if (!force && entry.text != null) {
                        val parsed = runCatching { EvwParsers.parseAthleteMediaJson(entry.text) }.getOrNull()
                        if (parsed != null && parsed.isNotEmpty()) {
                            if (!entry.stale) return@async parsed
                            parsed
                        } else {
                            cache.delete(key)
                            null
                        }
                    } else null
                    val fetchRes = runCatching {
                        httpGetConditional(
                            urlStr = url,
                            etag = if (cachedParsed != null) entry.etag else null,
                            lastModified = if (cachedParsed != null) entry.lastModified else null,
                            bypassCache = force,
                            maxBytes = MAX_JSON_BYTES
                        )
                    }.getOrNull()
                    when (fetchRes) {
                        HttpFetchResult.NotModified -> {
                            if (cachedParsed != null) {
                                cache.touch(key)
                                return@async cachedParsed
                            }
                        }
                        is HttpFetchResult.Ok -> {
                            val fresh = String(fetchRes.bytes, Charsets.UTF_8)
                            val parsed = runCatching { EvwParsers.parseAthleteMediaJson(fresh) }.getOrNull()
                            if (parsed != null && parsed.isNotEmpty()) {
                                cache.saveText(key, fresh, fetchRes.etag, fetchRes.lastModified)
                                return@async parsed
                            }
                        }
                        null -> Unit
                    }
                    cachedParsed ?: emptyMap()
                }
            }.awaitAll()
        }
        val merged = LinkedHashMap<String, String>()
        for (part in results) {
            for ((k, v) in part) merged.putIfAbsent(k, v)
        }
        if (merged.isNotEmpty()) athleteMediaMem = now to merged
        merged
    }

    private inline fun decodeSampled(
        useRgb565: Boolean,
        maxDim: Int,
        decode: (BitmapFactory.Options) -> Bitmap?
    ): Bitmap? {
        val opts = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        decode(opts)
        if (opts.outWidth <= 0 || opts.outHeight <= 0) return null
        opts.inSampleSize = computeInSampleSize(opts.outHeight, opts.outWidth, maxDim)
        opts.inJustDecodeBounds = false
        if (useRgb565) opts.inPreferredConfig = Bitmap.Config.RGB_565
        return decode(opts)
    }

    private fun decodeSampledBitmap(file: File, useRgb565: Boolean, maxDim: Int): Bitmap? =
        decodeSampled(useRgb565, maxDim) { BitmapFactory.decodeFile(file.absolutePath, it) }

    private fun decodeSampledBitmap(bytes: ByteArray, useRgb565: Boolean, maxDim: Int): Bitmap? =
        decodeSampled(useRgb565, maxDim) { BitmapFactory.decodeByteArray(bytes, 0, bytes.size, it) }

    suspend fun loadBitmap(url: String, maxDim: Int = DEFAULT_MAX_DIM): Bitmap? {
        if (url.isEmpty()) return null
        getCachedBitmap(url, maxDim)?.let { return it }

        val memKey = bitmapMemKey(url, maxDim)
        while (true) {
            val existing = inFlightImages[memKey]
            if (existing != null) {
                existing.waiters.incrementAndGet()
                return try {
                    existing.deferred.await()
                } catch (e: CancellationException) {
                    if (existing.waiters.decrementAndGet() <= 0) {
                        inFlightImages.remove(memKey, existing)
                        existing.job?.cancel()
                    }
                    throw e
                }
            }
            val flight = InFlightImage()
            if (inFlightImages.putIfAbsent(memKey, flight) == null) {
                val lower = url.lowercase()
                val useRgb565 = lower.endsWith(".jpg") || lower.endsWith(".jpeg") ||
                    lower.contains(".jpg?") || lower.contains(".jpeg?")

                flight.job = diskWriteScope.launch {
                    val qMaxDim = quantizeMaxDim(maxDim)
                    try {
                        val file = cache.imageFile(url)
                        if (file.exists()) {
                            val decoded = decodeSemaphore.withPermit {
                                decodeSampledBitmap(file, useRgb565, qMaxDim)
                            }
                            if (decoded != null) {
                                memImages.put(memKey, decoded)
                                flight.deferred.complete(decoded)
                                return@launch
                            }
                        }
                        val bytes = runCatching {
                            httpGetBytes(url, maxBytes = MAX_IMAGE_BYTES)
                        }.getOrNull()
                        if (bytes == null) {
                            flight.deferred.complete(null)
                            return@launch
                        }
                        val decoded = decodeSemaphore.withPermit {
                            decodeSampledBitmap(bytes, useRgb565, qMaxDim)
                        }
                        if (decoded != null) {
                            memImages.put(memKey, decoded)
                        }
                        // Complete waiters before persisting to flash so UI renders immediately.
                        flight.deferred.complete(decoded)
                        if (decoded != null) {
                            diskWriteScope.launch {
                                cache.saveBytes(file, bytes)
                                if (imageSaveCount.incrementAndGet() % TRIM_INTERVAL_SAVES == 0) {
                                    cache.trimImageCacheIfNeeded()
                                }
                            }
                        }
                    } catch (e: CancellationException) {
                        flight.deferred.cancel(e)
                        throw e
                    } catch (t: Throwable) {
                        if (!flight.deferred.isCompleted) flight.deferred.complete(null)
                    } finally {
                        inFlightImages.remove(memKey, flight)
                    }
                }
                return try {
                    flight.deferred.await()
                } catch (e: CancellationException) {
                    if (flight.waiters.decrementAndGet() <= 0) {
                        inFlightImages.remove(memKey, flight)
                        flight.job?.cancel()
                    }
                    throw e
                }
            }
        }
    }
}
