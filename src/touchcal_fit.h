#pragma once
// ============================================================
//  คณิตศาสตร์ปรับเทียบทัช (ไม่พึ่ง Arduino -> ทดสอบบนคอมได้ด้วย tools/test_touchcal.cpp)
//   แปลงค่าดิบของ XPT2046 (rx, ry) -> พิกเซลจอ :  sx = a*rx + b*ry + c ,  sy = d*rx + e*ry + f
//   หาสัมประสิทธิ์ด้วย least squares จากจุดอ้างอิงตั้งแต่ 3 จุดขึ้นไป (เกจใช้ 5 จุด : 4 มุม + กลาง)
//   วิธีนี้ชดเชยทั้งสเกล/ออฟเซ็ต/การกลับด้าน/การเอียงของแผ่นทัช ในสูตรเดียว
// ============================================================
#include <math.h>

struct TcCal { float a, b, c, d, e, f; };

// แก้ระบบสมการ 3x3 (กฎของ Cramer) ; คืน false ถ้าเมทริกซ์เสื่อม
static inline bool tcSolve3(const double M[3][3], const double R[3], double X[3]) {
  auto det3 = [](double a, double b, double c, double d, double e, double f, double g, double h, double i) {
    return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  };
  const double D = det3(M[0][0], M[0][1], M[0][2], M[1][0], M[1][1], M[1][2], M[2][0], M[2][1], M[2][2]);
  if (!(fabs(D) > 1e-9)) return false;
  X[0] = det3(R[0], M[0][1], M[0][2], R[1], M[1][1], M[1][2], R[2], M[2][1], M[2][2]) / D;
  X[1] = det3(M[0][0], R[0], M[0][2], M[1][0], R[1], M[1][2], M[2][0], R[2], M[2][2]) / D;
  X[2] = det3(M[0][0], M[0][1], R[0], M[1][0], M[1][1], R[1], M[2][0], M[2][1], R[2]) / D;
  return true;
}

// rx,ry = ค่าดิบที่อ่านได้ตอนแตะ ; sx,sy = ตำแหน่งเป้าบนจอ (พิกเซล) ; n จุด
// คืน true ถ้าได้คำตอบ ; maxErr = ระยะคลาดเคลื่อนสูงสุด (พิกเซล) ระหว่างตำแหน่งที่คำนวณกับเป้าจริง
static inline bool tcFit(const float* rx, const float* ry, const float* sx, const float* sy, int n, TcCal& o, float& maxErr) {
  if (n < 3) return false;
  const double K = 4096.0;                       // ทำให้ค่าดิบเป็นช่วง ~0..1 ก่อนคำนวณ (เมทริกซ์เสถียรขึ้น)
  double Sxx = 0, Sxy = 0, Sx = 0, Syy = 0, Sy = 0, Rx[3] = {0, 0, 0}, Ry[3] = {0, 0, 0};
  for (int i = 0; i < n; i++) {
    const double x = rx[i] / K, y = ry[i] / K;
    Sxx += x * x; Sxy += x * y; Sx += x; Syy += y * y; Sy += y;
    Rx[0] += x * sx[i]; Rx[1] += y * sx[i]; Rx[2] += sx[i];
    Ry[0] += x * sy[i]; Ry[1] += y * sy[i]; Ry[2] += sy[i];
  }
  const double M[3][3] = {{Sxx, Sxy, Sx}, {Sxy, Syy, Sy}, {Sx, Sy, (double)n}};
  double A[3], B[3];
  if (!tcSolve3(M, Rx, A) || !tcSolve3(M, Ry, B)) return false;
  o.a = (float)(A[0] / K); o.b = (float)(A[1] / K); o.c = (float)A[2];
  o.d = (float)(B[0] / K); o.e = (float)(B[1] / K); o.f = (float)B[2];
  maxErr = 0;
  for (int i = 0; i < n; i++) {
    const double px = o.a * (double)rx[i] + o.b * (double)ry[i] + o.c;
    const double py = o.d * (double)rx[i] + o.e * (double)ry[i] + o.f;
    const double e = sqrt((px - sx[i]) * (px - sx[i]) + (py - sy[i]) * (py - sy[i]));
    if (e > maxErr) maxErr = (float)e;
  }
  return isfinite(o.a) && isfinite(o.b) && isfinite(o.c) && isfinite(o.d) && isfinite(o.e) && isfinite(o.f);
}

static inline void tcApply(const TcCal& k, int rx, int ry, float& x, float& y) {
  x = k.a * rx + k.b * ry + k.c;
  y = k.d * rx + k.e * ry + k.f;
}
