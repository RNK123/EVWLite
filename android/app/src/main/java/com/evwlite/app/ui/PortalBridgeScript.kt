package com.evwlite.app.ui

internal const val PORTAL_BRIDGE_JS = """
(function() {
  if (window.__evwBridgeInstalled) return;
  window.__evwBridgeInstalled = true;

  const TIME_TEXT_RE = /^\d+:\d{2}(:\d{2})?$/;

  const style = document.createElement('style');
  style.textContent = `
    body.evwlite-player-only header#mainNav,
    body.evwlite-player-only footer,
    body.evwlite-player-only #cookiescript_injected {
      display: none !important;
    }
    body.evwlite-player-only {
      background: #000 !important;
      overflow: hidden !important;
      width: 100% !important;
      height: 100% !important;
      margin: 0 !important;
      padding: 0 !important;
    }
    body.evwlite-player-only .evwlite-video-ancestor {
      transform: none !important;
      filter: none !important;
      perspective: none !important;
      contain: none !important;
      overflow: visible !important;
      clip-path: none !important;
      z-index: auto !important;
    }
    body.evwlite-player-only *:not(.evwlite-video-ancestor):not(.evwlite-active-video) {
      visibility: hidden !important;
      pointer-events: none !important;
    }
    body.evwlite-player-only video.evwlite-active-video,
    body.evwlite-player-only iframe.evwlite-active-video {
      position: fixed !important;
      top: 0 !important;
      left: 0 !important;
      right: 0 !important;
      bottom: 0 !important;
      width: 100% !important;
      height: 100% !important;
      max-width: none !important;
      max-height: none !important;
      min-width: 0 !important;
      min-height: 0 !important;
      margin: 0 !important;
      padding: 0 !important;
      border: 0 !important;
      z-index: 2147483640 !important;
      background: #000 !important;
      visibility: visible !important;
      opacity: 1 !important;
      object-fit: contain !important;
    }
    body.evwlite-player-only.evwlite-fit-cover video.evwlite-active-video {
      object-fit: cover !important;
    }
    body.evwlite-player-only video::-webkit-media-controls {
      display: none !important;
    }
    body.evwlite-player-only .player-controls {
      position: fixed !important;
      left: 0 !important;
      bottom: 0 !important;
      width: 100vw !important;
      visibility: hidden !important;
      pointer-events: none !important;
    }
    body.evwlite-player-only .player-controls > div {
      display: flex !important;
      visibility: hidden !important;
      pointer-events: none !important;
    }
    iframe[title*="messagerie"],
    iframe[title*="messaging"],
    #launcher {
      display: none !important;
    }
  `;
  (document.head || document.documentElement).appendChild(style);

  function collectVideos() {
    const vids = Array.from(document.querySelectorAll('video')).map(v => ({ v, hostFrame: null }));
    for (const fr of document.querySelectorAll('iframe')) {
      try {
        if (fr.contentDocument) {
          fr.contentDocument.querySelectorAll('video').forEach(v => vids.push({ v, hostFrame: fr }));
        }
      } catch (e) {}
    }
    return vids;
  }

  function hasMedia(v) {
    return !!(v && (v.readyState > 0 || v.videoWidth > 0 || v.currentSrc || v.srcObject));
  }

  let cachedVideoEntry = null;
  function activeVideoEntry() {
    if (cachedVideoEntry && cachedVideoEntry.v && cachedVideoEntry.v.isConnected && hasMedia(cachedVideoEntry.v)) {
      if (!cachedVideoEntry.v.paused || document.querySelectorAll('video').length <= 1) {
        return cachedVideoEntry;
      }
    }
    const entries = collectVideos();
    if (!entries.length) {
      cachedVideoEntry = null;
      return null;
    }
    cachedVideoEntry = entries.find(e => !e.v.paused && hasMedia(e.v))
        || entries.find(e => hasMedia(e.v))
        || null;
    return cachedVideoEntry;
  }

  function activeVideo() {
    const e = activeVideoEntry();
    return e ? e.v : null;
  }

  function scrapeCatalog() {
    if (!document.body || document.body.classList.contains('evwlite-player-only')) {
      return { loggedIn: false, authKnown: false, hasSignInModal: false, loading: false, sections: [] };
    }
    const nav = document.querySelector('header#mainNav');
    const signInBtn = nav ? nav.querySelector('button.nav-sign-in-button-bg') : null;
    const hasSignInModal = !!document.querySelector('[role="dialog"] input[type="email"], [role="dialog"] input[type="password"]');
    const authKnown = !!nav && (!!signInBtn || nav.querySelectorAll('button, a').length >= 2);
    const loggedIn = authKnown && !signInBtn && !hasSignInModal;

    const carousels = Array.from(document.querySelectorAll('div.schedule-carousel'));
    const sections = [];
    carousels.forEach((car, sIdx) => {
      const h2 = car.querySelector('h2.heading-font-size');
      const secTitle = h2 ? h2.textContent.trim() : 'Événements';
      const buttons = Array.from(car.querySelectorAll('button.schedule-tile'));
      const tiles = [];
      buttons.forEach((btn, tIdx) => {
        const img = btn.querySelector('.inner-tile img');
        if (img && img.loading === 'lazy') img.loading = 'eager';
        const thumb = img ? (img.currentSrc || img.src || img.getAttribute('data-src') || '') : '';
        let duration = '';
        btn.querySelectorAll('.inner-tile .absolute').forEach(el => {
          const txt = el.textContent.trim();
          if (TIME_TEXT_RE.test(txt)) duration = txt;
        });
        const tEl = btn.querySelector('h2');
        const pEl = btn.querySelector('p');
        let progress = 0;
        const pBar = btn.querySelector('.progress-bar-container > div');
        if (pBar && pBar.style && pBar.style.width && pBar.style.width.endsWith('%')) {
          progress = Math.max(0, Math.min(1, parseFloat(pBar.style.width) / 100));
        }
        const title = tEl ? tEl.textContent.trim() : '';
        if (title) {
          tiles.push({
            sectionIdx: sIdx,
            tileIdx: tIdx,
            title: title,
            subtitle: pEl ? pEl.textContent.trim() : '',
            duration: duration,
            thumbnailUrl: thumb,
            progress: isFinite(progress) ? progress : 0
          });
        }
      });
      if (tiles.length > 0) {
        sections.push({ title: secTitle, tiles: tiles });
      }
    });
    return {
      loggedIn: loggedIn,
      authKnown: authKnown,
      hasSignInModal: hasSignInModal,
      loading: sections.length === 0,
      sections: sections
    };
  }

  function getSeekRange(v) {
    if (v.seekable && v.seekable.length > 0) {
      const start = v.seekable.start(0);
      const end = v.seekable.end(v.seekable.length - 1);
      if (isFinite(start) && isFinite(end) && end > start) return { start, end };
    }
    const dur = isFinite(v.duration) && v.duration > 0 ? v.duration : 0;
    return { start: 0, end: dur };
  }

  function allDocs() {
    const docs = [document];
    for (const fr of document.querySelectorAll('iframe')) {
      try {
        if (fr.contentDocument) docs.push(fr.contentDocument);
      } catch (e) {}
    }
    return docs;
  }

  function queryAllDocs(selector) {
    for (const doc of allDocs()) {
      const el = doc.querySelector(selector);
      if (el) return { el, doc, win: doc.defaultView || window };
    }
    return null;
  }

  function getTheoPlayer() {
    for (const doc of allDocs()) {
      const win = doc.defaultView || window;
      if (win && win.THEOplayer && Array.isArray(win.THEOplayer.players) && win.THEOplayer.players.length > 0) {
        return win.THEOplayer.players[0];
      }
    }
    return null;
  }

  function isBitmovinActive() {
    return !!queryAllDocs('.bm-wrapper');
  }

  function parseTimeText(str) {
    const parts = (str || '').trim().split(':').map(Number);
    if (parts.some(n => !isFinite(n))) return NaN;
    if (parts.length === 2) return parts[0] * 60 + parts[1];
    if (parts.length === 3) return parts[0] * 3600 + parts[1] * 60 + parts[2];
    return NaN;
  }

  function readKisweTimes() {
    for (const doc of allDocs()) {
      const nodes = Array.from(doc.querySelectorAll('.player-controls .time-text'));
      const valid = [];
      for (const n of nodes) {
        const txt = (n.textContent || '').trim();
        if (TIME_TEXT_RE.test(txt)) {
          const sec = parseTimeText(txt);
          if (isFinite(sec)) valid.push(sec);
        }
      }
      if (valid.length >= 2) {
        return { cur: valid[0], dur: valid[valid.length - 1] };
      }
    }
    return null;
  }

  function findTimeSlider() {
    const hit = queryAllDocs('button[aria-label="Use left/right arrow keys to rewind or fast forward"]');
    if (!hit || !hit.el.parentElement) return null;
    const wrapper = hit.el.parentElement;
    const track = wrapper.firstElementChild;
    if (!track) return null;
    return { wrapper, track, doc: hit.doc, win: hit.win };
  }

  function getTimelineInfo(v) {
    const tp = getTheoPlayer();
    if (tp) {
      const dur = isFinite(tp.duration) && tp.duration > 0 ? tp.duration : 0;
      const isLive = !isFinite(tp.duration) || tp.duration === 0;
      let start = 0;
      if (tp.seekable && tp.seekable.length > 0) {
        const s = tp.seekable.start(0);
        if (isFinite(s)) start = s;
      }
      const cur = isFinite(tp.currentTime) ? Math.max(0, tp.currentTime - start) : 0;
      return { currentTime: cur, duration: dur, isLive: isLive, rangeStart: start };
    }
    const range = getSeekRange(v);
    const vIsLive = !isFinite(v.duration) || v.duration === 0;
    const vCur = Math.max(0, (isFinite(v.currentTime) ? v.currentTime : 0) - range.start);
    const vDur = Math.max(0, range.end - range.start);
    const kiswe = readKisweTimes();
    if (kiswe && kiswe.dur > 0) {
      if (vIsLive || Math.abs(vDur - kiswe.dur) > 5) {
        return { currentTime: Math.max(0, kiswe.cur), duration: kiswe.dur, isLive: false, rangeStart: range.start };
      }
      return { currentTime: vCur, duration: vDur > 0 ? vDur : kiswe.dur, isLive: false, rangeStart: range.start };
    }
    return { currentTime: vIsLive ? 0 : vCur, duration: vIsLive ? 0 : vDur, isLive: vIsLive, rangeStart: range.start };
  }

  function dispatchTimeSliderSeek(ratio) {
    const clamped = Math.max(0, Math.min(1, ratio));
    const ts = findTimeSlider();
    if (!ts) return false;
    const send = () => {
      const rect = ts.track.getBoundingClientRect();
      if (!rect || rect.width < 10) return false;
      const cx = rect.left + rect.width * clamped - (ts.win.scrollX || 0);
      const cy = rect.top + rect.height / 2;
      ts.wrapper.dispatchEvent(new MouseEvent('mousedown', { bubbles: true, cancelable: true, view: ts.win, clientX: cx, clientY: cy }));
      ts.win.dispatchEvent(new MouseEvent('mouseup', { bubbles: true, cancelable: true, view: ts.win, clientX: cx, clientY: cy }));
      return true;
    };
    if (send()) return true;
    const pcDiv = ts.doc.querySelector('.player-controls > div');
    if (pcDiv) pcDiv.style.setProperty('display', 'flex', 'important');
    ts.win.requestAnimationFrame(() => {
      ts.win.requestAnimationFrame(() => { send(); });
    });
    return true;
  }

  function attachVideoListeners(v) {
    if (!v || v.__evwListenersAttached) return;
    v.__evwListenersAttached = true;
    const onState = () => { pushUpdates(); };
    ['play', 'pause', 'playing', 'waiting', 'seeking', 'seeked', 'volumechange', 'ratechange'].forEach(ev => {
      v.addEventListener(ev, onState, { passive: true });
    });
    const onReady = () => {
      if (!window.__evwUserMuted && v.muted && !v.__evwUnmutedOnce) {
        v.__evwUnmutedOnce = true;
        window.__evwBridge.setMuted(false);
        if (v.volume === 0) v.volume = 1;
      }
      pushUpdates();
    };
    v.addEventListener('loadeddata', onReady, { passive: true });
    v.addEventListener('playing', onReady, { passive: true });
  }

  function recordSeekTarget(target, origin, ttlMs) {
    const now = Date.now();
    window.__evwPendingSeekSec = target;
    window.__evwSeekOrigin = origin;
    window.__evwSeekSentAt = now;
    window.__evwSeekTarget = target;
    window.__evwSeekTargetUntil = now + ttlMs;
  }

  function clearPlayerClasses() {
    document.querySelectorAll('.evwlite-active-video').forEach(el => el.classList.remove('evwlite-active-video'));
    document.querySelectorAll('.evwlite-video-ancestor').forEach(el => el.classList.remove('evwlite-video-ancestor'));
  }

  function resetSeekState() {
    cachedVideoEntry = null;
    window.__evwPendingSeekSec = null;
    window.__evwSeekTarget = null;
    window.__evwSeekTargetUntil = 0;
    window.__evwSeekSentAt = 0;
    window.__evwSeekOrigin = 0;
  }

  function scrapePlayerState() {
    const v = activeVideo();
    if (!v) {
      return {
        hasVideo: false,
        paused: true,
        buffering: false,
        currentTime: 0,
        duration: 0,
        isLive: false,
        muted: false,
        playbackRate: 1,
        videoWidth: 0,
        videoHeight: 0,
        title: document.title || ''
      };
    }
    attachVideoListeners(v);
    const tp = getTheoPlayer();
    const info = getTimelineInfo(v);
    let cur = info.currentTime;
    const rawBuffering = (v.readyState < 3 && !v.paused) || !!v.seeking;
    let buffering = rawBuffering;
    if (window.__evwSeekTarget != null) {
      const now = Date.now();
      const elapsed = now - (window.__evwSeekSentAt || 0);
      const seekDelta = Math.abs(window.__evwSeekTarget - (window.__evwSeekOrigin || 0));
      const tol = Math.min(12, Math.max(1.5, seekDelta * 0.35));
      const jumped = elapsed > 250 && !rawBuffering && Math.abs(cur - (window.__evwSeekOrigin || 0)) > 1.5;
      if (Math.abs(cur - window.__evwSeekTarget) < tol || jumped || now > (window.__evwSeekTargetUntil || 0)) {
        window.__evwSeekTarget = null;
        window.__evwSeekTargetUntil = 0;
        window.__evwPendingSeekSec = null;
      } else {
        cur = window.__evwSeekTarget;
        buffering = rawBuffering || elapsed < 600;
      }
    }
    return {
      hasVideo: true,
      paused: tp ? !!tp.paused : !!v.paused,
      buffering: buffering,
      currentTime: cur,
      duration: info.duration,
      isLive: info.isLive,
      muted: tp ? !!tp.muted : !!v.muted,
      playbackRate: tp && isFinite(tp.playbackRate) ? tp.playbackRate : (isFinite(v.playbackRate) ? v.playbackRate : 1),
      videoWidth: v.videoWidth || 0,
      videoHeight: v.videoHeight || 0,
      title: document.title || ''
    };
  }

  function isWatchLabel(txt) {
    const t = (txt || '').trim().toLowerCase();
    if (!t) return false;
    if (/(buy|ticket|purchase|subscribe|sign\s*in|log\s*in|close|read\s*more|share|cancel|acheter)/.test(t)) return false;
    return /(watch|play|resume|rewatch|continue|enter\s*stream|regarder|reprendre)/.test(t);
  }

  function getDialogActionButtons(dlg) {
    if (!dlg) return [];
    return Array.from(dlg.querySelectorAll('button, a')).filter(b => {
      if (b.disabled || b.getAttribute('aria-disabled') === 'true' || b.classList.contains('close-btn')) return false;
      const txt = (b.textContent || '').trim();
      if (!txt || /^read\s*(?:more|less)$/i.test(txt) || /^close$/i.test(txt)) return false;
      return true;
    });
  }

  function findEventDialog() {
    return Array.from(document.querySelectorAll('[role="dialog"]'))
      .find(d => d.id !== 'cookiescript_injected' && !d.querySelector('input[type="email"]')) || null;
  }

  function scrapeDialogState() {
    const dlg = findEventDialog();
    if (!dlg) {
      return { open: false, title: '', description: '', imageUrl: '', actions: [] };
    }
    const expandTries = dlg.__evwExpandTries || 0;
    if (expandTries < 4) {
      const rmBtn = Array.from(dlg.querySelectorAll('button, a')).find(b => /^read\s*more$/i.test((b.textContent || '').trim()));
      if (rmBtn) {
        dlg.__evwExpandTries = expandTries + 1;
        rmBtn.click();
      }
    }
    const h = dlg.querySelector('h1, h2');
    const title = h ? h.textContent.trim() : '';
    const p = dlg.querySelector('p');
    const rawDesc = p ? (p.innerText || p.textContent || '') : '';
    const description = rawDesc
      .trim()
      .replace(/(?:\.\.\.|…)?\s*read\s*(?:more|less)\s*$/i, '')
      .replace(/\n{3,}/g, '\n\n')
      .trim();
    const imgs = Array.from(dlg.querySelectorAll('img')).filter(im => {
      const s = (im.currentSrc || im.src || '').toLowerCase();
      if (!s || s.endsWith('.svg') || s.includes('icon')) return false;
      return !(im.naturalWidth > 0 && im.naturalWidth < 120);
    });
    imgs.sort((a, b) => (b.naturalWidth || 0) - (a.naturalWidth || 0));
    const imageUrl = imgs.length ? (imgs[0].currentSrc || imgs[0].src || '') : '';
    const btns = getDialogActionButtons(dlg);
    const actions = btns.map((b, idx) => {
      const label = (b.textContent || '').trim();
      const lower = label.toLowerCase();
      let kind = 'other';
      if (isWatchLabel(label)) kind = 'watch';
      else if (/(buy|ticket|purchase|acheter)/.test(lower)) kind = 'buy';
      else if (/(sign\s*in|log\s*in|connexion)/.test(lower)) kind = 'signin';
      return { index: idx, label: label, kind: kind };
    });
    return { open: true, title: title, description: description, imageUrl: imageUrl, actions: actions };
  }

  function waitAndBootVideo() {
    const boot = () => {
      const v = activeVideo();
      if (!v) return false;
      try { v.preload = 'auto'; } catch (e) {}
      window.__evwBridge.setPlayerOnly(true);
      window.__evwBridge.ensurePlaying();
      pushUpdates();
      return true;
    };
    if (boot()) return;
    const obs = new MutationObserver(() => {
      if (boot()) obs.disconnect();
    });
    if (document.body) obs.observe(document.body, { childList: true, subtree: true });
    setTimeout(() => obs.disconnect(), 8000);
  }

  function autoClickWatch() {
    const tryClick = () => {
      if (activeVideo()) { waitAndBootVideo(); return true; }
      const dlg = findEventDialog();
      const scope = dlg || (document.querySelector('main') || document.body);
      const btns = Array.from(scope.querySelectorAll('button, a')).filter(b => !b.disabled && b.getAttribute('aria-disabled') !== 'true' && !b.classList.contains('close-btn'));
      const target = btns.find(b => isWatchLabel(b.textContent));
      if (target) { target.click(); waitAndBootVideo(); return true; }
      return false;
    };
    if (tryClick()) return;
    const obs = new MutationObserver(() => {
      if (tryClick()) obs.disconnect();
    });
    if (document.body) obs.observe(document.body, { childList: true, subtree: true, attributes: true, attributeFilter: ['disabled', 'aria-disabled', 'class'] });
    setTimeout(() => obs.disconnect(), 5000);
  }

  window.__evwBridge = {
    openTile(sIdx, tIdx, titleText) {
      resetSeekState();
      window.__evwUserMuted = false;
      window.__evwLaunching = true;
      const closeBtn = document.querySelector('[role="dialog"] button.close-btn');
      if (closeBtn) closeBtn.click();

      let attempts = 0;
      const tryOpen = () => {
        const carousels = Array.from(document.querySelectorAll('div.schedule-carousel'));
        if (!carousels.length) {
          if (attempts === 0) {
            const logo = document.querySelector('header#mainNav a.logo[href="/"]');
            if (logo) logo.click();
          }
          attempts++;
          if (attempts < 40) setTimeout(tryOpen, 80);
          return false;
        }
        let btn = null;
        const car = carousels[sIdx];
        if (car) {
          btn = Array.from(car.querySelectorAll('button.schedule-tile'))[tIdx] || null;
        }
        if (!btn && titleText) {
          const allBtns = Array.from(document.querySelectorAll('button.schedule-tile'));
          btn = allBtns.find(b => {
            const h2 = b.querySelector('h2');
            return h2 && h2.textContent.trim().toLowerCase() === titleText.trim().toLowerCase();
          }) || null;
        }
        if (btn) {
          btn.click();
          autoClickWatch();
          return true;
        }
        attempts++;
        if (attempts < 40) setTimeout(tryOpen, 150);
        return false;
      };
      return tryOpen();
    },
    openSignIn() {
      let attempts = 0;
      const tryClick = () => {
        if (document.querySelector('[role="dialog"] input[type="email"], [role="dialog"] button.kiswe-button')) {
          return true;
        }
        const btn = document.querySelector('header#mainNav button.nav-sign-in-button-bg');
        if (btn) {
          btn.click();
          return true;
        }
        attempts++;
        if (attempts < 20) setTimeout(tryClick, 300);
        return false;
      };
      return tryClick();
    },
    goHome() {
      resetSeekState();
      window.__evwUserMuted = false;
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
    ensurePlaying() {
      const tp = getTheoPlayer();
      if (tp) {
        tp.muted = false;
        if (tp.volume === 0) tp.volume = 1;
        if (tp.paused) tp.play();
        return;
      }
      const v = activeVideo();
      if (v && v.muted) {
        this.setMuted(false);
        if (v.volume === 0) v.volume = 1;
      }
      const playBtn = queryAllDocs('button.play-pause-btn[aria-label="Play"]');
      if (playBtn) {
        playBtn.el.click();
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
      const tp = getTheoPlayer();
      if (tp) {
        if (tp.paused) tp.play();
        else tp.pause();
        setTimeout(pushUpdates, 60);
        return;
      }
      const btn = queryAllDocs('button.play-pause-btn');
      if (btn) {
        btn.el.click();
        setTimeout(pushUpdates, 60);
        return;
      }
      const v = activeVideo();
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

      const findSkipBtn = () => delta > 0
        ? (queryAllDocs('button[aria-label="Forward 10 Seconds"]') || queryAllDocs('button[aria-label*="Forward" i]'))
        : (queryAllDocs('button[aria-label="Rewind 10 Seconds"]') || queryAllDocs('button[aria-label*="Rewind" i]'));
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
        return;
      }

      if (!isBitmovinActive()) {
        const range = getSeekRange(v);
        const vBase = usePending ? window.__evwPendingSeekSec : (v.currentTime - range.start);
        this.seekTo(vBase + delta);
        return;
      }

      if (info.duration > 0 && findTimeSlider()) {
        this.seekTo(base + delta);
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
    }
  };

  let lastCat = '';
  let lastPl = '';
  let lastDlg = '';
  function pushUpdates() {
    if (!window.EvwNative) return;
    if (document.body && !document.body.classList.contains('evwlite-player-only')) {
      const cat = JSON.stringify(scrapeCatalog());
      if (cat !== lastCat) {
        lastCat = cat;
        window.EvwNative.onCatalogJson(cat);
      }
      if (window.EvwNative.onDialogJson) {
        const dlg = JSON.stringify(scrapeDialogState());
        if (dlg !== lastDlg) {
          lastDlg = dlg;
          window.EvwNative.onDialogJson(dlg);
        }
      }
    }
    const pl = JSON.stringify(scrapePlayerState());
    if (pl !== lastPl) {
      lastPl = pl;
      window.EvwNative.onPlayerJson(pl);
    }
  }

  function scheduleNextPush() {
    const isPlayer = document.body && document.body.classList.contains('evwlite-player-only');
    if (isPlayer) window.__evwLaunching = false;
    const isLaunching = !isPlayer && (window.__evwLaunching || location.pathname.indexOf('/event') === 0);
    const delayMs = isPlayer ? 250 : (isLaunching ? 200 : 1200);
    setTimeout(() => {
      pushUpdates();
      scheduleNextPush();
    }, delayMs);
  }
  setTimeout(() => {
    pushUpdates();
    scheduleNextPush();
  }, 150);

  let obsTimer = null;
  const initObserver = new MutationObserver(() => {
    if (document.querySelector('div.schedule-carousel button.schedule-tile')) {
      clearTimeout(obsTimer);
      obsTimer = setTimeout(() => {
        pushUpdates();
        if (lastCat && !lastCat.includes('"sections":[]')) {
          initObserver.disconnect();
        }
      }, 80);
    }
  });
  if (document.body) {
    initObserver.observe(document.body, { childList: true, subtree: true });
  }
})();
"""
