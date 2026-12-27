package com.evwlite.app.ui

internal const val PORTAL_BRIDGE_ACTIONS_JS = """
  let openTileTimer = null;
  let openSignInTimer = null;
  function cancelRetryTimers() {
    if (openTileTimer) { clearTimeout(openTileTimer); openTileTimer = null; }
    if (openSignInTimer) { clearTimeout(openSignInTimer); openSignInTimer = null; }
  }

  window.__evwBridge = {
    openTile(sIdx, tIdx, titleText) {
      cancelRetryTimers();
      cancelTransientObservers();
      resetSeekState();
      window.__evwUserMuted = false;
      window.__evwUserPaused = false;
      window.__evwLaunching = true;
      const closeBtn = document.querySelector('[role="dialog"] button.close-btn');
      if (closeBtn) closeBtn.click();

      const normTitle = (s) => (s || '').replace(/\s+/g, ' ').trim().toLowerCase();
      const wantTitle = normTitle(titleText);

      let attempts = 0;
      const tryOpen = () => {
        openTileTimer = null;
        const carousels = Array.from(document.querySelectorAll('div.schedule-carousel'));
        if (!carousels.length) {
          if (attempts === 0) {
            const logo = document.querySelector('header#mainNav a.logo[href="/"]');
            if (logo) logo.click();
          }
          attempts++;
          if (attempts < 80) openTileTimer = setTimeout(tryOpen, 125);
          return false;
        }
        let btn = null;
        if (wantTitle) {
          const allBtns = Array.from(document.querySelectorAll('button.schedule-tile'));
          btn = allBtns.find(b => {
            const h2 = b.querySelector('h2');
            return h2 && normTitle(h2.textContent) === wantTitle;
          }) || null;
        }
        if (!btn) {
          const car = carousels[sIdx];
          if (car) {
            btn = Array.from(car.querySelectorAll('button.schedule-tile'))[tIdx] || null;
          }
        }
        if (btn) {
          btn.click();
          autoClickWatch();
          return true;
        }
        attempts++;
        if (attempts < 60) openTileTimer = setTimeout(tryOpen, 150);
        return false;
      };
      return tryOpen();
    },
    openSignIn() {
      cancelRetryTimers();
      let attempts = 0;
      const tryClick = () => {
        openSignInTimer = null;
        if (document.querySelector('[role="dialog"] input[type="email"], [role="dialog"] button.kiswe-button')) {
          return true;
        }
        const btn = document.querySelector('header#mainNav button.nav-sign-in-button-bg');
        if (btn) {
          btn.click();
          return true;
        }
        attempts++;
        if (attempts < 20) openSignInTimer = setTimeout(tryClick, 300);
        return false;
      };
      return tryClick();
    },
    goHome() {
      cancelRetryTimers();
      cancelTransientObservers();
      resetSeekState();
      window.__evwUserMuted = false;
      window.__evwUserPaused = false;
      window.__evwLaunching = false;
      const v = activeVideo();
      if (v && !v.paused) v.pause();
      this.setPlayerOnly(false);
      const logo = document.querySelector('header#mainNav a.logo[href="/"]');
      if (logo) logo.click();
      else location.href = 'https://live.evwsports.com/';
    },
    clickDialogAction(actionIdx) {
      const dlg = findEventDialog();
      if (!dlg) return false;
      const btns = getDialogActionButtons(dlg);
      const btn = btns[actionIdx];
      if (btn) { btn.click(); return true; }
      return false;
    },
    setPlayerOnly(enabled) {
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
      if (document.body) {
        document.body.classList.remove('evwlite-player-only');
        document.body.classList.remove('evwlite-fit-cover');
      }
    },
    ensurePlaying(retryCount) {
      const attempt = retryCount || 0;
      if (activeAutoPlayTimer) { clearTimeout(activeAutoPlayTimer); activeAutoPlayTimer = null; }
      if (window.__evwUserPaused) return;
      const tp = getTheoPlayer();
      if (tp) {
        tp.muted = false;
        if (tp.volume === 0) tp.volume = 1;
        if (tp.paused) {
          try {
            const p = tp.play();
            if (p && p.catch) p.catch(() => {});
          } catch (e) {}
        }
        return;
      }
      const v = activeVideo();
      if (v && v.muted) {
        this.setMuted(false);
        if (v.volume === 0) v.volume = 1;
      }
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
      } else if (v && v.paused) {
        const p = v.play();
        if (p && p.catch) {
          p.catch(() => {
            v.muted = true;
            v.play().catch(() => {});
          });
        }
      }
      setTimeout(() => {
        const vid = activeVideo();
        if (vid && vid.muted && !window.__evwUserMuted) {
          window.__evwBridge.setMuted(false);
        }
      }, 450);
    },
    setFitCover(enabled) {
      document.body.classList.toggle('evwlite-fit-cover', !!enabled);
    },
    playPause() {
      if (activeAutoPlayTimer) { clearTimeout(activeAutoPlayTimer); activeAutoPlayTimer = null; }
      const tp = getTheoPlayer();
      if (tp) {
        if (tp.paused) { window.__evwUserPaused = false; tp.play(); }
        else { window.__evwUserPaused = true; tp.pause(); }
        setTimeout(pushUpdates, 60);
        return;
      }
      const v = activeVideo();
      if (v) window.__evwUserPaused = !v.paused;
      const btn = queryAllDocs('button.play-pause-btn');
      if (btn) {
        btn.el.click();
        setTimeout(pushUpdates, 60);
        return;
      }
      if (!v) return;
      if (v.paused) v.play().catch(() => {});
      else v.pause();
      setTimeout(pushUpdates, 60);
    },
    seekTo(relSec) {
      const v = activeVideo();
      if (!v || !isFinite(relSec)) return;
      const tp = getTheoPlayer();
      const info = getTimelineInfo(v);
      const maxEnd = info.duration > 2.0 ? info.duration - 2.0 : info.duration;
      const target = info.duration > 0 ? Math.max(0, Math.min(maxEnd, relSec)) : Math.max(0, relSec);
      recordSeekTarget(target, info.currentTime, 1800);
      pushUpdates();
      if (tp) {
        try { tp.currentTime = info.rangeStart + target; } catch (e) {}
        return;
      }
      const bp = getBitmovinPlayer(true);
      if (bp) {
        try {
          const bpLive = typeof bp.isLive === 'function' && !!bp.isLive();
          if (bpLive && typeof bp.timeShift === 'function' && typeof bp.getTimeShift === 'function' && typeof bp.getMaxTimeShift === 'function') {
            const maxShift = bp.getMaxTimeShift();
            const liveTarget = (isFinite(maxShift) && maxShift < 0)
              ? Math.max(maxShift, Math.min(0, target - (info.duration > 0 ? info.duration : 0)))
              : 0;
            if (isFinite(liveTarget)) {
              bp.timeShift(liveTarget);
              return;
            }
          } else if (!bpLive) {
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

      const bp = !tp ? getBitmovinPlayer(true) : null;
      if (bp) {
        try {
          const bpLive = typeof bp.isLive === 'function' && !!bp.isLive();
          if (bpLive && typeof bp.timeShift === 'function' && typeof bp.getTimeShift === 'function') {
            const curShift = bp.getTimeShift();
            if (isFinite(curShift)) {
              bp.timeShift(curShift + delta);
              pushUpdates();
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
          recordSeekTarget(target, info.currentTime, 2000);
          skipBtn.el.click();
          pushUpdates();
          setTimeout(pushUpdates, 120);
          setTimeout(pushUpdates, 450);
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
        recordSeekTarget(target, info.currentTime, 2000);
        skipBtn.el.click();
        pushUpdates();
        for (let i = 1; i < steps; i++) {
          setTimeout(() => {
            const b = findSkipBtn();
            if (b) b.el.click();
          }, i * 160);
        }
        setTimeout(pushUpdates, 120);
        setTimeout(pushUpdates, 450);
      }
    },
    setMuted(m) {
      window.__evwUserMuted = !!m;
      const tp = getTheoPlayer();
      if (tp) { tp.muted = !!m; return; }
      const v = activeVideo();
      const btn = queryAllDocs('.volume-controls button');
      if (btn && v && !!v.muted !== !!m) { btn.el.click(); return; }
      if (v) v.muted = !!m;
    },
    setRate(r) {
      if (!isFinite(r)) return;
      const tp = getTheoPlayer();
      if (tp) { tp.playbackRate = r; return; }
      const v = activeVideo();
      if (v) v.playbackRate = r;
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
    },
    setPollingPaused(paused) {
      const next = !!paused;
      if (pollingPaused === next) return;
      pollingPaused = next;
      if (pollingPaused) {
        clearTimeout(pushTimer);
        pushTimer = null;
        clearTimeout(domMutationTimer);
        domMutationTimer = null;
        cancelRetryTimers();
        cancelTransientObservers();
      } else {
        pushUpdates();
        scheduleNextPush();
      }
    }
  };

  let lastCat = '';
  let lastPl = '';
  let lastPlKey = '';
  let lastDlg = '';
  let domDirty = true;
  let domObserverInstalled = false;
  let playerDirty = true;
  let lastCatObj = null;
  let lastDlgObj = null;
  const hookedDirtyVideos = new WeakSet();
  let pollingPaused = false;
  let pushTimer = null;
  let domMutationTimer = null;

  function installDomDirtyObserver() {
    if (domObserverInstalled || !document.body || typeof MutationObserver === 'undefined') return;
    domObserverInstalled = true;
    const obs = new MutationObserver(() => {
      domDirty = true;
      if (pollingPaused || domMutationTimer) return;
      const isPlayer = document.body && document.body.classList.contains('evwlite-player-only');
      if (isPlayer) return;
      domMutationTimer = setTimeout(() => {
        domMutationTimer = null;
        if (!pollingPaused) pushUpdates();
      }, 180);
    });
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

  installDomDirtyObserver();

  function playerStateKey(ps) {
    return (ps.hasVideo ? '1' : '0') + '|' + (ps.paused ? '1' : '0') + '|' + (ps.buffering ? '1' : '0') + '|' +
      ps.currentTime + '|' + ps.duration + '|' + (ps.isLive ? '1' : '0') + '|' + (ps.muted ? '1' : '0') + '|' +
      ps.playbackRate + '|' + ps.videoWidth + '|' + ps.videoHeight + '|' + ps.title;
  }
  function pushUpdates() {
    if (!window.EvwNative) return;
    installDomDirtyObserver();
    withTickDocs(() => {
      if (document.body && !document.body.classList.contains('evwlite-player-only')) {
        if (domDirty || !lastCatObj || !lastDlgObj) {
          lastCatObj = scrapeCatalog();
          const cat = JSON.stringify(lastCatObj);
          if (cat !== lastCat) {
            lastCat = cat;
            window.EvwNative.onCatalogJson(cat);
          }
          if (window.EvwNative.onDialogJson) {
            lastDlgObj = scrapeDialogState();
            const dlg = JSON.stringify(lastDlgObj);
            if (dlg !== lastDlg) {
              lastDlg = dlg;
              window.EvwNative.onDialogJson(dlg);
            }
          } else {
            lastDlgObj = {};
          }
          domDirty = false;
        }
      }
      const v = activeVideo();
      if (v) ensurePlayerDirtyHooks(v);
      const ps = scrapePlayerState();
      const plKey = playerStateKey(ps);
      if (playerDirty || plKey !== lastPlKey) {
        playerDirty = false;
        lastPlKey = plKey;
        const pl = JSON.stringify(ps);
        if (pl !== lastPl) {
          lastPl = pl;
          window.EvwNative.onPlayerJson(pl);
        }
      }
    });
  }

  function scheduleNextPush() {
    if (pollingPaused) return;
    clearTimeout(pushTimer);
    const isPlayer = document.body && document.body.classList.contains('evwlite-player-only');
    if (isPlayer) window.__evwLaunching = false;
    const isLaunching = !isPlayer && (window.__evwLaunching || location.pathname.indexOf('/event') === 0);
    const delayMs = isPlayer ? 900 : (isLaunching ? 250 : 2800);
    pushTimer = setTimeout(() => {
      pushTimer = null;
      if (pollingPaused) return;
      pushUpdates();
      scheduleNextPush();
    }, delayMs);
  }
  pushTimer = setTimeout(() => {
    pushTimer = null;
    if (pollingPaused) return;
    pushUpdates();
    scheduleNextPush();
  }, 150);

  let obsTimer = null;
  let initObserverTimeout = null;
  const stopInitObserver = () => {
    clearTimeout(obsTimer);
    clearTimeout(initObserverTimeout);
    obsTimer = null;
    initObserverTimeout = null;
    initObserver.disconnect();
  };
  const initObserver = new MutationObserver(() => {
    domDirty = true;
    if (document.querySelector('div.schedule-carousel button.schedule-tile, section[class*="hero"], div[class*="hero-banner"]')) {
      clearTimeout(obsTimer);
      obsTimer = setTimeout(() => {
        pushUpdates();
        if (lastCat && !lastCat.includes('"sections":[]')) {
          stopInitObserver();
        }
      }, 80);
    }
  });
  if (document.body) {
    initObserver.observe(document.body, { childList: true, subtree: true });
    initObserverTimeout = setTimeout(stopInitObserver, 20000);
  }
"""

internal const val PORTAL_BRIDGE_JS =
    "(function() {\n" +
        "  if (window.__evwBridgeInstalled) return;\n" +
        "  window.__evwBridgeInstalled = true;\n" +
        PORTAL_BRIDGE_SCRAPERS_JS +
        PORTAL_BRIDGE_ACTIONS_JS +
        "})();\n"
