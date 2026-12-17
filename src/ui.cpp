#include "ui.h"
#include "config.h"
#include "map.h"
#include "splash_chang.h"
#include "thai_font.h"
#include "race_font.h"
#include "num_font.h"
#include "mobile.h"
#include "gps.h"
#include "flash.h"
#include "logo.h"
#include "qr_code.h"
#include <Preferences.h>
#include "touchcal.h"
#include <math.h>

// ============================================================
//  Dark Racing UI  -  320x240 landscape
//  หน้า: HOME / MAP GRID / PLOT / DATA / DTC / SYS / MENU   (NAT ssk Remap)
// ============================================================

MirrorTFT tft;
static Preferences prefs;

// ---------------- สี ----------------
constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
static bool g_dayMode = false;     // ผู้ใช้เลือกโหมดกลางวัน (บันทึกใน flash)
static bool g_themeDay = false;    // ธีมที่ใช้งานจริงกับหน้าปัจจุบัน (HOME / G / S พื้นหลังเป็นภาพมืด -> บังคับธีมกลางคืนเสมอ)
static uint16_t C_BG    = 0x0000;
static uint16_t C_PANEL = rgb565(20, 25, 36);
static uint16_t C_EDGE  = rgb565(70, 82, 104);
static uint16_t C_GRID  = rgb565(34, 40, 52);
static uint16_t C_TXT   = rgb565(245, 248, 255);
static uint16_t C_DIM   = rgb565(165, 176, 196);
// สีสถานะ (เปลี่ยนเป็นโทนเข้มอัตโนมัติในโหมดกลางวัน ผ่าน applyTheme)
static uint16_t C_CYAN  = rgb565(2, 240, 253);
static uint16_t C_GREEN = rgb565(42, 249, 51);
static uint16_t C_YEL   = rgb565(253, 238, 3);
static uint16_t C_ORG   = rgb565(254, 144, 2);
static uint16_t C_RED   = rgb565(252, 10, 32);
static uint16_t C_BLUE  = rgb565(0, 163, 252);
static uint16_t C_PURP  = rgb565(199, 26, 249);
static uint16_t C_MAG   = rgb565(250, 14, 252);

static uint16_t lerpc(uint16_t a, uint16_t b, float t) {
  if (t < 0) t = 0; if (t > 1) t = 1;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)(((int)(ar + (br - ar) * t) << 11) | ((int)(ag + (bg - ag) * t) << 5) | (int)(ab + (bb - ab) * t));
}
// ทำให้สีจางลง n ขั้น : กลางคืน = เข้าหาสีดำ, กลางวัน = เข้าหาพื้นหลังสว่าง (ไม่งั้นช่องที่ "ดับ" จะดูเข้มเหมือนติด)
static inline uint16_t dimc(uint16_t c, uint8_t n) {
  if (g_themeDay) return lerpc(c, C_BG, 1.0f - 1.0f / (float)(1 << n));
  while (n--) c = (c & 0xF7DE) >> 1;
  return c;
}

// ---------------- layout ----------------
constexpr int TOP_H = 22;
constexpr int NAV_Y = 212;
constexpr int CT = TOP_H;            // content top
constexpr int CH = NAV_Y - TOP_H;    // content height = 190
constexpr int NPAGES = 24;     // จำนวนหน้าทั้งหมด (รวมหน้าแฟลช P_FLASH ที่เด้งขึ้นเอง)
constexpr int NSEQ = 22;       // หน้าที่อยู่ในวงปัด (ไม่รวม P_FLASH : หน้าแฟลชโชว์เฉพาะตอนกดแฟลชผ่าน Wi-Fi) = เกจ 11 (HOME + R1..R11 ; หน้า R2 เดิมถูกลบแล้ว) + ข้อมูล 4 + ตั้งค่า 6
enum { P_HOME = 0, P_GRID, P_DATA, P_DTC, P_SYS, P_ST_ALERT, P_ST_CAR, P_ST_DISP, P_ST_WIFI, P_ST_QR, P_R5, P_R6, P_R7, P_R8, P_R9, P_R10, P_R11, P_R1, P_FLASH, P_ST_AFR, P_R2, P_R3, P_R12, P_R4 };   // เลขหน้า (แอปมือถือส่งเลขหน้าธีมผ่านคำสั่ง G ดู TH_GROUPS ใน 05-theme.js)
static const char* PAGE_NAMES[NPAGES] = {"HOME", "GRID", "DATA", "DTC", "SYS", "ALERT", "VEHICLE", "DISPLAY", "PHONE", "QR", "R4", "R5", "R6", "R7", "R8", "R9", "R10", "R1", "FLASH", "AFR", "-", "R2", "R11", "R3"};
// ลำดับปัดซ้าย->ขวา (วนครบทุกหน้า) : หน้าเกจ -> GRID/DATA/DTC/SYS -> หน้าตั้งค่า 5 หน้า -> กลับ HOME
static const uint8_t PAGE_SEQ[NSEQ] = {P_HOME, P_R1, P_R3, P_R4, P_R5, P_R6, P_R7, P_R8, P_R9, P_R10, P_R11, P_R12,
                                         P_GRID, P_DATA, P_DTC, P_SYS, P_ST_ALERT, P_ST_CAR, P_ST_DISP, P_ST_WIFI, P_ST_QR, P_ST_AFR};
static int seqIndex(int p) { for (int i = 0; i < NSEQ; i++) if (PAGE_SEQ[i] == p) return i; return 0; }
static void gotoPage(int p);

// ---------------- สถานะเครื่อง -> สี ----------------
static uint16_t colEot(float c) {
  if (c < EOT_COLD) return c < 40 ? C_BLUE : C_CYAN;
  if (c <= EOT_HOT) return C_GREEN;
  if (c <= EOT_CRIT) return C_YEL;
  return C_RED;
}
static uint16_t colBatt(float v) {
  if (v < 1.0f) return C_DIM;
  if (v < BATT_LOW) return C_RED;
  if (v < BATT_WARN_LOW) return C_ORG;
  if (v <= BATT_HIGH) return C_GREEN;
  return C_RED;
}
static uint16_t colAfr(float a) {
  if (a < 1.0f) return C_DIM;
  if (a < 12.0f) return C_RED;
  if (a < 13.5f) return C_ORG;
  if (a <= 15.5f) return C_GREEN;
  if (a <= 17.0f) return C_YEL;
  return C_ORG;
}
static uint16_t colRpm(float r) {
  if (r >= RPM_REDLINE) return C_RED;
  if (r >= RPM_WARN) return C_ORG;
  return C_TXT;
}


// ============================================================
//  ภาษา EN / TH  : แปลข้อความตอนวาด (txt) ด้วยตารางคำแปล + ฟอนต์ไทยบิตแมป (thai_font.h)
//  ข้อความที่ไม่มีในตาราง (เช่น RPM, TPS, AFR) จะแสดงเป็นอังกฤษตามเดิม
// ============================================================
static uint8_t g_lang = 0;                 // 0 = EN, 1 = TH
static void savePrefs();
static void langApply();

struct ThTr { const char* en; const char* th; };
static const ThTr TH_TR[] = {
  {"HOME", "หน้าหลัก"}, {"MAP GRID", "กริดแมพ"}, {"PLOT", "กราฟ"}, {"DATA", "ข้อมูล"},
  {"SYS", "ระบบ"}, {"MENU", "เมนู"}, {"BACK", "กลับ"}, {"< BACK", "< กลับ"},
  {"SMART GAUGE", "เกจอัจฉริยะ"}, {"GAUGE", "เกจอัจฉริยะ"}, {"SPEED", "ความเร็ว"},
  {"DEMO MODE", "โหมดทดลอง"}, {"DEMO", "ทดลอง"}, {"ONLINE", "ออนไลน์"}, {"CONNECT", "กำลังต่อ"},
  {"CONNECTING", "กำลังเชื่อมต่อ"}, {"CONNECTING...", "กำลังเชื่อมต่อ..."},
  {"ECU CONNECTED", "ECU เชื่อมต่อแล้ว"}, {"ECU OFFLINE", "ECU ออฟไลน์"},
  {"OFF", "ปิด"}, {"ON", "เปิด"}, {"DISABLED", "ปิดใช้งาน"},
  {"NO ECU", "ไม่ต่อ"}, {"READY", "พร้อม"}, {"WAIT", "รอ"},
  {"REC", "บันทึก"}, {"REC  ON", "บันทึก: เปิด"}, {"SAVE", "เซฟ"}, {"CLEAR", "ล้าง"},
  {"SURE?", "แน่ใจ?"}, {"CONFIRM?", "ยืนยัน?"},
  {"LIVE ON", "ตามสด: เปิด"}, {"LIVE OFF", "ตามสด: ปิด"},
  {"RECORDING AFR / INJ / IGT", "กำลังบันทึก AFR / INJ / IGT"},
  {"REC OFF - SAVED", "หยุดบันทึก - เซฟแล้ว"}, {"REC OFF - SAVE FAILED", "หยุดบันทึก - เซฟไม่สำเร็จ"},
  {"MAP CLEARED", "ล้างแมพแล้ว"}, {"SAVING...", "กำลังเซฟ..."}, {"SAVE FAILED", "เซฟไม่สำเร็จ"},
  {"CSV -> SERIAL 115200", "ส่ง CSV ออก Serial 115200"}, {"CSV SENT", "ส่ง CSV แล้ว"},
  {"NO MEMORY FOR GRAPH", "หน่วยความจำไม่พอสำหรับกราฟ"},
  {"MODE", "โหมด"}, {"GEAR", "เกียร์"}, {"NEUTRAL", "เกียร์ว่าง"}, {"IN GEAR", "ติดเกียร์"},
  {"STATUS", "สถานะ"}, {"ECU ID", "รหัส ECU"}, {"FLASH COUNT", "จำนวนแฟลช"}, {"UPDATE RATE", "อัตราอัปเดต"},
  {"ERRORS", "ข้อผิดพลาด"}, {"FREE HEAP", "หน่วยความจำว่าง"}, {"UPTIME", "เวลาเปิดเครื่อง"}, {"LIGHT", "สว่าง"},
  {"DEMO: ON", "ทดลอง: เปิด"}, {"DEMO: OFF", "ทดลอง: ปิด"}, {"RECONNECT", "ต่อใหม่"},
  {"ECU: ON", "ECU: เปิด"}, {"ECU: OFF", "ECU: ปิด"},
  {"CURRENT", "ปัจจุบัน"}, {"HISTORY", "ประวัติ"}, {"READ", "อ่านรหัส"}, {"RESET ECU", "รีเซ็ต ECU"},
  {"PRESS READ", "กดอ่านรหัส"}, {"NO CODES", "ไม่มีรหัสเสีย"},
  {"Reading codes...", "กำลังอ่านรหัส..."}, {"Read failed (no ECU reply)", "อ่านไม่สำเร็จ (ECU ไม่ตอบ)"},
  {"Clearing codes...", "กำลังลบรหัส..."}, {"Codes cleared OK", "ลบรหัสสำเร็จ"}, {"Clear failed", "ลบไม่สำเร็จ"},
  {"Resetting ECU...", "กำลังรีเซ็ต ECU..."}, {"ECU reset OK", "รีเซ็ต ECU สำเร็จ"}, {"Reset failed", "รีเซ็ตไม่สำเร็จ"},
  {"ECU not connected", "ยังไม่ได้ต่อ ECU"},
  {"ALERT SETTINGS", "ตั้งค่าแจ้งเตือน"}, {"HIGH TEMP ALERT (C)", "แจ้งเตือนเครื่องร้อน (C)"},
  {"SHIFT ALERT (RPM)", "แจ้งเตือนเปลี่ยนเกียร์ (รอบ)"}, {"HIGH TEMP", "เครื่องร้อน!"}, {"SHIFT UP!", "เปลี่ยนเกียร์!"},
  {"HOT!", "ร้อน!"}, {"SHIFT!", "เปลี่ยน!"},
  {"PHONE LINK", "เชื่อมมือถือ"}, {"WI-FI", "ไวไฟ"}, {"NAME", "ชื่อ"}, {"PASS", "รหัส"}, {"OPEN", "เปิดที่"},
  {"PHONES", "มือถือที่ต่อ"}, {"GPS SPEED", "ความเร็ว GPS"}, {"AUTO", "อัตโนมัติ"}, {"PHONE", "มือถือ"},
  {"BOUNCE MODE", "โหมดเด้ง"}, {"QUICK LOCK", "ล็อกโหมดด่วน"}, {"BOUNCE", "เด้ง!"}, {"LOCK", "ล็อก"},
  {"MODEL: AUTO", "รุ่น: ออโต้"}, {"MODEL: AUTO-CTS", "รุ่น: ออโต้-CTS"}, {"MODEL: MANUAL", "รุ่น: เกียร์"}, {"ALERT", "แจ้งเตือน"},
  {"SETTINGS", "ตั้งค่า"}, {"TEMP ALERT", "เตือนเครื่องร้อน"}, {"SHIFT ALERT", "เตือนเปลี่ยนเกียร์"}, {"BOUNCE ALRT", "เตือนโหมดเด้ง"},
  {"MODEL", "รุ่นรถ"}, {"MANUAL", "เกียร์"}, {"LANGUAGE", "ภาษา"}, {"DAY MODE", "โหมดกลางวัน"}, {"MAP REC", "บันทึกแมพ"}, {"DEMO", "ทดลอง"},
  {"NEXT >", "ถัดไป >"}, {"< PREV", "< ก่อนหน้า"}, {"QR", "คิวอาร์"},
  {"VEHICLE", "ตั้งค่ารถ"}, {"DISPLAY", "การแสดงผล"}, {"SCAN QR", "สแกน QR"},
  {"TOUCH", "ทัชหน้าจอ"}, {"CALIBRATE", "ปรับทัช"}, {"RESET", "รีเซ็ต"}, {"CUSTOM", "ปรับเองแล้ว"}, {"FACTORY", "ค่าโรงงาน"},
  {"RESET WI-FI TO FACTORY", "รีเซ็ต Wi-Fi เป็นค่าโรงงาน"}, {"WI-FI RESET", "รีเซ็ต Wi-Fi แล้ว"},
  {"TOUCH CALIBRATION", "ปรับเทียบทัชหน้าจอ"}, {"TOUCH THE TARGET AND HOLD", "แตะค้างที่จุดเป้าหมาย"}, {"NO TOUCH 25 SEC = CANCEL", "ไม่แตะ 25 วินาที = ยกเลิก"},
  {"CALIBRATION OK", "ปรับเทียบสำเร็จ"}, {"NOT ACCURATE - TRY AGAIN", "ไม่แม่นยำ ลองใหม่"}, {"TIMEOUT - NOT CHANGED", "หมดเวลา ไม่เปลี่ยนค่า"}, {"STARTING OVER...", "เริ่มใหม่..."}, {"AFR FORMULA", "สูตร AFR"}, {"TAP AGAIN TO CONFIRM", "แตะอีกครั้งเพื่อยืนยัน"}, {"CLEARS SAVED MAP", "จะล้างแมพที่บันทึกไว้"}, {"IN USE", "ใช้อยู่"}, {"TAP TO SELECT", "แตะเพื่อเลือกสูตร"}, {"O2 BYTE", "ไบต์ O2"}, {"SWIPE FOR QR", "ปัดไปหน้า QR"},
  {"WI-FI IS OFF", "ไวไฟปิดอยู่ (เปิดที่หน้าก่อนหน้า)"},
};
// แปลทีละคำ (สำหรับข้อความที่มีตัวเลขปนอยู่ เช่น "CEL 0/15914", "SAVED 120 PTS")
static const ThTr TH_WORDS[] = {
  {"CEL", "ช่อง"}, {"PTS", "จุด"}, {"STEP", "ระยะ"}, {"SAVED", "เซฟแล้ว"}, {"ZOOM", "ซูม"},
  {"Read", "อ่าน"}, {"OK:", "สำเร็จ:"}, {"now", "ปัจจุบัน"}, {"history", "ประวัติ"},
};
static const char* PAGE_TITLES_TH[NPAGES] = {"หน้าหลัก", "กริดแมพ", "ข้อมูล", "รหัสเสีย (DTC)", "ระบบ", "ตั้งค่าแจ้งเตือน", "ตั้งค่ารถ", "การแสดงผล", "เชื่อมมือถือ", "สแกน QR", "หน้าปัดความเร็ว", "RPM ใหญ่", "วงแหวน AFR/RPM", "ความเร็วยักษ์", "เกจครึ่งวง", "วงแหวน 3 วง", "ค่าพีค", "เกจกลม", "แฟลช ECU", "สูตร AFR", "แถบ RPM", "เกจ A/F", "ข้อมูลรวม", "จับเวลาแข่ง"};   // หัวเรื่อง

static bool thHasNonAscii(const char* s) { for (; *s; s++) if ((uint8_t)*s >= 0x80) return true; return false; }

// true = out มีข้อความไทย (แปลแล้ว หรือ ต้นฉบับเป็นไทยอยู่แล้ว)
static bool thTranslate(const char* s, char* out, size_t n) {
  if (thHasNonAscii(s)) { strncpy(out, s, n - 1); out[n - 1] = 0; return true; }
  for (const ThTr& t : TH_TR) if (!strcmp(s, t.en)) { strncpy(out, t.th, n - 1); out[n - 1] = 0; return true; }
  bool any = false; size_t o = 0; const char* p = s;
  while (*p && o + 1 < n) {
    if (*p == ' ') { out[o++] = ' '; p++; continue; }
    const char* q = p; while (*q && *q != ' ') q++;
    size_t len = (size_t)(q - p); const char* r = nullptr;
    for (const ThTr& t : TH_WORDS) if (strlen(t.en) == len && !strncmp(p, t.en, len)) { r = t.th; break; }
    if (r) { any = true; for (const char* c = r; *c && o + 1 < n; c++) out[o++] = *c; }
    else   { for (const char* c = p; c < q && o + 1 < n; c++) out[o++] = *c; }
    p = q;
  }
  out[o] = 0;
  return any;
}

static uint32_t thNext(const char*& p) {          // UTF-8 -> code point
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *p) { uint32_t u = (c & 0x1F) << 6; u |= (uint8_t)*p++ & 0x3F; return u; }
  if ((c & 0xF0) == 0xE0 && p[0] && p[1]) { uint32_t u = (c & 0x0F) << 12; u |= ((uint8_t)*p++ & 0x3F) << 6; u |= (uint8_t)*p++ & 0x3F; return u; }
  return '?';
}
static bool thGlyphOf(const ThFont& f, uint32_t cp, ThGlyph& g) {
  int i;
  if (cp >= 0x20 && cp <= 0x7E) i = (int)cp - 0x20;
  else if (cp >= 0x0E01 && cp <= 0x0E5B) i = 95 + (int)cp - 0x0E01;
  else return false;
  memcpy_P(&g, &f.g[i], sizeof(ThGlyph));
  return true;
}
// ดึงกลิฟ: อังกฤษ/ตัวเลข (ASCII) ใช้ฟอนต์สปอร์ต RF_*  /  ภาษาไทยใช้ฟอนต์ไทยเดิม TH_*
static bool glyphAny(const ThFont& tf, const ThFont& rf, uint32_t cp, ThGlyph& g, const uint8_t*& bmp) {
  if (cp >= 0x20 && cp <= 0x7E) { memcpy_P(&g, &rf.g[cp - 0x20], sizeof(ThGlyph)); bmp = rf.bmp; return true; }
  if (thGlyphOf(tf, cp, g)) { bmp = tf.bmp; return true; }
  return false;
}
static inline bool thAboveVowel(uint32_t c) { return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 || c == 0x0E33; }
static inline bool thTone(uint32_t c) { return c >= 0x0E48 && c <= 0x0E4B; }

static int thWidth(const ThFont& tf, const ThFont& rf, const char* s) {
  int w = 0; ThGlyph g; const uint8_t* bm;
  while (*s) { uint32_t cp = thNext(s); if (glyphAny(tf, rf, cp, g, bm)) w += g.adv; }
  return w;
}
// ถ้าตั้งไว้ (หน้า HOME) พื้นหลังของข้อความจะดึงจากภาพพื้นหลังแทนสีทึบ
static void (*g_bgHook)(int x, int y, int w, int h, uint16_t* buf) = nullptr;
// วาดข้อความ (อังกฤษ/ตัวเลข = ฟอนต์สปอร์ต, ไทย = ฟอนต์ไทยเดิม) ประกอบลงบัฟเฟอร์แล้วส่งทีเดียว (ไม่กระพริบ)
#include "skin.inc"

static void thDraw(int x, int y, const char* s, uint8_t font, uint16_t fg, uint16_t bg, uint8_t datum, int pad) {
  const ThFont& tf = font <= 1 ? TH_S : (font >= 4 ? TH_L : TH_M);
  const ThFont& rf = font <= 1 ? RF_S : (font >= 4 ? RF_L : RF_M);
  const bool hasTh = thHasNonAscii(s);
  if (g_skin && !hasTh) { skText(x, y, s, font, fg, bg, datum, pad); return; }
  ThGlyph g; const uint8_t* bm;
  thGlyphOf(tf, 0x0E01, g);
  const int thCap = g.h, thLow = tf.desc, raise = font <= 1 ? 2 : (font >= 4 ? 4 : 3);
  thGlyphOf(rf, 'H', g);
  const int rfCap = g.h, topPad = font <= 1 ? 0 : (font >= 4 ? 4 : 3);
  const int capH = hasTh ? thCap : rfCap;
  int w = thWidth(tf, rf, s), W = max(w, pad);
  int col = datum % 3, row = datum / 3; if (datum > 8) { col = 0; row = 0; }
  int lowD = hasTh ? thLow : 0;
  int base = row == 0 ? y + (hasTh ? thCap + 2 : topPad + rfCap) : (row == 1 ? y + (capH + 1) / 2 : y - lowD);
  int xBox = col == 0 ? x : (col == 1 ? x - W / 2 : x - W);
  int xTxt = col == 0 ? x : (col == 1 ? x - w / 2 : x - w);

  // ขอบเขตหมึกจริงของข้อความนี้ (กันล้างทับเส้น/กรอบที่อยู่ติดกัน)
  int inkT = base - (hasTh ? thCap : rfCap), inkB = base;   // กล่องล้างพื้นหลังพอดีกับตัวอักษรจริง (ไม่ทับบรรทัด/ปุ่มข้างเคียง)
  { const char* q = s; uint32_t prev = 0;
    while (*q) {
      uint32_t cp = thNext(q);
      if (!glyphAny(tf, rf, cp, g, bm) || !g.w) { prev = cp; continue; }
      int gy = base + g.yo;
      if (cp >= 0x0E00 && thTone(cp) && thAboveVowel(prev)) gy -= raise;
      inkT = min(inkT, gy); inkB = max(inkB, gy + g.h);
      prev = cp;
    } }
  int top = inkT - 1, bot = inkB + 1, H = bot - top;
  if (W <= 0 || H <= 0) return;

  uint16_t* buf = (uint16_t*)malloc((size_t)W * H * sizeof(uint16_t));
  if (!buf) tft.fillRect(xBox, top, W, H, bg);
  else if (g_bgHook) g_bgHook(xBox, top, W, H, buf);
  else for (size_t i = 0, n = (size_t)W * H; i < n; i++) buf[i] = bg;

  int cx = xTxt; uint32_t prev = 0;
  while (*s) {
    uint32_t cp = thNext(s);
    if (!glyphAny(tf, rf, cp, g, bm)) continue;
    if (g.w) {
      int gy = base + g.yo;
      if (cp >= 0x0E00 && thTone(cp) && thAboveVowel(prev)) gy -= raise;   // วรรณยุกต์ซ้อนบนสระ
      if (buf) {
        const int nb = (g.w + 7) / 8;
        for (int j = 0; j < g.h; j++) {
          int py = gy + j - top; if (py < 0 || py >= H) continue;
          for (int i = 0; i < g.w; i++) {
            if (!(pgm_read_byte(bm + g.off + j * nb + (i >> 3)) & (0x80 >> (i & 7)))) continue;
            int px = cx + g.xo + i - xBox; if (px < 0 || px >= W) continue;
            buf[(size_t)py * W + px] = fg;
          }
        }
      } else tft.drawBitmap(cx + g.xo, gy, bm + g.off, g.w, g.h, fg);
    }
    cx += g.adv; prev = cp;
  }
  if (buf) {
    tft.setSwapBytes(true);
    tft.pushImage(xBox, top, W, H, buf);
    tft.setSwapBytes(false);
    free(buf);
  }
}
static const char* pageTitle(int i) { return g_lang ? PAGE_TITLES_TH[i] : PAGE_NAMES[i]; }

// ---------------- helper วาดข้อความ ----------------
static void txt(int x, int y, const char* s, uint8_t font, uint16_t fg, uint16_t bg,
                uint8_t datum, int pad = 0, uint8_t size = 1) {
  if (size == 1) {                                   // ข้อความปกติ: ฟอนต์สปอร์ต (อังกฤษ/ตัวเลข) + ฟอนต์ไทยเดิม
    if (g_lang) {
      char tb[96];
      if (thTranslate(s, tb, sizeof tb)) { thDraw(x, y, tb, font, fg, bg, datum, pad); return; }
    }
    thDraw(x, y, s, font, fg, bg, datum, pad);
    return;
  }
  tft.setTextSize(size);
  tft.setTextDatum(datum);
  tft.setTextPadding(pad);
  tft.setTextColor(fg, bg);
  tft.drawString(s, x, y, font);
  tft.setTextPadding(0);
  tft.setTextSize(1);
}

// ช่องข้อความที่วาดใหม่เฉพาะตอนค่าเปลี่ยน (ลดการกระพริบ + ลดโหลด SPI)
struct Field {
  int x = 0, y = 0, pad = 0;
  uint8_t font = 2, datum = TL_DATUM, size = 1;
  uint16_t bg = C_BG, lastFg = 0;
  char last[48] = {0};
  bool valid = false;
  void set(int x_, int y_, int pad_, uint8_t font_, uint8_t datum_, uint16_t bg_ = C_BG, uint8_t size_ = 1) {
    x = x_; y = y_; pad = pad_; font = font_; datum = datum_; bg = bg_; size = size_; valid = false;
  }
  void reset() { valid = false; }
  void draw(const char* s, uint16_t fg) {
    if (valid && fg == lastFg && strcmp(s, last) == 0) return;
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastFg = fg; valid = true;
    txt(x, y, s, font, fg, bg, datum, pad, size);
  }
};

static void button(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t edge) {
  if (g_skin) skPanel(x, y, w, h, edge, fill);
  else { tft.fillRoundRect(x, y, w, h, 5, fill); tft.drawRoundRect(x, y, w, h, 5, edge); }
  txt(x + w / 2, y + h / 2 + 1, label, 2, fg, fill, MC_DATUM);
}
static bool hit(int px, int py, int x, int y, int w, int h) {
  return px >= x && px < x + w && py >= y && py < y + h;
}
// ปุ่มสลับภาษา EN | TH  (ครึ่งซ้าย = EN, ครึ่งขวา = TH ; ภาษาที่ใช้อยู่ไฮไลต์สีฟ้า)
static void langButton(int x, int y, int w, int h) {
  int hw = w / 2;
  for (int i = 0; i < 2; i++) {
    bool sel = (i == g_lang); int xx = x + i * hw;
    uint16_t fill = sel ? C_CYAN : C_PANEL;
    skPanel(xx, y, hw, h, sel ? C_CYAN : C_EDGE, fill);
    txt(xx + hw / 2, y + h / 2 + 1, i ? "TH" : "EN", 2, sel ? C_BG : C_TXT, fill, MC_DATUM);
  }
}
static bool langTap(int px, int py, int x, int y, int w, int h) {
  if (!hit(px, py, x, y, w, h)) return false;
  uint8_t nl = (px < x + w / 2) ? 0 : 1;
  if (nl != g_lang) { g_lang = nl; langApply(); }
  return true;
}

// ---------------- Segmented arc (อัปเดตเฉพาะส่วนที่เปลี่ยน) ----------------
typedef uint16_t (*ColorFn)(float frac);

struct SegArc {
  int cx = 0, cy = 0, r0 = 0, r1 = 0, n = 0;
  float a0 = 0, sweep = 0;
  ColorFn fn = nullptr;
  float gap = -100.0f;              // -100 = ใช้ค่าเริ่มต้น
  uint8_t dimN = 3;                 // ความมืดของเซกเมนต์ที่ยังไม่ติด (ยิ่งน้อยยิ่งสว่าง)
  bool tip = false;                 // true = เซกเมนต์ปลายสุดที่ติดเป็นสีขาว (เข็ม)
  uint8_t lit[64];
  void init(int cx_, int cy_, int r0_, int r1_, float a0_, float sweep_, int n_, ColorFn f) {
    cx = cx_; cy = cy_; r0 = r0_; r1 = r1_; a0 = a0_; sweep = sweep_; n = n_ > 64 ? 64 : n_; fn = f;
    invalidate();
  }
  void invalidate() { memset(lit, 255, sizeof lit); }
  static void pt(float cx, float cy, float r, float deg, int& x, int& y) {
    float a = deg * (float)DEG_TO_RAD;
    x = (int)lroundf(cx + r * sinf(a));
    y = (int)lroundf(cy - r * cosf(a));
  }
  void drawSeg(int i, uint8_t st) {
    float step = sweep / n;
    float ga = gap > -90.0f ? gap : (step > 3.0f ? 0.7f : 0.35f);   // ช่องว่างระหว่างเซกเมนต์ (gap ติดลบ = ซ้อนกันเล็กน้อย ไม่มีเส้นคั่น)
    float s = a0 + i * step + ga, e = a0 + (i + 1) * step - ga;
    int x0, y0, x1, y1, x2, y2, x3, y3;
    pt(cx, cy, r0, s, x0, y0); pt(cx, cy, r1, s, x1, y1);
    pt(cx, cy, r0, e, x2, y2); pt(cx, cy, r1, e, x3, y3);
    uint16_t zc = fn ? fn((i + 0.5f) / n) : C_CYAN;
    uint16_t c = st == 2 ? 0xFFFF : (st == 1 ? zc : dimc(zc, dimN));
    tft.fillTriangle(x0, y0, x1, y1, x3, y3, c);
    tft.fillTriangle(x0, y0, x3, y3, x2, y2, c);
  }
  void set(float f) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int k = (int)floorf(f * n + 0.5f);
    for (int i = 0; i < n; i++) {
      uint8_t want = i < k ? 1 : 0;
      if (tip && k > 0 && i == k - 1) want = 2;
      if (lit[i] != want) { drawSeg(i, want); lit[i] = want; }
    }
  }
};

// ---------------- สถานะรวม ----------------
static EcuData D;
static EcuState ST = ECU_OFF;
static float sRpm = 0, sTps = 0, sEot = 0, sBatt = 0, sAfr = 0;
static uint8_t g_bri = 200;
static int g_page = 0;
static uint8_t curDtcCount = 0;
static bool g_mapRec = true;            // กำลังบันทึกตาราง MAP อยู่หรือไม่ (ทำงานทุกหน้า)

// ---- แจ้งเตือน (ตั้งค่าได้จากหน้า SYS > ALERT SETTINGS) ----
constexpr int TEMP_ALERT_MIN = 60, TEMP_ALERT_MAX = 150;          // องศา C
constexpr int SHIFT_ALERT_MIN = 3000, SHIFT_ALERT_MAX = 12000;     // รอบ/นาที
static bool     g_tempOn  = true;
static uint8_t  g_tempC   = 110;       // เตือนเมื่ออุณหภูมิเครื่องยนต์ >= ค่านี้
static bool     g_shiftOn = true;
static uint16_t g_shiftRpm = 9000;     // เตือนเปลี่ยนเกียร์เมื่อรอบ >= ค่านี้
static uint8_t  g_spdSrc = 0;                            // แหล่งความเร็ว: 0 = AUTO (โมดูล GPS > GPS มือถือ > ECU) 1 = ECU 2 = GPS มือถือเท่านั้น 3 = โมดูล GPS เท่านั้น
static uint8_t  g_spdUsed = 0;                            // แหล่งความเร็วที่ใช้จริงตอนนี้: 0 = ECU/ไม่มี 1 = โมดูล GPS 2 = GPS มือถือ (หน้า DRAG ใช้แยกตัวอย่างความเร็วใหม่)
static bool     g_spdPhone = false;                      // ความเร็วที่แสดงอยู่มาจาก GPS มือถือ
static bool     g_tempAct = false, g_shiftAct = false;   // สถานะเตือนขณะนี้ (มี hysteresis กันกระพริบ)
static bool     g_bounceOn  = true;                      // เปิด/ปิดการแจ้งเตือนโหมดเด้ง (ตั้งที่หน้า SETTINGS)
static bool     g_bounceAct = false;                     // โหมดเด้ง = ECU ยังไม่ล็อกโหมด (ค่าชดเชยวิ่ง/เลขโหมดเปลี่ยน) -> เตือนให้ล็อกโหมดด่วน

// ---------------- Backlight ----------------
static void setBrightness(uint8_t v) { g_bri = v; ledcWrite(0, v); }

// ============================================================
//  TOP BAR / NAV BAR
// ============================================================
static Field fTopState, fTopBatt, fTopDtc, fTopRec;
static uint16_t lastDot = 0;

static void topStatic() {
  tft.fillRect(0, 0, SCREEN_W, TOP_H, C_BG);
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, TOP_H - 1, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 1));
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, TOP_H - 2, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 3));
  txt(150, 11, pageTitle(g_page), 2, C_TXT, C_BG, MC_DATUM);
  fTopState.set(20, 11, 70, 2, ML_DATUM);
  fTopDtc.set(238, 11, 64, 2, MC_DATUM);
  fTopBatt.set(316, 11, 56, 2, MR_DATUM);
  fTopRec.set(104, 11, 44, 2, MC_DATUM); fTopRec.reset();
  fTopState.reset(); fTopDtc.reset(); fTopBatt.reset(); lastDot = 0;
}

static void topUpdate(uint32_t now) {
  const char* s = "OFF"; uint16_t c = C_DIM;
  switch (ST) {
    case ECU_ONLINE:     s = "ONLINE";  c = (curDtcCount > 0 || D.eotC >= EOT_CRIT || g_tempAct) ? C_RED : C_GREEN; break;
    case ECU_CONNECTING: s = "CONNECT"; c = ((now / 400) & 1) ? C_YEL : dimc(C_YEL, 2); break;
    default: break;
  }
  if (c != lastDot) { tft.fillCircle(10, 11, 5, c); lastDot = c; }
  fTopState.draw(s, c);
  if (g_mapRec) fTopRec.draw(((now / 500) & 1) ? "REC" : "rec", C_RED); else fTopRec.draw("", C_BG);
  char b[16];
  if (g_tempAct || g_shiftAct || g_bounceAct) {          // แจ้งเตือนทุกหน้าที่มีแถบบน (กระพริบ)
    bool on = (now / 250) & 1;
    if (!on) fTopDtc.draw("", C_BG);
    else if (g_tempAct) fTopDtc.draw("HOT!", C_RED);
    else if (g_shiftAct) fTopDtc.draw("SHIFT!", C_YEL);
    else fTopDtc.draw("BOUNCE", C_MAG);
  }
  else if (curDtcCount > 0) { snprintf(b, sizeof b, "DTC %u", curDtcCount); fTopDtc.draw(b, C_RED); }
  else fTopDtc.draw("", C_BG);
  if (ST == ECU_ONLINE) { snprintf(b, sizeof b, "%.1fV", sBatt); fTopBatt.draw(b, colBatt(sBatt)); }
  else fTopBatt.draw("--.-V", C_DIM);
}

static void navDraw() {                        // แถบล่าง = ตัวบอกตำแหน่งหน้า (ไม่มีปุ่มกด ใช้ปัดซ้าย-ขวาอย่างเดียว)
  tft.fillRect(0, NAV_Y, SCREEN_W, SCREEN_H - NAV_Y, C_PANEL);
  tft.drawFastHLine(0, NAV_Y, SCREEN_W, C_EDGE);
  const int idx = seqIndex(g_page);
  tft.fillRect(0, NAV_Y + 1, SCREEN_W * (idx + 1) / NSEQ, 3, C_CYAN);
  char b[16]; snprintf(b, sizeof b, "%d / %d", idx + 1, NSEQ);
  txt(160, NAV_Y + 17, b, 2, C_TXT, C_PANEL, MC_DATUM);
  txt(16, NAV_Y + 17, "<", 2, C_CYAN, C_PANEL, MC_DATUM);
  txt(304, NAV_Y + 17, ">", 2, C_CYAN, C_PANEL, MC_DATUM);
}


// ============================================================
//  NAT SMART GAUGE style  (สีดึงจากภาพต้นแบบโดยตรง)
//  พื้นดำ / กรอบตัดมุมซ้ายบน-ขวาล่าง / ตัวเลขเซกเมนต์เอียง
// ============================================================
static uint16_t N_BG    = 0x0000;
static uint16_t N_PANEL = 0x0000;
static uint16_t N_BLUE = rgb565(0, 163, 252), N_YEL = rgb565(253, 238, 3), N_GRN = rgb565(42, 249, 51), N_LBLUE = rgb565(9, 184, 248);   // ซิงก์กับ K_* ใน applyTheme
// ชุดสีไฮไลต์ (สลับโทนเข้มอัตโนมัติในโหมดกลางวัน เพื่อให้อ่านชัดบนพื้นขาว)
static uint16_t K_BLUE  = rgb565(0, 163, 252);
static uint16_t K_YEL   = rgb565(253, 238, 3);
static uint16_t K_AMBER = rgb565(253, 206, 1);
static uint16_t K_CYAN  = rgb565(2, 240, 253);
static uint16_t K_SKY   = rgb565(4, 196, 251);
static uint16_t K_RPM   = rgb565(9, 184, 248);
static uint16_t K_BAT   = rgb565(0, 186, 254);
static uint16_t K_PURP  = rgb565(199, 26, 249);
static uint16_t K_GREEN = rgb565(42, 249, 51);
static uint16_t K_LIME  = rgb565(156, 251, 3);
static uint16_t K_MAPG  = rgb565(91, 249, 62);
static uint16_t K_MAPB  = rgb565(49, 248, 18);
static uint16_t K_MAG   = rgb565(250, 14, 252);
static uint16_t K_MAGB  = rgb565(178, 26, 242);
static uint16_t K_RED   = rgb565(250, 3, 14);
static uint16_t K_ORG   = rgb565(254, 144, 2);
static uint16_t K_ECU   = rgb565(54, 251, 28);
static uint16_t K_HDR   = rgb565(1, 20, 35);
static uint16_t K_GREY  = rgb565(199, 200, 201);

// หน้าที่ใช้พื้นหลังเป็นภาพมืดล้วน (HOME, FLASH) ต้องใช้ธีมกลางคืนเสมอ ; R1-R3 และ R5-R12 มีพื้นหลังกลางวันแยก (bg_r1d / bg_r2d / bg_r3d / bg_flagd) จึงเปลี่ยนตาม DAY MODE ไม่งั้นตัวหนังสือดำจมหายบนภาพ ; หน้าอื่นตามโหมดกลางวัน
static bool pageUsesDayTheme(int p) {
  return p != P_FLASH;
}

// ============================================================
//  ธีมสีที่ผู้ใช้ตั้งจากแอปมือถือ (เกจไม่มีเมนูปรับสี)
//  แบ่งเป็น 5 กลุ่มหน้า แต่ละกลุ่มมีจานสี 12 บทบาท : ดั้งเดิม / ธีมสำเร็จรูป / กำหนดเอง
// ============================================================
constexpr int TH_ROLES = 12;       // bg panel edge grid txt dim frame label good warn bad mag
constexpr int TH_GROUPS = 5;       // 0 HOME  1 R1-R3  2 R4-R11  3 GRID/DATA/DTC/SYS  4 หน้าตั้งค่า  (ชื่อที่เห็น R1..R10 เรียงตามวงปัด ; ชื่อในโค้ด P_R5 ฯลฯ ยังเป็นชื่อเดิม ดูตารางใน PAGES_R_TH.md)
constexpr int TH_PRESETS = 6;
struct GroupPal { uint8_t mode; uint8_t preset; uint16_t role[TH_ROLES]; };   // mode 0 = ดั้งเดิม, 1 = ธีมสำเร็จรูป, 2 = กำหนดเอง
static GroupPal g_pal[TH_GROUPS];
static bool g_palDirty = false;

#define TR(r, g, b) rgb565(r, g, b)
static const uint16_t TH_ORIG[TH_ROLES] = {TR(0,0,0), TR(20,25,36), TR(70,82,104), TR(34,40,52), TR(245,248,255), TR(165,176,196),
                                          TR(0,163,252), TR(2,240,253), TR(42,249,51), TR(253,238,3), TR(252,10,32), TR(250,14,252)};
static const uint16_t TH_PRESET[TH_PRESETS][TH_ROLES] = {
  {TR(5,0,0), TR(26,6,6), TR(106,42,42), TR(42,20,20), TR(255,242,242), TR(201,160,160), TR(255,45,45), TR(255,154,60), TR(61,255,107), TR(255,212,0), TR(255,45,45), TR(255,90,176)},      // แดงแข่ง
  {TR(0,10,2), TR(4,26,10), TR(31,107,52), TR(15,43,24), TR(216,255,224), TR(111,181,133), TR(43,214,74), TR(182,255,74), TR(57,255,20), TR(229,255,0), TR(255,59,48), TR(74,255,208)},    // เขียวมาโทริกซ์
  {TR(10,5,0), TR(29,18,4), TR(122,84,16), TR(46,31,8), TR(255,243,214), TR(201,162,90), TR(255,154,0), TR(255,210,74), TR(125,255,74), TR(255,225,74), TR(255,59,48), TR(255,106,168)},   // ส้มอำพัน
  {TR(6,2,12), TR(21,12,38), TR(91,59,146), TR(37,26,61), TR(246,238,255), TR(185,163,218), TR(165,77,255), TR(255,123,230), TR(61,255,160), TR(255,225,74), TR(255,59,107), TR(255,123,230)}, // ม่วงนีออน
  {TR(11,11,12), TR(24,25,27), TR(90,94,102), TR(40,42,45), TR(255,255,255), TR(170,175,184), TR(201,206,214), TR(255,255,255), TR(70,240,122), TR(255,210,74), TR(255,77,77), TR(184,162,255)}, // ขาวคาร์บอน
  {TR(3,8,15), TR(12,26,43), TR(53,96,143), TR(21,42,66), TR(238,246,255), TR(154,184,216), TR(76,201,255), TR(140,230,255), TR(70,240,176), TR(255,210,74), TR(255,77,94), TR(180,140,255)},  // ฟ้าน้ำแข็ง
};
#undef TR

// สีที่เคยฝังค่าตายตัวในไฟล์หน้า S/H (ย้ายมาเป็นตัวแปรเพื่อให้ธีมเปลี่ยนได้)
static uint16_t G_EDGE   = rgb565(0, 163, 252);
static uint16_t G_LBL    = rgb565(160, 178, 205);
static uint16_t G_BAR0   = rgb565(0, 84, 200);
static uint16_t G_BAR1   = rgb565(0, 205, 255);
static uint16_t G_BAROFF = rgb565(4, 18, 32);
static uint16_t S_MAGB   = rgb565(214, 22, 200);
static uint16_t G_LIMEBAR = rgb565(83, 251, 3);     // แถบ AFR หน้า HOME


// สีประจำค่า (เดิมใช้กับหน้า S ซึ่งลบแล้ว ; ยังซิงก์ไว้ให้ธีมเดิมทำงานเหมือนเดิม) (เดิมคัดลอกจาก K_* ครั้งเดียวตอนบูต -> ต้องซิงก์ใหม่ทุกครั้งที่เปลี่ยนธีม)
static uint16_t A_RPM = K_RPM, A_TPS = K_SKY, A_TEMP = K_AMBER, A_AFR = K_LIME, A_BAT = K_CYAN, A_INJ = K_MAG, A_IGT = K_ORG, A_MODE = K_PURP;
static uint16_t S7_COL[6] = {K_RPM, K_SKY, K_LIME, K_MAG, K_CYAN, K_AMBER};
static void syncAccents() {
  A_RPM = K_RPM; A_TPS = K_SKY; A_TEMP = K_AMBER; A_AFR = K_LIME; A_BAT = K_CYAN; A_INJ = K_MAG; A_IGT = K_ORG; A_MODE = K_PURP;
  S7_COL[0] = A_RPM; S7_COL[1] = A_TPS; S7_COL[2] = A_AFR; S7_COL[3] = A_INJ; S7_COL[4] = A_BAT; S7_COL[5] = A_TEMP;
}
static int themeGroupOf(int p) {
  if (p == P_HOME) return 0;
  if (p == P_R1 || p == P_R3 || p == P_R4) return 1;   // หน้า R1/R3/R4 มีกลุ่มธีมของตัวเอง
  if ((p >= P_R5 && p <= P_R11) || p == P_R12) return 2;   // หน้า R5-R12 (พื้นหลังธง) ใช้กลุ่มธีมที่ 2
  if ((p >= P_ST_ALERT && p <= P_ST_QR) || p == P_ST_AFR) return 4;
  return 3;                                       // GRID DATA DTC SYS FLASH
}
static void themeEffective(int g, uint16_t* out) {   // จานสีที่ใช้อยู่จริงของกลุ่ม g (mode 0 -> สีดั้งเดิมกลางคืน)
  const GroupPal& gp = g_pal[g];
  const uint16_t* src = gp.mode == 1 ? TH_PRESET[gp.preset % TH_PRESETS] : (gp.mode == 2 ? gp.role : TH_ORIG);
  for (int i = 0; i < TH_ROLES; i++) out[i] = src[i];
}
static void applyGroupPalette() {
  const GroupPal& gp = g_pal[themeGroupOf(g_page)];
  if (gp.mode == 0) {                              // ดั้งเดิม : คืนค่าสีฝังตายตัวเดิมของหน้า S/H
    G_EDGE = rgb565(0, 163, 252); G_LBL = rgb565(160, 178, 205); G_BAR0 = rgb565(0, 84, 200); G_BAR1 = rgb565(0, 205, 255);
    G_BAROFF = rgb565(4, 18, 32); S_MAGB = rgb565(214, 22, 200); G_LIMEBAR = rgb565(83, 251, 3);
    if (g_themeDay) {                              // โหมดกลางวัน : ป้าย/ขอบ/แถบของหน้าเกจ ใช้โทนเข้มให้ตัดกับพื้นสว่าง 
      G_EDGE = rgb565(0, 105, 200); G_LBL = rgb565(70, 85, 108); G_BAR0 = rgb565(0, 84, 200); G_BAR1 = rgb565(0, 165, 235);
      G_BAROFF = rgb565(200, 212, 228); S_MAGB = rgb565(200, 70, 190);
    }
    return;
  }
  uint16_t r[TH_ROLES]; themeEffective(themeGroupOf(g_page), r);
  C_BG = r[0]; N_BG = r[0]; N_PANEL = r[0]; C_PANEL = r[1]; C_EDGE = r[2]; C_GRID = r[3]; C_TXT = r[4]; C_DIM = r[5];
  C_BLUE = K_BLUE = K_SKY = K_RPM = K_BAT = r[6];
  C_CYAN = K_CYAN = r[7];
  C_GREEN = K_GREEN = K_ECU = r[8]; K_LIME = lerpc(r[8], r[9], 0.4f); K_MAPG = lerpc(r[8], r[4], 0.2f); K_MAPB = r[8];
  C_YEL = K_YEL = r[9]; K_AMBER = lerpc(r[9], r[10], 0.3f);
  C_RED = K_RED = r[10]; C_ORG = K_ORG = lerpc(r[9], r[10], 0.5f);
  C_MAG = K_MAG = r[11]; K_MAGB = lerpc(r[11], r[6], 0.5f); C_PURP = K_PURP = lerpc(r[11], r[6], 0.35f);
  K_HDR = r[1]; K_GREY = r[5];
  G_EDGE = r[6]; G_LBL = r[5]; G_BAR0 = lerpc(r[6], 0, 0.45f); G_BAR1 = r[7]; G_BAROFF = lerpc(r[0], r[6], 0.12f);
  S_MAGB = lerpc(r[11], r[6], 0.2f); G_LIMEBAR = r[8];
}
static void applyTheme() {
  g_themeDay = g_dayMode && pageUsesDayTheme(g_page);
  if (g_themeDay) {
    // --- โหมดกลางวัน (พื้นขาวนวล + ตัวหนังสือและสีไฮไลต์โทนเข้ม) ---
    C_BG    = rgb565(242, 245, 250); // พื้นหลังขาวนวล
    C_PANEL = rgb565(220, 228, 238); // พื้นหลังการ์ดเทาอ่อน
    C_EDGE  = rgb565(120, 135, 155); // ขอบการ์ดเทาเข้ม
    C_GRID  = rgb565(195, 205, 218); // เส้นตาราง
    C_TXT   = rgb565(15, 20, 30);    // ตัวอักษรดำเข้ม
    C_DIM   = rgb565(80, 90, 105);   // ข้อความรองเทาเข้ม
    N_BG    = rgb565(242, 245, 250);
    N_PANEL = rgb565(226, 233, 242);

    // ปรับสีนีออนให้เข้มขึ้นเพื่อตัดกับพื้นขาว
    K_BLUE  = rgb565(0, 105, 200);   // น้ำเงินเข้ม
    K_YEL   = rgb565(195, 115, 0);   // เหลืองอำพันเข้ม (แทนเหลืองสว่าง)
    K_AMBER = rgb565(210, 95, 0);    // ส้มทองเข้ม
    K_CYAN  = rgb565(0, 125, 165);   // ฟ้าอมเขียวเข้ม
    K_SKY   = rgb565(0, 115, 195);   // ฟ้าเข้ม
    K_RPM   = rgb565(0, 100, 190);   // น้ำเงินเข้ม
    K_BAT   = rgb565(0, 110, 185);
    K_PURP  = rgb565(135, 15, 185);  // ม่วงเข้ม
    K_GREEN = rgb565(0, 145, 35);    // เขียวใบไม้เข้ม (ค่า AFR)
    K_LIME  = rgb565(45, 145, 0);    // เขียวมะนาวเข้ม
    K_MAPG  = rgb565(0, 140, 35);
    K_MAPB  = rgb565(0, 130, 30);
    K_MAG   = rgb565(180, 0, 165);   // ชมพูบานเย็นเข้ม
    K_MAGB  = rgb565(145, 0, 135);
    K_RED   = rgb565(215, 0, 15);    // แดงสดเข้ม
    K_ORG   = rgb565(215, 85, 0);    // ส้มเข้ม
    K_ECU   = rgb565(0, 145, 30);
    K_HDR   = rgb565(205, 215, 230);
    K_GREY  = rgb565(110, 115, 125);

    C_CYAN  = rgb565(0, 125, 165);
    C_GREEN = rgb565(0, 145, 35);
    C_YEL   = rgb565(195, 115, 0);
    C_ORG   = rgb565(215, 85, 0);
    C_RED   = rgb565(215, 0, 15);
    C_BLUE  = rgb565(0, 105, 200);
    C_PURP  = rgb565(135, 15, 185);
    C_MAG   = rgb565(180, 0, 165);
  } else {
    // --- โหมดกลางคืน (ต้นฉบับ) ---
    C_BG    = 0x0000;
    C_PANEL = rgb565(20, 25, 36);
    C_EDGE  = rgb565(70, 82, 104);
    C_GRID  = rgb565(34, 40, 52);
    C_TXT   = rgb565(245, 248, 255);
    C_DIM   = rgb565(165, 176, 196);
    N_BG    = 0x0000;
    N_PANEL = 0x0000;

    K_BLUE  = rgb565(0, 163, 252);
    K_YEL   = rgb565(253, 238, 3);
    K_AMBER = rgb565(253, 206, 1);
    K_CYAN  = rgb565(2, 240, 253);
    K_SKY   = rgb565(4, 196, 251);
    K_RPM   = rgb565(9, 184, 248);
    K_BAT   = rgb565(0, 186, 254);
    K_PURP  = rgb565(199, 26, 249);
    K_GREEN = rgb565(42, 249, 51);
    K_LIME  = rgb565(156, 251, 3);
    K_MAPG  = rgb565(91, 249, 62);
    K_MAPB  = rgb565(49, 248, 18);
    K_MAG   = rgb565(250, 14, 252);
    K_MAGB  = rgb565(178, 26, 242);
    K_RED   = rgb565(250, 3, 14);
    K_ORG   = rgb565(254, 144, 2);
    K_ECU   = rgb565(54, 251, 28);
    K_HDR   = rgb565(1, 20, 35);
    K_GREY  = rgb565(199, 200, 201);

    C_CYAN  = rgb565(2, 240, 253);
    C_GREEN = rgb565(42, 249, 51);
    C_YEL   = rgb565(253, 238, 3);
    C_ORG   = rgb565(254, 144, 2);
    C_RED   = rgb565(252, 10, 32);
    C_BLUE  = rgb565(0, 163, 252);
    C_PURP  = rgb565(199, 26, 249);
    C_MAG   = rgb565(250, 14, 252);
  }
  applyGroupPalette();                              // ธีมที่ผู้ใช้ตั้งจากมือถือ (ทับค่าด้านบนถ้าไม่ใช่ "ดั้งเดิม")
  // สีที่คัดลอกมาจาก K_* / C_* ต้องอัปเดตทุกครั้งที่สลับธีม (เดิมคัดลอกครั้งเดียวตอนบูต -> กลางวันได้สีสว่างบนพื้นขาว)
  N_BLUE = K_BLUE; N_YEL = K_YEL; N_GRN = K_GREEN; N_LBLUE = K_RPM;
  syncAccents();
}

static uint16_t gradCol(float v, const float* a, const uint16_t* c, int n) {
  if (v <= a[0]) return c[0];
  for (int i = 1; i < n; i++) if (v <= a[i]) return lerpc(c[i - 1], c[i], (v - a[i - 1]) / (a[i] - a[i - 1]));
  return c[n - 1];
}

// กรอบตัดมุมซ้ายบน + ขวาล่าง (ตามภาพ) มีขอบในจาง ๆ
static void chamfer2(int x, int y, int w, int h, int c, uint16_t edge, uint16_t fill = N_PANEL) {
  if (g_skin) { skPanel(x, y, w, h, edge, fill); return; }
  tft.fillRect(x, y, w, h, fill);
  tft.drawRect(x, y, w, h, edge);
  tft.drawRect(x + 1, y + 1, w - 2, h - 2, dimc(edge, 2));
  tft.fillTriangle(x, y, x + c, y, x, y + c, N_BG);
  tft.fillTriangle(x + w - 1, y + h - 1, x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, N_BG);
  tft.drawLine(x + c, y, x, y + c, edge);
  tft.drawLine(x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, edge);
}

// ---------------- ตัวเลข 7 เซกเมนต์แบบเอียง ----------------
static uint8_t segMask(char c) {
  static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};  // a=1 b=2 c=4 d=8 e=16 f=32 g=64
  if (c >= '0' && c <= '9') return M[c - '0'];
  if (c == '-') return 0x40;
  return 0;
}
static void segHex(const int* px, const int* py, int cx, int cy, int s, int h, uint16_t col) {
  int X[6], Y[6];
  for (int i = 0; i < 6; i++) { X[i] = cx + px[i] + s * (h - py[i]) / h; Y[i] = cy + py[i]; }
  for (int i = 1; i < 5; i++) tft.fillTriangle(X[0], Y[0], X[i], Y[i], X[i + 1], Y[i + 1], col);
}
static void segH(int cx, int cy, int w, int h, int t, int s, int y0, uint16_t col) {
  int hf = t / 2;
  int px[6] = {0, hf, w - hf, w, w - hf, hf};
  int py[6] = {y0 + hf, y0, y0, y0 + hf, y0 + t, y0 + t};
  segHex(px, py, cx, cy, s, h, col);
}
static void segV(int cx, int cy, int h, int t, int s, int x0, int ya, int yb, uint16_t col) {
  int hf = t / 2;
  int px[6] = {x0 + hf, x0 + t, x0 + t, x0 + hf, x0, x0};
  int py[6] = {ya, ya + hf, yb - hf, yb, yb - hf, ya + hf};
  segHex(px, py, cx, cy, s, h, col);
}
static void segDigit(int cx, int cy, int w, int h, int t, int s, char c, uint16_t col) {
  uint8_t m = segMask(c);
  int mid = h / 2;
  if (m & 1)  segH(cx, cy, w, h, t, s, 0, col);
  if (m & 64) segH(cx, cy, w, h, t, s, mid - t / 2, col);
  if (m & 8)  segH(cx, cy, w, h, t, s, h - t, col);
  if (m & 32) segV(cx, cy, h, t, s, 0, 0, mid, col);
  if (m & 2)  segV(cx, cy, h, t, s, w - t, 0, mid, col);
  if (m & 16) segV(cx, cy, h, t, s, 0, mid, h, col);
  if (m & 4)  segV(cx, cy, h, t, s, w - t, mid, h, col);
}

struct SegLay { int n = 0, t = 3, s = 0, h = 0, dw = 3; int16_t x[12]; char c[12]; };
// จัดวางตัวอักษรให้พอดีกรอบ bw (ความสูงคงที่ bh, ความกว้างตัวเลขปรับตามจำนวนหลัก)
static void segLayout(const char* str, int bx, int bw, int bh, uint8_t align, SegLay& L) {
  L.n = 0;
  int nd = 0, ndot = 0;
  for (const char* p = str; *p && L.n < 11; p++) { L.c[L.n++] = *p; if (*p == '.') ndot++; else nd++; }
  L.h = bh; L.t = max(3, bh * 14 / 100); L.s = bh * 14 / 100;
  int g = max(2, L.t / 2 + 1);
  int usable = bw - L.s;
  int avail = usable - ndot * L.t - (L.n > 1 ? (L.n - 1) * g : 0);
  L.dw = nd > 0 ? avail / nd : 3;
  int maxDw = bh * 60 / 100;
  if (L.dw > maxDw) L.dw = maxDw;
  if (L.dw < 4) L.dw = 4;
  int total = nd * L.dw + ndot * L.t + (L.n > 1 ? (L.n - 1) * g : 0);
  int x0 = align == 0 ? bx : (align == 1 ? bx + (usable - total) / 2 : bx + usable - total);
  for (int i = 0; i < L.n; i++) {
    L.x[i] = x0;
    x0 += (L.c[i] == '.' ? L.t : L.dw) + g;
  }
}

// ช่องแสดงตัวเลขเซกเมนต์ (วาดใหม่เฉพาะหลักที่เปลี่ยน)
struct SegField {
  int x = 0, y = 0, w = 0, h = 0; uint8_t align = 1; uint16_t bg = N_BG, lastCol = 0;
  char last[12] = {0}; bool valid = false;
  void init(int x_, int y_, int w_, int h_, uint8_t a, uint16_t bg_) { x = x_; y = y_; w = w_; h = h_; align = a; bg = bg_; valid = false; }
  void reset() { valid = false; }
  void eraseCh(const SegLay& L, int i) {
    if (L.c[i] == '.') { tft.fillRect(L.x[i], y + h - L.t, L.t, L.t, bg); return; }
    int x0 = L.x[i] - 1, x1 = L.x[i] + L.dw + 1;     // เผื่อ 1 px กันเศษขอบเฉียงค้าง
    tft.fillTriangle(x0, y + h, x1, y + h, x1 + L.s, y, bg);
    tft.fillTriangle(x0, y + h, x1 + L.s, y, x0 + L.s, y, bg);
  }
  void drawCh(const SegLay& L, int i, uint16_t col) {
    if (L.c[i] == '.') { tft.fillRect(L.x[i], y + h - L.t, L.t, L.t, col); return; }
    if (L.c[i] != ' ') segDigit(L.x[i], y, L.dw, L.h, L.t, L.s, L.c[i], col);
  }
  void draw(const char* s, uint16_t col) {
    if (valid && col == lastCol && strcmp(s, last) == 0) return;
    SegLay L; segLayout(s, x, w, h, align, L);
    bool same = valid && col == lastCol && strlen(s) == strlen(last);
    for (int i = 0; same && i < L.n; i++) if ((last[i] == '.') != (s[i] == '.')) same = false;
    if (!same) {
      tft.fillRect(x, y, w, h, bg);
      for (int i = 0; i < L.n; i++) drawCh(L, i, col);
    } else {
      for (int i = 0; i < L.n; i++) if (s[i] != last[i]) { eraseCh(L, i); drawCh(L, i, col); }
    }
    strncpy(last, s, sizeof(last) - 1); last[sizeof(last) - 1] = 0;
    lastCol = col; valid = true;
  }
};

// แถบเซกเมนต์เอียง (RPM bar / BAT / INJ) : st 0=ดับ 1=ติด 2=ปลาย(ขาว)
struct SlantBar {
  int x = 0, y = 0, w = 0, h = 0, n = 0, sl = 0; ColorFn fn = nullptr; uint8_t lit[48];
  void init(int x_, int y_, int w_, int h_, int n_, int sl_, ColorFn f) {
    x = x_; y = y_; w = w_; h = h_; n = n_ > 48 ? 48 : n_; sl = sl_; fn = f; memset(lit, 255, sizeof lit);
  }
  void invalidate() { memset(lit, 255, sizeof lit); }
  void drawSeg(int i, uint8_t st) {
    float pitch = (float)(w - sl) / n;
    int x0 = x + (int)(i * pitch), x1 = x + (int)((i + 1) * pitch) - 2;
    uint16_t zc = fn((i + 0.5f) / n);
    uint16_t c = st == 2 ? 0xFFFF : (st == 1 ? zc : dimc(zc, 3));
    tft.fillTriangle(x0, y + h - 1, x1, y + h - 1, x1 + sl, y, c);
    tft.fillTriangle(x0, y + h - 1, x1 + sl, y, x0 + sl, y, c);
  }
  void set(float f, bool tip) {
    if (f < 0) f = 0; if (f > 1) f = 1;
    int k = (int)floorf(f * n + 0.5f);
    for (int i = 0; i < n; i++) {
      uint8_t st = i < k ? 1 : 0;
      if (tip && k > 0 && i == k - 1) st = 2;
      if (lit[i] != st) { drawSeg(i, st); lit[i] = st; }
    }
  }
};

static uint16_t colAfrN(float a) {            // ค่า AFR สีเขียวตามภาพ; ผอมเกิน = เหลือง/ส้ม
  if (a < 1.0f) return C_DIM;
  if (a < 11.0f) return K_CYAN;
  if (a <= 16.0f) return K_GREEN;
  if (a <= 17.5f) return K_YEL;
  return K_ORG;
}
static float tpsShown() { return TPS_TILE_USE_PCT ? D.tpsPct : D.tps100; }
static void fmtInt(char* b, size_t n, float v) { snprintf(b, n, "%d", (int)(v + (v >= 0 ? 0.5f : -0.5f))); }
static void fmtSpeed(char* b, size_t n) { if (D.hasSpeed) fmtInt(b, n, D.speed); else snprintf(b, n, "--"); }
static uint16_t colSpeed() { return D.hasSpeed ? C_TXT : C_DIM; }

// ---------------- แบนเนอร์แจ้งเตือนหน้า HOME (ใช้ร่วมกันทั้ง 2 แบบ) ----------------
// ชนิด: 0 = ไม่มี, 1 = เครื่องร้อน (แดง), 2 = เปลี่ยนเกียร์ (เหลือง), 3 = โหมดเด้ง (ม่วงชมพู) ; ถ้าเตือนพร้อมกันหลายอย่างจะสลับกันทุก 1.2 วินาที
static uint8_t alertKind(uint32_t now) {
  uint8_t act[3]; uint8_t n = 0;
  if (g_tempAct)   act[n++] = 1;
  if (g_shiftAct)  act[n++] = 2;
  if (g_bounceAct) act[n++] = 3;
  return n == 0 ? 0 : act[n == 1 ? 0 : (now / 1200) % n];
}
static uint32_t alertPeriod(uint8_t k) { return k == 2 ? 120 : (k == 3 ? 300 : 250); }   // เปลี่ยนเกียร์กระพริบถี่สุด
static uint16_t alertColor(uint8_t k)  { return k == 1 ? K_RED : (k == 2 ? K_YEL : K_MAG); }
static const char* alertMsg(uint8_t k, uint32_t now) {
  if (k == 1) return "HIGH TEMP";
  if (k == 2) return "SHIFT UP!";
  return ((now / 1500) & 1) ? "QUICK LOCK" : "BOUNCE MODE";   // โหมดเด้ง ล็อกโหมดด่วน : สลับข้อความทุก 1.5 วินาที
}
static int txtWidth(const char* s, uint8_t font) {            // ความกว้างข้อความตามภาษาที่เลือก (EN/TH) ไว้เลือกขนาดฟอนต์ให้พอดีแบนเนอร์
  char tb[96]; const char* p = s;
  if (g_lang && thTranslate(s, tb, sizeof tb)) p = tb;
  if (g_skin && !thHasNonAscii(p)) return skWidth(skFontOf(font), p);
  const ThFont& tf = font <= 1 ? TH_S : (font >= 4 ? TH_L : TH_M);
  const ThFont& rf = font <= 1 ? RF_S : (font >= 4 ? RF_L : RF_M);
  return thWidth(tf, rf, p);
}

// ============================================================
//  PAGE 0 : HOME  —  สไตล์หน้า R : แถบ RPM / RPM ตัวใหญ่ / การ์ด 4 + 5 ช่อง
// ============================================================
static Field fHm[13];                      // 0 RPM, 1 SPD, 2 AFR, 3 ECT, 4 TPS, 5 BAT, 6 INJ, 7 IGN, 8 MAP, 9 MODE, 10 สถานะ, 11 เวลา, 12 รอบพีค
static uint32_t hmT = 0;
static float hmPeak = 0;                   // รอบสูงสุดตั้งแต่เปิดเครื่อง (แตะที่ป้าย PEAK มุมขวาใต้แถบ = รีเซ็ต)
static uint8_t hmAlK = 0, hmAlP = 255;
static bool hmHot = false;

static void homeRpmBarEnter(int dy);       // แถบ RPM วงโค้ง+เฉียง (โค้ดวาดอยู่ใน gauge_pages5.inc)
static void homeRpmBarSet(float rpm);
static void homeCard(int f, int x, int y, int w, int h, const char* label, uint16_t edge) {
  skGlass(x, y, w, h, edge);
  txt(x + 5, y + 5, label, 1, C_YEL, C_BG, TL_DATUM);
  fHm[f].set(x + w - 5, y + h - 16, w - 6, 5, MR_DATUM);   // การ์ดแคบ 60 px : "-10.5" กว้าง 54 px ต้องล้างได้หมด
}
static void homeEct(bool hot) {
  homeCard(3, 162, 118, 74, 54, "ECT C", hot ? K_RED : skEdge());
}
static void homeEnter() {
  skBegin();
  homeCard(1, 6, 118, 74, 54, "SPEED", skEdge());
  homeCard(2, 84, 118, 74, 54, "AFR", skEdge());
  hmHot = false; homeEct(false);
  homeCard(4, 240, 118, 74, 54, "TPS %", skEdge());
  static const char* L[5] = {"BAT V", "INJ ms", "IGN", "MAP kPa", "MODE"};
  for (int i = 0; i < 5; i++) homeCard(5 + i, 6 + i * 62, 178, 60, 54, L[i], skEdge());
  txt(312, 108, "RPM", 1, C_DIM, C_BG, BR_DATUM);
  fHm[0].set(192, 82, 204, 6, MC_DATUM);   // "10,000" = 5 หลัก x 37 + จุลภาค 18 = 203 px : ต้องกว้างพอล้างเลขเก่าตอนรอบตกจาก 5 หลักเหลือ 4 หลัก
  fHm[10].set(8, 8, 90, 1, ML_DATUM);
  fHm[11].set(8, 20, 56, 1, ML_DATUM);
  homeRpmBarEnter(-24);
  txt(232, 52, "PEAK", 1, C_DIM, C_BG, ML_DATUM);
  fHm[12].set(312, 52, 48, 2, MR_DATUM);
  hmT = 0; hmAlK = 0; hmAlP = 255;
}

// แบนเนอร์แจ้งเตือนเหนือตัวเลข RPM : กระพริบ
static void homeAlert(uint32_t now) {
  const uint8_t kind = alertKind(now);
  const uint8_t ph = (now / alertPeriod(kind)) & 1;
  if (kind == hmAlK && (kind == 0 || ph == hmAlP)) return;
  hmAlK = kind; hmAlP = ph;
  const int bx = 102, by = 45, bw = 120, bh = 16;
  if (!kind) { skWipe(bx, by, bw, bh); return; }
  const uint16_t c = alertColor(kind);
  skCard(bx, by, bw, bh, c, ph ? c : (uint16_t)0x0000, 30);
  txt(bx + bw / 2, by + bh / 2, alertMsg(kind, now), 2, ph ? (kind == 2 ? (uint16_t)0x0000 : (uint16_t)0xFFFF) : c, C_BG, MC_DATUM);
}

static void homeUpdate(uint32_t now) {
  char b[16];
  homeAlert(now);
  const bool hot = (sEot >= EOT_CRIT || g_tempAct);
  if (hot != hmHot) { hmHot = hot; homeEct(hot); }

  if (now - hmT > 400) {                   // สถานะ / เวลาเปิดเครื่อง
    hmT = now;
    const char* s = "ECU OFFLINE"; uint16_t c = C_DIM;
    if (ST == ECU_ONLINE)          { s = "ONLINE"; c = curDtcCount > 0 ? K_RED : C_GREEN; }
    else if (ST == ECU_CONNECTING) { s = "CONNECTING"; c = C_YEL; }
    if (g_mapRec && ((now / 500) & 1)) { char r[24]; snprintf(r, sizeof r, "%s  *", s); fHm[10].draw(r, c); }
    else fHm[10].draw(s, c);
    const uint32_t m = now / 60000;
    snprintf(b, sizeof b, "%02lu:%02lu", (unsigned long)(m / 60 % 100), (unsigned long)(m % 60));
    fHm[11].draw(b, C_DIM);
  }

  homeRpmBarSet(sRpm);
  if (sRpm > hmPeak) hmPeak = sRpm;
  if (hmPeak >= 1) { const int pk = ((int)(hmPeak + 0.5f) + 5) / 10 * 10; snprintf(b, sizeof b, "%d,%03d", pk / 1000, pk % 1000); if (pk < 1000) snprintf(b, sizeof b, "%d", pk); fHm[12].draw(b, colRpm((float)pk)); }
  else fHm[12].draw("--", C_DIM);
  const int r = ((int)(sRpm + 0.5f) + 5) / 10 * 10;
  if (r >= 1000) snprintf(b, sizeof b, "%d,%03d", r / 1000, r % 1000); else snprintf(b, sizeof b, "%d", r);
  fHm[0].draw(b, colRpm((float)r));
  fmtSpeed(b, sizeof b); fHm[1].draw(b, colSpeed());
  snprintf(b, sizeof b, "%.1f", sAfr); fHm[2].draw(b, colAfrN(sAfr));
  fmtInt(b, sizeof b, sEot); fHm[3].draw(b, hot ? K_RED : C_TXT);
  fmtInt(b, sizeof b, tpsShown()); fHm[4].draw(b, C_TXT);
  snprintf(b, sizeof b, "%.1f", sBatt); fHm[5].draw(b, C_TXT);
  snprintf(b, sizeof b, "%.2f", D.injMs); fHm[6].draw(b, C_TXT);
  snprintf(b, sizeof b, "%.1f", D.spark); fHm[7].draw(b, g_bounceAct ? K_RED : C_TXT);
  if (D.hasMap) fmtInt(b, sizeof b, D.mapKpa); else snprintf(b, sizeof b, "--");
  fHm[8].draw(b, C_TXT);
  snprintf(b, sizeof b, "%u", (unsigned)D.mode); fHm[9].draw(b, g_bounceAct ? K_RED : C_TXT);
}
static bool homeTap(int x, int y) { if (hit(x, y, 226, 44, 94, 18)) { hmPeak = 0; return true; } return false; }   // แตะรอบพีค = รีเซ็ต
static void homeLeave() {}


// ============================================================
//  PAGE 2 : GRID v5  (ตารางเล็กลง 10x11 ช่อง / ปุ่ม BACK / CLEAR / REC  ป้าย RPM-TPS ตัวเล็ก)
//  - แสดง 10 คอลัมน์ TPS x 11 แถว RPM (ทีละ 500 rpm) หัวตารางตรึงอยู่กับที่
//  - ปุ่มเล็ก 3 ปุ่มมุมขวาล่าง: BACK / CLEAR (กด 2 ครั้ง) / REC   (ไม่มี SAVE)
//    * ปิด REC = บันทึกลงไฟล์ให้อัตโนมัติ
//  - เลื่อนดู: ปัดนิ้วบนตาราง หรือแตะแถบเลื่อน ; ตามช่องสดอัตโนมัติ (หยุด 6 วิ หลังเลื่อนเอง)
// ============================================================
constexpr int MP_SPAN  = 500;                                        // 1 แถว = 500 rpm
constexpr int MP_NROWS = MAP_RPM_MAX / MP_SPAN - MAP_RPM_MIN / MP_SPAN + 1;
constexpr int MP_VC = 10, MP_VR = 10;                                // ช่องที่มองเห็น
constexpr int MP_TABS_Y = 20, MP_TABS_H = 16;
constexpr int MP_HDR_Y = 37, MP_HDR_H = 12;                          // แถวหัว TPS (ฟอนต์ 1 ตัวเล็ก)
constexpr int MP_X0 = 32, MP_CW = 28;                                // คอลัมน์ RPM กว้าง 32, ช่อง 28 px x 10 = 280 (x 32..311)
constexpr int MP_Y0 = 49, MP_RH = 14;                                // ช่องสูง 14 px x 11 = 154 (y 49..202)
constexpr int MP_SBH_Y = 191, MP_SBV_X = 313;                        // แถบเลื่อนแนวนอน / แนวตั้ง
constexpr int MP_BTN_Y = 197, MP_BTN_H = 41;
static const int MP_BX[3] = {2, 56, 110};                            // แท็บ INJ / AF / IGT (ย้ายลงแถวปุ่มล่างสุด)
constexpr int MP_BW = 52;                                            // ขนาดปุ่มแท็บเท่าปุ่ม CLEAR / REC
static const int MP_KX[3] = {0, 164, 242};                         // ปุ่ม: (ว่าง) / CLEAR / REC  (ไม่มี BACK แล้ว ใช้ปัดเปลี่ยนหน้า)
static const int MP_KW[3] = {0, 76, 76};

static uint8_t mapTab = 1;            // 0 = INJ, 1 = AF, 2 = IGT
static int mapColOff = 0, mapRowOff = 0;           // มุมซ้ายบนของหน้าต่างที่มองเห็น
static uint32_t mapPanHold = 0;                    // ก่อนเวลานี้ = ผู้ใช้เลื่อนเอง ไม่ตามช่องสด
static int mapCurGi = -1, mapCurGc = -1;           // ช่องที่ตรงกับค่าสดตอนนี้
static int mapSelGi = -1, mapSelGc = -1;           // ช่องที่แตะดูค่า
static uint32_t mapSelUntil = 0; static char mapInfo[48] = "", mapInfo2[48] = "";
static bool mapRecOk = false;
static uint8_t mapArmClr = 0; static uint32_t mapArmUntil = 0;
static char mapMsg[32] = ""; static uint16_t mapMsgCol = C_DIM; static uint32_t mapMsgUntil = 0;
static uint32_t mapSeenSeq = 0;
static bool mapDirtyAll = true;
static Field fMpState, fMpLive, fMpPts, fMpMsg, fMpHdr, fMpBat, fMpRec;

static void mapRowRange(int gi, int& r0, int& r1) {
  int lo = MP_SPAN * (MAP_RPM_MIN / MP_SPAN + gi);
  r0 = lo <= MAP_RPM_MIN ? 0 : (lo - MAP_RPM_MIN) / MAP_RPM_STEP;
  r1 = (lo + MP_SPAN - MAP_RPM_STEP - MAP_RPM_MIN) / MAP_RPM_STEP;
  if (r1 > MAP_ROWS - 1) r1 = MAP_ROWS - 1;
  if (r0 > r1) r0 = r1;
}
static int mapRowRpm(int gi) { return MP_SPAN * (MAP_RPM_MIN / MP_SPAN + gi); }

static void mapClampOff() {
  int mc = MAP_COLS - MP_VC, mr = MP_NROWS - MP_VR;
  if (mc < 0) mc = 0; if (mr < 0) mr = 0;
  if (mapColOff > mc) mapColOff = mc; if (mapColOff < 0) mapColOff = 0;
  if (mapRowOff > mr) mapRowOff = mr; if (mapRowOff < 0) mapRowOff = 0;
}

// ---- สีของตาราง ----
static uint16_t mapColor(int tab, float v) {
  if (tab == 1) {            // AF : น้ำเงิน(รวย) -> ฟ้า -> เขียว -> เหลือง -> ส้ม -> แดง(ผอม)
    static const float a[] = {10.0f, 11.5f, 12.4f, 12.9f, 13.1f, 14.7f, 16.0f, 18.0f};
    static const uint16_t c[] = {rgb565(110, 50, 255), rgb565(30, 110, 255), rgb565(0, 184, 254), rgb565(0, 251, 254),
                                 rgb565(64, 251, 32), rgb565(253, 238, 3), rgb565(254, 144, 2), rgb565(252, 10, 32)};
    return gradCol(v, a, c, 8);
  }
  if (tab == 0) {            // INJ ms
    static const float a[] = {0.0f, 3.0f, 6.0f, 12.0f};
    static const uint16_t c[] = {rgb565(254, 190, 2), rgb565(254, 144, 2), rgb565(253, 86, 9), rgb565(252, 10, 32)};
    return gradCol(v, a, c, 4);
  }
  static const float a[] = {0.0f, 15.0f, 30.0f, 45.0f};   // IGT deg
  static const uint16_t c[] = {rgb565(0, 184, 254), rgb565(64, 251, 32), rgb565(253, 238, 3), rgb565(252, 10, 32)};
  return gradCol(v, a, c, 4);
}
static const uint8_t MP_VIDX[3] = {1, 0, 2};   // แท็บ -> ดัชนีใน MapAgg.v
static void mapFmtCell(char* b, size_t n, float v) { snprintf(b, n, "%.1f", v); }                       // ในช่อง: ทศนิยม 1 ตำแหน่งให้พอดีช่อง
static void mapFmtReal(char* b, size_t n, float v) { snprintf(b, n, mapTab == 0 ? "%.2f" : "%.1f", v); } // ในแถบสถานะ: ค่าเต็ม
static uint16_t mapTxtOn(uint16_t c) {         // เลือกตัวอักษรเข้ม/ขาวให้อ่านออกบนสีพื้น
  int r = ((c >> 11) & 31) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
  return ((r * 30 + g * 59 + b * 11) / 100 > 105) ? (uint16_t)0x0000 : (uint16_t)0xFFFF;   // พื้นสว่าง = ตัวดำ (ห้ามใช้ C_BG เพราะกลางวันเป็นสีขาว)
}

// ---- วาดช่องเดียว (ถ้าอยู่ในหน้าต่างที่มองเห็น) ----
static void mapCell(int gi, int gc) {
  int vr = gi - mapRowOff, vc = gc - mapColOff;
  if (gi < 0 || gi >= MP_NROWS || gc < 0 || gc >= MAP_COLS || vr < 0 || vr >= MP_VR || vc < 0 || vc >= MP_VC) return;
  int x = MP_X0 + vc * MP_CW, y = MP_Y0 + vr * MP_RH;
  int r0, r1; mapRowRange(gi, r0, r1);
  MapAgg a; mapAggregate(r0, r1, gc, gc, a);
  uint16_t col = a.cnt ? mapColor(mapTab, a.v[MP_VIDX[mapTab]]) : (g_themeDay ? rgb565(206, 216, 232) : rgb565(14, 26, 50));   // ช่องว่าง
  if (a.cnt) tft.fillRect(x, y, MP_CW - 1, MP_RH - 1, col);
  else skShow(x, y, MP_CW - 1, MP_RH - 1);
  char b[10]; uint16_t fg;
  if (a.cnt) { mapFmtCell(b, sizeof b, a.v[MP_VIDX[mapTab]]); fg = mapTxtOn(col); }
  else { snprintf(b, sizeof b, "-"); fg = C_DIM; }
  if (a.cnt) g_bgHook = nullptr;               // ช่องมีข้อมูล = พื้นสีทึบ
  txt(x + (MP_CW - 1) / 2, y + (MP_RH - 1) / 2, b, 1, fg, col, MC_DATUM);   // ตัวเลขในช่องฟอนต์ 1
  g_bgHook = skCompose;
  uint16_t oc = 0; bool ol = false;
  if (gi == mapSelGi && gc == mapSelGc) { oc = N_YEL; ol = true; }
  if (gi == mapCurGi && gc == mapCurGc) { oc = 0xFFFF; ol = true; }
  if (ol) {                                                    // กรอบ 2 px
    tft.drawRect(x, y, MP_CW - 1, MP_RH - 1, oc);
    tft.drawRect(x + 1, y + 1, MP_CW - 3, MP_RH - 3, oc);
  }
}

// ---- หัวตาราง TPS (บน) และ RPM (ซ้าย) ----
static void mapDrawHeaders() {
  for (int vc = 0; vc < MP_VC; vc++) {
    int gc = mapColOff + vc; if (gc >= MAP_COLS) break;
    int x = MP_X0 + vc * MP_CW; bool cur = (gc == mapCurGc);
    char b[8]; float t = MAP_TPS_AXIS[gc];
    if (fabsf(t - roundf(t)) < 0.05f) snprintf(b, sizeof b, "%.0f", t); else snprintf(b, sizeof b, "%.1f", t);
    skShow(x, MP_HDR_Y, MP_CW - 1, MP_HDR_H - 1);
    txt(x + (MP_CW - 1) / 2, MP_HDR_Y + (MP_HDR_H - 1) / 2 - 1, b, 1, cur ? N_GRN : C_YEL, N_PANEL, MC_DATUM);
    if (cur) tft.fillRect(x, MP_HDR_Y + MP_HDR_H - 3, MP_CW - 1, 2, N_GRN);
  }
  for (int vr = 0; vr < MP_VR; vr++) {
    int gi = mapRowOff + vr; if (gi >= MP_NROWS) break;
    int y = MP_Y0 + vr * MP_RH; bool cur = (gi == mapCurGi);
    char b[8]; snprintf(b, sizeof b, "%d", mapRowRpm(gi));
    skShow(1, y, MP_X0 - 2, MP_RH - 1);
    txt((MP_X0 - 1) / 2 + 1, y + (MP_RH - 1) / 2, b, 1, cur ? N_GRN : C_YEL, N_PANEL, MC_DATUM);
    if (cur) tft.fillRect(0, y, 3, MP_RH - 1, N_YEL);
  }
}
static void mapDrawCorner() {
  skShow(1, MP_HDR_Y, MP_X0 - 2, MP_HDR_H - 1);
  txt((MP_X0 - 1) / 2, MP_HDR_Y + (MP_HDR_H - 1) / 2 - 1, "RPM", 1, C_DIM, N_PANEL, MC_DATUM);
}

// ---- แถบเลื่อน ----
static void mapDrawScroll() {
  const uint16_t trk = g_themeDay ? rgb565(200, 210, 226) : rgb565(24, 40, 74), thb = g_themeDay ? rgb565(0, 105, 200) : rgb565(110, 160, 230);
  int tw = MP_CW * MP_VC;                                    // ราง 272 px
  tft.fillRect(MP_X0, MP_SBH_Y, tw, 3, trk);
  int mc = MAP_COLS - MP_VC; if (mc < 1) mc = 1;
  int thw = tw * MP_VC / MAP_COLS; if (thw < 14) thw = 14;
  tft.fillRect(MP_X0 + (tw - thw) * mapColOff / mc, MP_SBH_Y, thw, 3, thb);
  int th = MP_RH * MP_VR;                                    // ราง 153 px
  tft.fillRect(MP_SBV_X, MP_Y0, 3, th, trk);
  int mr = MP_NROWS - MP_VR; if (mr < 1) mr = 1;
  int thh = th * MP_VR / MP_NROWS; if (thh < 14) thh = 14;
  tft.fillRect(MP_SBV_X, MP_Y0 + (th - thh) * mapRowOff / mr, 3, thh, thb);
}

static void mapDrawTable() {
  mapClampOff();
  skShow(0, MP_TABS_Y + MP_TABS_H, SCREEN_W, MP_BTN_Y - (MP_TABS_Y + MP_TABS_H));
  mapDrawCorner();
  mapDrawHeaders();
  for (int vr = 0; vr < MP_VR; vr++) for (int vc = 0; vc < MP_VC; vc++) mapCell(mapRowOff + vr, mapColOff + vc);
  mapDrawScroll();
}

// ---- ส่วนหัว / แท็บ / ปุ่ม ----
static void nButton(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t acc) {
  chamfer2(x, y, w, h, 5, acc, fill);
  txt(x + w / 2, y + h / 2, label, 2, fg, fill, MC_DATUM);
}
static void nButtonBig(int x, int y, int w, int h, const char* label, uint16_t fg, uint16_t fill, uint16_t acc) {   // ปุ่มล่างสุด: ตัวหนังสือใหญ่ (ถ้าไม่พอดีกรอบใช้ขนาดกลาง)
  chamfer2(x, y, w, h, 5, acc, fill);
  txt(x + w / 2, y + h / 2, label, txtWidth(label, 4) <= w - 8 ? 4 : 2, fg, fill, MC_DATUM);
}
static void mapHeaderStatic() {
  skBegin();
  skGlass(0, MP_HDR_Y - 1, SCREEN_W, MP_Y0 + MP_RH * MP_VR - MP_HDR_Y + 6, skEdge());
  int ty = MP_TABS_Y + MP_TABS_H / 2;
  txt(160, ty, "RPM", 1, C_DIM, N_BG, ML_DATUM);
  txt(222, ty, "TPS", 1, C_DIM, N_BG, ML_DATUM);
  fMpRec.set(150, 10, 56, 2, ML_DATUM, N_BG);   fMpRec.reset();
  fMpHdr.set(222, 10, 44, 1, ML_DATUM, N_BG);   fMpHdr.reset();
  fMpBat.set(316, 10, 48, 2, MR_DATUM, N_BG);   fMpBat.reset();
  fMpLive.set(182, ty, 36, 1, ML_DATUM, N_BG);  fMpLive.reset();
  fMpPts.set(246, ty, 36, 1, ML_DATUM, N_BG);   fMpPts.reset();
}
static void mapTabs() {
  static const char* N[3] = {"INJ", "AF", "IGT"};
  static const char* T[3] = {"INJ TABLE", "AF TABLE", "IGT TABLE"};
  const uint16_t ac[3] = {K_ORG, N_GRN, C_CYAN};
  for (int i = 0; i < 3; i++) {                                       // แท็บอยู่แถวปุ่มล่างสุด ขนาด/ฟอนต์เดียวกับ CLEAR / REC
    bool sel = i == mapTab;
    nButtonBig(MP_BX[i], MP_BTN_Y, MP_BW, MP_BTN_H, N[i], sel ? C_BG : C_TXT, sel ? ac[i] : N_PANEL, ac[i]);
  }
  txt(8, 10, T[mapTab], 2, C_YEL, N_BG, ML_DATUM, 120);
}
static void mapButtons() {
  if (mapArmClr) nButtonBig(MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H, "SURE?", C_BG, K_ORG, K_ORG);
  else           nButtonBig(MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H, "CLEAR", C_TXT, N_PANEL, K_BLUE);
  nButtonBig(MP_KX[2], MP_BTN_Y, MP_KW[2], MP_BTN_H, g_mapRec ? "REC ON" : "REC", g_mapRec ? (uint16_t)0xFFFF : C_TXT, g_mapRec ? rgb565(150, 10, 25) : N_PANEL, K_RED);
}
static void mapSetMsg(const char* m, uint16_t c) {
  snprintf(mapMsg, sizeof mapMsg, "%s", m); mapMsgCol = c; mapMsgUntil = millis() + 3500; fMpMsg.reset();
}

static void recToggle() {
  g_mapRec = !g_mapRec; mapRecOk = false; savePrefs();
  if (g_mapRec) mapSetMsg("RECORDING ALL MAPS", C_RED);
  else { bool ok = mapSave(); mapSetMsg(ok ? "REC OFF - SAVED" : "REC OFF - SAVE FAILED", ok ? N_GRN : C_RED); }
}

static void mapEnter() {
  mapHeaderStatic(); mapTabs(); mapButtons();
  mapColOff = 0; mapRowOff = 0; mapPanHold = 0;
  mapArmClr = 0; mapSelGi = mapSelGc = -1; mapDirtyAll = true; mapCurGi = mapCurGc = -1; mapSeenSeq = mapRecSeq();
}
static void mapLeave() { mapArmClr = 0; }

// ---- ตำแหน่งสดบนกริด ----
static bool mapLiveGroup(int& gi, int& gc) {
  int r = mapRowOfRpm((float)D.rpm);
  bool live = (ST == ECU_ONLINE);
  if (r < 0 || !live) return false;
  gi = (MAP_RPM_MIN + r * MAP_RPM_STEP) / MP_SPAN - MAP_RPM_MIN / MP_SPAN;
  gc = mapColOfTps(D.tpsPct);
  return gi >= 0 && gi < MP_NROWS;
}
// เลื่อนหน้าต่างให้เห็นช่องสด (คืน true ถ้ามีการเลื่อน)
static bool mapFollow(int gi, int gc) {
  int nc = mapColOff, nr = mapRowOff;
  if (gc < nc || gc >= nc + MP_VC) nc = gc - MP_VC / 2;
  if (gi < nr || gi >= nr + MP_VR) nr = gi - MP_VR / 2;
  int oc = mapColOff, orr = mapRowOff;
  mapColOff = nc; mapRowOff = nr; mapClampOff();
  return (oc != mapColOff || orr != mapRowOff);
}

static void mapUpdate(uint32_t now) {
  int gi = -1, gc = -1;
  if (!mapLiveGroup(gi, gc)) { gi = -1; gc = -1; }
  if (mapArmClr && now > mapArmUntil) { mapArmClr = 0; mapButtons(); }
  if (mapSelGi >= 0 && now > mapSelUntil) { int og = mapSelGi, oc = mapSelGc; mapSelGi = mapSelGc = -1; mapCell(og, oc); }
  if (gi >= 0 && now >= mapPanHold && !mapDirtyAll && (gi != mapCurGi || gc != mapCurGc)) {
    if (mapFollow(gi, gc)) mapDirtyAll = true;
  }

  if (mapDirtyAll) {
    mapDirtyAll = false; mapCurGi = gi; mapCurGc = gc; mapSeenSeq = mapRecSeq();
    mapDrawTable();
  } else {
    bool moved = (gi != mapCurGi || gc != mapCurGc);
    int og = mapCurGi, oc = mapCurGc;
    if (moved) {
      mapCurGi = gi; mapCurGc = gc;
      if (og >= 0) mapCell(og, oc);
      if (gi >= 0) mapCell(gi, gc);
      mapDrawHeaders();
    }
    uint32_t sq = mapRecSeq();
    if (sq != mapSeenSeq) {                      // มีการบันทึกใหม่ -> วาดช่องนั้นใหม่
      mapSeenSeq = sq;
      int lr = mapLastRow(), lc = mapLastCol();
      if (lr >= 0) {
        mapCell((MAP_RPM_MIN + lr * MAP_RPM_STEP) / MP_SPAN - MAP_RPM_MIN / MP_SPAN, lc);
        if (mapCurGi >= 0) mapCell(mapCurGi, mapCurGc);
      } else mapDirtyAll = true;                          // หลัง CLEAR / LOAD
    }
  }

  // ---- ส่วนหัว ----
  bool live = (ST == ECU_ONLINE);
  const char* hs = ST == ECU_ONLINE ? "ONLINE" : (ST == ECU_CONNECTING ? "CONNECT" : "OFF");
  uint16_t hc = ST == ECU_ONLINE ? N_GRN : (ST == ECU_CONNECTING ? C_YEL : C_DIM);
  static uint16_t lastDot = 0;
  if (hc != lastDot) { tft.fillCircle(214, 10, 4, hc); lastDot = hc; }
  fMpHdr.draw(hs, hc);
  char b[80];
  if (live) { snprintf(b, sizeof b, "%.1fV", sBatt); fMpBat.draw(b, colBatt(sBatt)); } else fMpBat.draw("--.-V", C_DIM);
  if (g_mapRec) { snprintf(b, sizeof b, "%s REC", ((now / 500) & 1) ? "*" : " "); fMpRec.draw(b, C_RED); } else fMpRec.draw("", N_BG);

  // ---- RPM / TPS สด (แถวแท็บ ขวา) ----
  snprintf(b, sizeof b, "%u", D.rpm);       fMpLive.draw(b, live ? N_YEL : C_DIM);
  snprintf(b, sizeof b, "%.1f", D.tpsPct);  fMpPts.draw(b, live ? N_YEL : C_DIM);
}

// ---- ทัช ----
// ปัดนิ้วบนตาราง = เลื่อนดู (ครั้งละ 4 คอลัมน์/แถว) ; ปัดนอกตาราง หรือปัดตอนตารางสุดขอบแล้ว = เปลี่ยนหน้า
static bool mapSwipe(int dx, int dy, int x0, int y0) {
  if (y0 < MP_HDR_Y || y0 >= MP_Y0 + MP_RH * MP_VR) return false;
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax < 20 && ay < 20) return false;
  if (ax >= ay) {
    const int mc = MAP_COLS > MP_VC ? MAP_COLS - MP_VC : 0;
    if (dx < 0 && mapColOff >= mc) return false;              // เลื่อนสุดขอบแล้ว -> ปัดต่อ = เปลี่ยนไปหน้าถัดไป/ก่อนหน้า
    if (dx > 0 && mapColOff <= 0)  return false;
    mapColOff += (dx < 0) ? 4 : -4;
  } else        mapRowOff += (dy < 0) ? 4 : -4;
  mapClampOff();
  mapPanHold = millis() + 6000;
  mapDirtyAll = true;
  return true;
}

static void mapSelectCell(int gi, int gc) {
  static const char* NM[3] = {"INJ", "AF", "IGT"};
  int r0, r1; mapRowRange(gi, r0, r1);
  MapAgg a; mapAggregate(r0, r1, gc, gc, a);
  int lo = mapRowRpm(gi), hi = lo + MP_SPAN - MAP_RPM_STEP; if (hi > MAP_RPM_MAX) hi = MAP_RPM_MAX; if (lo < MAP_RPM_MIN) lo = MAP_RPM_MIN;
  snprintf(mapInfo, sizeof mapInfo, "%d-%d  TPS %.1f", lo, hi, MAP_TPS_AXIS[gc]);
  if (a.cnt) {
    char v[10]; mapFmtReal(v, sizeof v, a.v[MP_VIDX[mapTab]]);
    snprintf(mapInfo2, sizeof mapInfo2, "%s %s   N=%u", NM[mapTab], v, (unsigned)a.cnt);
  } else snprintf(mapInfo2, sizeof mapInfo2, "NO DATA");
  int og = mapSelGi, oc = mapSelGc;
  mapSelGi = gi; mapSelGc = gc; mapSelUntil = millis() + 8000;
  if (og >= 0) mapCell(og, oc);
  mapCell(gi, gc);
}
static bool mapTap(int x, int y) {
  // แท็บ INJ / AF / IGT (แถวปุ่มล่างสุด)
  for (int i = 0; i < 3; i++) if (hit(x, y, MP_BX[i], MP_BTN_Y, MP_BW, MP_BTN_H)) {
    if (mapTab != i) { mapTab = i; mapSelGi = mapSelGc = -1; mapTabs(); mapDirtyAll = true; }
    return true;
  }
  // ป้าย GRID (มุมซ้ายบน) -> ส่ง CSV ออก Serial
  if (y < 20 && x < 64) { mapSetMsg("CSV -> SERIAL 115200", C_CYAN); mapDumpCsv(Serial); mapSetMsg("CSV SENT", N_GRN); return true; }
  // ปุ่ม CLEAR (กด 2 ครั้ง) / REC
  if (hit(x, y, MP_KX[1], MP_BTN_Y, MP_KW[1], MP_BTN_H)) {
    if (mapArmClr) { mapArmClr = 0; mapClear(true); mapDirtyAll = true; mapButtons(); mapSetMsg("MAP CLEARED", C_ORG); }
    else { mapArmClr = 1; mapArmUntil = millis() + 3000; mapButtons(); }
    return true;
  }
  if (hit(x, y, MP_KX[2], MP_BTN_Y, MP_KW[2], MP_BTN_H)) { recToggle(); mapButtons(); return true; }
  // แตะแถบเลื่อนแนวนอน (ใต้ตาราง) : ซ้าย/ขวาของตัวเลื่อน = เลื่อนทีละหน้า
  if (y >= MP_SBH_Y - 1 && y < MP_BTN_Y - 2 && x >= MP_X0) {
    int tw = MP_CW * MP_VC, mc = MAP_COLS - MP_VC; if (mc < 1) mc = 1;
    int thw = tw * MP_VC / MAP_COLS; if (thw < 14) thw = 14;
    int tx = MP_X0 + (tw - thw) * mapColOff / mc;
    if (x < tx) mapColOff -= MP_VC; else if (x > tx + thw) mapColOff += MP_VC; else return true;
    mapClampOff(); mapPanHold = millis() + 6000; mapDirtyAll = true; return true;
  }
  // แตะแถบเลื่อนแนวตั้ง (ขอบขวาตาราง)
  if (x >= MP_SBV_X - 1 && y >= MP_Y0 && y < MP_Y0 + MP_RH * MP_VR) {
    int th = MP_RH * MP_VR, mr = MP_NROWS - MP_VR; if (mr < 1) mr = 1;
    int thh = th * MP_VR / MP_NROWS; if (thh < 14) thh = 14;
    int ty = MP_Y0 + (th - thh) * mapRowOff / mr;
    if (y < ty) mapRowOff -= MP_VR; else if (y > ty + thh) mapRowOff += MP_VR; else return true;
    mapClampOff(); mapPanHold = millis() + 6000; mapDirtyAll = true; return true;
  }
  // แตะที่ช่องตาราง = ดูค่าของช่องนั้น
  if (x >= MP_X0 && x < MP_X0 + MP_CW * MP_VC && y >= MP_Y0 && y < MP_Y0 + MP_RH * MP_VR) {
    int gi = mapRowOff + (y - MP_Y0) / MP_RH, gc = mapColOff + (x - MP_X0) / MP_CW;
    if (gi < MP_NROWS && gc < MAP_COLS) mapSelectCell(gi, gc);
    return true;
  }
  return y >= MP_HDR_Y;                                           // หัวตาราง/แถบสถานะ: ไม่ทำอะไร
}

// ============================================================
//  PAGE 4 : DATA  (ค่าทั้งหมดที่แปลงแล้ว 20 รายการ)
// ============================================================
constexpr int DROWS = 10;
constexpr int DROW_H = 19;
static const char* DLABEL[20] = {
  "RPM", "TPS V", "TPS %", "TPS 100%", "TPS RAW", "EOT V", "EOT C", "BATT V", "INJ ms", "INJ %",
  "SPARK", "LTFT", "STFT", "O2 V", "AFR", "MODE", "GEAR", "SCS", "PUMP", "ECU"};
static Field fData[20];
static uint32_t dataT = 0;
static Field fHead;

static void pageHead(const char* title) {            // ชื่อหน้า (ซ้าย) + แจ้งเตือน/แรงดัน (ขวา)
  txt(8, 10, title, 2, C_YEL, C_BG, ML_DATUM);
  fHead.set(312, 10, 90, 2, MR_DATUM);
}
static void pageHeadUpdate(uint32_t now) {
  char b[16]; uint16_t c = C_DIM;
  if (g_tempAct || g_shiftAct || g_bounceAct) {
    c = g_tempAct ? C_RED : (g_shiftAct ? C_YEL : C_MAG);
    snprintf(b, sizeof b, "%s", ((now / 250) & 1) ? (g_tempAct ? "HOT!" : (g_shiftAct ? "SHIFT!" : "BOUNCE")) : "");
  }
  else if (curDtcCount > 0) { snprintf(b, sizeof b, "DTC %u", curDtcCount); c = C_RED; }
  else if (ST == ECU_ONLINE) { snprintf(b, sizeof b, "%.1fV", sBatt); c = colBatt(sBatt); }
  else snprintf(b, sizeof b, "--.-V");
  fHead.draw(b, c);
}
static void dataEnter() {
  skBegin();
  pageHead("DATA");
  for (int i = 0; i < 20; i++) {
    const int x = 5 + (i % 4) * 79, y = 20 + (i / 4) * 44;
    skGlass(x, y, 76, 42, skEdge());
    txt(x + 5, y + 5, DLABEL[i], 1, C_YEL, C_BG, TL_DATUM);
    fData[i].set(x + 71, y + 29, 66, (i == 16 || i == 19) ? 2 : 4, MR_DATUM);
  }
  dataT = 0;
}
static void dataUpdate(uint32_t now) {
  if (now - dataT < 90) return;
  dataT = now;
  pageHeadUpdate(now);
  char b[24];
  uint16_t w = C_TXT;
  snprintf(b, sizeof b, "%u", D.rpm);            fData[0].draw(b, colRpm(D.rpm));
  snprintf(b, sizeof b, "%.2f", D.tpsV);         fData[1].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.tpsPct);       fData[2].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.tps100);       fData[3].draw(b, C_CYAN);
  snprintf(b, sizeof b, "%u", D.tpsRaw);         fData[4].draw(b, w);
  snprintf(b, sizeof b, "%.2f", D.eotV);         fData[5].draw(b, w);
  snprintf(b, sizeof b, "%.0f", D.eotC);         fData[6].draw(b, colEot(D.eotC));
  snprintf(b, sizeof b, "%.1f", D.batt);         fData[7].draw(b, colBatt(D.batt));
  snprintf(b, sizeof b, "%.2f", D.injMs);        fData[8].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.injDuty);      fData[9].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.spark);        fData[10].draw(b, w);
  snprintf(b, sizeof b, "%.3f", D.ltft);         fData[11].draw(b, w);
  snprintf(b, sizeof b, "%.3f", D.stft);         fData[12].draw(b, w);
  snprintf(b, sizeof b, "%.2f", D.o2V);          fData[13].draw(b, w);
  snprintf(b, sizeof b, "%.1f", D.afr);          fData[14].draw(b, colAfr(D.afr));
  snprintf(b, sizeof b, "%u", D.mode);           fData[15].draw(b, w);
  fData[16].draw(D.neutral ? "NEUTRAL" : "IN GEAR", D.neutral ? C_GREEN : C_TXT);
  fData[17].draw(D.scsOn ? "ON" : "OFF", D.scsOn ? C_GREEN : C_DIM);
  fData[18].draw(D.pump ? "ON" : "OFF", D.pump ? C_GREEN : C_DIM);
  if (D.hasId) ecuIdShort(D, b, sizeof b); else snprintf(b, sizeof b, "%s", (ST == ECU_ONLINE && !D.idGaveUp) ? "READING" : "--");
  fData[19].draw(b, C_YEL);
}
static bool dataTap(int, int) { return false; }
static void dataLeave() {}

// ============================================================
//  PAGE 5 : DTC
// ============================================================
static bool dtcHist = false;
static int dtcScroll = 0;
static DtcInfo dtcInfo;
static uint32_t dtcPollT = 0;
static uint32_t dtcSig = 0xFFFFFFFF;
static uint8_t armed = 0;               // 1 = CLEAR, 2 = RESET
static uint32_t armedUntil = 0;
static char dtcMsg[40] = "";
static uint16_t dtcMsgCol = C_DIM;
static CmdResult pDtc = CMD_NONE, pClr = CMD_NONE, pRst = CMD_NONE;
static Field fDtcMsg;

static void dtcTabs() {
  button(4, 26, 152, 26, "CURRENT", dtcHist ? C_DIM : C_TXT, dtcHist ? C_PANEL : dimc(C_RED, 2), dtcHist ? C_EDGE : C_RED);
  button(164, 26, 152, 26, "HISTORY", dtcHist ? C_TXT : C_DIM, dtcHist ? dimc(C_YEL, 2) : C_PANEL, dtcHist ? C_YEL : C_EDGE);
}

static void dtcButtons() {
  // ปุ่มล่าง y = 200..236 (เต็มจอ 240)
  // ใช้คำภาษาอังกฤษเดิม เพื่อให้ระบบแปลไทยของโปรเจกต์แสดงคำว่า อ่านรหัส / ล้าง / รีเซ็ต ECU ตามปกติ
  button(4, 200, 100, 36, "READ", C_TXT, dimc(C_CYAN, 2), C_CYAN);
  if (armed == 1) button(110, 200, 100, 36, "CONFIRM?", C_BG, C_ORG, C_ORG);
  else button(110, 200, 100, 36, "CLEAR", C_TXT, dimc(C_ORG, 2), C_ORG);
  if (armed == 2) button(216, 200, 100, 36, "CONFIRM?", C_BG, C_ORG, C_ORG);
  else button(216, 200, 100, 36, "RESET ECU", C_TXT, dimc(C_RED, 2), C_RED);
}

static const DtcList& dtcCur() { return dtcHist ? dtcInfo.hist : dtcInfo.cur; }

static void dtcDrawList() {
  // ปรับความสูงตารางรายการโค้ดให้จบที่ y = 150 (แสดงหน้าละ 5 รายการ) เพื่อเปิดพื้นที่ด้านล่าง
  skWipe(0, 54, SCREEN_W, 124);                     // รายการโค้ดเสีย y = 56..174 (5 แถว แถวละ 24 พิกเซล)
  const DtcList& L = dtcCur();
  if (!dtcInfo.valid) {
    txt(160, 116, "PRESS READ", 4, C_DIM, C_BG, MC_DATUM);
    return;
  }
  if (L.count == 0) {
    txt(160, 116, "NO CODES", 4, C_GREEN, C_BG, MC_DATUM);
    return;
  }
  for (int r = 0; r < 5; r++) {
    int i = dtcScroll + r;
    if (i >= L.count) break;
    char code[8]; const char* desc;
    dtcFormat(L.code[i], code, &desc);
    int y = 56 + r * 24;
    skGlass(4, y, 272, 22, skEdge());
    txt(12, y + 11, code, 2, dtcHist ? C_YEL : C_RED, C_BG, ML_DATUM);
    txt(78, y + 11, desc, 2, C_TXT, C_BG, ML_DATUM);
  }
  if (L.count > 5) {
    tft.fillTriangle(298, 62, 286, 84, 310, 84, dtcScroll > 0 ? C_CYAN : C_EDGE);
    tft.fillTriangle(298, 168, 286, 146, 310, 146, (dtcScroll + 5 < L.count) ? C_CYAN : C_EDGE);
  }
}

static void dtcSetMsg(const char* m, uint16_t c) {
  snprintf(dtcMsg, sizeof dtcMsg, "%s", m); dtcMsgCol = c;
  skShow(2, 178, 316, 20);                  // ล้างข้อความเดิม (อยู่ใต้รายการ y = 178..198 เหนือปุ่ม y = 200)
  fDtcMsg.reset();
}

static void dtcEnter() {
  skBegin();
  pageHead("DTC");
  dtcTabs(); dtcButtons();
  fDtcMsg.set(160, 188, 316, 2, MC_DATUM);  // ข้อความแจ้งเตือนกลาง y = 188
  dtcSig = 0xFFFFFFFF; dtcPollT = 0; armed = 0;
  pDtc = ecuDtcStatus(); pClr = ecuClearStatus(); pRst = ecuResetStatus();
  ecuGetDtc(dtcInfo);
}

static void dtcUpdate(uint32_t now) {
  if (now - dtcPollT > 250) { dtcPollT = now; ecuGetDtc(dtcInfo); }
  if (armed && now > armedUntil) { armed = 0; dtcButtons(); }

  CmdResult d = ecuDtcStatus(), c = ecuClearStatus(), r = ecuResetStatus();
  char b[40];
  if (d != pDtc) {
    pDtc = d;
    if (d == CMD_PENDING) dtcSetMsg("Reading codes...", C_CYAN);
    else if (d == CMD_OK) { snprintf(b, sizeof b, "Read OK: %u now / %u history", dtcInfo.cur.count, dtcInfo.hist.count); dtcSetMsg(b, C_GREEN); }
    else if (d == CMD_FAIL) dtcSetMsg("Read failed (no ECU reply)", C_RED);
  }
  if (c != pClr) {
    pClr = c;
    if (c == CMD_PENDING) dtcSetMsg("Clearing codes...", C_CYAN);
    else if (c == CMD_OK) dtcSetMsg("Codes cleared OK", C_GREEN);
    else if (c == CMD_FAIL) dtcSetMsg("Clear failed", C_RED);
  }
  if (r != pRst) {
    pRst = r;
    if (r == CMD_PENDING) dtcSetMsg("Resetting ECU...", C_CYAN);
    else if (r == CMD_OK) dtcSetMsg("ECU reset OK", C_GREEN);
    else if (r == CMD_FAIL) dtcSetMsg("Reset failed", C_RED);
  }
  pageHeadUpdate(now);
  fDtcMsg.draw(dtcMsg, dtcMsgCol);

  const DtcList& L = dtcCur();
  uint32_t sig = (dtcInfo.valid ? 1 : 0) | (L.count << 1) | (dtcScroll << 8) | ((dtcHist ? 1 : 0) << 12);
  for (int i = 0; i < L.count; i++) sig = sig * 31 + L.code[i];
  if (sig != dtcSig) { dtcSig = sig; dtcDrawList(); }
}

static bool dtcTap(int x, int y) {
  bool live = (ST == ECU_ONLINE);
  if (hit(x, y, 4, 26, 152, 26))   { dtcHist = false; dtcScroll = 0; dtcTabs(); dtcSig = 0xFFFFFFFF; return true; }
  if (hit(x, y, 164, 26, 152, 26)) { dtcHist = true;  dtcScroll = 0; dtcTabs(); dtcSig = 0xFFFFFFFF; return true; }
  if (hit(x, y, 280, 56, 40, 60)) { if (dtcScroll > 0) { dtcScroll--; dtcSig = 0xFFFFFFFF; } return true; }
  if (hit(x, y, 280, 116, 40, 60)) { if (dtcScroll + 5 < dtcCur().count) { dtcScroll++; dtcSig = 0xFFFFFFFF; } return true; }
  if (hit(x, y, 4, 200, 100, 36)) {
    armed = 0; dtcButtons();
    if (!live) dtcSetMsg("ECU not connected", C_RED); else ecuReadDtc();
    return true;
  }
  if (hit(x, y, 110, 200, 100, 36)) {
    if (!live) { dtcSetMsg("ECU not connected", C_RED); return true; }
    if (armed == 1) { armed = 0; dtcButtons(); ecuClearDtc(); }
    else { armed = 1; armedUntil = millis() + 3000; dtcButtons(); }
    return true;
  }
  if (hit(x, y, 216, 200, 100, 36)) {
    if (!live) { dtcSetMsg("ECU not connected", C_RED); return true; }
    if (armed == 2) { armed = 0; dtcButtons(); ecuResetEcu(); }
    else { armed = 2; armedUntil = millis() + 3000; dtcButtons(); }
    return true;
  }
  return false;
}

static void dtcLeave() { armed = 0; }

// ============================================================
//  PAGE 6 : SYS  (ข้อมูลระบบอย่างเดียว ; การตั้งค่าทั้งหมดอยู่ในหน้าปัดชุดตั้งค่าถัดไป)
// ============================================================
static Field fSys[7];
static uint32_t sysT = 0;
static const char* SYSL[7] = {"STATUS", "ECU ID", "FLASH COUNT", "UPDATE RATE", "ERRORS", "FREE HEAP", "UPTIME"};

static void sysEnter() {
  skBegin();
  pageHead("SYS");
  skGlass(4, 24, 312, 176, skEdge());                 // แผงข้อมูล y = 24..200 (7 แถว แถวละ 25 พิกเซล)
  for (int i = 0; i < 7; i++) {
    int y = 26 + i * 25;
    txt(12, y + 12, SYSL[i], 2, C_YEL, C_BG, ML_DATUM);
    fSys[i].set(308, y + 12, 190, 2, MR_DATUM);   // ชื่อรุ่นยาวสุด 22 ตัวอักษร (~176 px) ต้องกว้างพอล้างของเก่า
  }
  button(4, 204, 312, 32, "RECONNECT", C_TXT, C_PANEL, C_YEL);   // ปุ่มล่าง y = 204..236 (เต็มจอ 240)
  sysT = 0;
}
static void sysUpdate(uint32_t now) {
  pageHeadUpdate(now);
  if (now - sysT < 400) return;
  sysT = now;
  char b[32];
  const char* s = ST == ECU_ONLINE ? "ONLINE" : ST == ECU_CONNECTING ? "CONNECTING" : "DISABLED";
  uint16_t c = ST == ECU_ONLINE ? C_GREEN : ST == ECU_CONNECTING ? C_YEL : C_DIM;
  if (ST == ECU_ONLINE) { snprintf(b, sizeof b, "%s  PEAK %u", s, (unsigned)D.peakRpm); fSys[0].draw(b, c); }   // แสดงรอบสูงสุดต่อท้ายสถานะ
  else fSys[0].draw(s, c);
  {                                                           // รหัส ECU : "เบอร์สั้น + รหัส hex" สลับกับ "ชื่อรุ่นรถ" ทุก 3 วิ (ถ้าพบในตาราง)
    char hx[16], sh[24]; const char* mdl; const char* prt; bool ap;
    ecuIdHex(D, hx, sizeof hx);
    if (!D.hasId) fSys[1].draw((ST == ECU_ONLINE && !D.idGaveUp) ? "READING..." : "--", C_DIM);
    else if (ecuIdLookup(D, &mdl, &prt, &ap)) {
      if ((now / 3000) & 1) { snprintf(b, sizeof b, "%s%.22s", ap ? "~" : "", mdl); fSys[1].draw(b, C_YEL); }
      else { ecuIdShort(D, sh, sizeof sh); snprintf(b, sizeof b, "%s %s", sh, hx); fSys[1].draw(b, C_TXT); }
    } else fSys[1].draw(hx, C_TXT);                           // ไม่อยู่ในตาราง -> โชว์รหัส hex
  }
  if (D.hasFlash) snprintf(b, sizeof b, "%u", D.flashCount); else snprintf(b, sizeof b, "%s", (ST == ECU_ONLINE && !D.idGaveUp) ? "READING..." : "--");
  if (D.recovery) { size_t k = strlen(b); snprintf(b + k, sizeof b - k, "  RECOVERY %s", D.recovery == 1 ? "OK" : "ERR"); }
  fSys[2].draw(b, D.recovery == 2 ? C_ORG : C_TXT);
  snprintf(b, sizeof b, "%.1f Hz", ecuRateHz()); fSys[3].draw(b, C_TXT);
  snprintf(b, sizeof b, "%lu", (unsigned long)ecuErrors()); fSys[4].draw(b, ecuErrors() ? C_ORG : C_TXT);
  snprintf(b, sizeof b, "%u KB", (unsigned)(ESP.getFreeHeap() / 1024)); fSys[5].draw(b, C_TXT);
  uint32_t sec = now / 1000;
  snprintf(b, sizeof b, "%02lu:%02lu:%02lu", (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60), (unsigned long)(sec % 60));
  fSys[6].draw(b, C_TXT);
}
static void savePrefs() {
  prefs.putUChar("bri", g_bri);
  prefs.putUChar("pg5", (uint8_t)g_page);
  prefs.putBool("ecu", ecuEnabled());
  prefs.putUChar("lang", g_lang);
  prefs.putBool("rec", g_mapRec);
  prefs.putBool("tOn", g_tempOn);
  prefs.putUChar("tC", g_tempC);
  prefs.putBool("sOn", g_shiftOn);
  prefs.putUShort("sR", g_shiftRpm);
  prefs.putUChar("veh", ecuProfile());
  prefs.putUChar("afr", ecuAfrMode());
  prefs.putUChar("spd", g_spdSrc);
  prefs.putBool("bnOn", g_bounceOn);
 prefs.putBool("day", g_dayMode);
 
}
static bool sysTap(int x, int y) {
  if (hit(x, y, 4, 204, 312, 32)) { ecuReconnect(); return true; }
  return false;
}
static void sysLeave() {}

// ============================================================
//  หน้าตั้งค่า 5 หน้า (ปัดซ้าย-ขวาเจอเองเหมือนหน้าเกจ ไม่มีเมนู ไม่ต้องกดเข้า-ออก)
//   1/5 ALERT   : เตือนเครื่องร้อน / เตือนเปลี่ยนเกียร์
//   2/5 VEHICLE : เตือนโหมดเด้ง / รุ่นรถ / แหล่งความเร็ว / บันทึกแมพ
//   3/5 DISPLAY : ความสว่าง / ภาษา / โหมดกลางวัน
//   4/5 PHONE   : Wi-Fi มือถือ (เปิด-ปิด / ชื่อ / รหัส / จำนวนเครื่องที่ต่อ / ความเร็ว GPS)
//   5/5 QR      : QR เข้า Wi-Fi + QR เปิดหน้าแอป
//  แตะที่ปุ่ม/ตัวเลขเพื่อเปลี่ยนค่าได้ทันที ค่าทุกอย่างจำไว้ใน flash
//  แจ้งเตือนแสดงที่หน้า HOME (แบนเนอร์กระพริบ) และแถบบนของหน้าอื่น
// ============================================================
constexpr int ST_N = 6;
static const char* const ST_TITLE[ST_N] = {"ALERT SETTINGS", "VEHICLE", "DISPLAY", "PHONE LINK", "SCAN QR", "AFR FORMULA"};

static void stHeader(int idx) {                                    // ชื่อหน้า + เลขหน้า + จุดบอกตำแหน่ง
  skBegin();
  txt(8, 10, ST_TITLE[idx], 2, C_YEL, C_BG, ML_DATUM);
  char b[8]; snprintf(b, sizeof b, "%d/%d", idx + 1, ST_N);
  txt(312, 10, b, 2, C_DIM, C_BG, MR_DATUM);
  for (int i = 0; i < ST_N; i++) tft.fillCircle(160 + (2 * i - (ST_N - 1)) * 7, 232, i == idx ? 3 : 2, i == idx ? C_YEL : skEdge());
}
static void stNoUpdate(uint32_t) {}
static bool stNoTap(int, int) { return true; }
static void stLeave() {}

// ---------- แถวมาตรฐาน (VEHICLE / DISPLAY) ----------
constexpr int SR_Y0 = 30, SR_H = 44;
static inline int srY(int r) { return SR_Y0 + r * SR_H; }
static void srClear(int r, const char* label) {
  int y = srY(r);
  skWipe(0, y, SCREEN_W, SR_H - 1);
  skGlass(4, y, 312, SR_H - 2, skEdge());
  txt(12, y + SR_H / 2 - 1, label, 2, C_YEL, N_BG, ML_DATUM);
}
static void srToggle(int r, bool on) {
  button(190, srY(r) + 6, 120, 30, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}

// ============================================================
//  1/5 ALERT  (เตือนเครื่องร้อน + เตือนเปลี่ยนเกียร์)
// ============================================================
static const int AL_Y[2] = {26, 104};          // 0 = อุณหภูมิ, 1 = เปลี่ยนเกียร์
constexpr int AL_H = 74;
static const int AL_BX[4] = {8, 58, 216, 266};
static Field fAlVal[2], fAlNow;
static uint32_t alNowT = 0;

static void alertToggle(int sec) {
  bool on = sec ? g_shiftOn : g_tempOn; int y = AL_Y[sec];
  button(232, y + 6, 76, 22, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}
static void alertValue(int sec) {
  char b[12]; bool on = sec ? g_shiftOn : g_tempOn;
  if (sec) snprintf(b, sizeof b, "%u", (unsigned)g_shiftRpm); else snprintf(b, sizeof b, "%u", (unsigned)g_tempC);
  fAlVal[sec].draw(b, on ? (sec ? K_YEL : K_RED) : C_DIM);
}
static void alertSection(int sec) {
  static const char* LB[2][4] = {{"-5", "-1", "+1", "+5"}, {"-500", "-100", "+100", "+500"}};
  int y = AL_Y[sec]; uint16_t acc = sec ? K_YEL : K_RED;
  chamfer2(4, y, 312, AL_H, 8, acc);
  txt(14, y + 17, sec ? "SHIFT ALERT (RPM)" : "HIGH TEMP ALERT (C)", 2, C_TXT, N_BG, ML_DATUM);
  for (int i = 0; i < 4; i++) button(AL_BX[i], y + 34, 46, 34, LB[sec][i], C_TXT, C_PANEL, acc);
  fAlVal[sec].set(160, y + 51, 100, 5, MC_DATUM, N_BG);
  alertToggle(sec); fAlVal[sec].reset(); alertValue(sec);
}
static void alertEnter() {
  stHeader(0);
  alertSection(0); alertSection(1);
  fAlNow.set(160, 196, 300, 1, MC_DATUM, N_BG); fAlNow.reset();
  alNowT = 0;
}
static void alertUpdate(uint32_t now) {            // แสดงค่าสดไว้ช่วยตัดสินใจตั้งค่า
  if (now - alNowT < 250) return;
  alNowT = now;
  char b[40];
  if (ST == ECU_ONLINE) snprintf(b, sizeof b, "NOW  ECT %.0f C   RPM %u", D.eotC, D.rpm);
  else snprintf(b, sizeof b, "NOW  --");
  fAlNow.draw(b, C_DIM);
}
static bool alertTap(int x, int y) {
  for (int sec = 0; sec < 2; sec++) {
    int y0 = AL_Y[sec];
    if (hit(x, y, 232, y0 + 4, 80, 26)) {
      if (sec) g_shiftOn = !g_shiftOn; else g_tempOn = !g_tempOn;
      alertToggle(sec); alertValue(sec); savePrefs(); return true;
    }
    if (y >= y0 + 34 && y < y0 + 68) {
      static const int STEP[2][4] = {{-5, -1, 1, 5}, {-500, -100, 100, 500}};
      for (int i = 0; i < 4; i++) {
        if (x < AL_BX[i] || x >= AL_BX[i] + 46) continue;
        if (sec) g_shiftRpm = (uint16_t)constrain((int)g_shiftRpm + STEP[1][i], SHIFT_ALERT_MIN, SHIFT_ALERT_MAX);
        else     g_tempC    = (uint8_t)constrain((int)g_tempC + STEP[0][i], TEMP_ALERT_MIN, TEMP_ALERT_MAX);
        alertValue(sec); savePrefs(); return true;
      }
    }
  }
  return true;
}

// ============================================================
//  2/5 VEHICLE  (เตือนโหมดเด้ง / รุ่นรถ / แหล่งความเร็ว / บันทึกแมพ)
// ============================================================
static void carRow(int r) {
  static const char* L[4] = {"BOUNCE ALRT", "MODEL", "SPEED", "MAP REC"};
  srClear(r, L[r]);
  const int y = srY(r) + 6;
  if (r == 0) srToggle(0, g_bounceOn);
  if (r == 1) {
    const uint8_t p = ecuProfile();
    nButton(130, y, 180, 30, p == VEH_MANUAL ? "MANUAL" : (p == VEH_AUTO_CTS ? "AUTO-CTS" : "AUTO"), C_TXT, N_PANEL, p == VEH_MANUAL ? K_CYAN : K_ECU);
  }
  if (r == 2) {
    static const char* S[4] = {"AUTO", "ECU", "APP", "GPS"};   // APP = GPS มือถือ , GPS = โมดูล NEO-6M
    for (int i = 0; i < 4; i++) {
      bool on = g_spdSrc == i;
      const uint8_t lang = g_lang; if (i == 0) g_lang = 0;   // "อัตโนมัติ" ยาวเกินปุ่ม
      button(128 + i * 46, y, 44, 30, S[i], C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
      g_lang = lang;
    }
  }
  if (r == 3) srToggle(3, g_mapRec);
}
static void carEnter() {
  stHeader(1);
  for (int r = 0; r < 4; r++) carRow(r);
}
static bool carTap(int x, int y) {
  if (y < SR_Y0 || y >= SR_Y0 + 4 * SR_H) return true;
  const int r = (y - SR_Y0) / SR_H;
  if (r == 0)      { if (!hit(x, y, 186, srY(0), 128, SR_H)) return true; g_bounceOn = !g_bounceOn; }
  else if (r == 1) { if (x < 126 || x >= 314) return true; ecuSetProfile((ecuProfile() + 1) % VEH_COUNT); }
  else if (r == 2) { if (x < 126 || x >= 128 + 4 * 46) return true; g_spdSrc = (uint8_t)constrain((x - 128) / 46, 0, 3); }
  else             { if (!hit(x, y, 186, srY(3), 128, SR_H)) return true; recToggle(); }
  carRow(r); savePrefs();
  return true;
}

// ============================================================
//  3/5 DISPLAY  (ความสว่าง / ภาษา / โหมดกลางวัน)
// ============================================================
static void dispBar(int r) {
  int y = srY(r) + 8;
  tft.fillRoundRect(170, y, 104, 26, 3, C_PANEL);
  tft.drawRoundRect(170, y, 104, 26, 3, C_EDGE);
  int w = (g_bri - 10) * 98 / 245;
  tft.fillRoundRect(173, y + 3, w < 1 ? 1 : w, 20, 2, C_YEL);
}
static void dispRow(int r) {
  static const char* L[4] = {"LIGHT", "LANGUAGE", "DAY MODE", "TOUCH"};
  srClear(r, L[r]);
  const int y = srY(r) + 6;
  if (r == 0) { button(130, y, 36, 30, "-", C_TXT, C_PANEL, C_EDGE); dispBar(0); button(278, y, 36, 30, "+", C_TXT, C_PANEL, C_EDGE); }
  if (r == 1) langButton(190, y, 120, 30);
  if (r == 2) srToggle(2, g_dayMode);
  if (r == 3) {                                                     // ปรับเทียบทัช 5 จุด / กลับค่าโรงงาน
    button(130, y, 118, 30, "CALIBRATE", C_TXT, C_PANEL, C_EDGE);
    button(252, y, 62, 30, "RESET", C_TXT, C_PANEL, C_EDGE);
    txt(12, srY(3) + 35, touchCalValid() ? "CUSTOM" : "FACTORY", 1, touchCalValid() ? C_GREEN : C_DIM, N_BG, ML_DATUM);
  }
}
static void dispEnter() {
  stHeader(2);
  for (int r = 0; r < 4; r++) dispRow(r);
}
static bool dispTap(int x, int y) {
  if (y < SR_Y0 || y >= SR_Y0 + 4 * SR_H) return true;
  const int r = (y - SR_Y0) / SR_H;
  if (r == 0) {
    if (x >= 126 && x < 168)      setBrightness(g_bri > 35 ? g_bri - 25 : 10);
    else if (x >= 274)            setBrightness(g_bri < 230 ? g_bri + 25 : 255);
    else if (x >= 168)            setBrightness((uint8_t)constrain(10 + (x - 173) * 245 / 98, 10, 255));
    else return true;
  } else if (r == 1) {
    langTap(x, y, 190, srY(1) + 6, 120, 30);                        // เปลี่ยนภาษา -> langApply วาดหน้านี้ใหม่เอง
    return true;
  } else if (r == 3) {
    if (hit(x, y, 126, srY(3), 124, SR_H)) { touchCalStart(); return true; }   // เริ่มปรับเทียบ 5 จุด (หน้าจอปกติหยุดวาดจนกว่าจะเสร็จ)
    if (!hit(x, y, 250, srY(3), 66, SR_H)) return true;
    touchCalReset();                                                          // กลับไปใช้ค่าทัชจากโรงงาน
  } else {
    if (!hit(x, y, 186, srY(2), 128, SR_H)) return true;
    g_dayMode = !g_dayMode;
    applyTheme(); savePrefs();
    dispEnter();                                                     // วาดทั้งหน้าใหม่ให้สีเปลี่ยนทันที
    return true;
  }
  dispRow(r); savePrefs();
  return true;
}

// ============================================================
//  4/5 PHONE LINK  (เชื่อมแอปมือถือ iOS/Android ผ่าน Wi-Fi ของเกจ)
//  มือถือเห็นหน้าจอเหมือนเกจ + ใช้ตั้งค่าได้ + ส่งความเร็ว GPS มาที่ช่อง SPEED
// ============================================================
static Field fPh[4];                       // 0 PHONES, 1 GPS SPEED, 2 NAME, 3 PASS
static uint32_t phT = 0, wrArmT = 0, wrDoneT = 0;
static uint8_t  wrState = 0;               // ปุ่มรีเซ็ต Wi-Fi : 0 ปกติ / 1 รอแตะยืนยัน / 2 รีเซ็ตแล้ว
static void phoneToggle() {
  bool on = mobileEnabled();
  button(232, 26, 76, 26, on ? "ON" : "OFF", C_TXT, on ? dimc(C_GREEN, 2) : C_PANEL, on ? C_GREEN : C_EDGE);
}
// ตัดข้อความ UTF-8 ให้ไม่เกิน maxBytes (ไม่ตัดกลางตัวอักษรไทย) ถ้าถูกตัดต่อท้ายด้วย ..
static void clipUtf8(char* dst, size_t cap, const char* src, size_t maxBytes) {
  size_t n = strlen(src); bool cut = false;
  if (n > maxBytes) { n = maxBytes; while (n > 0 && ((uint8_t)src[n] & 0xC0) == 0x80) n--; cut = true; }
  if (n + 3 > cap) n = cap > 3 ? cap - 3 : 0;
  memcpy(dst, src, n); dst[n] = 0;
  if (cut) strcat(dst, "..");
}
static void wifiResetBtn() {
  const char* lb = wrState == 1 ? "TAP AGAIN TO CONFIRM" : (wrState == 2 ? "WI-FI RESET" : "RESET WI-FI TO FACTORY");
  const uint16_t edge = wrState == 1 ? C_ORG : (wrState == 2 ? C_GREEN : C_EDGE);
  const uint16_t fill = wrState == 1 ? dimc(C_ORG, 2) : (wrState == 2 ? dimc(C_GREEN, 2) : C_PANEL);
  button(4, 176, 312, 28, lb, C_TXT, fill, edge);
}
static void wifiEnter() {
  stHeader(3);
  skGlass(4, 22, 312, 150, skEdge());
  txt(8, 39, "WI-FI", 2, C_YEL, N_BG, ML_DATUM);     phoneToggle();
  txt(8, 66, "NAME", 2, C_YEL, N_BG, ML_DATUM);      fPh[2].set(312, 66, 230, 2, MR_DATUM, N_BG);
  txt(8, 89, "PASS", 2, C_YEL, N_BG, ML_DATUM);      fPh[3].set(312, 89, 230, 2, MR_DATUM, N_BG);
  txt(8, 112, "OPEN", 2, C_YEL, N_BG, ML_DATUM);     txt(312, 112, "192.168.4.1", 2, C_TXT, N_BG, MR_DATUM);
  txt(8, 135, "PHONES", 2, C_YEL, N_BG, ML_DATUM);   fPh[0].set(312, 135, 110, 2, MR_DATUM, N_BG);
  txt(8, 158, "GPS SPEED", 2, C_YEL, N_BG, ML_DATUM); fPh[1].set(312, 158, 120, 2, MR_DATUM, N_BG);
  wrState = 0; wifiResetBtn();
  txt(160, 218, "SWIPE FOR QR", 2, C_GREEN, N_BG, MC_DATUM);
  for (int i = 0; i < 4; i++) fPh[i].reset();
  phT = 0;
}
static void wifiUpdate(uint32_t now) {
  if (wrState == 1 && now - wrArmT > 4000) { wrState = 0; wifiResetBtn(); }      // ไม่ยืนยันภายใน 4 วิ = ยกเลิก
  if (wrState == 2 && now - wrDoneT > 3000) { wrState = 0; wifiResetBtn(); }
  if (now - phT < 300) return;
  phT = now;
  char b[24], ss[33], pw[64], d[40];
  mobileWifiGet(ss, sizeof ss, pw, sizeof pw);                                   // ชื่อ/รหัสที่ใช้จริง (เปลี่ยนจากแอปหรือรีเซ็ตแล้วอัปเดตเอง)
  clipUtf8(d, sizeof d, ss, 26); fPh[2].draw(d, C_TXT);
  clipUtf8(d, sizeof d, pw, 22); fPh[3].draw(d, C_TXT);
  if (!mobileEnabled()) fPh[0].draw("OFF", C_DIM);
  else { snprintf(b, sizeof b, "%d", mobileClients()); fPh[0].draw(b, mobileClients() ? C_GREEN : C_DIM); }
  float kmh;
  if (gpsSpeed(kmh) || mobileSpeed(kmh)) { snprintf(b, sizeof b, "%.0f km/h", kmh); fPh[1].draw(b, C_GREEN); }
  else fPh[1].draw("--", C_DIM);
}
static bool wifiTap(int x, int y) {
  if (hit(x, y, 224, 24, 92, 34)) { mobileSetEnabled(!mobileEnabled()); phoneToggle(); return true; }
  if (hit(x, y, 4, 176, 312, 28)) {                                              // รีเซ็ตชื่อ/รหัส Wi-Fi เป็นค่าโรงงาน : แตะ 2 ครั้งเพื่อยืนยัน
    if (wrState == 1) { mobileWifiReset(); wrState = 2; wrDoneT = millis(); }
    else if (wrState == 0) { wrState = 1; wrArmT = millis(); }
    wifiResetBtn();
  }
  return true;
}

// ============================================================
//  5/5 QR  (1 = QR เข้า Wi-Fi ของเกจ (สแกนด้วยกล้องมือถือ) , 2 = QR เปิดหน้าแอป)
// ============================================================
static void qrEscape(char* o, size_t n, const char* s) {  // Wi-Fi QR: \ ; , : " ต้องใส่ \ นำหน้า
  size_t k = 0;
  for (; *s && k + 2 < n; s++) {
    if (*s == '\\' || *s == ';' || *s == ',' || *s == ':' || *s == '"') o[k++] = '\\';
    o[k++] = *s;
  }
  o[k] = 0;
}
// วาด QR (พื้นขาว โมดูลดำ) ลงกรอบ box x box ที่ (x0,y0) ; เลือกเวอร์ชันเล็กสุดที่ข้อความใส่ได้
static void qrDraw(int x0, int y0, int box, const char* text) {
  QRCode q; uint8_t buf[420];                              // เวอร์ชัน 10 ใช้ 407 ไบต์
  bool ok = false;
  static const uint8_t CAP_M[11] = {0, 14, 26, 42, 62, 84, 106, 122, 152, 180, 213};   // ความจุ byte-mode ECC M ของเวอร์ชัน 1..10 (ไลบรารีไม่เช็คความจุเอง ต้องเช็คก่อน) ; ชื่อ/รหัสยาว ๆ ที่ผู้ใช้ตั้งเองต้องใช้เวอร์ชันสูงขึ้น
  size_t len = strlen(text);
  for (uint8_t v = 2; v <= 10 && !ok; v++) if (len <= CAP_M[v]) ok = qrcode_initText(&q, buf, v, ECC_MEDIUM, text) == 0;
  tft.fillRect(x0, y0, box, box, 0xFFFF);
  if (!ok) { txt(x0 + box / 2, y0 + box / 2, "QR ERROR", 2, 0x0000, 0xFFFF, MC_DATUM); return; }
  int sc = box / (q.size + 6);                            // เว้นขอบขาว 3 โมดูลรอบ QR
  if (sc < 1) sc = 1;
  int ox = x0 + (box - q.size * sc) / 2, oy = y0 + (box - q.size * sc) / 2;
  for (int y = 0; y < q.size; y++)
    for (int x = 0; x < q.size; x++)
      if (qrcode_getModule(&q, x, y)) tft.fillRect(ox + x * sc, oy + y * sc, sc, sc, 0x0000);
}
static uint32_t qrRev = 0;
static void qrEnter() {
  stHeader(4);
  char ssid[33], pass[64], t[256], ss[72], pp[136], sd[40];
  mobileWifiGet(ssid, sizeof ssid, pass, sizeof pass); qrRev = mobileWifiRev();   // ชื่อ/รหัสที่ใช้จริง (ผู้ใช้เปลี่ยนได้จากแอป)
  qrEscape(ss, sizeof ss, ssid); qrEscape(pp, sizeof pp, pass);
  snprintf(t, sizeof t, "WIFI:T:WPA;S:%s;P:%s;;", ss, pp);
  qrDraw(6, 26, 150, t);                                   // QR 1 : Wi-Fi
  qrDraw(164, 26, 150, "http://192.168.4.1");              // QR 2 : แอป
  txt(81, 188, "1 JOIN WI-FI", 2, C_GREEN, N_BG, MC_DATUM);
  txt(239, 188, "2 OPEN APP", 2, C_GREEN, N_BG, MC_DATUM);
  clipUtf8(sd, sizeof sd, ssid, 30);
  txt(81, 204, sd, 1, C_DIM, N_BG, MC_DATUM);
  txt(239, 204, "192.168.4.1", 1, C_DIM, N_BG, MC_DATUM);
  if (!mobileEnabled()) txt(160, 216, "WI-FI IS OFF", 1, C_ORG, N_BG, MC_DATUM);
}

static void qrUpdate(uint32_t) { if (mobileWifiRev() != qrRev) qrEnter(); }       // ชื่อ/รหัสเปลี่ยน -> วาด QR ใหม่

#include "gauge_pages3.inc"
#include "gauge_pages4.inc"
#include "gauge_pages5.inc"
#include "gauge_pages6.inc"


// ============================================================
//  PAGE : FLASH ECU  (แฟลชผ่าน Wi-Fi : หน้านี้ไม่อยู่ในวงปัด เด้งขึ้นเองเฉพาะตอนกดแฟลช และล็อกหน้าจอจนกว่าจะจบ)
//   ใหญ่ ๆ : เปอร์เซ็นต์ + แถบ ; ตาราง : Start Offset / เช็คซัม / ที่อยู่ / เช็คซัมบล็อก / ไฟล์ / CRC32 / ส่งซ้ำ / สถานะ ECU / ID
// ============================================================
static const char* const FL_PH[8] = {"IDLE", "PREPARE", "ERASE", "WRITE", "FINISH", "DONE", "ERROR", "ABORTED"};
constexpr int FL_BX = 8, FL_BY = 78, FL_BW = 304, FL_BH = 16;
static Field fFlPh, fFlDry, fFlBlk, fFlTm, fFlMsg, fFlWarn;
static Field fFlV[6];
static FlashStatus flS;
static uint32_t flT = 0;
static int flPctDrawn = -1, flBarDrawn = -1;
static uint16_t flBarCol = 0;
static uint8_t flBtnState = 0;           // 1 = ปุ่ม CLOSE วาดอยู่
static uint8_t flRetPage = 0;            // หน้าที่เด้งมา (กลับไปหน้านี้ตอนกด CLOSE)

static void flDrawPct(int pct) {
  char b[8]; snprintf(b, sizeof b, "%d", pct);
  tft.setTextDatum(TR_DATUM); tft.setTextPadding(100); tft.setTextColor(C_TXT, C_BG);
  tft.drawString(b, 108, 24, 7);
  tft.setTextPadding(0);
}
static void flDrawBar(int pct, uint16_t col) {
  const int iw = FL_BW - 2;
  const int w = iw * pct / 100;
  if (w == flBarDrawn && col == flBarCol) return;
  flBarDrawn = w; flBarCol = col;
  if (w > 0) tft.fillRect(FL_BX + 1, FL_BY + 1, w, FL_BH - 2, col);
  if (w < iw) tft.fillRect(FL_BX + 1 + w, FL_BY + 1, iw - w, FL_BH - 2, C_GRID);
}
static void flEnter() {
  tft.fillScreen(C_BG);
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, 20, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 1));
  for (int x = 0; x < SCREEN_W; x++) tft.drawPixel(x, 21, dimc(lerpc(C_CYAN, C_PURP, x / (float)SCREEN_W), 3));
  txt(8, 10, "FLASH ECU", 2, C_TXT, C_BG, ML_DATUM);
  fFlPh.set(314, 10, 84, 2, MR_DATUM);
  fFlDry.set(160, 10, 70, 2, MC_DATUM);
  txt(114, 52, "%", 4, C_DIM, C_BG, TL_DATUM);
  txt(150, 36, "BLOCK", 1, C_DIM, C_BG, ML_DATUM);  fFlBlk.set(314, 36, 110, 2, MR_DATUM);
  txt(150, 58, "TIME",  1, C_DIM, C_BG, ML_DATUM);  fFlTm.set(314, 58, 130, 2, MR_DATUM);
  tft.drawRect(FL_BX, FL_BY, FL_BW, FL_BH, C_EDGE);
  static const char* const LB[6] = {"START OFFSET", "CHECKSUM  CRC32", "ADDR  BLOCK CK", "FILE  FILE ID", "RETRY  ECU STATUS", "ECU ID"};
  for (int i = 0; i < 6; i++) {
    const int y = 105 + i * 17;
    txt(6, y, LB[i], 1, C_DIM, C_BG, ML_DATUM);
    fFlV[i].set(314, y, 150, 2, MR_DATUM);
  }
  fFlMsg.set(160, 205, 312, 2, MC_DATUM);
  fFlWarn.set(160, 227, 312, 2, MC_DATUM);
  flPctDrawn = -1; flBarDrawn = -1; flBarCol = 0; flBtnState = 0; flT = 0;
}
static void flUpdate(uint32_t now) {
  if (now - flT < 120) return;
  flT = now;
  flashGet(flS);
  const FlashStatus& s = flS;
  const uint8_t ph = s.phase < 8 ? s.phase : 0;
  const bool act = flashActiveOf(ph), fin = ph >= FP_DONE;
  uint16_t pc = ph == FP_WRITE ? C_CYAN : (ph == FP_DONE ? C_GREEN : (ph == FP_ERROR ? C_RED : (ph == FP_ABORT ? C_ORG : (act ? C_YEL : C_DIM))));
  fFlPh.draw(FL_PH[ph], pc);
  fFlDry.draw(s.dry && ph != FP_IDLE ? "DRY RUN" : "", C_ORG);

  int pct = (ph >= FP_FINISH && ph != FP_ERROR && ph != FP_ABORT) ? 100 : (s.blocksTotal ? (int)(s.blocksDone * 100UL / s.blocksTotal) : 0);
  if (pct != flPctDrawn) { flPctDrawn = pct; flDrawPct(pct); }
  flDrawBar(pct, ph == FP_DONE ? C_GREEN : (ph == FP_ERROR ? C_RED : (ph == FP_ABORT ? C_ORG : (ph == FP_WRITE ? C_CYAN : C_YEL))));

  char b[40];
  if (s.blocksTotal) { snprintf(b, sizeof b, "%u / %u", (unsigned)s.blocksDone, (unsigned)s.blocksTotal); fFlBlk.draw(b, C_TXT); } else fFlBlk.draw("--", C_DIM);
  {
    uint32_t e = s.elapsedMs / 1000;
    if (act || fin) {
      if (ph == FP_WRITE && s.blocksDone > 3 && s.blocksTotal > s.blocksDone) {
        uint32_t eta = (uint32_t)((float)s.elapsedMs / s.blocksDone * (s.blocksTotal - s.blocksDone) / 1000.0f);
        snprintf(b, sizeof b, "%02lu:%02lu / -%02lu:%02lu", (unsigned long)(e / 60), (unsigned long)(e % 60), (unsigned long)(eta / 60), (unsigned long)(eta % 60));
      } else snprintf(b, sizeof b, "%02lu:%02lu", (unsigned long)(e / 60), (unsigned long)(e % 60));
      fFlTm.draw(b, C_TXT);
    } else fFlTm.draw("--", C_DIM);
  }
  const bool ld = s.loaded;
  snprintf(b, sizeof b, "%lX", (unsigned long)(s.baseAddr + s.startOff));                     fFlV[0].draw(ld ? b : "--", C_TXT);
  snprintf(b, sizeof b, "%X  CRC %08lX", (unsigned)s.sum16, (unsigned long)s.crc32); fFlV[1].draw(ld ? b : "--", C_YEL);
  { const uint32_t a = s.curAddr ? s.curAddr : s.firstAddr;
    if (s.curAddr) snprintf(b, sizeof b, "0x%05lX  0x%04X", (unsigned long)a, (unsigned)s.curCk); else snprintf(b, sizeof b, "0x%05lX  --", (unsigned long)a);
    fFlV[2].draw(ld ? b : "--", C_TXT); }
  snprintf(b, sizeof b, "%lu B  %s", (unsigned long)s.fileSize, s.fileId);          fFlV[3].draw(ld ? b : "--", C_GREEN);
  if (s.ecuStatus == 0xFF) snprintf(b, sizeof b, "%u  --", (unsigned)s.retries); else snprintf(b, sizeof b, "%u  %02X", (unsigned)s.retries, s.ecuStatus);
  fFlV[4].draw(b, s.retries ? C_ORG : C_TXT);
  if (s.hasEcuId) snprintf(b, sizeof b, "%02X%02X%02X%02X%02X", s.ecuId[0], s.ecuId[1], s.ecuId[2], s.ecuId[3], s.ecuId[4]);
  else ecuIdHex(D, b, sizeof b);
  fFlV[5].draw(b, C_TXT);

  const char* m = s.msg; uint16_t mc = C_CYAN;
  if (ph == FP_IDLE) { m = ld ? "READY - START FROM PHONE" : "NO FILE - UPLOAD FROM PHONE"; mc = ld ? C_GREEN : C_DIM; }
  else if (ph == FP_DONE) mc = C_GREEN; else if (ph == FP_ERROR) mc = C_RED; else if (ph == FP_ABORT) mc = C_ORG; else mc = C_YEL;
  fFlMsg.draw(m, mc);

  if (act) {
    fFlWarn.draw(((now / 500) & 1) ? "DO NOT POWER OFF" : "", C_RED);
    flBtnState = 0;
  } else if (fin) {
    if (!flBtnState) { flBtnState = 1; fFlWarn.reset(); button(4, 214, 312, 24, "CLOSE", C_TXT, dimc(C_CYAN, 2), C_CYAN); }
  } else {
    if (flBtnState) { flBtnState = 0; tft.fillRect(0, 214, SCREEN_W, 26, C_BG); fFlWarn.reset(); }
    fFlWarn.draw("PHONE: Wi-Fi > 192.168.4.1/flash", C_DIM);
  }
}
static bool flTap(int x, int y) {
  if (flS.phase >= FP_DONE && hit(x, y, 4, 214, 312, 24)) {
    flashAck();
    gotoPage(flRetPage == P_FLASH ? (int)P_HOME : (int)flRetPage);
  }
  return true;
}
static void flLeave() {}

// ============================================================
//  Page table / manager
// ============================================================

// ============================================================
//  6/6 AFR FORMULA : เลือกสูตรแปลงไบต์ O2 -> AFR (แตะการ์ดเพื่อเลือก ; แตะซ้ำเพื่อยืนยัน เพราะเปลี่ยนสูตรแล้วแมพ AFR เดิมต้องล้าง)
//   1 = ตรง ECU (Giorno.xml) AFR = 20 - 0.17857 x ไบต์   2 = ตาราง AF ใน Giorno.xml   0 = ตารางมิเตอร์ LED (0-1.5 V)
// ============================================================
static const uint8_t AFR_ORDER[3] = {1, 2, 0};
static const char* const AFR_NAME[3] = {"1  ECU MATCH", "2  XML TABLE", "0  LED METER"};
static const char* const AFR_DESC[3] = {"AFR = 20 - 0.17857 x BYTE", "O2 0-1 V -> AFR 20..10", "O2 0-1.5 V (LED METER)"};
constexpr int AFR_CY = 26, AFR_CH = 52, AFR_CP = 56;      // การ์ดละ 52 px ห่าง 56 px (26 / 82 / 138)
static int8_t g_afrPend = -1;                             // สูตรที่แตะไปแล้วหนึ่งครั้ง รอยืนยัน (-1 = ไม่มี)
static Field fAfrV[3], fAfrO2;
static uint32_t afrT = 0;
static void afrCard(int i) {
  const uint8_t m = AFR_ORDER[i];
  const bool cur = ecuAfrMode() == m, pend = g_afrPend == (int8_t)m;
  const uint16_t edge = cur ? C_GREEN : (pend ? C_ORG : C_EDGE);
  const uint16_t fill = cur ? dimc(C_GREEN, 3) : N_PANEL;
  const int y = AFR_CY + i * AFR_CP;
  chamfer2(6, y, 308, AFR_CH, 6, edge, fill);
  txt(16, y + 8, AFR_NAME[i], 2, cur ? C_GREEN : C_TXT, fill, TL_DATUM);
  txt(16, y + 32, AFR_DESC[i], 1, C_DIM, fill, TL_DATUM);
  if (cur) txt(304, y + 8, "IN USE", 1, C_GREEN, fill, TR_DATUM);
  fAfrV[i].set(304, y + 27, 70, 5, TR_DATUM, fill);
  fAfrV[i].reset();
}
static void afrFoot() {
  skShow(0, 193, SCREEN_W, 34);
  if (g_afrPend >= 0) {
    txt(160, 202, "TAP AGAIN TO CONFIRM", 2, C_ORG, N_BG, MC_DATUM);
    txt(160, 218, "CLEARS SAVED MAP", 1, C_ORG, N_BG, MC_DATUM);
  } else {
    txt(160, 202, "TAP TO SELECT", 1, C_DIM, N_BG, MC_DATUM);
  }
  fAfrO2.set(160, 214, 200, 1, MC_DATUM, N_BG);
  fAfrO2.reset();
}
static void afrEnter() {
  stHeader(5);
  g_afrPend = -1;
  for (int i = 0; i < 3; i++) afrCard(i);
  afrFoot();
  afrT = 0;
}
static void afrUpdate(uint32_t now) {
  if (now - afrT < 250) return;
  afrT = now;
  EcuData d; ecuGet(d);
  const bool on = ecuState() == ECU_ONLINE;
  char b[40];
  for (int i = 0; i < 3; i++) {
    if (on) { snprintf(b, sizeof b, "%.1f", ecuAfrCalc(AFR_ORDER[i], d.o2Raw)); fAfrV[i].draw(b, ecuAfrMode() == AFR_ORDER[i] ? C_GREEN : C_TXT); }
    else fAfrV[i].draw("--", C_DIM);
  }
  if (g_afrPend < 0) {
    if (on) snprintf(b, sizeof b, "O2 BYTE %u = %.2f V", d.o2Raw, d.o2V); else snprintf(b, sizeof b, "O2 BYTE --");
    fAfrO2.draw(b, C_DIM);
  }
}
static bool afrTap(int x, int y) {
  int hitI = -1;
  for (int i = 0; i < 3; i++) if (hit(x, y, 6, AFR_CY + i * AFR_CP, 308, AFR_CH)) hitI = i;
  if (hitI < 0) { if (g_afrPend >= 0) { const int pi = g_afrPend == 1 ? 0 : (g_afrPend == 2 ? 1 : 2); g_afrPend = -1; afrCard(pi); afrFoot(); } return true; }
  const uint8_t m = AFR_ORDER[hitI];
  if (m == ecuAfrMode()) return true;                       // แตะสูตรที่ใช้อยู่ = ไม่ทำอะไร
  if (g_afrPend != (int8_t)m) {                             // แตะครั้งแรก : ไฮไลต์ + ขอให้ยืนยัน
    const int old = g_afrPend;
    g_afrPend = (int8_t)m;
    if (old >= 0) afrCard(old == 1 ? 0 : (old == 2 ? 1 : 2));
    afrCard(hitI); afrFoot();
    return true;
  }
  ecuSetAfrMode(m);                                         // แตะซ้ำ : เปลี่ยนสูตรจริง + ล้างแมพ (ค่าเก่าคนละสเกล) + จำลง flash
  mapClear(true);
  g_afrPend = -1;
  savePrefs();
  for (int i = 0; i < 3; i++) afrCard(i);
  afrFoot();
  return true;
}

struct PageDef {
  void (*enter)();
  void (*update)(uint32_t);
  bool (*tap)(int, int);
  void (*leave)();
  bool (*swipe)(int, int, int, int);   // dx, dy, x0, y0 -> true = หน้าจัดการเอง (เช่น เลื่อนตาราง)
  bool fs;                             // เต็มจอ (ไม่มีแถบบน/แถบเมนูล่าง)
};
static const PageDef PAGES[NPAGES] = {
  {homeEnter,  homeUpdate,  homeTap,  homeLeave,  nullptr, true},
  {mapEnter,   mapUpdate,   mapTap,   mapLeave,   mapSwipe, true},
  {dataEnter,  dataUpdate,  dataTap,  dataLeave,  nullptr, true},
  {dtcEnter,   dtcUpdate,   dtcTap,   dtcLeave,   nullptr, true},
  {sysEnter,   sysUpdate,   sysTap,   sysLeave,   nullptr, true},
  {alertEnter, alertUpdate, alertTap, stLeave,    nullptr, true},
  {carEnter,   stNoUpdate,  carTap,   stLeave,    nullptr, true},
  {dispEnter,  stNoUpdate,  dispTap,  stLeave,    nullptr, true},
  {wifiEnter,  wifiUpdate,  wifiTap,  stLeave,    nullptr, true},
  {qrEnter,    qrUpdate,    stNoTap,  stLeave,    nullptr, true},
  {r5Enter,    r5Update,    zTap,     zLeave,     nullptr, true},
  {r6Enter,    r6Update,    zTap,     zLeave,     nullptr, true},
  {r7Enter,    r7Update,    zTap,     zLeave,     nullptr, true},
  {r8Enter,    r8Update,    zTap,     zLeave,     nullptr, true},
  {r9Enter,    r9Update,    zTap,     zLeave,     nullptr, true},
  {r10Enter,   r10Update,   zTap,     zLeave,     nullptr, true},
  {r11Enter,   r11Update,   r11Tap,   zLeave,     nullptr, true},
  {r1Enter,    r1Update,    hpTap,    xLeave,    nullptr, true},
  {flEnter,    flUpdate,    flTap,    flLeave,    nullptr, true},
  {afrEnter,   afrUpdate,   afrTap,   stLeave,    nullptr, true},
  {homeEnter,  homeUpdate,  homeTap,  homeLeave,  nullptr, true},   // ช่อง R2 (ลบหน้าแล้ว) : คงเลขหน้าเดิมไว้ ไม่อยู่ในวงปัด และเข้าไม่ได้
  {r3Enter,    r3Update,    hpTap,    xLeave,    nullptr, true},
  {r12Enter,   r12Update,   zTap,     zLeave,     nullptr, true},
  {r4Enter,    r4Update,    r4Tap,    xLeave,    nullptr, true},
};

static void gotoPage(int p) {
  p = (p % NPAGES + NPAGES) % NPAGES;
  PAGES[g_page].leave();
  g_skin = false; g_bgHook = nullptr;
  g_page = p;
  applyTheme();                                                                   // ธีมขึ้นกับหน้า (HOME/G/S = กลางคืนเสมอ)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
  savePrefs();
}

void uiForceRedraw() {             // วาดหน้าปัจจุบันซ้ำทั้งหน้า (มือถือเพิ่งต่อ -> ต้องได้ภาพเต็มโดยไม่ต้องเปลี่ยนหน้า)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

static void langApply() {          // เปลี่ยนภาษาแล้ววาดหน้าปัจจุบันใหม่ทั้งหน้า
  savePrefs();
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

void uiSwipe(int dx, int dy, int x0, int y0) {
  if (flashActive() || g_page == P_FLASH) return;   // หน้า FLASH (เด้งขึ้นเองตอนกดแฟลช) ล็อกไว้จนกด CLOSE
  if (PAGES[g_page].swipe && PAGES[g_page].swipe(dx, dy, x0, y0)) return;
  if (abs(dx) <= abs(dy)) {                         // ปัดขึ้น/ลง = ข้ามกลุ่ม : เกจ(HOME..R12) -> ข้อมูล(GRID..SYS) -> ตั้งค่า(6 หน้า)
    static const uint8_t GS[3] = {0, 12, 16};       // ตำแหน่งแรกของแต่ละกลุ่มใน PAGE_SEQ
    const int i = seqIndex(g_page);
    int g = i >= GS[2] ? 2 : (i >= GS[1] ? 1 : 0);
    g = (g + (dy < 0 ? 1 : 2)) % 3;
    gotoPage(PAGE_SEQ[GS[g]]);
    return;
  }
  // ปัดซ้าย = หน้าถัดไป , ปัดขวา = หน้าก่อนหน้า (วนครบทุกหน้า รวมหน้าตั้งค่า)
  const int i = seqIndex(g_page);
  gotoPage(PAGE_SEQ[(i + (dx < 0 ? 1 : NSEQ - 1)) % NSEQ]);
}

void uiTap(int x, int y) {
  if (flashActive()) return;
  if (!PAGES[g_page].fs && y >= NAV_Y) return;      // แถบล่าง = ตัวบอกตำแหน่ง ไม่ใช่ปุ่ม
  if (!PAGES[g_page].fs && y < CT) return;          // แถบบน = แสดงสถานะอย่างเดียว (ไม่มีเมนูให้กดเข้า)
  PAGES[g_page].tap(x, y);
}

// ============================================================
//  Splash  (หน้าบูต / รีบูต)  :  NAT ssk Remap
// ============================================================
static void splash(uint32_t holdMs = SPLASH_HOLD_MS) {
  tft.fillScreen(0x0000);                    // splash เป็นภาพมืดเสมอ (ไม่ใช้ C_BG เพราะโหมดกลางวันเป็นสีขาว -> จอขาววาบก่อนโปสเตอร์)

  // รูปที่ผู้ใช้อัปโหลดจากมือถือ (/logo.bin ใน LittleFS, RGB565 เต็มจอ) ; ไม่มี/ผิดปกติ -> ใช้ภาพที่ฝังในเฟิร์มแวร์ด้านล่าง
  bool customDrawn = false;
  if (logoOpen()) {
    uint16_t row[SCREEN_W];
    customDrawn = true;
    tft.setSwapBytes(true);
    for (int y = 0; y < SCREEN_H; y++) {
      if (logoRead((uint8_t*)row, sizeof row) != sizeof row) { customDrawn = false; break; }
      tft.pushImage(0, y, SCREEN_W, 1, row);
    }
    tft.setSwapBytes(false);
    logoClose();
    if (!customDrawn) tft.fillScreen(0x0000);   // อ่านไฟล์ไม่ครบ -> ล้างภาพที่วาดค้าง แล้วใช้ภาพเดิม
  }
  if (!customDrawn) {
  // โปสเตอร์ "ช่างแชน By เจ้าเตยผักสด" (แปลงจากภาพ -> RGB565 เต็มจอ เก็บใน flash)
  tft.setSwapBytes(true);
  // ภาพกว้าง SPLASH_IMG_W (อาจกว้างกว่าจอ 320) -> วางกึ่งกลาง ตัดส่วนเกินซ้าย/ขวา วาดทีละแถว
  {
    const int ox = (SPLASH_IMG_W - SCREEN_W) / 2;          // พิกเซลที่ล้นข้างละเท่าไร (>=0)
    const int dw = SPLASH_IMG_W < SCREEN_W ? SPLASH_IMG_W : SCREEN_W;
    const int dx = SPLASH_IMG_W < SCREEN_W ? (SCREEN_W - SPLASH_IMG_W) / 2 : 0;
    const int sx = ox > 0 ? ox : 0;
    for (int y = 0; y < SPLASH_IMG_H && y < SCREEN_H; y++)
      tft.pushImage(dx, y, dw, 1, SPLASH_IMG + (uint32_t)y * SPLASH_IMG_W + sx);
  }
  tft.setSwapBytes(false);
  }
   // ค่อย ๆ สว่างขึ้น (Fade-in)
  const uint32_t t0 = millis();
  for (;;) {
    uint32_t e = millis() - t0;
    if (e >= 400) break;
    ledcWrite(0, (uint32_t)g_bri * e / 400);
    delay(8);
  }
  ledcWrite(0, g_bri);

  // หน้าโลโก้: แสดงภาพนิ่งอย่างเดียว (ไม่มีเลข % และไม่มีแถบโหลด) ค้างไว้ SPLASH_HOLD_MS แล้วเข้าหน้าหลัก
  delay(holdMs);
}

// แสดงหน้าบูตให้ดูทันที (สั่งจากมือถือหลังเปลี่ยนรูป) แล้ววาดหน้าเดิมกลับ — เรียกจาก loop() เท่านั้น
void uiPreviewSplash() {
  splash(SPLASH_HOLD_MS);
  ledcWrite(0, g_bri);
  tft.fillScreen(0x0000);
  uiForceRedraw();
}

// ภาพโลโก้ที่ฝังในเฟิร์มแวร์ (RGB565 เต็มจอ) ให้หน้าเว็บมือถือโชว์ว่า "ตอนนี้ใช้รูปอะไรอยู่" ; ไม่ใช่ขนาดเต็มจอ -> false
bool uiDefaultSplash(const uint8_t** data, size_t* bytes) {
  if (SPLASH_IMG_W != SCREEN_W || SPLASH_IMG_H != SCREEN_H) return false;
  *data = (const uint8_t*)SPLASH_IMG; *bytes = sizeof(SPLASH_IMG);
  return true;
}


// ============================================================
//  Begin / Loop
// ============================================================
void uiBegin() {
  prefs.begin("gauge", false);
  zSpdLoad();                                  // ความเร็วสูงสุดที่จำไว้ข้ามการปิด-เปิดเครื่อง
  g_bri = prefs.getUChar("bri", 200);
  int savedPage = prefs.getUChar("pg5", 0);
  bool en = prefs.getBool("ecu", true);
  g_tempOn   = prefs.getBool("tOn", true);
  g_tempC    = (uint8_t)constrain((int)prefs.getUChar("tC", 110), TEMP_ALERT_MIN, TEMP_ALERT_MAX);
  g_shiftOn  = prefs.getBool("sOn", true);
  g_shiftRpm = (uint16_t)constrain((int)prefs.getUShort("sR", 9000), SHIFT_ALERT_MIN, SHIFT_ALERT_MAX);
  ecuSetProfile(prefs.getUChar("veh", VEH_AUTO));   // รุ่นรถ: ค่าเริ่มต้น = ออโต้ (Giorno) อ่านค่าได้ทันทีเมื่อเปิดสวิตช์กุญแจ
  ecuSetAfrMode(prefs.getUChar("afr", AFR_MODE));   // สูตร AFR ที่เลือกไว้ (ต้องตั้งก่อน mapBegin เพราะไฟล์แมพผูกกับสูตร)
  g_spdSrc = (uint8_t)constrain((int)prefs.getUChar("spd", 0), 0, 3);
  g_bounceOn = prefs.getBool("bnOn", true);
  g_mapRec = prefs.getBool("rec", true);       // บันทึกตาราง AFR อัตโนมัติเมื่อมีข้อมูลจาก ECU
  g_dayMode = prefs.getBool("day", false);
  if (prefs.getBytesLength("pal") == sizeof g_pal) prefs.getBytes("pal", g_pal, sizeof g_pal);
  for (int i = 0; i < TH_GROUPS; i++) { if (g_pal[i].mode > 2) g_pal[i].mode = 0; if (g_pal[i].preset >= TH_PRESETS) g_pal[i].preset = 0; }


  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, 0);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.invertDisplay(SCREEN_INVERT ? true : false);   // กำหนดการกลับขั้วสีจอเอง (ทับค่าเริ่มต้นของไดรเวอร์)
  tft.fillScreen(0x0000);
  ledcWrite(0, 0);             // ให้ไฟจอดับไว้ก่อน แล้ว splash จะค่อย ๆ เปิดขึ้น
  mapBegin();                  // จองหน่วยความจำ + โหลดตาราง AFR ที่เคยบันทึกไว้
  splash();
  g_lang = prefs.getUChar("lang", 0);          // โหลดภาษาหลัง splash (splash เป็นโลโก้อยู่แล้ว)

  ecuSetEnabled(en);

  g_page = (savedPage >= 0 && (savedPage <= P_SYS || (savedPage >= P_R5 && savedPage <= P_R1) || savedPage == P_R3 || savedPage == P_R12 || savedPage == P_R4)) ? savedPage : 0;   // เปิดเครื่องไม่เด้งเข้าหน้าตั้งค่า
  applyTheme();                // ต้องเรียกหลังรู้หน้าที่จะเปิด (ธีมขึ้นกับหน้า)
  if (!PAGES[g_page].fs) { topStatic(); navDraw(); }
  PAGES[g_page].enter();
}

void uiLoop(uint32_t now) {
  static uint32_t last = 0;
  static uint32_t lastSeq = 0;
  if (now - last < FRAME_MS) return;
  float dt = (now - last) / 1000.0f;
  if (dt > 0.2f) dt = 0.2f;
  last = now;

  ecuGet(D);
  ST = ecuState();
  {                                                            // ความเร็ว: GPS จากมือถือ (ถ้าต่ออยู่และสด) ไม่งั้นใช้ค่าจาก ECU
    float pk = 0, gk = 0; const bool ph = mobileSpeed(pk), gm = gpsSpeed(gk);
    bool useG = false, useP = false;
    if (g_spdSrc == 0)      { useG = gm; useP = !gm && ph; }       // AUTO : โมดูล GPS > มือถือ > ECU
    else if (g_spdSrc == 2) { useP = true; }                       // มือถือเท่านั้น
    else if (g_spdSrc == 3) { useG = true; }                       // โมดูล GPS เท่านั้น
    if (useG)      { D.hasSpeed = gm; D.speed = gm ? gk : 0; g_spdPhone = gm; g_spdUsed = gm ? 1 : 0; }
    else if (useP) { D.hasSpeed = ph; D.speed = ph ? pk : 0; g_spdPhone = ph; g_spdUsed = ph ? 2 : 0; }
    else { g_spdPhone = false; g_spdUsed = 0; }
    dragTick(now);                                             // หน้า DRAG : รับตัวอย่างความเร็ว/จับเวลาต่อเนื่องแม้ไม่ได้เปิดหน้านั้นอยู่
  }

  // เลื่อนค่าให้ลื่น (exponential smoothing)
  float aR = 1.0f - expf(-dt / 0.065f);
  float aS = 1.0f - expf(-dt / 0.12f);
  float aT = 1.0f - expf(-dt / 0.35f);
  sRpm  += ((float)D.rpm - sRpm) * aR;
  sTps  += (D.tps100 - sTps) * aS;
  sAfr  += (D.afr - sAfr) * aS;
  sEot  += (D.eotC - sEot) * aT;
  sBatt += (D.batt - sBatt) * aT;
  if (sRpm < 1.0f && D.rpm == 0) sRpm = 0;
  zPeakTick();                                                 // เก็บค่าพีค (หน้า R5-R12 ใช้ร่วมกัน)

  // แจ้งเตือนอุณหภูมิสูง / เปลี่ยนเกียร์ (มี hysteresis กันกระพริบเปิด-ปิดรัว)
  {
    bool live = (ST == ECU_ONLINE);
    g_tempAct  = g_tempOn  && live && (g_tempAct  ? D.eotC >= (float)g_tempC - 2.0f : D.eotC >= (float)g_tempC);
    g_shiftAct = g_shiftOn && live && (g_shiftAct ? sRpm >= (float)g_shiftRpm - 300.0f : sRpm >= (float)g_shiftRpm);
    // โหมดเด้ง = ECU ยังไม่ล็อกโหมด (ค่าชดเชย LTFT/STFT วิ่งขึ้นลง เลขโหมดเปลี่ยนไปเรื่อย ๆ) -> แจ้งเตือนให้ล็อกโหมดด่วน
    // ล็อกแล้ว = LTFT และ STFT (ค่าจริงจาก ECU) นิ่งที่ ~0.998 และ MODE เป็น 0 หรือ 1 -> ไม่เตือน ; ต้องเข้าเงื่อนไขนิ่ง 300 ms (กันกระพริบ) และเครื่องติดอยู่
    static uint32_t bnT = 0;
    const bool locked = D.mode <= 1 && fabsf(D.ltft - BOUNCE_LOCK_VAL) <= BOUNCE_LOCK_TOL && fabsf(D.stft - BOUNCE_LOCK_VAL) <= BOUNCE_LOCK_TOL;
    if (g_bounceOn && live && D.rpm >= 500 && !locked) { if (!bnT) bnT = now ? now : 1; g_bounceAct = (now - bnT) >= 300; }
    else { bnT = 0; g_bounceAct = false; }
  }

  // บันทึกตาราง MAP ตามอัตราข้อมูลจริงของ ECU (ทำงานทุกหน้า ไม่ใช่เฉพาะหน้า MAP)
  if (D.seq != lastSeq) {
    lastSeq = D.seq;
    if (g_mapRec && (ST == ECU_ONLINE)) mapRecOk = mapRecord(D);
  }

  // บันทึกตาราง AFR ลง flash อัตโนมัติทุก 2 นาที ขณะกำลัง REC (กันข้อมูลหายตอนดับเครื่อง)
  static uint32_t saveT = 0, savePts = 0;
  if (g_mapRec && now - saveT > 60000) {
    saveT = now;
    if (mapPoints() != savePts) { savePts = mapPoints(); mapSave(); }
  }

  static uint32_t dtcT = 0;
  if (now - dtcT > 400) {
    dtcT = now;
    DtcInfo di; ecuGetDtc(di);
    curDtcCount = di.valid ? di.cur.count : 0;
  }

  {                                                            // แฟลชเริ่ม/จบ -> เด้งไปหน้า FLASH เอง (จำหน้าเดิมไว้กลับตอนกด CLOSE)
    static uint8_t prevPh = FP_IDLE;
    const uint8_t fph = flashPhase();
    if (fph != prevPh && g_page != P_FLASH && (flashActiveOf(fph) || fph >= FP_DONE)) { flRetPage = (uint8_t)g_page; gotoPage(P_FLASH); }
    else if (g_page == P_FLASH && fph == FP_IDLE) gotoPage(flRetPage == P_FLASH ? (int)P_HOME : (int)flRetPage);   // ปิดผลลัพธ์จากมือถือแล้ว -> ออกจากหน้าแฟลช (หน้านี้ไม่อยู่ในวงปัด)
    prevPh = fph;
  }

  if (!PAGES[g_page].fs) topUpdate(now);
  PAGES[g_page].update(now);
}


// ============================================================
//  ตัวช่วยสำหรับแอปมือถือ : อ่าน/ตั้งค่าเกจจากระยะไกล (ไม่ส่งภาพ ส่งเฉพาะค่า)
// ============================================================
void uiGetInfo(UiInfo& o) {
  o.bri = g_bri; o.lang = g_lang; o.spdSrc = g_spdSrc; o.tempC = g_tempC; o.shiftRpm = g_shiftRpm;
  o.tempOn = g_tempOn; o.shiftOn = g_shiftOn; o.rec = g_mapRec;
  o.bounce = g_bounceAct; o.tempAct = g_tempAct; o.shiftAct = g_shiftAct; o.day = g_dayMode;
}

void uiPeakGet(float* o) { o[0] = g_pkRpm; o[1] = g_dgMax; o[2] = g_pkEct; o[3] = g_pkMap; o[4] = g_pkIgn; o[5] = g_minBat; }
void uiPeakReset() { zPeakReset(); }

void uiRemoteSet(const char* k, int v) {
  bool redraw = false;
  if      (!strcmp(k, "bri"))  setBrightness((uint8_t)constrain(v, 10, 255));
  else if (!strcmp(k, "lang")) { g_lang = v ? 1 : 0; langApply(); return; }       // langApply บันทึก + วาดหน้าใหม่เอง
  else if (!strcmp(k, "veh"))  { ecuSetProfile((uint8_t)constrain(v, 0, (int)VEH_COUNT - 1)); redraw = true; }
  else if (!strcmp(k, "ecu"))  { ecuSetEnabled(v != 0); }
  else if (!strcmp(k, "tOn"))  { g_tempOn = v != 0; redraw = true; }
  else if (!strcmp(k, "tC"))   { g_tempC = (uint8_t)constrain(v, TEMP_ALERT_MIN, TEMP_ALERT_MAX); redraw = true; }
  else if (!strcmp(k, "sOn"))  { g_shiftOn = v != 0; redraw = true; }
  else if (!strcmp(k, "sR"))   { g_shiftRpm = (uint16_t)constrain(v, SHIFT_ALERT_MIN, SHIFT_ALERT_MAX); redraw = true; }
  else if (!strcmp(k, "rec"))  { if ((v != 0) != g_mapRec) recToggle(); redraw = true; }
  else if (!strcmp(k, "spd"))  { g_spdSrc = (uint8_t)constrain(v, 0, 3); redraw = true; }
  else if (!strcmp(k, "mc"))   { mapClear(true); mapDirtyAll = true; redraw = true; }
  else if (!strcmp(k, "ms"))   { mapSave(); return; }
  else if (!strcmp(k, "day"))  {                                              // โหมดกลางวัน จากแอปมือถือ : เปลี่ยนสีทั้งเกจทันที (HOME ยังเป็นกลางคืนเสมอ)
    if ((v != 0) == g_dayMode) return;
    g_dayMode = v != 0;
    applyTheme(); savePrefs();
    uiForceRedraw();                                                          // วาดหน้าปัจจุบันใหม่ด้วยพื้นหลัง/สีของโหมดใหม่
    return;
  }
  else return;
  savePrefs();
  if (redraw && (g_page == P_SYS || g_page == P_GRID || (g_page >= P_ST_ALERT && g_page <= P_ST_QR) || g_page == P_ST_AFR)) uiForceRedraw();
}


// ============================================================
//  ปรับเทียบทัช 5 จุด : หน้าจอวาดโดย touchcal.cpp (ใช้สีตายตัว ไม่ขึ้นกับธีม/โหมดกลางวัน)
// ============================================================
static void calCross(int x, int y, uint16_t c) {
  tft.drawFastHLine(x - 16, y, 33, c); tft.drawFastVLine(x, y - 16, 33, c);
  tft.drawCircle(x, y, 9, c); tft.fillCircle(x, y, 2, c);
}
void uiCalDrawTarget(int idx, int n, int tx, int ty) {
  g_skin = false; g_bgHook = nullptr;                // ข้อความต้องวาดบนพื้นดำธรรมดา ไม่ดึงพื้นหลังของหน้าเดิม
  tft.fillScreen(0x0000);
  txt(160, 58, "TOUCH CALIBRATION", 2, 0xFFE0, 0x0000, MC_DATUM);
  txt(160, 80, "TOUCH THE TARGET AND HOLD", 2, 0xFFFF, 0x0000, MC_DATUM);
  char b[16]; snprintf(b, sizeof b, "%d / %d", idx + 1, n);
  txt(160, 160, b, 2, 0x07FF, 0x0000, MC_DATUM);
  txt(160, 186, "NO TOUCH 25 SEC = CANCEL", 1, 0x7BEF, 0x0000, MC_DATUM);
  calCross(tx, ty, 0xFFFF);
}
void uiCalDrawCaptured(int tx, int ty) {
  tft.fillCircle(tx, ty, 12, 0x07E0);
  calCross(tx, ty, 0x0000);
}
void uiCalDrawResult(int kind, float err) {
  g_skin = false; g_bgHook = nullptr;
  tft.fillScreen(0x0000);
  char b[24];
  if (kind == 0) {
    txt(160, 100, "CALIBRATION OK", 2, 0x07E0, 0x0000, MC_DATUM);
    snprintf(b, sizeof b, "ERROR %.1f PX", err); txt(160, 126, b, 2, 0xFFFF, 0x0000, MC_DATUM);
  } else if (kind == 1) {
    txt(160, 92, "NOT ACCURATE - TRY AGAIN", 2, 0xF800, 0x0000, MC_DATUM);
    snprintf(b, sizeof b, "ERROR %.0f PX", err); txt(160, 118, b, 2, 0xFFFF, 0x0000, MC_DATUM);
    txt(160, 144, "STARTING OVER...", 2, 0x7BEF, 0x0000, MC_DATUM);
  } else {
    txt(160, 110, "TIMEOUT - NOT CHANGED", 2, 0xFD20, 0x0000, MC_DATUM);
  }
}
void uiCalRestore() {
  tft.fillScreen(C_BG);
  uiForceRedraw();
}

// ---------------- ธีมสี : เรียกจากมือถือ (mobile.cpp ผ่านคิวเหตุการณ์ -> loop) ----------------
static void themeRefresh(int g) {                 // ถ้ากลุ่มที่แก้เป็นกลุ่มของหน้าปัจจุบัน -> วาดใหม่ให้เห็นทันที
  if (themeGroupOf(g_page) != g) return;
  applyTheme();
  uiForceRedraw();
}
void uiThemeGet(int g, ThemeInfo& o) {
  g = constrain(g, 0, TH_GROUPS - 1);
  o.mode = g_pal[g].mode; o.preset = g_pal[g].preset;
  themeEffective(g, o.role);
}
void uiThemeSetMode(int g, int mode, int preset) {
  if (g < 0 || g >= TH_GROUPS) return;
  GroupPal& gp = g_pal[g];
  mode = constrain(mode, 0, 2);
  if (mode == 2 && gp.mode != 2) themeEffective(g, gp.role);   // เริ่มกำหนดเองจากสีที่ใช้อยู่
  gp.mode = (uint8_t)mode;
  if (mode == 1) gp.preset = (uint8_t)constrain(preset, 0, TH_PRESETS - 1);
  g_palDirty = true;
  themeRefresh(g);
}
void uiThemeSetRole(int g, int role, uint16_t rgb) {
  if (g < 0 || g >= TH_GROUPS || role < 0 || role >= TH_ROLES) return;
  GroupPal& gp = g_pal[g];
  if (gp.mode != 2) { themeEffective(g, gp.role); gp.mode = 2; }
  gp.role[role] = rgb;
  g_palDirty = true;
  themeRefresh(g);
}
void uiThemeSave() {
  if (!g_palDirty) return;
  prefs.putBytes("pal", g_pal, sizeof g_pal);
  g_palDirty = false;
}
void uiGoto(int page) { if (page >= 0 && page < NPAGES && page != P_FLASH && page != P_R2) gotoPage(page); }
int  uiPageCount() { return NPAGES; }
