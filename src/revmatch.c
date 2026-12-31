/* RevMatch HUD — C / WebAssembly port. All app logic lives here; glue.js only exposes browser APIs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <emscripten.h>

#define JS extern

JS double rm_now(void);
JS void rm_release(int h);
JS int rm_same(int a, int b);
JS int rm_by_id(const char *id);
JS int rm_qs(int root, const char *sel);
JS int rm_qsa(int root, const char *sel);
JS int rm_len(int list);
JS int rm_item(int list, int i);
JS int rm_closest(int h, const char *sel);
JS int rm_tag_is(int h, const char *tag);
JS void rm_set_text(int h, const char *s);
JS int rm_text_eq(int h, const char *s);
JS void rm_set_html(int h, const char *s);
JS void rm_set_attr(int h, const char *n, const char *v);
JS int rm_get_attr(int h, const char *n, char *buf, int len);
JS int rm_data(int h, const char *n, char *buf, int len);
JS int rm_class(int h, const char *c, int mode);
JS void rm_set_style(int h, const char *p, const char *v);
JS void rm_style_prop(int h, const char *p, const char *v);
JS void rm_set_hidden(int h, int v);
JS void rm_get_value(int h, char *buf, int n);
JS void rm_set_value(int h, const char *s);
JS int rm_sel_range(int h, int which);
JS void rm_computed(int h, const char *p, char *buf, int n);
JS double rm_rect(int h, int which);
JS double rm_inner(int which);
JS void rm_capture(int h, int pid, int release);
JS int rm_doc_hidden(void);
JS int rm_vis_visible(void);
JS int rm_matrix(int h, double *out);
JS double rm_track_matrix(int h, int vertical);
JS int rm_tri_matches(void);
JS int rm_mq(const char *q);
JS int rm_force_sim(void);
JS int rm_ls_get(const char *k, char *buf, int n);
JS void rm_ls_set(const char *k, const char *v);
JS void rm_ls_remove(const char *k);
JS void rm_fmt_fixed(double x, int d, char *buf, int n);
JS void rm_fmt_num(double x, char *buf, int n);
JS double rm_round(double x);
JS double rm_parse_num(const char *s);
JS int rm_raf(int id);
JS void rm_caf(int id);
JS int rm_timeout(int id, double ms);
JS void rm_clear_timeout(int id);
JS int rm_has_geo(void);
JS int rm_geo_watch(void);
JS void rm_geo_clear(int id);
JS int rm_wake_supported(void);
JS int rm_wake_active(void);
JS int rm_wake_pending(void);
JS void rm_wake_request(void);
JS void rm_wake_release(void);
JS void rm_video_set_src(const char *p);
JS void rm_video_ensure(void);
JS int rm_video_paused(void);
JS int rm_video_exists(void);
JS void rm_video_play(void);
JS void rm_video_pause(void);
JS void rm_observe_layout(int h);
JS int rm_audio_supported(void);
JS int rm_audio_new_ctx(int sr);
JS int rm_audio_state(int id);
JS double rm_audio_time(int id);
JS double rm_audio_rate(int id);
JS void rm_audio_resume(int id, int cb);
JS void rm_audio_close(int id);
JS void rm_audio_drop_handler(int id);
JS int rm_audio_node(int cid, int kind);
JS int rm_audio_dest(int cid);
JS void rm_audio_connect(int cid, int a, int b);
JS void rm_audio_start(int cid, int n, double when, double off, int hasOff);
JS void rm_audio_stop(int cid, int n, double when);
JS void rm_audio_set_type_osc(int cid, int n, const char *t);
JS void rm_audio_set_type_filter(int cid, int n, const char *t);
JS void rm_audio_set_loop(int cid, int n);
JS double rm_audio_param(int cid, int n, int p, int op, double v, double t, double v0);
JS void rm_audio_shaper(int cid, int n);
JS int rm_audio_noise_buf(int cid);
JS void rm_audio_silent_unlock(int cid);
JS double rm_random(void);
JS int rm_has_audio_session(void);
JS void rm_audio_session(const char *t);
JS void rm_silent_audio_init(const char *p);
JS void rm_silent_nudge(void);
JS void rm_bind_events(void);

static double js_round(double x) { return rm_round(x); }

/* temporary strings (ring) */
static char tmpbuf[16][256];
static int tmpidx = 0;
static char *tmpstr(void) { tmpidx = (tmpidx + 1) % 16; tmpbuf[tmpidx][0] = 0; return tmpbuf[tmpidx]; }
static const char *numstr(double x) { char *t = tmpstr(); rm_fmt_num(x, t, 64); return t; }
static const char *fixedstr(double x, int d) { char *t = tmpstr(); rm_fmt_fixed(x, d, t, 64); return t; }

/* ---------------- constants ---------------- */
static const char *ORDINALS[7] = {"1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH"};
#define MPS_TO_MPH 2.2369362920544
#define MPS_TO_KMH 3.6
#define FONT_NUM "Orbitron, Rajdhani, ui-monospace, monospace"
#define FONT_DIN "'D-DIN', 'DIN Alternate', 'Helvetica Neue', Arial, sans-serif"
#define FONT_DIGI "'D-DIN', 'DIN Alternate', 'Helvetica Neue', Arial, sans-serif"
#define CP_CYAN "#00f0ff"
#define CP_YELLOW "#fcee0a"
#define CP_RED "#ff003c"
#define CP_WHITE "#f0f4ff"
#define CP_ICE "#eef6ff"
#define CP_AMBER "#ffb800"
#define CAUTION_FRAC 0.85
#define DIAL_START (-135)
#define DIAL_SWEEP 270
#define IDLE_DEADBAND_MPS 0.25
#define DEFAULT_IDLE_RPM 800

enum { ST_ANALOG = 0, ST_DIGITAL = 1 };
enum { M_PENDING = 0, M_GPS = 1, M_SIM = 2 };
enum { MM_NONE = 0, MM_GPS = 1, MM_SIM = 2 };

typedef struct {
  char label[128];
  double gears[7];
  int ngears;
  double finalDrive;
  double redline;
  double yellowRpm;
  double maxRpm;
  double idleRpm;
  char tire[32];
} Car;

static Car currentCar;
static int haveCar = 0;
static int style = ST_ANALOG;
static int unit = 0; /* 0 mph, 1 kmh */
static int mode = M_PENDING;
static double speedMps = 0;
static int gpsWatchId = 0; /* 0 none */
static int hasLastFix = 0;
static double lastFixLat, lastFixLon, lastFixTs;
static int forceSim = 0;
static int manualWindowStartNull = 1;
static int manualWindowStart = 0;

/* DOM handles */
static int carNameEl, carMetaEl, speedValEl, unitBadgeEl;
static int trackEl, viewportEl;
static int throttlePedal, brakePedal, throttleForceEl, throttleFillEl, brakeFillEl, simGearTagEl, muteBtn;
static int modalBackdrop, setupFormEl, gearCountSel, setupGearInputs, cTireW, cTireA, cTireR, tirePreview, setupErr;

static void renderHUD(void);
static void selectCar(const Car *car);
static void startGpsLoop(void);
static void stopGpsLoop(void);
static void startSimLoop(void);
static void stopSimLoop(void);
static void resetPedals(void);
static void resetMotionState(void);
static void enterSim(void);
static void enterGpsLive(void);
static void initDriveMode(void);
static void syncModeSwitch(void);
static void ignite(void);
static double idleOf(const Car *car);
static double yellowOf(const Car *car);
static double getDialMax(const Car *car);
static double degFor(double val, double dialMax);

#include "dials.inc"
