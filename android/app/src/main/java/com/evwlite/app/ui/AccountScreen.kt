package com.evwlite.app.ui

import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import android.widget.Toast
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.scaleIn
import androidx.compose.animation.togetherWith
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.CheckCircle
import androidx.compose.material.icons.rounded.Info
import androidx.compose.material.icons.rounded.Person
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.UpdateState
import com.evwlite.app.model.PortalCatalog
import kotlin.math.roundToInt

private val ProgressTrackColor = Color.White.copy(alpha = 0.12f)
private val ProfileCardBrush = Brush.linearGradient(
    listOf(EvwColors.East.copy(alpha = 0.22f), EvwColors.Surface, EvwColors.West.copy(alpha = 0.22f))
)

private fun appVersionName(context: Context): String = runCatching {
    val pm = context.packageManager
    val info = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
        pm.getPackageInfo(context.packageName, PackageManager.PackageInfoFlags.of(0))
    } else {
        @Suppress("DEPRECATION")
        pm.getPackageInfo(context.packageName, 0)
    }
    info.versionName.orEmpty()
}.getOrDefault("")

@Composable
fun AccountScreen(
    catalog: PortalCatalog,
    prefs: EvwPrefs,
    updateState: UpdateState,
    onCheckUpdates: () -> Unit,
    onDownloadUpdate: () -> Unit,
    onInstallUpdate: () -> Unit,
    onCancelUpdate: () -> Unit,
    onSignIn: () -> Unit,
    onSignOut: () -> Unit,
    onClearCache: () -> Unit
) {
    val context = LocalContext.current
    val uriHandler = LocalUriHandler.current
    val antiSpoilerDefault by prefs.antiSpoilerDefault.collectAsState()
    val autoUpdateCheck by prefs.autoUpdateCheck.collectAsState()
    val version = remember { appVersionName(context) }
    var confirmSignOut by remember { mutableStateOf(false) }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(EvwColors.Bg)
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 16.dp, vertical = 12.dp),
        verticalArrangement = Arrangement.spacedBy(18.dp)
    ) {
        EvwScreenHeader(title = "Compte", subtitle = "Session EVW Sports & préférences")

        ProfileCard(
            catalog = catalog,
            onSignIn = onSignIn,
            onSignOut = { confirmSignOut = true }
        )

        SettingsGroup(title = "Préférences") {
            SettingsRow(
                icon = AppIcons.Shield,
                iconTint = EvwColors.SuccessBright,
                title = "Anti-spoiler par défaut",
                subtitle = "Masquer les vainqueurs à l'ouverture de Résultats",
                onClick = { prefs.setAntiSpoilerDefault(!antiSpoilerDefault) },
                trailing = {
                    Switch(
                        checked = antiSpoilerDefault,
                        onCheckedChange = { prefs.setAntiSpoilerDefault(it) },
                        colors = evwSwitchColors()
                    )
                }
            )
            EvwDivider(Modifier.padding(start = 56.dp))
            SettingsRow(
                icon = AppIcons.SystemUpdate,
                iconTint = EvwColors.EastBright,
                title = "Mises à jour automatiques",
                subtitle = "Vérifier automatiquement les nouvelles versions sur GitHub",
                onClick = { prefs.setAutoUpdateCheck(!autoUpdateCheck) },
                trailing = {
                    Switch(
                        checked = autoUpdateCheck,
                        onCheckedChange = { prefs.setAutoUpdateCheck(it) },
                        colors = evwSwitchColors()
                    )
                }
            )
        }

        SettingsGroup(title = "Mises à jour") {
            val (updTitle, updSub, updClick) = when (updateState) {
                is UpdateState.Idle -> Triple(
                    "Vérifier les mises à jour",
                    if (version.isNotEmpty()) "Version actuelle : v$version" else "GitHub Releases (SHA-256)",
                    onCheckUpdates
                )
                is UpdateState.Checking -> Triple(
                    "Vérification en cours…",
                    "Recherche d'une nouvelle release sur GitHub",
                    null
                )
                is UpdateState.UpToDate -> Triple(
                    "EVWLite est à jour",
                    "Version v${updateState.currentVersion} · Appuyer pour revérifier",
                    onCheckUpdates
                )
                is UpdateState.Available -> Triple(
                    "Mettre à jour vers v${updateState.release.version}",
                    "Téléchargement direct et vérification SHA-256",
                    onDownloadUpdate
                )
                is UpdateState.Downloading -> Triple(
                    "Téléchargement v${updateState.release.version} (${(updateState.progress * 100f).roundToInt()} %)",
                    "Appuyer pour annuler",
                    onCancelUpdate
                )
                is UpdateState.Verifying -> Triple(
                    "Vérification SHA-256…",
                    "Contrôle d'intégrité de l'APK",
                    null
                )
                is UpdateState.ReadyToInstall -> Triple(
                    "Installer EVWLite v${updateState.release.version}",
                    if (updateState.awaitingUnknownSourcesPermission) {
                        "Autorise les sources inconnues puis appuie ici"
                    } else {
                        "APK vérifié — prêt à installer"
                    },
                    onInstallUpdate
                )
                is UpdateState.Error -> Triple(
                    "Réessayer la mise à jour",
                    updateState.message,
                    if (updateState.release != null) onDownloadUpdate else onCheckUpdates
                )
            }
            val isReady = updateState is UpdateState.ReadyToInstall
            val isAvailable = updateState is UpdateState.Available
            val readyTint by animateColorAsState(
                targetValue = if (isReady || isAvailable) EvwColors.SuccessBright else EvwColors.EastBright,
                animationSpec = tween(260),
                label = "updateIconTint"
            )
            val readyScale by animateFloatAsState(
                targetValue = if (isReady) 1.08f else 1f,
                animationSpec = spring(
                    dampingRatio = Spring.DampingRatioMediumBouncy,
                    stiffness = Spring.StiffnessMedium
                ),
                label = "updateReadyScale"
            )
            SettingsRow(
                icon = if (isReady) Icons.Rounded.CheckCircle else AppIcons.SystemUpdate,
                iconTint = readyTint,
                iconScale = readyScale,
                title = updTitle,
                subtitle = updSub,
                titleColor = if (isReady) EvwColors.SuccessBright else EvwColors.Text,
                rowBgTint = if (isReady) EvwColors.Success.copy(alpha = 0.08f) else Color.Transparent,
                trailing = if (isReady) {
                    {
                        AnimatedContent(
                            targetState = updateState.release.version,
                            transitionSpec = {
                                (scaleIn(spring(dampingRatio = Spring.DampingRatioMediumBouncy)) + fadeIn(tween(220))) togetherWith
                                    fadeOut(tween(120))
                            },
                            label = "updateReadyBadge"
                        ) { _ ->
                            EvwBadge(
                                text = "Prêt",
                                container = EvwColors.SuccessContainer,
                                content = EvwColors.SuccessBright
                            )
                        }
                    }
                } else null,
                onClick = updClick
            )
            if (updateState is UpdateState.Downloading || updateState is UpdateState.Verifying) {
                val barMod = Modifier
                    .fillMaxWidth()
                    .padding(start = 56.dp, end = 14.dp, bottom = 12.dp)
                    .height(4.dp)
                    .clip(EvwPillShape)
                if (updateState is UpdateState.Downloading) {
                    LinearProgressIndicator(
                        progress = { updateState.progress },
                        modifier = barMod,
                        color = EvwColors.EastBright,
                        trackColor = ProgressTrackColor
                    )
                } else {
                    LinearProgressIndicator(
                        modifier = barMod,
                        color = EvwColors.EastBright,
                        trackColor = ProgressTrackColor
                    )
                }
            }
        }

        SettingsGroup(title = "Maintenance") {
            SettingsRow(
                icon = AppIcons.DeleteSweep,
                iconTint = EvwColors.EastBright,
                title = "Vider le cache",
                subtitle = "Libère de l'espace — la connexion est conservée",
                onClick = {
                    onClearCache()
                    Toast.makeText(context, "Cache vidé", Toast.LENGTH_SHORT).show()
                }
            )
            if (catalog.loggedIn) {
                EvwDivider(Modifier.padding(start = 56.dp))
                SettingsRow(
                    icon = AppIcons.Logout,
                    iconTint = EvwColors.WestBright,
                    title = "Déconnexion complète",
                    titleColor = EvwColors.WestBright,
                    subtitle = "Supprime les cookies et la session",
                    onClick = { confirmSignOut = true }
                )
            }
        }

        SettingsGroup(title = "À propos") {
            SettingsRow(
                icon = Icons.Rounded.Info,
                iconTint = EvwColors.TextSecondary,
                title = "EVWLite",
                subtitle = if (version.isNotEmpty()) "Version $version · client natif léger" else "Client natif léger",
                onClick = null
            )
            EvwDivider(Modifier.padding(start = 56.dp))
            SettingsRow(
                icon = AppIcons.OpenInNew,
                iconTint = EvwColors.TextSecondary,
                title = "Site officiel EVW Sports",
                subtitle = "evwsports.com",
                onClick = { runCatching { uriHandler.openUri("https://evwsports.com/") } }
            )
            EvwDivider(Modifier.padding(start = 56.dp))
            SettingsRow(
                icon = AppIcons.OpenInNew,
                iconTint = EvwColors.TextSecondary,
                title = "EVW Sports (PPV)",
                subtitle = "live.evwsports.com",
                onClick = { runCatching { uriHandler.openUri("https://live.evwsports.com/") } }
            )
        }

        Text(
            text = "Application non officielle. Contenus © East vs West / EVW Sports.",
            fontSize = 11.sp,
            color = EvwColors.MutedDim,
            modifier = Modifier.padding(horizontal = 4.dp, vertical = 4.dp)
        )
    }

    if (confirmSignOut) {
        AlertDialog(
            onDismissRequest = { confirmSignOut = false },
            shape = EvwHeroShape,
            containerColor = EvwColors.SurfaceHi,
            title = { Text("Se déconnecter ?", fontWeight = FontWeight.Black, fontStyle = FontStyle.Italic, color = EvwColors.Text) },
            text = {
                Text(
                    "Les cookies et la session EVW Sports seront supprimés de cet appareil.",
                    color = EvwColors.TextSecondary
                )
            },
            confirmButton = {
                TextButton(onClick = {
                    confirmSignOut = false
                    onSignOut()
                }) { Text("Déconnexion", color = EvwColors.WestBright, fontWeight = FontWeight.Bold) }
            },
            dismissButton = {
                TextButton(onClick = { confirmSignOut = false }) { Text("Annuler", color = EvwColors.TextSecondary) }
            }
        )
    }
}

@Composable
private fun ProfileCard(
    catalog: PortalCatalog,
    onSignIn: () -> Unit,
    onSignOut: () -> Unit
) {
    val (statusLabel, statusColor) = when {
        catalog.loggedIn -> "Connecté" to EvwColors.SuccessBright
        !catalog.authKnown -> "Vérification…" to EvwColors.Muted
        else -> "Non connecté" to EvwColors.Muted
    }
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(EvwHeroShape)
            .background(ProfileCardBrush)
            .border(1.dp, EvwSpecularBorderGradient, EvwHeroShape)
            .padding(16.dp)
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier
                    .size(58.dp)
                    .clip(CircleShape)
                    .background(EvwSignatureGradient)
                    .padding(2.dp)
                    .clip(CircleShape)
                    .background(EvwColors.Surface)
            ) {
                Icon(Icons.Rounded.Person, contentDescription = null, tint = EvwColors.Text, modifier = Modifier.size(30.dp))
            }
            Spacer(Modifier.width(14.dp))
            Column(Modifier.weight(1f)) {
                Text(
                    text = "COMPTE EVW SPORTS",
                    style = EvwSectionTitleStyle,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
                Spacer(Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Box(Modifier.size(8.dp).clip(CircleShape).background(statusColor))
                    Text(statusLabel, fontSize = 13.sp, fontWeight = FontWeight.Bold, color = statusColor)
                }
            }
        }
        Spacer(Modifier.height(14.dp))
        Text(
            text = if (catalog.loggedIn) {
                "Tes PPV et replays achetés sont accessibles depuis l'Accueil."
            } else {
                "Connecte-toi pour regarder les PPV en direct et tes replays."
            },
            fontSize = 12.sp,
            lineHeight = 17.sp,
            color = EvwColors.TextSecondary
        )
        Spacer(Modifier.height(14.dp))
        if (catalog.loggedIn) {
            EvwGlassButton(
                text = "Se déconnecter",
                icon = AppIcons.Logout,
                onClick = onSignOut,
                modifier = Modifier.fillMaxWidth()
            )
        } else {
            EvwPrimaryButton(
                text = "Se connecter",
                icon = AppIcons.Login,
                onClick = onSignIn,
                modifier = Modifier.fillMaxWidth(),
                contentPadding = PaddingValues(vertical = 12.dp)
            )
        }
    }
}

@Composable
private fun SettingsGroup(title: String, content: @Composable ColumnScope.() -> Unit) {
    Column {
        EvwSectionTitle(title = title)
        Spacer(Modifier.height(8.dp))
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(EvwCardShape)
                .background(EvwColors.Surface)
                .border(1.dp, EvwSpecularBorderGradient, EvwCardShape),
            content = content
        )
    }
}

@Composable
private fun SettingsRow(
    icon: ImageVector,
    iconTint: Color,
    title: String,
    subtitle: String?,
    onClick: (() -> Unit)?,
    titleColor: Color = EvwColors.Text,
    iconScale: Float = 1f,
    rowBgTint: Color = Color.Transparent,
    trailing: (@Composable () -> Unit)? = null
) {
    val bgTint by animateColorAsState(
        targetValue = rowBgTint,
        animationSpec = tween(240),
        label = "settingsRowBg"
    )
    Row(
        verticalAlignment = Alignment.CenterVertically,
        modifier = Modifier
            .fillMaxWidth()
            .background(bgTint)
            .then(
                if (onClick != null) {
                    Modifier.evwPressClickable(pressedScale = 0.985f, haptic = true, onClick = onClick)
                } else Modifier
            )
            .padding(horizontal = 14.dp, vertical = 12.dp)
    ) {
        Box(
            contentAlignment = Alignment.Center,
            modifier = Modifier
                .size(30.dp)
                .graphicsLayer {
                    scaleX = iconScale
                    scaleY = iconScale
                }
                .clip(EvwButtonShape)
                .background(iconTint.copy(alpha = 0.14f))
        ) {
            Icon(icon, contentDescription = null, tint = iconTint, modifier = Modifier.size(18.dp))
        }
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Text(title, fontSize = 14.sp, fontWeight = FontWeight.Bold, color = titleColor)
            if (!subtitle.isNullOrEmpty()) {
                Text(subtitle, fontSize = 12.sp, color = EvwColors.Muted, lineHeight = 16.sp)
            }
        }
        if (trailing != null) {
            Spacer(Modifier.width(8.dp))
            trailing()
        } else if (onClick != null) {
            Spacer(Modifier.width(8.dp))
            Icon(
                imageVector = AppIcons.ChevronRight,
                contentDescription = null,
                tint = EvwColors.MutedDim,
                modifier = Modifier.size(18.dp)
            )
        }
    }
}
