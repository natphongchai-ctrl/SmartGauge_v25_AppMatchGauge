#pragma once
// ============================================================
//  Honda K-Line flash : โปรโตคอลล้วน ๆ (ไม่พึ่ง Arduino) -> คอมไพล์ทดสอบบนคอมพิวเตอร์ได้
//  ถอดจากแคปเจอร์ HTerm ของโปรแกรมแฟลชจริง (K03S10A, 10400 8N1) ดู tools/test_flash_proto.cpp
//
//  เฟรมทุกชนิด :  [hdr][len][payload...][ck]   len = จำนวนไบต์ทั้งเฟรม, ck = (0x100 - sum) & 0xFF
//  ECU ตอบ hdr = hdr_ส่ง - 0x70  (72->02, 7D->0D, 7E->0E)
//
//  ลำดับที่ใช้ (ตามแคปเจอร์ ทุกค่าตรงตัว):
//    PING 72 05 00 F0 99 | ID 72 07 72 00 00 05 10 | FLASHCNT 7D 06 01 01 03 78
//    AUTH "PGM" 7D 08 01 02 50 47 4D 94 , "-FI" 7D 08 01 03 2D 46 49 BB
//    STATUS 7E 06 01 01 00 7A  (ตอบ 0E 05 01 <st> ck : 00,10,20,30,40,50,0F)
//    7E..01 02 / 03 0000 / 0B 000000 FFFFFF / 0E 0190 / 04 FF / (รอ 2 วินาที) / 05
//    เขียนบล็อก 7E 8B 01 06 <addr16 H L> <data 128> <next16 H L> <cksum16 H L> <ck>  (ตอบ 0E 05 06 02 ck ; บล็อกสุดท้ายตอบ ..06 00)
//    ปิดงาน 7E 05 01 08 / 09 / 0A / 0C / 0D
//  addr16 = ที่อยู่ในหน่วย 16 ไบต์ (0x0800 = 0x8000) ; บล็อกที่เป็น 0xFF ล้วนไม่ต้องส่ง (ข้าม) ; next16 ของบล็อกสุดท้าย = 0000
// ============================================================
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace fp {

constexpr int      BLK         = 128;      // ข้อมูลต่อบล็อก (ไบต์)
constexpr int      BLK_FRAME   = 139;      // ความยาวเฟรมบล็อกเขียนทั้งเฟรม
constexpr int      ADDR_UNIT   = 16;       // 1 หน่วย addr16 = 16 ไบต์

inline uint8_t ck8(const uint8_t* d, size_t n) {
  uint8_t s = 0;
  for (size_t i = 0; i < n; i++) s += d[i];
  return (uint8_t)(0x100 - s);
}

// ประกอบเฟรม : hdr + len + payload + ck  -> คืนความยาวเฟรม
inline size_t mk(uint8_t* o, uint8_t hdr, const uint8_t* pl, size_t n) {
  o[0] = hdr; o[1] = (uint8_t)(n + 3);
  if (n) memcpy(o + 2, pl, n);
  o[n + 2] = ck8(o, n + 2);
  return n + 3;
}

// ตรวจเฟรมตอบกลับ (hdr ตรง, len ตรง, ผลรวม = 0)
inline bool replyValid(const uint8_t* r, size_t n, uint8_t txHdr) {
  if (n < 4 || r[0] != (uint8_t)(txHdr - 0x70)) return false;
  if (r[1] < 4 || r[1] > n) return false;
  uint8_t s = 0;
  for (size_t i = 0; i < r[1]; i++) s += r[i];
  return s == 0;
}

inline bool allFF(const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n; i++) if (d[i] != 0xFF) return false;
  return true;
}

// เช็คซัม 16 บิตของบล็อก = -(sum(addr2) + sum(data128) + sum(next2)) & 0xFFFF
inline uint16_t blockCk16(uint16_t addr16, const uint8_t* data, uint16_t next16) {
  uint32_t s = (addr16 >> 8) + (addr16 & 0xFF) + (next16 >> 8) + (next16 & 0xFF);
  for (int i = 0; i < BLK; i++) s += data[i];
  return (uint16_t)(0u - s);
}

// ประกอบเฟรมเขียนบล็อก (o ต้องมี >= 139 ไบต์) ; คืน checksum16 ที่ใส่ในเฟรม
inline uint16_t blockFrame(uint8_t* o, uint16_t addr16, const uint8_t* data, uint16_t next16) {
  uint16_t c = blockCk16(addr16, data, next16);
  o[0] = 0x7E; o[1] = BLK_FRAME; o[2] = 0x01; o[3] = 0x06;
  o[4] = addr16 >> 8; o[5] = addr16 & 0xFF;
  memcpy(o + 6, data, BLK);
  o[134] = next16 >> 8; o[135] = next16 & 0xFF;
  o[136] = c >> 8; o[137] = c & 0xFF;
  o[138] = ck8(o, 138);
  return c;
}

// ---------- ตัวอ่านไฟล์ (device = LittleFS, host = หน่วยความจำ) ----------
typedef bool (*ReadFn)(void* ctx, uint32_t off, uint8_t* buf, size_t n);

struct Plan {
  uint32_t fileSize = 0;     // ขนาดไฟล์ (ไบต์)
  uint32_t startOff = 0;     // ออฟเซ็ตในไฟล์ที่เริ่มแฟลช (ต้องหาร 16 ลงตัว)
  uint32_t baseAddr = 0;     // ที่อยู่ ECU (ไบต์) ของไฟล์ออฟเซ็ต 0  ; addr ของไบต์ที่ออฟเซ็ต o = baseAddr + o
};

// อ่านบล็อกที่ออฟเซ็ต off (ท้ายไฟล์ไม่ครบ 128 -> เติม 0xFF)
inline bool readBlock(ReadFn rd, void* ctx, const Plan& p, uint32_t off, uint8_t* data) {
  uint32_t n = off + BLK <= p.fileSize ? BLK : p.fileSize - off;
  memset(data, 0xFF, BLK);
  return n == 0 || rd(ctx, off, data, n);
}

// หาบล็อกที่ไม่ใช่ FF ล้วน เริ่มจากออฟเซ็ต off (เลื่อนทีละ 128) ; คืน true และตั้ง off = ออฟเซ็ตของบล็อกนั้น
inline bool findBlock(ReadFn rd, void* ctx, const Plan& p, uint32_t& off, uint8_t* data) {
  while (off < p.fileSize) {
    if (!readBlock(rd, ctx, p, off, data)) return false;
    if (!allFF(data, BLK)) return true;
    off += BLK;
  }
  return false;
}

inline uint16_t addr16Of(const Plan& p, uint32_t off) { return (uint16_t)((p.baseAddr + off) / ADDR_UNIT); }

// ---------- CRC32 (IEEE) ----------
inline uint32_t crc32Update(uint32_t crc, const uint8_t* d, size_t n) {
  crc = ~crc;
  for (size_t i = 0; i < n; i++) {
    crc ^= d[i];
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
  }
  return ~crc;
}

struct Scan {
  uint16_t blocks = 0;        // จำนวนบล็อกที่ต้องส่ง (ไม่นับบล็อก FF ล้วน)
  uint32_t firstOff = 0, lastOff = 0;   // ออฟเซ็ตบล็อกแรก/บล็อกสุดท้ายที่ต้องส่ง
  uint16_t sum16 = 0;         // ผลรวมไบต์ (ตัดเหลือ 16 บิต) ของช่วง [startOff, fileSize)
  uint32_t crc32 = 0;         // CRC32 ของช่วงเดียวกัน
  bool ok = false;
};

// สแกนไฟล์ทั้งช่วงที่จะแฟลช : นับบล็อก + เช็คซัม
inline Scan scan(ReadFn rd, void* ctx, const Plan& p) {
  Scan s;
  uint8_t d[BLK];
  uint32_t sum = 0, crc = 0;
  bool first = true;
  if (p.startOff >= p.fileSize || (p.startOff % ADDR_UNIT) || (p.baseAddr % ADDR_UNIT)) return s;
  for (uint32_t off = p.startOff; off < p.fileSize; off += BLK) {
    uint32_t n = off + BLK <= p.fileSize ? BLK : p.fileSize - off;
    memset(d, 0xFF, BLK);
    if (!rd(ctx, off, d, n)) return s;
    for (uint32_t i = 0; i < n; i++) sum += d[i];
    crc = crc32Update(crc, d, n);
    if (!allFF(d, BLK)) {
      if (first) { s.firstOff = off; first = false; }
      s.lastOff = off; s.blocks++;
    }
  }
  s.sum16 = (uint16_t)sum; s.crc32 = crc;
  s.ok = s.blocks > 0 && ((p.baseAddr + s.lastOff) / ADDR_UNIT) <= 0xFFFF;
  return s;
}

}  // namespace fp
