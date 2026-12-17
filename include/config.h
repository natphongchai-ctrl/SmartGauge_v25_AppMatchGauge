#pragma once
#include <Arduino.h>

// ============================================================
//  PGM-FI Smart Gauge - การตั้งค่าทั้งหมดอยู่ที่ไฟล์นี้
// ============================================================

// ---------- จอ / ทัช (ESP32-2432S028R) ----------
#define SCREEN_W        320
#define SCREEN_H        240
#define SCREEN_ROTATION 1        // 1 = ปกติ, 3 = กลับหัว 180° (ทัชจะกลับให้อัตโนมัติ)
#define PIN_BL          21       // ไฟพื้นหลังจอ (PWM)
#define SCREEN_INVERT   0        // ส่งคำสั่งกลับขั้วสีให้จอ: 0 = INVOFF (พื้นดำ สีปกติ)  1 = INVON   ถ้าพื้นขาว/สีตรงข้ามให้สลับค่านี้

#define PIN_TOUCH_CLK   25
#define PIN_TOUCH_MOSI  32
#define PIN_TOUCH_MISO  39
#define PIN_TOUCH_CS    33
#define PIN_TOUCH_IRQ   36
// ค่า calibrate ทัช (ถ้าจิ้มแล้วตำแหน่งเพี้ยน ปรับตรงนี้)
#define TS_MINX 200
#define TS_MAXX 3700
#define TS_MINY 240
#define TS_MAXY 3800

// ---------- K-Line (ต่อผ่านวงจร L9637D / MC33290 ฯลฯ) ----------
#define K_BAUD          10400
#define PIN_K_RX        22       // CN1 pin IO22  (ต้องลดแรงดันเหลือ 3.3V !)
#define PIN_K_TX        27       // CN1 pin IO27
#define K_HAS_ECHO      1        // 1 = วงจร K-Line ส่งข้อมูลย้อนกลับมาที่ RX (ตรงกับสเปคที่ให้มา)
#define K_STRICT_CHECKSUM 0      // 1 = ทิ้งแพ็กเก็ตตอบกลับที่ checksum ไม่ผ่าน
#define K_REPLY_TIMEOUT_MS 250

// ---------- โมดูล GPS (NEO-6M) : ต่อ GPS TX -> IO35 (P3) , VCC -> 3V3 , GND -> GND ----------
#define PIN_GPS_RX      35       // ขารับอย่างเดียว (input-only) ว่างบนบอร์ด ESP32-2432S028R
#define GPS_BAUD        9600     // ค่าเริ่มต้นของ NEO-6M

// ---------- ค่าสเกลเกจ / โซนสี ----------
constexpr float RPM_MAX        = 12000.0f;  // เต็มสเกลวงล้อ
constexpr float RPM_WARN       = 8000.0f;   // เริ่มสีส้ม (เตือนก่อนถึงเรดไลน์)
constexpr float RPM_REDLINE    = 8500.0f;   // เรดไลน์ 8,500 : ตัวเลข/สเกล/โซนแดงทุกหน้าเริ่มแดงที่นี่ (แถบไฟเปลี่ยนเกียร์กระพริบ)

constexpr float EOT_COLD       = 60.0f;     // < นี้ = น้ำเงิน/ฟ้า (เครื่องยังเย็น)
constexpr float EOT_HOT        = 110.0f;    // > นี้ = เหลือง
constexpr float EOT_CRIT       = 125.0f;    // > นี้ = แดง

constexpr float BATT_LOW       = 11.8f;
constexpr float BATT_WARN_LOW  = 12.4f;
constexpr float BATT_HIGH      = 15.0f;

// ---------- UI ----------
#define FRAME_MS        28       // ~35 fps
#define HIST_MS         50       // กราฟ: เก็บตัวอย่างทุก 50 ms (300 จุด = 15 วินาที)

// ---------- NAT ssk Remap : AFR map recorder ----------
#define MAP_FILE        "/afrmap.bin"   // ไฟล์บันทึกใน flash (LittleFS)
#define TPS_TILE_USE_PCT 1              // 1 = ช่อง TPS ในหน้าใหม่แสดงค่า ECU 0-72.5 (ตรงกับแกนตาราง MAP)
                                        // 0 = แสดงสเกล 0-100%

// ---------- สูตรคำนวณ AFR จากไบต์ O2 ของ ECU (TABLE 0x20, ไบต์แรกของข้อมูล) ----------
//  1 = ตรงกับโปรแกรมอ่าน ECU (docs/Giorno.xml ค่า "AFR" ในหน้า Live Data): AFR = 20 - 0.17857 x ไบต์   (ค่าเริ่มต้น)
//  2 = ตาราง "AF" lookup ใน docs/Giorno.xml (แรงดัน O2 0-1 V -> AFR 20..10, interpolate เชิงเส้น)
//  0 = ตารางเดิม (จากคู่มือมิเตอร์ LED, ช่วง 0-1.5 V)
//  หมายเหตุ: เปลี่ยนค่านี้แล้วไฟล์ตาราง MAP ที่เคยบันทึกไว้จะถูกล้างอัตโนมัติ (สเกลไม่เท่ากัน ห้ามปนกัน)
#define AFR_MODE        1

// ---------- โหมดเด้ง ----------
#define BOUNCE_LOCK_VAL 0.998f   // ECU ที่ช่างล็อกโหมดแล้ว (ปิดค่าชดเชย): LTFT และ STFT จะนิ่งที่ค่านี้ และ MODE เป็น 0 หรือ 1 -> ไม่เตือน
#define BOUNCE_LOCK_TOL 0.003f   // ถ้า LTFT/STFT ไม่ใช่ค่านี้ หรือ MODE > 1 = ยังเป็นโหมดเด้ง -> หน้า HOME แจ้งเตือน "ล็อกโหมดด่วน"
                                 // (ค่า LTFT / STFT / MODE ที่แสดงอ่านจาก ECU จริง ไม่ได้ตั้งเอง)

// ---------- หน้าบูต/รีบูต ----------
#define SPLASH_HOLD_MS    2500   // เวลาค้างโลโก้ก่อนเข้าหน้าหลัก (มิลลิวินาที) ; เดิมเป็นแถบโหลด ~3.3 วิ

// ---------- เชื่อมแอปมือถือ (Wi-Fi) ----------
#define MOBILE_SSID  "NAT-GAUGE"     // ชื่อ Wi-Fi ที่เกจปล่อย
#define MOBILE_PASS  "12345678"      // รหัสผ่าน (ต้องยาว 8 ตัวขึ้นไป) ควรเปลี่ยนเป็นของตัวเอง
#define MOBILE_CH    6               // ช่อง Wi-Fi 1-11

// ROM ที่แฟลชได้ต้องมี 3 ไบต์นี้ที่ตำแหน่ง 1..3 ("K03S10A")
#define FLASH_ROM_TAG    "K03"

// ---------- หน้า R4 : DRAG จับเวลาแข่ง (ใช้ความเร็ว GPS) ----------
#define DRAG_AUTO_ARM     0        // 0 = ต้องแตะหน้าจอ "ARM" ก่อนจึงจะจับเวลา (แนะนำ ไม่เริ่มนับเองตอนขับปกติ) ; 1 = จอดนิ่งแล้วพร้อมเอง ออกตัวได้เลยไม่ต้องแตะ
#define DRAG_START_KMH    3.0f     // ความเร็วที่ถือว่า "ออกตัวแล้ว"
#define DRAG_STOP_KMH     1.5f     // ต่ำกว่านี้ถือว่าจอดนิ่ง

// ปิด Wi-Fi อัตโนมัติเมื่อไม่มีมือถือต่ออยู่ครบเวลานี้ (มิลลิวินาที) ; 0 = ไม่ปิดเอง
// ปิดเฉพาะใน RAM : รีสตาร์ท/ปิดเปิดเครื่อง = เปิด Wi-Fi ตามเดิม ; ปุ่ม Wi-Fi ที่หน้า PHONE จะแสดง OFF และกดเพื่อเปิดใหม่ได้
#ifndef WIFI_IDLE_OFF_MS
#define WIFI_IDLE_OFF_MS 600000UL
#endif
