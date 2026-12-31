
/* ---------------- dial colours ---------------- */
static int hex2(const char *s) { int v = 0; for (int i = 0; i < 2; i++) { char c = s[i]; v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; }
static const char *hexMix(const char *a, const char *b, double t) {
  int pa[3] = { hex2(a+1), hex2(a+3), hex2(a+5) };
  int pb[3] = { hex2(b+1), hex2(b+3), hex2(b+5) };
  char *o = tmpstr(); strcpy(o, "#");
  for (int i = 0; i < 3; i++) { char t2[8]; snprintf(t2, sizeof t2, "%02x", (int)js_round(pa[i] + (pb[i] - pa[i]) * t)); strcat(o, t2); }
  return o;
}
static const char *hexLerp(const char *a, const char *b, double t) {
  t = fmax(0, fmin(1, t));
  long pa = strtol(a + 1, NULL, 16), pb = strtol(b + 1, NULL, 16);
  int r = (int)js_round(((pa >> 16) & 255) + (((pb >> 16) & 255) - ((pa >> 16) & 255)) * t);
  int g = (int)js_round(((pa >> 8) & 255) + (((pb >> 8) & 255) - ((pa >> 8) & 255)) * t);
  int bl = (int)js_round((pa & 255) + ((pb & 255) - (pa & 255)) * t);
  char *o = tmpstr();
  snprintf(o, 16, "#%06x", (r << 16) | (g << 8) | bl);
  return o;
}
static const char *rgbaOf(const char *hex, double a) {
  long p = strtol(hex + 1, NULL, 16);
  char *o = tmpstr();
  snprintf(o, 64, "rgba(%ld,%ld,%ld,%s)", (p >> 16) & 255, (p >> 8) & 255, p & 255, fixedstr(a, 3));
  return o;
}
typedef struct { const char *col; double energy; int zone; } Energy;
static Energy digitalEnergy(double rpm, const Car *car) {
  double yellow = yellowOf(car), red = car->redline;
  Energy e; e.col = NULL;
  double f = rpm / fmax(1, yellow);
  if (rpm >= red) { e.col = "#ff1e38"; e.energy = 1; e.zone = 3; }
  else if (rpm >= yellow) {
    double t = (rpm - yellow) / fmax(1, red - yellow);
    e.col = hexLerp("#ffb300", "#ff5200", t); e.energy = 0.82 + 0.14 * t; e.zone = 2;
  } else if (f < 0.30) {
    e.col = hexLerp("#eef6ff", "#bfeaff", f / 0.30); e.energy = 0.22 + 0.1 * (f / 0.30); e.zone = 0;
  } else if (f < 0.62) {
    double t1 = (f - 0.30) / 0.32;
    e.col = hexLerp("#5ce1ff", "#00e5ff", t1); e.energy = 0.42 + 0.16 * t1; e.zone = 0;
  } else {
    double t2 = (f - 0.62) / 0.38;
    e.col = t2 < 0.4 ? hexLerp("#00e5ff", "#3df5d4", t2 / 0.4)
          : t2 < 0.75 ? hexLerp("#3df5d4", "#ffd166", (t2 - 0.4) / 0.35)
          : hexLerp("#ffd166", "#ffaa00", (t2 - 0.75) / 0.25);
    e.energy = 0.58 + 0.22 * t2; e.zone = 1;
  }
  return e;
}
static int rpmZone(double rpm, const Car *car) {
  if (rpm >= car->redline) return 2;
  if (rpm >= yellowOf(car)) return 1;
  return 0;
}
static double degFor(double val, double dialMax) {
  return DIAL_START + fmax(0, fmin(1, val / dialMax)) * DIAL_SWEEP;
}

/* ---------------- per-slot cached refs ---------------- */
#define MAXG 7
#define MAXSEG 60
typedef struct { int el; char base[16]; char r[4]; char stroke[48]; } Seg;
typedef struct {
  int slot;
  int refsCached;
  int rr, rg, rgAmb, needle, needleShadow, tip, tipLine, tipGW, tipGC;
  Seg segs[MAXSEG]; int nsegs;
  int bloomArc, cometG, cometOrb;
  int gStops[32]; int ngstops;
  int rim, rimG, rimG1, rimG2, amb, sw, dv, dvG, halo, cg;
  /* dirty cache: key -> string */
  char ck[64][24]; char cv[64][160]; int nck;
  int glowColSet; char glowCol[32];
  int lastDegSet; char lastDeg[32];
  int lastRpmSet; long lastRpm;
  int lastZoneSet; int lastZone;
  int lastStyleSet; int lastStyle;
  int lastTxtSet; char lastTxt[24];
  int lastGTxtSet; char lastGTxt[24];
  int wake;
  int visHidden;
  int minors[96]; double minorVal[96]; char minorStroke[96][12]; int nminors;
} Slot;
static Slot slots[MAXG];
static int nSlots = 0;

static int q1(int root, const char *sel) { return rm_qs(root, sel); }
static void cacheSlotRefs(Slot *S) {
  int slot = S->slot;
  int tip = q1(slot, ".tip");
  S->tip = tip;
  int list = rm_qsa(slot, ".dseg");
  S->nsegs = rm_len(list);
  if (S->nsegs > MAXSEG) S->nsegs = MAXSEG;
  for (int i = 0; i < S->nsegs; i++) {
    int el = rm_item(list, i);
    S->segs[i].el = el;
    if (rm_data(el, "c", S->segs[i].base, sizeof S->segs[i].base) < 0) S->segs[i].base[0] = 0;
    if (rm_data(el, "r", S->segs[i].r, sizeof S->segs[i].r) < 0) S->segs[i].r[0] = 0;
    if (rm_get_attr(el, "stroke", S->segs[i].stroke, sizeof S->segs[i].stroke) < 0) S->segs[i].stroke[0] = 0;
  }
  rm_release(list);
  S->rr = q1(slot, ".rpm-read");
  S->rg = q1(slot, ".rpm-glow");
  S->rgAmb = q1(slot, ".rpm-glow-amb");
  S->needle = q1(slot, ".needle");
  S->needleShadow = q1(slot, ".needle-shadow-g");
  S->tipLine = tip ? q1(tip, ".tip-line") : 0;
  S->tipGW = tip ? q1(tip, ".tip-glow-w") : 0;
  S->tipGC = tip ? q1(tip, ".tip-glow-c") : 0;
  S->bloomArc = q1(slot, ".dseg-bloom-arc");
  S->cometG = q1(slot, ".dseg-comet-g");
  S->cometOrb = q1(slot, ".dseg-comet-orb");
  list = rm_qsa(slot, ".gstop-s, .gstop-t, .gstop-d");
  S->ngstops = rm_len(list); if (S->ngstops > 32) S->ngstops = 32;
  for (int i = 0; i < S->ngstops; i++) S->gStops[i] = rm_item(list, i);
  rm_release(list);
  S->rim = q1(slot, ".d-rim");
  S->rimG = q1(slot, ".d-rim-glow");
  S->rimG1 = q1(slot, ".d-rim-g1");
  S->rimG2 = q1(slot, ".d-rim-g2");
  S->amb = q1(slot, ".d-ambient");
  S->sw = q1(slot, ".p-sweep");
  S->dv = q1(slot, ".p-divider");
  S->dvG = q1(slot, ".p-divider-glow");
  S->halo = q1(slot, ".p-halo");
  S->cg = q1(slot, ".center-gear");
  list = rm_qsa(slot, ".d-minor");
  S->nminors = rm_len(list); if (S->nminors > 96) S->nminors = 96;
  for (int i = 0; i < S->nminors; i++) {
    int el = rm_item(list, i);
    char vb[24];
    S->minors[i] = el;
    if (rm_data(el, "v", vb, sizeof vb) < 0) vb[0] = 0;
    S->minorVal[i] = atof(vb);
    if (rm_get_attr(el, "stroke", S->minorStroke[i], sizeof S->minorStroke[i]) < 0) strcpy(S->minorStroke[i], "#56627c");
  }
  rm_release(list);
  S->nck = 0; S->glowColSet = 0;
  S->lastDegSet = 0; S->lastRpmSet = 0; S->lastZoneSet = 0; S->lastStyleSet = 0; S->lastTxtSet = 0; S->lastGTxtSet = 0;
  S->wake = 1;
  S->refsCached = 1;
}
static int cacheFind(Slot *S, const char *key) {
  for (int i = 0; i < S->nck; i++) if (!strcmp(S->ck[i], key)) return i;
  return -1;
}
static void setA(Slot *S, const char *key, int el, const char *name, const char *val) {
  if (!el) return;
  int i = cacheFind(S, key);
  if (i >= 0 && !strcmp(S->cv[i], val)) return;
  if (i < 0) { i = S->nck++; strncpy(S->ck[i], key, 23); S->ck[i][23] = 0; }
  strncpy(S->cv[i], val, 159); S->cv[i][159] = 0;
  rm_set_attr(el, name, val);
}
static void setF(Slot *S, const char *key, int el, const char *val) {
  if (!el) return;
  int i = cacheFind(S, key);
  if (i >= 0 && !strcmp(S->cv[i], val)) return;
  if (i < 0) { i = S->nck++; strncpy(S->ck[i], key, 23); S->ck[i][23] = 0; }
  strncpy(S->cv[i], val, 159); S->cv[i][159] = 0;
  rm_style_prop(el, "filter", val);
}
static void setSegStroke(Seg *rec, const char *col) {
  if (rec && strcmp(rec->stroke, col)) { strncpy(rec->stroke, col, 47); rec->stroke[47] = 0; rm_set_attr(rec->el, "stroke", col); }
}
static void setGlowColor(Slot *S, const char *col) {
  if (!S->ngstops || (S->glowColSet && !strcmp(S->glowCol, col))) return;
  S->glowColSet = 1; strncpy(S->glowCol, col, 31); S->glowCol[31] = 0;
  for (int k = 0; k < S->ngstops; k++) rm_set_attr(S->gStops[k], "stop-color", col);
}
static const char *sectorPath(double aStart, double aEnd, double rOuter) {
  double span = aEnd - aStart;
  if (span <= 0.2) return "";
  double x1, y1, x2, y2;
  polarToXY(100, 100, rOuter, aStart, &x1, &y1);
  polarToXY(100, 100, rOuter, aEnd, &x2, &y2);
  char *o = tmpstr();
  SB b; sb_init(&b);
  sb_puts(&b, "M 100 100 L "); sb_puts(&b, fx(x1, 2)); sb_putc(&b, ' '); sb_puts(&b, fx(y1, 2));
  sb_puts(&b, " A "); sb_num(&b, rOuter); sb_putc(&b, ' '); sb_num(&b, rOuter); sb_puts(&b, " 0 "); sb_puts(&b, span > 180 ? "1" : "0"); sb_puts(&b, " 1 ");
  sb_puts(&b, fx(x2, 2)); sb_putc(&b, ' '); sb_puts(&b, fx(y2, 2)); sb_puts(&b, " Z");
  snprintf(o, 256, "%s", b.p); free(b.p);
  return o;
}

static long perfDialUpdates = 0;
static int perfWarmAll = 0;
static int warmAllDials = 0;
static int wheelWarm = 0;
static int lastVisStartNull = 1;
static int lastVisStart = 0;
static double dialRpmCache[MAXG];
static long perfSkipped = 0;
static int perfRendered[MAXG]; static int nPerfRendered = 0;
static char trackKey[256] = "";

static void setMinorStroke(Slot *S, int k, const char *col) {
  if (strcmp(S->minorStroke[k], col)) {
    strncpy(S->minorStroke[k], col, 11); S->minorStroke[k][11] = 0;
    rm_set_attr(S->minors[k], "stroke", col);
  }
}
/* Digital grey-blue minor ticks light up once the RPM band has swept past them.
   Colour follows the lit band at that tick: normal zone cyan/ice. Yellow and red
   minor ticks are already amber/red, and major ticks are left alone.
   Ticks not yet reached stay #56627c. */
static void updateMinorTicks(Slot *S, double rpm, const Car *car) {
  const char *litCol = "#7ce8ff";
  if (rpm >= car->redline) litCol = CP_RED;
  else if (rpm >= yellowOf(car)) litCol = CP_AMBER;
  for (int k = 0; k < S->nminors; k++) {
    int lit = rpm > 0 && S->minorVal[k] <= rpm + 1e-6;
    setMinorStroke(S, k, lit ? litCol : "#56627c");
  }
}

static void updateDial(Slot *S, int i, double rpm, const Car *car) {
  if (!S->refsCached) cacheSlotRefs(S);
  double dialMax = getDialMax(car);
  int over = rpm >= car->redline;
  int zone = rpmZone(rpm, car);
  int warn = zone == 1;
  double deg = degFor(rpm, dialMax);
  char degKey[32]; rm_fmt_fixed(deg, 1, degKey, sizeof degKey);
  long rpmKey = (long)js_round(rpm);
  int digital = style == ST_DIGITAL;
  int pulsing = digital && rpm >= car->redline * 0.93;
  if (!S->wake && !pulsing && S->lastStyleSet && S->lastStyle == style && S->lastDegSet && !strcmp(S->lastDeg, degKey) && S->lastRpmSet && S->lastRpm == rpmKey && S->lastZoneSet && S->lastZone == zone) {
    perfSkipped++;
    return;
  }
  S->wake = 0;
  S->lastStyleSet = 1; S->lastStyle = style; S->lastDegSet = 1; strcpy(S->lastDeg, degKey); S->lastRpmSet = 1; S->lastRpm = rpmKey; S->lastZoneSet = 1; S->lastZone = zone;
  perfDialUpdates++;
  rm_class(S->slot, "is-over", over ? 2 : 3);
  rm_class(S->slot, "is-warn", warn ? 2 : 3);
  char rpmTxt[24]; snprintf(rpmTxt, sizeof rpmTxt, "%ld", rpmKey);
  int rr = S->rr;
  if (rr && !(S->lastTxtSet && !strcmp(S->lastTxt, rpmTxt))) { S->lastTxtSet = 1; strcpy(S->lastTxt, rpmTxt); rm_set_text(rr, rpmTxt); }
  if (style == ST_ANALOG) {
    char tf[64]; snprintf(tf, sizeof tf, "rotate(%s 100 100)", degKey);
    setA(S, "ntf", S->needle, "transform", tf);
    char tf2[96]; snprintf(tf2, sizeof tf2, "translate(1.5 1.5) %s", tf);
    setA(S, "nstf", S->needleShadow, "transform", tf2);
    if (rr) {
      const char *lcdFill = over ? "#FF2A4B" : warn ? "#FFB800" : "#E4F1FA";
      setA(S, "rrfill", rr, "fill", lcdFill);
      char f[96]; snprintf(f, sizeof f, "drop-shadow(0 0 1.6px %s)", over ? "rgba(255,42,75,0.7)" : warn ? "rgba(255,184,0,0.7)" : "rgba(228,241,250,0.55)");
      setF(S, "rrf", rr, f);
    }
  } else if (digital) {
    char tf[64]; snprintf(tf, sizeof tf, "rotate(%s 100 100)", degKey);
    setA(S, "ttf", S->tip, "transform", tf);
    Energy en = digitalEnergy(rpm, car);
    double pulse = over ? 0.78 + 0.22 * sin(rm_now() / 1000 * M_PI * 2 * 5) : 1;
    char ecol[16]; strcpy(ecol, en.col);
    setA(S, "tipstroke", S->tipLine, "stroke", over ? "#ffd9de" : "#ffffff");
    setGlowColor(S, ecol);
    setA(S, "tipgw", S->tipGW, "opacity", fixedstr(fmin(1, 0.65 + 0.22 * en.energy), 3));
    setA(S, "tipgco", S->tipGC, "opacity", fixedstr(fmin(1, 0.65 + 0.35 * en.energy * pulse), 3));
    if (rr) {
      setA(S, "rrfill", rr, "fill", rpm < yellowOf(car) * 0.30 ? "#d6e6f5" : ecol);
      int rg = S->rg;
      if (rg) {
        char rgCol[16]; strcpy(rgCol, rpm < yellowOf(car) * 0.30 ? "#d6e6f5" : ecol);
        if (!(S->lastGTxtSet && !strcmp(S->lastGTxt, rpmTxt))) { S->lastGTxtSet = 1; strcpy(S->lastGTxt, rpmTxt); rm_set_text(rg, rpmTxt); }
        setA(S, "rgstroke", rg, "stroke", rgCol);
        setA(S, "rgop", rg, "opacity", fixedstr(fmin(0.18, 0.08 + 0.09 * en.energy * pulse), 3));
        setA(S, "rgamb", S->rgAmb, "opacity", fixedstr(fmin(0.68, 0.30 + 0.36 * en.energy * pulse), 3));
      }
    }
    int litCount = 0;
    for (int s = 0; s < S->nsegs; s++) {
      if (rpm > 0 && ((s + 0.5) / DIGI_SEGS) * dialMax <= rpm) litCount = s + 1;
    }
    for (int s2 = 0; s2 < S->nsegs; s2++) {
      Seg *rec = &S->segs[s2];
      int lit = s2 < litCount;
      if (lit) {
        char base[16]; strcpy(base, rec->base);
        int near = litCount - 1 - s2;
        double lead = fmin(1, near / 9.0);
        char segCol[32];
        if (!strcmp(rec->r, "0")) {
          char tail[16]; strcpy(tail, hexLerp("#eef6ff", ecol, 0.55));
          strcpy(segCol, hexLerp(ecol, tail, lead));
          if (en.zone == 0 && rpm < yellowOf(car) * 0.30) strcpy(segCol, hexLerp("#eef6ff", ecol, 0.6 - 0.3 * lead));
        } else {
          strcpy(segCol, hexLerp(base, ecol, near < 9 ? 0.45 * (1 - lead) : 0.15));
        }
        setSegStroke(rec, segCol);
      } else {
        setSegStroke(rec, !strcmp(rec->r, "1") ? "rgba(255,0,60,0.22)" : !strcmp(rec->r, "2") ? "rgba(255,184,0,0.24)" : "#161b28");
      }
    }
    double sweepDegAll = fmax(0, fmin(DIAL_SWEEP, deg - DIAL_START));
    if (rpm > 0 && sweepDegAll > 0.5) {
      double bEnd = DIAL_START + sweepDegAll + 1.5;
      double bStart = DIAL_START - 1.5;
      setA(S, "blmd", S->bloomArc, "d", sectorPath(bStart, bEnd, 99));
      setA(S, "blmop", S->bloomArc, "opacity", fixedstr(fmin(1, 0.56 + 0.40 * en.energy * pulse), 3));
      setA(S, "cmttf", S->cometG, "transform", tf);
      setA(S, "cmtop", S->cometOrb, "opacity", fixedstr(fmin(1, 0.45 + 0.48 * en.energy * pulse), 3));
    } else {
      setA(S, "blmop", S->bloomArc, "opacity", "0");
      setA(S, "cmtop", S->cometOrb, "opacity", "0");
    }
    if (S->rim) {
      setA(S, "rimstroke", S->rim, "stroke", rgbaOf(ecol, 0.08 + 0.3 * en.energy * pulse));
      const char *rimOp = en.energy > 0.55 ? fixedstr(fmin(1, (en.energy - 0.55) / 0.45 * pulse), 3) : "0";
      setA(S, "rimg1s", S->rimG1, "stroke", ecol);
      setA(S, "rimg2s", S->rimG2, "stroke", ecol);
      setA(S, "rimgop", S->rimG, "opacity", rimOp);
    }
    if (S->amb) {
      setA(S, "ambfill", S->amb, "fill", ecol);
      setA(S, "ambop", S->amb, "opacity", fixedstr(0.03 + 0.13 * en.energy * pulse, 3));
    }
    if (S->sw) {
      double sweepDeg = fmax(0, fmin(DIAL_SWEEP, deg - DIAL_START));
      if (rpm > 0 && sweepDeg > 0.5) {
        double x1, y1, x2, y2;
        polarToXY(100, 100, 78.5, DIAL_START, &x1, &y1);
        polarToXY(100, 100, 78.5, DIAL_START + sweepDeg, &x2, &y2);
        char d[200];
        snprintf(d, sizeof d, "M 100 100 L %s %s A 78.5 78.5 0 %s 1 %s %s Z", fx(x1, 2), fx(y1, 2), sweepDeg > 180 ? "1" : "0", fx(x2, 2), fx(y2, 2));
        setA(S, "swd", S->sw, "d", d);
        setA(S, "swfill", S->sw, "fill", ecol);
        setA(S, "swop", S->sw, "opacity", fixedstr(0.16 + 0.16 * en.energy * pulse, 3));
      } else {
        setA(S, "swop", S->sw, "opacity", "0");
      }
    }
    if (S->dv) {
      setA(S, "dvstroke", S->dv, "stroke", rgbaOf(en.zone == 0 && rpm < yellowOf(car) * 0.30 ? "#cfe2f5" : ecol, 0.45 + 0.35 * en.energy));
      setA(S, "dvgop", S->dvG, "opacity", fixedstr(fmin(1, 0.55 + 0.42 * en.energy * pulse), 3));
    }
    if (S->halo) {
      double red = car->redline;
      double near = fmax(0, fmin(1, (rpm - red * 0.93) / (red * 0.07)));
      const char *hOp;
      if (rpm >= red) {
        double breath = 0.5 + 0.5 * sin(rm_now() / 1600 * M_PI * 2);
        hOp = fixedstr(0.78 + 0.22 * breath, 3);
      } else if (near > 0) {
        hOp = fixedstr(0.30 * near, 3);
      } else {
        hOp = "0";
      }
      setA(S, "halo", S->halo, "opacity", hOp);
    }
    setA(S, "cg", S->cg, "fill", over ? "#ff4d6d" : warn ? CP_AMBER : CP_WHITE);
    updateMinorTicks(S, rpm, car);
  }
}
