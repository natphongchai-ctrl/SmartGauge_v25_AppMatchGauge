// ตัวจำลองหน้า R4 (DRAG) บนคอมพิวเตอร์ : คอมไพล์ตรรกะ/การวาดจริงใน src/gauge_pages5.inc
//   g++ -std=c++17 -O1 -Itools/sim_stub -Iinclude tools/sim_drag.cpp -o /tmp/sim_drag
//   /tmp/sim_drag test               จำลองการออกตัวหลายจังหวะ (GPS 1 Hz) เทียบเวลาจริงกับที่คำนวณได้
//   /tmp/sim_drag shot <idle|armed|run|done|nogps> out.ppm [day]   วาดหน้าจอ
#include "Arduino.h"
#include <string>
constexpr int SCREEN_W = 320, SCREEN_H = 240; constexpr float RPM_REDLINE = 8500.0f;
#define DRAG_AUTO_ARM 0
#define DRAG_START_KMH 3.0f
#define DRAG_STOP_KMH 1.5f
constexpr uint16_t rgb565(int r, int g, int b) { return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); }
static uint16_t FB[SCREEN_W * SCREEN_H];
struct TFT { bool sw = false; void setSwapBytes(bool s) { sw = s; }
  void fillCircle(int, int, int, uint16_t) {}
  void pushImage(int x, int y, int w, int h, const uint16_t* d) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int px = x + i, py = y + j; if (px >= 0 && px < SCREEN_W && py >= 0 && py < SCREEN_H) FB[py * SCREEN_W + px] = d[j * w + i]; } } } tft;
struct EcuData { bool hasMap = true, hasSpeed = true, hasIat = true; float iatC = 30, stft = 1.0f, o2V = 0.5f; float mapKpa = 101, speed = 86, injMs = 2.45f, spark = 18.5f; } D;
static float sRpm = 6850, sEot = 88, sBatt = 14.2f, sAfr = 14.2f, sTps = 35;
static bool g_themeDay = false; static bool g_tempAct = false; constexpr float EOT_CRIT = 120;
static uint16_t C_TXT = rgb565(245, 248, 255), C_DIM = rgb565(120, 120, 120), K_RED = rgb565(250, 3, 14), K_CYAN = rgb565(0, 200, 255), K_YEL = rgb565(255, 220, 0), K_ORG = rgb565(254, 144, 2);
static uint16_t colRpm(float r) { return r >= 8500 ? K_RED : (r >= 8000 ? K_ORG : C_TXT); }
static float tpsShown() { return sTps; }
static void fmtInt(char* b, size_t n, float v) { snprintf(b, n, "%d", (int)(v + (v >= 0 ? 0.5f : -0.5f))); }
static void fmtSpeed(char* b, size_t n) { if (D.hasSpeed) fmtInt(b, n, D.speed); else snprintf(b, n, "--"); }
static float hpRpmFrac() { float f = sRpm / 12000.0f; return f < 0 ? 0 : (f > 1 ? 1 : f); }
static void hpShiftFlash(uint32_t) {}
static inline uint16_t hpBlend(uint16_t bg, uint16_t fg, uint8_t a5) {
  uint32_t b = ((uint32_t)bg | ((uint32_t)bg << 16)) & 0x07E0F81FUL, f = ((uint32_t)fg | ((uint32_t)fg << 16)) & 0x07E0F81FUL;
  uint32_t r = (((f - b) * a5) >> 5) + b; r &= 0x07E0F81FUL; return (uint16_t)((r & 0xFFFF) | (r >> 16)); }
#include "num_font.h"
static const uint16_t* g_xImg = nullptr;
static void xBgCopy(int x, int y, int w, int h, uint16_t* buf) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int px = x + i, py = y + j; buf[j * w + i] = (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) ? 0 : pgm_read_word(&g_xImg[py * SCREEN_W + px]); } }
static void xBgShow(const uint16_t* img) { g_xImg = img; memcpy(FB, img, sizeof FB); }
struct UiDrag { uint8_t st; bool gps; float el, dist, res[4], trap, best; };   // เหมือน ui.h
static float g_minBat = 12, g_pkEct = 0, g_pkIgn = -99, g_pkMap = 0, g_pkRpm = 0, g_pkSpd = 0;   // ตัวแปรของหน้า R5-R12 (ไม่ใช้ในตัวจำลองนี้)
static uint8_t g_spdUsed = 2;                                // 1 = โมดูล GPS 2 = มือถือ
static uint32_t g_stampSim = 0;
static uint32_t mobileSpeedStamp() { return g_stampSim; }
static uint32_t gpsSpeedStamp() { return g_stampSim; }
static bool gpsSeen() { return true; }
static int gpsSats() { return 9; }
#include "gauge_pages5.inc"
static void dump(const char* path) { FILE* f = fopen(path, "wb"); fprintf(f, "P6\n320 240\n255\n"); for (int i = 0; i < 320 * 240; i++) { uint16_t c = FB[i]; fputc(((c >> 11) & 31) * 255 / 31, f); fputc(((c >> 5) & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); } fclose(f); }
// รถจำลอง : v(t) = VMAX (1 - exp(-t/TAU)) ; ระยะ = VMAX (t - TAU (1 - exp(-t/TAU)))
static const double VMAX = 65.0, TAU = 8.5;
static double carV(double t) { return t <= 0 ? 0 : VMAX * (1 - exp(-t / TAU)); }
static double carX(double t) { return t <= 0 ? 0 : VMAX * (t - TAU * (1 - exp(-t / TAU))); }
static double solveT(double x) { double a = 0, b = 60; for (int i = 0; i < 60; i++) { double m = (a + b) / 2; (carX(m) < x ? a : b) = m; } return (a + b) / 2; }
// เดินเวลา : launch = วินาทีที่รถเริ่มขยับ (นาฬิกาจริง) ; Hz = ความถี่ตัวอย่าง GPS ; phase = เวลาตัวอย่างแรก
static void drive(double launch, double hz, double phase, double endT) {
  const double dt = 1.0 / hz; double nextS = phase;
  for (double t = 0; t < endT; t += 0.02) {
    g_fakeMs = 100000 + (uint32_t)(t * 1000);
    if (t >= nextS) { const double v = carV(t - launch) * 3.6; D.hasSpeed = true; D.speed = v < 1.5 ? 0 : (float)v; g_stampSim = g_fakeMs | 1; nextS += dt; }
    dragTick(g_fakeMs);
    if (dgState == DG_DONE) break;
  }
}
int main(int argc, char** argv) {
  std::string m = argv[1];
  if (m == "test") {
    const double t60 = solveT(60 / 3.6 * 0 + 0) , dummy = t60; (void)dummy;
    double tt[4]; { double a = 0, b = 60; auto sv = [&](double v) { a = 0; b = 60; for (int i = 0; i < 60; i++) { double mm = (a + b) / 2; (carV(mm) < v ? a : b) = mm; } return (a + b) / 2; };
      tt[0] = sv(60 / 3.6); tt[1] = sv(100 / 3.6); tt[2] = solveT(DG_EIGHTH); tt[3] = solveT(DG_QUARTER); }
    printf("จริง : 0-60 %.2f  0-100 %.2f  201m %.2f  402m %.2f  trap %.1f km/h\n", tt[0], tt[1], tt[2], tt[3], carV(tt[3]) * 3.6);
    for (double hz : {1.0, 2.0, 5.0}) {
      double worst = 0, sum = 0; int n = 0;
      for (int k = 0; k < 40; k++) {
        const double phase = 3.0 + (k / 40.0) / hz, launch = 5.0 + 0.37 * k / 40.0 * 1.0 + (k % 7) * 0.113;   // จังหวะออกตัวสุ่มเทียบกับตัวอย่าง
        dgReset(); g_fakeMs = 100000; D.hasSpeed = true; D.speed = 0; g_stampSim = 0; dragTick(g_fakeMs);
        dgTapAct(); drive(launch, hz, phase, 40.0);
        if (dgState != DG_DONE || dgRes[3] < 0) { printf("hz %.0f k=%d ไม่จบรอบ state=%d\n", hz, k, dgState); continue; }
        const double e = fabs(dgRes[3] - tt[3]); worst = fmax(worst, e); sum += e; n++;
        if (k == 0 || k == 13) printf("  hz %.0f k=%d : 0-60 %.2f  0-100 %.2f  201m %.2f  402m %.2f  trap %.1f\n", hz, k, dgRes[0], dgRes[1], dgRes[2], dgRes[3], dgTrap);
      }
      printf("GPS %.0f Hz : คลาดเคลื่อน 402 m เฉลี่ย %.3f s  มากสุด %.3f s (%d รอบ)\n", hz, sum / n, worst, n);
    }
    return 0;
  }
  if (m == "r3") {                                            // หน้า R3 (A/F) เทียบฟอนต์ : sim_drag r3 out.ppm [day]
    g_themeDay = argc > 3; if (g_themeDay) C_TXT = rgb565(15, 20, 30);
    sRpm = 6250; sEot = 88; sBatt = 14.2f; sAfr = 13.8f; sTps = 42; D.injMs = 3.2f; r3Enter(); dump(argv[2]); return 0; }
  if (m == "r1") {                                            // sim_drag r1 out.ppm [day]  (หน้า R2 ถูกลบแล้ว)
    g_themeDay = argc > 3; if (g_themeDay) C_TXT = rgb565(15, 20, 30);
    sRpm = 6850; r1Enter();
    dump(argv[2]); return 0; }
  if (m == "shot") {
    std::string st = argv[2]; g_themeDay = argc > 4; if (g_themeDay) C_TXT = rgb565(15, 20, 30);
    dgReset(); g_fakeMs = 100000; D.hasSpeed = st != "nogps"; D.speed = 0;
    if (st == "idle" || st == "nogps") { g_stampSim = g_fakeMs | 1; dragTick(g_fakeMs); }
    else {
      g_stampSim = g_fakeMs | 1; dragTick(g_fakeMs); dgTapAct();
      if (st != "armed") { drive(5.0, 1.0, 3.0, st == "run" ? 12.3 : 40.0); }
    }
    r4Enter(); dump(argv[3]); return 0; }
  return 1; }
