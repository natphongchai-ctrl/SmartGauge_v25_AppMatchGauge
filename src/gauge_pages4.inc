// ============================================================
//  ตัวช่วยพื้นหลังภาพเต็มจอ (ใช้โดยหน้า R1 / R2 ใน gauge_pages5.inc)
//  ไฟล์นี้ถูก #include จาก ui.cpp ต่อจาก gauge_pages3.inc (ตัวช่วยร่วม ใช้ hpFlashSet)
// ============================================================

static const uint16_t* g_xImg = nullptr;                    // ภาพพื้นหลังของหน้า B/C ที่ใช้อยู่
static bool g_zScene = false;                               // true = หน้า R5-R12 : ต้องวาดฉาก (gauge_pages6.inc) ทับภาพพื้นหลังด้วย
static void zRenderInto(int x, int y, int w, int h, uint16_t* buf);

static void xBgCopy(int x, int y, int w, int h, uint16_t* buf) {        // คัดลอกพื้นหลังลงบัฟเฟอร์ (ใช้เป็น g_bgHook ให้ข้อความโปร่ง)
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const int px = x + i, py = y + j;
      buf[j * w + i] = (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) ? 0 : pgm_read_word(&g_xImg[py * SCREEN_W + px]);
    }
  if (g_zScene) zRenderInto(x, y, w, h, buf);
}
static void xBgShow(const uint16_t* img) {                              // วางพื้นหลังเต็มจอ + ให้ข้อความ (Field/txt) ดึงพื้นหลังจากภาพ
  g_zScene = false;
  g_xImg = img;
  g_bgHook = xBgCopy;
  tft.setSwapBytes(true);
  for (int y = 0; y < SCREEN_H; y += 8) tft.pushImage(0, y, SCREEN_W, 8, img + (uint32_t)y * SCREEN_W);
  tft.setSwapBytes(false);
}
static void xLeave() { hpFlashSet(false); g_bgHook = nullptr; }
