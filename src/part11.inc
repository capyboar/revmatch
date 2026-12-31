
/* ---------------- callbacks from glue ---------------- */
#define EXPORT EMSCRIPTEN_KEEPALIVE

EXPORT void rm_on_raf(int id, double t) {
  if (id == 1) { if (lugRaf) lugAnimFrame(t); }
  else if (id == 2) { if (gpsRaf) gpsFrame(t); }
  else if (id == 3) { if (simRaf) simFrame(t); }
  else if (id == 4) { ignitionFrame(t); }
  else if (id == 5) {
    if (layoutRafStage == 1) { relayoutNow(); layoutRafStage = 2; rm_raf(5); }
    else if (layoutRafStage == 2) { relayoutNow(); layoutRafStage = 0; }
  }
}
EXPORT void rm_on_timeout(int id) {
  if (id == TM_HOLD) {
    holdTimer = 0;
    if (heldStartNull) return;
    int auto_ = haveCar ? maxStartFor(&currentCar) : 0;
    if (autoStart < auto_) auto_ = autoStart;
    if (fabs(heldStart - auto_) < 0.001) { heldStartNull = 1; renderHUD(); return; }
    returning = 1;
    rm_class(trackEl, "no-anim", 0);
    rm_class(trackEl, "returning", 1);
    heldStartNull = 1;
    renderHUD();
  } else if (id == TM_GPS_FALLBACK) {
    gpsFallbackTimer = 0;
    if (mode == M_PENDING && manualMode != MM_SIM && manualMode != MM_GPS) enterSim();
  } else if (id == TM_GPS_GRACE) {
    gpsGraceTimer = 0;
    if (!gpsPendingFromSim) return;
    setModeHint(0, NULL);
    commitGpsFromSim();
  } else if (id >= TM_LAYOUT_BASE && id < TM_LAYOUT_BASE + 5) {
    relayoutNow();
  } else if (id == TM_IGN_CLEAR1 || id == TM_IGN_CLEAR2) {
    ignitionConsumedTap = 0;
  } else if (id == TM_AUDIO_SESSION) {
    audioSessionTimer = 0;
    rm_audio_session("playback");
    playSilentNudge();
  } else if (id == TM_AUDIO_RETRY) {
    if (!G.ctx || muted || mode != M_SIM) return;
    if (rm_audio_state(G.ctx) == AS_RUNNING) audioStale = 0;
    else { audioStale = 1; resumeCtx(G.ctx, 1); }
  } else if (id == TM_POLL_BASE) {
    if (rebuildSettled) return;
    if (rm_audio_state(candCtx) == AS_RUNNING) { rebuildSettle(); return; }
    if (++rebuildPolls >= 8) { rebuildSettle(); return; }
    rm_timeout(TM_POLL_BASE, 50);
  } else if (id == TM_SETTLE_BASE) {
    rebuildSettle();
  }
}
EXPORT void rm_on_geo(int id, double lat, double lon, int hasSpeed, double speed, int speedNaN, double ts) { onGeo(id, lat, lon, hasSpeed, speed, speedNaN, ts); }
EXPORT void rm_on_geo_err(int id, int code) { onGeoErr(id, code); }
EXPORT int rm_wake_still_wanted(void) { return mode == M_GPS ? 1 : 0; }
EXPORT void rm_on_resize_observed(void) {
  char sig[128]; layoutSignature(sig, sizeof sig);
  if (strcmp(sig, lastLayoutSig)) scheduleLayoutSettle();
}
EXPORT void rm_on_layout_settle(void) { scheduleLayoutSettle(); }
EXPORT void rm_on_ctx_state(int id) {
  if (id != G.ctx) return;
  int st = rm_audio_state(id);
  if (st == AS_INTERRUPTED || st == AS_CLOSED) markStale();
}
EXPORT void rm_on_resume(int id, int cb) {
  if (cb == 1) { if (id == G.ctx && rm_audio_state(id) == AS_RUNNING) audioStale = 0; }
  else if (cb == 3) { if (id == candCtx && rm_audio_state(candCtx) == AS_RUNNING) rebuildSettle(); }
}

EXPORT void rm_on_doc_gesture(int kind, int target, int mouse, int button) {
  if (kind == 1 || kind == 2) {
    ignitionGestureSeen = 1;
    if (ignitionStarted) return;
    if (kind == 1 && mouse && button != 0) return;
    if (isSimStandbyMuteTap(target)) return;
    ignitionConsumedTap = 1;
    ignite();
    if (mode == M_GPS && !rm_doc_hidden()) {
      if (!rm_wake_active()) requestWakeLock();
      playAwakeVideo(1);
    }
  } else if (kind == 3) {
    if (isSimStandbyMuteTap(target)) return;
    if (!ignitionStarted) { ignitionGestureSeen = 1; ignite(); if (mode == M_GPS) { requestWakeLock(); playAwakeVideo(1); } }
  }
}
EXPORT void rm_on_doc_pointerup(void) { rm_timeout(TM_IGN_CLEAR2, 0); }
EXPORT void rm_on_keepawake_gesture(void) {
  if (mode != M_GPS || rm_doc_hidden()) return;
  double now = rm_now();
  if (!rm_wake_active() || !rm_video_exists() || rm_video_paused()) {
    if (now - keepAwakeGestureT < 250 && rm_wake_active()) return;
    keepAwakeGestureT = now;
    if (!rm_wake_active()) requestWakeLock();
    playAwakeVideo(1);
  }
}
EXPORT void rm_on_gesture_revive(int target) { gestureRevive(target); }
EXPORT void rm_on_visibility(void) {
  if (rm_doc_hidden()) { releaseKeepAwake(); }
  else if (rm_vis_visible() && mode == M_GPS) { requestWakeLock(); playAwakeVideo(0); }
  if (G.ctx) { if (rm_doc_hidden()) markStale(); }
  if (rm_doc_hidden()) resetPedals();
  if (rm_doc_hidden() && dragging) endDrag(0, -1, 0, 0, 1);
  if (rm_vis_visible()) scheduleLayoutSettle();
  onReturn();
  if (G.ctx && !rm_vis_visible()) rampMaster(0, 0.05);
}
EXPORT void rm_on_pagehide(void) {
  releaseKeepAwake();
  stopGpsLoop();
  markStale();
}
EXPORT void rm_on_pageshow(void) {
  if (mode == M_GPS && !rm_doc_hidden()) requestWakeLock();
  if (mode == M_GPS) startGpsLoop();
  scheduleLayoutSettle();
  onReturn();
}
EXPORT void rm_on_focus(void) { onReturn(); }
EXPORT void rm_on_blur(void) {
  if (dragging) endDrag(0, -1, 0, 0, 1);
  resetPedals();
}
EXPORT void rm_on_resize(void) { renderHUD(); scheduleLayoutSettle(); }
EXPORT void rm_on_no_touches(void) { resetPedals(); }

EXPORT void rm_on_vp_down(int pointerId, int pointerType, int button, double x, double y) { vpDown(pointerId, pointerType == 1, button, x, y); }
EXPORT int rm_on_vp_move(int pointerId, double x, double y, double now) { return vpMove(pointerId, x, y, now); }
EXPORT void rm_on_vp_end(int pointerId, int hasEvent, double x, double y, int cancelled) { endDrag(hasEvent, pointerId, x, y, cancelled); }
EXPORT int rm_on_wheel(double dx, double dy) { return onWheel(dx, dy); }
EXPORT void rm_on_transitionend(int target, int isTransform, int targetIsSlot) {
  if (isTransform && returning && (rm_same(target, trackEl) || (rm_class(trackEl, "tri", -1) && targetIsSlot))) endReturn();
}
EXPORT void rm_on_unit_click(void) {
  unit = unit == 0 ? 1 : 0;
  rm_ls_set("revmatch_unit", unit == 0 ? "mph" : "kmh");
  renderHUD();
}
EXPORT void rm_on_style_click(int digital) { applyStyle(digital ? ST_DIGITAL : ST_ANALOG); }
EXPORT void rm_on_mode_click(int sim) { chooseMode(sim ? M_SIM : M_GPS); }
EXPORT void rm_on_mute_down(void) {
  if (mode != M_SIM) return;
  if (!muted) audio_resumeOnly();
}
EXPORT void rm_on_mute_click(void) {
  if (mode != M_SIM) return;
  if (muted) {
    int wasStandby = !ignitionStarted;
    setMuted(0, wasStandby);
    if (wasStandby) { pendingIgnitionAt = rm_now(); peakIgniteRpm = 0; }
    rebuildAudioSafely(1);
    if (wasStandby) {
      ignitionGestureSeen = 1;
      ignite();
      if (pendingIgnitionAt && G.ctx && G.started && rm_audio_state(G.ctx) == AS_RUNNING) {
        pendingIgnitionAt = 0;
        triggerIgnitionSound();
      }
    }
  } else {
    setMuted(1, 0);
  }
  rm_set_attr(muteBtn, "aria-pressed", muted ? "false" : "true");
}
EXPORT void rm_on_pedal(int which, int kind, int pid, double y) { pedalEvent(which, kind, pid, y); }
EXPORT void rm_on_pedal_touchstart(void) { if (!audio_isMuted()) audio_resumeOnly(); }
EXPORT void rm_on_modal(int open) { if (open) openModal(); else closeModal(); }
EXPORT void rm_on_escape(void) { if (rm_class(modalBackdrop, "open", -1)) closeModal(); }
EXPORT void rm_on_gear_count(int n) { setGearCount(n, NULL, 0); }
EXPORT void rm_on_reset_default(void) { RawSetup d; defaultSetup(&d); Car c; makeCar(&d, &c); fillForm(&c); rm_set_text(setupErr, ""); }
EXPORT void rm_on_submit(void) { onSubmit(); }

EXPORT int rm_on_beforeinput(int h, int unused) { (void)unused; Rule r; return ruleFor(h, &r); }
EXPORT int rm_check_input_data(int h, const char *data) {
  Rule r; if (!ruleFor(h, &r)) return 1;
  for (const char *p = data; *p; p++) {
    if (*p >= '0' && *p <= '9') continue;
    if (r.dec && *p == '.') continue;
    return 0;
  }
  return 1;
}
EXPORT int rm_check_key(int h, int ch) {
  Rule r; if (!ruleFor(h, &r)) return 1;
  if (ch >= '0' && ch <= '9') return 1;
  if (r.dec && ch == '.') return 1;
  return 0;
}
EXPORT void rm_on_input(int el) {
  Rule r; if (!ruleFor(el, &r)) return;
  char v[128], c[128];
  rm_get_value(el, v, sizeof v);
  if (r.dec) cleanDecimal(v, c, sizeof c); else cleanInteger(v, c, sizeof c);
  if (strcmp(c, v)) rm_set_value(el, c);
  if (isTireField(el)) updateTirePreview();
}
EXPORT int rm_is_num_field(int el) { Rule r; return ruleFor(el, &r); }
EXPORT void rm_on_paste(int el, const char *txt) {
  Rule r; if (!ruleFor(el, &r)) return;
  char t[256];
  if (r.dec) cleanDecimal(txt, t, sizeof t); else cleanInteger(txt, t, sizeof t);
  char v[128]; rm_get_value(el, v, sizeof v);
  int start = rm_sel_range(el, 0), end = rm_sel_range(el, 1);
  int len = strlen(v);
  if (start < 0) start = len;
  if (end < 0) end = len;
  char merged[512];
  snprintf(merged, sizeof merged, "%.*s%s%s", start, v, t, v + end);
  char c[512];
  if (r.dec) cleanDecimal(merged, c, sizeof c); else cleanInteger(merged, c, sizeof c);
  rm_set_value(el, c);
  rm_on_input(el);
}
EXPORT void rm_on_leave(int el) {
  Rule r; if (!ruleFor(el, &r)) return;
  char v[128]; rm_get_value(el, v, sizeof v);
  if (v[0]) clampField(el, &r);
  if (isTireField(el)) updateTirePreview();
}

/* debug counters, same shape as the original window.__revmatchPerf (for automated verification) */
EXPORT int rm_dbg(int which) {
  switch (which) {
    case 0: return (int)perfDialUpdates;
    case 1: return (int)perfSkipped;
    case 2: return perfWarmAll;
    case 3: return gpsRaf ? 1 : 0;
    case 4: return gpsRaf ? perfGpsFps : 0;
    case 5: return rm_wake_active();
    case 6: return (rm_video_exists() && !rm_video_paused()) ? 1 : 0;
    case 7: return mode;
    case 8: return autoStart;
    case 9: return igniteSoundCount;
    case 10: return muted;
    case 11: return G.ctx ? rm_audio_state(G.ctx) : 0;
    case 12: return ignitionStarted;
    case 13: return simGear;
    case 14: return nPerfRendered;
  }
  return 0;
}
EXPORT double rm_dbg_d(int which) {
  switch (which) {
    case 0: return displayedStart();
    case 1: return speedMps;
    case 2: return gpsTargetMps;
    case 3: return lastAudioRpm;
    case 4: return peakIgniteRpm;
    case 5: return simSpeed;
    case 6: return throttleDepth;
    case 7: return brakeDepth;
  }
  return 0;
}
EXPORT double rm_dbg_rpm(int i) { return (i >= 0 && i < nSlots) ? dialRpmCache[i] : -1; }
EXPORT int rm_dbg_rendered(int i) { return (i >= 0 && i < nPerfRendered) ? perfRendered[i] : -1; }

int main(void) {
  carNameEl = rm_by_id("carName");
  carMetaEl = rm_by_id("carMeta");
  speedValEl = rm_by_id("speedVal");
  unitBadgeEl = rm_by_id("unitBadge");
  trackEl = rm_by_id("carouselTrack");
  viewportEl = rm_by_id("carouselViewport");
  throttlePedal = rm_by_id("throttlePedal");
  brakePedal = rm_by_id("brakePedal");
  throttleForceEl = rm_by_id("throttleForce");
  throttleFillEl = rm_by_id("throttleFill");
  brakeFillEl = rm_by_id("brakeFill");
  simGearTagEl = rm_by_id("simGearTag");
  muteBtn = rm_by_id("muteBtn");
  modalBackdrop = rm_by_id("modalBackdrop");
  setupFormEl = rm_by_id("setupForm");
  gearCountSel = rm_by_id("gearCountSel");
  setupGearInputs = rm_by_id("setupGearInputs");
  cTireW = rm_by_id("cTireW");
  cTireA = rm_by_id("cTireA");
  cTireR = rm_by_id("cTireR");
  tirePreview = rm_by_id("tirePreview");
  setupErr = rm_by_id("setupErr");

  char buf[64];
  int n = rm_ls_get("revmatch_style", buf, sizeof buf);
  style = ST_ANALOG;
  if (n >= 0) {
    if (!strcmp(buf, "track") || !strcmp(buf, "digital")) style = ST_DIGITAL;
    else if (!strcmp(buf, "analog")) style = ST_ANALOG;
  }
  n = rm_ls_get("revmatch_unit", buf, sizeof buf);
  unit = (n >= 0 && !strcmp(buf, "kmh")) ? 1 : 0;
  forceSim = rm_force_sim();
  n = rm_ls_get("revmatch_drive_mode", buf, sizeof buf);
  if (n >= 0 && !strcmp(buf, "sim")) manualMode = MM_SIM;
  else if (n >= 0 && !strcmp(buf, "gps")) manualMode = MM_GPS;

  rm_video_set_src(AWAKE_VIDEO_SRC);
  rm_silent_audio_init(SILENT_AUDIO_SRC);
  rm_bind_events();
  rm_observe_layout(viewportEl);

  rm_class(muteBtn, "muted", muted ? 2 : 3);
  rm_set_attr(muteBtn, "aria-pressed", "false");

  rm_timeout(TM_IGN_CLEAR1, 0);

  rm_ls_remove("revmatch_car_id");
  rm_ls_remove("revmatch_custom_cars");
  rm_ls_remove("revmatch_tire_overrides");
  applyStyle(style);
  initDriveMode();
  Car c; loadSetup(&c);
  selectCar(&c);
  scheduleLayoutSettle();
  return 0;
}
