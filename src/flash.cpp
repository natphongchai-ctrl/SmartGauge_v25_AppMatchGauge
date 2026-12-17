#include "flash.h"
#include "flash_proto.h"
#include "flash_core.h"
#include "config.h"
#include <esp_heap_caps.h>
#include "ecu.h"
#include <LittleFS.h>

// ============================================================
//  Flash ECU : ตัวทำงานจริง (รันใน task ECU) + จัดการไฟล์ที่อัปโหลด
//  โปรโตคอล/สูตรเช็คซัม ถอดจากแคปเจอร์โปรแกรมแฟลชจริง -> src/flash_proto.h (ทดสอบแล้วว่าตรงกับแคปเจอร์ทุกไบต์)
// ============================================================
#define FLASH_FILE   "/flash.bin"
constexpr uint32_t FLASH_MAX_BYTES = 512u * 1024u;

static portMUX_TYPE g_mux = portMUX_INITIALIZER_UNLOCKED;
static FlashStatus  g_st;
static volatile bool g_req = false, g_abort = false;
static volatile uint8_t  g_armSt = 0;          // 0 ไม่ได้เตรียม, 1 กำลังเตรียม, 2 เตรียมแล้ว, 3 ล้มเหลว/หมดเวลา
static volatile bool     g_armReq = false;
static volatile uint32_t g_armAt = 0;          // millis() ตอนเริ่มเงียบ
static char              g_armMsg[44] = "";
#define ARM_HOLD_MS 90000u                     // เตรียมไว้ได้นานสุด (ยังไม่รู้ว่า ECU ตัดโหมดโปรแกรมเองเมื่อไร -> กันค้าง)
static File g_up;
static bool g_upOk = false;

#define LOCK()   portENTER_CRITICAL(&g_mux)
#define UNLOCK() portEXIT_CRITICAL(&g_mux)

static bool fsReady() { return LittleFS.begin(true); }

// ---------------- ไฟล์ ----------------
bool flashFileBegin() {
  if (flashActive() || !fsReady()) return false;
  LittleFS.remove(FLASH_FILE);
  g_up = LittleFS.open(FLASH_FILE, "w");
  g_upOk = (bool)g_up;
  return g_upOk;
}
bool flashFileWrite(const uint8_t* b, size_t n) {
  if (!g_upOk || !g_up) return false;
  if ((uint32_t)g_up.size() + n > FLASH_MAX_BYTES) { g_upOk = false; return false; }
  if (g_up.write(b, n) != n) g_upOk = false;
  return g_upOk;
}
bool flashFileEnd(bool ok) {
  if (g_up) g_up.close();
  bool good = ok && g_upOk;
  if (!good) LittleFS.remove(FLASH_FILE);
  g_upOk = false;
  LOCK(); g_st.loaded = false; UNLOCK();
  if (good) { FlashStatus t; if (flashAnalyze(-1, -1, t)) { LOCK(); if (!flashActiveOf(g_st.phase)) { uint8_t ph = g_st.phase; g_st = t; g_st.phase = ph; } UNLOCK(); } }
  return good;
}
void flashFileDelete() {
  if (flashActive() || !fsReady()) return;
  LittleFS.remove(FLASH_FILE);
  LOCK(); g_st = FlashStatus(); UNLOCK();
}

static bool fsRead(void* c, uint32_t off, uint8_t* b, size_t n) {
  File* f = (File*)c;
  if ((uint32_t)f->position() != off && !f->seek(off)) return false;
  return f->read(b, n) == n;
}

// ค่าเริ่มต้นอัตโนมัติ : ไฟล์เล็ก (<= 64 KB) = ภาพตัดเฉพาะส่วนแฟลช วางที่ 0x8000 ; ไฟล์ใหญ่ = ภาพเต็ม เริ่มที่บล็อกแรกที่ไม่ใช่ FF
static void autoParams(File& f, uint32_t size, int32_t& off, int32_t& base) {
  const bool small = size <= 0x10000;
  if (base < 0) base = small ? 0x8000 : 0;
  if (off < 0) {
    off = 0;
    if (!small) {
      fp::Plan p; p.fileSize = size; uint8_t d[fp::BLK]; uint32_t o = 0;
      if (fp::findBlock(fsRead, &f, p, o, d)) off = (int32_t)o;
    }
  }
}

bool flashAnalyze(int32_t off, int32_t base, FlashStatus& out) {
  out = FlashStatus();
  if (!fsReady() || !LittleFS.exists(FLASH_FILE)) return false;
  File f = LittleFS.open(FLASH_FILE, "r");
  if (!f) return false;
  uint32_t size = f.size();
  if (size == 0 || size > FLASH_MAX_BYTES) { f.close(); return false; }
  autoParams(f, size, off, base);
  fp::Plan p; p.fileSize = size; p.startOff = (uint32_t)off; p.baseAddr = (uint32_t)base;
  fp::Scan s = fp::scan(fsRead, &f, p);
  if (s.ok) {                                            // ข้อความ ID ในไฟล์ (ไบต์ที่ 1..8 ของบล็อกแรก เช่น "K03S10A ")
    uint8_t id[8];
    if (fsRead(&f, s.firstOff + 1, id, 8)) {
      int n = 0; bool pr = true;
      for (int i = 0; i < 8; i++) { if (id[i] < 0x20 || id[i] > 0x7E) { pr = false; break; } }
      if (pr) { for (int i = 0; i < 8; i++) out.fileId[i] = id[i]; out.fileId[8] = 0; n = 8; while (n > 0 && out.fileId[n - 1] == ' ') out.fileId[--n] = 0; }
      if (!pr || n == 0) strcpy(out.fileId, "--");
    }
  }
  f.close();
  out.loaded = true; out.fileSize = size; out.startOff = p.startOff; out.baseAddr = p.baseAddr;
  // CHECKSUM แบบโปรแกรมแฟลชบน PC : ผลรวมไบต์ ROM 64 KB หลังแก้ไบต์แรก = 0 เสมอ (flPrepareRom ทำตอนแฟลช)
  out.sum16 = 0; out.crc32 = s.crc32; out.blocksTotal = s.blocks;
  out.firstAddr = p.baseAddr + s.firstOff; out.lastAddr = p.baseAddr + s.lastOff;
  if (!s.ok) { strlcpy(out.msg, "BAD RANGE / EMPTY", sizeof out.msg); return false; }
  return true;
}

void flashBegin() {
  FlashStatus t;
  if (flashAnalyze(-1, -1, t)) { LOCK(); g_st = t; UNLOCK(); }
}

// ---------------- สถานะ ----------------
void flashGet(FlashStatus& o) {
  LOCK(); o = g_st; UNLOCK();
  if (flashActiveOf(o.phase)) o.elapsedMs = millis() - o.t0ms;
}
uint8_t flashPhase() { return g_st.phase; }
bool flashActive() { return flashActiveOf(g_st.phase); }
void flashAck() {
  LOCK(); if (g_st.phase >= FP_DONE) { g_st.phase = FP_IDLE; g_st.msg[0] = 0; g_st.blocksDone = 0; g_st.retries = 0; } UNLOCK();
}
void flashAbort() { g_abort = true; }
bool flashPending() { return g_req; }

static void setStep(uint8_t ph, const char* m) {
  LOCK();
  g_st.phase = ph; g_st.step++; g_st.elapsedMs = millis() - g_st.t0ms;
  strlcpy(g_st.msg, m, sizeof g_st.msg);
  UNLOCK();
}
static void setMsg(const char* m) { LOCK(); strlcpy(g_st.msg, m, sizeof g_st.msg); UNLOCK(); }


// ---------------- เตรียม ECU ล่วงหน้า ----------------
static bool preCheck(EcuData& d, const char** err) {
  ecuGet(d);
  if (d.batt > 1.0f && d.batt < 9.5f) { *err = "BATTERY LOW (<9.5V)"; return false; }
  if (d.rpm > 300) { *err = "ENGINE MUST BE OFF"; return false; }
  uint32_t st0 = 0; int fi = ecuFlashInfo(d, &st0);
  if (!d.hasId) { *err = "ECU ID NOT READ (CONNECT FIRST)"; return false; }
  if (fi == 0) { *err = "ECU NOT IN FLASH LIST"; return false; }
  if (fi == 2) { *err = "START 0x0 ECU NOT SUPPORTED YET"; return false; }
  if (fi == 3) { *err = "ECU FLASH SIZE UNCONFIRMED"; return false; }
  return true;
}
uint8_t flashArmState() { return g_armSt; }
uint32_t flashArmAgeMs() { return g_armSt == 2 ? millis() - g_armAt : 0; }
bool flashArmPending() { return g_armReq; }
bool flashHoldBus() {
  if (g_armSt == 2 && millis() - g_armAt > ARM_HOLD_MS) { g_armSt = 3; strlcpy(g_armMsg, "ARM EXPIRED - IGN OFF 10s THEN ON", sizeof g_armMsg); }
  return g_armSt == 1 || g_armSt == 2;
}
const char* flashArmMsg() { return g_armMsg; }
void flashDisarm() { if (g_armSt != 1) { g_armSt = 0; g_armMsg[0] = 0; } }
bool flashArm(const char** err) {
  static const char* e0; if (!err) err = &e0;
  if (flashActive() || g_req || g_armReq || g_armSt == 1 || g_armSt == 2) { *err = "BUSY"; return false; }
  FlashStatus t;
  if (!flashAnalyze(-1, -1, t)) { *err = "NO FILE"; return false; }
  EcuData d; if (!preCheck(d, err)) return false;
  strlcpy(g_armMsg, "ARMING - UNLOCK ECU", sizeof g_armMsg);
  g_armSt = 1; g_armReq = true;
  return true;
}

bool flashStart(int32_t off, int32_t base, bool dry, const char** err) {
  static const char* e0; if (!err) err = &e0;
  if (flashActive() || g_req) { *err = "BUSY"; return false; }
  FlashStatus t;
  if (!flashAnalyze(off, base, t)) { *err = t.loaded ? "BAD RANGE / EMPTY FILE" : "NO FILE"; return false; }
  if (!dry) {
    const bool armed = (g_armSt == 2);
    if (!armed) { EcuData d; if (!preCheck(d, err)) return false; }          // เตรียมไว้แล้ว = เช็คไปตอนเตรียม (ข้อมูลสดหยุดอยู่)
    if (t.fileSize != 0x10000 || t.baseAddr + t.startOff != 0x8000) { *err = "NEED 64KB FILE @ START 8000"; return false; }
  }
  if (dry && (g_armSt == 1 || g_armSt == 2)) { *err = "ECU ARMED - START REAL FLASH OR IGN OFF"; return false; }
  t.dry = dry; t.phase = FP_PREP; t.t0ms = millis(); t.step = 0; t.steps = 0;
  strlcpy(t.msg, "STARTING", sizeof t.msg);
  LOCK(); g_st = t; UNLOCK();
  g_abort = false; g_req = true;
  return true;
}

static bool g_dry = false;
static void finish(uint8_t ph, const char* m) {
  LOCK(); g_st.phase = ph; g_st.elapsedMs = millis() - g_st.t0ms; strlcpy(g_st.msg, m, sizeof g_st.msg); UNLOCK();
}
// ---------------- ตัวแฟลชจริง = flash_core (ลำดับเดียวกับโปรเจกต์ที่แฟลชผ่านจริง) ----------------
static void kWrite(void*, const uint8_t* d, size_t n) { Serial2.write(d, n); Serial2.flush(); }
static int  kRead(void*) { return Serial2.available() ? Serial2.read() : -1; }
static uint32_t kMs(void*) { return millis(); }
static void kSleep(void*, uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms ? ms : 1)); }
static void kWake(void*) { ecuKInit(); }
static bool kAborted(void*) { return g_abort; }

static const uint8_t* g_rom = nullptr;      // ภาพ ROM 64 KB ที่กำลังแฟลช (ใช้ใน progress)
static int g_curBlk = -1;
static void setStepMsg(uint8_t ph, const char* m) { LOCK(); g_st.phase = ph; g_st.elapsedMs = millis() - g_st.t0ms; strlcpy(g_st.msg, m, sizeof g_st.msg); UNLOCK(); }

static void kProg(void*, int ph, uint32_t d, uint32_t t) {
  char m[48];
  switch (ph) {
    case FLP_CONNECT: setStepMsg(FP_PREP, "CONNECT ECU"); break;
    case FLP_UNLOCK:  snprintf(m, sizeof m, "UNLOCK - WAIT ECU %lu/%lu", (unsigned long)d, (unsigned long)t); setStepMsg(FP_PREP, m); break;
    case FLP_ERASE:   setStepMsg(FP_ERASE, "ERASING... WAIT"); break;
    case FLP_WRITE: {
      LOCK(); g_st.blocksDone = (uint16_t)d; g_st.elapsedMs = millis() - g_st.t0ms; if (g_st.phase != FP_WRITE) { strlcpy(g_st.msg, "WRITING", sizeof g_st.msg); g_st.phase = FP_WRITE; } UNLOCK();
      if (g_rom && d < t) {                              // บล็อกถัดไปที่จะเขียน -> โชว์ที่อยู่/เช็คซัมบนจอ
        int b = g_curBlk + 1; while (b < (int)FL_BLK_COUNT) { bool ff = true; for (uint32_t i = 0; i < FL_BLK_BYTES; i++) if (g_rom[b * FL_BLK_BYTES + i] != 0xFF) { ff = false; break; } if (!ff) break; b++; }
        if (b < (int)FL_BLK_COUNT) { g_curBlk = b; uint8_t fr[139]; flBuildBlock(g_rom, (uint32_t)b, -1, fr);
          LOCK(); g_st.curAddr = FL_ROM_BASE + (uint32_t)b * FL_BLK_BYTES; g_st.curCk = (uint16_t)((fr[136] << 8) | fr[137]); UNLOCK(); }
      }
    } break;
    case FLP_FINISH:  snprintf(m, sizeof m, "FINALIZING %lu/%lu", (unsigned long)d, (unsigned long)t); setStepMsg(FP_FINISH, m); break;
    case FLP_RECONNECT: setStepMsg(FP_FINISH, "WAIT ECU RESTART"); break;
    default: break;
  }
}

static const char* resText(const FlReport& r, char* b, size_t n) {
  switch (r.res) {
    case FL_E_ABORT:  return "ABORTED (ECU NOT ERASED)";
    case FL_E_PING:   return "NO ECU REPLY (CHECK K-LINE)";
    case FL_E_UNLOCK: snprintf(b, n, "UNLOCK FAILED (%d)", r.detail); return b;
    case FL_E_PREP:   snprintf(b, n, "PREP FAILED %02X - RETRY", r.detail & 0xFF); return b;
    case FL_E_STAGE:  snprintf(b, n, "STAGE %02X NOT REACHED", r.detail & 0xFF); return b;
    case FL_E_BLOCK:  snprintf(b, n, "BLOCK %lu FAILED - REFLASH NOW", (unsigned long)(r.blockIdx + 1)); return b;
    case FL_E_FINISH: return "FINALIZE FAILED (DATA WRITTEN)";
    default: return "FAILED";
  }
}

// สร้างภาพ ROM 64 KB (FF) จากไฟล์ : ไบต์ที่ออฟเซ็ต >= startOff ลงที่ ECU address = base + offset
static bool buildRom(uint8_t* rom, const FlashStatus& s) {
  File f = LittleFS.open(FLASH_FILE, "r");
  if (!f) return false;
  memset(rom, 0xFF, FL_ROM_SIZE);
  uint8_t buf[256];
  uint32_t off = s.startOff;
  if (!f.seek(off)) { f.close(); return false; }
  while (off < s.fileSize) {
    size_t n = f.read(buf, sizeof buf);
    if (n == 0) { f.close(); return false; }
    for (size_t i = 0; i < n; i++) {
      uint32_t a = s.baseAddr + off + (uint32_t)i;
      if (a >= FL_ROM_BASE && a < FL_ROM_BASE + FL_ROM_SIZE) rom[a - FL_ROM_BASE] = buf[i];
      else if (buf[i] != 0xFF) { f.close(); return false; }       // ข้อมูลนอกช่วง ECU
    }
    off += (uint32_t)n;
  }
  f.close();
  return true;
}


void flashDoArm() {
  g_armReq = false;
  uint32_t t0 = millis();
  ecuKDrain();
  KIo io{nullptr, kWrite, kRead, kMs, kSleep, kWake, kAborted, nullptr, K_HAS_ECHO != 0};
  uint32_t at = 0;
  FlReport rp = flArm(io, &at);
  if (rp.res == FL_OK) { g_armAt = at; g_armSt = 2; strlcpy(g_armMsg, "ARMED - PRESS START", sizeof g_armMsg); }
  else { char b[44]; g_armSt = 3; strlcpy(g_armMsg, resText(rp, b, sizeof b), sizeof g_armMsg); }
  (void)t0;
}

void flashRun(bool alreadyConnected) {
  (void)alreadyConnected;
  g_req = false;
  FlashStatus s0; flashGet(s0);
  g_dry = s0.dry;
  char m[48];
#define FAIL(txt) do { finish(FP_ERROR, txt); return; } while (0)

  if (g_dry) {                                          // ซ้อม : ไม่แตะสาย K-Line
    setStep(FP_PREP, "CONNECT (DRY)"); vTaskDelay(pdMS_TO_TICKS(400));
    setStep(FP_ERASE, "ERASE (DRY)"); vTaskDelay(pdMS_TO_TICKS(400));
    setStep(FP_WRITE, "WRITING (DRY)");
    for (uint16_t i = 1; i <= s0.blocksTotal; i++) { vTaskDelay(pdMS_TO_TICKS(12)); LOCK(); g_st.blocksDone = i; g_st.elapsedMs = millis() - g_st.t0ms; UNLOCK(); }
    setStep(FP_FINISH, "FINALIZE (DRY)"); vTaskDelay(pdMS_TO_TICKS(400));
    finish(FP_DONE, "DRY RUN OK - NOTHING SENT");
    return;
  }

  uint8_t* rom = (uint8_t*)heap_caps_malloc(FL_ROM_SIZE, MALLOC_CAP_8BIT);
  if (!rom) FAIL("NOT ENOUGH RAM");
  if (!buildRom(rom, s0)) { heap_caps_free(rom); FAIL("FILE OUT OF ECU RANGE (OFFSET/BASE?)"); }
  // ไฟล์ 64 KB ทุกรุ่นแฟลชลง ECU ในตารางได้เหมือนกัน (ตามที่ผู้ใช้สั่ง) : ไม่บล็อกถ้ารุ่นในไฟล์ไม่ตรงกับกล่อง ผู้ใช้ติ๊กยืนยันในหน้าเว็บแล้ว
  flPrepareRom(rom);                                    // แก้ไบต์แรกให้ผลรวมไบต์ทั้ง 64 KB = 0 (เหมือนเครื่องมือเดิม)
  const uint32_t tot = flCountBlocks(rom);
  LOCK(); g_st.blocksTotal = (uint16_t)tot; g_st.blocksDone = 0; UNLOCK();
  g_rom = rom; g_curBlk = -1;

  ecuKDrain();
  KIo io{nullptr, kWrite, kRead, kMs, kSleep, kWake, kAborted, kProg, K_HAS_ECHO != 0};
  const bool wasArmed = (g_armSt == 2);
  const uint32_t armAt = g_armAt;
  g_armSt = 0; g_armMsg[0] = 0;
  FlReport rep = flRun(io, rom, wasArmed, armAt);
  g_rom = nullptr; heap_caps_free(rom);
  { LOCK(); g_st.ecuStatus = rep.lastStage; UNLOCK(); }
  if (rep.res == FL_OK) finish(FP_DONE, "DONE - IGN OFF 10s THEN ON");
  else if (rep.res == FL_W_NORECONNECT) finish(FP_DONE, "DONE - IGN OFF 10s THEN ON (NO STATUS REPLY)");
  else if (rep.res == FL_E_ABORT) finish(FP_ABORT, "ABORTED (ECU NOT ERASED)");
  else FAIL(resText(rep, m, sizeof m));
#undef FAIL
}
