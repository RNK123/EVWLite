package com.evwlite.app.ui

internal const val PORTAL_BRIDGE_SCRAPERS_JS = """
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
      if (!cachedVideoEntry.v.paused || document.getElementsByTagName('video').length <= 1) {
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

  const LIVE_STATUS_RE = /\b(live now|en direct|watch live|live|direct)\b/i;
  const UPCOMING_STATUS_RE = /\b(upcoming|à venir|a venir|coming soon|starts in|pre-?order|bientôt|bientot)\b/i;

  function inferTileStatus(btn, title, subtitle, duration) {
    const attrStatus = (btn.getAttribute('data-status') || btn.getAttribute('data-event-status') || '').trim().toLowerCase();
    if (attrStatus === 'live' || attrStatus === 'upcoming' || attrStatus === 'replay') return attrStatus;
    const badgeTexts = [];
    btn.querySelectorAll('.inner-tile .absolute, [class*="live"], [class*="upcoming"], [class*="replay"], [class*="badge"]').forEach(el => {
      const txt = (el.textContent || '').trim();
      if (txt && txt.length <= 40) badgeTexts.push(txt);
    });
    const badgeJoined = badgeTexts.join(' ');
    const fullText = title + ' ' + subtitle + ' ' + badgeJoined;
    if (LIVE_STATUS_RE.test(badgeJoined) || LIVE_STATUS_RE.test(title) || LIVE_STATUS_RE.test(subtitle)) return 'live';
    if (UPCOMING_STATUS_RE.test(badgeJoined) || UPCOMING_STATUS_RE.test(fullText)) return 'upcoming';
    if (duration) return 'replay';
    return 'upcoming';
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
        if (img && img.loading === 'lazy' && !img.dataset.evwEager) {
          img.dataset.evwEager = '1';
          img.loading = 'eager';
        }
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
        const subtitle = pEl ? pEl.textContent.trim() : '';
        if (title) {
          tiles.push({
            sectionIdx: sIdx,
            tileIdx: tIdx,
            title: title,
            subtitle: subtitle,
            duration: duration,
            thumbnailUrl: thumb,
            progress: isFinite(progress) ? progress : 0,
            status: inferTileStatus(btn, title, subtitle, duration)
          });
        }
      });
      if (tiles.length > 0) {
        sections.push({ title: secTitle, tiles: tiles });
      }
    });
    if (sections.length === 0) {
      const heroContainers = Array.from(document.querySelectorAll('section[class*="hero"], div[class*="hero-banner"], div[class*="upcoming"], [data-testid*="hero"]'));
      const fallbackTiles = [];
      heroContainers.forEach((box, idx) => {
        const btn = box.querySelector('button.schedule-tile, a[href*="/event"], button');
        if (!btn) return;
        const hEl = box.querySelector('h1, h2, h3');
        const pEl = box.querySelector('p');
        const img = box.querySelector('img');
        if (img && img.loading === 'lazy' && !img.dataset.evwEager) {
          img.dataset.evwEager = '1';
          img.loading = 'eager';
        }
        const title = hEl ? hEl.textContent.trim() : '';
        const subtitle = pEl ? pEl.textContent.trim() : '';
        const thumb = img ? (img.currentSrc || img.src || img.getAttribute('data-src') || '') : '';
        if (title && (thumb || btn)) {
          fallbackTiles.push({
            sectionIdx: 0,
            tileIdx: idx,
            title: title,
            subtitle: subtitle,
            duration: '',
            thumbnailUrl: thumb,
            progress: 0,
            status: inferTileStatus(btn, title, subtitle, '')
          });
        }
      });
      if (fallbackTiles.length > 0) {
        sections.push({ title: 'À la une', tiles: fallbackTiles });
      }
    }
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

  let tickDocsCache = null;
  function withTickDocs(fn) {
    if (tickDocsCache !== null) return fn();
    tickDocsCache = [];
    try {
      tickDocsCache.push(document);
      for (const fr of document.querySelectorAll('iframe')) {
        try {
          if (fr.contentDocument) tickDocsCache.push(fr.contentDocument);
        } catch (e) {}
      }
      return fn();
    } finally {
      tickDocsCache = null;
    }
  }

  function allDocs() {
    if (tickDocsCache !== null) return tickDocsCache;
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

  function isBitmovinPlayerLike(obj) {
    return !!(obj && typeof obj === 'object' &&
      typeof obj.seek === 'function' &&
      typeof obj.getCurrentTime === 'function' &&
      typeof obj.getDuration === 'function' &&
      typeof obj.play === 'function' &&
      typeof obj.pause === 'function');
  }

  let cachedBitmovinPlayer = null;
  let lastBitmovinScanAt = 0;
  function scanBitmovinCandidate(root, seen) {
    if (!root || typeof root !== 'object' || seen.has(root) || seen.size > 80) return null;
    seen.add(root);
    if (isBitmovinPlayerLike(root)) return root;
    let keys;
    try { keys = Object.keys(root); } catch (e) { return null; }
    const limit = Math.min(keys.length, 32);
    for (let i = 0; i < limit; i++) {
      let val;
      try { val = root[keys[i]]; } catch (e) { continue; }
      if (!val || typeof val !== 'object') continue;
      if (isBitmovinPlayerLike(val)) return val;
      if (val.current && isBitmovinPlayerLike(val.current)) return val.current;
    }
    return null;
  }

  function getBitmovinPlayer(forceScan) {
    if (cachedBitmovinPlayer) {
      try {
        if (typeof cachedBitmovinPlayer.isDestroyed === 'function' && cachedBitmovinPlayer.isDestroyed()) {
          cachedBitmovinPlayer = null;
        } else {
          return cachedBitmovinPlayer;
        }
      } catch (e) {
        cachedBitmovinPlayer = null;
      }
    }
    const now = Date.now();
    if (!forceScan && now - lastBitmovinScanAt < 2000) return null;
    lastBitmovinScanAt = now;

    const docList = allDocs();
    for (const doc of docList) {
      const win = doc.defaultView || window;
      if (!win) continue;
      for (const k of ['__evwBitmovinPlayer', 'bitmovinPlayer', 'bmPlayer', 'player']) {
        try {
          if (isBitmovinPlayerLike(win[k])) {
            cachedBitmovinPlayer = win[k];
            return cachedBitmovinPlayer;
          }
        } catch (e) {}
      }
    }

    const seen = new Set();
    const selectors = ['.bm-wrapper', '.player-controls', 'button[aria-label="Forward 10 Seconds"]', 'video'];
    for (const doc of docList) {
      for (const sel of selectors) {
        const el = doc.querySelector(sel);
        if (!el) continue;
        if (isBitmovinPlayerLike(el.player)) { cachedBitmovinPlayer = el.player; return cachedBitmovinPlayer; }
        if (isBitmovinPlayerLike(el.bitmovinPlayer)) { cachedBitmovinPlayer = el.bitmovinPlayer; return cachedBitmovinPlayer; }

        let keys;
        try { keys = Object.keys(el); } catch (e) { keys = []; }
        for (const k of keys) {
          if (k.startsWith('__reactFiber$') || k.startsWith('__reactInternalInstance$')) {
            let fiber = el[k];
            for (let hops = 0; fiber && hops < 35; hops++, fiber = fiber.return) {
              const found = scanBitmovinCandidate(fiber.stateNode, seen) ||
                            scanBitmovinCandidate(fiber.memoizedProps, seen);
              if (found) { cachedBitmovinPlayer = found; return found; }
              let st = fiber.memoizedState;
              for (let hi = 0; st && hi < 25; hi++, st = st.next) {
                const ms = st.memoizedState;
                if (isBitmovinPlayerLike(ms)) { cachedBitmovinPlayer = ms; return ms; }
                if (ms && typeof ms === 'object') {
                  if (isBitmovinPlayerLike(ms.current)) { cachedBitmovinPlayer = ms.current; return ms.current; }
                  const f2 = scanBitmovinCandidate(ms, seen);
                  if (f2) { cachedBitmovinPlayer = f2; return f2; }
                }
              }
            }
          }
        }

        let vc = el.__vueParentComponent;
        for (let hops = 0; vc && hops < 30; hops++, vc = vc.parent) {
          const found = scanBitmovinCandidate(vc.setupState, seen) ||
                        scanBitmovinCandidate(vc.props, seen) ||
                        scanBitmovinCandidate(vc.ctx, seen);
          if (found) { cachedBitmovinPlayer = found; return found; }
        }
        let v2 = el.__vue__;
        for (let hops = 0; v2 && hops < 30; hops++, v2 = v2['\u0024parent']) {
          const found = scanBitmovinCandidate(v2['\u0024data'], seen) ||
                        scanBitmovinCandidate(v2['\u0024props'], seen) ||
                        scanBitmovinCandidate(v2, seen);
          if (found) { cachedBitmovinPlayer = found; return found; }
        }
      }
    }
    return null;
  }

  function parseTimeText(str) {
    const parts = (str || '').trim().split(':').map(Number);
    if (parts.some(n => !isFinite(n))) return NaN;
    if (parts.length === 2) return parts[0] * 60 + parts[1];
    if (parts.length === 3) return parts[0] * 3600 + parts[1] * 60 + parts[2];
    return NaN;
  }

  let cachedKisweTimeNodes = null;
  function readKisweTimes() {
    if (cachedKisweTimeNodes && cachedKisweTimeNodes.length >= 2 &&
        cachedKisweTimeNodes.every(n => n && n.isConnected)) {
      const valid = [];
      for (const n of cachedKisweTimeNodes) {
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
    cachedKisweTimeNodes = null;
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
        cachedKisweTimeNodes = nodes;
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
    const bp = getBitmovinPlayer(false);
    if (bp) {
      try {
        const bpLive = typeof bp.isLive === 'function' && !!bp.isLive();
        const bpDur = bp.getDuration();
        const bpCur = bp.getCurrentTime();
        if (!bpLive && isFinite(bpDur) && bpDur > 0 && isFinite(bpCur)) {
          return { currentTime: Math.max(0, bpCur), duration: bpDur, isLive: false, rangeStart: 0 };
        }
      } catch (e) {}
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
      const cx = Math.round(rect.left + rect.width * clamped);
      const cy = Math.round(rect.top + rect.height / 2);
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

  let lastTimeUpdatePushAt = 0;
  function attachVideoListeners(v) {
    if (!v || v.__evwListenersAttached) return;
    v.__evwListenersAttached = true;
    const onState = () => { pushUpdates(); };
    ['play', 'pause', 'playing', 'waiting', 'seeking', 'seeked', 'volumechange', 'ratechange', 'loadedmetadata'].forEach(ev => {
      v.addEventListener(ev, onState, { passive: true });
    });
    v.addEventListener('timeupdate', () => {
      if (pollingPaused) return;
      const now = Date.now();
      if (now - lastTimeUpdatePushAt >= 250) {
        lastTimeUpdatePushAt = now;
        pushUpdates();
      }
    }, { passive: true });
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
    cachedKisweTimeNodes = null;
    cachedBitmovinPlayer = null;
    lastBitmovinScanAt = 0;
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
      .find(d => d.id !== 'cookiescript_injected' && !d.querySelector('input[type="email"], input[type="password"]')) || null;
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

  let activeBootObs = null;
  let activeBootTimer = null;
  let activeWatchObs = null;
  let activeWatchTimer = null;

  let activeBootPoll = null;
  let activeAutoPlayTimer = null;

  function cancelTransientObservers() {
    if (activeBootObs) { activeBootObs.disconnect(); activeBootObs = null; }
    if (activeBootTimer) { clearTimeout(activeBootTimer); activeBootTimer = null; }
    if (activeBootPoll) { clearInterval(activeBootPoll); activeBootPoll = null; }
    if (activeWatchObs) { activeWatchObs.disconnect(); activeWatchObs = null; }
    if (activeWatchTimer) { clearTimeout(activeWatchTimer); activeWatchTimer = null; }
    if (activeAutoPlayTimer) { clearTimeout(activeAutoPlayTimer); activeAutoPlayTimer = null; }
  }

  function waitAndBootVideo() {
    cancelTransientObservers();
    const stopBoot = () => {
      if (activeBootObs) { activeBootObs.disconnect(); activeBootObs = null; }
      if (activeBootTimer) { clearTimeout(activeBootTimer); activeBootTimer = null; }
      if (activeBootPoll) { clearInterval(activeBootPoll); activeBootPoll = null; }
    };
    const boot = () => {
      const v = activeVideo();
      if (!v) return false;
      try { v.preload = 'auto'; } catch (e) {}
      window.__evwBridge.setPlayerOnly(true);
      window.__evwBridge.ensurePlaying();
      if (v.readyState < 2 && !getTheoPlayer()) {
        const onReady = () => {
          if (v.isConnected && v.paused && !window.__evwUserPaused) {
            window.__evwBridge.ensurePlaying();
          }
        };
        v.addEventListener('canplay', onReady, { once: true, passive: true });
        v.addEventListener('loadedmetadata', onReady, { once: true, passive: true });
      }
      pushUpdates();
      stopBoot();
      return true;
    };
    if (boot()) return;
    const obs = new MutationObserver(() => { boot(); });
    activeBootObs = obs;
    if (document.body) {
      obs.observe(document.body, {
        childList: true,
        subtree: true,
        attributes: true,
        attributeFilter: ['src', 'class', 'style']
      });
    }
    activeBootPoll = setInterval(() => { boot(); }, 250);
    activeBootTimer = setTimeout(stopBoot, 12000);
  }

  function autoClickWatch() {
    cancelTransientObservers();
    let watchThrottleTimer = null;
    const stopWatch = () => {
      if (watchThrottleTimer) { clearTimeout(watchThrottleTimer); watchThrottleTimer = null; }
      if (activeWatchObs) { activeWatchObs.disconnect(); activeWatchObs = null; }
      if (activeWatchTimer) { clearTimeout(activeWatchTimer); activeWatchTimer = null; }
    };
    const tryClick = () => {
      if (activeVideo()) { stopWatch(); waitAndBootVideo(); return true; }
      const dlg = findEventDialog();
      const scope = dlg || (document.querySelector('main') || document.body);
      if (!scope) return false;
      const btns = Array.from(scope.querySelectorAll('button, a')).filter(b => !b.disabled && b.getAttribute('aria-disabled') !== 'true' && !b.classList.contains('close-btn'));
      const target = btns.find(b => isWatchLabel(b.textContent));
      if (target) { stopWatch(); target.click(); waitAndBootVideo(); return true; }
      return false;
    };
    if (tryClick()) return;
    const targetRoot = findEventDialog() || document.querySelector('main') || document.body;
    const obs = new MutationObserver(() => {
      if (watchThrottleTimer) return;
      watchThrottleTimer = setTimeout(() => {
        watchThrottleTimer = null;
        tryClick();
      }, 120);
    });
    activeWatchObs = obs;
    if (targetRoot) obs.observe(targetRoot, { childList: true, subtree: true, attributes: true, attributeFilter: ['disabled', 'aria-disabled', 'class'] });
    activeWatchTimer = setTimeout(stopWatch, 10000);
  }
"""
