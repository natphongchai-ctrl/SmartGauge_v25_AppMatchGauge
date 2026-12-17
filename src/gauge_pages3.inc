// ============================================================
//  ตัวช่วยร่วมของหน้า R1 / R2 / R3 (gauge_pages5.inc) : ผสมสี / ไฟเปลี่ยนเกียร์ / สัดส่วนรอบ / แตะไม่ทำอะไร
//  (หน้า H1-H5 ถูกลบถาวรแล้ว ไฟล์นี้เหลือเฉพาะส่วนที่หน้า R ยังเรียกใช้)
//  ไฟล์นี้ถูก #include จาก ui.cpp (ต่อด้วย gauge_pages4/5/6.inc)
// ============================================================

static inline uint16_t hpBlend(uint16_t bg, uint16_t fg, uint8_t a5) {      // a5 = 0..32
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL;
  uint32_t f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = (((f - b) * a5) >> 5) + b; r &= 0x07E0F81FUL;
  return (uint16_t)((r & 0xFFFF) | (r >> 16));
}

// ---------- ไฟเปลี่ยนเกียร์ (Shift light) : ถึงรอบที่ตั้งไว้ -> จอทั้งจอกระพริบ (สลับสีกลับขั้วของจอ ไม่ต้องวาดหน้าใหม่) ----------
static bool hpInv = false;
static void hpFlashSet(bool inv) {
  if (inv == hpInv) return;
  hpInv = inv;
  tft.invertDisplay((SCREEN_INVERT ? true : false) != inv);
}
static void hpShiftFlash(uint32_t now) { hpFlashSet(g_shiftAct && ((now / alertPeriod(2)) & 1)); }

static float hpRpmFrac() { float f = sRpm / RPM_MAX; return f < 0 ? 0 : (f > 1 ? 1 : f); }

// ---------- แตะไม่ทำอะไร (เปลี่ยนหน้าด้วยการปัดซ้าย-ขวา) ----------
static bool hpTap(int, int) { return true; }

// ---------- ค่าพีคของหน้า R5-R12 : เก็บต่อเนื่องทุกหน้า (เรียกจาก uiLoop) ; แตะหน้า R11 = รีเซ็ต ----------
static float g_dgMax = 0;                                  // ความเร็วสูงสุด (km/h) ตัวเดียวใช้ร่วมทุกหน้า (R4 / R5-R11 / หน้า GPS ในแอป) : นับทุกแหล่งความเร็ว ไม่ต้องมี ECU
static float g_pkRpm = 0, g_pkEct = 0, g_pkMap = 0, g_pkIgn = -99.0f, g_minBat = 99.0f;
// ความเร็วสูงสุด (MAX) : จำข้ามการปิด-เปิดเครื่อง (เก็บใน NVS คีย์ "mxSpd") ; รีเซ็ตเองด้วยการแตะที่ป้าย MAX ในหน้าเกจ (zTap) หรือแตะหน้า R11
static uint16_t g_pkSpdSaved = 0; static bool g_pkSpdDirty = false; static uint32_t g_pkSpdDirtyAt = 0;
static void zSpdSaveNow() {
  const uint16_t v = (uint16_t)constrain((int)(g_dgMax + 0.5f), 0, 999);
  if (v != g_pkSpdSaved) { prefs.putUShort("mxSpd", v); g_pkSpdSaved = v; }
  g_pkSpdDirty = false;
}
static void zSpdLoad() { g_pkSpdSaved = prefs.getUShort("mxSpd", 0); g_dgMax = g_pkSpdSaved; }
static void zSpdReset() { g_dgMax = 0; zSpdSaveNow(); }
static void zPeakReset() { g_pkRpm = 0; g_pkEct = 0; g_pkMap = 0; g_pkIgn = -99.0f; g_minBat = 99.0f; zSpdReset(); }
static void zPeakTick() {
  if (g_pkSpdDirty && millis() - g_pkSpdDirtyAt > 2000) zSpdSaveNow();   // เขียนหลังค่าสูงสุดนิ่ง 2 วิ (ไม่เขียนรัวตอนเร่ง ถนอมแฟลช)
  if (ST != ECU_ONLINE) return;
  if (sRpm > g_pkRpm) g_pkRpm = sRpm;
  if (sEot > g_pkEct) g_pkEct = sEot;
  if (D.hasMap && D.mapKpa > g_pkMap) g_pkMap = D.mapKpa;
  if (D.spark > g_pkIgn) g_pkIgn = D.spark;
  if (sBatt > 5.0f && sBatt < g_minBat) g_minBat = sBatt;
}
