
/* ---------------- timers ---------------- */
enum { TM_HOLD = 1, TM_GPS_FALLBACK, TM_GPS_GRACE, TM_LAYOUT_BASE, TM_IGN_CLEAR1 = 20, TM_IGN_CLEAR2, TM_AUDIO_SESSION, TM_AUDIO_RETRY,
       TM_POLL_BASE = 30, TM_SETTLE_BASE = 40 };
static int holdTimer = 0, gpsFallbackTimer = 0, gpsGraceTimer = 0;
static int layoutTimers[8]; static int nLayoutTimers = 0;

static void ensureTrack(const Car *car) {
  char key[256];
  SB b; sb_init(&b);
  sb_puts(&b, "user|"); sb_puts(&b, style == ST_ANALOG ? "analog" : "digital"); sb_putc(&b, '|');
  sb_num(&b, car->ngears); sb_putc(&b, '|'); sb_num(&b, car->redline); sb_putc(&b, '|'); sb_num(&b, car->yellowRpm); sb_putc(&b, '|'); sb_num(&b, car->maxRpm);
  snprintf(key, sizeof key, "%s", b.p); free(b.p);
  if (!strcmp(key, trackKey)) return;
  strcpy(trackKey, key);
  SB h; sb_init(&h);
  for (int i = 0; i < car->ngears; i++) {
    char *svg = style == ST_ANALOG ? buildAnalogDial(i, car) : buildDigitalDial(i, car);
    sb_puts(&h, "<div class=\"dial-slot\" data-gear=\""); sb_num(&h, i); sb_puts(&h, "\"><div class=\"dial-box\">");
    sb_puts(&h, svg);
    sb_puts(&h, "</div><div class=\"gear-lbl\">"); sb_puts(&h, ORDINALS[i]); sb_puts(&h, "</div></div>");
    free(svg);
  }
  rm_set_html(trackEl, h.p ? h.p : "");
  free(h.p);
  int list = rm_qsa(trackEl, ".dial-slot");
  nSlots = rm_len(list); if (nSlots > MAXG) nSlots = MAXG;
  for (int i = 0; i < nSlots; i++) { memset(&slots[i], 0, sizeof slots[i]); slots[i].slot = rm_item(list, i); }
  rm_release(list);
  /* triGeom = null */
  extern int triGeomValid;
  triGeomValid = 0;
}
int triGeomValid = 0;

/* ---------------- window state ---------------- */
static int heldStartNull = 1;
static double heldStart = 0;
static int returning = 0;
static int autoStart = 0;
#define PEEK_SNAP_MS 720
#define PEEK_GLANCE_MS 1200

static int maxStartFor(const Car *car) { int v = car->ngears - 3; return v > 0 ? v : 0; }
static int rawAutoStart(const Car *car, double vMps, double circM) {
  int n = car->ngears;
  if (vMps < 0.5) return 0;
  int lowestSafe = n - 1;
  for (int i = 0; i < n; i++) {
    if (calcRpm(vMps, car->gears[i], car->finalDrive, circM) <= car->redline * 1.02) { lowestSafe = i; break; }
  }
  int m = maxStartFor(car);
  int s = lowestSafe < 0 ? 0 : lowestSafe;
  return s < m ? s : m;
}
static int autoStartWithHysteresis(const Car *car, double vMps, double circM) {
  int target = rawAutoStart(car, vMps, circM);
  int maxS = maxStartFor(car);
  if (autoStart > maxS) autoStart = maxS;
  if (vMps < 0.5) { autoStart = 0; return 0; }
  while (autoStart < target) {
    double rpmLow = calcRpm(vMps, car->gears[autoStart], car->finalDrive, circM);
    if (rpmLow > car->redline * 1.05) autoStart++; else break;
  }
  while (autoStart > target && autoStart > 0) {
    double rpmBelow = calcRpm(vMps, car->gears[autoStart - 1], car->finalDrive, circM);
    if (rpmBelow < car->redline * 0.95) autoStart--; else break;
  }
  if (autoStart > target && autoStart == 0) autoStart = 0;
  return autoStart;
}
static double displayedStart(void) {
  if (!haveCar) return 0;
  int maxS = maxStartFor(&currentCar);
  if (!heldStartNull) { double v = heldStart; if (v < 0) v = 0; if (v > maxS) v = maxS; return v; }
  return autoStart < maxS ? autoStart : maxS;
}
static void clearHoldTimer(void) { if (holdTimer) { rm_clear_timeout(holdTimer); holdTimer = 0; } }
static void endReturn(void) { returning = 0; rm_class(trackEl, "returning", 0); }
static void scheduleRecenter(void) {
  clearHoldTimer();
  holdTimer = rm_timeout(TM_HOLD, PEEK_SNAP_MS + PEEK_GLANCE_MS);
}

/* ---------------- phone portrait triangle ---------------- */
static int isPhonePortrait(void) { return rm_tri_matches(); }
static double triCur = 0;
typedef struct { double W, H, D, sSide, lbl, yTop, yBottom, dx, exitSpan; } TriGeom;
static TriGeom triGeom;
static TriGeom *triMeasure(void) {
  double W = rm_rect(viewportEl, 0), H = rm_rect(viewportEl, 1);
  int sim = rm_class(3, "is-sim", -1);
  double bottomReserve = sim ? 132 : 16;
  double D = fmin(W * 0.52, 236);
  double sSide = 0.84;
  double lbl = 30;
  double yTop = 6;
  double shiftY = 0;
  double topLabelBottom = yTop + D + lbl;
  double yBottom = topLabelBottom + fmax(14, D * 0.08);
  double sideH = D * sSide + lbl;
  double maxBottom = H - bottomReserve;
  if (yBottom + sideH > maxBottom) {
    double avail = maxBottom - yTop;
    double k = avail / (yBottom + sideH - yTop);
    if (k < 1) { D *= k; yBottom = yTop + D + lbl + fmax(14, D * 0.08); }
  }
  double dx = fmin(W * 0.245, (W - D * sSide) / 2 - 6);
  double freeBottom = H - (sim ? 124 : 8);
  double clusterBottom = yBottom + D * sSide + lbl;
  shiftY = fmax(0, (freeBottom - clusterBottom) * 0.38);
  yTop += shiftY; yBottom += shiftY;
  double exitSpan = W / 2 + dx + D * sSide / 2 + 12;
  triGeom.W = W; triGeom.H = H; triGeom.D = D; triGeom.sSide = sSide; triGeom.lbl = lbl; triGeom.yTop = yTop; triGeom.yBottom = yBottom; triGeom.dx = dx; triGeom.exitSpan = exitSpan;
  triGeomValid = 1;
  char t[64]; snprintf(t, sizeof t, "%spx", fixedstr(D, 1));
  rm_set_style(trackEl, "--tri-d", t);
  snprintf(t, sizeof t, "%spx", numstr(lbl));
  rm_set_style(trackEl, "--tri-lbl", t);
  return &triGeom;
}
static void triPos(double u, const TriGeom *g, double *x, double *y, double *sc) {
  if (u <= -1) {
    *x = -g->dx + (u + 1) * g->exitSpan; *y = g->yBottom; *sc = g->sSide;
  } else if (u < 0) {
    double t = u + 1;
    *x = -g->dx * (1 - t); *y = g->yBottom + (g->yTop - g->yBottom) * t; *sc = g->sSide + (1 - g->sSide) * t;
  } else if (u <= 1) {
    *x = g->dx * u; *y = g->yTop + (g->yBottom - g->yTop) * u; *sc = 1 - (1 - g->sSide) * u;
  } else {
    *x = g->dx + (u - 1) * g->exitSpan; *y = g->yBottom; *sc = g->sSide;
  }
}
static void triApply(double start) {
  TriGeom *g = triGeomValid ? &triGeom : triMeasure();
  triCur = start;
  rm_class(trackEl, "tri", 1);
  rm_style_prop(trackEl, "transform", "none");
  for (int i = 0; i < nSlots; i++) {
    double u = i - (start + 1);
    double x, y, sc;
    triPos(u, g, &x, &y, &sc);
    double cx = g->W / 2 + x;
    double slotH = g->D + g->lbl;
    double cy = y + slotH / 2;
    char t[128];
    snprintf(t, sizeof t, "translate3d(%spx, %spx, 0) scale(%s)", fixedstr(cx - g->D / 2, 2), fixedstr(cy - slotH / 2, 2), fixedstr(sc, 4));
    rm_style_prop(slots[i].slot, "transform", t);
    snprintf(t, sizeof t, "%ld", (long)js_round(100 - fabs(u) * 20));
    rm_style_prop(slots[i].slot, "zIndex", t);
    rm_style_prop(slots[i].slot, "opacity", "1");
  }
}
static void triClear(void) {
  if (!rm_class(trackEl, "tri", -1)) return;
  rm_class(trackEl, "tri", 0);
  rm_style_prop(trackEl, "transform", "");
  for (int i = 0; i < nSlots; i++) { rm_style_prop(slots[i].slot, "transform", ""); rm_style_prop(slots[i].slot, "zIndex", ""); rm_style_prop(slots[i].slot, "opacity", ""); }
}
static double triSlotSize(void) {
  TriGeom *g = triGeomValid ? &triGeom : triMeasure();
  return fmax(90, g->D * 0.9);
}

/* ---------------- lug / launch state ---------------- */
static int lugArmed[MAXG];
static double lugReboundStart[MAXG];
static double lugReboundFrom[MAXG];
static char lugStateKey[256] = "";
static int lugRaf = 0;
#define LUG_ARM_FACTOR 1.15
#define LUG_REBOUND_MS 450

static int launchArmed = 1;
static int launchActive = 0;
static int launchHold = 0;
static double launchRpm = 0;
static double launchEffort = 0;
static double launchLastT = 0;
static char launchCarKey[256] = "";
static int clutchDisengaged = 1;
static double launchStartRawRpm = 0;

static void resetMotionState(void) {
  lugStateKey[0] = 0;
  launchCarKey[0] = 0;
  memset(lugArmed, 0, sizeof lugArmed);
  memset(lugReboundStart, 0, sizeof lugReboundStart);
  memset(lugReboundFrom, 0, sizeof lugReboundFrom);
  launchActive = 0;
  launchHold = 0;
  launchEffort = 0;
  launchRpm = 0;
  clutchDisengaged = 1;
  launchStartRawRpm = 0;
  hasLastFix = 0;
}
static void motionKey(const Car *car, char *key, int n) {
  SB b; sb_init(&b);
  sb_num(&b, car->ngears); sb_putc(&b, '|');
  for (int i = 0; i < car->ngears; i++) { if (i) sb_putc(&b, ','); sb_num(&b, car->gears[i]); }
  sb_putc(&b, '|'); sb_num(&b, car->finalDrive); sb_putc(&b, '|'); sb_puts(&b, car->tire); sb_putc(&b, '|'); sb_num(&b, idleOf(car));
  snprintf(key, n, "%s", b.p); free(b.p);
}
static void ensureLugState(const Car *car) {
  char key[256]; motionKey(car, key, sizeof key);
  int cnt = 0; for (int k = 0; k < MAXG; k++) cnt++;
  if (!strcmp(key, lugStateKey)) return;
  strcpy(lugStateKey, key);
  for (int k = 0; k < MAXG; k++) { lugArmed[k] = 0; lugReboundStart[k] = 0; lugReboundFrom[k] = 0; }
}
static double lugFloorOf(double idleRpm) {
  return js_round(idleRpm - fmax(120, fmin(220, idleRpm * 0.20)));
}
static double lugReboundRpm(double dt, double from, double idleRpm) {
  double overshoot = js_round(fmax(14, fmin(28, idleRpm * 0.025)));
  double peak = idleRpm + overshoot;
  double p, sm;
  if (dt < 260) {
    p = dt / 260;
    sm = p * p * (3 - 2 * p);
    return from + (peak - from) * sm;
  }
  p = fmin(1, (dt - 260) / 190);
  sm = p * p * (3 - 2 * p);
  return peak + (idleRpm - peak) * sm;
}
static int anyLugReboundActive(void) {
  for (int k = 0; k < MAXG; k++) if (lugReboundStart[k] > 0) return 1;
  return 0;
}
static void scheduleLugAnim(void);
static double launchLockOf(double idleRpm, double redline, double e) {
  return idleRpm * 1.45 + (e * e) * fmax(idleRpm * 1.8, (redline - idleRpm) * 0.28);
}
static double launchFreeRevOf(double idleRpm, double redline, double e) {
  return idleRpm + (0.55 * e + 0.45 * e * e) * fmax(idleRpm * 3.0, (redline - idleRpm) * 0.56);
}
static void ensureLaunchState(const Car *car) {
  char key[256]; motionKey(car, key, sizeof key);
  if (!strcmp(key, launchCarKey)) return;
  strcpy(launchCarKey, key);
  launchArmed = 1;
  launchActive = 0;
  launchHold = 0;
  launchRpm = 0;
  launchEffort = 0;
  launchLastT = 0;
  clutchDisengaged = 1;
  launchStartRawRpm = 0;
}

/* ---------------- ignition ---------------- */
static int ignitionStarted = 0;
static double ignitionAnimStart = 0;
static double ignitionAnimNow = 0;
static int ignitionRaf = 0;
static int ignitionConsumedTap = 0;
static int ignitionGestureSeen = 0;
#define IGN_RISE_MS 200
#define IGN_HOLD_MS 40
#define IGN_SETTLE_MS 500
#define IGN_MOVE_MS 520
static int ignitionMoving = 0;
static double ignitionMoveProgress(double now) {
  double p = fmax(0, fmin(1, (now - ignitionAnimStart) / IGN_MOVE_MS));
  return p * p * (3 - 2 * p);
}
static double flareRpmOf(const Car *car) {
  double idle = idleOf(car);
  return fmax(idle, fmin(yellowOf(car) - 400, fmax(idle * 2.0, idle + 750)));
}
static double ignitionDisplayRpm(double target, double now) {
  double e = now - ignitionAnimStart;
  if (ignitionMoving) return target * ignitionMoveProgress(now);
  double flare = flareRpmOf(&currentCar);
  if (e < IGN_RISE_MS) {
    double p = fmax(0, e) / IGN_RISE_MS;
    return flare * (1 - pow(1 - p, 3));
  }
  if (e < IGN_RISE_MS + IGN_HOLD_MS) return flare;
  double q = fmin(1, (e - IGN_RISE_MS - IGN_HOLD_MS) / IGN_SETTLE_MS);
  double k = 1 - exp(-4.5 * q);
  k = k / (1 - exp(-4.5));
  return flare + (target - flare) * k;
}

/* ---------------- GPS smoothing state ---------------- */
static double gpsTargetMps = 0;
static int gpsRaf = 0;
static double gpsLastT = 0;
#define GPS_TAU 0.22
static int gpsPendingRender = 0;
static int perfGpsFps = 0;
static double lastGpsRenderT = -1e9;
static int gpsRenderedOnce = 0;
static int clusterTouch = 0;

/* ---------------- render ---------------- */
static void renderHUD(void) {
  double displaySpeed = speedMps <= IDLE_DEADBAND_MPS ? 0 : (unit == 0 ? speedMps * MPS_TO_MPH : speedMps * MPS_TO_KMH);
  if (!ignitionStarted) displaySpeed = 0;
  else if (ignitionAnimStart && ignitionMoving) displaySpeed *= ignitionMoveProgress(ignitionAnimNow);
  char t[32]; snprintf(t, sizeof t, "%ld", (long)js_round(displaySpeed));
  rm_set_text(speedValEl, t);
  rm_set_text(unitBadgeEl, unit == 0 ? "MPH" : "KM/H");
  if (!haveCar) return;
  const Car *car = &currentCar;
  double circM = tireCircumferenceM(effectiveTire(car));
  autoStartWithHysteresis(car, speedMps, circM);
  ensureTrack(car);
  double start = displayedStart();
  if (isPhonePortrait()) {
    triMeasure();
    if (!dragging) triApply(start);
  } else {
    triClear();
    if (!dragging) {
      rm_set_style(trackEl, "--win-start", numstr(start));
      rm_set_style(trackEl, "--drag", "0px");
    }
  }
  double idleRpm = idleOf(car);
  double lugFloor = lugFloorOf(idleRpm);
  double lugNow = rm_now();
  int lugActive = 0;
  ensureLugState(car);
  ensureLaunchState(car);
  int launchSimOnly = mode == M_SIM;
  if (!launchSimOnly) { launchActive = 0; launchHold = 0; launchEffort = 0; launchRpm = idleRpm; }
  double launchDt = launchLastT ? fmin(0.1, fmax(0, (lugNow - launchLastT) / 1000)) : 0.016;
  launchLastT = lugNow;
  double launchRaw1 = speedMps <= IDLE_DEADBAND_MPS ? 0 : calcRpm(speedMps, car->gears[0], car->finalDrive, circM);
  double launchRedline = car->redline ? car->redline : (idleRpm + 6700);
  int launchStopped = speedMps <= IDLE_DEADBAND_MPS;
  if (launchSimOnly) {
    if (launchStopped) clutchDisengaged = 1;
    double lugRaw1 = launchRaw1;
    if (!launchActive && lugArmed[0] && lugRaw1 < idleRpm && lugRaw1 <= lugFloor) clutchDisengaged = 1;
    if (!launchActive && clutchDisengaged && throttleDepth > 0.03 && brakeDepth == 0) {
      launchActive = 1; launchArmed = 0; launchHold = 0;
      launchStartRawRpm = fmin(launchRaw1, idleRpm);
      lugReboundStart[0] = 0;
    }
  } else {
    clutchDisengaged = 0;
  }
  double effortTarget = launchSimOnly ? fmax(0, fmin(1, throttleDepth)) : 0;
  if (launchSimOnly && brakeDepth > 0) effortTarget = 0;
  double effortTau = effortTarget > launchEffort ? 0.05 : 0.12;
  launchEffort += (effortTarget - launchEffort) * (1 - exp(-launchDt / effortTau));
  if (launchEffort < 0.002) launchEffort = 0;
  double e = fmax(0, fmin(1, launchEffort));
  double launchLockRpm = launchLockOf(idleRpm, launchRedline, e);
  if (launchActive && launchRaw1 >= launchLockRpm) {
    launchActive = 0; launchArmed = 0; launchHold = 1; clutchDisengaged = 0;
  }
  if (launchActive && launchStopped && throttleDepth <= 0.03) { launchActive = 0; launchHold = 1; }
  if (launchActive && brakeDepth > 0.2 && launchStopped) { launchActive = 0; launchHold = 1; }
  if (!(launchRpm > 0)) launchRpm = idleRpm;
  double freeRevRpm = launchFreeRevOf(idleRpm, launchRedline, e);
  double launchU = fmax(0, fmin(1, (launchRaw1 - launchStartRawRpm) / fmax(200, launchLockRpm - launchStartRawRpm)));
  double launchEngage = launchU * launchU * (3 - 2 * launchU);
  double launchWheel = fmax(idleRpm, launchRaw1);
  double launchTarget = launchActive ? freeRevRpm * (1 - launchEngage) + launchWheel * launchEngage : launchWheel;
  double launchTau = launchTarget >= launchRpm ? 0.045 : 0.11;
  launchRpm += (launchTarget - launchRpm) * (1 - exp(-launchDt / launchTau));

  int renderMask[MAXG];
  int warmAll = warmAllDials || dragging || !heldStartNull || returning || wheelWarm;
  int visBase = (int)js_round(start);
  if (!lastVisStartNull && visBase != lastVisStart) warmAll = 1;
  lastVisStartNull = 0; lastVisStart = visBase;
  int k;
  if (warmAll) {
    for (k = 0; k < nSlots; k++) renderMask[k] = 1;
  } else {
    for (k = 0; k < nSlots; k++) renderMask[k] = 0;
    for (k = visBase; k < visBase + 3 && k < nSlots; k++) if (k >= 0) renderMask[k] = 1;
    double margin = fmax(1200, js_round((car->redline ? car->redline : 7000) * 0.18));
    double upV = speedMps, downV = speedMps;
    if (mode == M_GPS) { upV = fmax(speedMps, gpsTargetMps); downV = fmin(speedMps, gpsTargetMps); }
    double rl = car->redline;
    if (visBase + 3 < nSlots && visBase < maxStartFor(car) && upV > IDLE_DEADBAND_MPS) {
      if (calcRpm(upV, car->gears[visBase], car->finalDrive, circM) >= rl * 1.05 - margin) renderMask[visBase + 3] = 1;
    }
    if (visBase - 1 >= 0) {
      double below = downV <= IDLE_DEADBAND_MPS ? 0 : calcRpm(downV, car->gears[visBase - 1], car->finalDrive, circM);
      if (below <= rl * 0.95 + margin) renderMask[visBase - 1] = 1;
    }
  }
  perfWarmAll = warmAll;
  nPerfRendered = 0;
  for (int i = 0; i < nSlots; i++) {
    double rawRpm = speedMps <= IDLE_DEADBAND_MPS ? 0 : calcRpm(speedMps, car->gears[i], car->finalDrive, circM);
    if (rawRpm >= idleRpm * LUG_ARM_FACTOR) lugArmed[i] = 1;
    double rpm;
    if (rawRpm >= idleRpm) {
      lugReboundStart[i] = 0;
      rpm = rawRpm;
    } else if (lugArmed[i]) {
      if (rawRpm > lugFloor) {
        rpm = rawRpm;
      } else {
        lugArmed[i] = 0;
        lugReboundStart[i] = lugNow;
        lugReboundFrom[i] = lugFloor;
        rpm = lugFloor;
        lugActive = 1;
      }
    } else if (lugReboundStart[i] > 0) {
      double lugDt = lugNow - lugReboundStart[i];
      if (lugDt >= LUG_REBOUND_MS) {
        lugReboundStart[i] = 0;
        rpm = idleRpm;
      } else {
        rpm = lugReboundRpm(lugDt, lugReboundFrom[i], idleRpm);
        lugActive = 1;
      }
    } else {
      rpm = idleRpm;
    }
    if (launchSimOnly && i == 0 && launchHold && !launchActive) {
      if ((rawRpm < idleRpm && speedMps > IDLE_DEADBAND_MPS) || fabs(launchRpm - rpm) < 4) launchHold = 0;
      else rpm = launchRpm;
    }
    if (launchSimOnly && i == 0 && launchActive) {
      rpm = launchRpm;
    }
    if (!ignitionStarted) rpm = 0;
    else if (ignitionAnimStart) rpm = ignitionDisplayRpm(rpm, ignitionAnimNow);
    dialRpmCache[i] = rpm;
    if (renderMask[i]) {
      if (slots[i].visHidden) { slots[i].visHidden = 0; rm_style_prop(slots[i].slot, "visibility", ""); }
      updateDial(&slots[i], i, rpm, car);
      perfDialUpdates++;
      perfRendered[nPerfRendered++] = i;
    } else {
      if (!slots[i].visHidden) { slots[i].visHidden = 1; rm_style_prop(slots[i].slot, "visibility", "hidden"); }
    }
  }
  if (lugActive) scheduleLugAnim();
}
