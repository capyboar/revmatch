
/* ---------------- SIM ---------------- */
#define SIM_VMAX (350 / 3.6)
#define PEDAL_TRAVEL_PX 100
#define UPSHIFT_AT 0.95
#define DOWNSHIFT_AT 0.30
#define DOWNSHIFT_BRAKE_AT 0.35
#define SHIFT_PAUSE_MS 240
#define BLIP_MS 160
#define IDLE_RPM 800

static double simSpeed = 0;
static int simGear = 0;
static int shiftActive = 0;
static double shiftUntil = 0;
static int shiftTo = 0;
static double blipUntil = 0;
static double lastThrDepth = 0;
static double burbleUntil = 0;
static int simRaf = 0;
static double simLastT = 0;
static double lastDownshiftAt = 0;

static void simSpeedReset(void) { simSpeed = 0; simGear = 0; shiftActive = 0; speedMps = 0; }

static void updatePedalUI(void) {
  char t[32];
  snprintf(t, sizeof t, "%s%%", fixedstr(throttleDepth * 100, 1));
  rm_style_prop(throttleForceEl, "width", t);
  rm_style_prop(throttleFillEl, "height", t);
  snprintf(t, sizeof t, "%s%%", fixedstr(brakeDepth * 100, 1));
  rm_style_prop(brakeFillEl, "height", t);
  rm_set_style(brakePedal, "--brk", fixedstr(brakeDepth, 3));
  snprintf(t, sizeof t, "%ld", (long)js_round(throttleDepth * 100));
  rm_set_attr(throttlePedal, "aria-valuenow", t);
  snprintf(t, sizeof t, "%ld", (long)js_round(brakeDepth * 100));
  rm_set_attr(brakePedal, "aria-valuenow", t);
  rm_class(throttlePedal, "active", throttleDepth > 0 ? 2 : 3);
  rm_class(brakePedal, "active", brakeDepth > 0 ? 2 : 3);
}

static int thrPidNull = 1, thrPid = 0;
static double thrStartY = 0;
static int brkPidNull = 1, brkPid = 0;
#define BRAKE_BITE 0.15
#define BRAKE_RAMP_MS 950
static int brakeHeldNull = 1;
static double brakeHeldSince = 0;

static void resetThrottlePedal(void) {
  int oldNull = thrPidNull, old = thrPid;
  thrPidNull = 1;
  if (!oldNull) rm_capture(throttlePedal, old, 1);
  throttleDepth = 0;
  updatePedalUI();
}
static void resetBrakePedal(void) {
  int oldNull = brkPidNull, old = brkPid;
  brkPidNull = 1;
  if (!oldNull) rm_capture(brakePedal, old, 1);
  brakeHeldNull = 1;
  brakeDepth = 0;
  updatePedalUI();
}
static void resetPedals(void) { resetThrottlePedal(); resetBrakePedal(); }

static double brakeForceFor(double heldMs) {
  double t = fmax(0, fmin(1, heldMs / BRAKE_RAMP_MS));
  double e = t * t * (3 - 2 * t);
  return BRAKE_BITE + (1 - BRAKE_BITE) * e;
}
static void updateBrakeHold(double now) {
  if (brakeHeldNull) return;
  brakeDepth = brakeForceFor(now - brakeHeldSince);
  updatePedalUI();
}
static void pedalEvent(int which, int kind, int pid, double clientY) {
  if (kind == 1) {
    if (!audio_isMuted()) audio_resumeOnly();
    if (which == 0) {
      if (!thrPidNull && thrPid != pid) rm_capture(throttlePedal, thrPid, 1);
      thrPidNull = 0; thrPid = pid;
      thrStartY = clientY;
      rm_capture(throttlePedal, thrPid, 0);
      throttleDepth = 0; updatePedalUI();
    } else {
      if (!brkPidNull && brkPid != pid) rm_capture(brakePedal, brkPid, 1);
      brkPidNull = 0; brkPid = pid;
      rm_capture(brakePedal, brkPid, 0);
      brakeHeldNull = 0; brakeHeldSince = rm_now();
      brakeDepth = BRAKE_BITE;
      updatePedalUI();
    }
  } else if (kind == 2) {
    if (which != 0 || thrPidNull || pid != thrPid) return;
    double d = (thrStartY - clientY) / PEDAL_TRAVEL_PX;
    throttleDepth = fmax(0, fmin(1, d));
    updatePedalUI();
  } else if (kind == 3) {
    if (which == 0) {
      if (thrPidNull || pid != thrPid) return;
      resetThrottlePedal();
    } else {
      if (brkPidNull || pid != brkPid) return;
      resetBrakePedal();
    }
  }
}

static double simRpm(void) {
  if (!haveCar) return IDLE_RPM;
  double idle = idleOf(&currentCar); if (!idle) idle = IDLE_RPM;
  double circM = tireCircumferenceM(effectiveTire(&currentCar));
  int gIdx = simGear < 0 ? 0 : simGear;
  if (gIdx > currentCar.ngears - 1) gIdx = currentCar.ngears - 1;
  double r = calcRpm(simSpeed, currentCar.gears[gIdx], currentCar.finalDrive, circM);
  double base = fmax(idle, r);
  if (launchActive && simGear == 0) return fmax(launchRpm, base);
  return base;
}

static void audio_update(double rpm, double thr, int shifting, int blip, int burble, double brk, int igniting);
static void audio_shiftDip(void);
static void audio_shiftClack(void);
static void audio_blip(void);
static void audio_burble(void);

static void simStep(double dt, double now) {
  if (!haveCar) return;
  Car *car = &currentCar;
  int n = car->ngears;
  if (simGear >= n) simGear = n - 1;
  double circM = tireCircumferenceM(effectiveTire(car));
  double rpm = calcRpm(simSpeed, car->gears[simGear], car->finalDrive, circM);

  if (shiftActive && now >= shiftUntil) {
    simGear = shiftTo < 0 ? 0 : shiftTo;
    if (simGear > n - 1) simGear = n - 1;
    shiftActive = 0;
    rpm = calcRpm(simSpeed, car->gears[simGear], car->finalDrive, circM);
  }

  double ratioScale = car->gears[simGear] / car->gears[0];
  double drag = 0.08 + 0.00016 * simSpeed * simSpeed + 0.005 * simSpeed;
  double accel = 0;
  int shifting = shiftActive;
  if (!shifting && throttleDepth > 0 && brakeDepth == 0) {
    double headroom = fmax(0, 1 - pow(simSpeed / SIM_VMAX, 6));
    double rpmFrac = rpm / car->redline;
    double torque = rpmFrac < 0.25 ? 0.72 + rpmFrac : (rpmFrac > 0.9 ? 1 - (rpmFrac - 0.9) * 1.5 : 1);
    accel = throttleDepth * 9.0 * pow(ratioScale, 0.6) * torque * headroom;
    if (simGear == n - 1 && rpm >= getDialMax(car)) accel = 0;
    else if (simGear == n - 1 && throttleDepth > 0.5) accel = fmax(accel, drag + 0.3 * throttleDepth);
  }
  accel -= drag * (simSpeed > 0.05 ? 1 : 0);
  if (!shifting && throttleDepth < 1 && brakeDepth == 0 && simSpeed > 0.3) {
    double lift = 1 - throttleDepth;
    double rpmEB = fmax(0, fmin(1.15, rpm / fmax(1, car->redline)));
    double eb = lift * lift * (0.30 + 0.95 * ratioScale) * (0.45 + 0.55 * rpmEB);
    accel -= eb;
  }
  if (brakeDepth > 0) accel -= brakeDepth * 9.0;
  if (shifting) accel -= 0.15;

  simSpeed += accel * dt;
  if (simSpeed < 0) simSpeed = 0;
  if (simSpeed > SIM_VMAX) simSpeed = SIM_VMAX;
  if (simGear == n - 1 && !shiftActive) {
    double vDialMax = getDialMax(car) * circM / (60 * car->gears[n - 1] * car->finalDrive);
    if (simSpeed > vDialMax) simSpeed = vDialMax;
  }
  if (simSpeed == 0 && brakeDepth > 0) simGear = 0;

  rpm = calcRpm(simSpeed, car->gears[simGear], car->finalDrive, circM);

  if (!shiftActive && simGear < n - 1 && throttleDepth > 0.02 && rpm >= car->redline * UPSHIFT_AT) {
    shiftActive = 1; shiftUntil = now + SHIFT_PAUSE_MS; shiftTo = simGear + 1;
    audio_shiftDip();
  }
  int brakingNow = brakeDepth > 0;
  double downThr = brakingNow
    ? fmax(2400, fmin(2800, car->redline * DOWNSHIFT_BRAKE_AT))
    : fmax(1900, fmin(2200, car->redline * DOWNSHIFT_AT));
  downThr = fmin(downThr, car->redline * 0.6);
  if (!shiftActive && simGear > 0 && rpm < downThr && (brakingNow || throttleDepth < 0.05) && now - lastDownshiftAt > 350
      && calcRpm(simSpeed, car->gears[simGear - 1], car->finalDrive, circM) < car->redline * 0.97) {
    simGear -= 1;
    lastDownshiftAt = now;
    blipUntil = now + BLIP_MS;
    audio_blip();
    audio_shiftClack();
  }
  if (lastThrDepth > 0.5 && throttleDepth < 0.05 && rpm > car->redline * 0.55) {
    burbleUntil = now + 420;
    audio_burble();
  }
  lastThrDepth = throttleDepth;

  speedMps = simSpeed;
  char tag[32];
  snprintf(tag, sizeof tag, "%s%s", simGear < 7 ? ORDINALS[simGear] : "?", shiftActive ? " ⇢" : "");
  if (!rm_text_eq(simGearTagEl, tag)) rm_set_text(simGearTagEl, tag);
  double audioRpm = simRpm();
  double audioThr = throttleDepth;
  int audioIgniting = 0;
  if (!ignitionStarted) {
    audioRpm = 0;
  } else if (ignitionAnimStart) {
    audioIgniting = 1;
    audioRpm = ignitionDisplayRpm(audioRpm, now);
    double ignElapsed = now - ignitionAnimStart;
    double ignFrac = 0;
    if (ignElapsed < IGN_RISE_MS + IGN_HOLD_MS) {
      double riseP = fmax(0, fmin(1, ignElapsed / IGN_RISE_MS));
      ignFrac = 0.55 + 0.45 * pow(riseP, 0.8);
    } else {
      double setQ = fmax(0, fmin(1, (ignElapsed - IGN_RISE_MS - IGN_HOLD_MS) / IGN_SETTLE_MS));
      ignFrac = exp(-3.6 * setQ);
    }
    audioThr = fmax(audioThr, 0.52 * ignFrac);
  }
  audio_update(audioRpm, audioThr, shiftActive, now < blipUntil, now < burbleUntil, brakeDepth, audioIgniting);
  renderHUD();
}
static void simFrame(double t) {
  if (mode != M_SIM) { simRaf = 0; return; }
  double dt = simLastT ? fmin(0.05, fmax(0, (t - simLastT) / 1000)) : 0.016;
  simLastT = t;
  updateBrakeHold(rm_now());
  simStep(dt, rm_now());
  if (mode == M_SIM) { simRaf = 1; rm_raf(3); }
}
static void startSimLoop(void) {
  if (simRaf) return;
  simLastT = 0;
  simRaf = 1;
  rm_raf(3);
}
static void stopSimLoop(void) {
  simRaf = 0;
}
