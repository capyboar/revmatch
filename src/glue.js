// RevMatch C/Wasm browser glue: ONLY browser-API access (DOM, events, timers, storage,
// geolocation, wake lock / video, Web Audio nodes). All app logic lives in revmatch.c.
addToLibrary({
  $RM: {
    H: [null, null, null, null],
    free: [],
    putStr: function (s) { var n = lengthBytesUTF8(s) + 1; var p = _malloc(n); stringToUTF8(s, p, n); return p; },
    release: function (h) { if (h > 3) { this.H[h] = null; this.free.push(h); } },
    put: function (o) {
      if (o === null || o === undefined) return 0;
      if (this.free.length) { var i = this.free.pop(); this.H[i] = o; return i; }
      this.H.push(o); return this.H.length - 1;
    },
    g: function (h) { return this.H[h]; },
    S: function (p) { return UTF8ToString(p); },
    watches: {},
    watchSeq: 0,
    ctxSeq: 0,
    ctxs: {},
    wake: null,
    wakePending: false,
    wakeGen: 0,
    video: null,
    videoWanted: false,
    silentAudio: null,
    audioSessionTimer: null,
    ro: null,
    triMQ: null,
    awakeSrc: null,
    call: function (name, args) {
      var f = Module['_' + name];
      return f.apply(null, args || []);
    }
  },

  // ---------- time ----------
  rm_now: function () { return performance.now(); },
  rm_wallclock: function () { return Date.now(); },

  // ---------- handles ----------
  rm_release: function (h) { if (h > 3) { RM.H[h] = null; RM.free.push(h); } },
  rm_same: function (a, b) { return RM.H[a] === RM.H[b] ? 1 : 0; },
  rm_by_id: function (id) { return RM.put(document.getElementById(RM.S(id))); },
  rm_qs: function (root, sel) { var r = root ? RM.H[root] : document; return RM.put(r.querySelector(RM.S(sel))); },
  rm_qsa: function (root, sel) { var r = root ? RM.H[root] : document; return RM.put(Array.prototype.slice.call(r.querySelectorAll(RM.S(sel)))); },
  rm_len: function (list) { var l = RM.H[list]; return l ? l.length : 0; },
  rm_item: function (list, i) { var l = RM.H[list]; return l && l[i] ? RM.put(l[i]) : 0; },
  rm_create: function (tag) { return RM.put(document.createElement(RM.S(tag))); },
  rm_append_body: function (h) { document.body.appendChild(RM.H[h]); },
  rm_closest: function (h, sel) { var e = RM.H[h]; return (e && e.closest && e.closest(RM.S(sel))) ? 1 : 0; },
  rm_closest_h: function (h, sel) { var e = RM.H[h]; return RM.put(e && e.closest ? e.closest(RM.S(sel)) : null); },
  rm_parent: function (h) { var e = RM.H[h]; return RM.put(e ? e.parentNode : null); },
  rm_tag_is: function (h, tag) { var e = RM.H[h]; return e && e.tagName === RM.S(tag) ? 1 : 0; },

  // ---------- text / attributes / classes / style ----------
  rm_set_text: function (h, s) { var e = RM.H[h]; if (e) e.textContent = RM.S(s); },
  rm_get_text: function (h, buf, n) { var e = RM.H[h]; stringToUTF8(e ? String(e.textContent) : '', buf, n); },
  rm_text_eq: function (h, s) { var e = RM.H[h]; return e && e.textContent === RM.S(s) ? 1 : 0; },
  rm_set_html: function (h, s) { var e = RM.H[h]; if (e) e.innerHTML = RM.S(s); },
  rm_set_attr: function (h, n, v) { var e = RM.H[h]; if (e) e.setAttribute(RM.S(n), RM.S(v)); },
  rm_get_attr: function (h, n, buf, len) { var e = RM.H[h]; var v = e ? e.getAttribute(RM.S(n)) : null; if (v === null) return -1; stringToUTF8(v, buf, len); return lengthBytesUTF8(v); },
  rm_data: function (h, n, buf, len) { var e = RM.H[h]; var v = e && e.dataset ? e.dataset[RM.S(n)] : undefined; if (v === undefined) return -1; stringToUTF8(v, buf, len); return lengthBytesUTF8(v); },
  rm_class: function (h, c, mode) {
    var e = RM.H[h]; if (!e) return 0;
    c = RM.S(c);
    if (mode === 1) e.classList.add(c);
    else if (mode === 0) e.classList.remove(c);
    else if (mode === 2) e.classList.toggle(c, true);
    else if (mode === 3) e.classList.toggle(c, false);
    return e.classList.contains(c) ? 1 : 0;
  },
  rm_set_style: function (h, p, v) { var e = RM.H[h]; if (e) e.style.setProperty(RM.S(p), RM.S(v)); },
  rm_set_css: function (h, v) { var e = RM.H[h]; if (e) e.style.cssText = RM.S(v); },
  rm_style_prop: function (h, p, v) {
    var e = RM.H[h]; if (!e) return;
    p = RM.S(p); v = RM.S(v);
    if (p === 'width') e.style.width = v;
    else if (p === 'height') e.style.height = v;
    else if (p === 'transform') e.style.transform = v;
    else if (p === 'zIndex') e.style.zIndex = v;
    else if (p === 'opacity') e.style.opacity = v;
    else if (p === 'visibility') e.style.visibility = v;
    else if (p === 'filter') e.style.filter = v;
    else e.style[p] = v;
  },
  rm_set_hidden: function (h, v) { var e = RM.H[h]; if (e) e.hidden = !!v; },
  rm_get_value: function (h, buf, n) { var e = RM.H[h]; stringToUTF8(e ? String(e.value) : '', buf, n); },
  rm_set_value: function (h, s) { var e = RM.H[h]; if (e) e.value = RM.S(s); },
  rm_sel_range: function (h, which) { var e = RM.H[h]; var v = which ? e.selectionEnd : e.selectionStart; return (v === null || v === undefined) ? -1 : v; },
  rm_computed: function (h, p, buf, n) { var e = RM.H[h]; var v = e ? getComputedStyle(e)[RM.S(p)] : ''; stringToUTF8(String(v), buf, n); },
  rm_rect: function (h, which) { var e = RM.H[h]; if (!e) return 0; var r = e.getBoundingClientRect(); return which ? r.height : r.width; },
  rm_inner: function (which) { return which ? window.innerHeight : window.innerWidth; },
  rm_capture: function (h, pid, release) { var e = RM.H[h]; if (!e) return; try { if (release) e.releasePointerCapture(pid); else e.setPointerCapture(pid); } catch (err) {} },
  rm_doc_hidden: function () { return document.hidden ? 1 : 0; },
  rm_vis_visible: function () { return document.visibilityState === 'visible' ? 1 : 0; },
  rm_clear_selection: function () { try { var s = window.getSelection && window.getSelection(); if (s && s.rangeCount && !s.isCollapsed) s.removeAllRanges(); } catch (x) {} },

  // matrix decomposition for mid-transition carousel position (browser API)
  rm_matrix: function (h, out) {
    var e = RM.H[h];
    try {
      var t = getComputedStyle(e).transform;
      var m = new DOMMatrixReadOnly(t === 'none' ? undefined : t);
      HEAPF64[out >> 3] = m.m41; HEAPF64[(out >> 3) + 1] = m.m42;
      return 1;
    } catch (err) { return 0; }
  },
  rm_track_matrix: function (h, vertical) {
    var e = RM.H[h]; var px = 0;
    try { var t = getComputedStyle(e).transform; var m = new DOMMatrixReadOnly(t === 'none' ? undefined : t); px = vertical ? m.m42 : m.m41; } catch (err) { px = 0; }
    return px;
  },

  // ---------- media queries ----------
  rm_tri_matches: function () {
    if (!RM.triMQ) RM.triMQ = window.matchMedia('(orientation: portrait) and (max-width: 600px)');
    return RM.triMQ.matches ? 1 : 0;
  },
  rm_mq: function (q) { return window.matchMedia(RM.S(q)).matches ? 1 : 0; },
  rm_force_sim: function () { return /[?&]sim=1(?:&|$)/.test(location.search) ? 1 : 0; },

  // ---------- storage ----------
  rm_ls_get: function (k, buf, n) {
    var v = null;
    try { v = localStorage.getItem(RM.S(k)); } catch (e) { return -2; }
    if (v === null) return -1;
    stringToUTF8(v, buf, n); return lengthBytesUTF8(v);
  },
  rm_ls_set: function (k, v) { try { localStorage.setItem(RM.S(k), RM.S(v)); } catch (e) {} },
  rm_ls_remove: function (k) { try { localStorage.removeItem(RM.S(k)); } catch (e) {} },

  // ---------- JS-exact number formatting ----------
  rm_fmt_fixed: function (x, d, buf, n) { stringToUTF8(Number(x).toFixed(d), buf, n); },
  rm_fmt_num: function (x, buf, n) { stringToUTF8(String(x), buf, n); },
  rm_round: function (x) { return Math.round(x); },
  rm_parse_num: function (s) { return Number(RM.S(s)); },

  // ---------- timers / raf ----------
  rm_raf: function (id) { return requestAnimationFrame(function (t) { RM.call('rm_on_raf', [id, t]); }); },
  rm_caf: function (id) { cancelAnimationFrame(id); },
  rm_timeout: function (id, ms) { return setTimeout(function () { RM.call('rm_on_timeout', [id]); }, ms); },
  rm_clear_timeout: function (id) { clearTimeout(id); },

  // ---------- geolocation ----------
  rm_has_geo: function () { return ('geolocation' in navigator) ? 1 : 0; },
  rm_geo_watch: function () {
    var id = ++RM.watchSeq;
    try {
      var wid = navigator.geolocation.watchPosition(
        function (pos) {
          var c = pos.coords;
          var sp = c.speed;
          var has = (typeof sp === 'number') ? 1 : 0;
          RM.call('rm_on_geo', [id, c.latitude, c.longitude, has, has ? sp : 0, (typeof sp === 'number' && isNaN(sp)) ? 1 : 0, pos.timestamp]);
        },
        function (err) { RM.call('rm_on_geo_err', [id, err.code]); },
        { enableHighAccuracy: true, maximumAge: 2000, timeout: 30000 }
      );
      RM.watches[id] = wid;
      return id;
    } catch (e) { return -1; }
  },
  rm_geo_clear: function (id) {
    if (RM.watches[id] !== undefined) { try { navigator.geolocation.clearWatch(RM.watches[id]); } catch (e) {} delete RM.watches[id]; }
  },

  // ---------- wake lock + iOS video fallback ----------
  rm_wake_supported: function () { return ('wakeLock' in navigator) ? 1 : 0; },
  rm_wake_active: function () { return RM.wake ? 1 : 0; },
  rm_wake_pending: function () { return RM.wakePending ? 1 : 0; },
  rm_wake_request: function () {
    try {
      RM.wakePending = true;
      var gen = RM.wakeGen;
      navigator.wakeLock.request('screen').then(function (wl) {
        RM.wakePending = false;
        if (gen !== RM.wakeGen || !RM.call('rm_wake_still_wanted') || document.hidden) { try { wl.release(); } catch (e2) {} return; }
        RM.wake = wl;
        wl.addEventListener('release', function () { if (RM.wake === wl) RM.wake = null; });
      }).catch(function () { RM.wakePending = false; });
    } catch (e) { RM.wakePending = false; }
  },
  rm_wake_release: function () {
    RM.wakeGen++;
    try { if (RM.wake) { var wl = RM.wake; RM.wake = null; wl.release(); } } catch (e) {}
  },
  rm_video_set_src: function (p) { RM.awakeSrc = RM.S(p); },
  rm_video_ensure: function () {
    if (RM.video) return;
    var v = document.createElement('video');
    v.setAttribute('playsinline', '');
    v.setAttribute('webkit-playsinline', '');
    v.setAttribute('muted', '');
    v.setAttribute('loop', '');
    v.setAttribute('disableRemotePlayback', '');
    v.muted = true; v.defaultMuted = true; v.loop = true; v.playsInline = true;
    v.preload = 'auto';
    v.tabIndex = -1;
    v.id = 'awakeVideo';
    v.style.cssText = 'position:fixed;width:1px;height:1px;opacity:0.001;pointer-events:none;left:-10px;top:-10px;';
    v.src = RM.awakeSrc;
    document.body.appendChild(v);
    RM.video = v;
  },
  rm_video_paused: function () { return (!RM.video || RM.video.paused) ? 1 : 0; },
  rm_video_exists: function () { return RM.video ? 1 : 0; },
  rm_video_play: function () {
    var v = RM.video;
    if (!v || !v.paused) return;
    try { var pr = v.play(); if (pr && pr.catch) pr.catch(function () {}); } catch (e) {}
  },
  rm_video_pause: function () { if (RM.video && !RM.video.paused) { try { RM.video.pause(); } catch (e) {} } },

  // ---------- layout observers ----------
  rm_observe_layout: function (h) {
    if (window.ResizeObserver) {
      try {
        RM.ro = new ResizeObserver(function () { RM.call('rm_on_resize_observed'); });
        RM.ro.observe(RM.H[h]);
      } catch (e) {}
    }
    if (!RM.triMQ) RM.triMQ = window.matchMedia('(orientation: portrait) and (max-width: 600px)');
    if (RM.triMQ.addEventListener) RM.triMQ.addEventListener('change', function () { RM.call('rm_on_layout_settle'); });
    else if (RM.triMQ.addListener) RM.triMQ.addListener(function () { RM.call('rm_on_layout_settle'); });
    if (document.fonts && document.fonts.ready) document.fonts.ready.then(function () { RM.call('rm_on_layout_settle'); }).catch(function () {});
  },

  // ---------- audio: Web Audio node access (graph topology & parameters decided in C) ----------
  rm_audio_supported: function () { return (window.AudioContext || window.webkitAudioContext) ? 1 : 0; },
  rm_audio_new_ctx: function (sr) {
    var AC = window.AudioContext || window.webkitAudioContext;
    var c = null;
    if (sr > 0) { try { c = new AC({ sampleRate: sr }); } catch (e) { c = null; } }
    if (!c) { try { c = new AC(); } catch (e) { return 0; } }
    var id = ++RM.ctxSeq;
    RM.ctxs[id] = { ctx: c, nodes: [null] };
    var self = c;
    c.onstatechange = function () { RM.call('rm_on_ctx_state', [id]); };
    return id;
  },
  rm_audio_state: function (id) {
    var C = RM.ctxs[id]; if (!C) return 0;
    var s = C.ctx.state;
    return s === 'running' ? 1 : s === 'suspended' ? 2 : s === 'interrupted' ? 3 : s === 'closed' ? 4 : 5;
  },
  rm_audio_time: function (id) { var C = RM.ctxs[id]; return C ? C.ctx.currentTime : 0; },
  rm_audio_rate: function (id) { var C = RM.ctxs[id]; return C ? C.ctx.sampleRate : 0; },
  rm_audio_resume: function (id, cb) {
    var C = RM.ctxs[id]; if (!C) return;
    try {
      var p = C.ctx.resume();
      if (cb && p && p.then) p.then(function () { RM.call('rm_on_resume', [id, cb]); }).catch(function () {});
      else if (!cb && p && p.catch) p.catch(function () {});
    } catch (e) {}
  },
  rm_audio_close: function (id) {
    var C = RM.ctxs[id]; if (!C) return;
    try { C.ctx.onstatechange = null; } catch (e) {}
    try { var p = C.ctx.close(); if (p && p.catch) p.catch(function () {}); } catch (e) {}
  },
  rm_audio_drop_handler: function (id) { var C = RM.ctxs[id]; if (C) { try { C.ctx.onstatechange = null; } catch (e) {} } },
  $rmnode: function (cid, kind, a, b) {
    var C = RM.ctxs[cid]; var x = C.ctx; var n;
    if (kind === 1) n = x.createGain();
    else if (kind === 2) n = x.createBiquadFilter();
    else if (kind === 3) n = x.createOscillator();
    else if (kind === 4) n = x.createWaveShaper();
    else if (kind === 5) n = x.createBufferSource();
    C.nodes.push(n); return C.nodes.length - 1;
  },
  rm_audio_node: function (cid, kind) { return rmnode(cid, kind); },
  rm_audio_dest: function (cid) { var C = RM.ctxs[cid]; if (C.dest === undefined) { C.nodes.push(C.ctx.destination); C.dest = C.nodes.length - 1; } return C.dest; },
  rm_audio_connect: function (cid, a, b) { var C = RM.ctxs[cid]; C.nodes[a].connect(C.nodes[b]); },
  rm_audio_start: function (cid, n, when, off, hasOff) { var C = RM.ctxs[cid]; var s = C.nodes[n]; if (hasOff) s.start(when, off); else if (when >= 0) s.start(when); else s.start(); },
  rm_audio_stop: function (cid, n, when) { var C = RM.ctxs[cid]; C.nodes[n].stop(when); },
  rm_audio_set_type_osc: function (cid, n, t) { RM.ctxs[cid].nodes[n].type = RM.S(t); },
  rm_audio_set_type_filter: function (cid, n, t) { RM.ctxs[cid].nodes[n].type = RM.S(t); },
  rm_audio_set_loop: function (cid, n) { RM.ctxs[cid].nodes[n].loop = true; },
  rm_audio_param: function (cid, n, p, op, v, t, v0) {
    var nd = RM.ctxs[cid].nodes[n];
    var P = p === 0 ? nd.gain : p === 1 ? nd.frequency : p === 2 ? nd.Q : nd.detune;
    if (op === 0) P.value = v;
    else if (op === 1) P.setValueAtTime(v, t);
    else if (op === 2) P.linearRampToValueAtTime(v, t);
    else if (op === 3) P.exponentialRampToValueAtTime(v, t);
    else if (op === 4) P.setTargetAtTime(v, t, v0);
    else if (op === 5) P.cancelScheduledValues(t);
    return P.value;
  },
  rm_audio_shaper: function (cid, n) {
    var c = new Float32Array(2048);
    for (var i = 0; i < 2048; i++) { var x = i / 1023.5 - 1; c[i] = Math.tanh(x * 2.6) / Math.tanh(2.6) * 0.9; }
    var w = RM.ctxs[cid].nodes[n]; w.curve = c; w.oversample = '4x';
  },
  rm_audio_noise_buf: function (cid) {
    var C = RM.ctxs[cid];
    if (!C.noiseBuf) {
      var len = C.ctx.sampleRate * 2; C.noiseBuf = C.ctx.createBuffer(1, len, C.ctx.sampleRate);
      var d = C.noiseBuf.getChannelData(0);
      for (var i = 0; i < len; i++) d[i] = Math.random() * 2 - 1;
    }
    var src = C.ctx.createBufferSource(); src.buffer = C.noiseBuf; C.nodes.push(src); return C.nodes.length - 1;
  },
  rm_audio_silent_unlock: function (cid) {
    var C = RM.ctxs[cid]; if (!C) return;
    try {
      var b = C.ctx.createBuffer(1, 1, C.ctx.sampleRate || 22050);
      var src = C.ctx.createBufferSource(); src.buffer = b; src.connect(C.ctx.destination); src.start(0);
    } catch (e) {}
  },
  rm_random: function () { return Math.random(); },
  rm_has_audio_session: function () { return navigator.audioSession ? 1 : 0; },
  rm_audio_session: function (t) { if (!navigator.audioSession) return; try { navigator.audioSession.type = RM.S(t); } catch (e) {} },
  rm_silent_audio_init: function (p) {
    try {
      var a = new Audio(RM.S(p));
      a.playsInline = true; a.setAttribute('playsinline', '');
      a.preload = 'auto'; a.muted = false; a.volume = 0.01; a.loop = false;
      RM.silentAudio = a;
    } catch (e) { RM.silentAudio = null; }
  },
  rm_silent_nudge: function () {
    var a = RM.silentAudio; if (!a) return;
    try { a.currentTime = 0; } catch (e) {}
    try { var pr = a.play(); if (pr && pr.catch) pr.catch(function () {}); } catch (e) {}
  },

  // ---------- event wiring: raw browser events forwarded to C ----------
  rm_bind_events: function () {
    function tgt(e) { return RM.put(e.target); }
    function ptr(e) {
      return [e.pointerId, e.pointerType === 'mouse' ? 1 : e.pointerType === 'touch' ? 2 : 3, e.button, e.clientX, e.clientY];
    }
    function on(el, type, fn, opts) { el.addEventListener(type, fn, opts); }
    var capP = { passive: true, capture: true };
    var capN = { capture: true };
    // ignition + keep-awake gestures (capture, passive)
    ['pointerdown', 'touchstart'].forEach(function (ev) {
      on(document, ev, function (e) {
        var h = tgt(e);
        RM.call('rm_on_doc_gesture', [ev === 'pointerdown' ? 1 : 2, h, e.pointerType === 'mouse' ? 1 : 0, e.button]);
        RM.release(h);
      }, capP);
    });
    on(document, 'click', function (e) { var h = tgt(e); RM.call('rm_on_doc_gesture', [3, h, 0, 0]); RM.release(h); }, capP);
    on(document, 'pointerup', function () { RM.call('rm_on_doc_pointerup'); }, capP);
    ['pointerdown', 'touchend', 'click'].forEach(function (ev) {
      on(document, ev, function () { RM.call('rm_on_keepawake_gesture'); }, capP);
    });
    ['touchend', 'mouseup', 'click'].forEach(function (type) {
      on(document, type, function (e) { var h = tgt(e); RM.call('rm_on_gesture_revive', [h]); RM.release(h); }, true);
    });
    on(document, 'visibilitychange', function () { RM.call('rm_on_visibility'); });
    on(window, 'pagehide', function () { RM.call('rm_on_pagehide'); });
    on(window, 'pageshow', function () { RM.call('rm_on_pageshow'); });
    on(window, 'focus', function () { RM.call('rm_on_focus'); });
    on(window, 'blur', function () { RM.call('rm_on_blur'); });
    on(window, 'resize', function () { RM.call('rm_on_resize'); });
    on(window, 'orientationchange', function () { RM.call('rm_on_layout_settle'); });
    on(window, 'load', function () { RM.call('rm_on_layout_settle'); });
    if (window.visualViewport) window.visualViewport.addEventListener('resize', function () { RM.call('rm_on_layout_settle'); });
    function noTouches(e) { if (e.touches && e.touches.length === 0) RM.call('rm_on_no_touches'); }
    on(window, 'touchend', noTouches, true);
    on(window, 'touchcancel', noTouches, true);

    // carousel viewport
    var vp = document.getElementById('carouselViewport');
    on(vp, 'pointerdown', function (e) {
      var p = ptr(e);
      RM.call('rm_on_vp_down', p);
    });
    on(vp, 'pointermove', function (e) {
      var r = RM.call('rm_on_vp_move', [e.pointerId, e.clientX, e.clientY, performance.now()]);
      if (r) e.preventDefault();
    });
    function vpEnd(cancelled) { return function (e) { RM.call('rm_on_vp_end', [e ? e.pointerId : -1, e ? 1 : 0, e ? e.clientX : 0, e ? e.clientY : 0, cancelled]); }; }
    on(vp, 'pointerup', vpEnd(0));
    on(vp, 'pointercancel', vpEnd(1));
    on(vp, 'lostpointercapture', vpEnd(1));
    on(vp, 'wheel', function (e) {
      var r = RM.call('rm_on_wheel', [e.deltaX, e.deltaY]);
      if (r) e.preventDefault();
    }, { passive: false });
    var track = document.getElementById('carouselTrack');
    on(track, 'transitionend', function (e) {
      var h = RM.put(e.target);
      RM.call('rm_on_transitionend', [h, e.propertyName === 'transform' ? 1 : 0, (e.target.classList && e.target.classList.contains('dial-slot')) ? 1 : 0]);
      RM.release(h);
    });

    // simple clicks
    on(document.getElementById('unitToggle'), 'click', function () { RM.call('rm_on_unit_click'); });
    Array.prototype.forEach.call(document.querySelectorAll('.style-btn'), function (b) {
      on(b, 'click', function () { RM.call('rm_on_style_click', [b.dataset.style === 'digital' ? 1 : 0]); });
    });
    Array.prototype.forEach.call(document.querySelectorAll('#modeSwitch .mode-btn'), function (b) {
      on(b, 'click', function () { RM.call('rm_on_mode_click', [b.dataset.mode === 'sim' ? 1 : 0]); });
    });
    var mute = document.getElementById('muteBtn');
    on(mute, 'pointerdown', function () { RM.call('rm_on_mute_down'); });
    on(mute, 'click', function () { RM.call('rm_on_mute_click'); });

    // pedals: which 0 = throttle (slide), 1 = brake (hold)
    function bindPedal(el, which) {
      on(el, 'pointerdown', function (e) { RM.call('rm_on_pedal', [which, 1, e.pointerId, e.clientY]); });
      if (which === 0) on(el, 'pointermove', function (e) { RM.call('rm_on_pedal', [which, 2, e.pointerId, e.clientY]); });
      function rel(e) { RM.call('rm_on_pedal', [which, 3, e && e.pointerId !== undefined ? e.pointerId : -1, 0]); }
      on(el, 'pointerup', rel);
      on(el, 'pointercancel', rel);
      on(el, 'lostpointercapture', rel);
      on(window, 'pointerup', rel);
      on(window, 'pointercancel', rel);
      on(el, 'contextmenu', function (e) { e.preventDefault(); });
      on(el, 'touchstart', function () { RM.call('rm_on_pedal_touchstart'); }, { passive: true });
      on(el, 'dblclick', function (e) { e.preventDefault(); });
      on(el, 'gesturestart', function (e) { e.preventDefault(); });
    }
    bindPedal(document.getElementById('throttlePedal'), 0);
    bindPedal(document.getElementById('brakePedal'), 1);

    // modal
    on(document.getElementById('openPickerBtn'), 'click', function () { RM.call('rm_on_modal', [1]); });
    on(document.getElementById('closeModalBtn'), 'click', function () { RM.call('rm_on_modal', [0]); });
    var mb = document.getElementById('modalBackdrop');
    on(mb, 'click', function (e) { if (e.target === mb) RM.call('rm_on_modal', [0]); });
    on(document, 'keydown', function (e) { if (e.key === 'Escape') RM.call('rm_on_escape'); });
    on(document.getElementById('gearCountSel'), 'click', function (e) {
      var b = e.target && e.target.closest ? e.target.closest('.gc-btn') : null;
      if (b) RM.call('rm_on_gear_count', [Number(b.dataset.n)]);
    });
    on(document.getElementById('resetDefaultBtn'), 'click', function () { RM.call('rm_on_reset_default'); });
    on(document.getElementById('setupForm'), 'submit', function (e) { e.preventDefault(); RM.call('rm_on_submit'); });

    // numeric input guards
    on(document, 'beforeinput', function (e) {
      var h = tgt(e);
      if (e.data && RM.call('rm_on_beforeinput', [h, 0])) {
        var dp = RM.putStr(e.data);
        var ok = RM.call('rm_check_input_data', [h, dp]);
        _free(dp);
        if (!ok) e.preventDefault();
      }
      RM.release(h);
    });
    on(document, 'keydown', function (e) {
      var h = tgt(e);
      if (!(e.ctrlKey || e.metaKey || e.altKey) && e.key && e.key.length === 1) {
        if (!RM.call('rm_check_key', [h, e.key.charCodeAt(0)])) e.preventDefault();
      }
      RM.release(h);
    });
    on(document, 'input', function (e) { var h = tgt(e); RM.call('rm_on_input', [h]); RM.release(h); });
    on(document, 'paste', function (e) {
      var h = tgt(e);
      if (RM.call('rm_is_num_field', [h])) {
        e.preventDefault();
        var txt = (e.clipboardData || window.clipboardData).getData('text') || '';
        var s = RM.putStr(txt);
        RM.call('rm_on_paste', [h, s]);
        _free(s);
      }
      RM.release(h);
    });
    on(document, 'focusout', function (e) { var h = tgt(e); RM.call('rm_on_leave', [h]); RM.release(h); });
    on(document, 'change', function (e) { var h = tgt(e); RM.call('rm_on_leave', [h]); RM.release(h); });
  },
  rm_noop: function () {},
  $RM__postset: "RM.H[1] = window; RM.H[2] = document; RM.H[3] = document.body;",
});
