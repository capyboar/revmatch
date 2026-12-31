
/* ---------------- setup / drivetrain ---------------- */
static void parseTire(const char *tireStr, int *w, int *a, int *r) {
  const char *s = tireStr ? tireStr : "";
  while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
  int len = strlen(s);
  while (len > 0 && (s[len-1] == ' ' || s[len-1] == '\t' || s[len-1] == '\n' || s[len-1] == '\r')) len--;
  int ok = len == 9 && isdigit((unsigned char)s[0]) && isdigit((unsigned char)s[1]) && isdigit((unsigned char)s[2]) && s[3] == '/'
    && isdigit((unsigned char)s[4]) && isdigit((unsigned char)s[5]) && (s[6] == 'R' || s[6] == 'r') && isdigit((unsigned char)s[7]) && isdigit((unsigned char)s[8]);
  if (!ok) { *w = 215; *a = 45; *r = 17; return; }
  *w = (s[0]-'0')*100 + (s[1]-'0')*10 + (s[2]-'0');
  *a = (s[4]-'0')*10 + (s[5]-'0');
  *r = (s[7]-'0')*10 + (s[8]-'0');
}
static double tireCircumferenceM(const char *tireStr) {
  int w, a, r; parseTire(tireStr, &w, &a, &r);
  double diamMm = r * 25.4 + 2 * w * (a / 100.0);
  return M_PI * diamMm / 1000;
}
static double calcRpm(double vMps, double gearRatio, double finalDrive, double circM) {
  if (!vMps || vMps <= 0) return 0;
  return (vMps / circM) * 60 * gearRatio * finalDrive;
}
static double derivedMaxRpm(double redline) {
  double v = ceil((redline + 400) / 1000) * 1000;
  return v > 8000 ? v : 8000;
}
static double getDialMax(const Car *car) {
  if (car->maxRpm > 0) return car->maxRpm;
  return derivedMaxRpm(car->redline);
}
static double idleOf(const Car *car) {
  double v = car ? car->idleRpm : NAN;
  return (v >= 400 && v <= 2500) ? js_round(v) : DEFAULT_IDLE_RPM;
}
static double derivedYellowRpm(double redline) { return js_round(redline * 0.85); }
static double yellowOf(const Car *car) {
  return car->yellowRpm > 0 ? car->yellowRpm : derivedYellowRpm(car->redline);
}

static double EXTRA_RATIOS[7] = {3.626, 2.188, 1.541, 1.213, 1.000, 0.767, 0.620};

/* raw setup fields as parsed from JSON / form */
typedef struct {
  int hasLabel; char label[256];
  int hasGears; double gears[16]; int ngears;
  double finalDrive;
  double redline;
  int hasYellow; double yellowRpm;
  int hasMax; double maxRpm;
  double idleRpm;
  char tire[64];
} RawSetup;

static void js_trim(const char *in, char *out, int n) {
  while (*in && (unsigned char)*in <= ' ') in++;
  int len = strlen(in);
  while (len > 0 && (unsigned char)in[len-1] <= ' ') len--;
  if (len > n - 1) len = n - 1;
  memcpy(out, in, len); out[len] = 0;
}

static void makeCar(const RawSetup *src, Car *out) {
  memset(out, 0, sizeof *out);
  out->ngears = src->hasGears ? src->ngears : 0;
  if (out->ngears > 7) out->ngears = 7;
  for (int i = 0; i < out->ngears; i++) out->gears[i] = src->gears[i];
  double redline = js_round(src->redline);
  double idle = js_round(src->idleRpm);
  if (!(idle >= 400 && idle <= 2500)) idle = DEFAULT_IDLE_RPM;
  char t[256];
  js_trim(src->hasLabel ? src->label : "", t, sizeof t);
  /* toUpperCase (ASCII) then slice(0, 24) */
  for (int i = 0; t[i]; i++) t[i] = toupper((unsigned char)t[i]);
  t[24] = 0;
  strcpy(out->label, t);
  out->finalDrive = src->finalDrive;
  out->redline = redline;
  out->yellowRpm = src->hasYellow ? js_round(src->yellowRpm) : derivedYellowRpm(redline);
  out->maxRpm = src->hasMax ? js_round(src->maxRpm) : derivedMaxRpm(redline);
  out->idleRpm = idle;
  strncpy(out->tire, src->tire, sizeof out->tire - 1);
}

static int validTire(const char *t) {
  return strlen(t) == 9 && isdigit((unsigned char)t[0]) && isdigit((unsigned char)t[1]) && isdigit((unsigned char)t[2]) && t[3] == '/'
    && isdigit((unsigned char)t[4]) && isdigit((unsigned char)t[5]) && t[6] == 'R' && isdigit((unsigned char)t[7]) && isdigit((unsigned char)t[8]);
}
static int validSetup(const Car *c) {
  if (c->ngears < 4 || c->ngears > 7) return 0;
  for (int i = 0; i < c->ngears; i++) {
    if (!(c->gears[i] >= 0.3 && c->gears[i] <= 8)) return 0;
    if (i > 0 && c->gears[i] >= c->gears[i-1]) return 0;
  }
  if (!(c->finalDrive >= 1.5 && c->finalDrive <= 7)) return 0;
  if (!(c->redline >= 2500 && c->redline <= 19500)) return 0;
  if (!(c->yellowRpm >= 1000 && c->maxRpm >= 3000 && c->maxRpm <= 20000)) return 0;
  if (!(c->yellowRpm < c->redline && c->redline <= c->maxRpm)) return 0;
  double idle = idleOf(c);
  if (!(idle >= 400 && idle <= 2500 && idle < c->yellowRpm)) return 0;
  return validTire(c->tire);
}

/* ---- minimal JSON reader for the saved setup ---- */
typedef struct { const char *p; int err; } JP;
static void jws(JP *j) { while (*j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r') j->p++; }
static int jstring(JP *j, char *out, int n) {
  if (*j->p != '"') { j->err = 1; return 0; }
  j->p++;
  int k = 0;
  while (*j->p && *j->p != '"') {
    char c = *j->p++;
    if (c == '\\') {
      char e = *j->p++;
      if (e == 'n') c = '\n'; else if (e == 't') c = '\t'; else if (e == 'r') c = '\r'; else if (e == 'b') c = '\b'; else if (e == 'f') c = '\f';
      else if (e == 'u') { /* keep raw \u escapes unsupported: mark error */ j->err = 1; return 0; }
      else c = e;
    }
    if (k < n - 1) out[k++] = c;
  }
  if (*j->p != '"') { j->err = 1; return 0; }
  j->p++;
  out[k] = 0;
  return 1;
}
static double jnumber(JP *j) {
  char *end;
  double v = strtod(j->p, &end);
  if (end == j->p) { j->err = 1; return NAN; }
  j->p = end;
  return v;
}
static void jskip(JP *j);

static int parseSetupJson(const char *txt, RawSetup *r) {
  JP j = { txt, 0 };
  memset(r, 0, sizeof *r);
  r->finalDrive = NAN; r->redline = NAN; r->idleRpm = NAN;
  jws(&j);
  if (*j.p != '{') return 0;
  j.p++;
  jws(&j);
  if (*j.p == '}') return 1;
  for (;;) {
    jws(&j);
    char key[64];
    if (!jstring(&j, key, sizeof key)) return 0;
    jws(&j);
    if (*j.p != ':') return 0;
    j.p++;
    jws(&j);
    if (!strcmp(key, "label")) {
      if (*j.p == '"') { r->hasLabel = 1; if (!jstring(&j, r->label, sizeof r->label)) return 0; }
      else jskip(&j);
    } else if (!strcmp(key, "gears")) {
      if (*j.p == '[') {
        r->hasGears = 1; r->ngears = 0;
        j.p++; jws(&j);
        if (*j.p != ']') {
          for (;;) {
            jws(&j);
            double v;
            if (*j.p == '"') { char t[64]; if (!jstring(&j, t, sizeof t)) return 0; v = rm_parse_num(t); }
            else if (!strncmp(j.p, "null", 4)) { j.p += 4; v = 0; }
            else v = jnumber(&j);
            if (j.err) return 0;
            if (r->ngears < 16) r->gears[r->ngears++] = v;
            jws(&j);
            if (*j.p == ',') { j.p++; continue; }
            break;
          }
        }
        if (*j.p != ']') return 0;
        j.p++;
      } else jskip(&j);
    } else if (!strcmp(key, "finalDrive") || !strcmp(key, "redline") || !strcmp(key, "idleRpm") || !strcmp(key, "yellowRpm") || !strcmp(key, "maxRpm")) {
      int isNull = 0, isEmpty = 0; double v = NAN;
      if (*j.p == '"') { char t[64]; if (!jstring(&j, t, sizeof t)) return 0; isEmpty = t[0] == 0; v = isEmpty ? 0 : rm_parse_num(t); }
      else if (!strncmp(j.p, "null", 4)) { j.p += 4; isNull = 1; v = 0; }
      else if (!strncmp(j.p, "true", 4)) { j.p += 4; v = 1; }
      else if (!strncmp(j.p, "false", 5)) { j.p += 5; v = 0; }
      else v = jnumber(&j);
      if (j.err) return 0;
      if (!strcmp(key, "finalDrive")) r->finalDrive = v;
      else if (!strcmp(key, "redline")) r->redline = v;
      else if (!strcmp(key, "idleRpm")) r->idleRpm = v;
      else if (!strcmp(key, "yellowRpm")) { r->yellowRpm = v; r->hasYellow = !(isNull || isEmpty); }
      else if (!strcmp(key, "maxRpm")) { r->maxRpm = v; r->hasMax = !(isNull || isEmpty); }
    } else if (!strcmp(key, "tire")) {
      if (*j.p == '"') { if (!jstring(&j, r->tire, sizeof r->tire)) return 0; }
      else jskip(&j);
    } else {
      jskip(&j);
    }
    if (j.err) return 0;
    jws(&j);
    if (*j.p == ',') { j.p++; continue; }
    if (*j.p == '}') { j.p++; break; }
    return 0;
  }
  return 1;
}
static void jskip(JP *j) {
  jws(j);
  char c = *j->p;
  if (c == '"') { char t[512]; jstring(j, t, sizeof t); return; }
  if (c == '{' || c == '[') {
    char open = c, close = c == '{' ? '}' : ']';
    int depth = 0;
    while (*j->p) {
      if (*j->p == '"') { char t[512]; jstring(j, t, sizeof t); continue; }
      if (*j->p == open) depth++;
      else if (*j->p == close) { depth--; if (depth == 0) { j->p++; return; } }
      j->p++;
    }
    j->err = 1; return;
  }
  while (*j->p && *j->p != ',' && *j->p != '}' && *j->p != ']') j->p++;
}

static void defaultSetup(RawSetup *r) {
  memset(r, 0, sizeof *r);
  r->hasLabel = 1; strcpy(r->label, "6MT DEFAULT");
  r->hasGears = 1; r->ngears = 6;
  double g[6] = {3.626, 2.188, 1.541, 1.213, 1.000, 0.767};
  memcpy(r->gears, g, sizeof g);
  r->finalDrive = 4.10; r->redline = 7400; r->hasYellow = 1; r->yellowRpm = 6300; r->hasMax = 1; r->maxRpm = 8000; r->idleRpm = 800;
  strcpy(r->tire, "215/40R18");
}

static void loadSetup(Car *out) {
  static char buf[4096];
  int n = rm_ls_get("revmatch_setup_v2", buf, sizeof buf);
  if (n > 0) {
    RawSetup r;
    if (parseSetupJson(buf, &r)) {
      Car c; makeCar(&r, &c);
      if (validSetup(&c)) { *out = c; return; }
    }
  }
  RawSetup d; defaultSetup(&d);
  makeCar(&d, out);
}
static void jsonEscape(const char *s, SB *b) {
  sb_putc(b, '"');
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"') sb_puts(b, "\\\"");
    else if (c == '\\') sb_puts(b, "\\\\");
    else if (c == '\n') sb_puts(b, "\\n");
    else if (c == '\r') sb_puts(b, "\\r");
    else if (c == '\t') sb_puts(b, "\\t");
    else if (c < 0x20) { char t[8]; snprintf(t, sizeof t, "\\u%04x", c); sb_puts(b, t); }
    else sb_putc(b, (char)c);
  }
  sb_putc(b, '"');
}
static void saveSetup(const Car *c) {
  SB b; sb_init(&b);
  sb_puts(&b, "{\"label\":"); jsonEscape(c->label, &b);
  sb_puts(&b, ",\"gears\":[");
  for (int i = 0; i < c->ngears; i++) { if (i) sb_putc(&b, ','); sb_num(&b, c->gears[i]); }
  sb_puts(&b, "],\"finalDrive\":"); sb_num(&b, c->finalDrive);
  sb_puts(&b, ",\"redline\":"); sb_num(&b, c->redline);
  sb_puts(&b, ",\"yellowRpm\":"); sb_num(&b, c->yellowRpm);
  sb_puts(&b, ",\"maxRpm\":"); sb_num(&b, c->maxRpm);
  sb_puts(&b, ",\"idleRpm\":"); sb_num(&b, idleOf(c));
  sb_puts(&b, ",\"tire\":"); jsonEscape(c->tire, &b);
  sb_putc(&b, '}');
  rm_ls_set("revmatch_setup_v2", b.p ? b.p : "");
  free(b.p);
}
static const char *effectiveTire(const Car *car) { return car ? car->tire : ""; }
