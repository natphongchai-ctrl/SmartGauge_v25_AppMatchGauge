#include "logo.h"
#include <LittleFS.h>
#include <WebServer.h>

static const char* const LOGO_FILE = "/logo.bin";
static const char* const LOGO_TMP  = "/logo.tmp";

static File   g_rd;          // ไฟล์ที่กำลังอ่านตอนวาดหน้าบูต
static File   g_up;          // ไฟล์ชั่วคราวที่กำลังรับอัปโหลด
static size_t g_upN = 0;

static bool fsReady() { return LittleFS.begin(true); }

bool logoExists() {
  if (!fsReady() || !LittleFS.exists(LOGO_FILE)) return false;
  File f = LittleFS.open(LOGO_FILE, "r");
  if (!f) return false;
  size_t n = f.size();
  f.close();
  return n == LOGO_BYTES;
}

bool logoOpen() {
  if (g_rd) g_rd.close();
  if (!logoExists()) return false;
  g_rd = LittleFS.open(LOGO_FILE, "r");
  return (bool)g_rd;
}
size_t logoRead(uint8_t* dst, size_t n) { return g_rd ? g_rd.read(dst, n) : 0; }
void   logoClose() { if (g_rd) g_rd.close(); }

bool logoStream(WebServer& http) {
  if (!logoExists()) return false;
  File f = LittleFS.open(LOGO_FILE, "r");
  if (!f) return false;
  http.streamFile(f, "application/octet-stream");
  f.close();
  return true;
}

bool logoDelete() {
  if (!fsReady()) return false;
  if (LittleFS.exists(LOGO_TMP))  LittleFS.remove(LOGO_TMP);
  if (LittleFS.exists(LOGO_FILE)) return LittleFS.remove(LOGO_FILE);
  return true;
}

size_t logoFreeBytes() {
  if (!fsReady()) return 0;
  size_t t = LittleFS.totalBytes(), u = LittleFS.usedBytes();
  return t > u ? t - u : 0;
}

bool logoUploadBegin() {
  if (!fsReady()) return false;
  if (g_up) g_up.close();
  g_upN = 0;
  LittleFS.remove(LOGO_TMP);
  g_up = LittleFS.open(LOGO_TMP, "w");
  return (bool)g_up;
}

bool logoUploadWrite(const uint8_t* p, size_t n) {
  if (!g_up) return false;
  if (g_upN + n > LOGO_BYTES) return false;            // ใหญ่เกินจอ = ไม่ใช่ไฟล์ของเรา
  if (g_up.write(p, n) != n) return false;
  g_upN += n;
  return true;
}

bool logoUploadEnd(bool ok) {
  if (g_up) g_up.close();
  bool good = ok && g_upN == LOGO_BYTES;
  if (good) {
    LittleFS.remove(LOGO_FILE);
    good = LittleFS.rename(LOGO_TMP, LOGO_FILE);
  }
  if (!good) LittleFS.remove(LOGO_TMP);
  g_upN = 0;
  return good;
}
