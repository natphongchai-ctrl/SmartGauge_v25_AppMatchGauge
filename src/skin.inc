// ============================================================
//  สไตล์หน้า R สำหรับ HOME / GRID / DATA / DTC / SYS / หน้าตั้งค่า
//  พื้นหลังธงหมากรุก + การ์ดมุมโค้งโปร่งแสง + ฟอนต์ Oxanium ขอบเรียบ (ภาษาไทยยังใช้ฟอนต์ไทยเดิม)
//  skBegin() เปิดใช้ ; gotoPage() ปิดให้ทุกครั้งที่เปลี่ยนหน้า
// ============================================================
#include "sk_font.h"
#include "bg_flag.h"
#include "bg_flagd.h"

static bool g_skin = false;
struct SkCard { int16_t x, y, w, h; uint16_t fill, edge; uint8_t al; };
constexpr int SK_MAX = 48;
static SkCard skC[SK_MAX];
static int skN = 0;

static inline uint16_t skMix(uint16_t bg, uint16_t fg, int a) {      // a = 0..32
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL;
  uint32_t f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = ((((f - b) * a) >> 5) + b) & 0x07E0F81FUL;
  return (uint16_t)(r | (r >> 16));
}
static inline uint16_t skEdge() { return g_themeDay ? rgb565(120, 126, 138) : rgb565(92, 92, 98); }

// พื้นหลังของกรอบ (ธง + การ์ด) ลงบัฟเฟอร์ ; ใช้เป็น g_bgHook ให้ข้อความโปร่ง
static void skCompose(int x, int y, int w, int h, uint16_t* buf) {
  const uint16_t* img = g_themeDay ? bg_flagd : bg_flag;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const int px = x + i, py = y + j;
      buf[j * w + i] = (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) ? 0 : pgm_read_word(&img[py * SCREEN_W + px]);
    }
  static const uint8_t CUT[4] = {3, 2, 1, 0};                       // มุมโค้งรัศมี ~4 px
  for (int k = 0; k < skN; k++) {
    const SkCard& c = skC[k];
    const int y0 = max(y, (int)c.y), y1 = min(y + h, c.y + c.h);
    for (int py = y0; py < y1; py++) {
      const int dy = min(py - c.y, c.y + c.h - 1 - py);
      const int cut = (c.h >= 8 && dy < 4) ? CUT[dy] : 0;
      const int lx = c.x + cut, rx = c.x + c.w - 1 - cut;
      for (int px = max(x, lx); px <= min(x + w - 1, rx); px++) {
        uint16_t& d = buf[(py - y) * w + (px - x)];
        const bool border = dy == 0 || px == lx || px == rx || (dy < 4 && (px - lx < (dy == 1 ? 1 : 0) || rx - px < (dy == 1 ? 1 : 0)));
        d = border ? c.edge : skMix(d, c.fill, c.al);
      }
    }
  }
}

static void skShow(int x, int y, int w, int h) {                    // วาดพื้นหลังของกรอบออกจอ (ทีละแถว ไม่กระพริบ)
  static uint16_t line[SCREEN_W];
  if (x < 0) { w += x; x = 0; }
  if (x + w > SCREEN_W) w = SCREEN_W - x;
  tft.setSwapBytes(true);
  for (int j = max(y, 0); j < min(y + h, SCREEN_H); j++) { skCompose(x, j, w, 1, line); tft.pushImage(x, j, w, 1, line); }
  tft.setSwapBytes(false);
}

static void skBegin() { g_skin = true; skN = 0; g_bgHook = skCompose; skShow(0, 0, SCREEN_W, SCREEN_H); }

// ลบการ์ดที่อยู่ในกรอบทั้งหมด แล้ววาดพื้นหลังคืน
static void skWipe(int x, int y, int w, int h) {
  int n = 0;
  for (int i = 0; i < skN; i++) {
    const SkCard& c = skC[i];
    if (!(c.x >= x && c.y >= y && c.x + c.w <= x + w && c.y + c.h <= y + h)) skC[n++] = c;
  }
  skN = n;
  skShow(x, y, w, h);
}

// เพิ่ม/แทนที่การ์ด (กรอบเดิม = เปลี่ยนสีที่เดิม)
static void skCard(int x, int y, int w, int h, uint16_t edge, uint16_t fill, uint8_t al) {
  int i = 0;
  while (i < skN && !(skC[i].x == x && skC[i].y == y && skC[i].w == w && skC[i].h == h)) i++;
  if (i == skN) { if (skN >= SK_MAX) return; skN++; }
  skC[i] = SkCard{(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, fill, edge, al};
  skShow(x, y, w, h);
}
// การ์ดกระจกมาตรฐาน / ปุ่ม : สีพื้นแผง = กระจกใส, สีอื่น = เติมเกือบทึบ
static void skGlass(int x, int y, int w, int h, uint16_t edge) { skCard(x, y, w, h, edge, g_themeDay ? (uint16_t)0xFFFF : (uint16_t)0x0000, g_themeDay ? 22 : 20); }
static void skPanel(int x, int y, int w, int h, uint16_t edge, uint16_t fill) {
  if (fill == C_PANEL || fill == C_BG || fill == 0 || fill == rgb565(226, 233, 242)) skGlass(x, y, w, h, edge == C_EDGE ? skEdge() : edge);   // สีแผง/พื้น
  else skCard(x, y, w, h, edge, fill, 27);
}

// ---------- ข้อความ Oxanium ----------
static const SkFont& skFontOf(uint8_t font) {
  return font <= 1 ? SKF_S : (font == 4 ? SKF_L : (font == 5 ? SKF_N : (font == 6 ? SKF_H : SKF_M)));
}
static int skIndex(const SkFont& f, char ch) { const char* p = strchr(f.chars, ch); return (p && ch) ? (int)(p - f.chars) : -1; }
static int skWidth(const SkFont& f, const char* s) {
  int w = 0;
  for (; *s; s++) { const int i = skIndex(f, *s); if (i >= 0) w += f.g[i].adv; }
  return w;
}
static void skText(int x, int y, const char* s, uint8_t font, uint16_t fg, uint16_t bg, uint8_t datum, int pad) {
  const SkFont& f = skFontOf(font);
  const int w = skWidth(f, s), W = max(w, pad);
  int col = datum % 3, row = datum / 3; if (datum > 8) { col = 0; row = 0; }
  const int base = row == 0 ? y + f.cap + 1 : (row == 1 ? y + (f.cap + 1) / 2 : y);
  const int xBox = col == 0 ? x : (col == 1 ? x - W / 2 : x - W);
  int cx = col == 0 ? x : (col == 1 ? x - w / 2 : x - w);
  const int up = font == 6 ? 2 : 3, down = font == 6 ? 12 : (font >= 4 ? 5 : 3);    // เผื่อหางตัวอักษร / จุลภาค
  const int top = base - f.cap - up, H = f.cap + up + down;
  if (W <= 0) return;
  static uint16_t buf[2048];                       // วาดเป็นแถบ ๆ ด้วยบัฟเฟอร์คงที่ 4 KB (ไม่ใช้ heap)
  const int xb = max(xBox, 0), Wc = min(xBox + W, (int)SCREEN_W) - xb;
  if (Wc <= 0) return;
  const int band = max(1, 2048 / Wc);
  for (int b0 = 0; b0 < H; b0 += band) {
    const int bh = min(band, H - b0), by = top + b0;
    if (g_bgHook) g_bgHook(xb, by, Wc, bh, buf);
    else for (int i = 0; i < Wc * bh; i++) buf[i] = bg;
    int pen = cx;
    for (const char* p = s; *p; p++) {
      const int k = skIndex(f, *p);
      if (k < 0) continue;
      const SkGlyph& g = f.g[k];
      const int nb = (g.w + 1) / 2;
      for (int j = 0; j < g.h; j++) {
        const int py = base + g.yo + j - by; if (py < 0 || py >= bh) continue;
        for (int i = 0; i < g.w; i++) {
          const uint8_t v = pgm_read_byte(f.bmp + g.off + j * nb + i / 2);
          const int a = (i & 1) ? (v & 15) : (v >> 4);
          const int px = pen + g.xo + i - xb;
          if (a && px >= 0 && px < Wc) buf[py * Wc + px] = skMix(buf[py * Wc + px], fg, a * 32 / 15);
        }
      }
      pen += g.adv;
    }
    tft.setSwapBytes(true);
    tft.pushImage(xb, by, Wc, bh, buf);
    tft.setSwapBytes(false);
  }
}
