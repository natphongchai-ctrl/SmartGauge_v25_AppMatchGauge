#pragma once
#include <Arduino.h>

// ============================================================
//  Flash ECU ผ่าน Wi-Fi : มือถืออัปโหลดไฟล์ (.bin) เข้าเกจ -> เกจแฟลชลงกล่อง Honda ทาง K-Line
//  ตัวแฟลชทำงานใน task ECU (core 0) ; หน้าจอเกจกระโดดไปหน้า FLASH เองเมื่อเริ่มแฟลช
// ============================================================
enum FlashPhase : uint8_t { FP_IDLE = 0, FP_PREP, FP_ERASE, FP_WRITE, FP_FINISH, FP_DONE, FP_ERROR, FP_ABORT };

struct FlashStatus {
  uint8_t  phase = FP_IDLE;       // FlashPhase
  uint8_t  step = 0, steps = 0;   // ขั้นตอนที่ทำอยู่ / ทั้งหมด (ช่วงเตรียม+ลบ+ปิดงาน)
  bool     dry = false;           // โหมดซ้อม (ไม่ส่งอะไรเข้า ECU)
  bool     loaded = false;        // มีไฟล์ในเกจ
  uint32_t fileSize = 0;          // ขนาดไฟล์ (ไบต์)
  uint32_t startOff = 0;          // Start Offset = ออฟเซ็ตในไฟล์ที่เริ่มแฟลช
  uint32_t baseAddr = 0;          // ที่อยู่ ECU ของไบต์แรกของไฟล์ (ออฟเซ็ต 0)
  uint32_t firstAddr = 0, lastAddr = 0;   // ที่อยู่ ECU (ไบต์) ของบล็อกแรก / บล็อกสุดท้ายที่ส่ง
  uint16_t sum16 = 0;             // เช็คซัม = ผลรวมไบต์ 16 บิต ของช่วง [Start Offset .. ท้ายไฟล์]
  uint32_t crc32 = 0;             // CRC32 ของช่วงเดียวกัน
  uint16_t blocksTotal = 0, blocksDone = 0;
  uint16_t retries = 0;           // จำนวนครั้งที่ต้องส่งบล็อกซ้ำ
  uint32_t curAddr = 0;           // ที่อยู่ ECU (ไบต์) ของบล็อกที่กำลังเขียน
  uint16_t curCk = 0;             // เช็คซัม 16 บิตของบล็อกที่กำลังเขียน
  uint32_t t0ms = 0, elapsedMs = 0;
  uint8_t  ecuId[5] = {0}; bool hasEcuId = false;
  uint8_t  ecuStatus = 0xFF;      // ไบต์สถานะล่าสุดที่ ECU ตอบ (00,10,20,30,40,50,0F)
  char     fileId[10] = "--";     // ข้อความ ID ในไฟล์ (เช่น K03S10A) ถ้าอ่านได้
  char     msg[44] = "";
};

// ----- ไฟล์ที่อัปโหลด (เก็บใน LittleFS /flash.bin) -----
bool flashFileBegin();                                  // เริ่มรับไฟล์ใหม่ (ลบของเก่า)
bool flashFileWrite(const uint8_t* b, size_t n);
bool flashFileEnd(bool ok);
void flashFileDelete();
// วิเคราะห์ไฟล์ด้วยพารามิเตอร์ที่ให้มา (off/base < 0 = อัตโนมัติ) -> เติม out (loaded, startOff, baseAddr, เช็คซัม, จำนวนบล็อก ...)
bool flashAnalyze(int32_t off, int32_t base, FlashStatus& out);

// ----- สั่งงาน -----
bool flashStart(int32_t off, int32_t base, bool dry, const char** err);   // คืน false + ข้อความผิดพลาด
void flashAbort();                                      // ยกเลิกได้เฉพาะก่อนเริ่มลบ
void flashAck();
// ----- เตรียม ECU ล่วงหน้า (ปลดล็อก PGM/-FI แล้วเงียบ ให้ช่วงเงียบ 11 วิเดินก่อนกดเริ่ม) -----
// ระหว่างเตรียมไว้ ECU อยู่โหมดโปรแกรม : ข้อมูลสดบนเกจหยุด จนกว่าจะแฟลชหรือปิด-เปิดกุญแจ (ปิดกุญแจ 10 วิ)
bool flashArm(const char** err);                        // false + ข้อความผิดพลาด
void flashDisarm();                                     // เลิกเตรียม (ไม่ได้ทำให้ ECU ออกโหมดโปรแกรม ต้องปิด-เปิดกุญแจ)
uint8_t flashArmState();                                // 0 = ไม่ได้เตรียม, 1 = กำลังเตรียม, 2 = เตรียมแล้ว (รอกดเริ่ม), 3 = เตรียมไม่สำเร็จ/หมดเวลา
uint32_t flashArmAgeMs();                               // เวลาที่ผ่านไปนับจากเตรียมเสร็จ
bool flashArmPending();                                 // ecuTask : มีคำขอเตรียม
void flashDoArm();                                      // ecuTask : ทำการเตรียม
const char* flashArmMsg();
bool flashHoldBus();                                    // ecuTask : true = ต้องเงียบสาย K-Line (กำลังเตรียม/เตรียมแล้ว) ห้ามอ่านค่าสด                                        // ผู้ใช้กดปิดผลลัพธ์ (DONE/ERROR/ABORT -> IDLE)
void flashGet(FlashStatus& out);
uint8_t flashPhase();
inline bool flashActiveOf(uint8_t ph) { return ph >= FP_PREP && ph <= FP_FINISH; }
bool flashActive();

void flashBegin();                                      // เรียกครั้งเดียวหลัง uiBegin() : โหลดข้อมูลไฟล์ที่ค้างอยู่

// ----- ใช้ภายใน ecuTask -----
bool flashPending();
void flashRun(bool alreadyConnected);
