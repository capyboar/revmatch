
/* ---------------- engine audio (logic in C; Web Audio nodes via glue) ---------------- */
enum { P_GAIN = 0, P_FREQ = 1, P_Q = 2, P_DETUNE = 3 };
enum { OP_SET = 0, OP_SETAT = 1, OP_LIN = 2, OP_EXP = 3, OP_TARGET = 4, OP_CANCEL = 5 };
enum { N_GAIN = 1, N_FILTER = 2, N_OSC = 3, N_SHAPER = 4, N_SRC = 5 };
enum { AS_NONE = 0, AS_RUNNING = 1, AS_SUSPENDED = 2, AS_INTERRUPTED = 3, AS_CLOSED = 4 };

typedef struct { int o, g; double mult, base; const char *type; } Osc;
typedef struct {
  int ctx, master, lp, bp, shaper, fxBus;
  Osc oscs[6]; int noscs;
  int noiseGain, started;
  int intakeFilter, turboOsc, turboBp, turboGain;
} Graph;

static Graph G;
static Graph oldG, candG;
static int candCtx = 0;
static int muted = 1;
static double dipUntil = 0;
static double pendingIgnitionAt = 0;
static int igniteSoundCount = 0;
static double lastAudioRpm = 0;
static double peakIgniteRpm = 0;
static int audioStale = 0, gestureSeen = 0;
static int ctxBuildCount = 0, srFlip = 0;
static double builtAt = 0;
static int rebuilding = 0;
static double lastSwapSuccessAt = -1e9;
static int audioSessionTimer = 0;
static double returnCycleAt = -1e9;

static int audio_isMuted(void) { return muted; }

static void param_set(int cid, int n, int p, double v) { rm_audio_param(cid, n, p, OP_SET, v, 0, 0); }
static void param_setat(int cid, int n, int p, double v, double t) { rm_audio_param(cid, n, p, OP_SETAT, v, t, 0); }
static void param_lin(int cid, int n, int p, double v, double t) { rm_audio_param(cid, n, p, OP_LIN, v, t, 0); }
static void param_exp(int cid, int n, int p, double v, double t) { rm_audio_param(cid, n, p, OP_EXP, v, t, 0); }
static void param_target(int cid, int n, int p, double v, double t, double tc) { rm_audio_param(cid, n, p, OP_TARGET, v, t, tc); }
static void param_cancel(int cid, int n, int p, double t) { rm_audio_param(cid, n, p, OP_CANCEL, 0, t, 0); }
static double param_val(int cid, int n, int p) { return rm_audio_param(cid, n, p, 9, 0, 0, 0); }

static void markStale(void) { if (G.ctx) audioStale = 1; }

static void playSilentNudge(void) { rm_silent_nudge(); }
static void cycleAudioSessionAsync(void) {
  if (!rm_has_audio_session()) return;
  if (audioSessionTimer) { rm_clear_timeout(audioSessionTimer); audioSessionTimer = 0; }
  rm_audio_session("ambient");
  audioSessionTimer = rm_timeout(TM_AUDIO_SESSION, 40);
}
static void reclaimIosAudioRoute(void) { cycleAudioSessionAsync(); playSilentNudge(); }

static void closeCtx(int c) {
  if (!c) return;
  rm_audio_drop_handler(c);
  rm_audio_close(c);
}

static int noise(int cid) { return rm_audio_noise_buf(cid); }

static void buildGraphInto(Graph *g) {
  if (!rm_audio_supported()) return;
  int ctx = 0;
  if (ctxBuildCount > 0) {
    srFlip = !srFlip;
    ctx = rm_audio_new_ctx(srFlip ? 44100 : 48000);
  }
  if (!ctx) ctx = rm_audio_new_ctx(0);
  ctxBuildCount++;
  g->ctx = ctx;
  g->master = rm_audio_node(ctx, N_GAIN); param_set(ctx, g->master, P_GAIN, 0);
  g->lp = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, g->lp, "lowpass"); param_set(ctx, g->lp, P_FREQ, 260); param_set(ctx, g->lp, P_Q, 2.2);
  g->bp = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, g->bp, "peaking"); param_set(ctx, g->bp, P_FREQ, 150); param_set(ctx, g->bp, P_Q, 1.1); param_set(ctx, g->bp, P_GAIN, 5);
  g->shaper = rm_audio_node(ctx, N_SHAPER); rm_audio_shaper(ctx, g->shaper);
  rm_audio_connect(ctx, g->lp, g->bp); rm_audio_connect(ctx, g->bp, g->shaper); rm_audio_connect(ctx, g->shaper, g->master); rm_audio_connect(ctx, g->master, rm_audio_dest(ctx));
  g->fxBus = rm_audio_node(ctx, N_GAIN); param_set(ctx, g->fxBus, P_GAIN, 1); rm_audio_connect(ctx, g->fxBus, g->master);
  static const char *types[6] = {"sine", "triangle", "sawtooth", "sawtooth", "sawtooth", "square"};
  static const double mults[6] = {1.0, 0.5, 1.0, 1.0, 2.0, 1.5};
  static const double bases[6] = {0.42, 0.16, 0.26, 0.22, 0.12, 0.07};
  static const double dets[6] = {0, 0, -7, 8, 5, -4};
  g->noscs = 0;
  for (int i = 0; i < 6; i++) {
    int o = rm_audio_node(ctx, N_OSC); rm_audio_set_type_osc(ctx, o, types[i]);
    param_set(ctx, o, P_FREQ, 28 * mults[i]); param_set(ctx, o, P_DETUNE, dets[i]);
    int gg = rm_audio_node(ctx, N_GAIN); param_set(ctx, gg, P_GAIN, bases[i]);
    rm_audio_connect(ctx, o, gg); rm_audio_connect(ctx, gg, g->lp); rm_audio_start(ctx, o, -1, 0, 0);
    g->oscs[g->noscs].o = o; g->oscs[g->noscs].g = gg; g->oscs[g->noscs].mult = mults[i]; g->oscs[g->noscs].base = bases[i]; g->oscs[g->noscs].type = types[i];
    g->noscs++;
  }
  int n = noise(ctx); rm_audio_set_loop(ctx, n);
  int nf = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, nf, "bandpass"); param_set(ctx, nf, P_FREQ, 900); param_set(ctx, nf, P_Q, 0.8);
  g->noiseGain = rm_audio_node(ctx, N_GAIN); param_set(ctx, g->noiseGain, P_GAIN, 0.0);
  rm_audio_connect(ctx, n, nf); rm_audio_connect(ctx, nf, g->noiseGain); rm_audio_connect(ctx, g->noiseGain, g->shaper); rm_audio_start(ctx, n, -1, 0, 0);
  g->intakeFilter = nf;
  g->turboOsc = rm_audio_node(ctx, N_OSC); rm_audio_set_type_osc(ctx, g->turboOsc, "triangle"); param_set(ctx, g->turboOsc, P_FREQ, 1800);
  g->turboBp = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, g->turboBp, "bandpass"); param_set(ctx, g->turboBp, P_FREQ, 1800); param_set(ctx, g->turboBp, P_Q, 9);
  g->turboGain = rm_audio_node(ctx, N_GAIN); param_set(ctx, g->turboGain, P_GAIN, 0);
  rm_audio_connect(ctx, g->turboOsc, g->turboBp); rm_audio_connect(ctx, g->turboBp, g->turboGain); rm_audio_connect(ctx, g->turboGain, g->master); rm_audio_start(ctx, g->turboOsc, -1, 0, 0);
  g->started = 1;
}

static void playSilentUnlock(void) { if (G.ctx) rm_audio_silent_unlock(G.ctx); }

static void audio_unlock(void) {
  if (mode != M_SIM) return;
  if (rm_has_audio_session()) rm_audio_session("playback");
  if (!G.ctx) { memset(&G, 0, sizeof G); buildGraphInto(&G); }
  if (G.ctx) { int st = rm_audio_state(G.ctx); if (st != AS_RUNNING && st != AS_CLOSED) rm_audio_resume(G.ctx, 0); }
}
static void teardownGraph(void) {
  int old = G.ctx;
  memset(&G, 0, sizeof G);
  if (old) { rm_audio_drop_handler(old); rm_audio_close(old); }
}
static void resumeCtx(int c, int clearStaleWhenRunning) {
  if (!c) return;
  int st = rm_audio_state(c);
  if (st == AS_RUNNING || st == AS_CLOSED) return;
  rm_audio_resume(c, clearStaleWhenRunning ? 1 : 2);
}
static void audio_resumeOnly(void) {
  if (muted || mode != M_SIM) return;
  if (G.ctx) { int st = rm_audio_state(G.ctx); if (st != AS_RUNNING && st != AS_CLOSED) resumeCtx(G.ctx, 0); }
}

static int fxOk(void) { return G.ctx && G.started && !muted && mode == M_SIM; }

static void noiseBurst(double at, double dur, const char *type, double f0, double f1, double q, double level, int dest) {
  int ctx = G.ctx;
  int src = noise(ctx);
  int flt = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, flt, type); param_setat(ctx, flt, P_FREQ, f0, at); param_set(ctx, flt, P_Q, q ? q : 1);
  if (f1) param_exp(ctx, flt, P_FREQ, f1, at + dur);
  int g = rm_audio_node(ctx, N_GAIN);
  param_setat(ctx, g, P_GAIN, 0.0001, at);
  param_exp(ctx, g, P_GAIN, level, at + fmin(0.006, dur * 0.15));
  param_exp(ctx, g, P_GAIN, 0.0001, at + dur);
  rm_audio_connect(ctx, src, flt); rm_audio_connect(ctx, flt, g); rm_audio_connect(ctx, g, dest ? dest : G.fxBus);
  rm_audio_start(ctx, src, at, rm_random() * 1.5, 1); rm_audio_stop(ctx, src, at + dur + 0.01);
}
static void toneHit(double at, const char *type, double f0, double f1, double dur, double level) {
  int ctx = G.ctx;
  int o = rm_audio_node(ctx, N_OSC); rm_audio_set_type_osc(ctx, o, type); param_setat(ctx, o, P_FREQ, f0, at);
  if (f1) param_exp(ctx, o, P_FREQ, f1, at + dur);
  int g = rm_audio_node(ctx, N_GAIN);
  param_setat(ctx, g, P_GAIN, 0.0001, at);
  param_exp(ctx, g, P_GAIN, level, at + 0.002);
  param_exp(ctx, g, P_GAIN, 0.0001, at + dur);
  rm_audio_connect(ctx, o, g); rm_audio_connect(ctx, g, G.fxBus);
  rm_audio_start(ctx, o, at, 0, 0); rm_audio_stop(ctx, o, at + dur + 0.01);
}
static void metalClick(double at, double freq, double level) {
  noiseBurst(at, 0.022, "bandpass", freq, 0, 3.4, level, 0);
  toneHit(at, "triangle", freq * 0.55, freq * 0.35, 0.02, level * 0.4);
}
static void gearMesh(double at, double level) {
  toneHit(at, "sine", 190, 120, 0.07, 0.9 * level);
  noiseBurst(at, 0.035, "lowpass", 420, 0, 1, 0.35 * level, 0);
  metalClick(at + 0.04, 2000, 0.55 * level);
}
static void blowOff(double at) {
  int ctx = G.ctx;
  int src = noise(ctx);
  int hp = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, hp, "highpass"); param_setat(ctx, hp, P_FREQ, 2600, at);
  param_exp(ctx, hp, P_FREQ, 5200, at + 0.14);
  int bpw = rm_audio_node(ctx, N_FILTER); rm_audio_set_type_filter(ctx, bpw, "bandpass"); param_setat(ctx, bpw, P_FREQ, 3800, at);
  param_exp(ctx, bpw, P_FREQ, 6500, at + 0.14); param_set(ctx, bpw, P_Q, 0.9);
  int g = rm_audio_node(ctx, N_GAIN);
  param_setat(ctx, g, P_GAIN, 0.0001, at);
  param_exp(ctx, g, P_GAIN, 0.32, at + 0.012);
  for (int k = 1; k <= 5; k++) param_lin(ctx, g, P_GAIN, 0.32 * (k % 2 ? 0.45 : 0.9) * (1 - k / 7.0), at + 0.012 + k * 0.02);
  param_exp(ctx, g, P_GAIN, 0.0001, at + 0.145);
  rm_audio_connect(ctx, src, hp); rm_audio_connect(ctx, hp, bpw); rm_audio_connect(ctx, bpw, g); rm_audio_connect(ctx, g, G.fxBus);
  rm_audio_start(ctx, src, at, rm_random(), 1); rm_audio_stop(ctx, src, at + 0.16);
}
static void audio_shiftDip(void) {
  dipUntil = rm_now() + SHIFT_PAUSE_MS;
  if (!fxOk()) return;
  double t0 = rm_audio_time(G.ctx) + 0.005; gearMesh(t0, 1); blowOff(t0 + 0.03);
}
static void audio_shiftClack(void) {
  if (!fxOk()) return;
  double t0 = rm_audio_time(G.ctx) + 0.005; metalClick(t0, 2600, 0.7); gearMesh(t0 + 0.04, 1.0); metalClick(t0 + 0.1, 1700, 0.35);
}
static void audio_blip(void) {
  if (!fxOk()) return;
  double t0 = rm_audio_time(G.ctx) + 0.005;
  noiseBurst(t0, 0.16, "bandpass", 520, 260, 1.6, 0.5, 0);
  toneHit(t0, "sawtooth", 120, 70, 0.15, 0.22);
}
static void audio_burble(void) {
  if (!fxOk()) return;
  double t0 = rm_audio_time(G.ctx) + 0.01;
  int n = 3 + (int)floor(rm_random() * 4);
  double at = t0;
  for (int k = 0; k < n; k++) {
    at += 0.035 + rm_random() * 0.07;
    double lvl = 0.22 + rm_random() * 0.22;
    noiseBurst(at, 0.018 + rm_random() * 0.014, "bandpass", 900 + rm_random() * 1400, 0, 1.4, lvl, 0);
    toneHit(at, "sine", 160 + rm_random() * 60, 80, 0.03, lvl * 0.5);
  }
}
static void triggerIgnitionSound(void) {
  if (!fxOk()) return;
  igniteSoundCount++;
  int ctx = G.ctx;
  double t0 = rm_audio_time(ctx) + 0.004;
  double crankF = 210.0 / 30;
  for (int i = 0; i < G.noscs; i++) {
    param_cancel(ctx, G.oscs[i].o, P_FREQ, t0);
    param_setat(ctx, G.oscs[i].o, P_FREQ, crankF * G.oscs[i].mult, t0);
  }
  param_cancel(ctx, G.master, P_GAIN, t0);
  param_setat(ctx, G.master, P_GAIN, 0.0001, t0);
  param_lin(ctx, G.master, P_GAIN, 0.16, t0 + 0.025);
  param_cancel(ctx, G.lp, P_FREQ, t0);
  param_setat(ctx, G.lp, P_FREQ, 220, t0);
  param_lin(ctx, G.lp, P_FREQ, 680, t0 + 0.19);
  double chugs[3] = {0.0, 0.058, 0.116};
  for (int k = 0; k < 3; k++) {
    double at = t0 + chugs[k];
    int o = rm_audio_node(ctx, N_OSC);
    rm_audio_set_type_osc(ctx, o, k == 2 ? "sawtooth" : "triangle");
    param_setat(ctx, o, P_FREQ, 34 + k * 6, at);
    param_exp(ctx, o, P_FREQ, 22 + k * 4, at + 0.048);
    int g = rm_audio_node(ctx, N_GAIN);
    param_setat(ctx, g, P_GAIN, 0.0001, at);
    param_exp(ctx, g, P_GAIN, 0.42 + k * 0.08, at + 0.008);
    param_exp(ctx, g, P_GAIN, 0.0001, at + 0.050);
    rm_audio_connect(ctx, o, g); rm_audio_connect(ctx, g, G.lp);
    rm_audio_start(ctx, o, at, 0, 0); rm_audio_stop(ctx, o, at + 0.056);
    noiseBurst(at, 0.040, "lowpass", 240 + k * 40, 140, 1.0, 0.16, G.shaper);
  }
  int wh = rm_audio_node(ctx, N_OSC);
  rm_audio_set_type_osc(ctx, wh, "triangle");
  param_setat(ctx, wh, P_FREQ, 410, t0);
  param_exp(ctx, wh, P_FREQ, 560, t0 + 0.16);
  int wf = rm_audio_node(ctx, N_FILTER);
  rm_audio_set_type_filter(ctx, wf, "bandpass"); param_setat(ctx, wf, P_FREQ, 480, t0); param_set(ctx, wf, P_Q, 3.8);
  int wg = rm_audio_node(ctx, N_GAIN);
  param_setat(ctx, wg, P_GAIN, 0.0001, t0);
  param_exp(ctx, wg, P_GAIN, 0.045, t0 + 0.018);
  param_exp(ctx, wg, P_GAIN, 0.0001, t0 + 0.165);
  rm_audio_connect(ctx, wh, wf); rm_audio_connect(ctx, wf, wg); rm_audio_connect(ctx, wg, G.fxBus);
  rm_audio_start(ctx, wh, t0, 0, 0); rm_audio_stop(ctx, wh, t0 + 0.175);
  noiseBurst(t0 + 0.118, 0.145, "bandpass", 520, 260, 1.4, 0.28, G.shaper);
}
static void igniteSound(void) {
  if (muted || mode != M_SIM) return;
  peakIgniteRpm = 0;
  if (G.ctx && G.started && rm_audio_state(G.ctx) == AS_RUNNING) {
    pendingIgnitionAt = 0;
    triggerIgnitionSound();
  } else {
    pendingIgnitionAt = rm_now();
  }
}
static double audioTarget(void) { return muted || mode != M_SIM ? 0 : 1; }
static void rampMaster(double v, double tc) {
  if (!G.ctx) return;
  double now = rm_audio_time(G.ctx);
  param_cancel(G.ctx, G.master, P_GAIN, now);
  param_setat(G.ctx, G.master, P_GAIN, param_val(G.ctx, G.master, P_GAIN), now);
  param_lin(G.ctx, G.master, P_GAIN, v, now + fmax(0.06, (tc ? tc : 0.04) * 3));
}
static void audio_silence(void) { rampMaster(0, 0.05); }
static void setMuted(int m, int skipRamp) {
  muted = m;
  rm_ls_set("revmatch_engine_muted", m ? "1" : "0");
  rm_class(muteBtn, "muted", m ? 2 : 3);
  if (G.ctx && !skipRamp) {
    double now = rm_audio_time(G.ctx);
    param_cancel(G.ctx, G.master, P_GAIN, now);
    param_setat(G.ctx, G.master, P_GAIN, param_val(G.ctx, G.master, P_GAIN), now);
    param_lin(G.ctx, G.master, P_GAIN, m ? 0 : 0.08, now + 0.12);
  }
}
static void audio_update(double rpm, double thr, int shifting, int blip, int burble, double brk, int igniting) {
  (void)brk;
  lastAudioRpm = rpm;
  if (igniting && rpm > peakIgniteRpm) peakIgniteRpm = rpm;
  if (!G.ctx || !G.started) return;
  int ctx = G.ctx;
  double t = rm_audio_time(ctx);
  double effRpm = igniting ? fmax(200, rpm) : rpm;
  double f = effRpm / 30;
  if (shifting) f *= 0.82;
  if (blip) f *= 1.18;
  for (int i = 0; i < G.noscs; i++) param_target(ctx, G.oscs[i].o, P_FREQ, f * G.oscs[i].mult, t, 0.025);
  double rl = (haveCar && currentCar.redline) ? currentCar.redline : 7400;
  double rpmRatio = fmax(0, fmin(1.05, rpm / rl));
  double open = pow(thr, 1.15) * (0.35 + 0.65 * rpmRatio);
  double cutoff = 260 + open * 2340 + (blip ? 500 : 0);
  param_target(ctx, G.lp, P_FREQ, cutoff, t, 0.05);
  for (int i = 0; i < G.noscs; i++) {
    Osc *x = &G.oscs[i];
    double g;
    if (!strcmp(x->type, "sine")) g = x->base * (0.85 + 0.3 * thr);
    else if (x->mult < 1) g = x->base * (0.75 + 0.45 * thr);
    else if (x->mult >= 2 || x->mult == 1.5) g = x->base * (0.3 + 1.3 * thr);
    else g = x->base * (0.55 + 0.75 * thr);
    param_target(ctx, x->g, P_GAIN, g, t, 0.05);
  }
  double load = 0.05 + pow(thr, 1.2) * 0.30 + rpmRatio * (0.02 + 0.06 * thr);
  if (shifting) load *= 0.25;
  if (blip) load = fmax(load, 0.26);
  if (burble) load = fmax(load, 0.12 + 0.06 * sin(t * 70));
  param_target(ctx, G.master, P_GAIN, load * audioTarget(), t, shifting ? 0.03 : 0.06);
  if (G.intakeFilter) param_target(ctx, G.intakeFilter, P_FREQ, 650 + thr * 1500 + rpmRatio * 450, t, 0.06);
  param_target(ctx, G.noiseGain, P_GAIN, (burble ? 0.10 + 0.05 * thr : 0.006 + pow(thr, 1.5) * 0.10) * audioTarget(), t, 0.05);
  double boost = pow(thr, 1.3) * fmax(0, fmin(1, (rpmRatio - 0.18) / 0.82));
  if (shifting) boost *= 0.35;
  double tf = 1800 + boost * 3400;
  param_target(ctx, G.turboOsc, P_FREQ, tf, t, 0.08);
  param_target(ctx, G.turboBp, P_FREQ, tf, t, 0.08);
  param_target(ctx, G.turboGain, P_GAIN, 0.05 * pow(boost, 1.2), t, 0.09);
}

/* rebuild */
static int rebuildSettled = 0;
static int rebuildPolls = 0;
static void rebuildSettle(void) {
  if (rebuildSettled) return;
  rebuildSettled = 1;
  rebuilding = 0;
  if (rm_audio_state(candCtx) == AS_RUNNING && candG.started) {
    if (G.ctx != oldG.ctx) { closeCtx(candCtx); return; }
    G = candG;
    builtAt = rm_now();
    lastSwapSuccessAt = builtAt;
    audioStale = 0;
    int doIgnite = !muted && mode == M_SIM && pendingIgnitionAt && (rm_now() - pendingIgnitionAt < 800);
    double now = rm_audio_time(G.ctx);
    param_cancel(G.ctx, G.master, P_GAIN, now);
    param_setat(G.ctx, G.master, P_GAIN, 0, now);
    if (!doIgnite) param_lin(G.ctx, G.master, P_GAIN, muted || mode != M_SIM ? 0 : 0.08, now + 0.12);
    playSilentUnlock();
    if (doIgnite) { pendingIgnitionAt = 0; triggerIgnitionSound(); }
    if (oldG.ctx && oldG.ctx != candCtx) closeCtx(oldG.ctx);
  } else {
    closeCtx(candCtx);
    audioStale = 1;
  }
}
static void rebuildAudioSafely(int force) {
  if (mode != M_SIM) return;
  if (!force && muted) return;
  if (rebuilding) return;
  if (!force && rm_now() - lastSwapSuccessAt < 400) return;
  rebuilding = 1;
  oldG = G;
  candCtx = 0;
  rebuildSettled = 0;
  reclaimIosAudioRoute();
  Graph tmp; memset(&tmp, 0, sizeof tmp);
  buildGraphInto(&tmp);
  candG = tmp;
  candCtx = tmp.ctx;
  G = oldG;
  if (!candCtx) { rebuilding = 0; audioStale = 1; return; }
  if (candG.master) param_set(candCtx, candG.master, P_GAIN, 0);
  { int st = rm_audio_state(candCtx); if (st != AS_RUNNING && st != AS_CLOSED) rm_audio_resume(candCtx, 0); }
  if (rm_audio_state(candCtx) == AS_RUNNING) { rebuildSettle(); return; }
  rm_audio_resume(candCtx, 3);
  rebuildPolls = 0;
  rm_timeout(TM_POLL_BASE, 50);
  rm_timeout(TM_SETTLE_BASE, 400);
}

static void gestureRevive(int target) {
  if (muted || mode != M_SIM) return;
  if (target && rm_closest(target, "#muteBtn")) return;
  if (!G.ctx || audioStale || rm_audio_state(G.ctx) != AS_RUNNING) rebuildAudioSafely(0);
}
static void ensureRunning(int fromGesture) {
  if (muted || mode != M_SIM) return;
  if (fromGesture) gestureSeen = 1;
  if (!fromGesture) {
    if (G.ctx) { int st = rm_audio_state(G.ctx); if (st != AS_RUNNING && st != AS_CLOSED) resumeCtx(G.ctx, 0); }
    if (G.ctx && rm_audio_state(G.ctx) != AS_RUNNING) audioStale = 1;
    return;
  }
  if (rm_has_audio_session()) rm_audio_session("playback");
  if (!G.ctx) {
    cycleAudioSessionAsync();
    memset(&G, 0, sizeof G);
    buildGraphInto(&G);
    builtAt = rm_now();
    playSilentUnlock();
  } else {
    int st = rm_audio_state(G.ctx);
    int needsRebuild = audioStale || st == AS_INTERRUPTED || st == AS_CLOSED;
    if (needsRebuild && rm_now() - builtAt > 600) {
      cycleAudioSessionAsync();
      teardownGraph();
      buildGraphInto(&G);
      builtAt = rm_now();
      playSilentUnlock();
    }
  }
  if (G.ctx && rm_audio_state(G.ctx) != AS_RUNNING) {
    resumeCtx(G.ctx, 1);
    rm_timeout(TM_AUDIO_RETRY, 350);
  } else if (G.ctx && rm_audio_state(G.ctx) == AS_RUNNING) {
    audioStale = 0;
    playSilentUnlock();
  }
}
static void onReturn(void) {
  if (!rm_vis_visible()) return;
  if (muted || mode != M_SIM) return;
  if (G.ctx) audioStale = 1;
  if (G.ctx) { int st = rm_audio_state(G.ctx); if (st != AS_RUNNING && st != AS_CLOSED) resumeCtx(G.ctx, 0); }
  if (G.ctx && rm_now() - returnCycleAt >= 200) {
    returnCycleAt = rm_now();
    cycleAudioSessionAsync();
  }
}
