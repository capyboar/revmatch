
/* ---------------- drag state (declared early) ---------------- */
//dup dragging
static int dragPointerId = 0;
static double dragOrigin = 0;
static double dragStartWin = 0;
static int dragMoved = 0;
static double dragLastPos = 0;
static double dragLastT = 0;
static double dragVel = 0;
//dup
//

static void lugAnimFrame(double t) {
  (void)t;
  lugRaf = 0;
  renderHUD();
  if (anyLugReboundActive() && lugRaf == 0) { lugRaf = 1; rm_raf(1); }
}
static void scheduleLugAnim(void) {
  if (lugRaf == 0) { lugRaf = 1; rm_raf(1); }
}

static void applyStyle(int nextStyle) {
  style = nextStyle;
  rm_ls_set("revmatch_style", style == ST_DIGITAL ? "digital" : "analog");
  int list = rm_qsa(0, ".style-btn");
  int n = rm_len(list);
  for (int i = 0; i < n; i++) {
    int b = rm_item(list, i);
    char d[16]; rm_data(b, "style", d, sizeof d);
    int isDig = !strcmp(d, "digital");
    rm_class(b, "active", (isDig == (style == ST_DIGITAL)) ? 2 : 3);
    rm_release(b);
  }
  rm_release(list);
  renderHUD();
}

static int verticalMode(void) {
  return !isPhonePortrait() && rm_mq("(orientation: portrait) and (max-width: 640px)");
}
static double slotSize(void) {
  if (isPhonePortrait()) return triSlotSize();
  double w = rm_rect(viewportEl, 0), h = rm_rect(viewportEl, 1);
  return (verticalMode() ? h : w) / 3;
}
static double triVisualStart(void) {
  if (!nSlots || !triGeomValid) return triCur;
  TriGeom *g = &triGeom;
  int found = 0; double bestU = 0, bestStart = 0;
  for (int i = 0; i < nSlots; i++) {
    double m[2];
    if (!rm_matrix(slots[i].slot, m)) continue;
    double slotH = g->D + g->lbl;
    double cx = m[0] + g->D / 2;
    double cy = m[1] + slotH / 2;
    double x = cx - g->W / 2;
    double top = cy - slotH / 2;
    double u;
    int onBottom = fabs(top - g->yBottom) < 0.75;
    if (!onBottom && top < g->yBottom - 0.5 && top > g->yTop + 0.5) {
      double tt = (top - g->yBottom) / (g->yTop - g->yBottom);
      u = x <= 0 ? -1 + tt : 1 - tt;
    } else if (x <= -g->dx + 0.5) {
      u = -1 + (x + g->dx) / g->exitSpan;
    } else if (x >= g->dx - 0.5) {
      u = 1 + (x - g->dx) / g->exitSpan;
    } else {
      u = x / g->dx;
    }
    double start = i - u - 1;
    if (!found || fabs(u) < fabs(bestU)) { found = 1; bestU = u; bestStart = start; }
  }
  return found ? bestStart : triCur;
}
static double visualStart(void) {
  double px = rm_track_matrix(trackEl, verticalMode());
  double ss = slotSize(); if (!ss) ss = 1;
  return -px / ss;
}

