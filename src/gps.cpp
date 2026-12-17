#include "gps.h"
#include "config.h"

// ตัวแปรที่ task เครือข่าย (core 0) อ่าน / loop() (core 1) เขียน : ใช้ volatile ชนิดเล็ก ๆ พอ
static volatile uint32_t g_tAny = 0;     // เวลารับประโยคล่าสุด (ถูกต้อง)
static volatile uint32_t g_tFix = 0;     // เวลารับ RMC ที่มี fix ล่าสุด
static volatile float    g_kmh  = 0;
static volatile uint8_t  g_sats = 0;

static char    g_line[100];
static uint8_t g_n = 0;
static bool    g_over = false;

static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1)); }

// แยกฟิลด์ที่คั่นด้วย ',' (แก้ buffer ตรง ๆ) ; คืนจำนวนฟิลด์
static int splitFields(char* s, char** f, int maxf) {
  int n = 0; f[n++] = s;
  for (char* p = s; *p && n < maxf; p++) if (*p == ',') { *p = 0; f[n++] = p + 1; }
  return n;
}

static void parseLine(char* s) {          // s = "$GPRMC,....*CS" (ไม่มี CR/LF)
  if (s[0] != '$') return;
  char* star = strchr(s, '*');
  if (!star || !star[1] || !star[2]) return;
  uint8_t cs = 0; for (char* p = s + 1; p < star; p++) cs ^= (uint8_t)*p;
  int h = hexv(star[1]), l = hexv(star[2]);
  if (h < 0 || l < 0 || cs != (uint8_t)(h * 16 + l)) return;        // checksum ไม่ผ่าน -> ทิ้ง
  *star = 0;
  char* f[16]; int nf = splitFields(s + 1, f, 16);
  if (nf < 1 || strlen(f[0]) < 5) return;
  const char* id = f[0] + 2;                                        // ข้าม talker (GP / GN / GL ...)
  g_tAny = millis() | 1;
  if (!strncmp(id, "RMC", 3) && nf >= 8) {
    if (f[2][0] == 'A') {                                           // A = ข้อมูลถูกต้อง (มี fix)
      float kn = atof(f[7]), kmh = kn * 1.852f;
      if (kmh < 1.5f) kmh = 0;                                      // ตัดสัญญาณรบกวนตอนจอดนิ่ง
      g_kmh = kmh; g_tFix = millis() | 1;
    } else g_tFix = 0;
  } else if (!strncmp(id, "GGA", 3) && nf >= 8) {
    g_sats = (uint8_t)constrain(atoi(f[7]), 0, 99);
  }
}

void gpsBegin() {
  Serial1.setRxBufferSize(1024);                                    // กันล้นตอนหน้าจอวาดนาน ๆ
  Serial1.begin(GPS_BAUD, SERIAL_8N1, PIN_GPS_RX, -1);              // รับอย่างเดียว
}

void gpsLoop() {
  int guard = 256;
  while (guard-- > 0 && Serial1.available()) {
    char c = (char)Serial1.read();
    if (c == '\n' || c == '\r') {
      if (g_n && !g_over) { g_line[g_n] = 0; parseLine(g_line); }
      g_n = 0; g_over = false;
    } else if (g_n < sizeof g_line - 1) g_line[g_n++] = c;
    else g_over = true;                                             // บรรทัดยาวผิดปกติ -> ทิ้ง
  }
}

static bool fresh(uint32_t t) { return t && (int32_t)(millis() - t) <= 3000; }
bool    gpsSeen()  { return fresh(g_tAny); }
bool    gpsFix()   { return fresh(g_tFix); }
bool    gpsSpeed(float& kmh) { if (!fresh(g_tFix)) return false; kmh = g_kmh; return true; }
uint32_t gpsSpeedStamp() { return fresh(g_tFix) ? g_tFix : 0; }
uint8_t gpsSats()  { return gpsSeen() ? g_sats : 0; }
