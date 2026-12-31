
/* ---------------- select car ---------------- */
static void selectCar(const Car *car) {
  currentCar = *car;
  haveCar = 1;
  manualWindowStartNull = 1;
  heldStartNull = 1;
  autoStart = 0;
  clearHoldTimer();
  trackKey[0] = 0;
  if (simGear >= car->ngears) simGear = car->ngears - 1;
  shiftActive = 0;
  resetPedals();
  if (car->label[0]) rm_set_text(carNameEl, car->label);
  else { char t[16]; snprintf(t, sizeof t, "%dMT", car->ngears); rm_set_text(carNameEl, t); }
  char meta[160];
  snprintf(meta, sizeof meta, "%dMT · FD %s · %s · RL %s", car->ngears, numstr(car->finalDrive), car->tire, numstr(car->redline));
  rm_set_text(carMetaEl, meta);
  renderHUD();
}

/* ---------------- ignition ---------------- */
static void ignitionFrame(double t) {
  ignitionRaf = 0;
  if (!ignitionAnimStart) return;
  ignitionAnimNow = t;
  double ignDur = ignitionMoving ? IGN_MOVE_MS : (IGN_RISE_MS + IGN_HOLD_MS + IGN_SETTLE_MS);
  if (t - ignitionAnimStart >= ignDur) {
    ignitionAnimStart = 0;
    if (ignitionMoving && mode == M_GPS) speedMps = gpsTargetMps;
    ignitionMoving = 0;
    renderHUD();
    if (mode == M_GPS) startGpsLoop();
    return;
  }
  renderHUD();
  ignitionRaf = 1;
  rm_raf(4);
}
static void ignite(void) {
  if (ignitionStarted) return;
  ignitionStarted = 1;
  ignitionMoving = mode == M_GPS && gpsTargetMps > IDLE_DEADBAND_MPS;
  if (ignitionMoving) speedMps = gpsTargetMps;
  ignitionAnimStart = rm_now();
  ignitionAnimNow = ignitionAnimStart;
  renderHUD();
  if (!ignitionRaf) { ignitionRaf = 1; rm_raf(4); }
}
static int isSimStandbyMuteTap(int target) {
  return mode == M_SIM && audio_isMuted() && target && rm_closest(target, "#muteBtn");
}

/* ---------------- setup modal / form ---------------- */
static int gearCount = 6;
static void updateTirePreview(void);
static const char *fmtRatio(double v) {
  char *t = tmpstr();
  rm_fmt_fixed(v, 3, t, 64);
  char *dot = strchr(t, '.');
  while (dot && (int)strlen(t) - (int)(dot - t) - 1 > 2 && t[strlen(t) - 1] == '0') t[strlen(t) - 1] = 0;
  return t;
}
static void setGearCount(int n, const double *values, int hasValues) {
  char prev[7][64]; int nprev = 0;
  int list = rm_qsa(setupGearInputs, "input");
  int ln = rm_len(list);
  for (int i = 0; i < ln && nprev < 7; i++) { int el = rm_item(list, i); rm_get_value(el, prev[nprev++], 64); rm_release(el); }
  rm_release(list);
  gearCount = n;
  list = rm_qsa(gearCountSel, ".gc-btn");
  ln = rm_len(list);
  for (int i = 0; i < ln; i++) {
    int b = rm_item(list, i);
    char d[8]; rm_data(b, "n", d, sizeof d);
    rm_class(b, "active", atoi(d) == n ? 2 : 3);
    rm_release(b);
  }
  rm_release(list);
  SB b; sb_init(&b);
  for (int i = 0; i < n; i++) {
    const char *val;
    char vb[64];
    if (hasValues) val = fmtRatio(values[i]);
    else if (i < nprev && prev[i][0]) { strcpy(vb, prev[i]); val = vb; }
    else val = numstr(EXTRA_RATIOS[i]);
    char t[400];
    snprintf(t, sizeof t, "<div class=\"form-field\"><label for=\"cg_%d\">%s</label><input id=\"cg_%d\" type=\"text\" inputmode=\"decimal\" value=\"%s\"></div>", i, ORDINALS[i], i, val);
    sb_puts(&b, t);
  }
  rm_set_html(setupGearInputs, b.p ? b.p : "");
  free(b.p);
}
static void fillForm(const Car *c) {
  rm_set_value(rm_by_id("cName"), c->label);
  setGearCount(c->ngears, c->gears, 1);
  rm_set_value(rm_by_id("cFinalDrive"), fmtRatio(c->finalDrive));
  char t[32];
  snprintf(t, sizeof t, "%s", numstr(c->redline)); rm_set_value(rm_by_id("cRedline"), t);
  snprintf(t, sizeof t, "%s", numstr(c->maxRpm)); rm_set_value(rm_by_id("cMaxRpm"), t);
  snprintf(t, sizeof t, "%s", numstr(c->yellowRpm)); rm_set_value(rm_by_id("cYellow"), t);
  snprintf(t, sizeof t, "%s", numstr(idleOf(c))); rm_set_value(rm_by_id("cIdle"), t);
  int w, a, r; parseTire(c->tire, &w, &a, &r);
  snprintf(t, sizeof t, "%d", w); rm_set_value(cTireW, t);
  snprintf(t, sizeof t, "%d", a); rm_set_value(cTireA, t);
  snprintf(t, sizeof t, "%d", r); rm_set_value(cTireR, t);
  updateTirePreview();
}
static void updateTirePreview(void) {
  char bw[64], ba[64], br[64];
  rm_get_value(cTireW, bw, sizeof bw); rm_get_value(cTireA, ba, sizeof ba); rm_get_value(cTireR, br, sizeof br);
  double w = bw[0] ? rm_parse_num(bw) : 0, a = ba[0] ? rm_parse_num(ba) : 0, r = br[0] ? rm_parse_num(br) : 0;
  if (!w || !a || !r || isnan(w) || isnan(a) || isnan(r)) { rm_set_text(tirePreview, "Enter valid tire size"); return; }
  double diamMm = r * 25.4 + 2 * w * (a / 100);
  double circM = M_PI * diamMm / 1000;
  char t[200];
  snprintf(t, sizeof t, "%s/%sR%s · Ø %s\" (%ld mm) · Circ %s m", numstr(w), numstr(a), numstr(r), fixedstr(diamMm / 25.4, 2), (long)js_round(diamMm), fixedstr(circM, 3));
  rm_set_text(tirePreview, t);
}
static void openModal(void) {
  resetPedals();
  fillForm(&currentCar);
  rm_set_text(setupErr, "");
  rm_class(modalBackdrop, "open", 1);
}
static void closeModal(void) { rm_class(modalBackdrop, "open", 0); }

static void cleanDecimal(const char *s, char *out, int n) {
  int k = 0, dot = 0;
  for (int i = 0; s[i] && k < n - 1; i++) {
    char ch = s[i];
    if (ch >= '0' && ch <= '9') out[k++] = ch;
    else if (ch == '.' && !dot) { out[k++] = '.'; dot = 1; }
  }
  out[k] = 0;
}
static void cleanInteger(const char *s, char *out, int n) {
  int k = 0;
  for (int i = 0; s[i] && k < n - 1; i++) if (s[i] >= '0' && s[i] <= '9') out[k++] = s[i];
  out[k] = 0;
}
typedef struct { int dec; double min, max; int decimals; } Rule;
static int ruleFor(int el, Rule *r) {
  if (!el || !rm_tag_is(el, "INPUT")) return 0;
  char id[32];
  if (rm_get_attr(el, "id", id, sizeof id) < 0) return 0;
  if (!strncmp(id, "cg_", 3) && id[3] >= '0' && id[3] <= '9') { r->dec = 1; r->min = 0.30; r->max = 8.00; r->decimals = 3; return 1; }
  if (!strcmp(id, "cFinalDrive")) { r->dec = 1; r->min = 1.50; r->max = 7.00; r->decimals = 3; return 1; }
  if (!strcmp(id, "cRedline")) { r->dec = 0; r->min = 3000; r->max = 19500; r->decimals = 0; return 1; }
  if (!strcmp(id, "cMaxRpm")) { r->dec = 0; r->min = 4000; r->max = 20000; r->decimals = 0; return 1; }
  if (!strcmp(id, "cYellow")) { r->dec = 0; r->min = 2000; r->max = 19000; r->decimals = 0; return 1; }
  if (!strcmp(id, "cIdle")) { r->dec = 0; r->min = 400; r->max = 2500; r->decimals = 0; return 1; }
  if (!strcmp(id, "cTireW")) { r->dec = 0; r->min = 125; r->max = 405; r->decimals = 0; return 1; }
  if (!strcmp(id, "cTireA")) { r->dec = 0; r->min = 20; r->max = 95; r->decimals = 0; return 1; }
  if (!strcmp(id, "cTireR")) { r->dec = 0; r->min = 10; r->max = 26; r->decimals = 0; return 1; }
  return 0;
}
static int idIs(int el, const char *id) { char t[32]; if (rm_get_attr(el, "id", t, sizeof t) < 0) return 0; return !strcmp(t, id); }
static int isTireField(int el) { return idIs(el, "cTireW") || idIs(el, "cTireA") || idIs(el, "cTireR"); }
static double clampField(int el, const Rule *r) {
  char v[128], c[128];
  rm_get_value(el, v, sizeof v);
  if (r->dec) cleanDecimal(v, c, sizeof c); else cleanInteger(v, c, sizeof c);
  rm_set_value(el, c);
  if (!c[0] || !strcmp(c, ".")) { rm_set_value(el, ""); return NAN; }
  double x = rm_parse_num(c);
  if (!isfinite(x)) { rm_set_value(el, ""); return NAN; }
  if (x < r->min) x = r->min;
  if (x > r->max) x = r->max;
  if (r->decimals) {
    rm_set_value(el, fmtRatio(x));
  } else {
    char t[32]; snprintf(t, sizeof t, "%ld", (long)js_round(x));
    rm_set_value(el, t);
  }
  return x;
}
static void clampAllCustomFields(void) {
  int list = rm_qsa(setupFormEl, "input");
  int n = rm_len(list);
  for (int i = 0; i < n; i++) {
    int el = rm_item(list, i);
    Rule r;
    char v[128]; rm_get_value(el, v, sizeof v);
    if (ruleFor(el, &r) && v[0]) clampField(el, &r);
    rm_release(el);
  }
  rm_release(list);
  updateTirePreview();
}
static double fieldNum(const char *id, char *buf, int n) {
  int el = rm_by_id(id);
  rm_get_value(el, buf, n);
  rm_release(el);
  return buf[0] ? rm_parse_num(buf) : 0;
}
static void onSubmit(void) {
  rm_set_text(setupErr, "");
  clampAllCustomFields();
  double gears[7];
  for (int i = 0; i < gearCount; i++) {
    char id[16], buf[64];
    snprintf(id, sizeof id, "cg_%d", i);
    double g = fieldNum(id, buf, sizeof buf);
    if (!g || isnan(g)) { char t[64]; snprintf(t, sizeof t, "Enter a ratio for %s gear.", ORDINALS[i]); rm_set_text(setupErr, t); return; }
    gears[i] = g;
  }
  for (int j = 1; j < gearCount; j++) {
    if (gears[j] >= gears[j - 1]) { char t[80]; snprintf(t, sizeof t, "%s ratio must be lower than %s.", ORDINALS[j], ORDINALS[j - 1]); rm_set_text(setupErr, t); return; }
  }
  char b1[64], b2[64], b3[64], b4[64], b5[64], bw[64], ba[64], br[64], name[128];
  double fd = fieldNum("cFinalDrive", b1, sizeof b1);
  double rl = fieldNum("cRedline", b2, sizeof b2);
  double mx = fieldNum("cMaxRpm", b3, sizeof b3);
  double yl = fieldNum("cYellow", b4, sizeof b4);
  int idleEl = rm_by_id("cIdle"); rm_get_value(idleEl, b5, sizeof b5); rm_release(idleEl);
  double idle = b5[0] == 0 ? DEFAULT_IDLE_RPM : rm_parse_num(b5);
  double w = fieldNum("cTireW", bw, sizeof bw), a = fieldNum("cTireA", ba, sizeof ba), r = fieldNum("cTireR", br, sizeof br);
  int nameEl = rm_by_id("cName"); rm_get_value(nameEl, name, sizeof name); rm_release(nameEl);
  if (!fd || !rl || !mx || !yl || !w || !a || !r) { rm_set_text(setupErr, "Please complete all fields."); return; }
  if (!(yl < rl && rl <= mx)) { rm_set_text(setupErr, "Yellow zone must be below Redline, and Redline must not exceed Max RPM"); return; }
  if (!(idle >= 400 && idle <= 2500)) { rm_set_text(setupErr, "Idle RPM must be between 400 and 2500"); return; }
  if (!(idle < yl)) { rm_set_text(setupErr, "Idle RPM must be below Yellow zone"); return; }
  RawSetup rs; memset(&rs, 0, sizeof rs);
  rs.hasLabel = 1; strncpy(rs.label, name, sizeof rs.label - 1);
  rs.hasGears = 1; rs.ngears = gearCount; for (int i = 0; i < gearCount; i++) rs.gears[i] = gears[i];
  rs.finalDrive = fd; rs.redline = rl; rs.hasYellow = 1; rs.yellowRpm = yl; rs.hasMax = 1; rs.maxRpm = mx; rs.idleRpm = idle;
  snprintf(rs.tire, sizeof rs.tire, "%s/%sR%s", numstr(w), numstr(a), numstr(r));
  Car car; makeCar(&rs, &car);
  if (!validSetup(&car)) { rm_set_text(setupErr, "Please check the setup values."); return; }
  saveSetup(&car);
  selectCar(&car);
  closeModal();
}

/* ---------------- layout settle ---------------- */
static char lastLayoutSig[128] = "";
static void layoutSignature(char *out, int n) {
  double w = rm_rect(viewportEl, 0), h = rm_rect(viewportEl, 1);
  snprintf(out, n, "%ldx%ld|%s|%ldx%ld", (long)js_round(w), (long)js_round(h), isPhonePortrait() ? "tri" : "flat", (long)js_round(rm_inner(0)), (long)js_round(rm_inner(1)));
}
static void relayoutNow(void) {
  if (!haveCar) return;
  triGeomValid = 0;
  renderHUD();
  layoutSignature(lastLayoutSig, sizeof lastLayoutSig);
}
static int layoutRafStage = 0;
static void scheduleLayoutSettle(void) {
  for (int i = 0; i < nLayoutTimers; i++) rm_clear_timeout(layoutTimers[i]);
  nLayoutTimers = 0;
  relayoutNow();
  layoutRafStage = 1;
  rm_raf(5);
  static const int ms[5] = {60, 120, 300, 600, 1000};
  for (int i = 0; i < 5; i++) layoutTimers[nLayoutTimers++] = rm_timeout(TM_LAYOUT_BASE + i, ms[i]);
}
