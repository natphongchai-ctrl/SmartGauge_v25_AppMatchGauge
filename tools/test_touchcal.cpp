// ทดสอบคณิตศาสตร์ปรับเทียบทัช:  g++ -O2 -o /tmp/tc tools/test_touchcal.cpp && /tmp/tc
#include <cstdio>
#include <cstdlib>
#include "../src/touchcal_fit.h"
static float rnd(float a) { return ((rand() / (float)RAND_MAX) * 2 - 1) * a; }
static int run(const char* name, TcCal truth, float noiseRaw, bool expectOk) {
  const int W = 320, H = 240, I = 28;
  float sx[5] = {I, W - 1 - I, W - 1 - I, I, W / 2}, sy[5] = {I, I, H - 1 - I, H - 1 - I, H / 2};
  // ค่าดิบจำลอง = ย้อนแปลงจากตำแหน่งจอด้วยสมการจริงของแผ่นทัช (truth ใช้คำนวณ screen จาก raw จึงต้องหาตัวผกผัน)
  double det = (double)truth.a * truth.e - (double)truth.b * truth.d;
  float rx[5], ry[5];
  for (int i = 0; i < 5; i++) {
    double X = sx[i] - truth.c, Y = sy[i] - truth.f;
    rx[i] = (float)((X * truth.e - truth.b * Y) / det) + rnd(noiseRaw);
    ry[i] = (float)((truth.a * Y - truth.d * X) / det) + rnd(noiseRaw);
  }
  TcCal k; float err = 0;
  bool ok = tcFit(rx, ry, sx, sy, 5, k, err);
  bool accept = ok && err <= 14.0f;
  printf("%-34s fit=%d maxErr=%.2fpx accept=%d  (a=%.5f b=%.5f c=%.1f d=%.5f e=%.5f f=%.1f) %s\n", name, ok, err, accept, k.a, k.b, k.c, k.d, k.e, k.f, accept == expectOk ? "PASS" : "FAIL");
  return accept == expectOk ? 0 : 1;
}
int main() {
  srand(1); int bad = 0;
  // สูตรโรงงานใน config.h : x = (raw-200)/(3700-200)*319 , y = (raw-240)/(3800-240)*239
  TcCal fac = {319.0f / 3500, 0, -200 * 319.0f / 3500, 0, 239.0f / 3560, -240 * 239.0f / 3560};
  bad += run("factory-like, no noise", fac, 0, true);
  bad += run("factory-like, +-12 raw noise (~1px)", fac, 12, true);
  bad += run("factory-like, +-60 raw noise (~5px)", fac, 60, true);
  TcCal off = {319.0f / 3300, 0, -350 * 319.0f / 3300, 0, 239.0f / 3200, -420 * 239.0f / 3200};
  bad += run("panel offset/scale different", off, 20, true);
  TcCal flip = {-319.0f / 3500, 0, 3900 * 319.0f / 3500, 0, -239.0f / 3560, 3900 * 239.0f / 3560};
  bad += run("flipped 180 deg (rotation 3)", flip, 20, true);
  TcCal tilt = {319.0f / 3500, 0.02f, -250, -0.015f, 239.0f / 3560, -200};
  bad += run("slightly skewed panel", tilt, 20, true);
  bad += run("very noisy (+-400 raw ~ 30px)", fac, 400, false);
  // จุดที่แตะผิดตำแหน่ง/ซ้ำจุดเดียวกันหมด -> ต้องไม่ผ่าน
  { float rx[5] = {2000, 2000, 2000, 2000, 2000}, ry[5] = {2000, 2000, 2000, 2000, 2000}, sx[5] = {28, 291, 291, 28, 160}, sy[5] = {28, 28, 211, 211, 120};
    TcCal k; float e; bool ok = tcFit(rx, ry, sx, sy, 5, k, e);
    printf("%-34s fit=%d %s\n", "all same raw point (degenerate)", ok, !ok ? "PASS" : "FAIL"); bad += ok ? 1 : 0; }
  { float rx[5] = {300, 3600, 3600, 300, 1950}, ry[5] = {300, 300, 3700, 3700, 2000}, sx[5] = {28, 291, 291, 28, 160}, sy[5] = {28, 28, 211, 211, 120};
    rx[2] = 300; ry[2] = 300;   // ผู้ใช้แตะมุมซ้ำ
    TcCal k; float e; bool ok = tcFit(rx, ry, sx, sy, 5, k, e); bool acc = ok && e <= 14;
    printf("%-34s fit=%d maxErr=%.1f accept=%d %s\n", "user touched wrong corner", ok, e, acc, !acc ? "PASS" : "FAIL"); bad += acc ? 1 : 0; }
  printf(bad ? "SOME TESTS FAILED\n" : "ALL TESTS PASSED\n");
  return bad;
}
