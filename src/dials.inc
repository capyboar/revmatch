
/* ---- SVG dial builders, generated from the original JS builders (same markup) ---- */
typedef struct { char *p; size_t n, cap; } SB;
static void sb_need(SB *b, size_t k) { if (b->n + k + 1 > b->cap) { while (b->n + k + 1 > b->cap) b->cap = b->cap ? b->cap * 2 : 4096; b->p = realloc(b->p, b->cap); } }
static void sb_puts(SB *b, const char *s) { if (!s) return; size_t k = strlen(s); sb_need(b, k); memcpy(b->p + b->n, s, k); b->n += k; b->p[b->n] = 0; }
static void sb_num(SB *b, double x) { char t[64]; rm_fmt_num(x, t, sizeof t); sb_puts(b, t); }
static void sb_putc(SB *b, char c) { sb_need(b, 1); b->p[b->n++] = c; b->p[b->n] = 0; }
static char *sb_take(SB *b) { if (!b->p) { b->p = calloc(1, 1); } return b->p; }
static void sb_init(SB *b) { b->p = NULL; b->n = 0; b->cap = 0; }

static const char *f1(double n) { char *t = tmpstr(); rm_fmt_fixed(n, 1, t, 64); return t; }
static const char *fx(double n, int d) { char *t = tmpstr(); rm_fmt_fixed(n, d, t, 64); return t; }

static void polarToXY(double cx, double cy, double r, double deg, double *ox, double *oy) {
  double rad = (deg - 90) * M_PI / 180;
  *ox = cx + r * cos(rad);
  *oy = cy + r * sin(rad);
}
static const char *arcPath(double cx, double cy, double r, double startDeg, double endDeg) {
  double x1, y1, x2, y2;
  polarToXY(cx, cy, r, startDeg, &x1, &y1);
  polarToXY(cx, cy, r, endDeg, &x2, &y2);
  int large = fabs(endDeg - startDeg) > 180 ? 1 : 0;
  char *t = tmpstr();
  SB b; sb_init(&b);
  sb_puts(&b, "M "); sb_puts(&b, fx(x1, 2)); sb_putc(&b, ' '); sb_puts(&b, fx(y1, 2));
  sb_puts(&b, " A "); sb_num(&b, r); sb_putc(&b, ' '); sb_num(&b, r); sb_puts(&b, " 0 "); sb_num(&b, large); sb_puts(&b, " 1 ");
  sb_puts(&b, fx(x2, 2)); sb_putc(&b, ' '); sb_puts(&b, fx(y2, 2));
  snprintf(t, 256, "%s", b.p); free(b.p);
  return t;
}

typedef struct {
  double minorStep, majorLen, midLen, majorW, labelR, labelSize, labelDy, outer;
  const char *minorColor, *ink, *redColor, *warnColor, *majorColor, *redText, *labelColor, *labelFont;
  int majorGlow, quarter, labelWeight, labelEvery;
  int tagMinor;
} TickOpt;

static char *glowDefs(int i) { SB RET; sb_init(&RET);
  /* return */
  sb_puts(&RET, "<defs>");
  sb_puts(&RET, "<radialGradient id=\"faceA");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"42%\" r=\"62%\"><stop offset=\"0%\" stop-color=\"#151a27\"/><stop offset=\"70%\" stop-color=\"#0a0c13\"/><stop offset=\"100%\" stop-color=\"#05060a\"/></radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"faceD");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"38%\" r=\"65%\"><stop offset=\"0%\" stop-color=\"#0d1220\"/><stop offset=\"60%\" stop-color=\"#06080e\"/><stop offset=\"100%\" stop-color=\"#020305\"/></radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"glowR");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\"><stop offset=\"0%\" stop-color=\"rgba(255,0,60,0.42)\"/><stop offset=\"55%\" stop-color=\"rgba(255,0,60,0.16)\"/><stop offset=\"100%\" stop-color=\"rgba(255,0,60,0)\"/></radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"glowY");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\"><stop offset=\"0%\" stop-color=\"rgba(255,184,0,0.34)\"/><stop offset=\"55%\" stop-color=\"rgba(255,184,0,0.12)\"/><stop offset=\"100%\" stop-color=\"rgba(255,184,0,0)\"/></radialGradient>");
  sb_puts(&RET, "<linearGradient id=\"needle");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"1\" x2=\"0\" y2=\"0\"><stop offset=\"0%\" stop-color=\"#00c4d6\"/><stop offset=\"100%\" stop-color=\"#eef6ff\"/></linearGradient>");
  sb_puts(&RET, "<radialGradient id=\"cap");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"38%\" cy=\"34%\" r=\"70%\"><stop offset=\"0%\" stop-color=\"#d7deee\"/><stop offset=\"45%\" stop-color=\"#6d768c\"/><stop offset=\"100%\" stop-color=\"#1b1f2b\"/></radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"faceW");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"46%\" r=\"58%\"><stop offset=\"0%\" stop-color=\"#fafaf7\"/><stop offset=\"78%\" stop-color=\"#f6f6f2\"/><stop offset=\"94%\" stop-color=\"#eeeee8\"/><stop offset=\"100%\" stop-color=\"#e2e2db\"/></radialGradient>");
  sb_puts(&RET, "<linearGradient id=\"bezelW");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"0\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#2a2e36\"/><stop offset=\"50%\" stop-color=\"#1b1e24\"/><stop offset=\"100%\" stop-color=\"#121418\"/></linearGradient>");
  sb_puts(&RET, "<radialGradient id=\"capW");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"38%\" cy=\"34%\" r=\"70%\"><stop offset=\"0%\" stop-color=\"#3a3e47\"/><stop offset=\"55%\" stop-color=\"#1c1f25\"/><stop offset=\"100%\" stop-color=\"#0b0c0f\"/></radialGradient>");
  sb_puts(&RET, "<filter id=\"nshadow");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x=\"-40%\" y=\"-20%\" width=\"180%\" height=\"140%\"><feDropShadow dx=\"0.9\" dy=\"1.4\" stdDeviation=\"0.9\" flood-color=\"#000000\" flood-opacity=\"0.32\"/></filter>");
  sb_puts(&RET, "<filter id=\"blur");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x=\"-30%\" y=\"-30%\" width=\"160%\" height=\"160%\"><feGaussianBlur stdDeviation=\"2.2\"/></filter>");
  sb_puts(&RET, "<linearGradient id=\"pBez");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#7a8494\"/><stop offset=\"14%\" stop-color=\"#4a5260\"/><stop offset=\"38%\" stop-color=\"#2c313b\"/><stop offset=\"62%\" stop-color=\"#1a1e26\"/><stop offset=\"100%\" stop-color=\"#0e1116\"/></linearGradient>");
  sb_puts(&RET, "<linearGradient id=\"pBezIn");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#aab3c2\"/><stop offset=\"30%\" stop-color=\"#5c6473\"/><stop offset=\"60%\" stop-color=\"#2a2f38\"/><stop offset=\"100%\" stop-color=\"#565e6c\"/></linearGradient>");
  sb_puts(&RET, "<radialGradient id=\"pFace");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"46%\" cy=\"40%\" r=\"62%\"><stop offset=\"0%\" stop-color=\"#fbfaf7\"/><stop offset=\"55%\" stop-color=\"#f7f6f2\"/><stop offset=\"84%\" stop-color=\"#efeee9\"/><stop offset=\"100%\" stop-color=\"#e6e4de\"/></radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"pVig");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\"><stop offset=\"78%\" stop-color=\"rgba(20,22,28,0)\"/><stop offset=\"94%\" stop-color=\"rgba(20,22,28,0.10)\"/><stop offset=\"100%\" stop-color=\"rgba(10,12,16,0.34)\"/></radialGradient>");
  sb_puts(&RET, "<linearGradient id=\"pRing");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#e3e7ee\"/><stop offset=\"35%\" stop-color=\"#9aa2b0\"/><stop offset=\"70%\" stop-color=\"#4c5360\"/><stop offset=\"100%\" stop-color=\"#a7afbc\"/></linearGradient>");
  sb_puts(&RET, "<linearGradient id=\"pLcd");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#3a404a\"/><stop offset=\"50%\" stop-color=\"#8b929d\"/><stop offset=\"100%\" stop-color=\"#c9cdd3\"/></linearGradient>");
  sb_puts(&RET, "<linearGradient id=\"pDRing");
  sb_num(&RET, i);
  sb_puts(&RET, "\" x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"><stop offset=\"0%\" stop-color=\"#4a5363\"/><stop offset=\"22%\" stop-color=\"#262c37\"/><stop offset=\"55%\" stop-color=\"#161b24\"/><stop offset=\"85%\" stop-color=\"#1d222c\"/><stop offset=\"100%\" stop-color=\"#0c0f14\"/></linearGradient>");
  sb_puts(&RET, "<radialGradient id=\"pSweep");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\"><stop offset=\"30%\" stop-color=\"#ffffff\" stop-opacity=\"0\"/><stop offset=\"70%\" stop-color=\"#ffffff\" stop-opacity=\"0.55\"/><stop offset=\"100%\" stop-color=\"#ffffff\" stop-opacity=\"1\"/></radialGradient>");
  sb_puts(&RET, "<mask id=\"pSweepM");
  sb_num(&RET, i);
  sb_puts(&RET, "\" maskUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" width=\"200\" height=\"200\"><rect x=\"0\" y=\"0\" width=\"200\" height=\"200\" fill=\"url(#pSweep");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/></mask>");
  sb_puts(&RET, "<radialGradient id=\"pHaloG");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\"><stop offset=\"0%\" stop-color=\"rgba(168,0,32,0.92)\"/><stop offset=\"38%\" stop-color=\"rgba(140,0,28,0.62)\"/><stop offset=\"70%\" stop-color=\"rgba(112,0,24,0.24)\"/><stop offset=\"100%\" stop-color=\"rgba(96,0,20,0)\"/></radialGradient>");
  sb_puts(&RET, "</defs>");
return sb_take(&RET); }
static char *digitalGlowDefs(int i) { SB RET; sb_init(&RET);
  /* return */
  sb_puts(&RET, "<defs>");
  sb_puts(&RET, "<radialGradient id=\"dSegBloomG");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"100\" cy=\"100\" r=\"100\" gradientUnits=\"userSpaceOnUse\">");
  sb_puts(&RET, "<stop offset=\"56%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "<stop offset=\"69%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0.13\"/>");
  sb_puts(&RET, "<stop offset=\"77%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0.38\"/>");
  sb_puts(&RET, "<stop offset=\"84%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0.64\"/>");
  sb_puts(&RET, "<stop offset=\"90%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0.34\"/>");
  sb_puts(&RET, "<stop offset=\"96%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0.06\"/>");
  sb_puts(&RET, "<stop offset=\"100%\" class=\"gstop-s\" stop-color=\"#7ce8ff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "</radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"tipGC");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\">");
  sb_puts(&RET, "<stop offset=\"0%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.78\"/>");
  sb_puts(&RET, "<stop offset=\"28%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.48\"/>");
  sb_puts(&RET, "<stop offset=\"56%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.20\"/>");
  sb_puts(&RET, "<stop offset=\"80%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.06\"/>");
  sb_puts(&RET, "<stop offset=\"100%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "</radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"tipGW");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\">");
  sb_puts(&RET, "<stop offset=\"0%\" stop-color=\"#ffffff\" stop-opacity=\"0.92\"/>");
  sb_puts(&RET, "<stop offset=\"30%\" stop-color=\"#ffffff\" stop-opacity=\"0.52\"/>");
  sb_puts(&RET, "<stop offset=\"62%\" stop-color=\"#ffffff\" stop-opacity=\"0.16\"/>");
  sb_puts(&RET, "<stop offset=\"100%\" stop-color=\"#ffffff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "</radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"cometG");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\">");
  sb_puts(&RET, "<stop offset=\"0%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.48\"/>");
  sb_puts(&RET, "<stop offset=\"45%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.20\"/>");
  sb_puts(&RET, "<stop offset=\"78%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0.05\"/>");
  sb_puts(&RET, "<stop offset=\"100%\" class=\"gstop-t\" stop-color=\"#7ce8ff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "</radialGradient>");
  sb_puts(&RET, "<radialGradient id=\"pDivG");
  sb_num(&RET, i);
  sb_puts(&RET, "\" cx=\"50%\" cy=\"50%\" r=\"50%\">");
  sb_puts(&RET, "<stop offset=\"0%\" class=\"gstop-d\" stop-color=\"#7ce8ff\" stop-opacity=\"0.48\"/>");
  sb_puts(&RET, "<stop offset=\"48%\" class=\"gstop-d\" stop-color=\"#7ce8ff\" stop-opacity=\"0.16\"/>");
  sb_puts(&RET, "<stop offset=\"100%\" class=\"gstop-d\" stop-color=\"#7ce8ff\" stop-opacity=\"0\"/>");
  sb_puts(&RET, "</radialGradient>");
  sb_puts(&RET, "</defs>");
return sb_take(&RET); }

static char *tickMarks(Car *car, double dialMax, const TickOpt *opt) {
  SB OUT; sb_init(&OUT);
  double minor = opt->minorStep > 0 ? opt->minorStep : 250;
  int count = (int)js_round(dialMax / minor);
  for (int k = 0; k <= count; k++) {
    double val = k * minor;
    double deg = degFor(val, dialMax);
    int isMajor = fabs(val / 1000 - js_round(val / 1000)) < 1e-6;
    int isMid = !isMajor && fabs(val / 500 - js_round(val / 500)) < 1e-6;
    if (!isMajor && !isMid && !opt->quarter) continue;
    int inRed = val >= car->redline - 1e-6;
    int inWarn = !inRed && val >= yellowOf(car) - 1e-6;
    double len = isMajor ? opt->majorLen : isMid ? opt->midLen : opt->midLen * 0.6;
    double ix, iy, ox, oy;
    polarToXY(100, 100, opt->outer - len, deg, &ix, &iy);
    polarToXY(100, 100, opt->outer, deg, &ox, &oy);
    const char *col = opt->ink ? opt->ink : inRed ? (opt->redColor ? opt->redColor : CP_RED) : inWarn ? (opt->warnColor ? opt->warnColor : CP_AMBER) : isMajor ? (opt->majorColor ? opt->majorColor : CP_ICE) : opt->minorColor;
    double pIn[2] = { ix, iy }, pOut[2] = { ox, oy };

  sb_puts(&OUT, "<line x1=\"");
  sb_puts(&OUT, f1(pIn[0]));
  sb_puts(&OUT, "\" y1=\"");
  sb_puts(&OUT, f1(pIn[1]));
  sb_puts(&OUT, "\" x2=\"");
  sb_puts(&OUT, f1(pOut[0]));
  sb_puts(&OUT, "\" y2=\"");
  sb_puts(&OUT, f1(pOut[1]));
  sb_puts(&OUT, "\" stroke=\"");
  sb_puts(&OUT, col);
  sb_puts(&OUT, "\" stroke-width=\"");
  if (isMajor) {
  sb_num(&OUT, opt->majorW);
  } else {
  sb_num(&OUT, 1.1);
  }
  sb_puts(&OUT, "\"");
  if (opt->tagMinor && !isMajor && !inRed && !inWarn && !opt->ink) {
    sb_puts(&OUT, " class=\"d-minor\" data-v=\"");
    sb_puts(&OUT, f1(val));
    sb_puts(&OUT, "\"");
  }
  if ((!opt->ink && isMajor && !inRed && !inWarn && opt->majorGlow)) {
  sb_puts(&OUT, " style=\"filter:drop-shadow(0 0 1.5px rgba(0,240,255,0.7))\"");
  } else {
  }
  sb_puts(&OUT, "/>");
    if (isMajor) {
      if (opt->labelEvery && ((long)js_round(val / 1000)) % opt->labelEvery != 0) continue;
      double lx, ly; polarToXY(100, 100, opt->labelR, deg, &lx, &ly); double pLbl[2] = { lx, ly };
  sb_puts(&OUT, "<text x=\"");
  sb_puts(&OUT, f1(pLbl[0]));
  sb_puts(&OUT, "\" y=\"");
  sb_puts(&OUT, f1(pLbl[1] + (opt->labelDy != 0 ? opt->labelDy : 3.6)));
  sb_puts(&OUT, "\" text-anchor=\"middle\" fill=\"");
  if (opt->ink) {
  sb_puts(&OUT, opt->ink);
  } else {
  if (inRed) {
  sb_puts(&OUT, opt->redText ? opt->redText : "#ff4d6d");
  } else {
  if (inWarn) {
  sb_puts(&OUT, opt->warnColor ? opt->warnColor : CP_AMBER);
  } else {
  sb_puts(&OUT, opt->labelColor);
  }
  }
  }
  sb_puts(&OUT, "\" font-family=\"");
  sb_puts(&OUT, opt->labelFont ? opt->labelFont : FONT_NUM);
  sb_puts(&OUT, "\" font-size=\"");
  sb_num(&OUT, opt->labelSize);
  sb_puts(&OUT, "\" font-weight=\"");
  sb_num(&OUT, opt->labelWeight ? opt->labelWeight : 700);
  sb_puts(&OUT, "\"");
  if (opt->labelFont) {
  sb_puts(&OUT, " letter-spacing=\"0.2\"");
  } else {
  }
  sb_puts(&OUT, ">");
  sb_num(&OUT, js_round(val / 1000));
  sb_puts(&OUT, "</text>");
    }
  }
  return sb_take(&OUT);
}
static char *buildAnalogDial(int i, const Car *car) { SB RET; sb_init(&RET);
  double dialMax = getDialMax(car);
  double endDeg = DIAL_START + DIAL_SWEEP;
  double redStart = degFor(car->redline, dialMax);
  double warnStart = degFor(yellowOf(car), dialMax);
  sb_puts(&RET, "<svg class=\"dial-svg dial-analog\" viewBox=\"0 0 200 200\" aria-hidden=\"true\">");
  sb_puts(&RET, glowDefs(i));
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"98.4\" fill=\"url(#pBez");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke=\"#07080b\" stroke-width=\"0.8\"/>");
  sb_puts(&RET, "<path d=\"");
  sb_puts(&RET, arcPath(100, 100, 96.2, -160, 20));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"rgba(220,228,240,0.22)\" stroke-width=\"0.7\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"93.6\" fill=\"none\" stroke=\"url(#pBezIn");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke-width=\"1.6\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"92.4\" fill=\"none\" stroke=\"#050608\" stroke-width=\"1.2\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"92\" fill=\"url(#pFace");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"92\" fill=\"url(#pVig");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<path d=\"");
  sb_puts(&RET, arcPath(100, 100, 86.5, DIAL_START, endDeg));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"#d9d9d2\" stroke-width=\"3.2\" stroke-linecap=\"butt\"/>");
  sb_puts(&RET, "<path class=\"warn-arc\" d=\"");
  sb_puts(&RET, arcPath(100, 100, 86.5, warnStart, redStart));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"#e59a00\" stroke-width=\"3.6\"/>");
  sb_puts(&RET, "<path class=\"red-arc\" d=\"");
  sb_puts(&RET, arcPath(100, 100, 86.5, redStart, endDeg));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"#d91e2a\" stroke-width=\"3.6\"/>");
  {
    int maxK = (int)js_round(dialMax / 1000);
    int big = maxK < 11;
    int every = maxK > 12 ? 2 : 1;
    TickOpt o; memset(&o, 0, sizeof o);
    o.outer = 83.5; o.majorLen = 9.5; o.midLen = 5; o.minorColor = "#111318"; o.majorW = 2.3;
    o.labelR = big ? 61 : 62.5; o.labelSize = big ? 18.5 : every == 2 ? 16.5 : 15.5; o.labelDy = big ? 6.4 : every == 2 ? 5.7 : 5.4;
    o.labelColor = "#111318"; o.majorGlow = 0; o.quarter = 0; o.ink = "#111318"; o.labelFont = FONT_DIN; o.labelWeight = 700; o.labelEvery = every;
    char *tm = tickMarks(car, dialMax, &o); sb_puts(&RET, tm); free(tm);
  }
  sb_puts(&RET, "<text x=\"100\" y=\"125.5\" text-anchor=\"middle\" fill=\"#5b5f68\" font-family=\"");
  sb_puts(&RET, FONT_DIN);
  sb_puts(&RET, "\" font-size=\"5.8\" font-weight=\"700\" letter-spacing=\"1.3\">RPM×1000</text>");
  sb_puts(&RET, "<rect x=\"69.2\" y=\"134.2\" width=\"61.6\" height=\"22.6\" rx=\"3.4\" fill=\"url(#pLcd");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<path d=\"M 70.4 155.2 L 70.4 137.4 Q 70.4 135.4 72.4 135.4 L 129.2 135.4\" fill=\"none\" stroke=\"rgba(0,0,0,0.55)\" stroke-width=\"0.7\"/>");
  sb_puts(&RET, "<path d=\"M 70.2 156.4 L 128.4 156.4 Q 130.4 156.4 130.4 154.4 L 130.4 136\" fill=\"none\" stroke=\"rgba(255,255,255,0.75)\" stroke-width=\"0.6\"/>");
  sb_puts(&RET, "<rect class=\"lcd-window\" x=\"71.5\" y=\"136.6\" width=\"57\" height=\"17.8\" rx=\"2\" fill=\"#101418\" stroke=\"#050608\" stroke-width=\"0.6\"/>");
  sb_puts(&RET, "<path d=\"M 73.2 137.1 L 126.8 137.1\" stroke=\"#000000\" stroke-width=\"1\" stroke-linecap=\"round\" opacity=\"0.75\"/>");
  sb_puts(&RET, "<path d=\"M 73.5 154 L 126.5 154\" stroke=\"#3a414b\" stroke-width=\"0.5\" stroke-linecap=\"round\" opacity=\"0.7\"/>");
  sb_puts(&RET, "<text class=\"rpm-read lcd-read\" x=\"100\" y=\"150.3\" text-anchor=\"middle\" fill=\"#E4F1FA\" font-family=\"");
  sb_puts(&RET, FONT_DIN);
  sb_puts(&RET, "\" font-size=\"12.2\" font-weight=\"700\" letter-spacing=\"0.9\" style=\"font-variant-numeric:tabular-nums;filter:drop-shadow(0 0 1.4px rgba(228,241,250,0.45))\">0</text>");
  sb_puts(&RET, "<g class=\"needle-shadow-g\" transform=\"translate(1.5 1.5) rotate(");
  sb_num(&RET, DIAL_START);
  sb_puts(&RET, " 100 100)\">");
  sb_puts(&RET, "  <polygon points=\"100,19 101.7,100 100,114 98.3,100\" fill=\"rgba(10,10,14,0.34)\"/>");
  sb_puts(&RET, "</g>");
  sb_puts(&RET, "<g class=\"needle\" transform=\"rotate(");
  sb_num(&RET, DIAL_START);
  sb_puts(&RET, " 100 100)\">");
  sb_puts(&RET, "  <polygon class=\"needle-body\" points=\"100,19 101.7,100 100,114 98.3,100\" fill=\"#d91e2a\"/>");
  sb_puts(&RET, "  <polygon points=\"100,30 100,100 98.3,100\" fill=\"#b3121d\" opacity=\"0.55\"/>");
  sb_puts(&RET, "</g>");
  sb_puts(&RET, "<circle cx=\"100.6\" cy=\"100.8\" r=\"8.6\" fill=\"rgba(0,0,0,0.28)\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"8.4\" fill=\"url(#pRing");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"6.6\" fill=\"url(#capW");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke=\"#07080a\" stroke-width=\"0.4\"/>");
  sb_puts(&RET, "<path d=\"");
  sb_puts(&RET, arcPath(100, 100, 7.5, -150, -30));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"rgba(255,255,255,0.55)\" stroke-width=\"0.6\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"1.8\" fill=\"#b8bfca\"/>");
  sb_puts(&RET, "</svg>");
  return sb_take(&RET); }
#define DIGI_SEGS 60
static char *buildDigitalDial(int i, const Car *car) { SB RET; sb_init(&RET); SB SEGS; sb_init(&SEGS);
  double dialMax = getDialMax(car);
  double redFrac = car->redline / dialMax;
  double endDeg = DIAL_START + DIAL_SWEEP;
  double redStart = degFor(car->redline, dialMax);
  double warnStart = degFor(yellowOf(car), dialMax);
  double step = (double)DIAL_SWEEP / DIGI_SEGS;
  for (int s = 0; s < DIGI_SEGS; s++) {
    double a0 = DIAL_START + s * step + 0.9;
    double a1 = DIAL_START + (s + 1) * step - 0.9;
    double frac = (s + 0.5) / DIGI_SEGS;
    int inRed = frac >= redFrac;
    int inWarn = !inRed && frac >= yellowOf(car) / dialMax;
    const char *col = inRed ? CP_RED : inWarn ? CP_AMBER : "#dceeff";
    const char *dim = inRed ? "rgba(255,0,60,0.22)" : inWarn ? "rgba(255,184,0,0.24)" : "rgba(220,238,255,0.11)";
  sb_puts(&SEGS, "<path class=\"dseg\" data-s=\"");
  sb_num(&SEGS, s);
  sb_puts(&SEGS, "\" data-c=\"");
  sb_puts(&SEGS, col);
  sb_puts(&SEGS, "\" data-r=\"");
  if (inRed) {
  sb_num(&SEGS, 1);
  } else {
  if (inWarn) {
  sb_num(&SEGS, 2);
  } else {
  sb_num(&SEGS, 0);
  }
  }
  sb_puts(&SEGS, "\" d=\"");
  sb_puts(&SEGS, arcPath(100, 100, 84, a0, a1));
  sb_puts(&SEGS, "\" fill=\"none\" stroke=\"");
  sb_puts(&SEGS, dim);
  sb_puts(&SEGS, "\" stroke-width=\"9\"/>");
  }
  sb_puts(&RET, "<svg class=\"dial-svg\" viewBox=\"0 0 200 200\" aria-hidden=\"true\">");
  sb_puts(&RET, glowDefs(i));
  sb_puts(&RET, digitalGlowDefs(i));
  sb_puts(&RET, "<circle class=\"d-ambient\" cx=\"100\" cy=\"100\" r=\"92\" fill=\"#7ce8ff\" opacity=\"0\"/>");
  sb_puts(&RET, "<circle class=\"dial-glow-warn\" cx=\"100\" cy=\"100\" r=\"100\" fill=\"url(#glowY");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<circle class=\"dial-glow\" cx=\"100\" cy=\"100\" r=\"100\" fill=\"url(#glowR");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"98.6\" fill=\"url(#pDRing");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke=\"#05070a\" stroke-width=\"0.7\"/>");
  sb_puts(&RET, "<path d=\"");
  sb_puts(&RET, arcPath(100, 100, 97.4, -165, 15));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"rgba(200,212,230,0.30)\" stroke-width=\"0.6\" stroke-linecap=\"round\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"96.2\" fill=\"#030406\" stroke=\"#0c0f15\" stroke-width=\"0.8\"/>");
  sb_puts(&RET, "<circle cx=\"100\" cy=\"100\" r=\"95.5\" fill=\"url(#faceD");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke=\"#101319\" stroke-width=\"0.6\"/>");
  sb_puts(&RET, "<g class=\"d-rim-glow\" opacity=\"0\"><circle class=\"d-rim-g1\" cx=\"100\" cy=\"100\" r=\"74\" fill=\"none\" stroke=\"#7ce8ff\" stroke-width=\"4.8\" opacity=\"0.20\"/><circle class=\"d-rim-g2\" cx=\"100\" cy=\"100\" r=\"74\" fill=\"none\" stroke=\"#7ce8ff\" stroke-width=\"2.0\" opacity=\"0.42\"/></g>");
  sb_puts(&RET, "<circle class=\"d-rim\" cx=\"100\" cy=\"100\" r=\"74\" fill=\"none\" stroke=\"rgba(124,232,255,0.10)\" stroke-width=\"0.8\"/>");
  sb_puts(&RET, "<path class=\"p-sweep\" d=\"\" fill=\"#7ce8ff\" opacity=\"0\" mask=\"url(#pSweepM");
  sb_num(&RET, i);
  sb_puts(&RET, ")\"/>");
  sb_puts(&RET, "<path d=\"");
  sb_puts(&RET, arcPath(100, 100, 84, DIAL_START, endDeg));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"#0f131d\" stroke-width=\"10\"/>");
  sb_puts(&RET, "<path class=\"dseg-bloom-arc\" d=\"\" fill=\"url(#dSegBloomG");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0\"/>");
  sb_puts(&RET, "<g class=\"dseg-comet-g\" transform=\"rotate(");
  sb_num(&RET, DIAL_START);
  sb_puts(&RET, " 100 100)\"><ellipse class=\"dseg-comet-orb\" cx=\"86\" cy=\"22\" rx=\"26\" ry=\"20\" fill=\"url(#cometG");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0\"/></g>");
  sb_puts(&RET, SEGS.p);
  sb_puts(&RET, "<path class=\"warn-arc\" d=\"");
  sb_puts(&RET, arcPath(100, 100, 92.5, warnStart, redStart));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"");
  sb_puts(&RET, CP_AMBER);
  sb_puts(&RET, "\" stroke-width=\"2\"/>");
  sb_puts(&RET, "<path class=\"red-arc\" d=\"");
  sb_puts(&RET, arcPath(100, 100, 92.5, redStart, endDeg));
  sb_puts(&RET, "\" fill=\"none\" stroke=\"");
  sb_puts(&RET, CP_RED);
  sb_puts(&RET, "\" stroke-width=\"2\"/>");
  {
    TickOpt o; memset(&o, 0, sizeof o);
    o.outer = 76; o.majorLen = 6; o.midLen = 3.5; o.minorColor = "#56627c"; o.majorW = 1.6; o.labelR = 61;
    o.labelSize = (js_round(dialMax / 1000) > 12 ? 9.5 : 10.5) + 0.8; o.labelColor = "#dceeff"; o.majorColor = "#b9cbe0"; o.majorGlow = 0; o.quarter = 1; o.tagMinor = 1;
    o.labelFont = FONT_DIGI; o.labelWeight = 700; o.labelEvery = js_round(dialMax / 1000) > 12 ? 2 : 1;
    char *tm = tickMarks(car, dialMax, &o); sb_puts(&RET, tm); free(tm);
  }
  sb_puts(&RET, "<g class=\"tip\" transform=\"rotate(");
  sb_num(&RET, DIAL_START);
  sb_puts(&RET, " 100 100)\">");
  sb_puts(&RET, "  <ellipse class=\"tip-glow-c\" cx=\"100\" cy=\"16\" rx=\"16\" ry=\"23\" fill=\"url(#tipGC");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0.75\"/>");
  sb_puts(&RET, "  <ellipse class=\"tip-glow-w\" cx=\"100\" cy=\"16\" rx=\"5.8\" ry=\"13.8\" fill=\"url(#tipGW");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0.78\"/>");
  sb_puts(&RET, "  <line class=\"tip-line\" x1=\"100\" y1=\"24\" x2=\"100\" y2=\"8\" stroke=\"#ffffff\" stroke-width=\"2.4\" stroke-linecap=\"round\"/>");
  sb_puts(&RET, "</g>");
  sb_puts(&RET, "<circle class=\"p-halo\" cx=\"");
  if ((i == 0)) {
  sb_num(&RET, 98.1);
  } else {
  sb_num(&RET, 100);
  }
  sb_puts(&RET, "\" cy=\"91.6\" r=\"27\" fill=\"url(#pHaloG");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" stroke=\"none\" opacity=\"0\"/>");
  sb_puts(&RET, "<text class=\"center-gear\" x=\"");
  if ((i == 0)) {
  sb_num(&RET, 98.1);
  } else {
  sb_num(&RET, 100);
  }
  sb_puts(&RET, "\" y=\"106\" text-anchor=\"middle\" fill=\"");
  sb_puts(&RET, CP_WHITE);
  sb_puts(&RET, "\" font-family=\"");
  sb_puts(&RET, FONT_DIGI);
  sb_puts(&RET, "\" font-size=\"42\" font-weight=\"700\" style=\"font-variant-numeric:tabular-nums\">");
  sb_num(&RET, i + 1);
  sb_puts(&RET, "</text>");
  sb_puts(&RET, "<ellipse class=\"p-divider-glow\" cx=\"100\" cy=\"111.5\" rx=\"19\" ry=\"2.6\" fill=\"url(#pDivG");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0.7\"/>");
  sb_puts(&RET, "<line class=\"p-divider\" x1=\"84\" y1=\"111.5\" x2=\"116\" y2=\"111.5\" stroke=\"rgba(190,215,240,0.55)\" stroke-width=\"0.6\"/>");
  sb_puts(&RET, "<ellipse class=\"rpm-glow-amb\" cx=\"100\" cy=\"124.4\" rx=\"21\" ry=\"8.5\" fill=\"url(#pDivG");
  sb_num(&RET, i);
  sb_puts(&RET, ")\" opacity=\"0.38\"/>");
  sb_puts(&RET, "<text class=\"rpm-glow\" x=\"100\" y=\"128.6\" text-anchor=\"middle\" fill=\"none\" stroke=\"#8fa3c4\" stroke-width=\"1.4\" stroke-linejoin=\"round\" font-family=\"");
  sb_puts(&RET, FONT_DIGI);
  sb_puts(&RET, "\" font-size=\"12\" font-weight=\"700\" letter-spacing=\"0.6\" style=\"font-variant-numeric:tabular-nums\" opacity=\"0.14\">0</text>");
  sb_puts(&RET, "<text class=\"rpm-read\" x=\"100\" y=\"128.6\" text-anchor=\"middle\" fill=\"#8fa3c4\" font-family=\"");
  sb_puts(&RET, FONT_DIGI);
  sb_puts(&RET, "\" font-size=\"12\" font-weight=\"700\" letter-spacing=\"0.6\" style=\"font-variant-numeric:tabular-nums\">0</text>");
  sb_puts(&RET, "<text x=\"100\" y=\"139\" text-anchor=\"middle\" fill=\"#4d5a75\" font-family=\"");
  sb_puts(&RET, FONT_NUM);
  sb_puts(&RET, "\" font-size=\"6\" font-weight=\"600\" letter-spacing=\"1.4\">RPM</text>");
  sb_puts(&RET, "</svg>");
  free(SEGS.p);
  return sb_take(&RET); }
