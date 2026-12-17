#include "flash_core.h"
#include <string.h>

// ลำดับคำสั่งทั้งหมดถอดจากล็อกจริง (ดู FLASH_CAPTURE_REPORT_TH.md) :
//   72 05 00 F0 99            ping เข้าเซสชัน        -> 02 04 00 FA
//   7D 08 01 02 'PGM' / 7D 08 01 03 '-FI'           -> 0D 05 0x 00
//   7E 05 01 02               ขอ seed                -> 0E 07 02 00 s1 s2 ck
//   7E 07 01 03 00 00         ส่ง key (ในล็อกคงที่ 0000 ทั้งที่ seed ต่างกัน)
//   7E 06 01 01 00            ถามสถานะ               -> 0E 05 01 <stage> ck   stage: 00,10,20,30,40,50,0F
//   7E 0B 01 0B 00 00 00 FF FF FF / 7E 07 01 0E 01 90 / 7E 06 01 04 FF / 7E 05 01 05
//   7E 8B 01 06 ... บล็อกเขียน                      -> 0E 05 06 02 (ต่อ) / 0E 05 06 00 (บล็อกสุดท้าย)
//   7E 05 01 08 / 09 / 0A / 0C / 0D                 ปิดงาน
// รหัสใน FlReport.detail :  xfer ล้มเหลว = -1 echo ผิด, -2 หมดเวลา, -3 checksum, -4 ความยาวผิด ; >=0 = ไบต์สถานะที่ ECU ตอบ

#define FL_FINISH_GAP_MS  500u   // หน่วงหลังคำสั่งปิดงานแต่ละตัว ตามแคปเจอร์ต้นฉบับ
#define FL_FINISH_POLL_MS 100u   // ช่วงถามสถานะตอนปิดงาน (เดิม 1000)
static const uint8_t KEY_00 = 0x00;           // key ที่ล็อกใช้ (2 ไบต์ 00 00)

static uint8_t cks(const uint8_t* d, size_t n) {
  uint8_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return (uint8_t)(0x100 - s);
}

uint32_t flCrc32(const uint8_t* d, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= d[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

static uint8_t sum8(const uint8_t* d, size_t n) {
  uint8_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return s;
}

uint8_t flPrepareRom(uint8_t* rom) {
  rom[0] = (uint8_t)(rom[0] - sum8(rom, FL_ROM_SIZE));
  return rom[0];
}
bool flRomChecksumOk(const uint8_t* rom) { return sum8(rom, FL_ROM_SIZE) == 0; }

bool flRomMatchesPart(const uint8_t* rom, const char* part) {
  if (!part || strlen(part) < 9 || part[5] != '-') return false;
  return memcmp(rom + 1, part + 6, 3) == 0;
}

static bool blkIsBlank(const uint8_t* rom, uint32_t b) {
  const uint8_t* p = rom + b * FL_BLK_BYTES;
  for (uint32_t i = 0; i < FL_BLK_BYTES; i++) if (p[i] != 0xFF) return false;
  return true;
}
static int nextSent(const uint8_t* rom, int from) {      // บล็อกถัดไปที่ต้องส่ง (>= from) หรือ -1
  for (int b = from; b < (int)FL_BLK_COUNT; b++) if (!blkIsBlank(rom, (uint32_t)b)) return b;
  return -1;
}
uint32_t flCountBlocks(const uint8_t* rom) {
  uint32_t n = 0;
  for (uint32_t b = 0; b < FL_BLK_COUNT; b++) if (!blkIsBlank(rom, b)) n++;
  return n;
}

static uint16_t blkAddr16(uint32_t b) { return (uint16_t)((FL_ROM_BASE + b * FL_BLK_BYTES) / 16); }

size_t flBuildBlock(const uint8_t* rom, uint32_t blk, int nextBlk, uint8_t* o) {
  o[0] = 0x7E; o[1] = 0x8B; o[2] = 0x01; o[3] = 0x06;
  const uint16_t a = blkAddr16(blk);
  o[4] = a >> 8; o[5] = a & 0xFF;
  memcpy(o + 6, rom + blk * FL_BLK_BYTES, FL_BLK_BYTES);
  const uint16_t n = nextBlk >= 0 ? blkAddr16((uint32_t)nextBlk) : 0;
  o[134] = n >> 8; o[135] = n & 0xFF;
  uint32_t s = 0;
  for (int i = 4; i < 136; i++) s += o[i];
  const uint16_t s16 = (uint16_t)(0u - s);
  o[136] = s16 >> 8; o[137] = s16 & 0xFF;
  o[138] = cks(o, 138);
  return 139;
}

// ---------------------------------------------------------------
//  ส่ง 1 เฟรมแล้วรอคำตอบ 1 เฟรม  คืนความยาวคำตอบ (>=3) หรือค่าลบ (ดูหัวไฟล์)
// ---------------------------------------------------------------
static FlDbg g_dbg;
static void dbgRx(uint8_t b) { if (g_dbg.rxn < sizeof g_dbg.rx) g_dbg.rx[g_dbg.rxn++] = b; }
static int xfer2(KIo& io, const uint8_t* tx, size_t n, uint8_t* rx, size_t cap, uint32_t timeoutMs);
static FlTr g_tr[FL_TRACE_N]; static int g_trN = 0;
const FlTr* flTrace(int* count) { *count = g_trN < FL_TRACE_N ? g_trN : FL_TRACE_N; return g_tr; }
static void trPush(const FlDbg& d, bool echo) {
  FlTr t = {};
  t.txn = d.txn < 8 ? d.txn : 8; memcpy(t.tx, d.tx, t.txn);
  size_t skip = echo && d.rxn >= d.txn ? d.txn : 0;          // ตัด echo ออก เหลือเฉพาะที่ ECU ตอบ
  t.rxn = (uint8_t)(d.rxn - skip < 8 ? d.rxn - skip : 8); memcpy(t.rx, d.rx + skip, t.rxn);
  t.ret = (int8_t)d.ret;
  if (g_trN >= FL_TRACE_N) memmove(g_tr, g_tr + 1, sizeof(FlTr) * (FL_TRACE_N - 1));
  g_tr[g_trN >= FL_TRACE_N ? FL_TRACE_N - 1 : g_trN] = t;
  if (g_trN < FL_TRACE_N) g_trN++; else g_trN = FL_TRACE_N;
}
static int xfer(KIo& io, const uint8_t* tx, size_t n, uint8_t* rx, size_t cap, uint32_t timeoutMs) {
  g_dbg.txn = (uint8_t)(n < sizeof g_dbg.tx ? n : sizeof g_dbg.tx); memcpy(g_dbg.tx, tx, g_dbg.txn); g_dbg.rxn = 0;
  g_dbg.ret = xfer2(io, tx, n, rx, cap, timeoutMs);
  trPush(g_dbg, io.echo);
  return g_dbg.ret;
}
static int xfer2(KIo& io, const uint8_t* tx, size_t n, uint8_t* rx, size_t cap, uint32_t timeoutMs) {
  while (io.read(io.ctx) >= 0) {}
  io.write(io.ctx, tx, n);
  if (io.echo) {                                    // อ่าน echo ของเราเอง (ทนต่อไบต์ขยะนำหน้าไม่เกิน 16 ไบต์)
    size_t k = 0; int junk = 0;
    const uint32_t t0 = io.ms(io.ctx);
    while (k < n) {
      int c = io.read(io.ctx);
      if (c < 0) {
        if (io.ms(io.ctx) - t0 > 400 + (uint32_t)n) return -1;
        io.sleep(io.ctx, 1);
        continue;
      }
      dbgRx((uint8_t)c);
      if ((uint8_t)c == tx[k]) k++;
      else { k = ((uint8_t)c == tx[0]) ? 1 : 0; if (++junk > 16) return -1; }
    }
  }
  size_t got = 0; uint32_t tLast = io.ms(io.ctx);
  size_t want = 2;
  while (got < want) {
    int c = io.read(io.ctx);
    if (c >= 0) {
      if (got >= cap) return -4;
      dbgRx((uint8_t)c);
      rx[got++] = (uint8_t)c; tLast = io.ms(io.ctx);
      if (got == 2) {
        want = rx[1];
        if (want < 3 || want > cap) return -4;
      }
      continue;
    }
    if (io.ms(io.ctx) - tLast > (got == 0 ? timeoutMs : 200u)) return -2;
    io.sleep(io.ctx, 1);
  }
  if (sum8(rx, got) != 0) return -3;
  return (int)got;
}

// ส่งคำสั่ง 7E 05 01 <c> ; ตอบ 0E 05 <c> <status>
static int cmd7E(KIo& io, uint8_t c, uint32_t to, uint8_t* status) {
  uint8_t tx[5] = {0x7E, 0x05, 0x01, c, 0}; tx[4] = cks(tx, 4);
  uint8_t rx[16];
  int n = xfer(io, tx, 5, rx, sizeof rx, to);
  if (n < 0) return n;
  if (n != 5 || rx[0] != 0x0E || rx[2] != c) return -5;
  if (status) *status = rx[3];
  return 0;
}

static bool readStage(KIo& io, uint8_t* st) {
  static const uint8_t tx[6] = {0x7E, 0x06, 0x01, 0x01, 0x00, 0x7A};
  uint8_t rx[16];
  for (int t = 0; t < 3; t++) {
    int n = xfer(io, tx, 6, rx, sizeof rx, 1500);
    if (n == 5 && rx[0] == 0x0E && rx[2] == 0x01) { *st = rx[3]; return true; }
    io.sleep(io.ctx, 30);
  }
  return false;
}

static bool waitStage(KIo& io, uint8_t want, uint32_t timeoutMs, FlReport& r, uint32_t pollMs = 100) {
  const uint32_t t0 = io.ms(io.ctx);
  for (;;) {
    uint8_t st;
    if (readStage(io, &st)) { r.lastStage = st; if (st == want) return true; }
    if (io.ms(io.ctx) - t0 > timeoutMs) return false;
    io.sleep(io.ctx, pollMs);
  }
}

static bool ping(KIo& io) {
  static const uint8_t tx[5] = {0x72, 0x05, 0x00, 0xF0, 0x99};
  uint8_t rx[16];
  int n = xfer(io, tx, 5, rx, sizeof rx, 300);
  return n == 4 && rx[0] == 0x02 && rx[2] == 0x00;
}

static bool cmd7D(KIo& io, uint8_t sub, const char* three) {      // 7D 08 01 <sub> a b c ck -> 0D 05 <sub> 00
  uint8_t tx[8] = {0x7D, 0x08, 0x01, sub, (uint8_t)three[0], (uint8_t)three[1], (uint8_t)three[2], 0};
  tx[7] = cks(tx, 7);
  uint8_t rx[16];
  int n = xfer(io, tx, 8, rx, sizeof rx, 1500);
  return n == 5 && rx[0] == 0x0D && rx[2] == sub && rx[3] == 0x00;
}

static void prog(KIo& io, int ph, uint32_t d, uint32_t t) { if (io.progress) io.progress(io.ctx, ph, d, t); }

static FlReport fail(FlReport& r, FlResult res, int detail) { r.res = res; r.detail = detail; r.dbg = g_dbg; return r; }

// ---- 1) เชื่อม + 2) ปลดล็อก PGM/-FI + ถามสถานะ 1 ครั้ง : ใช้ร่วมกันระหว่าง flArm (เตรียมล่วงหน้า) กับ flRun ปกติ ----
// แคปเจอร์ต้นฉบับ : wake -> 72 05 71 00 (อ่านรหัส) -> 7D PGM -> 7D -FI ติดกันทันที ไม่มี ping ซ้ำ/อ่านจำนวนแฟลช/รอ 1 วิ  (ตัดขั้นเดิมออก ~2.5 วิ)
static bool connectAndUnlock(KIo& io, FlReport& r) {
  prog(io, FLP_CONNECT, 0, 1);
  bool up = false;
  for (int t = 0; t < 3 && !up; t++) { up = ping(io); if (!up) io.sleep(io.ctx, 150); }
  if (!up && io.wake) {
    for (int t = 0; t < 4 && !up; t++) { io.wake(io.ctx); io.sleep(io.ctx, 200); up = ping(io); }
  }
  if (!up) { fail(r, FL_E_PING, 0); return false; }
  prog(io, FLP_UNLOCK, 0, 1);
  if (!cmd7D(io, 0x02, "PGM")) { fail(r, FL_E_UNLOCK, 1); return false; }
  io.sleep(io.ctx, 5);
  if (!cmd7D(io, 0x03, "-FI")) { fail(r, FL_E_UNLOCK, 1); return false; }
  io.sleep(io.ctx, 200);
  uint8_t s0 = 0; if (!readStage(io, &s0)) { fail(r, FL_E_UNLOCK, 4); return false; }   // ล็อกถามสถานะ (=00) ก่อนขอ seed
  r.lastStage = s0;
  return true;
}

// เตรียมล่วงหน้า : ทำถึงขั้นถามสถานะแล้วเงียบ (ห้ามส่งอะไรเข้าสายอีกจนกว่าจะเรียก flRun(..., armed=true)) ; armedAtMs = เวลาที่เริ่มเงียบ
FlReport flArm(KIo& io, uint32_t* armedAtMs) {
  FlReport r; g_trN = 0;
  if (!connectAndUnlock(io, r)) return r;
  if (armedAtMs) *armedAtMs = io.ms(io.ctx);
  r.res = FL_OK;
  return r;
}

FlReport flRun(KIo& io, const uint8_t* rom, bool armed, uint32_t armedAtMs) {
  FlReport r;
  g_trN = 0;
  r.blockTotal = flCountBlocks(rom);
  uint8_t rx[16];

  uint32_t silentFrom;
  if (armed) {
    silentFrom = armedAtMs;                                            // ผ่าน flArm มาแล้ว : เงียบมาตั้งแต่ตอนนั้น
  } else {
    if (!connectAndUnlock(io, r)) return r;
    silentFrom = io.ms(io.ctx);
  }

  // ล็อกที่ดักพร้อมเวลา : หลังถามสถานะนี้ เครื่องมือเดิม "เงียบ ~11 วินาที" (ไม่ส่งอะไรเลย) แล้วค่อยขอ seed (ทดสอบแล้ว 5 วิไม่พอ -> UNLOCK FAILED 3)
  // นับเวลาเงียบจาก silentFrom : ถ้าเตรียมล่วงหน้าไว้นานพอ ก็ไม่ต้องรออีก
  for (;;) {
    const uint32_t el = io.ms(io.ctx) - silentFrom;
    if (el >= (uint32_t)FL_SILENCE_S * 1000u) break;
    prog(io, FLP_UNLOCK, el / 1000u, FL_SILENCE_S);
    io.sleep(io.ctx, 250);
  }
  prog(io, FLP_UNLOCK, FL_SILENCE_S, FL_SILENCE_S);
  {
    static const uint8_t seedReq[5] = {0x7E, 0x05, 0x01, 0x02, 0x7A};
    int n = -2;
    // เครื่องจริงตอบ 0E 05 02 FF (ไม่ให้ seed) และไม่ตอบ 7D ซ้ำ = น่าจะอยู่โหมดโปรแกรม/เคยออก seed ค้างไว้จากรอบก่อน
    // key ในล็อกเป็น 00 00 ตายตัว -> ลองขอ seed 3 ครั้ง ถ้ายังได้ FF ให้ลองส่ง key ตรง ๆ 1 ครั้ง (ไม่ยิงซ้ำ กัน ECU ล็อกตัวเอง)
    bool seedFF = false;
    for (int t = 0; t < 2 && n != 7; t++) {
      n = xfer(io, seedReq, 5, rx, sizeof rx, 3000);
      if (n == 7 && rx[3] != 0x00) n = 5;
      seedFF = (n == 5 && rx[0] == 0x0E && rx[2] == 0x02 && rx[3] == 0xFF);
      if (n == 7) break;
      io.sleep(io.ctx, 2000);
    }
    if (n != 7 && seedFF) goto trykey;
    if (n != 7 || rx[0] != 0x0E || rx[2] != 0x02 || rx[3] != 0x00) return fail(r, FL_E_UNLOCK, 2);
    r.seed[0] = rx[4]; r.seed[1] = rx[5];
  }
  trykey:
  {
    uint8_t tx[7] = {0x7E, 0x07, 0x01, 0x03, KEY_00, KEY_00, 0}; tx[6] = cks(tx, 6);
    int n = xfer(io, tx, 7, rx, sizeof rx, 3000);
    if (n != 5 || rx[0] != 0x0E || rx[2] != 0x03 || rx[3] != 0x00) return fail(r, FL_E_UNLOCK, 3);
  }
  if (!waitStage(io, 0x10, 3000, r)) return fail(r, FL_E_STAGE, 0x10);

  // ---- 3) เตรียมลบ/เขียน ----
  if (io.aborted && io.aborted(io.ctx)) return fail(r, FL_E_ABORT, 0);
  prog(io, FLP_ERASE, 0, 1);
  {
    static const uint8_t t0b[11] = {0x7E, 0x0B, 0x01, 0x0B, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0x6E};
    int n = xfer(io, t0b, 11, rx, sizeof rx, 1000);
    if (n != 5 || rx[0] != 0x0E || rx[2] != 0x0B || rx[3] != 0x00) return fail(r, FL_E_PREP, 0x0B);
  }
  if (!waitStage(io, 0x20, 3000, r)) return fail(r, FL_E_STAGE, 0x20);
  {
    static const uint8_t t0e[7] = {0x7E, 0x07, 0x01, 0x0E, 0x01, 0x90, 0xDB};
    int n = xfer(io, t0e, 7, rx, sizeof rx, 1000);
    if (n != 4 || rx[0] != 0x0E || rx[2] != 0x0E) return fail(r, FL_E_PREP, 0x0E);
  }
  if (io.aborted && io.aborted(io.ctx)) return fail(r, FL_E_ABORT, 1);
  r.eraseStarted = true;                                   // นับจากตรงนี้ ECU ถูกแตะแล้ว
  {
    static const uint8_t t04[6] = {0x7E, 0x06, 0x01, 0x04, 0xFF, 0x78};
    int n = xfer(io, t04, 6, rx, sizeof rx, 5000);
    if (n != 5 || rx[0] != 0x0E || rx[2] != 0x04 || rx[3] != 0x00) return fail(r, FL_E_PREP, 0x04);
  }
  io.sleep(io.ctx, 2000);                                  // ล็อกจริง: 7E 05 01 05 ตามหลัง 04 FF ประมาณ 2.0 วินาที (ECU กำลังลบ)
  uint8_t st = 0;
  { int n = cmd7E(io, 0x05, 5000, &st); if (n < 0 || st != 0x00) return fail(r, FL_E_PREP, 0x05); }
  if (!waitStage(io, 0x30, 30000, r)) return fail(r, FL_E_STAGE, 0x30);

  // ---- 4) เขียน ----
  io.sleep(io.ctx, 50);
  uint8_t blk[139];
  uint32_t sent = 0;
  int b = nextSent(rom, 0);
  while (b >= 0) {
    const int nx = nextSent(rom, b + 1);
    flBuildBlock(rom, (uint32_t)b, nx, blk);
    const int n = xfer(io, blk, 139, rx, sizeof rx, 2000);
    const uint8_t want = nx < 0 ? 0x00 : 0x02;
    r.blockIdx = sent;
    if (n != 5 || rx[0] != 0x0E || rx[2] != 0x06) return fail(r, FL_E_BLOCK, n < 0 ? n : -5);
    if (rx[3] != want) return fail(r, FL_E_BLOCK, rx[3]);
    sent++;
    prog(io, FLP_WRITE, sent, r.blockTotal);
    b = nx;
  }

  // ---- 5) ปิดงาน ----
  prog(io, FLP_FINISH, 0, 5);
  io.sleep(io.ctx, 20);
  static const struct { uint8_t c, stage; } FIN[4] = {{0x08, 0x40}, {0x09, 0x50}, {0x0A, 0x50}, {0x0C, 0x0F}};
  for (int i = 0; i < 4; i++) {
    int n = cmd7E(io, FIN[i].c, 5000, &st);
    if (n < 0 || st != 0x00) return fail(r, FL_E_FINISH, FIN[i].c);
    io.sleep(io.ctx, FL_FINISH_GAP_MS);   // ต้นฉบับรอ ~0.52 วิหลังแต่ละคำสั่ง (0A: สถานะ 50 ค้างจาก 09 จึงห้ามถามแล้วไปต่อทันที)
    // FAST: เดิมหน่วงตายตัว 1 วิ + ถามสถานะทุก 1 วิ (4 คำสั่ง = เสียเวลา 4-8 วิ) -> ถามสถานะทันทีแล้วถี่ขึ้นเป็นทุก 100 ms (timeout เท่าเดิม 15 วิ)
    if (!waitStage(io, FIN[i].stage, 15000, r, FL_FINISH_POLL_MS)) return fail(r, FL_E_FINISH, 0x100 | FIN[i].c);
    prog(io, FLP_FINISH, (uint32_t)i + 1, 5);
  }
  {
    int n = cmd7E(io, 0x0D, 5000, &st);                    // ตอบ 0E 05 0D 0F ในล็อก (ไม่ใช่ 00) -> รับทุกค่า
    if (n < 0) return fail(r, FL_E_FINISH, 0x0D);
    r.lastStage = st;
  }
  prog(io, FLP_FINISH, 5, 5);
#if FL_RESET_CMD_LEN > 0
  {                                                        // สั่งรีสตาร์ต ECU (คำสั่งที่ผู้ใช้กำหนดใน flash_core.h) ; ไม่สนผลตอบ
    static const uint8_t rst[] = FL_RESET_CMD;
    uint8_t rb[16];
    xfer(io, rst, sizeof rst, rb, sizeof rb, 500);
  }
#endif

  // ---- 6) ยืนยันว่าเขียนจบ ----
  // แคปเจอร์ต้นฉบับ : หลัง 0D ECU ไม่รีสตาร์ตเอง ไม่ตอบ ping/72 แต่ตอบ 7E 06 01 01 00 ด้วยสถานะ 0F -> ใช้ถามสถานะยืนยัน (เผื่อมีคำสั่งรีสตาร์ต ก็ลอง ping ด้วย)
  io.sleep(io.ctx, 500);
  bool back = false;
  const int MAXT = 8;
  for (int t = 0; t < MAXT && !back; t++) {
    prog(io, FLP_RECONNECT, (uint32_t)t, MAXT);
    uint8_t s2;
    if (readStage(io, &s2)) { r.lastStage = s2; if (s2 == 0x0F) { back = true; break; } }
    if (ping(io)) { back = true; break; }
    io.sleep(io.ctx, 500);
  }
  prog(io, FLP_DONE, 1, 1);
  r.res = back ? FL_OK : FL_W_NORECONNECT;
  return r;
}
