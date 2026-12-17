// ============================================================
//  PAGE R1 : ใช้ภาพต้นแบบเป็นพื้นหลัง (assets/R1.png -> include/bg_r1.h สร้างด้วย tools/build_r_bg.py) ; หน้า R2 ถูกลบแล้ว แต่ตัวแถบ RPM วงโค้ง+เฉียงของ R2 ยังอยู่ ใช้บนหน้า HOME
//   R1 = เกจกลม  : หน้าปัดขาว 0-12 + เข็มแดง, ความเร็ว/RPM กลางวง, วงโค้ง TPS/ECT/AFR/MAP 4 มุม, INJ/IGN/BAT ด้านขวา
//  พื้นหลังมีเฉพาะส่วนคงที่ (ป้ายชื่อ หน่วย ขีด สเกล กรอบ ไอคอน) ส่วนที่ขยับ (เข็ม วงโค้ง ช่อง RPM ตัวเลข) วาดทับด้วยโค้ด
//  ทุกอย่างคำนวณ anti-alias ต่อพิกเซลจากรูปทรงที่วัดจากภาพ (พิกัดต่อเนื่องบนจอ 320x240 = ภาพ 1280x960 หาร 4)
//  ตัวเลขใช้ฟอนต์ include/r_font.h (ขนาด/ความเอียงตรงกับภาพ) ตำแหน่งจาก tools/r_anchors.py
//  ไฟล์นี้ถูก #include จาก ui.cpp ต่อจาก gauge_pages4.inc (ใช้ xBgShow / xBgCopy / xLeave / hpBlend / hpShiftFlash)
// ============================================================
#include "bg_r1.h"
#include "bg_r3.h"
#include "bg_r1d.h"   // พื้นหลังโหมดกลางวัน (tools/build_r_day.py , tools/build_r3_bg.py day)
#include "bg_r3d.h"
#include "bg_r4.h"    // หน้า R4 (DRAG) พื้นหลัง + แผ่นป้ายตามสถานะ (tools/build_r4_bg.py)
#include "bg_r4d.h"
#include "d_font.h"   // ฟอนต์ตัวเลขหน้า R4 : Oxanium Bold ตัวตั้ง (tools/gen_d_font.py)
#include "r_font.h"
#include "a_font.h"

static inline float rClamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline float rSat(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline uint16_t rPack(float r, float g, float b) {
  int ri = (int)(rClamp(r, 0, 255) * 31.0f / 255.0f + 0.5f), gi = (int)(rClamp(g, 0, 255) * 63.0f / 255.0f + 0.5f), bi = (int)(rClamp(b, 0, 255) * 31.0f / 255.0f + 0.5f);
  return (uint16_t)((ri << 11) | (gi << 5) | bi);
}
static inline void rUnpack(uint16_t c, float& r, float& g, float& b) {
  r = (float)((c >> 11) & 31) * 255.0f / 31.0f; g = (float)((c >> 5) & 63) * 255.0f / 63.0f; b = (float)(c & 31) * 255.0f / 31.0f;
}
static inline void rPush(int x, int y, int w, int h, uint16_t* buf) {
  tft.setSwapBytes(true); tft.pushImage(x, y, w, h, buf); tft.setSwapBytes(false);
}

// ---------- ช่องตัวเลขสด (anti-alias ผสมกับพื้นหลังภาพ) ----------
enum { RK_RPM, RK_SPD, RK_TPS, RK_ECT, RK_AFR, RK_MAP, RK_INJ2, RK_INJ1, RK_IGN, RK_BAT, RK_CLK, RK_PEAK, RK_PEAKD, RK_TPSP, RK_AFRW,
       RK_IAT, RK_PKSL, RK_PKRL, RK_PKS, RK_PKR, RK_PKE, RK_MINB, RK_PKM, RK_PKI, RK_STFT, RK_O2,
       RK_DSPD, RK_DTIME, RK_DDIST, RK_DSAT, RK_DS1, RK_DS2, RK_DS3, RK_DS4, RK_DBEST, RK_DMAX };   // RK_D* = หน้า R4 DRAG   // RK_IAT.. = หน้า R5-R12
struct RVal {
  const NumFont* f; int (*ix)(char); float ax; int16_t base; uint8_t al, id, maxCh; uint16_t col, lc; char last[12]; bool ok; uint8_t boxPx, trimBot;   // boxPx > 0 = กำหนดความกว้างกล่องล้างเอง (px) แทนการคำนวณจาก maxCh
};
static RVal rv[16];
static int rvN = 0;
static uint32_t rvClockMin = 0;
static void rvAdd(const NumFont& f, float ax, int base, uint8_t al, uint8_t id, uint8_t maxCh, uint16_t col) {
  if (rvN >= 16) return;
  RVal& v = rv[rvN++];
  v.f = &f; v.ix = rfIdx; v.ax = ax; v.base = base; v.al = al; v.id = id; v.maxCh = maxCh; v.col = col; v.lc = 0; v.last[0] = 0; v.ok = false; v.boxPx = 0; v.trimBot = 0;
}
static float r2Peak = 0;                                    // รอบสูงสุดที่ทำได้ (รีเซ็ตเมื่อเข้าหน้า R2)
static void rFmtRpmV(char* b, size_t n, float v) {
  const int r = ((int)(v + 0.5f) + 5) / 10 * 10;
  if (r >= 1000) snprintf(b, n, "%d,%03d", r / 1000, r % 1000); else snprintf(b, n, "%d", r);
}
static void dragFmt(uint8_t id, char* b, size_t n);                   // หน้า R4 (อยู่ท้ายไฟล์)
static uint16_t dragCol(uint8_t id, uint16_t base);
static void rvFmt(uint8_t id, char* b, size_t n) {
  switch (id) {
    case RK_RPM:  rFmtRpmV(b, n, sRpm); break;
    case RK_PEAK: case RK_PEAKD: rFmtRpmV(b, n, r2Peak); break;
    case RK_SPD:  fmtSpeed(b, n); break;
    case RK_TPS:  fmtInt(b, n, tpsShown()); break;
    case RK_TPSP: { char t[8]; fmtInt(t, sizeof t, tpsShown()); snprintf(b, n, "%s%%", t); } break;
    case RK_ECT:  fmtInt(b, n, sEot); break;
    case RK_AFR: case RK_AFRW: snprintf(b, n, "%.1f", sAfr); break;
    case RK_MAP:  if (D.hasMap) snprintf(b, n, "%d", (int)(D.mapKpa + 0.5f)); else snprintf(b, n, "--"); break;
    case RK_INJ2: if (D.injMs < 10.0f) snprintf(b, n, "%.2f", D.injMs); else snprintf(b, n, "%.1f", D.injMs); break;
    case RK_INJ1: snprintf(b, n, "%.1f", D.injMs); break;
    case RK_IGN:  snprintf(b, n, "%.1f", D.spark); break;
    case RK_BAT:  snprintf(b, n, "%.1f", sBatt); break;
    case RK_CLK:  { const uint32_t m = millis() / 60000UL; snprintf(b, n, "%02lu:%02lu", (unsigned long)(m / 60 % 100), (unsigned long)(m % 60)); } break;
    case RK_IAT:  if (D.hasIat) snprintf(b, n, "%d", (int)(D.iatC + 0.5f)); else snprintf(b, n, "--"); break;
    case RK_PKSL: if (g_dgMax > 0) snprintf(b, n, "MAX %d", (int)(g_dgMax + 0.5f)); else snprintf(b, n, "MAX --"); break;
    case RK_PKRL: { char t[10]; rFmtRpmV(t, sizeof t, g_pkRpm); snprintf(b, n, "MAX %s", t); } break;
    case RK_PKS:  snprintf(b, n, "%d", (int)(g_dgMax + 0.5f)); break;
    case RK_PKR:  rFmtRpmV(b, n, g_pkRpm); break;
    case RK_PKE:  fmtInt(b, n, g_pkEct); break;
    case RK_MINB: if (g_minBat < 90.0f) snprintf(b, n, "%.1f", g_minBat); else snprintf(b, n, "--"); break;
    case RK_PKM:  snprintf(b, n, "%d", (int)(g_pkMap + 0.5f)); break;
    case RK_PKI:  if (g_pkIgn > -90.0f) snprintf(b, n, "%.1f", g_pkIgn); else snprintf(b, n, "--"); break;
    case RK_STFT: snprintf(b, n, "%+.1f", (D.stft - 1.0f) * 100.0f); break;
    case RK_O2:   snprintf(b, n, "%.2f", D.o2V); break;
    default: dragFmt(id, b, n);
  }
}
static uint16_t rAfrCol(float a) {                         // ปกติ = ขาวตามภาพ ; นอกช่วง = สีเตือนเหมือนหน้าอื่น
  if (a < 1.0f) return C_DIM;
  if (a < 11.0f) return K_CYAN;
  if (a <= 16.0f) return C_TXT;
  if (a <= 17.5f) return K_YEL;
  return K_ORG;
}
// old != nullptr : ข้อความเดิม (สีเดิม) -> ถ้ายาวเท่ากันและตัวอักษรกว้างเท่ากัน วาดใหม่เฉพาะกรอบที่ครอบตัวที่เปลี่ยน (ผลเหมือนวาดทั้งกล่องทุกพิกเซล เพราะตัวที่ไม่เปลี่ยนวาดซ้ำในกรอบเดียวกัน)
static void rvDraw(const RVal& v, const char* s, uint16_t col, const char* old = nullptr) {
  const NumFont& f = *v.f;
  NfGlyph g;
  int w4 = 0;
  for (const char* p = s; *p; p++) { const int gi = v.ix(*p); if (gi < 0) continue; memcpy_P(&g, &f.g[gi], sizeof g); w4 += g.adv; }
  memcpy_P(&g, &f.g[0], sizeof g);
  const int boxW = v.boxPx ? v.boxPx : (g.adv * v.maxCh + 3) / 4 + 8;           // กล่องล้าง : กว้างพอสำหรับข้อความยาวสุด
  const int boxH = f.asc + 3 + f.asc / 4 + 2 - v.trimBot;   // trimBot : ตัดส่วนล่างของกล่องล้าง (ตัวเลขไม่มีหาง) กันทับช่องที่อยู่ใต้               // เหนือ baseline = asc+3 , ใต้ = ลูกน้ำ/จุด
  const int axq = (int)lroundf(v.ax * 4.0f);
  const int pen0 = v.al == 0 ? axq : (v.al == 1 ? axq - w4 / 2 : axq - w4);
  int bx = ((pen0 + 2) >> 2) - 4, bw = boxW;
  if (v.al == 2) { bx = ((axq + 2) >> 2) - boxW + 6; }
  else if (v.al == 1) { bx = ((axq + 2) >> 2) - boxW / 2; }
  const int by = v.base - f.asc - 3;
  if (bx < 0) bx = 0;
  if (bx + bw > SCREEN_W) bw = SCREEN_W - bx;
  int rx0 = bx, ry0 = by, rx1 = bx + bw, ry1 = by + boxH;   // กรอบที่ล้าง+วาดจริง (ค่าเริ่มต้น = ทั้งกล่อง)
  if (old) {
    bool ok = strlen(old) == strlen(s), any = false;
    int ux0 = 1 << 20, uy0 = 1 << 20, ux1 = -(1 << 20), uy1 = -(1 << 20), pen = pen0;
    for (int k = 0; ok && s[k]; k++) {
      const int gn = v.ix(s[k]), go = v.ix(old[k]);
      if (gn < 0 || go < 0) { ok = false; break; }
      NfGlyph a, b; memcpy_P(&a, &f.g[gn], sizeof a); memcpy_P(&b, &f.g[go], sizeof b);
      if (a.adv != b.adv) { ok = false; break; }
      if (s[k] != old[k]) {
        any = true;
        const int gx = (pen + 2) >> 2;
        ux0 = min(ux0, gx + min((int)a.xo, (int)b.xo)); ux1 = max(ux1, gx + max(a.xo + a.w, b.xo + b.w));
        uy0 = min(uy0, v.base + min((int)a.yo, (int)b.yo)); uy1 = max(uy1, v.base + max(a.yo + a.h, b.yo + b.h));
      }
      pen += a.adv;
    }
    if (ok && any) { rx0 = max(rx0, ux0 - 1); ry0 = max(ry0, uy0 - 1); rx1 = min(rx1, ux1 + 1); ry1 = min(ry1, uy1 + 1); }
    if (rx1 <= rx0 || ry1 <= ry0) return;
  }
  const int rw = rx1 - rx0, rh = ry1 - ry0;
  constexpr int STRIP = 24;                                 // วาดเป็นแถบสูงไม่เกิน 24 แถว : ไม่ต้องจองหน่วยความจำก้อนใหญ่ (เลขความเร็วยักษ์ ~56 KB) กัน malloc ล้มเหลวจนเลขไม่อัปเดต/หน่วง
  const int maxRows = rh < STRIP ? rh : STRIP;
  uint16_t* buf = (uint16_t*)malloc((size_t)rw * maxRows * sizeof(uint16_t));
  if (!buf) return;
  for (int sy = 0; sy < rh; sy += STRIP) {
    const int rows = rh - sy < STRIP ? rh - sy : STRIP, oy = ry0 + sy;
    xBgCopy(rx0, oy, rw, rows, buf);
    int pen = pen0;
    for (const char* p = s; *p; p++) {
      const int gi = v.ix(*p); if (gi < 0) continue;
      memcpy_P(&g, &f.g[gi], sizeof g);
      const int nb = (g.w + 1) / 2;
      const int gx = ((pen + 2) >> 2) + g.xo - rx0, gy = v.base + g.yo - oy;
      if (gx < rw && gx + g.w > 0 && gy < rows && gy + g.h > 0)
        for (int j = 0; j < g.h; j++) {
          const int py = gy + j; if (py < 0 || py >= rows) continue;
          for (int i = 0; i < g.w; i++) {
            const int px = gx + i; if (px < 0 || px >= rw) continue;
            const uint8_t b = pgm_read_byte(f.bmp + g.off + j * nb + (i >> 1));
            const uint8_t a = (i & 1) ? (b & 15) : (b >> 4);
            if (!a) continue;
            uint16_t& d = buf[py * rw + px];
            d = a >= 15 ? col : hpBlend(d, col, (uint8_t)((a * 32 + 7) / 15));
          }
        }
      pen += g.adv;
    }
    rPush(rx0, oy, rw, rows, buf);
  }
  free(buf);
}
static uint16_t rvColor(const RVal& v) {
  switch (v.id) {
    case RK_ECT: return (sEot >= EOT_CRIT || g_tempAct) ? K_RED : v.col;
    case RK_AFR: return rAfrCol(sAfr);
    case RK_AFRW: return sAfr < 1.0f ? C_DIM : v.col;          // R3 : สีโซนอยู่บนวงแล้ว ตัวเลขขาวเสมอ
    case RK_RPM: return colRpm((float)(((int)(sRpm + 0.5f) + 5) / 10 * 10));
    case RK_SPD: return D.hasSpeed ? v.col : C_DIM;
    case RK_PEAKD: return (r2Peak >= RPM_REDLINE) ? K_RED : rgb565(24, 24, 28);   // R1 : บนหน้าปัดขาว ใช้หมึกเข้ม
    case RK_PEAK: return colRpm((float)(((int)(r2Peak + 0.5f) + 5) / 10 * 10));
    default: return dragCol(v.id, v.col);
  }
}
static void rvUpdate(bool force = false) {
  char s[12];
  for (int i = 0; i < rvN; i++) {
    RVal& v = rv[i];
    rvFmt(v.id, s, sizeof s);
    const uint16_t c = rvColor(v);
    if (!force && v.ok && c == v.lc && strcmp(s, v.last) == 0) continue;
    rvDraw(v, s, c);
    strncpy(v.last, s, sizeof v.last - 1); v.last[sizeof v.last - 1] = 0;
    v.lc = c; v.ok = true;
  }
}

// ============================================================
//  R1 : เกจกลม
// ============================================================
constexpr float R1_CX = 160.0f, R1_CY = 120.0f;            // จุดกลางหน้าปัด (พิกัดต่อเนื่อง) วงกลมรัศมี 112 px
constexpr float R1_A0 = -135.0f, R1_SW = 270.0f;           // 0 รอบ = ล่างซ้าย , 12000 = ล่างขวา
constexpr float R1_N_TIP = 108.9f, R1_N_BASE = 67.2f, R1_N_HW = 4.0f;   // เข็ม : ปลาย / โคน (รัศมี) / ครึ่งความกว้างโคน
constexpr uint16_t R1_NEEDLE = rgb565(232, 20, 42);
static float r1Frac = -1;                                   // ตำแหน่งเข็มที่วาดอยู่ ; -1 = ยังไม่วาด
static int16_t r1Box[4];                                    // กรอบที่เข็มเดิมครอบอยู่ (x0,y0,x1,y1)

// เข็ม : วาดแบบ anti-alias ต่อพิกเซลลงบัฟเฟอร์รวมกรอบเก่า+ใหม่ แล้วส่งครั้งเดียว (ไม่กระพริบ)
static void r1NeedleBox(float f, int16_t* b) {
  const float a = (R1_A0 + R1_SW * f) * (float)DEG_TO_RAD, sa = sinf(a), ca = cosf(a);
  const float px[3] = {R1_CX + R1_N_TIP * sa, R1_CX + R1_N_BASE * sa + R1_N_HW * ca, R1_CX + R1_N_BASE * sa - R1_N_HW * ca};
  const float py[3] = {R1_CY - R1_N_TIP * ca, R1_CY - R1_N_BASE * ca + R1_N_HW * sa, R1_CY - R1_N_BASE * ca - R1_N_HW * sa};
  float x0 = px[0], x1 = px[0], y0 = py[0], y1 = py[0];
  for (int i = 1; i < 3; i++) { x0 = min(x0, px[i]); x1 = max(x1, px[i]); y0 = min(y0, py[i]); y1 = max(y1, py[i]); }
  b[0] = (int16_t)floorf(x0) - 1; b[1] = (int16_t)floorf(y0) - 1; b[2] = (int16_t)ceilf(x1) + 1; b[3] = (int16_t)ceilf(y1) + 1;
}
static void r1NeedleSet(float f) {
  int16_t nb[4]; r1NeedleBox(f, nb);
  int x0 = nb[0], y0 = nb[1], x1 = nb[2], y1 = nb[3];
  if (r1Frac >= 0) { x0 = min(x0, (int)r1Box[0]); y0 = min(y0, (int)r1Box[1]); x1 = max(x1, (int)r1Box[2]); y1 = max(y1, (int)r1Box[3]); }
  if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1; if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
  const int w = x1 - x0 + 1, h = y1 - y0 + 1;
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  xBgCopy(x0, y0, w, h, buf);
  const float a = (R1_A0 + R1_SW * f) * (float)DEG_TO_RAD, ux = sinf(a), uy = -cosf(a), vx = cosf(a), vy = sinf(a);
  const float L = R1_N_TIP - R1_N_BASE, kcos = L / sqrtf(L * L + R1_N_HW * R1_N_HW);
  float nr, ng, nbb; rUnpack(R1_NEEDLE, nr, ng, nbb);
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const float dx = x0 + i + 0.5f - R1_CX, dy = y0 + j + 0.5f - R1_CY;
      const float s = dx * ux + dy * uy, t = fabsf(dx * vx + dy * vy);
      const float e1 = (R1_N_HW * (R1_N_TIP - s) / L - t) * kcos;           // ขอบเฉียงสองข้าง (ระยะตั้งฉาก)
      const float cov = rSat(e1 + 0.5f) * rSat(s - R1_N_BASE + 0.5f);
      if (cov <= 0.0f) continue;
      uint16_t& d = buf[j * w + i];
      float br, bg, bb; rUnpack(d, br, bg, bb);
      d = rPack(br + cov * (nr - br), bg + cov * (ng - bg), bb + cov * (nbb - bb));
    }
  rPush(x0, y0, w, h, buf);
  free(buf);
  r1Box[0] = nb[0]; r1Box[1] = nb[1]; r1Box[2] = nb[2]; r1Box[3] = nb[3];
  r1Frac = f;
}

static void r1Update(uint32_t now);
static void r1Enter() {
  xBgShow(g_themeDay ? bg_r1d : bg_r1);
  r1Frac = -1;
  rvN = 0;
  rvAdd(RF_RI29, 159.86f, 98, 1, RK_SPD, 4, C_TXT);          // ความเร็ว กลางวง
  rvAdd(RF_RI20, 159.68f, 155, 1, RK_RPM, 6, C_TXT);         // RPM (ตัวใหญ่)
  rvAdd(RF_RI12, 39.50f, 54, 2, RK_TPS, 4, C_TXT);           // คอลัมน์ซ้าย : TPS / AFR / ECT (หน้าตาเหมือนคอลัมน์ขวา)
  rvAdd(RF_RI12, 39.50f, 130, 2, RK_AFR, 5, C_TXT);
  rvAdd(RF_RI12, 39.50f, 206, 2, RK_ECT, 4, C_TXT);
  rvAdd(RF_RI12, 313.50f, 54, 2, RK_INJ2, 5, C_TXT);         // คอลัมน์ขวา : INJ / IGN / BAT
  rvAdd(RF_RI12, 313.50f, 130, 2, RK_IGN, 5, C_TXT);
  rvAdd(RF_RI12, 313.50f, 206, 2, RK_BAT, 5, C_TXT);
  r2Peak = sRpm;
  rvAdd(RF_RI12, 158.63f, 222, 1, RK_PEAKD, 6, C_TXT);        // รอบพีค : ระหว่างเลข 0 กับ 12 ใต้วง (ป้าย PEAK อยู่ในภาพ)
  rvUpdate(true);
  r1Update(millis());
}
static void r1Update(uint32_t now) {
  hpShiftFlash(now);
  if (sRpm > r2Peak) r2Peak = sRpm;
  const float f = hpRpmFrac();
  if (r1Frac < 0 || fabsf(f - r1Frac) > 0.0015f) r1NeedleSet(f);
  rvUpdate();
}

// ============================================================
//  แถบ RPM วงโค้ง+เฉียง (เดิมของหน้า R2 ตอนนี้ใช้บนหน้า HOME) (12 ช่อง x 1000 รอบ : ช่อง 0-4 = วงโค้ง , 5-11 = แถบตรงเอียง)
// ============================================================
constexpr float R2_ACX = 98.875f, R2_ACY = 121.5f;                         // จุดกลางวงโค้ง
constexpr float R2_RB0 = 53.125f, R2_RB1 = 69.25f, R2_RS0 = 71.0f, R2_RS1 = 75.625f;   // ตัวช่อง (body) / แถบบน (strip)
constexpr float R2_A0 = -89.8f, R2_AST = 18.4f, R2_ALEN = 15.7f;          // มุมเริ่ม / ระยะห่าง / ความยาวช่องโค้ง
constexpr float R2_BX0 = 101.075f, R2_BSTEP = 29.75f, R2_BW = 27.5f, R2_LEAN = 0.28f;  // ช่องตรง
constexpr float R2_YS0 = 46.0f, R2_YS1 = 50.0f, R2_YB0 = 52.0f, R2_YB1 = 68.0f;
constexpr int R2_N = 12;
static uint8_t r2Lit[R2_N];
static const uint16_t R2_STRIP[R2_N] = {
  rgb565(47, 140, 255), rgb565(47, 140, 255), rgb565(47, 140, 255), rgb565(47, 140, 255), rgb565(47, 140, 255), rgb565(47, 140, 255), rgb565(47, 140, 255),
  rgb565(47, 191, 90), rgb565(255, 194, 26), rgb565(255, 64, 64), rgb565(255, 64, 64), rgb565(255, 64, 64)};
static const uint16_t R2_BODY[R2_N] = {
  rgb565(15, 79, 176), rgb565(15, 79, 176), rgb565(15, 79, 176), rgb565(15, 79, 176), rgb565(15, 79, 176), rgb565(15, 79, 176), rgb565(15, 79, 176),
  rgb565(23, 137, 59), rgb565(185, 129, 10), rgb565(190, 32, 36), rgb565(190, 32, 36), rgb565(190, 32, 36)};
constexpr int R2_SPLIT = 8;                                  // ช่อง 8 (8,000-9,000) คร่อมเรดไลน์ 8,500 : ครึ่งซ้ายเหลือง ครึ่งขวา (>= RPM_REDLINE) แดง

static int r2Dy = 0;                                   // เลื่อนแถบขึ้น/ลง (พิกเซล) : HOME ใช้ค่าลบ
static bool r2Off = false;                             // true = วาดช่องที่ดับเป็นสีจางทับพื้นหลังเอง (HOME ตั้งเป็น true)
static void (*r2Bg)(int, int, int, int, uint16_t*) = nullptr;   // ตัวดึงพื้นหลัง (ค่าเริ่มต้น xBgCopy)
// ความครอบคลุม (0..1) ของแถบบน cs และตัวช่อง cb ที่พิกเซลกลาง (x,y)
static void r2Cov(int k, float x, float y, float& cs, float& cb) {
  y -= (float)r2Dy;
  if (k < 5) {
    const float dx = x - R2_ACX, dy = y - R2_ACY, r = sqrtf(dx * dx + dy * dy);
    const float a = atan2f(dx, -dy) / (float)DEG_TO_RAD, s = R2_A0 + R2_AST * k, e = s + R2_ALEN, q = (float)DEG_TO_RAD * r;
    const float ca = rSat((a - s) * q + 0.5f) * rSat((e - a) * q + 0.5f);
    cs = ca * rSat(r - R2_RS0 + 0.5f) * rSat(R2_RS1 - r + 0.5f);
    cb = ca * rSat(r - R2_RB0 + 0.5f) * rSat(R2_RB1 - r + 0.5f);
  } else {
    const float l = R2_BX0 + R2_BSTEP * (k - 5) + R2_LEAN * (R2_YB1 - y);
    const float cx = rSat((x - l) * 0.963f + 0.5f) * rSat((l + R2_BW - x) * 0.963f + 0.5f);
    cs = cx * rSat(y - R2_YS0 + 0.5f) * rSat(R2_YS1 - y + 0.5f);
    cb = cx * rSat(y - R2_YB0 + 0.5f) * rSat(R2_YB1 - y + 0.5f);
  }
}
static void r2SegPaint(int k, int level) {         // level 0 ดับ , 1 ติด (ช่อง R2_SPLIT : ติดเฉพาะครึ่งซ้าย) , 2 ติดเต็ม (ครึ่งขวาแดง)                   // ติด = คำนวณสีต่อพิกเซล ; ดับ = คัดลอกช่องที่ \"ดับ\" จากภาพ (ทีละแถวเฉพาะช่วงของช่องนี้ ไม่ทับช่องข้างเคียง)
  int x0, x1, y0, y1;
  if (k < 5) {
    const float s = (R2_A0 + R2_AST * k) * (float)DEG_TO_RAD, e = s + R2_ALEN * (float)DEG_TO_RAD;
    const float xa = R2_ACX + R2_RS1 * sinf(s), xb = R2_ACX + R2_RB0 * sinf(e), xc = R2_ACX + R2_RS1 * sinf(e), xd = R2_ACX + R2_RB0 * sinf(s);
    const float ya = R2_ACY - R2_RS1 * cosf(s), yb = R2_ACY - R2_RB0 * cosf(e), yc = R2_ACY - R2_RS1 * cosf(e), yd = R2_ACY - R2_RB0 * cosf(s);
    x0 = (int)floorf(min(min(xa, xb), min(xc, xd))) - 1; x1 = (int)ceilf(max(max(xa, xb), max(xc, xd))) + 1;
    y0 = (int)floorf(min(min(ya, yb), min(yc, yd))) - 1; y1 = (int)ceilf(max(max(ya, yb), max(yc, yd))) + 1;
  } else {
    const float l = R2_BX0 + R2_BSTEP * (k - 5);
    x0 = (int)floorf(l) - 1; x1 = (int)ceilf(l + R2_BW + R2_LEAN * (R2_YB1 - R2_YS0)) + 1;
    y0 = (int)floorf(R2_YS0) - 1; y1 = (int)ceilf(R2_YB1) + 1;
  }
  y0 += r2Dy; y1 += r2Dy;
  if (x0 < 0) x0 = 0; if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1;
  static uint16_t row[40];
  const bool on = level > 0;
  float sr, sg, sb, br, bg, bb; rUnpack(R2_STRIP[k], sr, sg, sb); rUnpack(R2_BODY[k], br, bg, bb);
  float rsr, rsg, rsb, rbr, rbg, rbb; rUnpack(R2_STRIP[R2_N - 1], rsr, rsg, rsb); rUnpack(R2_BODY[R2_N - 1], rbr, rbg, rbb);   // สีแดงของครึ่งขวา
  const float lk = R2_BX0 + R2_BSTEP * (k - 5);
  for (int y = y0; y <= y1; y++) {
    int a = -1, b = -1;
    float cs[40], cb[40];
    for (int x = x0; x <= x1 && x - x0 < 40; x++) {
      r2Cov(k, x + 0.5f, y + 0.5f, cs[x - x0], cb[x - x0]);
      if (cs[x - x0] + cb[x - x0] > 0.0f) { if (a < 0) a = x; b = x; }
    }
    if (a < 0) continue;
    a = max(a - 1, x0); b = min(b + 1, min(x1, x0 + 39));
    (r2Bg ? r2Bg : xBgCopy)(a, y, b - a + 1, 1, row);
    if (!on && r2Off)
      for (int x = a; x <= b; x++) {                                   // ช่องดับ : สีช่องผสมจาง ๆ (22%) ทับพื้นหลัง
        const float c1 = cs[x - x0], c2 = cb[x - x0], cv = c1 + c2;
        if (cv <= 0.0f) continue;
        const float al = 0.22f * rSat(cv);
        float pr, pg, pb; rUnpack(row[x - a], pr, pg, pb);
        row[x - a] = rPack(pr + (((sr * c1 + br * c2) / cv) - pr) * al, pg + (((sg * c1 + bg * c2) / cv) - pg) * al, pb + (((sb * c1 + bb * c2) / cv) - pb) * al);
      }
    if (on)
      for (int x = a; x <= b; x++) {
        const float c1 = cs[x - x0], c2 = cb[x - x0];
        if (c1 + c2 <= 0.0f) continue;
        float hr = 0.0f;                                                // สัดส่วนครึ่งขวา (>= เรดไลน์) ของช่อง R2_SPLIT
        if (k == R2_SPLIT) hr = rSat(x + 0.5f - (lk + R2_LEAN * (R2_YB1 - (y + 0.5f))) - R2_BW * 0.5f + 0.5f);
        if (hr >= 0.5f && level < 2) continue;                          // ยังไม่ถึงเรดไลน์ : ครึ่งขวาคงสถานะดับตามภาพ
        const float m = level >= 2 ? hr : 0.0f;
        row[x - a] = rPack((sr + m * (rsr - sr)) * c1 + (br + m * (rbr - br)) * c2, (sg + m * (rsg - sg)) * c1 + (bg + m * (rbg - bg)) * c2, (sb + m * (rsb - sb)) * c1 + (bb + m * (rbb - bb)) * c2);
      }
    rPush(a, y, b - a + 1, 1, row);
  }
}
static void r2Bar(float rpm) {
  for (int k = 0; k < R2_N; k++) {
    uint8_t want = (rpm >= k * 1000.0f + (k == 0 ? 1.0f : 0.0f)) ? 1 : 0;
    if (k == R2_SPLIT && want && rpm >= RPM_REDLINE) want = 2;          // ถึงเรดไลน์ : ครึ่งขวาของช่องนี้ติดแดง
    if (r2Lit[k] == want) continue;
    r2SegPaint(k, want);
    r2Lit[k] = want;
  }
}
// ---- แถบ RPM แบบ R2 สำหรับหน้า HOME (วงโค้ง 0-5 + แถบเฉียง 5-12 + เลขสเกล) ----
static void homeBarBg(int x, int y, int w, int h, uint16_t* buf) { skCompose(x, y, w, h, buf); }
static void homeRpmBarEnter(int dy) {
  r2Dy = dy; r2Off = true; r2Bg = homeBarBg;
  for (int k = 0; k < R2_N; k++) { r2SegPaint(k, 0); r2Lit[k] = 0; }     // ช่องดับทั้งหมดก่อน
  for (int k = 0; k <= R2_N; k++) {                                         // เลขสเกล 0..12
    char b[4]; snprintf(b, sizeof b, "%d", k);
    int x, y;
    if (k <= 4) { const float a = (R2_A0 + R2_AST * k + (k == 0 ? 0.0f : 0.0f)) * (float)DEG_TO_RAD, r = R2_RS1 + 7.0f; x = (int)(R2_ACX + r * sinf(a)); y = (int)(R2_ACY + r2Dy - r * cosf(a)); }
    else { x = (int)(R2_BX0 + R2_BSTEP * (k - 5) + R2_BW * 0.5f + R2_LEAN * (R2_YB1 - R2_YS0) * 0.5f); y = (int)(R2_YS0 + r2Dy - 8.0f); if (k == 12) continue; }
    txt(x, y, b, 1, C_DIM, C_BG, MC_DATUM);
  }
}
static void homeRpmBarSet(float rpm) { r2Bar(rpm); }
// ============================================================
//  R3 : เกจ A/F ครึ่งวง (4 โซน หนา / กำลังดี / สมบูรณ์ / บาง) + แบต/อุณหภูมิแถบบน + การ์ด TPS / RPM / INJECTOR
//  พื้นหลัง include/bg_r3.h สร้างด้วย tools/build_r3_bg.py (วัดจากภาพต้นแบบ assets/R3.png) ; ตัวเลขใช้ include/a_font.h
//  สเกล A/F แบบช่วงต่อช่วง (ตรงกับภาพ) : 10.0 -> 180° , 12.5 -> 132.6° , 13.0 -> 99.5° , 16.0 -> 50.8° , 20.0 -> 0°
// ============================================================
constexpr float R3_CX = 159.97f, R3_CY = 174.47f;           // จุดกลางวง
constexpr float R3_N0 = 94.7f, R3_N1 = 125.6f, R3_HW = 1.7f, R3_GLOW = 2.6f;   // ตัวชี้ : รัศมีใน / นอก , ครึ่งความกว้าง , ขอบเรืองแสง
static const float R3_AFR[5] = {10.0f, 12.5f, 13.0f, 16.0f, 20.0f};
static const float R3_DEG[5] = {180.0f, 132.6f, 99.5f, 50.8f, 0.0f};
static float r3Deg(float afr) {
  if (afr <= R3_AFR[0]) return R3_DEG[0];
  for (int i = 1; i < 5; i++)
    if (afr <= R3_AFR[i]) return R3_DEG[i - 1] + (R3_DEG[i] - R3_DEG[i - 1]) * (afr - R3_AFR[i - 1]) / (R3_AFR[i] - R3_AFR[i - 1]);
  return R3_DEG[4];
}
static float r3Shown = -1000.0f;                             // องศาตัวชี้ที่วาดอยู่ ; < -900 = ยังไม่วาด/ซ่อน
static int16_t r3Box[4];
static void r3Box_(float deg, int16_t* b) {
  const float a = deg * (float)DEG_TO_RAD, ca = cosf(a), sa = sinf(a);
  const float xa = R3_CX + R3_N0 * ca, xb = R3_CX + R3_N1 * ca, ya = R3_CY - R3_N0 * sa, yb = R3_CY - R3_N1 * sa, m = R3_HW + R3_GLOW + 1.5f;
  b[0] = (int16_t)floorf(min(xa, xb) - m); b[1] = (int16_t)floorf(min(ya, yb) - m);
  b[2] = (int16_t)ceilf(max(xa, xb) + m);  b[3] = (int16_t)ceilf(max(ya, yb) + m);
}
// ตัวชี้ : แคปซูลสีขาวมิ้นต์ + ขอบเรืองเขียว วาดแบบ anti-alias ต่อพิกเซลลงบัฟเฟอร์รวมกรอบเก่า+ใหม่ แล้วส่งครั้งเดียว ; deg < -900 = ซ่อน
static void r3PointerSet(float deg) {
  const bool show = deg > -900.0f, had = r3Shown > -900.0f;
  if (!show && !had) return;
  int16_t nb[4] = {0, 0, 0, 0}; if (show) r3Box_(deg, nb);
  int x0 = nb[0], y0 = nb[1], x1 = nb[2], y1 = nb[3];
  if (!show) { x0 = r3Box[0]; y0 = r3Box[1]; x1 = r3Box[2]; y1 = r3Box[3]; }
  else if (had) { x0 = min(x0, (int)r3Box[0]); y0 = min(y0, (int)r3Box[1]); x1 = max(x1, (int)r3Box[2]); y1 = max(y1, (int)r3Box[3]); }
  if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > SCREEN_W - 1) x1 = SCREEN_W - 1; if (y1 > SCREEN_H - 1) y1 = SCREEN_H - 1;
  const int w = x1 - x0 + 1, h = y1 - y0 + 1;
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  xBgCopy(x0, y0, w, h, buf);
  if (show) {
    const float a = deg * (float)DEG_TO_RAD, ux = cosf(a), uy = -sinf(a), L = R3_N1 - R3_N0;
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++) {
        const float px = x0 + i + 0.5f - R3_CX, py = y0 + j + 0.5f - R3_CY;
        float s = px * ux + py * uy;                         // ตำแหน่งตามแนวรัศมี
        const float t = fabsf(px * -uy + py * ux);           // ระยะข้าง
        s = s < R3_N0 ? R3_N0 - s : (s > R3_N1 ? s - R3_N1 : 0.0f);
        const float d = sqrtf(s * s + t * t);                // ระยะจากแกนกลางของแคปซูล (ปลายมน)
        const float core = rSat(R3_HW - d + 0.5f);
        const float glow = d > R3_HW - 0.5f ? 0.42f * rSat(1.0f - (d - R3_HW) / R3_GLOW) : 0.0f;
        if (core <= 0.0f && glow <= 0.0f) continue;
        uint16_t& dp = buf[j * w + i];
        float br, bg, bb; rUnpack(dp, br, bg, bb);
        if (g_themeDay) {                                    // กลางวัน : แกนน้ำเงินเข้ม ขอบเรืองสีขาว
          br += glow * (255.0f - br); bg += glow * (255.0f - bg); bb += glow * (255.0f - bb);
          dp = rPack(br + core * (14.0f - br), bg + core * (30.0f - bg), bb + core * (66.0f - bb));
        } else {
          br += glow * (40.0f - br); bg += glow * (230.0f - bg); bb += glow * (120.0f - bb);
          dp = rPack(br + core * (205.0f - br), bg + core * (255.0f - bg), bb + core * (240.0f - bb));
        }
      }
    (void)L;
  }
  rPush(x0, y0, w, h, buf);
  free(buf);
  if (show) { r3Box[0] = nb[0]; r3Box[1] = nb[1]; r3Box[2] = nb[2]; r3Box[3] = nb[3]; }
  r3Shown = show ? deg : -1000.0f;
}
static void rvAddA(const NumFont& f, float ax, int base, uint8_t al, uint8_t id, uint8_t maxCh, uint16_t col) {
  rvAdd(f, ax, base, al, id, maxCh, col);
  if (rvN > 0) rv[rvN - 1].ix = afIdx;
}
static void r3Update(uint32_t now);
static void r3Enter() {
  xBgShow(g_themeDay ? bg_r3d : bg_r3);
  r3Shown = -1000.0f;
  rvN = 0;
  rvAddA(AF_A43, 159.7f, 161, 1, RK_AFRW, 4, C_TXT);          // A/F ตัวใหญ่กลางวง
  rvAddA(AF_A9, 219.4f, 18, 2, RK_BAT, 4, C_TXT);            // แถบบน : แบต (หน่วย V อยู่ในภาพ)
  rvAddA(AF_A9, 288.3f, 18, 2, RK_ECT, 3, C_TXT);            // อุณหภูมิ (หน่วย °C อยู่ในภาพ)
  rvAddA(AF_A13, 14.4f, 225, 0, RK_TPSP, 4, C_TXT);          // การ์ด TPS
  rvAddA(AF_A13, 117.5f, 225, 0, RK_RPM, 6, C_TXT);          // การ์ด RPM
  rvAddA(AF_A13, 220.6f, 225, 0, RK_INJ2, 5, C_TXT);         // การ์ด INJECTOR (หน่วย ms อยู่ในภาพ)
  rvUpdate(true);
  r3Update(millis());
}
static void r3Update(uint32_t now) {
  hpShiftFlash(now);
  const float d = sAfr >= 1.0f ? r3Deg(sAfr) : -1000.0f;     // ยังไม่มีค่า A/F -> ซ่อนตัวชี้
  if (fabsf(d - r3Shown) > 0.05f) r3PointerSet(d);
  rvUpdate();
}

// ============================================================
//  R4 : DRAG จับเวลาแข่ง (ใช้ความเร็ว GPS : โมดูล NEO-6M หรือ GPS มือถือ)
//   สถานะ : IDLE (ยังไม่ ARM) -> ARMED (แตะแล้ว พร้อมออกตัว) -> RUN (รถขยับเกิน DRAG_START_KMH จับเวลาเอง) -> DONE (ครบ 402 m หรือรถหยุด)
//   แตะ : IDLE = ARM (ต้องจอดนิ่ง + มีสัญญาณ GPS) / ARMED = ยกเลิก / RUN = ยกเลิกรอบนี้ / DONE = ล้างผล
//   ความแม่น : GPS ส่งความเร็วทีละตัวอย่าง (NEO-6M ปกติ 1 ครั้ง/วินาที) ; เวลาคำนวณจากการต่อเส้นความเร็วระหว่างตัวอย่าง (เส้นตรง) แล้วหาจุดที่ผ่าน 60/100 km/h
//   และ 201 / 402 m ด้วยการอินทิเกรตระยะ -> คลาดเคลื่อนได้ราว 0.1-0.3 วินาที (ตัวอย่างถี่ขึ้น = แม่นขึ้น) ; จุดออกตัวประมาณจากความเร่งช่วงแรก
//  ตัวจับเวลา (dragTick) ทำงานทุกเฟรมจาก uiLoop แม้ไม่ได้เปิดหน้า R4 ; หน้า R4 แค่วาดผล
// ============================================================
constexpr float DG_EIGHTH = 201.168f, DG_QUARTER = 402.336f;       // 1/8 และ 1/4 ไมล์ (เมตร)
enum { DG_IDLE = 0, DG_ARMED, DG_RUN, DG_DONE };
struct DgSample { uint32_t t; float v; };                          // t = เวลา (ms) ที่ได้ตัวอย่าง , v = ความเร็ว m/s
static DgSample dgS[96];
static int      dgN = 0;
static uint8_t  dgState = DG_IDLE;
static uint32_t dgStamp = 0;                                       // ตราเวลาตัวอย่างล่าสุดที่รับแล้ว
static uint32_t dgPrevT = 0; static float dgPrevV = 0; static bool dgHavePrev = false;   // ตัวอย่างก่อนออกตัว (ตอน ARMED)
static float    dgRes[4] = {-1, -1, -1, -1};                       // 0-60 , 0-100 , 201 m , 402 m (วินาที) ; -1 = ยังไม่ถึง
static float    dgTrap = -1, dgBest = -1;                          // ความเร็วท้ายระยะ 402 m (km/h) , เวลาดีที่สุด (วินาที)
static float    dgDistL = 0, dgAccL = 0, dgVL = 0;                 // ระยะ/ความเร่ง/ความเร็วที่ตัวอย่างล่าสุด (ไว้คาดการณ์ระหว่างตัวอย่าง)
static uint32_t dgT0 = 0, dgLastT = 0, dgEndMs = 0;                // จุดออกตัว , เวลาตัวอย่างล่าสุด , เวลาที่รถหยุด
static uint8_t  dgSlow = 0;                                        // จำนวนตัวอย่างติดกันที่ความเร็วต่ำ (รถหยุด)
static bool     dgGood = false;                                    // มีความเร็วสด (GPS/ECU) ตอนนี้
static float    dgKmh = 0;
static bool     dgDirty = true;
// g_dgMax (ความเร็วสูงสุด) ประกาศไว้ใน gauge_pages3.inc และจำข้ามการปิด-เปิดเครื่อง                                    // มีการเปลี่ยนสถานะ -> หน้า R4 วาดซ้ำ

static void dgReset() {
  dgState = DG_IDLE; dgN = 0; dgHavePrev = false; dgSlow = 0;
  for (int i = 0; i < 4; i++) dgRes[i] = -1;
  dgTrap = -1; dgDistL = 0; dgAccL = 0; dgVL = 0; dgT0 = dgLastT = dgEndMs = 0; dgDirty = true;
}
// หาจุดออกตัว + เวลาที่ผ่านแต่ละจุดจากตัวอย่างทั้งหมด (dgS[0] = ตัวอย่างก่อนออกตัว , dgS[1..] = หลังออกตัว)
static void dgSolve() {
  if (dgN < 2) return;
  const float t1 = (float)dgS[1].t, v1 = dgS[1].v;
  float t0;
  if (dgN >= 3 && dgS[2].v > v1 + 0.05f) {                          // ความเร่งจากสองตัวอย่างแรก -> ย้อนหาจุดที่ความเร็วเป็น 0
    const float a = (dgS[2].v - v1) / ((float)(dgS[2].t - dgS[1].t) / 1000.0f);
    t0 = t1 - v1 / a * 1000.0f;
  } else t0 = 0.5f * ((float)dgS[0].t + t1);                        // ตัวอย่างเดียว : สมมุติออกตัวกลางช่วง
  if (t0 < (float)dgS[0].t) t0 = (float)dgS[0].t;
  if (t0 > t1 - 20.0f) t0 = t1 - 20.0f;
  dgT0 = (uint32_t)t0;
  for (int i = 0; i < 4; i++) dgRes[i] = -1;
  dgTrap = -1;
  float ta = 0, va = 0, d = 0;                                      // จุดเริ่ม (t0 , 0 m/s) เวลาหน่วยวินาทีนับจาก t0
  for (int i = 1; i < dgN; i++) {
    const float tb = ((float)dgS[i].t - t0) / 1000.0f, vb = dgS[i].v, dt = tb - ta;
    if (dt <= 0.0005f) continue;
    const float a = (vb - va) / dt, segd = va * dt + 0.5f * a * dt * dt;
    const float thr[2] = {60.0f / 3.6f, 100.0f / 3.6f};
    for (int k = 0; k < 2; k++) if (dgRes[k] < 0 && va < thr[k] && vb >= thr[k]) dgRes[k] = ta + (thr[k] - va) / a;
    const float dd[2] = {DG_EIGHTH, DG_QUARTER};
    for (int k = 0; k < 2; k++) if (dgRes[2 + k] < 0 && d < dd[k] && d + segd >= dd[k]) {
      const float need = dd[k] - d;
      float tau = fabsf(a) < 1e-4f ? need / (va > 0.1f ? va : 0.1f) : (-va + sqrtf(fmaxf(va * va + 2.0f * a * need, 0.0f))) / a;
      tau = rClamp(tau, 0.0f, dt);
      dgRes[2 + k] = ta + tau;
      if (k == 1) dgTrap = (va + a * tau) * 3.6f;
    }
    if (i == dgN - 1) { dgAccL = a; dgVL = vb; dgDistL = d + segd; dgLastT = dgS[i].t; }
    d += segd; ta = tb; va = vb;
  }
}
static float dgElapsed(uint32_t now) {
  if (dgState == DG_RUN) return now > dgT0 ? (float)(now - dgT0) / 1000.0f : 0.0f;
  if (dgState == DG_DONE) return dgRes[3] >= 0 ? dgRes[3] : (dgEndMs > dgT0 ? (float)(dgEndMs - dgT0) / 1000.0f : 0.0f);
  return 0.0f;
}
static float dgDistance(uint32_t now) {
  if (dgState == DG_DONE) return dgRes[3] >= 0 ? DG_QUARTER : dgDistL;
  if (dgState != DG_RUN) return 0.0f;
  float tau = (float)(now - dgLastT) / 1000.0f; if (tau < 0) tau = 0; if (tau > 1.5f) tau = 1.5f;
  const float a = rClamp(dgAccL, -8.0f, 10.0f);
  const float d = dgDistL + dgVL * tau + 0.5f * a * tau * tau;
  return d < DG_QUARTER ? d : DG_QUARTER - 0.1f;
}
static void dgFinish(uint32_t endMs) {
  dgState = DG_DONE; dgEndMs = endMs; dgDirty = true;
  if (dgRes[3] >= 0 && (dgBest < 0 || dgRes[3] < dgBest)) dgBest = dgRes[3];
}
static void dgTapAct() {
  switch (dgState) {
    case DG_IDLE:  if (dgGood && dgKmh < DRAG_START_KMH) { dgReset(); dgState = DG_ARMED; } break;
    case DG_ARMED: dgReset(); break;
    case DG_RUN:   dgReset(); break;                                 // ยกเลิกรอบ (ไม่บันทึก)
    default:       dgReset(); break;                                 // DONE -> ล้างผล
  }
  dgDirty = true;
}
static void dragTick(uint32_t now) {
  dgGood = D.hasSpeed; dgKmh = dgGood ? D.speed : 0.0f;
  if (dgGood && dgKmh > g_dgMax) { g_dgMax = dgKmh; g_pkSpdDirty = true; g_pkSpdDirtyAt = millis(); }
  uint32_t stamp = 0;
  if (dgGood) {
    if (g_spdUsed == 1) stamp = gpsSpeedStamp();
    else if (g_spdUsed == 2) stamp = mobileSpeedStamp();
    else { static uint32_t lt = 0; if (now - lt >= 90) { lt = now; stamp = now | 1; } }   // ความเร็วจาก ECU : เก็บตัวอย่างทุก ~90 ms
  }
  const bool fresh = stamp && stamp != dgStamp;
  if (fresh) dgStamp = stamp;
  const float v = dgKmh / 3.6f;
  switch (dgState) {
    case DG_IDLE:
#if DRAG_AUTO_ARM
      if (dgGood && dgKmh < DRAG_STOP_KMH) { dgReset(); dgState = DG_ARMED; }
#endif
      break;
    case DG_ARMED:
      if (!dgGood) { dgReset(); break; }                              // สัญญาณหาย -> ยกเลิกการ ARM
      if (!fresh) break;
      if (dgKmh >= DRAG_START_KMH) {                                  // ออกตัวแล้ว : เอาตัวอย่างก่อนหน้า + ตัวอย่างนี้ เริ่มจับเวลา
        dgN = 0;
        dgS[dgN++] = dgHavePrev ? DgSample{dgPrevT, dgPrevV} : DgSample{stamp - 1000, 0.0f};
        dgS[dgN++] = DgSample{stamp, v};
        dgState = DG_RUN; dgSlow = 0; dgSolve(); dgDirty = true;
      } else { dgPrevT = stamp; dgPrevV = v; dgHavePrev = true; }
      break;
    case DG_RUN:
      if (fresh && dgN < 96) {
        dgS[dgN++] = DgSample{stamp, v};
        dgSlow = dgKmh < DRAG_STOP_KMH ? dgSlow + 1 : 0;
        dgSolve();
        if (dgRes[3] >= 0) { dgFinish(stamp); break; }
        if (dgSlow >= 2 || dgN >= 96) { dgFinish(stamp); break; }     // รถหยุดกลางทาง / ตัวอย่างเต็ม : จบรอบ (ไม่มี ET)
      }
      if (!dgGood && (now - dgLastT) > 3000) { dgReset(); break; }    // สัญญาณหายระหว่างวิ่ง -> ยกเลิก
      if (dgElapsed(now) > 60.0f) dgFinish(now);
      break;
    default: break;
  }
}
void uiSpeedMaxReset() { zSpdReset(); }                                // แอปสั่งล้างความเร็วสูงสุด (C x)
float uiSpeedMax() { return g_dgMax; }
void uiDragTap() { dgTapAct(); }                                       // แอปมือถือสั่ง ARM / ยกเลิก / ล้างผล (เรียกจาก loop() เท่านั้น)
void uiDragGet(UiDrag& o) {                                            // ให้แอปแสดงหน้า DRAG เหมือนที่เกจ
  const uint32_t now = millis();
  o.st = dgState; o.gps = dgGood; o.el = dgElapsed(now); o.dist = dgDistance(now);
  for (int i = 0; i < 4; i++) o.res[i] = dgRes[i];
  o.trap = dgTrap; o.best = dgBest;
}

// ---------- ตัวเลข ----------
static void dgNum(char* b, size_t n, float v, bool two) {
  if (v < 0) snprintf(b, n, "--.--");
  else if (v >= 100.0f) snprintf(b, n, "%.0f", v);
  else if (v >= 10.0f) snprintf(b, n, "%.2f", v);
  else snprintf(b, n, "%.2f", v);
}
static void dragFmt(uint8_t id, char* b, size_t n) {
  const uint32_t now = millis();
  switch (id) {
    case RK_DSPD:  fmtSpeed(b, n); break;
    case RK_DTIME: { const float e = dgElapsed(now); if (e >= 100.0f) snprintf(b, n, "%.0f", e); else snprintf(b, n, "%.2f", e); } break;
    case RK_DDIST: if (dgState == DG_DONE && dgTrap > 0) snprintf(b, n, "%d", (int)(dgTrap + 0.5f)); else snprintf(b, n, "%d", (int)(dgDistance(now) + 0.5f)); break;
    case RK_DSAT:  if (gpsSeen()) snprintf(b, n, "%d", (int)gpsSats()); else snprintf(b, n, "--"); break;
    case RK_DS1: case RK_DS2: case RK_DS3: case RK_DS4: dgNum(b, n, dgRes[id - RK_DS1], false); break;
    case RK_DBEST: dgNum(b, n, dgBest, false); break;
    case RK_DMAX:  if (g_dgMax >= 0.5f) snprintf(b, n, "%d", (int)(g_dgMax + 0.5f)); else snprintf(b, n, "--"); break;
    default: snprintf(b, n, "--");
  }
}
static uint16_t dragCol(uint8_t id, uint16_t base) {
  const uint16_t grn = g_themeDay ? rgb565(8, 128, 60) : rgb565(44, 245, 138), dim = g_themeDay ? rgb565(150, 158, 172) : rgb565(98, 104, 116);
  switch (id) {
    case RK_DSPD:  return D.hasSpeed ? base : C_DIM;
    case RK_DTIME: return dgState == DG_DONE ? (dgRes[3] >= 0 ? grn : base) : (dgState == DG_RUN ? base : dim);
    case RK_DDIST: return dgState == DG_DONE && dgTrap > 0 ? grn : base;
    case RK_DS1: case RK_DS2: case RK_DS3: case RK_DS4: return dgRes[id - RK_DS1] >= 0 ? grn : dim;
    case RK_DSAT:  return C_DIM;
    case RK_DMAX:  return g_dgMax >= 0.5f ? (g_themeDay ? rgb565(168, 124, 0) : K_YEL) : dim;   // MAX สีเหลืองตามภาพต้นแบบ
    default: return base;
  }
}

// ---------- วาดหน้า ----------
constexpr int R4_ST_X = 58, R4_ST_Y = 3, R4_ST_W = 178, R4_ST_H = 18;       // แถบสถานะ  (ต้องตรงกับ ST ใน tools/build_r4_bg.py)
constexpr int R4_LB_X = 12, R4_LB_Y = 134, R4_LB_W = 72, R4_LB_H = 16;      // ป้ายแถวระยะ
constexpr int R4_UN_X = 142, R4_UN_Y = 134, R4_UN_W = 48, R4_UN_H = 16;     // หน่วยแถวระยะ
constexpr int R4_BX = 198, R4_BY = 138, R4_BW = 108, R4_BH = 10;            // รางแถบระยะ
static uint8_t  r4St = 255, r4Lb = 255;                                      // แผ่นป้ายที่วางอยู่ ; 255 = ยังไม่วาด
static int      r4BarPx = -1;
static uint16_t r4Dot = 0;
static void r4Strip(int x, int y, int w, int h, const uint16_t* img) {
  tft.setSwapBytes(true);
  for (int j = 0; j < h; j++) tft.pushImage(x, y + j, w, 1, img + j * w);
  tft.setSwapBytes(false);
}
static void r4Bar(float frac, bool done) {                                    // แถบระยะ : แคปซูลเติมจากซ้าย anti-alias
  const float fw = rClamp(frac, 0.0f, 1.0f) * R4_BW;
  const int px = (int)(fw * 4.0f + 0.5f);
  if (px == r4BarPx) return;
  r4BarPx = px;
  uint16_t* buf = (uint16_t*)malloc((size_t)R4_BW * R4_BH * sizeof(uint16_t));
  if (!buf) return;
  xBgCopy(R4_BX, R4_BY, R4_BW, R4_BH, buf);
  if (fw >= 1.0f) {
    const float rr = R4_BH * 0.5f, x1 = fmaxf(fw - rr, rr);
    float fr, fg, fb;
    if (done) { fr = g_themeDay ? 8 : 44; fg = g_themeDay ? 150 : 215; fb = g_themeDay ? 70 : 100; }
    else      { fr = g_themeDay ? 0 : 45; fg = g_themeDay ? 105 : 160; fb = g_themeDay ? 200 : 255; }
    for (int j = 0; j < R4_BH; j++)
      for (int i = 0; i < R4_BW; i++) {
        const float cx = i + 0.5f, cy = j + 0.5f - rr;
        const float qx = cx < rr ? rr : (cx > x1 ? x1 : cx);
        const float dist = sqrtf((cx - qx) * (cx - qx) + cy * cy);
        const float cov = rSat(rr + 0.5f - dist) * (cx <= fw + 0.5f ? 1.0f : 0.0f);
        if (cov <= 0.0f) continue;
        uint16_t& d = buf[j * R4_BW + i];
        float br, bg, bb; rUnpack(d, br, bg, bb);
        d = rPack(br + cov * (fr - br), bg + cov * (fg - bg), bb + cov * (fb - bb));
      }
  }
  rPush(R4_BX, R4_BY, R4_BW, R4_BH, buf);
  free(buf);
}
static void r4Update(uint32_t now);
static void r4Enter() {
  xBgShow(g_themeDay ? bg_r4d : bg_r4);
  rvN = 0;
  rvAddA(DF_D33, 114.0f, 98, 2, RK_DSPD, 3, C_TXT);            // ความเร็ว (เล็กกว่าเวลา)
  rv[rvN - 1].trimBot = 8;                                     // กล่องล้างไม่ลงไปทับแถว MAX ที่อยู่ใต้ (ตัวเลขไม่มีหาง)
  rvAddA(DF_D9, 64.0f, 117, 2, RK_DMAX, 3, K_YEL);             // MAX ความเร็วสูงสุด (ป้าย MAX / km/h อยู่ในภาพพื้นหลัง)
  rvAddA(DF_D43, 308.0f, 98, 2, RK_DTIME, 5, C_TXT);           // เวลา (ตัวใหญ่สุด)
  rv[rvN - 1].boxPx = 184;                                     // "12.80" กว้างราว 178 px : ไม่ให้กล่องล้างล้ำไปทับช่องความเร็ว
  rvAddA(DF_D9, 288.0f, 117, 2, RK_DBEST, 5, C_TXT);           // ดีที่สุด
  rvAddA(DF_D13, 138.0f, 150, 2, RK_DDIST, 4, C_TXT);          // ระยะ (m) / ความเร็วท้าย (km/h)
  rvAddA(DF_D9, 312.0f, 17, 2, RK_DSAT, 2, C_DIM);             // จำนวนดาว GPS
  rvAddA(DF_D13, 14.0f, 209, 0, RK_DS1, 5, C_TXT);             // 0-60
  rvAddA(DF_D13, 92.0f, 209, 0, RK_DS2, 5, C_TXT);             // 0-100
  rvAddA(DF_D13, 170.0f, 209, 0, RK_DS3, 5, C_TXT);            // 201 m
  rvAddA(DF_D13, 248.0f, 209, 0, RK_DS4, 5, C_TXT);            // 402 m
  r4St = r4Lb = 255; r4BarPx = -1; r4Dot = 0;
  r4Update(millis());
  rvUpdate(true);
}
static void r4Update(uint32_t now) {
  const uint8_t st = (dgState == DG_IDLE && !dgGood) ? 0 : (uint8_t)(dgState + 1);
  if (st != r4St) { r4St = st; r4Strip(R4_ST_X, R4_ST_Y, R4_ST_W, R4_ST_H, (g_themeDay ? r4d_st : r4_st)[st]); }
  const uint8_t lb = (dgState == DG_DONE && dgTrap > 0) ? 1 : 0;
  if (lb != r4Lb) {
    r4Lb = lb;
    r4Strip(R4_LB_X, R4_LB_Y, R4_LB_W, R4_LB_H, (g_themeDay ? r4d_lb : r4_lb)[lb]);
    r4Strip(R4_UN_X, R4_UN_Y, R4_UN_W, R4_UN_H, (g_themeDay ? r4d_un : r4_un)[lb]);
  }
  const uint16_t dot = dgGood ? rgb565(44, 245, 100) : (gpsSeen() ? rgb565(255, 174, 5) : rgb565(255, 60, 60));
  if (dot != r4Dot) { r4Dot = dot; tft.fillCircle(240, 12, 4, dot); }
  r4Bar(dgDistance(now) / DG_QUARTER, dgState == DG_DONE && dgRes[3] >= 0);
  rvUpdate();
}
// แตะที่ไหนก็ได้ในหน้า R4 = รีเซ็ต MAX ความเร็ว + ARM / ยกเลิก / ล้างผล (ทำพร้อมกัน)
static bool r4Tap(int, int) { zSpdReset(); dgTapAct(); return true; }
