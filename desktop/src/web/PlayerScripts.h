#pragma once

#include <QString>
#include <QWebEngineScript>

namespace evw {

inline QWebEngineScript makePlayerEnhancerScript() {
    QWebEngineScript script;
    script.setName(QStringLiteral("evwlite-player-enhancer"));
    script.setInjectionPoint(QWebEngineScript::DocumentReady);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(true);
    script.setSourceCode(QStringLiteral(R"JS(
(function() {
  if (window.__evwLiteInstalled) return;
  window.__evwLiteInstalled = true;

  const style = document.createElement('style');
  style.textContent = `
    #evwlite-osd {
      position: fixed;
      top: 72px;
      left: 50%;
      transform: translateX(-50%);
      z-index: 2147483647;
      background: rgba(6, 8, 12, 0.88);
      backdrop-filter: blur(12px);
      color: #FFFFFF;
      border: 1px solid rgba(255, 255, 255, 0.14);
      border-bottom: 3px solid #E8112D;
      border-radius: 8px;
      padding: 9px 20px;
      font: italic 900 14px/1.2 Inter, system-ui, -apple-system, sans-serif;
      letter-spacing: 0.6px;
      box-shadow: 0 8px 24px rgba(0, 0, 0, 0.45);
      pointer-events: none;
      opacity: 0;
      transition: opacity 0.18s ease;
    }
    body.evwlite-player-only header#mainNav,
    body.evwlite-player-only footer,
    body.evwlite-player-only #cookiescript_injected {
      display: none !important;
    }
    body.evwlite-player-only {
      background: #000 !important;
      overflow: hidden !important;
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
      inset: 0 !important;
      width: 100vw !important;
      height: 100vh !important;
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
    body.evwlite-player-only.evwlite-hide-cursor,
    body.evwlite-player-only.evwlite-hide-cursor * {
      cursor: none !important;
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

  let osdTimer = null;
  function showOsd(text) {
    let el = document.getElementById('evwlite-osd');
    if (!el) {
      el = document.createElement('div');
      el.id = 'evwlite-osd';
      document.body.appendChild(el);
    }
    el.textContent = text;
    el.style.opacity = '1';
    clearTimeout(osdTimer);
    osdTimer = setTimeout(() => { el.style.opacity = '0'; }, 1100);
  }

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

  function isEditable(el) {
    if (!el) return false;
    const tag = (el.tagName || '').toLowerCase();
    return tag === 'input' || tag === 'textarea' || tag === 'select' || el.isContentEditable;
  }

  const TIME_TEXT_RE = /^\d+:\d{2}(:\d{2})?$/;

  function scrapeCatalog() {
    if (document.body && document.body.classList.contains('evwlite-player-only')) {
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
    return { loggedIn: loggedIn, authKnown: authKnown, hasSignInModal: hasSignInModal, loading: sections.length === 0, sections: sections };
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
    return { dragger: hit.el, wrapper, track, doc: hit.doc, win: hit.win };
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
      return { hasVideo: false, paused: true, buffering: false, currentTime: 0, duration: 0, isLive: false, muted: false, volume: 1, playbackRate: 1, videoWidth: 0, videoHeight: 0, title: document.title || '', errorMessage: '' };
    }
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
    const errMsg = v.error ? ('Erreur média code ' + v.error.code + (v.error.message ? ': ' + v.error.message : '')) : '';
    return {
      hasVideo: true,
      paused: tp ? !!tp.paused : !!v.paused,
      buffering: buffering,
      currentTime: cur,
      duration: info.duration,
      isLive: info.isLive,
      muted: tp ? !!tp.muted : !!v.muted,
      volume: tp && isFinite(tp.volume) ? tp.volume : (isFinite(v.volume) ? v.volume : 1),
      playbackRate: tp && isFinite(tp.playbackRate) ? tp.playbackRate : (isFinite(v.playbackRate) ? v.playbackRate : 1),
      videoWidth: v.videoWidth || 0,
      videoHeight: v.videoHeight || 0,
      title: document.title || '',
      errorMessage: errMsg,
      lastActivityMs: window.__evwLastPointerMs || 0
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
    const actions = getDialogActionButtons(dlg).map((b, idx) => {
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
      const scope = dlg || document.querySelector('main') || document.body;
      if (!scope) return false;
      const btns = Array.from(scope.querySelectorAll('button, a')).filter(b =>
        !b.disabled && b.getAttribute('aria-disabled') !== 'true' && !b.classList.contains('close-btn'));
      const target = btns.find(b => isWatchLabel(b.textContent));
      if (target) { target.click(); waitAndBootVideo(); return true; }
      return false;
    };
    if (tryClick()) return;
    const obs = new MutationObserver(() => {
      if (tryClick()) obs.disconnect();
    });
    if (document.body) obs.observe(document.body, {
      childList: true,
      subtree: true,
      attributes: true,
      attributeFilter: ['disabled', 'aria-disabled', 'class']
    });
    setTimeout(() => obs.disconnect(), 6000);
  }

  window.__evwBridge = {
    snapshot() {
      return JSON.stringify({ catalog: scrapeCatalog(), player: scrapePlayerState(), dialog: scrapeDialogState() });
    },
    playerSnapshot() {
      return JSON.stringify(scrapePlayerState());
    },
    openTile(sIdx, tIdx, titleText) {
      resetSeekState();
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
        if (car) btn = Array.from(car.querySelectorAll('button.schedule-tile'))[tIdx] || null;
        if (!btn && titleText) {
          btn = Array.from(document.querySelectorAll('button.schedule-tile')).find(b => {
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
      resetSeekState();
      const v = activeVideo();
      if (v && !v.paused) v.pause();
      document.body.classList.remove('evwlite-player-only');
      const logo = document.querySelector('header#mainNav a.logo[href="/"]');
      if (logo) logo.click();
      else location.href = 'https://live.evwsports.com/';
    },
    clickDialogAction(actionIdx) {
      const dlg = findEventDialog();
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
    ensurePlaying() {
      const applyPreferredAudio = () => {
        if (window.__evwAudioConfigured) {
          this.applyAudioState(window.__evwPreferredVol, window.__evwPreferredMuted, window.__evwLastNonZeroVol);
        }
      };
      const tp = getTheoPlayer();
      if (tp) {
        applyPreferredAudio();
        if (tp.paused) tp.play();
        return;
      }
      applyPreferredAudio();
      const playBtn = queryAllDocs('button.play-pause-btn[aria-label="Play"]');
      if (playBtn) {
        playBtn.el.click();
        return;
      }
      const v = activeVideo();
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
      const tp = getTheoPlayer();
      if (tp) {
        if (tp.paused) tp.play();
        else tp.pause();
        return;
      }
      const btn = queryAllDocs('button.play-pause-btn');
      if (btn) {
        btn.el.click();
        return;
      }
      const v = activeVideo();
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
    if (key === ' ' || key === 'k' || key === 'K') {
      e.preventDefault(); e.stopPropagation();
      const wasPaused = v.paused;
      window.__evwBridge.playPause();
      showOsd(wasPaused ? 'Lecture' : 'Pause');
    } else if (key === 'm' || key === 'M') {
      e.preventDefault(); e.stopPropagation();
      const wasMuted = !!v.muted || v.volume <= 0.005;
      window.__evwBridge.toggleMute();
      showOsd(!wasMuted ? 'Muet' : ('Son ' + Math.round((window.__evwPreferredVol || v.volume || 1) * 100) + '%'));
    } else if (key === 'f' || key === 'F') {
      e.preventDefault(); e.stopPropagation();
      if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
      else { const t = v.closest('[class*="player"], [id*="player"]') || v; (t.requestFullscreen || v.requestFullscreen).call(t).catch(() => {}); }
    } else if (key === 'ArrowLeft') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(-5); showOsd('-5s'); }
    else if (key === 'ArrowRight') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(5); showOsd('+5s'); }
    else if (key === 'j' || key === 'J') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(-10); showOsd('-10s'); }
    else if (key === 'l' || key === 'L') { e.preventDefault(); e.stopPropagation(); window.__evwBridge.seekBy(10); showOsd('+10s'); }
    else if (key === 'ArrowUp') { e.preventDefault(); e.stopPropagation(); const baseVol = v.muted ? 0 : v.volume; const nv = Math.min(1, baseVol + 0.05); window.__evwBridge.setVolume(nv); showOsd('Volume ' + Math.round(nv * 100) + '%'); }
    else if (key === 'ArrowDown') { e.preventDefault(); e.stopPropagation(); const baseVol = v.muted ? 0 : v.volume; const nv = Math.max(0, baseVol - 0.05); window.__evwBridge.setVolume(nv); showOsd('Volume ' + Math.round(nv * 100) + '%'); }
    else if (key === '>' || key === '<') {
      e.preventDefault(); e.stopPropagation();
      const next = Math.max(0.5, Math.min(2.0, v.playbackRate + (key === '>' ? 0.25 : -0.25)));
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
)JS"));
    return script;
}

} // namespace evw
