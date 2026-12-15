package com.evwlite.app.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.rounded.Close
import androidx.compose.material.icons.rounded.SystemUpdate
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.evwlite.app.data.UpdateState
import kotlin.math.roundToInt

private val UpdateBannerBrush = Brush.horizontalGradient(
    listOf(Color(0xFF101A32), Color(0xFF121722), Color(0xFF2A1019))
)

@Composable
fun UpdateBanner(
    state: UpdateState,
    dismissed: Boolean,
    onDownload: () -> Unit,
    onInstall: () -> Unit,
    onCancel: () -> Unit,
    onDismiss: () -> Unit,
    modifier: Modifier = Modifier
) {
    if (dismissed) return
    val visible = when (state) {
        is UpdateState.Available,
        is UpdateState.Downloading,
        is UpdateState.Verifying,
        is UpdateState.ReadyToInstall -> true
        is UpdateState.Error -> state.release != null
        else -> false
    }
    if (!visible) return

    val version = when (state) {
        is UpdateState.Available -> state.release.version
        is UpdateState.Downloading -> state.release.version
        is UpdateState.Verifying -> state.release.version
        is UpdateState.ReadyToInstall -> state.release.version
        is UpdateState.Error -> state.release?.version.orEmpty()
        else -> ""
    }

    Column(
        modifier = modifier
            .fillMaxWidth()
            .padding(horizontal = 12.dp, vertical = 6.dp)
            .clip(EvwCardShape)
            .background(UpdateBannerBrush)
            .border(1.dp, EvwColors.BorderStrong, EvwCardShape)
            .padding(horizontal = 12.dp, vertical = 10.dp)
    ) {
        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            Box(
                contentAlignment = Alignment.Center,
                modifier = Modifier
                    .size(30.dp)
                    .clip(EvwButtonShape)
                    .background(EvwColors.East.copy(alpha = 0.22f))
            ) {
                Icon(
                    imageVector = Icons.Rounded.SystemUpdate,
                    contentDescription = null,
                    tint = EvwColors.EastBright,
                    modifier = Modifier.size(18.dp)
                )
            }

            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = if (version.isNotEmpty()) "EVWLite v$version" else "Mise à jour",
                    fontSize = 13.sp,
                    fontWeight = FontWeight.Black,
                    fontStyle = FontStyle.Italic,
                    color = EvwColors.Text,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
                val subtitle = when (state) {
                    is UpdateState.Available -> "Nouvelle mise à jour prête à installer"
                    is UpdateState.Downloading -> "Téléchargement… ${(state.progress * 100f).roundToInt()} %"
                    is UpdateState.Verifying -> "Vérification SHA-256…"
                    is UpdateState.ReadyToInstall -> if (state.awaitingUnknownSourcesPermission) {
                        "Autorise l'installation puis appuie sur Installer"
                    } else {
                        "APK vérifié — prêt à installer"
                    }
                    is UpdateState.Error -> state.message
                    else -> ""
                }
                Text(
                    text = subtitle,
                    fontSize = 11.sp,
                    color = EvwColors.TextSecondary,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis
                )
            }

            when (state) {
                is UpdateState.Available -> {
                    BannerActionBtn(text = "Mettre à jour", container = EvwColors.West, onClick = onDownload)
                }
                is UpdateState.Downloading -> {
                    BannerActionBtn(text = "Annuler", container = EvwColors.SurfaceHi, onClick = onCancel)
                }
                is UpdateState.ReadyToInstall -> {
                    BannerActionBtn(text = "Installer", container = EvwColors.Success, onClick = onInstall)
                }
                is UpdateState.Error -> {
                    BannerActionBtn(text = "Réessayer", container = EvwColors.West, onClick = onDownload)
                }
                else -> Unit
            }

            if (state !is UpdateState.Downloading && state !is UpdateState.Verifying) {
                IconButton(
                    onClick = onDismiss,
                    modifier = Modifier.size(28.dp)
                ) {
                    Icon(
                        imageVector = Icons.Rounded.Close,
                        contentDescription = "Fermer",
                        tint = EvwColors.Muted,
                        modifier = Modifier.size(16.dp)
                    )
                }
            }
        }

        if (state is UpdateState.Downloading || state is UpdateState.Verifying) {
            Spacer(Modifier.height(8.dp))
            if (state is UpdateState.Downloading) {
                LinearProgressIndicator(
                    progress = { state.progress },
                    modifier = Modifier.fillMaxWidth().height(4.dp).clip(EvwPillShape),
                    color = EvwColors.EastBright,
                    trackColor = Color.White.copy(alpha = 0.12f)
                )
            } else {
                LinearProgressIndicator(
                    modifier = Modifier.fillMaxWidth().height(4.dp).clip(EvwPillShape),
                    color = EvwColors.EastBright,
                    trackColor = Color.White.copy(alpha = 0.12f)
                )
            }
        }
    }
}

@Composable
private fun BannerActionBtn(text: String, container: Color, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        shape = EvwButtonShape,
        colors = ButtonDefaults.buttonColors(
            containerColor = container,
            contentColor = Color.White
        ),
        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 4.dp),
        modifier = Modifier.height(32.dp)
    ) {
        Text(
            text = text,
            fontSize = 11.sp,
            fontWeight = FontWeight.ExtraBold,
            maxLines = 1
        )
    }
}
