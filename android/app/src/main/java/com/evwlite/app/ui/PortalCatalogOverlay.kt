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
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.AccountCircle
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.Refresh
import androidx.compose.material.icons.rounded.Search
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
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
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.EvwRepository
import com.evwlite.app.model.Matchup
import com.evwlite.app.model.PortalCatalog
import com.evwlite.app.model.PortalSection
import com.evwlite.app.model.PortalTile
import kotlinx.coroutines.delay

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

private val SignInBannerBrush = Brush.horizontalGradient(
    listOf(EvwColors.WestContainer, EvwColors.Surface)
)

@Immutable
internal data class FilteredCatalogSection(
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
                                icon = AppIcons.CloudOff,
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
                            icon = AppIcons.SearchOff,
                            title = "Aucun résultat",
                            message = "Aucun PPV ni replay ne correspond à « $trimmedQuery ».",
                            actionLabel = "Effacer la recherche",
                            onAction = { query = "" }
                        )
                    }
                }
            }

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
internal fun TileStatusBadge(tile: PortalTile, modifier: Modifier = Modifier, showReplay: Boolean = false) {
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
