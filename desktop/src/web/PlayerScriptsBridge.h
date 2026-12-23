#pragma once

#include <QString>

namespace evw {

// Second half of the player enhancer IIFE: window.__evwBridge API,
// pointer activity tracking, and player keyboard shortcuts.
inline QString playerEnhancerBridgeJs() {
    return QStringLiteral(R"JS(
  let lastFullSnapshot = '';
  let lastPlayerSnapshot = '';
  let lastPlayerKey = '';
  let lastCatalog = null;
  let lastDialog = null;
  let domDirty = true;
  let domObserverInstalled = false;
  let playerDirty = true;
  const hookedDirtyVideos = new WeakSet();

  function installDomDirtyObserver() {
    if (domObserverInstalled || !document.body || typeof MutationObserver === 'undefined') return;
    domObserverInstalled = true;
    const obs = new MutationObserver(() => { domDirty = true; });
    obs.observe(document.body, {
      childList: true,
      subtree: true,
      attributes: true,
      attributeFilter: ['class', 'src', 'style', 'disabled', 'aria-disabled', 'open']
    });
  }

  function ensurePlayerDirtyHooks(v) {
    if (!v || hookedDirtyVideos.has(v)) return;
    hookedDirtyVideos.add(v);
    const mark = () => { playerDirty = true; };
    for (const ev of ['play', 'pause', 'seeking', 'seeked', 'ratechange', 'volumechange', 'loadedmetadata', 'error', 'waiting', 'playing']) {
      v.addEventListener(ev, mark, { passive: true });
    }
  }

  function playerStateKey(p) {
    return (p.hasVideo ? 1 : 0) + '|' +
           (p.paused ? 1 : 0) + '|' +
           (p.buffering ? 1 : 0) + '|' +
           ((p.currentTime * 4) | 0) + '|' +
           (p.duration | 0) + '|' +
           (p.isLive ? 1 : 0) + '|' +
           (p.muted ? 1 : 0) + '|' +
           ((p.volume * 100) | 0) + '|' +
           ((p.playbackRate * 100) | 0) + '|' +
           (p.videoHeight | 0) + '|' +
           (p.errorMessage || '') + '|' +
           (((p.lastActivityMs || 0) / 1000) | 0);
  }

  function readPlayerIfChanged() {
    const v = activeVideo();
    if (v) ensurePlayerDirtyHooks(v);
    const p = scrapePlayerState();
    const key = playerStateKey(p);
    const changed = playerDirty || key !== lastPlayerKey;
    playerDirty = false;
    lastPlayerKey = key;
    return { p, changed };
  }

  installDomDirtyObserver();

  window.__evwBridge = {
    resetSnapshotCache() {
      lastFullSnapshot = '';
      lastPlayerSnapshot = '';
      lastPlayerKey = '';
      lastCatalog = null;
      lastDialog = null;
      domDirty = true;
      playerDirty = true;
    },
    snapshot() {
      installDomDirtyObserver();
      lastCatalog = scrapeCatalog();
      lastDialog = scrapeDialogState();
      domDirty = false;
      const v = activeVideo();
      if (v) ensurePlayerDirtyHooks(v);
      const p = scrapePlayerState();
      lastPlayerKey = playerStateKey(p);
      playerDirty = false;
      const s = JSON.stringify({ catalog: lastCatalog, player: p, dialog: lastDialog });
      lastFullSnapshot = s;
      return s;
    },
    snapshotIfChanged() {
      installDomDirtyObserver();
      const { p, changed: pChanged } = readPlayerIfChanged();
      if (!domDirty && !pChanged && lastFullSnapshot) return '';
      if (domDirty || !lastCatalog || !lastDialog) {
        lastCatalog = scrapeCatalog();
        lastDialog = scrapeDialogState();
        domDirty = false;
      }
      const s = JSON.stringify({ catalog: lastCatalog, player: p, dialog: lastDialog });
      if (s === lastFullSnapshot) return '';
      lastFullSnapshot = s;
      return s;
    },
    playerSnapshot() {
      const v = activeVideo();
      if (v) ensurePlayerDirtyHooks(v);
      const p = scrapePlayerState();
      lastPlayerKey = playerStateKey(p);
      playerDirty = false;
      const s = JSON.stringify(p);
      lastPlayerSnapshot = s;
      return s;
    },
    playerSnapshotIfChanged() {
      const { p, changed } = readPlayerIfChanged();
      if (!changed && lastPlayerSnapshot) return '';
      const s = JSON.stringify(p);
      if (s === lastPlayerSnapshot) return '';
      lastPlayerSnapshot = s;
      return s;
    },
    openTile(sIdx, tIdx, titleText) {
      if (activeOpenTileTimer) { clearTimeout(activeOpenTileTimer); activeOpenTileTimer = null; }
      cancelTransientBoot();
      resetSeekState();
      window.__evwUserPaused = false;
      lastFullSnapshot = '';
      lastPlayerSnapshot = '';
      const closeBtn = document.querySelector('[role="dialog"] button.close-btn');
      if (closeBtn) closeBtn.click();

      const normTitle = (s) => (s || '').replace(/\s+/g, ' ').trim().toLowerCase();
      const wantTitle = normTitle(titleText);

      let attempts = 0;
      const tryOpen = () => {
        activeOpenTileTimer = null;
        const carousels = Array.from(document.querySelectorAll('div.schedule-carousel'));
        if (!carousels.length) {
          if (attempts === 0) {
            const logo = document.querySelector('header#mainNav a.logo[href="/"]');
            if (logo) logo.click();
          }
          attempts++;
          if (attempts < 80) activeOpenTileTimer = setTimeout(tryOpen, 125);
          return false;
        }
        let btn = null;
        if (wantTitle) {
          btn = Array.from(document.querySelectorAll('button.schedule-tile')).find(b => {
            const h2 = b.querySelector('h2');
            return h2 && normTitle(h2.textContent) === wantTitle;
          }) || null;
        }
        if (!btn) {
          const car = carousels[sIdx];
          if (car) btn = Array.from(car.querySelectorAll('button.schedule-tile'))[tIdx] || null;
        }
        if (btn) {
          btn.click();
          autoClickWatch();
          return true;
        }
        attempts++;
        if (attempts < 60) activeOpenTileTimer = setTimeout(tryOpen, 150);
        return false;
      };
      return tryOpen();
    },
    openSignIn() {
      let attempts = 0;
      const tryClick = () => {
        if (document.querySelector('[role="dialog"] input[type="email"], [role="dialog"] button.kiswe-button')) return true;
        const btn = document.querySelector('header#mainNav button.nav-sign-in-button-bg');
        if (btn) { btn.click(); return true; }
        attempts++;
        if (attempts < 20) setTimeout(tryClick, 300);
        return false;
      };
      return tryClick();
    },
    goHome() {
      if (activeOpenTileTimer) { clearTimeout(activeOpenTileTimer); activeOpenTileTimer = null; }
      cancelTransientBoot();
      resetSeekState();
      window.__evwUserPaused = false;
      lastFullSnapshot = '';
      lastPlayerSnapshot = '';
      const v = activeVideo();
      if (v && !v.paused) v.pause();
      document.body.classList.remove('evwlite-player-only');
      const logo = document.querySelector('header#mainNav a.logo[href="/"]');
      if (logo) logo.click();
      else location.href = 'https://live.evwsports.com/';
    },
    clickDialogAction(actionIdx) {
      const dlg = findEventDialog();
      if (!dlg) return false;
      const btn = getDialogActionButtons(dlg)[actionIdx];
      if (btn) { btn.click(); return true; }
      return false;
    },
    setPlayerOnly(enabled) {
      const clearPlayerClasses = () => {
        document.querySelectorAll('.evwlite-active-video').forEach(el => el.classList.remove('evwlite-active-video'));
        document.querySelectorAll('.evwlite-video-ancestor').forEach(el => el.classList.remove('evwlite-video-ancestor'));
      };
      if (enabled) {
        const entry = activeVideoEntry();
        if (entry && entry.v) {
          const targetEl = entry.hostFrame || entry.v;
          if (document.body.classList.contains('evwlite-player-only') && targetEl.classList.contains('evwlite-active-video')) {
            return;
          }
          clearPlayerClasses();
          targetEl.classList.add('evwlite-active-video');
          let p = targetEl.parentElement;
          while (p && p !== document.documentElement) {
            p.classList.add('evwlite-video-ancestor');
            p = p.parentElement;
          }
          document.body.classList.add('evwlite-player-only');
          return;
        }
      }
      clearPlayerClasses();
      document.body.classList.remove('evwlite-player-only');
    },
    ensurePlaying(retryCount) {
      const attempt = retryCount || 0;
      if (activeAutoPlayTimer) { clearTimeout(activeAutoPlayTimer); activeAutoPlayTimer = null; }
      if (window.__evwUserPaused) return;
      const applyPreferredAudio = () => {
        if (window.__evwAudioConfigured) {
          this.applyAudioState(window.__evwPreferredVol, window.__evwPreferredMuted, window.__evwLastNonZeroVol);
        }
      };
      const tp = getTheoPlayer();
      if (tp) {
        applyPreferredAudio();
        if (tp.paused) {
          try {
            const p = tp.play();
            if (p && p.catch) p.catch(() => {});
          } catch (e) {}
        }
        return;
      }
      applyPreferredAudio();
      const v = activeVideo();
      if (v && !v.paused) return;
      if (v && v.readyState === 0 && isBitmovinActive()) {
        if (attempt < 10) {
          activeAutoPlayTimer = setTimeout(() => {
            window.__evwBridge.ensurePlaying(attempt + 1);
          }, 350);
        }
        return;
      }
      const playBtn = queryAllDocs('button.play-pause-btn[aria-label="Play"]');
      if (playBtn) {
        playBtn.el.click();
        if (attempt < 4) {
          activeAutoPlayTimer = setTimeout(() => {
            const cur = activeVideo();
            if (cur && cur.paused && !window.__evwUserPaused) {
              window.__evwBridge.ensurePlaying(attempt + 1);
            }
          }, 500);
        }
        return;
      }
      if (!v || !v.paused) return;
      const p = v.play();
      if (p && p.catch) {
        p.catch(() => {
          v.muted = true;
          v.play().catch(() => {});
        });
      }
    },
    setCursorHidden(hidden) {
      document.body.classList.toggle('evwlite-hide-cursor', !!hidden);
    },
    playPause() {
      if (activeAutoPlayTimer) { clearTimeout(activeAutoPlayTimer); activeAutoPlayTimer = null; }
      const tp = getTheoPlayer();
      if (tp) {
        if (tp.paused) { window.__evwUserPaused = false; tp.play(); }
        else { window.__evwUserPaused = true; tp.pause(); }
        return;
      }
      const v = activeVideo();
      if (v) window.__evwUserPaused = !v.paused;
      const btn = queryAllDocs('button.play-pause-btn');
      if (btn) {
        btn.el.click();
        return;
      }
      if (!v) return;
      if (v.paused) v.play().catch(() => {});
      else v.pause();
    },
    seekTo(relSec) {
      const v = activeVideo();
      if (!v || !isFinite(relSec)) return;
      const tp = getTheoPlayer();
      const info = getTimelineInfo(v);
      const maxEnd = info.duration > 2.0 ? info.duration - 2.0 : info.duration;
      const target = info.duration > 0 ? Math.max(0, Math.min(maxEnd, relSec)) : Math.max(0, relSec);
      window.__evwPendingSeekSec = target;
      window.__evwSeekOrigin = info.currentTime;
      window.__evwSeekSentAt = Date.now();
      window.__evwSeekTarget = target;
      window.__evwSeekTargetUntil = Date.now() + 1800;
      if (tp) {
        try { tp.currentTime = info.rangeStart + target; } catch (e) {}
        return;
      }
      const bp = getBitmovinPlayer(null, true);
      if (bp) {
        try {
          const bpLive = typeof bp.isLive === 'function' && !!bp.isLive();
          if (bpLive) {
            if (typeof bp.timeShift === 'function' && typeof bp.getTimeShift === 'function') {
              const curShift = bp.getTimeShift();
              if (isFinite(curShift)) {
                bp.timeShift(curShift + (target - info.currentTime));
                return;
              }
            }
          } else {
            const bpDur = bp.getDuration();
            const bpMax = (isFinite(bpDur) && bpDur > 2.0) ? bpDur - 2.0 : (isFinite(bpDur) ? bpDur : maxEnd);
            const bpTarget = (isFinite(bpDur) && bpDur > 0) ? Math.max(0, Math.min(bpMax, relSec)) : target;
            bp.seek(bpTarget);
            return;
          }
        } catch (e) {}
      }
      if (info.duration > 0 && dispatchTimeSliderSeek(target / info.duration)) {
        return;
      }
      if (!isBitmovinActive()) {
        const range = getSeekRange(v);
        try { v.currentTime = range.start + target; } catch (e) {}
      }
    },
    seekBy(delta) {
      const v = activeVideo();
      if (!v || !isFinite(delta) || delta === 0) return;
      const tp = getTheoPlayer();
      const info = getTimelineInfo(v);
      const usePending = window.__evwPendingSeekSec != null && (Date.now() - (window.__evwSeekSentAt || 0) < 1500);
      const base = usePending ? window.__evwPendingSeekSec : info.currentTime;

      if (tp && info.duration > 0) {
        this.seekTo(base + delta);
        return;
      }

      const bp = !tp ? getBitmovinPlayer(null, true) : null;
      if (bp) {
        try {
          const bpLive = typeof bp.isLive === 'function' && !!bp.isLive();
          if (bpLive && typeof bp.timeShift === 'function' && typeof bp.getTimeShift === 'function') {
            const curShift = bp.getTimeShift();
            if (isFinite(curShift)) {
              bp.timeShift(curShift + delta);
              return;
            }
          } else if (!bpLive) {
            const bpCur = bp.getCurrentTime();
            const bpDur = bp.getDuration();
            if (isFinite(bpCur) && isFinite(bpDur) && bpDur > 0) {
              const bpBase = usePending ? window.__evwPendingSeekSec : bpCur;
              this.seekTo(bpBase + delta);
              return;
            }
          }
        } catch (e) {}
      }

      const findSkipBtn = () => delta > 0
        ? (queryAllDocs('button[aria-label="Forward 10 Seconds"]') || queryAllDocs('button[aria-label*="Forward" i]'))
        : (queryAllDocs('button[aria-label="Rewind 10 Seconds"]') || queryAllDocs('button[aria-label*="Rewind" i]'));

      if (Math.abs(delta) === 10) {
        const skipBtn = findSkipBtn();
        if (skipBtn) {
          const maxEnd = info.duration > 2.0 ? info.duration - 2.0 : info.duration;
          const target = info.duration > 0 ? Math.max(0, Math.min(maxEnd, base + delta)) : Math.max(0, base + delta);
          window.__evwPendingSeekSec = target;
          window.__evwSeekOrigin = info.currentTime;
          window.__evwSeekSentAt = Date.now();
          window.__evwSeekTarget = target;
          window.__evwSeekTargetUntil = Date.now() + 2000;
          skipBtn.el.click();
          return;
        }
      }

      if (info.duration > 0 && findTimeSlider()) {
        this.seekTo(base + delta);
        return;
      }

      if (!isBitmovinActive()) {
        const range = getSeekRange(v);
        const vBase = usePending ? window.__evwPendingSeekSec : (v.currentTime - range.start);
        this.seekTo(vBase + delta);
        return;
      }

      const skipBtn = findSkipBtn();
      if (skipBtn) {
        const steps = Math.max(1, Math.min(6, Math.round(Math.abs(delta) / 10)));
        const actualDelta = (delta > 0 ? 1 : -1) * steps * 10;
        const maxEnd = info.duration > 2.0 ? info.duration - 2.0 : info.duration;
        const target = info.duration > 0 ? Math.max(0, Math.min(maxEnd, base + actualDelta)) : Math.max(0, base + actualDelta);
        window.__evwPendingSeekSec = target;
        window.__evwSeekOrigin = info.currentTime;
        window.__evwSeekSentAt = Date.now();
        window.__evwSeekTarget = target;
        window.__evwSeekTargetUntil = Date.now() + 2000;
        skipBtn.el.click();
        for (let i = 1; i < steps; i++) {
          setTimeout(() => {
            const b = findSkipBtn();
            if (b) b.el.click();
          }, i * 160);
        }
      }
    },
    applyAudioState(vol, muted, lastNonZero) {
      const clampedVol = isFinite(vol) ? Math.max(0, Math.min(1, vol)) : 1;
      const clampedLast = (isFinite(lastNonZero) && lastNonZero > 0.005)
        ? Math.max(0.01, Math.min(1, lastNonZero))
        : (clampedVol > 0.005 ? clampedVol : (isFinite(window.__evwLastNonZeroVol) && window.__evwLastNonZeroVol > 0.005 ? window.__evwLastNonZeroVol : 1));
      const isMuted = !!muted;
      window.__evwAudioConfigured = true;
      window.__evwPreferredVol = clampedVol;
      window.__evwPreferredMuted = isMuted;
      window.__evwLastNonZeroVol = clampedLast;

      const applyTo = (el) => {
        if (!el) return;
        try {
          if (clampedVol > 0.005 || !isMuted) {
            el.volume = clampedVol;
          } else {
            el.volume = clampedLast;
          }
          el.muted = isMuted;
        } catch (e) {}
      };
      const tp = getTheoPlayer();
      const v = activeVideo();
      if (tp) applyTo(tp);
      if (v) {
        applyTo(v);
        if (!v.__evwAudioHooked) {
          v.__evwAudioHooked = true;
          const reapply = () => {
            if (!window.__evwAudioConfigured) return;
            const prefVol = isFinite(window.__evwPreferredVol) ? window.__evwPreferredVol : 1;
            const prefLast = (isFinite(window.__evwLastNonZeroVol) && window.__evwLastNonZeroVol > 0.005) ? window.__evwLastNonZeroVol : 1;
            const prefMuted = !!window.__evwPreferredMuted;
            try {
              v.volume = (prefVol > 0.005 || !prefMuted) ? prefVol : prefLast;
              v.muted = prefMuted;
            } catch (e) {}
          };
          v.addEventListener('loadedmetadata', reapply);
          v.addEventListener('play', reapply);
        }
      }
    },
    setVolume(vol, mutedOverride) {
      if (!isFinite(vol)) return;
      const clamped = Math.max(0, Math.min(1, vol));
      const isMuted = (mutedOverride !== undefined) ? !!mutedOverride : (clamped <= 0.005);
      const lastNonZero = clamped > 0.005
        ? clamped
        : ((isFinite(window.__evwLastNonZeroVol) && window.__evwLastNonZeroVol > 0.005) ? window.__evwLastNonZeroVol : 1);
      this.applyAudioState(clamped, isMuted, lastNonZero);
    },
    toggleMute() {
      const tp = getTheoPlayer();
      const v = activeVideo();
      const target = tp || v;
      const isCurrentlyMuted = target
        ? (!!target.muted || target.volume <= 0.005)
        : !!window.__evwPreferredMuted;
      if (!isCurrentlyMuted) {
        const curVol = (target && isFinite(target.volume) && target.volume > 0.005)
          ? target.volume
          : ((isFinite(window.__evwLastNonZeroVol) && window.__evwLastNonZeroVol > 0.005) ? window.__evwLastNonZeroVol : 1);
        this.applyAudioState(curVol, true, curVol);
      } else {
        const restore = (isFinite(window.__evwLastNonZeroVol) && window.__evwLastNonZeroVol > 0.005)
          ? window.__evwLastNonZeroVol
          : ((isFinite(window.__evwPreferredVol) && window.__evwPreferredVol > 0.005) ? window.__evwPreferredVol : 0.5);
        this.applyAudioState(restore, false, restore);
      }
    },
    setRate(r) {
      if (!isFinite(r)) return;
      const target = getTheoPlayer() || activeVideo();
      if (!target) return;
      target.playbackRate = r;
      showOsd('Vitesse : ' + r.toFixed(2).replace(/\.00$/, '') + 'x');
    },
    jumpToLive() {
      const tp = getTheoPlayer();
      if (tp && tp.seekable && tp.seekable.length > 0) {
        tp.currentTime = tp.seekable.end(tp.seekable.length - 1);
        return;
      }
      const liveBtn = queryAllDocs('button[aria-label*="LIVE" i]');
      if (liveBtn) { liveBtn.el.click(); return; }
      if (dispatchTimeSliderSeek(1.0)) return;
      if (!isBitmovinActive()) {
        const v = activeVideo();
        if (v && v.seekable && v.seekable.length > 0) {
          v.currentTime = v.seekable.end(v.seekable.length - 1);
        }
      }
    }
  };

  const markPointerActivity = () => {
    const now = Date.now();
    if (now - (window.__evwLastPointerMs || 0) > 100) {
      window.__evwLastPointerMs = now;
    }
  };
  document.addEventListener('mousemove', markPointerActivity, { passive: true });
  document.addEventListener('mousedown', markPointerActivity, { passive: true });
  document.addEventListener('pointermove', markPointerActivity, { passive: true });

  document.addEventListener('keydown', (e) => {
    if (isEditable(e.target) || e.ctrlKey || e.metaKey || e.altKey) return;
    const v = activeVideo();
    const key = e.key;
    if (!v) return;
    const target = getTheoPlayer() || v;
    if (key === ' ' || key === 'k' || key === 'K') {
      e.preventDefault(); e.stopPropagation();
      const wasPaused = target.paused;
      window.__evwBridge.playPause();
      showOsd(wasPaused ? 'Lecture' : 'Pause');
    } else if (key === 'm' || key === 'M') {
      e.preventDefault(); e.stopPropagation();
      const wasMuted = !!target.muted || target.volume <= 0.005;
      window.__evwBridge.toggleMute();
      showOsd(!wasMuted ? 'Muet' : ('Son ' + Math.round((window.__evwPreferredVol || target.volume || 1) * 100) + '%'));
    } else if (key === 'f' || key === 'F') {
      e.preventDefault(); e.stopPropagation();
      if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
      else { const t = v.closest('[class*="player"], [id*="player"]') || v; (t.requestFullscreen || v.requestFullscreen).call(t).catch(() => {}); }
    } else if (key === 'ArrowLeft') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(-5); showOsd('-5s'); }
    else if (key === 'ArrowRight') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(5); showOsd('+5s'); }
    else if (key === 'j' || key === 'J') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(-10); showOsd('-10s'); }
    else if (key === 'l' || key === 'L') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(10); showOsd('+10s'); }
    else if (key === 'ArrowUp') { e.preventDefault(); e.stopPropagation(); const baseVol = target.muted ? 0 : target.volume; const nv = Math.min(1, baseVol + 0.05); window.__evwBridge.setVolume(nv); showOsd('Volume ' + Math.round(nv * 100) + '%'); }
    else if (key === 'ArrowDown') { e.preventDefault(); e.stopPropagation(); const baseVol = target.muted ? 0 : target.volume; const nv = Math.max(0, baseVol - 0.05); window.__evwBridge.setVolume(nv); showOsd('Volume ' + Math.round(nv * 100) + '%'); }
    else if (key === '>' || key === '<') {
      e.preventDefault(); e.stopPropagation();
      const next = Math.max(0.5, Math.min(2.0, target.playbackRate + (key === '>' ? 0.25 : -0.25)));
      window.__evwBridge.setRate(next);
    } else if (key >= '0' && key <= '9') {
      const info = getTimelineInfo(v);
      if (info.duration > 0) {
        e.preventDefault(); e.stopPropagation();
        window.__evwBridge.seekTo(info.duration * (Number(key) / 10));
        showOsd((Number(key) * 10) + '%');
      }
    }
  });
})();
)JS");
}

} // namespace evw
