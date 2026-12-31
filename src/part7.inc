
/* ---------------- keep awake ---------------- */
static int awakeVideoWanted = 0;
static double keepAwakeGestureT = 0;
static void requestWakeLock(void) {
  if (rm_wake_supported() && !rm_wake_active() && !rm_wake_pending() && mode == M_GPS && !rm_doc_hidden()) rm_wake_request();
}
static void releaseWakeLock(void) { rm_wake_release(); }
static void playAwakeVideo(int gesture) {
  if (mode != M_GPS || rm_doc_hidden()) return;
  if (!gesture && !awakeVideoWanted) return;
  awakeVideoWanted = 1;
  rm_video_ensure();
  if (!rm_video_paused()) return;
  rm_video_play();
}
static void pauseAwakeVideo(void) { rm_video_pause(); }
static void releaseKeepAwake(void) { releaseWakeLock(); pauseAwakeVideo(); }

static double haversineM(double lat1, double lon1, double lat2, double lon2) {
  double R = 6371000;
  double dLat = (lat2 - lat1) * M_PI / 180;
  double dLon = (lon2 - lon1) * M_PI / 180;
  double a = sin(dLat / 2) * sin(dLat / 2) + cos(lat1 * M_PI / 180) * cos(lat2 * M_PI / 180) * sin(dLon / 2) * sin(dLon / 2);
  a = fmin(1, fmax(0, a));
  return 2 * R * atan2(sqrt(a), sqrt(1 - a));
}

static int manualMode = MM_NONE;
static int gpsPendingFromSim = 0;

static void setMode(int next) {
  mode = next;
  rm_class(3, "is-sim", next == M_SIM ? 2 : 3);
  rm_class(3, "is-gps", next == M_GPS ? 2 : 3);
  if (rm_by_id("modeSwitch")) syncModeSwitch();
}
static int gpsInteracting(void) {
  return clusterTouch || dragging || !heldStartNull || returning;
}
static int visiblePulseActive(void) {
  if (style != ST_DIGITAL || !haveCar) return 0;
  for (int q = 0; q < nSlots; q++) {
    int inRendered = 0;
    for (int z = 0; z < nPerfRendered; z++) if (perfRendered[z] == q) inRendered = 1;
    if (inRendered && dialRpmCache[q] >= currentCar.redline * 0.93) return 1;
  }
  return 0;
}
static int gpsConverged(void) {
  if (gpsTargetMps == 0 && speedMps < 0.08) return 1;
  return fabs(gpsTargetMps - speedMps) < 0.005;
}
static void gpsFrame(double t) {
  if (mode != M_GPS) { gpsRaf = 0; perfGpsFps = 0; return; }
  double dt = gpsLastT ? fmin(0.1, fmax(0, (t - gpsLastT) / 1000)) : 0.016;
  gpsLastT = t;
  double diff = gpsTargetMps - speedMps;
  int changed = 0;
  if (gpsTargetMps == 0 && speedMps < 0.08) {
    if (speedMps != 0) { speedMps = 0; changed = 1; }
  } else if (fabs(diff) >= 0.005) {
    double alpha = 1 - exp(-dt / GPS_TAU);
    speedMps += diff * alpha;
    if (fabs(gpsTargetMps - speedMps) < 0.005) speedMps = gpsTargetMps;
    changed = 1;
  }
  int interacting = gpsInteracting();
  int pulse = visiblePulseActive();
  if (!changed && !gpsPendingRender && gpsRenderedOnce && gpsConverged() && !interacting && !pulse && !anyLugReboundActive()) {
    gpsRaf = 0;
    perfGpsFps = 0;
    return;
  }
  int full = interacting;
  int due = full || (t - lastGpsRenderT >= 32);
  if (due && (changed || interacting || pulse || !gpsRenderedOnce || anyLugReboundActive() || gpsPendingRender)) {
    renderHUD();
    lastGpsRenderT = t;
    gpsRenderedOnce = 1;
    gpsPendingRender = 0;
  } else if (changed) {
    gpsPendingRender = 1;
  }
  perfGpsFps = full ? 60 : 30;
  gpsRaf = 1;
  rm_raf(2);
}
static void startGpsLoop(void) {
  if (gpsRaf || !ignitionStarted) return;
  gpsLastT = 0;
  gpsRaf = 1;
  rm_raf(2);
}
static void stopGpsLoop(void) {
  gpsRaf = 0;
}

/* audio forward decls */
static void audio_silence(void);
static int audio_isMuted(void);
static void audio_resumeOnly(void);

static void stopSimLoop(void);
static void startSimLoop(void);

static void enterGpsLive(void) {
  if (mode == M_GPS) return;
  setMode(M_GPS);
  stopSimLoop();
  resetPedals();
  resetMotionState();
  speedMps = 0; gpsTargetMps = 0;
  startGpsLoop();
  audio_silence();
  requestWakeLock();
  if (ignitionGestureSeen && ignitionStarted) playAwakeVideo(1); else playAwakeVideo(0);
}
static void enterSim(void) {
  if (mode == M_SIM) return;
  if (gpsWatchId) { rm_geo_clear(gpsWatchId); gpsWatchId = 0; }
  stopGpsLoop();
  gpsTargetMps = 0;
  releaseKeepAwake();
  setMode(M_SIM);
  resetPedals();
  resetMotionState();
  simSpeedReset();
  startSimLoop();
  renderHUD();
}
static void commitGpsFromSim(void) {
  if (gpsGraceTimer) { rm_clear_timeout(gpsGraceTimer); gpsGraceTimer = 0; }
  if (!gpsPendingFromSim) return;
  gpsPendingFromSim = 0;
  if (manualMode != MM_GPS) return;
  if (mode == M_SIM) { stopSimLoop(); simSpeedReset(); }
  speedMps = 0; gpsTargetMps = 0;
  enterGpsLive();
  renderHUD();
}
static void syncModeSwitch(void) {
  const char *want = (mode == M_SIM && !gpsPendingFromSim) ? "sim" : "gps";
  int list = rm_qsa(0, "#modeSwitch .mode-btn");
  int n = rm_len(list);
  for (int i = 0; i < n; i++) {
    int b = rm_item(list, i);
    char d[16]; rm_data(b, "mode", d, sizeof d);
    int on = !strcmp(d, want);
    rm_class(b, "active", on ? 2 : 3);
    rm_set_attr(b, "aria-pressed", on ? "true" : "false");
    rm_release(b);
  }
  rm_release(list);
}
#define HINT_BLOCKED "Location blocked by browser — allow in Safari Settings"
#define HINT_WAITING "Waiting for GPS signal…"
static void setModeHint(int show, const char *text) {
  int h = rm_by_id("modeHint");
  if (!h) return;
  if (show) rm_set_text(h, (text && text[0]) ? text : HINT_BLOCKED);
  rm_set_hidden(h, !show);
  rm_release(h);
}
static void chooseMode(int next) {
  manualMode = next == M_SIM ? MM_SIM : MM_GPS;
  rm_ls_set("revmatch_drive_mode", next == M_SIM ? "sim" : "gps");
  if (gpsGraceTimer) { rm_clear_timeout(gpsGraceTimer); gpsGraceTimer = 0; }
  gpsPendingFromSim = 0;
  if (next == M_SIM) {
    setModeHint(0, NULL);
    if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
    if (mode != M_SIM) enterSim();
    else if (gpsWatchId) { rm_geo_clear(gpsWatchId); gpsWatchId = 0; }
  } else if (!rm_has_geo()) {
    setModeHint(1, HINT_BLOCKED);
    enterSim();
  } else if (mode == M_SIM) {
    gpsPendingFromSim = 1;
    if (gpsWatchId) { rm_geo_clear(gpsWatchId); gpsWatchId = 0; }
    initDriveMode();
    if (gpsPendingFromSim) gpsGraceTimer = rm_timeout(TM_GPS_GRACE, 220);
  } else {
    setModeHint(0, NULL);
    if (gpsWatchId) { rm_geo_clear(gpsWatchId); gpsWatchId = 0; }
    speedMps = 0; gpsTargetMps = 0;
    enterGpsLive();
    renderHUD();
    initDriveMode();
  }
  syncModeSwitch();
}
static void initDriveMode(void) {
  if (!rm_has_geo() && manualMode == MM_GPS) setModeHint(1, NULL);
  if (forceSim || manualMode == MM_SIM || !rm_has_geo()) { setMode(M_PENDING); enterSim(); syncModeSwitch(); return; }
  if (manualMode == MM_GPS) {
    if (mode != M_GPS && !gpsPendingFromSim) { speedMps = 0; gpsTargetMps = 0; enterGpsLive(); }
  } else {
    setMode(M_PENDING);
    speedMps = 0;
  }
  renderHUD();
  if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
  gpsFallbackTimer = rm_timeout(TM_GPS_FALLBACK, 20000);
  gpsWatchId = rm_geo_watch();
  if (gpsWatchId < 0) {
    gpsWatchId = 0;
    if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
    if (manualMode != MM_GPS) enterSim();
  }
}
static void onGeo(int id, double lat, double lon, int hasSpeed, double speed, int speedNaN, double timestamp) {
  if (id != gpsWatchId) return;
  if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
  if (manualMode == MM_SIM) return;
  if (mode == M_SIM && manualMode != MM_GPS) return;
  if (gpsPendingFromSim) commitGpsFromSim();
  setModeHint(0, NULL);
  enterGpsLive();
  int hasV = 0; double v = 0;
  if (hasSpeed && !speedNaN && speed >= 0) { hasV = 1; v = speed; }
  if (!hasV && hasLastFix) {
    double dt = (timestamp - lastFixTs) / 1000;
    if (dt > 0.3 && dt < 10) {
      double hv = haversineM(lastFixLat, lastFixLon, lat, lon) / dt;
      if (isfinite(hv) && hv >= 0 && hv < 140) { hasV = 1; v = hv; }
    }
  }
  hasLastFix = 1; lastFixLat = lat; lastFixLon = lon; lastFixTs = timestamp;
  gpsTargetMps = (hasV && isfinite(v) && v > 0.4 && v < 140) ? v : 0;
  startGpsLoop();
}
static void onGeoErr(int id, int code) {
  if (id != gpsWatchId) return;
  if (manualMode == MM_SIM) return;
  if (code == 1) {
    if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
    if (gpsPendingFromSim) {
      if (gpsGraceTimer) { rm_clear_timeout(gpsGraceTimer); gpsGraceTimer = 0; }
      gpsPendingFromSim = 0;
      if (gpsWatchId) { rm_geo_clear(gpsWatchId); gpsWatchId = 0; }
      setModeHint(1, HINT_BLOCKED);
      syncModeSwitch();
      return;
    }
    setModeHint(1, HINT_BLOCKED);
    enterSim();
    return;
  }
  if (manualMode == MM_GPS) {
    if (gpsPendingFromSim) commitGpsFromSim();
    if (mode != M_GPS) enterGpsLive();
    setModeHint(1, HINT_WAITING);
    return;
  }
  if (mode == M_PENDING) {
    if (gpsFallbackTimer) { rm_clear_timeout(gpsFallbackTimer); gpsFallbackTimer = 0; }
    enterSim();
  }
}
