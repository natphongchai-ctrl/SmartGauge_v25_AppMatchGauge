// ตัวจำลองบนคอมพิวเตอร์ : คอมไพล์ src/gauge_pages3-6.inc จริง แล้ววาดหน้า R5-R12 ลงเฟรมบัฟเฟอร์ -> PPM (ไม่ต้องใช้ ESP32)
// g++ -std=c++17 -O1 -Itools/sim_stub -Iinclude -Isrc tools/sim_z_pages.cpp -o /tmp/sim_z
// ใช้: /tmp/sim_z R5 out.ppm [night|day] [rpm]
#include "Arduino.h"
#include <string>
constexpr int SCREEN_W = 320, SCREEN_H = 240; constexpr float RPM_REDLINE = 8500.0f, RPM_MAX = 12000.0f; constexpr bool SCREEN_INVERT = false;
constexpr uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
static uint16_t FB[SCREEN_W * SCREEN_H];
struct TFT { bool sw = false; void setSwapBytes(bool s) { sw = s; } void invertDisplay(bool) {} void fillCircle(int, int, int, uint16_t) {}
  void pushImage(int x, int y, int w, int h, const uint16_t* d) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int px = x + i, py = y + j; if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) FB[py * SCREEN_W + px] = d[j * w + i]; } } } tft;
struct EcuData { bool hasMap = true, hasSpeed = true, hasIat = true; float mapKpa = 101, speed = 124, injMs = 2.0f, spark = 10.8f, iatC = 41, stft = 1.021f, ltft = 1.0f, o2V = 0.78f; } D;
enum EcuState { ECU_OFF, ECU_ONLINE }; static EcuState ST = ECU_ONLINE;
static float sRpm = 6850, sEot = 88, sBatt = 14.2f, sAfr = 13.6f, sTps = 68;
static bool g_themeDay = false, g_tempAct = false, g_shiftAct = false; constexpr float EOT_CRIT = 120;
static uint16_t C_TXT = rgb565(245, 248, 255), C_DIM = rgb565(120, 120, 120), K_RED = rgb565(250, 3, 14), K_CYAN = rgb565(0, 200, 255), K_YEL = rgb565(255, 220, 0), K_ORG = rgb565(254, 144, 2);
static uint16_t colRpm(float r) { return r >= 8500 ? K_RED : (r >= 8000 ? K_ORG : C_TXT); }
static float tpsShown() { return sTps; }
static void fmtInt(char* b, size_t n, float v) { snprintf(b, n, "%d", (int)(v + (v >= 0 ? 0.5f : -0.5f))); }
static void fmtSpeed(char* b, size_t n) { if (D.hasSpeed) fmtInt(b, n, D.speed); else snprintf(b, n, "--"); }
static uint32_t alertPeriod(int) { return 200; }
static void (*g_bgHook)(int, int, int, int, uint16_t*) = nullptr;
#include "num_font.h"
#include "gauge_pages3.inc"
#include "gauge_pages4.inc"
// ---- ตัวแปรที่หน้า R4 (DRAG) ใน gauge_pages5.inc ต้องใช้ (ไม่ได้ใช้จริงในตัวจำลองนี้) ----
#define DRAG_AUTO_ARM 0
#define DRAG_START_KMH 3.0f
#define DRAG_STOP_KMH 1.5f
struct UiDrag { uint8_t st; bool gps; float el, dist, res[4], trap, best; };
static uint8_t g_spdUsed = 0; static uint32_t gpsSpeedStamp() { return 0; } static uint32_t mobileSpeedStamp() { return 0; } static bool gpsSeen() { return false; } static int gpsSats() { return 0; }
#include "gauge_pages5.inc"
#include "gauge_pages6.inc"
static void dump(const char* path) { FILE* f = fopen(path, "wb"); fprintf(f, "P6\n320 240\n255\n"); for (int i = 0; i < 320 * 240; i++) { uint16_t c = FB[i]; fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); } fclose(f); }
int main(int argc, char** argv) {
  std::string pg = argv[1];
  if (argc > 3 && std::string(argv[3]) == "day") { g_themeDay = true; C_TXT = rgb565(14, 22, 40); }
  if (argc > 4) sRpm = atof(argv[4]);
  g_pkRpm = 8420; g_pkSpd = 187; g_pkEct = 96; g_pkMap = 212; g_pkIgn = 32.0f; g_minBat = 12.4f;
  if (argc > 6) { sRpm = atof(argv[5]); D.speed = 60; sAfr = 12.9f; sTps = 30; sEot = 70; }   // อ้างอิง : เข้าหน้าด้วยค่าใหม่ตรง ๆ
  if (pg == "R5") r5Enter(); else if (pg == "R6") r6Enter(); else if (pg == "R7") r7Enter(); else if (pg == "R8") r8Enter();
  else if (pg == "R9") r9Enter(); else if (pg == "R10") r10Enter(); else if (pg == "R11") r11Enter(); else r12Enter();
  if (argc > 5 && argc <= 6) { sRpm = atof(argv[5]); D.speed = 60; sAfr = 12.9f; sTps = 30; sEot = 70;       // ทดสอบอัปเดตแบบเพิ่มทีละส่วน
    if (pg == "R5") r5Update(0); else if (pg == "R6") r6Update(0); else if (pg == "R7") r7Update(0); else if (pg == "R8") r8Update(0); else if (pg == "R9") r9Update(0); else if (pg == "R10") r10Update(0); }
  fprintf(stderr, "%s prims=%d/%d rv=%d\n", pg.c_str(), zpN, ZMAX, rvN);
  dump(argv[2]); return 0; }
