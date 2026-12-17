// ทดสอบ flash_core บนเครื่องคอมกับ ECU จำลอง (ตอบตามล็อกจริง)
//   g++ -std=c++17 -O1 -I../../src sim_test.cpp ../../src/flash_core.cpp -o sim_test
//   ./sim_test <rom.bin> <tx_out.txt>
#include "flash_core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>
#include <string>

struct Sim {
  // พฤติกรรมที่ใส่ความผิดพลาดได้
  int dropAckAtBlock = -1;      // ไม่ตอบบล็อกที่ n
  bool noEcho = false;
  int stuckBeforeStage = -1;    // สถานะค้างไม่ถึงค่านี้
  bool neverWake = false;
  bool needSilence = false;     // ECU ตอบ seed ได้เมื่อเงียบมาเกิน 9 วินาทีหลัง -FI (สมมติฐานจากล็อกมีเวลา)
  uint32_t tFI = 0, tLastRx = 0;
  bool seedFF = false;          // ECU ตอบ seed = FF แต่รับ key 0000
  int abortAt = 0;              // 1 = ยกเลิกก่อนลบ
  // สถานะ
  uint32_t now = 0;
  std::deque<uint8_t> rxq;
  std::vector<uint8_t> inbuf;
  std::vector<std::vector<uint8_t>> txFrames;
  uint8_t stage = 0;
  bool awake = true, rebooting = false; uint32_t rebootUntil = 0;
  bool unlocked1 = false, unlocked2 = false, keyOk = false;
  std::vector<uint8_t> mem = std::vector<uint8_t>(FL_ROM_SIZE, 0xFF);
  int blocksSeen = 0, badBlocks = 0, pings = 0;
  bool mystery = false;
  int seedCounter = 0;

  static uint8_t ck(const std::vector<uint8_t>& f) { uint8_t s = 0; for (auto b : f) s += b; return (uint8_t)(0x100 - s); }
  void reply(std::vector<uint8_t> f) { f.push_back(ck(f)); if (awake && !rebooting) for (auto b : f) rxq.push_back(b); }

  void onWrite(const uint8_t* d, size_t n) {
    now += (uint32_t)n;
    if (!noEcho) for (size_t i = 0; i < n; i++) rxq.push_back(d[i]);
    for (size_t i = 0; i < n; i++) inbuf.push_back(d[i]);
    while (inbuf.size() >= 2) {
      size_t L = inbuf[1];
      if (inbuf.size() < L) break;
      std::vector<uint8_t> f(inbuf.begin(), inbuf.begin() + L);
      inbuf.erase(inbuf.begin(), inbuf.begin() + L);
      handle(f);
    }
  }
  void handle(const std::vector<uint8_t>& f) {
    txFrames.push_back(f);
    uint32_t gap = now - tLastRx; tLastRx = now;
    if (rebooting && now >= rebootUntil) rebooting = false;
    uint8_t sum = 0; for (auto b : f) sum += b;
    if (sum) { fprintf(stderr, "SIM: bad ck frame from host\n"); badBlocks++; return; }
    if (f[0] == 0x72 && f[1] == 5 && f[2] == 0 && f[3] == 0xF0) { pings++; reply({0x02, 0x04, 0x00}); return; }
    if (f[0] == 0x72 && f[1] == 7) { reply({0x02, 0x0B, 0x72, 0x00, 0x00, 0x01, 0x01, 0x88, 0x0D, 0x01}); return; }
    if (f[0] == 0x7D && f[1] == 6) { reply({0x0D, 0x09, 0x01, 0x01, 0xFF, 0x90, 0x7E, 0x7F}); return; }
    if (f[0] == 0x7D && f[2] == 1 && (f[3] == 2 || f[3] == 3)) {
      if (f[3] == 2 && !memcmp(&f[4], "PGM", 3)) unlocked1 = true;
      if (f[3] == 3 && !memcmp(&f[4], "-FI", 3) && unlocked1) { unlocked2 = true; tFI = now; }
      reply({0x0D, 0x05, f[3], 0x00}); return;
    }
    if (f[0] != 0x7E) return;
    if (f[1] == 6 && f[3] == 1) {                                   // สถานะ
      uint8_t s = stage;
      if (stuckBeforeStage >= 0 && stage < stuckBeforeStage) s = stage;
      reply({0x0E, 0x05, 0x01, s}); return;
    }
    if (f[1] == 5 && f[3] == 2) { if (needSilence && gap < 9000) { reply({0x0E, 0x05, 0x02, 0xF0}); return; } if (seedFF) { reply({0x0E, 0x05, 0x02, 0xFF}); return; } seedCounter++; reply({0x0E, 0x07, 0x02, 0x00, (uint8_t)(0x5B + seedCounter), 0x47}); return; }
    if (f[1] == 7 && f[3] == 3) { keyOk = unlocked2 && f[4] == 0 && f[5] == 0; if (keyOk) stage = 0x10; reply({0x0E, 0x05, 0x03, (uint8_t)(keyOk ? 0 : 1)}); return; }
    if (f[1] == 0x0B && f[3] == 0x0B) { if (keyOk) stage = 0x20; reply({0x0E, 0x05, 0x0B, 0x00}); return; }
    if (f[1] == 7 && f[3] == 0x0E) { reply({0x0E, 0x04, 0x0E}); return; }
    if (f[1] == 6 && f[3] == 4) { reply({0x0E, 0x05, 0x04, 0x00}); return; }
    if (f[1] == 5 && f[3] == 5) { if (stuckBeforeStage != 0x30) stage = 0x30; reply({0x0E, 0x05, 0x05, 0x00}); mystery = true; return; }
    if (f[1] == 0x8B && f[3] == 6) {
      int idx = blocksSeen++;
      uint16_t a = (f[4] << 8) | f[5];
      uint32_t s = 0; for (int i = 4; i < 136; i++) s += f[i];
      if ((uint16_t)(0u - s) != (uint16_t)((f[136] << 8) | f[137])) badBlocks++;
      uint32_t off = (uint32_t)a * 16 - FL_ROM_BASE;
      if (off + 128 > FL_ROM_SIZE) { badBlocks++; return; }
      memcpy(&mem[off], &f[6], 128);
      bool last = ((f[134] << 8) | f[135]) == 0;
      if (idx == dropAckAtBlock) return;
      reply({0x0E, 0x05, 0x06, (uint8_t)(last ? 0 : 2)}); return;
    }
    if (f[1] == 5 && f[2] == 1) {
      uint8_t c = f[3];
      if (c == 8) stage = 0x40; else if (c == 9 || c == 0x0A) stage = 0x50; else if (c == 0x0C) stage = 0x0F;
      if (c == 0x0D) { reply({0x0E, 0x05, 0x0D, 0x0F}); rebooting = true; rebootUntil = now + 4000; awake = false; return; }
      reply({0x0E, 0x05, c, 0x00}); return;
    }
  }
};

static Sim* S;
static void w(void*, const uint8_t* d, size_t n) { S->onWrite(d, n); }
static int  r(void*) {
  if (S->mystery && S->rxq.empty()) { S->mystery = false; for (uint8_t b : {0xFF, 0x25, 0x00, 0x20, 0x7C, 0x00}) S->rxq.push_back(b); }
  if (S->rxq.empty()) { S->now++; return -1; }
  int c = S->rxq.front(); S->rxq.pop_front(); return c;
}
static uint32_t ms(void*) { return S->now; }
static void sl(void*, uint32_t t) { S->now += t; }
static void wk(void*) { if (!S->neverWake && S->now >= S->rebootUntil) { S->rebooting = false; S->awake = true; } }
static bool ab(void*) { return S->abortAt == 1; }
static int lastPhase = -1; static uint32_t lastDone = 0;
static void pg(void*, int ph, uint32_t d, uint32_t t) { lastPhase = ph; lastDone = d; (void)t; }

static int check(const char* name, bool ok) { printf("%-58s %s\n", name, ok ? "PASS" : "FAIL"); return ok ? 0 : 1; }

static FlReport run(Sim& s, const uint8_t* rom) {
  S = &s;
  KIo io{nullptr, w, r, ms, sl, wk, ab, pg, true};
  return flRun(io, rom);
}

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  std::vector<uint8_t> rom(FL_ROM_SIZE);
  FILE* f = fopen(argv[1], "rb"); if (!f || fread(rom.data(), 1, FL_ROM_SIZE, f) != FL_ROM_SIZE) { puts("อ่าน rom ไม่ได้"); return 2; } fclose(f);
  int bad = 0;
  uint8_t first0 = rom[0];
  uint8_t nb = flPrepareRom(rom.data());
  bad += check("ไบต์แรก C5 -> A6 ตามที่เครื่องมือเดิมทำ", first0 == 0xC5 && nb == 0xA6);
  bad += check("ผลรวมไบต์ทั้งไฟล์ = 0 หลังเตรียม", flRomChecksumOk(rom.data()));
  bad += check("ROM 'K03S10A' ตรงกับเบอร์ 38770-K03-H01", flRomMatchesPart(rom.data(), "38770-K03-H01"));
  bad += check("ROM ไม่ตรงกับเบอร์ 38770-K0F-T01", !flRomMatchesPart(rom.data(), "38770-K0F-T01"));
  bad += check("จำนวนบล็อกที่ส่ง = 412", flCountBlocks(rom.data()) == 412);

  { Sim s; FlReport rp = run(s, rom.data());
    bad += check("ปกติ: ผลลัพธ์ OK", rp.res == FL_OK);
    bad += check("ปกติ: ECU ได้รับ 412 บล็อก ไม่มีบล็อกเสีย", s.blocksSeen == 412 && s.badBlocks == 0);
    bad += check("ปกติ: ความจำ ECU = ROM ทุกไบต์", s.mem == rom);
    bad += check("ปกติ: seed ถูกอ่านมา", rp.seed[1] == 0x47);
    FILE* o = fopen(argv[2], "w");
    for (auto& fr : s.txFrames) { for (auto b : fr) fprintf(o, "%02X", b); fprintf(o, "\n"); }
    fclose(o);
  }
  { Sim s; s.dropAckAtBlock = 100; FlReport rp = run(s, rom.data());
    bad += check("ECU เงียบที่บล็อก 100 -> FL_E_BLOCK, eraseStarted", rp.res == FL_E_BLOCK && rp.eraseStarted && rp.blockIdx == 100 && s.blocksSeen == 101); }
  { Sim s; s.noEcho = true; FlReport rp = run(s, rom.data());
    bad += check("สายไม่ส่ง echo กลับ (แต่ตั้งว่ามี) -> FL_E_PING", rp.res == FL_E_PING); }
  { Sim s; s.needSilence = true; FlReport rp = run(s, rom.data());
    bad += check("ECU ต้องการเงียบ ~10 วิหลัง -FI ก่อนให้ seed -> ผ่าน", rp.res == FL_OK && s.mem == rom); }
  { Sim s; s.seedFF = true; FlReport rp = run(s, rom.data());
    bad += check("ECU ตอบ seed=FF -> ส่ง key ตรง ๆ แล้วแฟลชต่อได้", rp.res == FL_OK && s.mem == rom); }
  { Sim s; s.abortAt = 1; FlReport rp = run(s, rom.data());
    bad += check("ยกเลิกก่อนลบ -> FL_E_ABORT ไม่ลบ", rp.res == FL_E_ABORT && !rp.eraseStarted && s.blocksSeen == 0); }
  { Sim s; s.stuckBeforeStage = 0x30; FlReport rp = run(s, rom.data());
    bad += check("สถานะไม่ถึง 0x30 -> FL_E_STAGE ไม่เขียน", rp.res == FL_E_STAGE && s.blocksSeen == 0); }
  { Sim s; s.neverWake = true; FlReport rp = run(s, rom.data());
    bad += check("ECU ไม่กลับมา -> FL_W_NORECONNECT แต่เขียนครบ", rp.res == FL_W_NORECONNECT && s.mem == rom); }
  { Sim s; s.awake = false; s.rebooting = true; s.rebootUntil = 0xFFFFFFF; s.neverWake = true; FlReport rp = run(s, rom.data());
    bad += check("ECU ปิดอยู่ตั้งแต่แรก -> FL_E_PING", rp.res == FL_E_PING); }
  printf(bad ? "\nมี %d ข้อไม่ผ่าน\n" : "\nผ่านทั้งหมด\n", bad);
  return bad ? 1 : 0;
}
