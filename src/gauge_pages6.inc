// ============================================================
//  PAGE R5 - R12 : หน้าเกจพื้นหลังธงหมากรุก (ใช้ภาพ bg_flag.h / bg_flagd.h ร่วมกันทุกหน้า = ไม่เพิ่มภาพในแฟลช)
//   ส่วนคงที่ (วงแหวน แถบ ขีด การ์ด ป้าย) วาดด้วยโค้ดแบบ anti-alias ต่อพิกเซลทับภาพธง  (ระบบ "ฉาก" zp[] ด้านล่าง)
//   ส่วนที่ขยับ (เข็ม วงแหวนที่เต็มตามค่า ช่อง RPM) แก้ค่าในฉากแล้ววาดซ้ำเฉพาะกรอบที่เปลี่ยน ; ตัวเลขสดใช้ rv[] เดิมของ R1-R3
//   พิกัดออกแบบเป็นหน่วย "ภาพ 1280x960" (หาร 4 = พิกเซลจอ 320x240) เพื่อให้ตรงกับภาพตัวอย่าง
//   ไฟล์นี้ถูก #include จาก ui.cpp ต่อจาก gauge_pages5.inc (ใช้ xBgCopy / rvAdd / rvUpdate / hpBlend / hpShiftFlash)
//   หน้า : R5 หน้าปัดความเร็ว 0-200 | R6 RPM ใหญ่+shift-light | R7 วงแหวน AFR/RPM | R8 ความเร็วยักษ์ | R9 เกจครึ่งวง RPM
//          R10 วงแหวน 3 วง+ความเร็ว | R11 ค่าพีค (แตะ = รีเซ็ตพีค) | R12 ข้อมูลรวม 12 ช่อง
// ============================================================
#include "z_font.h"
#include "bg_flag.h"
#include "bg_flagd.h"

constexpr float ZU = 0.25f;                                  // หน่วยออกแบบ -> พิกเซลจอ
constexpr uint16_t Z_BL = rgb565(47, 140, 255), Z_GR = rgb565(50, 200, 90), Z_YL = rgb565(255, 196, 30), Z_OR = rgb565(255, 130, 30), Z_RD = rgb565(232, 24, 42);

// ---------- สีตามโหมดกลางคืน/กลางวัน ----------
static inline uint16_t zLab() { return g_themeDay ? rgb565(140, 88, 0) : rgb565(255, 226, 0); }          // ป้ายชื่อ (เหลือง)
static inline uint16_t zSub() { return g_themeDay ? rgb565(70, 78, 92) : rgb565(170, 170, 170); }        // หน่วย / ตัวรอง
static inline uint16_t zRule() { return g_themeDay ? rgb565(120, 126, 138) : rgb565(78, 78, 78); }       // เส้นคั่น
static inline uint16_t zTrack() { return g_themeDay ? rgb565(200, 206, 216) : rgb565(55, 55, 58); }      // รางวงแหวน
static inline uint16_t zDimC(uint16_t c) { return g_themeDay ? hpBlend(c, rgb565(235, 238, 244), 26) : hpBlend(c, 0, 26); }   // สีช่องที่ยังไม่ติด
static uint16_t zRpmCol(float rpm) { return rpm < 5000 ? Z_BL : (rpm < 7000 ? Z_GR : (rpm < RPM_REDLINE - 500 ? Z_YL : (rpm < RPM_REDLINE ? Z_OR : Z_RD))); }
static uint16_t zAfrCol(float a) { return a < 1.0f ? zTrack() : (a < 12.5f ? Z_RD : (a < 13.5f ? Z_YL : (a <= 15.5f ? Z_GR : Z_BL))); }

// ============================================================
//  ระบบ "ฉาก" : รายการรูปทรง วาดทับพื้นหลังธงตามลำดับ
// ============================================================
enum { ZT_ARC, ZT_RR, ZT_LINE, ZT_DISC, ZT_POLY, ZT_TEXT };
struct ZPrim {
  uint8_t t, al, n; uint16_t col;                 // al = ความทึบ 0..32 ; n = ความทึบเดิม(ARC) / จำนวนจุด(POLY) / การจัดชิด(TEXT)
  float a, b, c, d, e, f, g, h;
  const NumFont* fn; int (*ix)(char); char s[16]; int16_t base;
};
constexpr int ZMAX = 64;                          // รูปทรงสูงสุดต่อหน้า (R5 ใช้มากสุด ~55) ; RAM ~4.3 KB
static ZPrim zp[ZMAX];
static int zpN = 0;
struct ZBox { int x0, y0, x1, y1; };              // x1,y1 ไม่รวม
static ZBox zbc[ZMAX]; static bool zbv[ZMAX];     // แคชกรอบของรูปทรง (คำนวณใหม่เมื่อรูปร่างเปลี่ยน) : ไม่ต้องคำนวณกรอบทุกรูปทรงซ้ำทุกครั้งที่วาดซ้ำ

static int zNew(uint8_t t, uint16_t col, uint8_t al) {
  if (zpN >= ZMAX) return ZMAX - 1;
  ZPrim& p = zp[zpN]; memset(&p, 0, sizeof p);
  p.t = t; p.col = col; p.al = al; p.n = al; zbv[zpN] = false;
  return zpN++;
}
static int zArc(float cx, float cy, float r0, float r1, float t0, float t1, uint16_t col, uint8_t al = 32) {      // มุม : องศาตามเข็มจากบน
  const int i = zNew(ZT_ARC, col, al); ZPrim& p = zp[i];
  p.a = cx * ZU; p.b = cy * ZU; p.c = r0 * ZU; p.d = r1 * ZU; p.e = t0; p.f = t1;
  return i;
}
static int zRR(float x, float y, float w, float h, float r, float sw, uint16_t col, uint8_t al = 32) {              // sw = ความหนาเส้นขอบ px ; 0 = ทึบ
  const int i = zNew(ZT_RR, col, al); ZPrim& p = zp[i];
  p.a = x * ZU; p.b = y * ZU; p.c = w * ZU; p.d = h * ZU; p.e = r * ZU; p.f = sw;
  return i;
}
static int zLine(float x0, float y0, float x1, float y1, float wpx, uint16_t col, uint8_t al = 32) {
  const int i = zNew(ZT_LINE, col, al); ZPrim& p = zp[i];
  p.a = x0 * ZU; p.b = y0 * ZU; p.c = x1 * ZU; p.d = y1 * ZU; p.e = wpx;
  return i;
}
static int zDisc(float cx, float cy, float r, uint16_t col, uint8_t al = 32) {
  const int i = zNew(ZT_DISC, col, al); ZPrim& p = zp[i];
  p.a = cx * ZU; p.b = cy * ZU; p.c = r * ZU;
  return i;
}
static void zPolyPts(int i, const float* px, const float* py, int n) {          // พิกัดเป็นพิกเซลจอ ; จัดทิศให้ภายในเป็นบวก
  ZPrim& p = zp[i]; float* q = &p.a; p.n = (uint8_t)n; zbv[i] = false;
  float area = 0;
  for (int k = 0; k < n; k++) { const int m = (k + 1) % n; area += px[k] * py[m] - px[m] * py[k]; }
  p.base = area >= 0 ? 1 : -1;
  for (int k = 0; k < n; k++) { q[2 * k] = px[k]; q[2 * k + 1] = py[k]; }
}
static int zPoly(int n, const float* pxu, const float* pyu, uint16_t col, uint8_t al = 32) {
  const int i = zNew(ZT_POLY, col, al);
  float px[4], py[4];
  for (int k = 0; k < n; k++) { px[k] = pxu[k] * ZU; py[k] = pyu[k] * ZU; }
  zPolyPts(i, px, py, n);
  return i;
}
static int zPolyPx(int n, const float* px, const float* py, uint16_t col, uint8_t al = 32) {   // พิกัดเป็นพิกเซลจอ
  const int i = zNew(ZT_POLY, col, al); zPolyPts(i, px, py, n); return i;
}
static int zTxt(const NumFont& f, int (*ix)(char), const char* s, float xpx, int basepx, uint8_t al, uint16_t col) {
  const int i = zNew(ZT_TEXT, col, 32); ZPrim& p = zp[i];
  p.fn = &f; p.ix = ix; p.a = xpx; p.base = (int16_t)basepx; p.n = al;
  strncpy(p.s, s, sizeof p.s - 1);
  return i;
}
static float zCapOf(const NumFont& f) { return &f == &ZF_ZL6 ? 6.0f : (&f == &ZF_ZL7 ? 7.5f : (&f == &ZF_ZL9 ? 9.0f : (float)f.asc)); }
static const NumFont& zLabFont(float em) { return em <= 38 ? ZF_ZL6 : (em <= 48 ? ZF_ZL7 : ZF_ZL9); }
// ป้ายตัวอักษรคงที่ : (x,y กึ่งกลางแนวตั้ง) หน่วยออกแบบ ; al 0 ซ้าย 1 กลาง 2 ขวา
static void zLabel(const char* s, float xu, float ymid, float em, uint16_t col, uint8_t al = 0) {
  const NumFont& f = zLabFont(em);
  zTxt(f, zlIdx, s, xu * ZU, (int)lroundf(ymid * ZU + zCapOf(f) * 0.5f), al, col);
}
// ตัวเลขสด (ผ่าน rv[]) : ymid = กึ่งกลางแนวตั้งของตัวเลข
static void zNum(uint8_t id, const NumFont& f, int (*ix)(char), float xu, float ymid, uint8_t al, uint8_t maxCh, uint16_t col) {
  rvAdd(f, xu * ZU, (int)lroundf(ymid * ZU + zCapOf(f) * 0.5f), al, id, maxCh, col);
  if (rvN > 0) rv[rvN - 1].ix = ix;
}
static void zNumD(uint8_t id, const NumFont& f, float xu, float ymid, uint8_t al, uint8_t maxCh, uint16_t col) { zNum(id, f, zfIdx, xu, ymid, al, maxCh, col); }
static void zNumL(uint8_t id, const NumFont& f, float xu, float ymid, uint8_t al, uint8_t maxCh, uint16_t col) { zNum(id, f, zlIdx, xu, ymid, al, maxCh, col); }

// ---------- กรอบของรูปทรง ----------
static void zArcWedgeBox(const ZPrim& p, float ta, float tb, ZBox& b) {
  float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
  auto add = [&](float t, float r) {
    const float a = t * (float)DEG_TO_RAD, x = p.a + r * sinf(a), y = p.b - r * cosf(a);
    x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y);
  };
  for (float t = ta; t < tb; t += 6.0f) { add(t, p.c); add(t, p.d); }
  add(tb, p.c); add(tb, p.d);
  b.x0 = (int)floorf(x0) - 2; b.y0 = (int)floorf(y0) - 2; b.x1 = (int)ceilf(x1) + 3; b.y1 = (int)ceilf(y1) + 3;
}
static void zBoxOf(int i, ZBox& b) {
  const ZPrim& p = zp[i];
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  switch (p.t) {
    case ZT_ARC: zArcWedgeBox(p, p.e, p.f, b); return;
    case ZT_RR: x0 = p.a; y0 = p.b; x1 = p.a + p.c; y1 = p.b + p.d; break;
    case ZT_LINE: { const float m = p.e * 0.5f + 1; x0 = min(p.a, p.c) - m; x1 = max(p.a, p.c) + m; y0 = min(p.b, p.d) - m; y1 = max(p.b, p.d) + m; } break;
    case ZT_DISC: x0 = p.a - p.c; x1 = p.a + p.c; y0 = p.b - p.c; y1 = p.b + p.c; break;
    case ZT_POLY: {
      const float* q = &p.a; x0 = x1 = q[0]; y0 = y1 = q[1];
      for (int k = 1; k < p.n; k++) { x0 = min(x0, q[2 * k]); x1 = max(x1, q[2 * k]); y0 = min(y0, q[2 * k + 1]); y1 = max(y1, q[2 * k + 1]); }
    } break;
    case ZT_TEXT: {
      int w4 = 0; NfGlyph g;
      for (const char* s = p.s; *s; s++) { const int gi = p.ix(*s); if (gi < 0) continue; memcpy_P(&g, &p.fn->g[gi], sizeof g); w4 += g.adv; }
      const float wpx = w4 / 4.0f;
      x0 = p.n == 0 ? p.a : (p.n == 1 ? p.a - wpx / 2 : p.a - wpx); x1 = x0 + wpx + 4; x0 -= 4;
      y0 = p.base - p.fn->asc - 3; y1 = p.base + p.fn->asc / 4 + 3;
    } break;
  }
  b.x0 = (int)floorf(x0) - 1; b.y0 = (int)floorf(y0) - 1; b.x1 = (int)ceilf(x1) + 2; b.y1 = (int)ceilf(y1) + 2;
}

// ---------- วาดฉากลงบัฟเฟอร์ (buf มีภาพพื้นหลังอยู่แล้ว) ----------
static inline void zPix(uint16_t& d, uint16_t col, float cov, uint8_t al) {
  const int a = (int)(cov * al + 0.5f);
  if (a <= 0) return;
  d = a >= 32 ? col : hpBlend(d, col, (uint8_t)a);
}
static void zRenderInto(int X0, int Y0, int W, int H, uint16_t* buf) {   // (ประกาศไว้ใน gauge_pages4.inc)
  const int X1 = X0 + W, Y1 = Y0 + H;
  for (int i = 0; i < zpN; i++) {
    const ZPrim& p = zp[i];
    if (!p.al) continue;
    if (!zbv[i]) { zBoxOf(i, zbc[i]); zbv[i] = true; }
    const ZBox& bb = zbc[i];
    const int x0 = max(bb.x0, X0), y0 = max(bb.y0, Y0), x1 = min(bb.x1, X1), y1 = min(bb.y1, Y1);
    if (x0 >= x1 || y0 >= y1) continue;
    switch (p.t) {
      case ZT_ARC: {
        const float r0 = p.c, r1 = p.d, span = p.f - p.e, gap = 360.0f - span;
        const float lo2 = (r0 - 1) * (r0 - 1), hi2 = (r1 + 1) * (r1 + 1);
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const float dx = x + 0.5f - p.a, dy = y + 0.5f - p.b, d2 = dx * dx + dy * dy;
            if (d2 < lo2 || d2 > hi2) continue;
            const float rho = sqrtf(d2);
            float cov = rSat(rho - r0 + 0.5f) * rSat(r1 - rho + 0.5f);
            if (cov <= 0) continue;
            if (span < 359.0f) {
              float u = atan2f(dx, -dy) * 57.29578f - p.e;
              u = fmodf(u, 360.0f); if (u < 0) u += 360.0f;
              float e0 = u, e1 = span - u;
              if (u > span) { if (u - span >= gap * 0.5f) { e0 = u - 360.0f; e1 = 1e3f; } }
              cov *= rSat(e0 * rho * 0.0174533f + 0.5f) * rSat(e1 * rho * 0.0174533f + 0.5f);
            }
            zPix(buf[(y - Y0) * W + (x - X0)], p.col, cov, p.al);
          }
      } break;
      case ZT_RR: {
        const float hw = p.c * 0.5f, hh = p.d * 0.5f, cx = p.a + hw, cy = p.b + hh, r = min(p.e, min(hw, hh));
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const float qx = fabsf(x + 0.5f - cx) - (hw - r), qy = fabsf(y + 0.5f - cy) - (hh - r);
            const float mx = max(qx, 0.0f), my = max(qy, 0.0f);
            const float d = sqrtf(mx * mx + my * my) + min(max(qx, qy), 0.0f) - r;
            float cov = rSat(0.5f - d);
            if (p.f > 0) cov *= rSat(d + p.f + 0.5f);
            if (cov > 0) zPix(buf[(y - Y0) * W + (x - X0)], p.col, cov, p.al);
          }
      } break;
      case ZT_LINE: {
        const float vx = p.c - p.a, vy = p.d - p.b, L2 = vx * vx + vy * vy, hw = p.e * 0.5f;
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const float px = x + 0.5f - p.a, py = y + 0.5f - p.b;
            float t = L2 > 0 ? (px * vx + py * vy) / L2 : 0; t = rSat(t);
            const float ex = px - t * vx, ey = py - t * vy;
            const float cov = rSat(hw - sqrtf(ex * ex + ey * ey) + 0.5f);
            if (cov > 0) zPix(buf[(y - Y0) * W + (x - X0)], p.col, cov, p.al);
          }
      } break;
      case ZT_DISC: {
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const float dx = x + 0.5f - p.a, dy = y + 0.5f - p.b;
            const float cov = rSat(p.c - sqrtf(dx * dx + dy * dy) + 0.5f);
            if (cov > 0) zPix(buf[(y - Y0) * W + (x - X0)], p.col, cov, p.al);
          }
      } break;
      case ZT_POLY: {
        const float* q = &p.a; const int n = p.n; const float sg = (float)p.base;
        for (int y = y0; y < y1; y++)
          for (int x = x0; x < x1; x++) {
            const float px = x + 0.5f, py = y + 0.5f;
            float dmin = 1e9f;
            for (int k = 0; k < n; k++) {
              const int m = (k + 1) % n;
              const float ex = q[2 * m] - q[2 * k], ey = q[2 * m + 1] - q[2 * k + 1], L = sqrtf(ex * ex + ey * ey);
              if (L < 1e-4f) continue;
              dmin = min(dmin, sg * (ex * (py - q[2 * k + 1]) - ey * (px - q[2 * k])) / L);
            }
            const float cov = rSat(dmin + 0.5f);
            if (cov > 0) zPix(buf[(y - Y0) * W + (x - X0)], p.col, cov, p.al);
          }
      } break;
      case ZT_TEXT: {
        const NumFont& f = *p.fn; NfGlyph g; int w4 = 0;
        for (const char* s = p.s; *s; s++) { const int gi = p.ix(*s); if (gi < 0) continue; memcpy_P(&g, &f.g[gi], sizeof g); w4 += g.adv; }
        const int axq = (int)lroundf(p.a * 4.0f);
        int pen = p.n == 0 ? axq : (p.n == 1 ? axq - w4 / 2 : axq - w4);
        for (const char* s = p.s; *s; s++) {
          const int gi = p.ix(*s); if (gi < 0) continue;
          memcpy_P(&g, &f.g[gi], sizeof g);
          const int nb = (g.w + 1) / 2, gx = ((pen + 2) >> 2) + g.xo, gy = p.base + g.yo;
          for (int j = 0; j < g.h; j++) {
            const int py = gy + j; if (py < y0 || py >= y1) continue;
            for (int k = 0; k < g.w; k++) {
              const int px = gx + k; if (px < x0 || px >= x1) continue;
              const uint8_t b = pgm_read_byte(f.bmp + g.off + j * nb + (k >> 1));
              const uint8_t a = (k & 1) ? (b & 15) : (b >> 4);
              if (!a) continue;
              uint16_t& d = buf[(py - Y0) * W + (px - X0)];
              d = a >= 15 ? p.col : hpBlend(d, p.col, (uint8_t)((a * 32 + 7) / 15));
            }
          }
          pen += g.adv;
        }
      } break;
    }
  }
}

// ---------- วาดซ้ำเฉพาะกรอบ ----------
static bool g_zDirty = false;                      // มีการวาดฉากซ้ำ -> ตัวเลขสดที่อยู่ในกรอบอาจถูกทับ ต้องวาดใหม่
constexpr int ZDR_MAX = 12;                        // จำรายการกรอบที่วาดซ้ำ : วาดตัวเลขใหม่เฉพาะตัวที่ถูกทับจริง (เดิมวาดทุกตัวรวมเลขความเร็วยักษ์ ~28,000 พิกเซลทุกเฟรม -> หน่วง)
static ZBox g_zDr[ZDR_MAX]; static int g_zDrN = 0; static bool g_zDrAll = false;
static void zRepaint(int x0, int y0, int x1, int y1) {
  g_zDirty = true;
  x0 = max(x0, 0); y0 = max(y0, 0); x1 = min(x1, (int)SCREEN_W); y1 = min(y1, (int)SCREEN_H);
  const int w = x1 - x0, h = y1 - y0;
  if (w <= 0 || h <= 0) return;
  if (g_zDrN < ZDR_MAX) g_zDr[g_zDrN++] = ZBox{x0, y0, x1, y1}; else g_zDrAll = true;
  uint16_t* buf = (uint16_t*)malloc((size_t)w * h * sizeof(uint16_t));
  if (!buf) return;
  xBgCopy(x0, y0, w, h, buf);                      // = ภาพพื้นหลัง + ฉากทั้งหมด (g_zScene)
  rPush(x0, y0, w, h, buf);
  free(buf);
}
static void zRepaintBox(const ZBox& b) { zRepaint(b.x0, b.y0, b.x1, b.y1); }
static void zPaintAll() { for (int y = 0; y < SCREEN_H; y += 8) zRepaint(0, y, SCREEN_W, y + 8); }
// กล่องล้างของตัวเลขสด (สูตรเดียวกับ rvDraw ; ไม่ขึ้นกับข้อความ)
static void zRvBox(const RVal& v, int& bx, int& by, int& bw, int& bh) {
  const NumFont& f = *v.f; NfGlyph g; memcpy_P(&g, &f.g[0], sizeof g);
  const int boxW = v.boxPx ? v.boxPx : (g.adv * v.maxCh + 3) / 4 + 8;
  const int axq = (int)lroundf(v.ax * 4.0f);
  bh = f.asc + 3 + f.asc / 4 + 2; by = v.base - f.asc - 3; bw = boxW;
  if (v.al == 0) bx = ((axq + 2) >> 2) - 4;
  else if (v.al == 1) bx = ((axq + 2) >> 2) - boxW / 2;
  else bx = ((axq + 2) >> 2) - boxW + 6;
  if (bx < 0) bx = 0;
  if (bx + bw > SCREEN_W) bw = SCREEN_W - bx;
}
static bool zBoxHit(const ZBox& a, const ZBox& b) { return a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0; }
static void zRv() {                                // อัปเดตตัวเลขสด : วาดเฉพาะตัวที่ค่า/สีเปลี่ยน, ถูกฉากที่วาดซ้ำทับ, หรือกล่องซ้อนกับตัวที่ต้องวาด (กล่องล้างทับกันได้)
  char s[16][12]; uint16_t col[16]; bool mk[16], part[16]; ZBox bx[16];
  const int n = rvN < 16 ? rvN : 16;
  for (int i = 0; i < n; i++) {
    RVal& v = rv[i];
    rvFmt(v.id, s[i], sizeof s[i]); col[i] = rvColor(v);
    int x, y, w, h; zRvBox(v, x, y, w, h); bx[i] = ZBox{x, y, x + w, y + h};
    bool hit = false;
    if (g_zDirty) { if (g_zDrAll) hit = true; else for (int k = 0; k < g_zDrN && !hit; k++) hit = zBoxHit(bx[i], g_zDr[k]); }
    const bool txt = v.ok && col[i] == v.lc && strcmp(s[i], v.last) != 0;
    mk[i] = hit || !v.ok || col[i] != v.lc || txt;
    part[i] = txt && !hit;                         // เปลี่ยนแค่ตัวอักษร (สีเดิม ไม่ถูกฉากทับ) -> วาดเฉพาะหลักที่เปลี่ยน
  }
  for (bool ch = true; ch;) {                      // ขยายไปยังตัวที่กล่องซ้อนกับตัวที่ถูกเลือก จนนิ่ง
    ch = false;
    for (int i = 0; i < n; i++) if (!mk[i]) for (int j = 0; j < n; j++) if (mk[j] && zBoxHit(bx[i], bx[j])) { mk[i] = true; part[i] = false; ch = true; break; }
  }
  for (int i = 0; i < n; i++) if (part[i]) for (int j = 0; j < n; j++) if (j != i && zBoxHit(bx[i], bx[j])) { part[i] = false; break; }   // กล่องซ้อนกับตัวอื่น -> วาดทั้งกล่อง
  for (int i = 0; i < n; i++) {
    if (!mk[i]) continue;
    RVal& v = rv[i];
    rvDraw(v, s[i], col[i], part[i] ? v.last : nullptr);
    strncpy(v.last, s[i], sizeof v.last - 1); v.last[sizeof v.last - 1] = 0;
    v.lc = col[i]; v.ok = true;
  }
  g_zDirty = false; g_zDrN = 0; g_zDrAll = false;
}
static void zBegin() { zpN = 0; g_zScene = false; rvN = 0; g_zDrN = 0; g_zDrAll = false; }
static void zShow() { g_xImg = g_themeDay ? bg_flagd : bg_flag; g_bgHook = xBgCopy; g_zScene = true; zPaintAll(); g_zDrN = 0; g_zDrAll = false; }
static void zLeave() { g_zScene = false; xLeave(); }

static void zPrimCol(int i, uint16_t c) {         // เปลี่ยนสี + วาดซ้ำกรอบของรูปทรงนั้น
  if (zp[i].col == c) return;
  zp[i].col = c;
  ZBox b; zBoxOf(i, b); zRepaintBox(b);
}
static void zArcEnd(int i, float t1) {            // ปลายของส่วนโค้งที่ "เต็มตามค่า" ; วาดซ้ำเฉพาะลิ่มที่เปลี่ยน
  ZPrim& p = zp[i];
  const float old = p.f;
  if (fabsf(t1 - old) < 0.05f) return;
  p.f = t1; p.al = t1 > p.e + 0.05f ? p.n : 0; zbv[i] = false;
  ZBox b; zArcWedgeBox(p, min(old, t1), max(old, t1), b); zRepaintBox(b);
}
static void zPolySet(int i, const float* px, const float* py, int n) {   // พิกัดพิกเซลจอ
  ZBox ob; zBoxOf(i, ob);
  zPolyPts(i, px, py, n);
  ZBox nb; zBoxOf(i, nb);
  ob.x0 = min(ob.x0, nb.x0); ob.y0 = min(ob.y0, nb.y0); ob.x1 = max(ob.x1, nb.x1); ob.y1 = max(ob.y1, nb.y1);
  zRepaintBox(ob);
}
static void zCard(float x, float y, float w, float h) {                    // การ์ดกระจก + ขอบ
  zRR(x, y, w, h, 28, 0, g_themeDay ? rgb565(255, 255, 255) : (uint16_t)0, g_themeDay ? 25 : 23);
  zRR(x, y, w, h, 28, 1.0f, g_themeDay ? rgb565(90, 96, 108) : rgb565(120, 120, 120), 32);
}
static void zRuleLine(float x0, float x1, float y) { zLine(x0, y, x1, y, 1.0f, zRule()); }
// หน้า R5-R10 : แตะที่ป้าย "MAX xxx" (ความเร็วสูงสุด) = รีเซ็ตเฉพาะความเร็วสูงสุด ; แตะที่อื่นไม่ทำอะไร (ปัดซ้าย-ขวาเปลี่ยนหน้า)
static bool zTap(int x, int y) {
  for (int i = 0; i < rvN; i++) {
    if (rv[i].id != RK_PKSL) continue;
    int bx, by, bw, bh; zRvBox(rv[i], bx, by, bw, bh);
    if (x >= bx - 12 && x < bx + bw + 12 && y >= by - 12 && y < by + bh + 12) { zSpdReset(); break; }   // เผื่อขอบ 12 px ให้นิ้วแตะง่าย
  }
  return true;
}

// ============================================================
//  R5 : หน้าปัดความเร็ว 0-200 km/h
// ============================================================
constexpr float R5_CX = 640, R5_CY = 480, R5_RO = 430, R5_RI = 362.4f;
static int r5Needle = 0; static float r5V = -1;
static void r5Tri(float v, float* px, float* py) {
  const float th = (-120.0f + rClamp(v, 0, 200) * 1.2f) * (float)DEG_TO_RAD, s = sinf(th), c = cosf(th);
  const float cx = R5_CX * ZU, cy = R5_CY * ZU, rt = 425 * ZU, rb = 352 * ZU, hw = 2.7f;
  px[0] = cx + rt * s; py[0] = cy - rt * c;
  px[1] = cx + rb * s + hw * c; py[1] = cy - rb * c + hw * s;
  px[2] = cx + rb * s - hw * c; py[2] = cy - rb * c - hw * s;
}
static void r5Update(uint32_t now);
static void r5Enter() {
  zBegin();
  const bool dy = g_themeDay;
  zArc(R5_CX, R5_CY, R5_RI, R5_RO, -120, 120, dy ? rgb565(48, 54, 66) : rgb565(244, 244, 244));
  zArc(R5_CX, R5_CY, R5_RI, R5_RO, 96, 120, Z_RD);
  zDisc(R5_CX, R5_CY, 356.5f, rgb565(8, 8, 8));
  zDisc(R5_CX, R5_CY, 344.3f, dy ? rgb565(236, 240, 246) : rgb565(27, 27, 29));
  for (int i = 0; i <= 20; i++) {
    const float th = (-120.0f + i * 12.0f) * (float)DEG_TO_RAD, s = sinf(th), c = cosf(th), r0 = (i % 2 == 0) ? R5_RI : 384.2f;
    zLine(R5_CX + r0 * s, R5_CY - r0 * c, R5_CX + R5_RO * s, R5_CY - R5_RO * c, (i % 2 == 0) ? 2.0f : 0.9f, dy ? rgb565(214, 218, 226) : rgb565(10, 10, 10));
    if (i % 2 == 0) { char t[5]; snprintf(t, sizeof t, "%d", i * 10); zLabel(t, R5_CX + 316.5f * s, R5_CY - 316.5f * c, 31, dy ? rgb565(30, 36, 48) : rgb565(240, 240, 240), 1); }
  }
  zLabel("km/h", 622, 589, 48, dy ? rgb565(70, 78, 92) : rgb565(200, 200, 200), 2);
  zLabel("RPM", 622, 776, 38, dy ? rgb565(70, 78, 92) : rgb565(170, 170, 170), 2);
  zLine(435, 631, 845, 631, 1.25f, dy ? rgb565(30, 36, 48) : rgb565(245, 245, 245));
  static const char* const LL[3] = {"TPS %", "AFR", "IAT ^C"}; static const char* const RL[3] = {"ECT ^C", "MAP kPa", "BAT V"};
  for (int i = 0; i < 3; i++) {
    const float y = 70.0f + i * 300.0f;
    zLabel(LL[i], 40, y + 28, 36, zLab(), 0); zRuleLine(30, 190, y + 205);
    zLabel(RL[i], 1105, y + 28, 36, zLab(), 0); zRuleLine(1095, 1262, y + 205);
  }
  float px[3], py[3]; r5Tri(0, px, py);
  r5Needle = zPolyPx(3, px, py, Z_RD); r5V = 0;
  zNumD(RK_SPD, ZF_ZI44, 640, 432, 1, 3, C_TXT);
  zNumD(RK_RPM, ZF_ZI14, 640, 704, 1, 6, C_TXT);
  zNumL(RK_PKSL, ZF_ZL7, 658, 589, 0, 9, zLab());
  zNumL(RK_PKRL, ZF_ZL7, 658, 776, 0, 10, zLab());
  zNumD(RK_TPS, ZF_ZI14, 40, 198, 0, 3, C_TXT);
  zNumD(RK_AFR, ZF_ZI14, 40, 498, 0, 4, C_TXT);
  zNumD(RK_IAT, ZF_ZI14, 40, 798, 0, 3, C_TXT);
  zNumD(RK_ECT, ZF_ZI14, 1255, 198, 2, 3, C_TXT);
  zNumD(RK_MAP, ZF_ZI14, 1255, 498, 2, 3, C_TXT);
  zNumD(RK_BAT, ZF_ZI14, 1255, 798, 2, 4, C_TXT);
  zShow(); rvUpdate(true); g_zDirty = false; r5Update(millis());
}
static void r5Update(uint32_t now) {
  hpShiftFlash(now);
  const float v = D.hasSpeed ? D.speed : 0;
  if (fabsf(v - r5V) > 0.3f) { float px[3], py[3]; r5Tri(v, px, py); zPolySet(r5Needle, px, py, 3); r5V = v; }
  zRv();
}

// ============================================================
//  R6 : RPM ใหญ่ + แถบ shift-light + การ์ด SPD / TPS / AFR
// ============================================================
constexpr int R6_N = 16;
static int r6Seg[R6_N]; static bool r6Lit[R6_N];
static bool r6IsLit(int i, float rpm) { return rpm >= (i + 0.5f) * (RPM_MAX / R6_N) - 1; }
static uint16_t r6Col(int i) { return zRpmCol((i + 0.5f) * (RPM_MAX / R6_N)); }
static void r6Update(uint32_t now);
static void r6Enter() {
  zBegin();
  const float w = (1240.0f - 40.0f - (R6_N - 1) * 8.0f) / R6_N;
  for (int i = 0; i < R6_N; i++) {
    const float xa = 40.0f + i * (w + 8.0f), px[4] = {xa + 16, xa + w + 16, xa + w, xa}, py[4] = {40, 40, 150, 150};
    r6Lit[i] = r6IsLit(i, sRpm);
    r6Seg[i] = zPoly(4, px, py, r6Lit[i] ? r6Col(i) : zDimC(r6Col(i)));
  }
  zLabel("RPM", 625, 590, 46, zSub(), 2);
  static const char* const L[3] = {"SPD km/h", "TPS %", "AFR"};
  for (int i = 0; i < 3; i++) { const float x = 24.0f + i * 418.0f; zCard(x, 690, 392, 240); zLabel(L[i], x + 34, 728, 40, zLab(), 0); }
  zNumD(RK_RPM, ZF_ZU58, 640, 400, 1, 6, C_TXT);
  zNumL(RK_PKRL, ZF_ZL9, 655, 590, 0, 10, zLab());
  zNumD(RK_SPD, ZF_ZI17, 384, 826, 2, 3, C_TXT);
  zNumL(RK_PKSL, ZF_ZL7, 58, 906, 0, 7, zLab());
  zNumD(RK_TPS, ZF_ZI17, 802, 826, 2, 3, C_TXT);
  zNumD(RK_AFR, ZF_ZI17, 1220, 826, 2, 4, C_TXT);
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r6Update(uint32_t now) {
  hpShiftFlash(now);
  for (int i = 0; i < R6_N; i++) {
    const bool l = r6IsLit(i, sRpm);
    if (l != r6Lit[i]) { r6Lit[i] = l; zPrimCol(r6Seg[i], l ? r6Col(i) : zDimC(r6Col(i))); }
  }
  zRv();
}

// ============================================================
//  R7 : วงแหวน AFR / RPM + TPS ECT MAP
// ============================================================
static int r7A, r7R; static uint16_t r7Ac = 0, r7Rc = 0;
static float zAfrFrac(float a) { return rSat((a - 10.0f) / 9.0f); }
static void r7Ring(int i, float frac, uint16_t col) { zPrimCol(i, col); zArcEnd(i, -120.0f + frac * 240.0f); }
static void r7Update(uint32_t now);
static void r7Enter() {
  zBegin();
  zArc(330, 330, 214, 260, -120, 120, zTrack()); r7A = zArc(330, 330, 214, 260, -120, -120 + zAfrFrac(sAfr) * 240, zAfrCol(sAfr));
  zArc(950, 330, 214, 260, -120, 120, zTrack()); r7R = zArc(950, 330, 214, 260, -120, -120 + rSat(sRpm / RPM_MAX) * 240, zRpmCol(sRpm));
  zLabel("AFR", 330, 533, 46, zLab(), 1); zLabel("RPM", 950, 533, 46, zLab(), 1);
  static const char* const L[3] = {"TPS %", "ECT ^C", "MAP kPa"};
  for (int i = 0; i < 3; i++) { const float x = 60.0f + i * 420.0f; zLabel(L[i], x, 718, 40, zLab(), 0); zRuleLine(x, x + 360, 881); }
  zNumD(RK_AFR, ZF_ZI23, 330, 320, 1, 5, C_TXT);
  zNumD(RK_RPM, ZF_ZI20, 950, 320, 1, 6, C_TXT);
  zNumD(RK_TPS, ZF_ZI17, 420, 800, 2, 3, C_TXT);
  zNumD(RK_ECT, ZF_ZI17, 840, 800, 2, 3, C_TXT);
  zNumD(RK_MAP, ZF_ZI17, 1260, 800, 2, 3, C_TXT);
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r7Update(uint32_t now) {
  hpShiftFlash(now);
  r7Ring(r7A, zAfrFrac(sAfr), zAfrCol(sAfr));
  r7Ring(r7R, rSat(sRpm / RPM_MAX), zRpmCol(sRpm));
  zRv();
}

// ============================================================
//  R8 : ความเร็วตัวยักษ์ + แถบ RPM บาง
// ============================================================
constexpr int R8_N = 40;
static int r8Seg[R8_N]; static bool r8Lit[R8_N];
static bool r8IsLit(int i, float rpm) { return rpm >= (i + 0.5f) * (RPM_MAX / R8_N) - 1; }
static uint16_t r8Col(int i) { return zRpmCol((i + 0.5f) * (RPM_MAX / R8_N)); }
static void r8Update(uint32_t now);
static void r8Enter() {
  zBegin();
  for (int i = 0; i < R8_N; i++) {
    r8Lit[i] = r8IsLit(i, sRpm);
    r8Seg[i] = zRR(40.0f + i * 30.0f, 640, 22, 60, 0, 0, r8Lit[i] ? r8Col(i) : zDimC(r8Col(i)));
  }
  zLabel("km/h", 1180, 560, 60, zSub(), 2);
  zLabel("RPM", 40, 733, 34, zLab(), 0);
  static const char* const L[3] = {"TPS %", "AFR", "ECT ^C"};
  for (int i = 0; i < 3; i++) { const float x = 40.0f + i * 410.0f; zLabel(L[i], x, 818, 34, zLab(), 0); zRuleLine(x, x + 360, 926); }
  zNumD(RK_SPD, ZF_ZI91, 640, 330, 1, 3, C_TXT);
  zNumL(RK_PKSL, ZF_ZL9, 60, 560, 0, 9, zLab());
  zNumL(RK_PKRL, ZF_ZL6, 190, 733, 0, 10, zLab());
  zNumD(RK_RPM, ZF_ZI12, 1240, 730, 2, 6, C_TXT);
  zNumD(RK_TPS, ZF_ZI14, 400, 870, 2, 3, C_TXT);
  zNumD(RK_AFR, ZF_ZI14, 810, 870, 2, 5, C_TXT);
  zNumD(RK_ECT, ZF_ZI14, 1220, 870, 2, 3, C_TXT);
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r8Update(uint32_t now) {
  hpShiftFlash(now);
  int lo = R8_N, hi = -1;                           // เปลี่ยนสีช่องที่เปลี่ยนทั้งหมดก่อน แล้ววาดซ้ำแถบ RPM ครั้งเดียว (เดิมวาดซ้ำทีละช่อง สูงสุด 40 ครั้ง/เฟรม)
  for (int i = 0; i < R8_N; i++) {
    const bool l = r8IsLit(i, sRpm);
    if (l != r8Lit[i]) { r8Lit[i] = l; zp[r8Seg[i]].col = l ? r8Col(i) : zDimC(r8Col(i)); if (i < lo) lo = i; if (i > hi) hi = i; }
  }
  if (hi >= lo) { ZBox a, b; zBoxOf(r8Seg[lo], a); zBoxOf(r8Seg[hi], b); zRepaint(a.x0, a.y0, b.x1, b.y1); }
  zRv();
}

// ============================================================
//  R9 : เกจครึ่งวง RPM (แต่ละช่วงสีกวาดขึ้นตามรอบ) + การ์ด SPD / TPS / AFR
// ============================================================
static const float R9_B[5] = {0, 5000, 7500, 8500, 12000};
static const uint16_t R9_C[4] = {Z_BL, Z_GR, Z_YL, Z_RD};
static int r9Lit[4], r9Nd; static float r9V = -1;
static float r9Th(float rpm) { return -90.0f + rClamp(rpm, 0, RPM_MAX) / RPM_MAX * 180.0f; }
static void r9Tri(float rpm, float* px, float* py) {
  const float th = r9Th(rpm) * (float)DEG_TO_RAD, s = sinf(th), c = cosf(th), cx = 160, cy = 140;
  const float rt = 470 * ZU, rb = 300 * ZU, hw = 1.4f;
  px[0] = cx + rt * s; py[0] = cy - rt * c;
  px[1] = cx + rb * s + hw * c; py[1] = cy - rb * c + hw * s;
  px[2] = cx + rb * s - hw * c; py[2] = cy - rb * c - hw * s;
}
static void r9Update(uint32_t now);
static void r9Enter() {
  zBegin();
  const float gp = 0.7f;
  for (int k = 0; k < 4; k++) zArc(640, 560, 380, 470, r9Th(R9_B[k]) + (k ? gp : 0), r9Th(R9_B[k + 1]) - (k < 3 ? gp : 0), zDimC(R9_C[k]));
  for (int k = 0; k < 4; k++) {
    const float t0 = r9Th(R9_B[k]) + (k ? gp : 0), t1 = r9Th(R9_B[k + 1]) - (k < 3 ? gp : 0);
    const float e = rClamp(r9Th(sRpm), t0, t1);
    r9Lit[k] = zArc(640, 560, 380, 470, t0, e, R9_C[k]);
    if (e <= t0 + 0.05f) zp[r9Lit[k]].al = 0;
  }
  for (int i = 0; i <= 12; i++) {
    const float th = r9Th(i * 1000.0f) * (float)DEG_TO_RAD; char t[4]; snprintf(t, sizeof t, "%d", i);
    zLabel(t, 640 + 335 * sinf(th), 560 - 335 * cosf(th), 32, C_TXT, 1);
  }
  zLabel("RPM", 640, 555, 46, zSub(), 1);
  static const char* const L[3] = {"SPD km/h", "TPS %", "AFR"};
  for (int i = 0; i < 3; i++) { const float x = 24.0f + i * 418.0f; zCard(x, 650, 392, 280); zLabel(L[i], x + 34, 688, 40, zLab(), 0); }
  float px[3], py[3]; r9Tri(sRpm, px, py); r9Nd = zPolyPx(3, px, py, g_themeDay ? rgb565(20, 24, 34) : rgb565(255, 255, 255)); r9V = sRpm;
  zNumD(RK_RPM, ZF_ZI30, 640, 450, 1, 6, C_TXT);
  zNumL(RK_PKRL, ZF_ZL9, 640, 610, 1, 10, zLab());
  zNumD(RK_SPD, ZF_ZI20, 384, 800, 2, 3, C_TXT);
  zNumL(RK_PKSL, ZF_ZL7, 58, 900, 0, 7, zLab());
  zNumD(RK_TPS, ZF_ZI20, 802, 800, 2, 3, C_TXT);
  zNumD(RK_AFR, ZF_ZI20, 1220, 800, 2, 5, C_TXT);
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r9Update(uint32_t now) {
  hpShiftFlash(now);
  if (fabsf(sRpm - r9V) > 25.0f) {
    for (int k = 0; k < 4; k++) { ZPrim& p = zp[r9Lit[k]]; zArcEnd(r9Lit[k], rClamp(r9Th(sRpm), p.e, r9Th(R9_B[k + 1]) - (k < 3 ? 0.7f : 0))); }
    float px[3], py[3]; r9Tri(sRpm, px, py); zPolySet(r9Nd, px, py, 3); r9V = sRpm;
  }
  zRv();
}

// ============================================================
//  R10 : วงแหวนเล็ก 3 วง (TPS / AFR / ECT) + ความเร็ว + RPM
// ============================================================
static int r10R[3];
static uint16_t r10Col(int k) { return k == 0 ? Z_BL : (k == 1 ? zAfrCol(sAfr) : Z_OR); }
static float r10Frac(int k) { return k == 0 ? rSat(sTps / 100.0f) : (k == 1 ? zAfrFrac(sAfr) : rSat(sEot / 150.0f)); }
static void r10Update(uint32_t now);
static void r10Enter() {
  zBegin();
  static const char* const L[3] = {"TPS %", "AFR", "ECT ^C"};
  for (int k = 0; k < 3; k++) {
    const float cx = 220.0f + k * 420.0f;
    zArc(cx, 230, 145, 175, -120, 120, zTrack());
    r10R[k] = zArc(cx, 230, 145, 175, -120, -120 + r10Frac(k) * 240, r10Col(k));
    zLabel(L[k], cx, 366, 34, zLab(), 1);
  }
  zLabel("km/h", 620, 735, 44, zSub(), 2);
  zLine(380, 782, 900, 782, 1.0f, g_themeDay ? rgb565(30, 36, 48) : rgb565(245, 245, 245));
  zLabel("RPM", 620, 925, 34, zSub(), 2);
  zNumD(RK_TPS, ZF_ZI12, 220, 220, 1, 3, C_TXT);
  zNumD(RK_AFR, ZF_ZI12, 640, 220, 1, 5, C_TXT);
  zNumD(RK_ECT, ZF_ZI12, 1060, 220, 1, 3, C_TXT);
  zNumD(RK_SPD, ZF_ZI44, 640, 600, 1, 3, C_TXT);
  zNumL(RK_PKSL, ZF_ZL7, 660, 735, 0, 9, zLab());
  zNumD(RK_RPM, ZF_ZI17, 640, 846, 1, 5, C_TXT);
  zNumL(RK_PKRL, ZF_ZL6, 660, 925, 0, 10, zLab());
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r10Update(uint32_t now) {
  hpShiftFlash(now);
  for (int k = 0; k < 3; k++) { zPrimCol(r10R[k], r10Col(k)); zArcEnd(r10R[k], -120.0f + r10Frac(k) * 240.0f); }
  zRv();
}

// ============================================================
//  R11 : ค่าพีค (แตะ = รีเซ็ต)  |  R12 : ข้อมูลรวม 12 ช่อง
// ============================================================
static void r11Enter() {
  zBegin();
  zLabel("PEAK", 40, 54, 48, zSub(), 0);
  static const char* const L[6] = {"MAX RPM", "MAX SPEED km/h", "MAX ECT ^C", "MIN BAT V", "MAX MAP kPa", "MAX IGN ^"};
  static const uint8_t ZID[6] = {RK_PKR, RK_PKS, RK_PKE, RK_MINB, RK_PKM, RK_PKI};
  for (int i = 0; i < 6; i++) {
    const float x = 24.0f + (i % 2) * 630.0f, y = 110.0f + (i / 2) * 270.0f;
    zCard(x, y, 602, 246); zLabel(L[i], x + 36, y + 44, 40, zLab(), 0);
    zNumD(ZID[i], ZF_ZI23, x + 566, y + 160, 2, 6, C_TXT);
  }
  zShow(); rvUpdate(true); g_zDirty = false;
}
static bool r11Tap(int, int) { zPeakReset(); rvUpdate(true); return true; }
static void r11Update(uint32_t now) { hpShiftFlash(now); zRv(); }

static void r12Enter() {
  zBegin();
  static const char* const L[12] = {"RPM", "SPEED km/h", "TPS %", "MAP kPa", "AFR", "ECT ^C", "IAT ^C", "BAT V", "INJ ms", "IGN ^", "FUEL TRIM %", "O2 V"};
  static const uint8_t ZID[12] = {RK_RPM, RK_SPD, RK_TPS, RK_MAP, RK_AFR, RK_ECT, RK_IAT, RK_BAT, RK_INJ2, RK_IGN, RK_STFT, RK_O2};
  static const uint8_t MC[12] = {5, 3, 3, 3, 4, 3, 3, 4, 4, 4, 5, 4};
  for (int i = 0; i < 12; i++) {
    const float x = 40.0f + (i % 4) * 310.0f, y = 40.0f + (i / 4) * 310.0f;
    zLabel(L[i], x, y + 28, 36, zLab(), 0); zRuleLine(x, x + 280, y + 235);
    zNumD(ZID[i], ZF_ZI17, x + 280, y + 140, 2, MC[i], C_TXT);
  }
  zShow(); rvUpdate(true); g_zDirty = false;
}
static void r12Update(uint32_t now) { hpShiftFlash(now); zRv(); }
