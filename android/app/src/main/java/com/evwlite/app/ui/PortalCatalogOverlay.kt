package com.evwlite.app.ui

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.expandVertically
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.shrinkVertically
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AccountCircle
import androidx.compose.material.icons.rounded.CloudOff
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.PlayArrow
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material.icons.rounded.SearchOff
import androidx.compose.material.icons.rounded.SportsMma
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.Immutable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import kotlinx.coroutines.delay
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.RectangleShape
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.EventDetail
import com.evwlite.app.model.MatchTier
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.PortalCatalog
import com.evwlite.app.model.PortalSection
import com.evwlite.app.model.PortalTile
import com.evwlite.app.model.includedMatchupsForTile
import com.evwlite.app.model.portalTileTier
import com.evwlite.app.model.tier

internal enum class TileStatus { LIVE, UPCOMING, REPLAY }

private val LIVE_WORD_RE = Regex("""(?i)\b(live now|en direct|live|direct)\b""")

internal fun portalTileStatus(tile: PortalTile): TileStatus = when {
    tile.duration.isNotEmpty() -> TileStatus.REPLAY
    LIVE_WORD_RE.containsMatchIn(tile.subtitle) || LIVE_WORD_RE.containsMatchIn(tile.title) -> TileStatus.LIVE
    else -> TileStatus.UPCOMING
}

/** DIRECT first, then À VENIR, otherwise the latest replay (first in portal order). */
internal fun pickFeaturedTile(sections: List<PortalSection>): PortalTile? {
    val all = sections.flatMap { it.tiles }
    return all.firstOrNull { portalTileStatus(it) == TileStatus.LIVE }
        ?: all.firstOrNull { portalTileStatus(it) == TileStatus.UPCOMING }
        ?: all.firstOrNull()
}

private val HeroScrimBrush = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x6606080C),
        0.30f to Color.Transparent,
        0.62f to EvwColors.Bg.copy(alpha = 0.55f),
        1.0f to EvwColors.Bg
    )
)

private val SignInBannerBrush = Brush.horizontalGradient(
    listOf(EvwColors.WestContainer, EvwColors.Surface)
)

private val TileBottomScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color.Transparent,
        0.55f to Color.Transparent,
        1.0f to Color(0xB806080C)
    )
)

private val PosterTopScrim = Brush.verticalGradient(
    colorStops = arrayOf(
        0.0f to Color(0x9906080C),
        0.38f to Color.Transparent
    )
)

@Immutable
private data class FilteredCatalogSection(
    val section: PortalSection,
    val tiles: List<PortalTile>
)

@Composable
internal fun NativeCatalogOverlay(
    catalog: PortalCatalog,
    repo: EvwRepository,
    vm: EvwViewModel,
    onPlayTile: (PortalTile) -> Unit,
    onSignIn: () -> Unit,
    onRefresh: () -> Unit,
    onOpenFightCard: () -> Unit,
    onOpenAccount: () -> Unit,
    listState: LazyListState = rememberLazyListState()
) {
    val fightCard by vm.selectedEventDetail.collectAsState()
    val fightCardLoading by vm.eventDetailLoading.collectAsState()
    var query by rememberSaveable { mutableStateOf("") }
    var debouncedQuery by remember { mutableStateOf(query) }
    LaunchedEffect(query) {
        if (query.isBlank()) {
            debouncedQuery = ""
        } else {
            delay(120)
            debouncedQuery = query
        }
    }
    var searchOpen by rememberSaveable { mutableStateOf(false) }
    var zoomedMatchup by remember { mutableStateOf<Matchup?>(null) }

    val trimmedQuery = debouncedQuery.trim()
    val filteredSections = remember(catalog.sections, trimmedQuery) {
        catalog.sections.mapNotNull { sec ->
            val tiles = if (trimmedQuery.isEmpty()) {
                sec.tiles
            } else {
                sec.tiles.filter {
                    it.title.contains(trimmedQuery, ignoreCase = true) ||
                        it.subtitle.contains(trimmedQuery, ignoreCase = true)
                }
            }
            if (tiles.isNotEmpty()) FilteredCatalogSection(sec, tiles) else null
        }
    }
    val keyedSections = remember(filteredSections) {
        val titleCounts = mutableMapOf<String, Int>()
        filteredSections.map { entry ->
            val title = entry.section.title
            val seen = titleCounts.getOrDefault(title, 0)
            titleCounts[title] = seen + 1
            val stableKey = if (seen == 0) "sec_$title" else "sec_${title}#$seen"
            stableKey to entry
        }
    }
    val featured = remember(catalog.sections) { pickFeaturedTile(catalog.sections) }
    val isSearching = trimmedQuery.isNotEmpty()

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
    ) {
        // ── Header ──
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(start = 16.dp, end = 8.dp, top = 8.dp, bottom = 6.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            EvwBrandMark(modifier = Modifier.weight(1f))
            IconButton(onClick = {
                searchOpen = !searchOpen
                if (!searchOpen) query = ""
            }) {
                Icon(
                    imageVector = if (searchOpen) Icons.Rounded.Close else Icons.Rounded.Search,
                    contentDescription = if (searchOpen) "Fermer la recherche" else "Rechercher",
                    tint = if (searchOpen) EvwColors.Text else EvwColors.TextSecondary
                )
            }
            IconButton(onClick = onRefresh) {
                Icon(Icons.Rounded.Refresh, contentDescription = "Actualiser le catalogue", tint = EvwColors.TextSecondary)
            }
            AccountChip(
                loggedIn = catalog.loggedIn,
                authKnown = catalog.authKnown,
                onClick = if (catalog.loggedIn || !catalog.authKnown) onOpenAccount else onSignIn
            )
        }

        AnimatedVisibility(
            visible = searchOpen,
            enter = expandVertically() + fadeIn(),
            exit = shrinkVertically() + fadeOut()
        ) {
            EvwSearchBar(
                query = query,
                onQueryChange = { query = it },
                placeholder = "Rechercher un PPV ou replay…",
                modifier = Modifier.padding(horizontal = 16.dp, vertical = 4.dp)
            )
        }

        LazyColumn(
            state = listState,
            contentPadding = PaddingValues(bottom = 24.dp),
            verticalArrangement = Arrangement.spacedBy(18.dp),
            modifier = Modifier.fillMaxSize()
        ) {
            if (!isSearching) {
                // ── Hero ──
                item(key = "hero", contentType = "hero") {
                    when {
                        featured != null -> HomeHero(
                            tile = featured,
                            fightCard = fightCard,
                            repo = repo,
                            onPlay = { onPlayTile(featured) },
                            onOpenFightCard = onOpenFightCard
                        )
                        catalog.loading -> HeroSkeleton()
                        else -> Box(Modifier.padding(horizontal = 4.dp, vertical = 8.dp)) {
                            EvwStateCard(
                                icon = Icons.Rounded.CloudOff,
                                title = "Catalogue indisponible",
                                message = "Aucun PPV ni replay n'a pu être chargé pour le moment.",
                                actionLabel = "Actualiser",
                                onAction = onRefresh
                            )
                        }
                    }
                }

                if (catalog.authKnown && !catalog.loggedIn) {
                    item(key = "auth_banner", contentType = "auth_banner") {
                        SignInBanner(onSignIn = onSignIn)
                    }
                }

                // ── Fight card row ──
                item(key = "fight_card_row", contentType = "fight_card_row") {
                    FightCardRow(
                        detail = fightCard,
                        loading = fightCardLoading,
                        repo = repo,
                        onSeeAll = onOpenFightCard,
                        onPosterClick = { zoomedMatchup = it }
                    )
                }
            }

            if (isSearching && filteredSections.isEmpty()) {
                item(key = "search_empty", contentType = "search_empty") {
                    Box(Modifier.padding(horizontal = 4.dp, vertical = 24.dp)) {
                        EvwStateCard(
                            icon = Icons.Rounded.SearchOff,
                            title = "Aucun résultat",
                            message = "Aucun PPV ni replay ne correspond à « $trimmedQuery ».",
                            actionLabel = "Effacer la recherche",
                            onAction = { query = "" }
                        )
                    }
                }
            }

            // ── One row per portal section ──
            items(
                items = keyedSections,
                key = { it.first },
                contentType = { "portal_section" }
            ) { (_, entry) ->
                PortalSectionRow(entry = entry, fightCard = fightCard, repo = repo, onPlayTile = onPlayTile)
            }

            if (!isSearching && catalog.sections.isEmpty() && catalog.loading) {
                item(key = "rows_skeleton", contentType = "rows_skeleton") { RowSkeleton() }
            }
        }
    }

    zoomedMatchup?.let { mu ->
        MatchupZoomDialog(matchup = mu, repo = repo, onDismiss = { zoomedMatchup = null })
    }
}

@Composable
private fun AccountChip(loggedIn: Boolean, authKnown: Boolean, onClick: () -> Unit) {
    if (loggedIn) {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(6.dp),
            modifier = Modifier
                .padding(start = 4.dp)
                .clip(EvwPillShape)
                .background(EvwColors.SuccessContainer)
                .border(1.dp, EvwColors.Success.copy(alpha = 0.5f), EvwPillShape)
                .evwPressClickable(onClick = onClick)
                .padding(horizontal = 10.dp, vertical = 6.dp)
        ) {
            Box(Modifier.size(7.dp).clip(CircleShape).background(EvwColors.SuccessBright))
            Text("Compte", color = EvwColors.SuccessBright, fontSize = 12.sp, fontWeight = FontWeight.Bold)
        }
    } else {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(5.dp),
            modifier = Modifier
                .padding(start = 4.dp)
                .clip(EvwPillShape)
                .background(if (authKnown) EvwColors.West else EvwColors.SurfaceAlt)
                .evwPressClickable(onClick = onClick)
                .padding(horizontal = 11.dp, vertical = 6.dp)
        ) {
            Icon(Icons.Rounded.AccountCircle, contentDescription = null, tint = Color.White, modifier = Modifier.size(15.dp))
            Text(
                if (authKnown) "Connexion" else "Compte",
                color = Color.White,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold
            )
        }
    }
}

@Composable
private fun TileStatusBadge(tile: PortalTile, modifier: Modifier = Modifier, showReplay: Boolean = false) {
    when (portalTileStatus(tile)) {
        TileStatus.LIVE -> EvwLiveBadge(modifier)
        TileStatus.UPCOMING -> EvwUpcomingBadge(modifier)
        TileStatus.REPLAY -> if (showReplay) {
            EvwBadge(
                text = "Replay · ${tile.duration}",
                container = Color.Black.copy(alpha = 0.72f),
                content = Color.White,
                border = Color.White.copy(alpha = 0.18f),
                modifier = modifier
            )
        }
    }
}

@Composable
private fun HomeHero(
    tile: PortalTile,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onPlay: () -> Unit,
    onOpenFightCard: () -> Unit
) {
    val cleanSub = remember(tile.subtitle) { cleanDateSubtitle(tile.subtitle) }
    val status = remember(tile.duration, tile.title, tile.subtitle) { portalTileStatus(tile) }
    val tileTier = remember(tile.title) { portalTileTier(tile.title) }
    val included = remember(tile.title, fightCard) { includedMatchupsForTile(tile.title, fightCard) }

    BoxWithConstraints(modifier = Modifier.fillMaxWidth()) {
        val imageHeight = maxWidth * 9f / 16f
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .height(imageHeight)
                .evwPressClickable(pressedScale = 0.99f, onClick = onPlay)
        ) {
            EvwAsyncImage(
                url = tile.thumbnailUrl,
                contentDescription = tile.title,
                repo = repo,
                maxDim = 1080,
                showMonogram = true,
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
            Box(Modifier.fillMaxSize().background(HeroScrimBrush))
            if (tile.progress > 0f) {
                EvwFlushProgressBar(progress = tile.progress, modifier = Modifier.align(Alignment.BottomStart))
            }
        }
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(top = (imageHeight - 64.dp).coerceAtLeast(0.dp))
                .padding(horizontal = 16.dp)
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                TileStatusBadge(tile = tile, showReplay = true)
                tileTier?.let { EvwTierBadge(it) }
            }
            Spacer(Modifier.height(8.dp))
            Text(
                text = tile.title,
                style = EvwHeroTitleStyle,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis
            )
            if (cleanSub.isNotEmpty()) {
                Spacer(Modifier.height(4.dp))
                Text(
                    text = cleanSub,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.Bold,
                    color = EvwColors.Gold,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }
            included?.let { (tier, list) ->
                Spacer(Modifier.height(8.dp))
                Text(
                    text = buildAnnotatedString {
                        withStyle(SpanStyle(color = tierAccentColor(tier), fontWeight = FontWeight.ExtraBold)) {
                            append("Inclut ${matchupCountLabel(list.size)} : ")
                        }
                        append(list.joinToString(" · ") { it.title })
                    },
                    fontSize = 12.sp,
                    lineHeight = 16.sp,
                    color = EvwColors.TextSecondary,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis
                )
            }
            Spacer(Modifier.height(14.dp))
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxWidth()) {
                val ctaLabel = when {
                    status == TileStatus.UPCOMING -> "Voir l'événement"
                    status == TileStatus.REPLAY && tile.progress > 0.02f -> "Reprendre"
                    else -> "Regarder"
                }
                EvwPrimaryButton(
                    text = ctaLabel,
                    icon = Icons.Rounded.PlayArrow,
                    onClick = onPlay,
                    modifier = Modifier.weight(1f)
                )
                EvwGlassButton(
                    text = "Combats",
                    icon = Icons.Rounded.SportsMma,
                    onClick = onOpenFightCard,
                    modifier = Modifier.weight(1f)
                )
            }
        }
    }
}

@Composable
private fun SignInBanner(onSignIn: () -> Unit) {
    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = Modifier
            .padding(horizontal = 16.dp)
            .fillMaxWidth()
            .height(IntrinsicSize.Min)
            .clip(EvwCardShape)
            .background(SignInBannerBrush)
            .border(1.dp, EvwColors.West.copy(alpha = 0.45f), EvwCardShape)
    ) {
        Box(Modifier.width(4.dp).fillMaxHeight().background(EvwColors.West))
        Column(
            modifier = Modifier
                .weight(1f)
                .padding(horizontal = 12.dp, vertical = 10.dp)
        ) {
            Text(
                "CONNECTE-TOI",
                style = EvwBadgeTextStyle.copy(fontSize = 11.sp),
                color = EvwColors.WestBright
            )
            Spacer(Modifier.height(2.dp))
            Text(
                "Accède à tes PPV & replays EVW Sports.",
                color = EvwColors.Text,
                fontSize = 12.sp,
                lineHeight = 16.sp
            )
        }
        EvwPrimaryButton(
            text = "Se connecter",
            onClick = onSignIn,
            contentPadding = PaddingValues(horizontal = 12.dp, vertical = 8.dp),
            modifier = Modifier.padding(end = 10.dp)
        )
    }
}

@Composable
private fun FightCardRow(
    detail: EventDetail?,
    loading: Boolean,
    repo: EvwRepository,
    onSeeAll: () -> Unit,
    onPosterClick: (Matchup) -> Unit
) {
    val subtitle = remember(detail?.title, detail?.dateLine) {
        val d = detail ?: return@remember null
        listOf(d.title, cleanDateSubtitle(d.dateLine)).filter { it.isNotBlank() }.joinToString(" · ")
    }
    Column(modifier = Modifier.fillMaxWidth()) {
        EvwSectionTitle(
            title = "Carte des combats",
            subtitle = subtitle,
            actionLabel = "Tout voir",
            onAction = onSeeAll,
            modifier = Modifier.padding(start = 16.dp, end = 8.dp)
        )
        Spacer(Modifier.height(10.dp))
        val matchups = detail?.matchups.orEmpty()
        if (matchups.isEmpty()) {
            if (loading || detail == null) {
                LazyRow(
                    contentPadding = PaddingValues(horizontal = 16.dp),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                    userScrollEnabled = false
                ) {
                    items(4) {
                        EvwSkeletonBox(Modifier.width(128.dp).aspectRatio(0.8f), shape = EvwCardShape)
                    }
                }
            } else {
                Text(
                    "Les affiches de cet événement n'ont pas encore été publiées.",
                    style = MaterialTheme.typography.bodySmall,
                    modifier = Modifier.padding(horizontal = 16.dp)
                )
            }
        } else {
            val groups = remember(matchups) { matchups.groupBy { it.tier }.toList() }
            LazyRow(
                contentPadding = PaddingValues(horizontal = 16.dp),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                groups.forEachIndexed { gIdx, (tier, list) ->
                    item(key = "tiersep_${detail?.id}_${gIdx}_${tier.name}", contentType = "tier_sep") {
                        TierSeparatorCard(tier = tier, count = list.size, onClick = onSeeAll)
                    }
                    itemsIndexed(
                        items = list,
                        key = { idx, mu -> "mu_${detail?.id}_${gIdx}_${idx}_${mu.imageUrl}" },
                        contentType = { _, _ -> "matchup_poster" }
                    ) { _, mu ->
                        Column(
                            modifier = Modifier
                                .width(128.dp)
                                .evwPressClickable { onPosterClick(mu) }
                        ) {
                            Box(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .aspectRatio(0.8f)
                                    .clip(EvwCardShape)
                                    .border(1.dp, EvwColors.Border, EvwCardShape)
                            ) {
                                EvwAsyncImage(
                                    url = mu.imageUrl,
                                    contentDescription = mu.title,
                                    repo = repo,
                                    maxDim = 480,
                                    showMonogram = true,
                                    contentScale = ContentScale.Crop,
                                    modifier = Modifier.fillMaxSize()
                                )
                                Box(Modifier.fillMaxSize().background(PosterTopScrim))
                                EvwTierBadge(tier, modifier = Modifier.align(Alignment.TopStart).padding(6.dp))
                            }
                            Spacer(Modifier.height(6.dp))
                            Text(
                                text = mu.title,
                                fontSize = 11.sp,
                                lineHeight = 14.sp,
                                fontWeight = FontWeight.Bold,
                                color = EvwColors.TextSecondary,
                                textAlign = TextAlign.Start,
                                minLines = 2,
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis
                            )
                        }
                    }
                }
            }
        }
    }
}

/** Small card opening each tier group in the home fight-card row. */
@Composable
private fun TierSeparatorCard(tier: MatchTier, count: Int, onClick: () -> Unit) {
    val tierBrush = remember(tier) {
        Brush.verticalGradient(listOf(tierContainerColor(tier).copy(alpha = 0.28f), EvwColors.Surface))
    }
    Column(
        verticalArrangement = Arrangement.SpaceBetween,
        modifier = Modifier
            .width(124.dp)
            .height(160.dp)
            .clip(EvwCardShape)
            .background(tierBrush)
            .border(1.dp, tierAccentColor(tier).copy(alpha = 0.45f), EvwCardShape)
            .evwPressClickable(onClick = onClick)
            .padding(10.dp)
    ) {
        EvwTierBadge(tier)
        Column {
            Text(
                text = tier.labelFr.uppercase(),
                style = EvwSectionTitleStyle.copy(fontSize = 12.sp, lineHeight = 15.sp, letterSpacing = 0.3.sp),
                maxLines = 3,
                overflow = TextOverflow.Ellipsis
            )
            Spacer(Modifier.height(4.dp))
            Text(
                text = matchupCountLabel(count),
                fontSize = 11.sp,
                fontWeight = FontWeight.Bold,
                color = tierAccentColor(tier)
            )
        }
    }
}

@Composable
private fun PortalSectionRow(
    entry: FilteredCatalogSection,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onPlayTile: (PortalTile) -> Unit
) {
    Column(modifier = Modifier.fillMaxWidth()) {
        EvwSectionTitle(
            title = entry.section.title,
            count = entry.tiles.size,
            modifier = Modifier.padding(horizontal = 16.dp)
        )
        Spacer(Modifier.height(10.dp))
        LazyRow(
            contentPadding = PaddingValues(horizontal = 16.dp),
            horizontalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            items(
                items = entry.tiles,
                key = { "t_${it.sectionIdx}_${it.tileIdx}_${it.title}" },
                contentType = { "portal_tile" }
            ) { tile ->
                PortalTileCard(tile = tile, fightCard = fightCard, repo = repo, onClick = { onPlayTile(tile) })
            }
        }
    }
}

@Composable
private fun PortalTileCard(
    tile: PortalTile,
    fightCard: EventDetail?,
    repo: EvwRepository,
    onClick: () -> Unit
) {
    val cleanSub = remember(tile.subtitle) { cleanDateSubtitle(tile.subtitle) }
    val status = remember(tile.duration, tile.title, tile.subtitle) { portalTileStatus(tile) }
    val tileTier = remember(tile.title) { portalTileTier(tile.title) }
    val included = remember(tile.title, fightCard) { includedMatchupsForTile(tile.title, fightCard) }
    val cardBorderColor = if (status == TileStatus.LIVE) EvwColors.West.copy(alpha = 0.55f) else EvwColors.Border
    Column(
        modifier = Modifier
            .width(236.dp)
            .clip(EvwCardShape)
            .background(EvwColors.Surface)
            .border(1.dp, cardBorderColor, EvwCardShape)
            .evwPressClickable(onClick = onClick)
    ) {
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(16f / 9f)
        ) {
            EvwAsyncImage(
                url = tile.thumbnailUrl,
                contentDescription = tile.title,
                repo = repo,
                maxDim = 480,
                showMonogram = true,
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
            Box(Modifier.fillMaxSize().background(TileBottomScrim))
            if (tile.duration.isNotEmpty()) {
                Text(
                    text = tile.duration,
                    color = Color.White,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.ExtraBold,
                    modifier = Modifier
                        .align(Alignment.BottomEnd)
                        .padding(end = 6.dp, bottom = if (tile.progress > 0f) 9.dp else 6.dp)
                        .clip(EvwBadgeShape)
                        .background(Color.Black.copy(alpha = 0.80f))
                        .padding(horizontal = 6.dp, vertical = 2.dp)
                )
            } else {
                TileStatusBadge(tile = tile, modifier = Modifier.align(Alignment.TopStart).padding(7.dp))
            }
            if (tileTier != null) {
                EvwTierBadge(tileTier, modifier = Modifier.align(Alignment.TopEnd).padding(7.dp))
            }
            if (tile.progress > 0f) {
                EvwFlushProgressBar(progress = tile.progress, modifier = Modifier.align(Alignment.BottomStart))
            }
        }
        Column(modifier = Modifier.padding(horizontal = 10.dp, vertical = 9.dp)) {
            Text(
                text = tile.title,
                fontSize = 13.sp,
                lineHeight = 17.sp,
                fontWeight = FontWeight.Bold,
                color = EvwColors.Text,
                minLines = 2,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis
            )
            Spacer(Modifier.height(3.dp))
            Text(
                text = cleanSub.ifEmpty { " " },
                fontSize = 11.sp,
                fontWeight = FontWeight.Medium,
                color = EvwColors.Muted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            included?.let { (tier, list) ->
                Spacer(Modifier.height(3.dp))
                Text(
                    text = "${matchupCountLabel(list.size)} inclus",
                    fontSize = 11.sp,
                    fontWeight = FontWeight.ExtraBold,
                    color = tierAccentColor(tier),
                    maxLines = 1
                )
            }
        }
    }
}

@Composable
private fun HeroSkeleton() {
    Column {
        EvwSkeletonBox(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(16f / 9f),
            shape = RectangleShape
        )
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            EvwSkeletonBox(Modifier.fillMaxWidth(0.7f).height(24.dp), shape = EvwBadgeShape)
            EvwSkeletonBox(Modifier.fillMaxWidth(0.4f).height(14.dp), shape = EvwBadgeShape)
            EvwSkeletonBox(Modifier.fillMaxWidth().height(42.dp), shape = EvwButtonShape)
        }
    }
}

@Composable
private fun RowSkeleton() {
    Column(Modifier.padding(horizontal = 16.dp)) {
        EvwSkeletonBox(Modifier.fillMaxWidth(0.4f).height(16.dp), shape = EvwBadgeShape)
        Spacer(Modifier.height(10.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            repeat(2) {
                EvwSkeletonBox(Modifier.width(236.dp).aspectRatio(16f / 9f), shape = EvwCardShape)
            }
        }
    }
}
