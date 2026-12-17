#pragma once
// ============================================================
//  Honda K-Line ECU flash — โปรโตคอลล้วน ๆ (ไม่แตะฮาร์ดแวร์ ไม่ใช้ Arduino)
//  ถอดจากล็อกจริงของ ECU WAVE 110 (ID 0101880D01, ROM 64 KB เริ่ม 0x8000)
//  แยกไฟล์นี้ออกมาเพื่อทดสอบบนเครื่องคอมกับ ECU จำลองได้ (tools/test_flash/)
// ============================================================
#include <stdint.h>
#include <stddef.h>

#define FL_SILENCE_S  11         // วินาทีที่เงียบหลัง -FI ก่อนขอ seed : 5 วิทดสอบแล้ว UNLOCK FAILED (3) ; ต้นฉบับเงียบ ~11.15 วิ
// คำสั่งรีสตาร์ต ECU หลังปิดงาน (0D) : ยังไม่มีในแคปเจอร์ จึงปิดไว้ (LEN 0)
// ถ้ารู้คำสั่ง ใส่เฟรมเต็มรวมเช็คซัม เช่น #define FL_RESET_CMD {0x7E,0x05,0x01,0xXX,0xCK}  แล้วตั้ง FL_RESET_CMD_LEN เป็น 1
#ifndef FL_RESET_CMD_LEN
#define FL_RESET_CMD_LEN 0
#endif
#define FL_ROM_SIZE   65536u     // ไฟล์ ROM ที่รับ = 64 KB พอดี
#define FL_ROM_BASE   0x8000u    // ที่อยู่ ROM ตัวแรกใน ECU
#define FL_BLK_BYTES  128u       // ข้อมูลต่อบล็อก
#define FL_BLK_COUNT  (FL_ROM_SIZE / FL_BLK_BYTES)   // 512 บล็อก (ส่งเฉพาะบล็อกที่ไม่ใช่ 0xFF ทั้งหมด)

struct KIo {
  void*    ctx;
  void     (*write)(void* ctx, const uint8_t* d, size_t n);   // ส่งและรอจนออกสายหมด
  int      (*read)(void* ctx);                                // อ่าน 1 ไบต์ ; -1 = ยังไม่มี
  uint32_t (*ms)(void* ctx);
  void     (*sleep)(void* ctx, uint32_t ms);
  void     (*wake)(void* ctx);                                // ปลุก ECU (ลำดับ init K-Line) ; null ได้
  bool     (*aborted)(void* ctx);                             // ผู้ใช้กดยกเลิก (ตรวจเฉพาะก่อนเริ่มลบ) ; null ได้
  void     (*progress)(void* ctx, int phase, uint32_t done, uint32_t total);   // null ได้
  bool     echo;                                              // สาย K-Line สะท้อนไบต์ที่ส่งกลับมาที่ RX
};

enum FlPhase : int {
  FLP_IDLE = 0, FLP_CONNECT, FLP_UNLOCK, FLP_ERASE, FLP_WRITE, FLP_FINISH, FLP_RECONNECT, FLP_DONE
};

enum FlResult : int {
  FL_OK = 0,
  FL_E_ABORT,        // ยกเลิกก่อนลบ (ECU ยังไม่ถูกแตะ)
  FL_E_PING,         // ECU ไม่ตอบ 72 05 00 F0 99
  FL_E_UNLOCK,       // ส่ง PGM-FI / seed / key ไม่ผ่าน
  FL_E_PREP,         // คำสั่งเตรียมลบ/เขียน (0B/0E/04/05) ไม่ผ่าน
  FL_E_STAGE,        // สถานะ ECU ไม่ถึงค่าที่ควรเป็นในเวลาที่กำหนด
  FL_E_BLOCK,        // ECU ไม่ตอบรับบล็อก  (ECU ถูกลบแล้ว/เขียนค้าง : ต้องแฟลชใหม่ทันที)
  FL_E_FINISH,       // คำสั่งปิดงาน 08/09/0A/0C/0D ไม่ผ่าน (ข้อมูลเขียนครบแล้ว)
  FL_W_NORECONNECT   // เขียนเสร็จแต่ ECU ยังไม่ตอบกลับหลังรีสตาร์ท (ไม่ใช่ error ชัด ๆ)
};

// ไบต์ดิบของการส่ง/รับครั้งล่าสุด (ไว้ดูสาเหตุเมื่อ ECU ตอบไม่ตรงที่คาด)
struct FlDbg { uint8_t tx[14]; uint8_t txn; uint8_t rx[28]; uint8_t rxn; int ret; };
struct FlTr { uint8_t tx[8]; uint8_t txn; uint8_t rx[8]; uint8_t rxn; int8_t ret; };
#define FL_TRACE_N 16
const FlTr* flTrace(int* count);      // ประวัติการส่ง/รับล่าสุด (เก่า -> ใหม่) ไว้วินิจฉัย

struct FlReport {
  FlDbg dbg = {};
  FlResult res = FL_OK;
  uint32_t blockIdx = 0, blockTotal = 0;   // บล็อกที่ส่งอยู่ / ทั้งหมด (ตอน error)
  int      detail = 0;                     // รหัสย่อยเพิ่มเติม (ดู flash_core.cpp)
  uint8_t  seed[2] = {0, 0};
  uint8_t  lastStage = 0;
  bool     eraseStarted = false;           // true = เลยจุดที่ ECU ถูกแตะแล้ว
};

uint32_t flCrc32(const uint8_t* d, size_t n);
// แก้ไบต์แรกของ ROM ให้ผลรวมไบต์ทั้ง 64 KB (mod 256) = 0  (เครื่องมือเดิมทำแบบนี้ : C5 -> A6) ; คืนไบต์ใหม่
uint8_t flPrepareRom(uint8_t* rom);
bool    flRomChecksumOk(const uint8_t* rom);
// ไบต์ที่ 1..3 ของ ROM ("K03S10A") ต้องตรงกับกลางเบอร์ ECU เช่น "38770-K03-H01" -> "K03"
bool    flRomMatchesPart(const uint8_t* rom, const char* part);
// สร้างเฟรมบล็อกเขียน 139 ไบต์ ; blk = 0..511 ; nextBlk = บล็อกถัดไปที่จะส่ง (-1 = ไม่มี)
size_t  flBuildBlock(const uint8_t* rom, uint32_t blk, int nextBlk, uint8_t* out /*>=139*/);
uint32_t flCountBlocks(const uint8_t* rom);   // จำนวนบล็อกที่ต้องส่ง (ไม่ใช่ 0xFF ทั้งหมด)

// ตัวหลัก : ทำทั้งลำดับ ping -> unlock -> ลบ -> เขียน -> ปิดงาน -> รอ ECU กลับมา
FlReport flRun(KIo& io, const uint8_t* rom, bool armed = false, uint32_t armedAtMs = 0);
// เตรียมล่วงหน้า (เชื่อม + ปลดล็อก แล้วเงียบ) ให้ช่วงเงียบ FL_SILENCE_S วินาทีเดินระหว่างรอผู้ใช้กดเริ่ม ; ต้องไม่ส่งอะไรเข้าสายจนกว่าจะเรียก flRun(..., true, armedAtMs)
FlReport flArm(KIo& io, uint32_t* armedAtMs);
