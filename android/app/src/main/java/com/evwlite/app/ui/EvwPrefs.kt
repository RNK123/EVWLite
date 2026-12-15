package com.evwlite.app.ui

import android.content.Context
import android.content.SharedPreferences
import androidx.core.content.edit
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/** Small persisted user preferences (SharedPreferences backed, observable). */
class EvwPrefs(context: Context) {
    private val sp: SharedPreferences =
        context.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    private val _antiSpoilerDefault = MutableStateFlow(sp.getBoolean(KEY_ANTI_SPOILER, true))
    val antiSpoilerDefault: StateFlow<Boolean> = _antiSpoilerDefault.asStateFlow()

    private val _autoUpdateCheck = MutableStateFlow(sp.getBoolean(KEY_AUTO_UPDATE, true))
    val autoUpdateCheck: StateFlow<Boolean> = _autoUpdateCheck.asStateFlow()

    fun setAntiSpoilerDefault(enabled: Boolean) {
        _antiSpoilerDefault.value = enabled
        sp.edit { putBoolean(KEY_ANTI_SPOILER, enabled) }
    }

    fun setAutoUpdateCheck(enabled: Boolean) {
        _autoUpdateCheck.value = enabled
        sp.edit { putBoolean(KEY_AUTO_UPDATE, enabled) }
    }

    private companion object {
        const val PREFS_NAME = "evw_prefs"
        const val KEY_ANTI_SPOILER = "anti_spoiler_default"
        const val KEY_AUTO_UPDATE = "auto_update_check"
    }
}
