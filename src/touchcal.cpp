#include "touchcal.h"
#include "touchcal_fit.h"
#include "config.h"
#include "ui.h"
#include "flash.h"
#include <Preferences.h>

// ---------------- ค่าที่ใช้อยู่ ----------------
static TcCal    g_cal;
static bool     g_valid = false;

constexpr uint32_t TC_MAGIC   = 0x31414354;      // "TCA1"
constexpr int      NPT        = 5;
constexpr int      INSET      = 28;              // เป้าห่างขอบจอกี่พิกเซล
constexpr float    MAX_ERR_PX = 14.0f;           // คลาดเคลื่อนสูงสุดที่ยอมรับ (พิกเซล)
constexpr uint32_t IDLE_MS    = 25000;           // ไม่แตะนานเท่านี้ = ยกเลิก
constexpr int      HOLD_N     = 14;              // ต้องได้ตัวอย่างนิ่ง ๆ อย่างน้อยกี่ครั้ง
constexpr uint32_t HOLD_MS    = 350;             // และกดค้างอย่างน้อยเท่านี้
constexpr int      JITTER     = 160;             // ค่าดิบกระเพื่อมเกินนี้ = ขยับนิ้ว นับใหม่ (ค่าดิบเต็มสเกล ~4096 = 320 พิกเซล)

struct Stored { uint32_t magic; float k[6]; };

static bool sane(const TcCal& c) {
  if (!isfinite(c.a) || !isfinite(c.b) || !isfinite(c.c) || !isfinite(c.d) || !isfinite(c.e) || !isfinite(c.f)) return false;
  // อย่างน้อยต้องมีแกนใดแกนหนึ่งตอบสนอง (ไม่ใช่ศูนย์ทั้งหมด) และจุดกลางจอสมมติต้องไม่ไกลจอเกินไป
  if (fabsf(c.a) + fabsf(c.b) < 1e-4f || fabsf(c.d) + fabsf(c.e) < 1e-4f) return false;
  return true;
}

bool touchCalLoad() {
  Preferences p;
  g_valid = false;
  if (!p.begin("touch", true)) return false;
  Stored s;
  if (p.getBytesLength("cal") == sizeof s && p.getBytes("cal", &s, sizeof s) == sizeof s && s.magic == TC_MAGIC) {
    TcCal c = {s.k[0], s.k[1], s.k[2], s.k[3], s.k[4], s.k[5]};
    if (sane(c)) { g_cal = c; g_valid = true; }
  }
  p.end();
  return g_valid;
}
bool touchCalValid() { return g_valid; }

static void save(const TcCal& c) {
  Preferences p;
  if (!p.begin("touch", false)) return;
  Stored s = {TC_MAGIC, {c.a, c.b, c.c, c.d, c.e, c.f}};
  p.putBytes("cal", &s, sizeof s);
  p.end();
}
void touchCalReset() {
  g_valid = false;
  Preferences p;
  if (p.begin("touch", false)) { p.remove("cal"); p.end(); }
}

bool touchCalMap(int rx, int ry, int& x, int& y) {
  if (!g_valid) return false;
  float fx, fy; tcApply(g_cal, rx, ry, fx, fy);
  x = constrain((int)lroundf(fx), 0, SCREEN_W - 1);
  y = constrain((int)lroundf(fy), 0, SCREEN_H - 1);
  return true;
}

// ---------------- ขั้นตอนปรับเทียบ ----------------
enum : uint8_t { PH_IDLE, PH_WAIT, PH_SAMPLE, PH_RELEASE, PH_RESULT };
enum : int { RES_OK = 0, RES_BAD = 1, RES_TIMEOUT = 2 };

static uint8_t  s_ph = PH_IDLE;
static int      s_i = 0;
static float    s_sx[NPT], s_sy[NPT];            // ตำแหน่งเป้าบนจอ
static float    s_rx[NPT], s_ry[NPT];            // ค่าดิบที่จับได้
static uint32_t s_arm, s_idle, s_t0, s_lastTouch, s_resT;
static double   s_sumx, s_sumy; static int s_cnt, s_skip; static int s_refx, s_refy;
static int      s_res;
static float    s_err;
static TcCal    s_new;

static void targets() {
  s_sx[0] = INSET;               s_sy[0] = INSET;                 // บนซ้าย
  s_sx[1] = SCREEN_W - 1 - INSET; s_sy[1] = INSET;                // บนขวา
  s_sx[2] = SCREEN_W - 1 - INSET; s_sy[2] = SCREEN_H - 1 - INSET; // ล่างขวา
  s_sx[3] = INSET;               s_sy[3] = SCREEN_H - 1 - INSET;  // ล่างซ้าย
  s_sx[4] = SCREEN_W / 2;        s_sy[4] = SCREEN_H / 2;          // กลาง
}
static void showTarget(uint32_t now) {
  uiCalDrawTarget(s_i, NPT, (int)s_sx[s_i], (int)s_sy[s_i]);
  s_ph = PH_WAIT; s_idle = now; s_arm = now + 200;
}
static void begin(uint32_t now) {
  targets(); s_i = 0;
  showTarget(now);
  s_arm = now + 600;                               // ข้ามแรงแตะค้างจากปุ่มที่เพิ่งกด
}
static void result(uint32_t now, int kind, float err) {
  s_res = kind; s_err = err; s_ph = PH_RESULT; s_resT = now;
  uiCalDrawResult(kind, err);
}

bool touchCalActive() { return s_ph != PH_IDLE; }

void touchCalStart() {
  if (flashActive() || s_ph != PH_IDLE) return;
  begin(millis());
}

void touchCalLoop(uint32_t now, bool touched, int rx, int ry) {
  switch (s_ph) {
    case PH_WAIT:
      if (now < s_arm) return;
      if (touched) { s_ph = PH_SAMPLE; s_t0 = now; s_cnt = 0; s_skip = 3; s_sumx = s_sumy = 0; s_refx = s_refy = -1; s_lastTouch = now; }
      else if (now - s_idle > IDLE_MS) result(now, RES_TIMEOUT, 0);
      break;

    case PH_SAMPLE:
      if (!touched) { showTarget(now); break; }                     // ยกนิ้วก่อนเวลา -> เริ่มจุดนี้ใหม่
      s_lastTouch = now;
      if (s_skip > 0) { s_skip--; break; }                          // ทิ้งตัวอย่างแรก ๆ (ค่ายังไม่นิ่ง)
      if (s_refx < 0) { s_refx = rx; s_refy = ry; s_t0 = now; }
      if (abs(rx - s_refx) > JITTER || abs(ry - s_refy) > JITTER) { s_refx = rx; s_refy = ry; s_cnt = 0; s_sumx = s_sumy = 0; s_t0 = now; break; }
      s_sumx += rx; s_sumy += ry; s_cnt++;
      if (s_cnt >= HOLD_N && now - s_t0 >= HOLD_MS) {
        s_rx[s_i] = (float)(s_sumx / s_cnt); s_ry[s_i] = (float)(s_sumy / s_cnt);
        uiCalDrawCaptured((int)s_sx[s_i], (int)s_sy[s_i]);
        s_ph = PH_RELEASE; s_lastTouch = now;
      }
      break;

    case PH_RELEASE:
      if (touched) { s_lastTouch = now; break; }
      if (now - s_lastTouch < 150) break;                           // ปล่อยนิ้วจริง ๆ แล้ว
      if (++s_i < NPT) { showTarget(now); break; }
      {                                                             // ครบ 5 จุด -> คำนวณ
        float err = 0;
        if (tcFit(s_rx, s_ry, s_sx, s_sy, NPT, s_new, err) && sane(s_new) && err <= MAX_ERR_PX) {
          g_cal = s_new; g_valid = true; save(s_new);
          result(now, RES_OK, err);
        } else result(now, RES_BAD, err);
      }
      break;

    case PH_RESULT:
      if (now - s_resT < 1800) break;
      if (s_res == RES_BAD) { begin(now); break; }                  // ไม่แม่น -> ให้ทำใหม่ตั้งแต่จุดแรก
      s_ph = PH_IDLE;
      uiCalRestore();                                               // สำเร็จหรือหมดเวลา -> กลับหน้าตั้งค่า
      break;

    default: break;
  }
}
