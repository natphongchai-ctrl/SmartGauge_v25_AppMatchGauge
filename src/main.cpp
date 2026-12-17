#include <Arduino.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include "config.h"
#include "ecu.h"
#include "ui.h"
#include "mobile.h"
#include "gps.h"
#include "flash.h"
#include "touchcal.h"

// ทัชของ CYD ใช้ SPI แยก (VSPI) จากจอ (HSPI)
static SPIClass touchSPI(VSPI);
static XPT2046_Touchscreen ts(PIN_TOUCH_CS, PIN_TOUCH_IRQ);

static bool tDown = false;
static int tx0, ty0, tx1, ty1;
static uint32_t tLastSeen = 0, tStart = 0;

static bool readRaw(int& rx, int& ry) {          // ค่าดิบของ XPT2046 (หลังหมุนตาม ts.setRotation)
  if (!ts.tirqTouched() || !ts.touched()) return false;
  TS_Point p = ts.getPoint();
  if (p.z < 250) return false;
  rx = p.x; ry = p.y;
  return true;
}

static bool readTouch(int& x, int& y) {
  int rx, ry;
  if (!readRaw(rx, ry)) return false;
  if (touchCalMap(rx, ry, x, y)) return true;      // ปรับเทียบ 5 จุดแล้ว : ใช้สมการที่ได้ (รวมการกลับด้านไว้แล้ว)
  x = map(rx, TS_MINX, TS_MAXX, 0, SCREEN_W - 1);  // ยังไม่ได้ปรับ : สูตรเดิมจาก config.h
  y = map(ry, TS_MINY, TS_MAXY, 0, SCREEN_H - 1);
  x = constrain(x, 0, SCREEN_W - 1);
  y = constrain(y, 0, SCREEN_H - 1);
#if SCREEN_ROTATION == 3
  x = SCREEN_W - 1 - x;
  y = SCREEN_H - 1 - y;
#endif
  return true;
}

static void handleTouch(uint32_t now) {
  if (touchCalActive()) {                          // กำลังปรับเทียบทัช : ใช้ค่าดิบเท่านั้น ไม่ส่งแตะ/ปัดเข้าหน้าจอ
    int rx = 0, ry = 0;
    const bool t = readRaw(rx, ry);
    touchCalLoop(now, t, rx, ry);
    tDown = false;
    return;
  }
  int x, y;
  if (readTouch(x, y)) {
    if (!tDown) { tDown = true; tx0 = x; ty0 = y; tStart = now; }
    tx1 = x; ty1 = y; tLastSeen = now;
  } else if (tDown && now - tLastSeen > 60) {      // ปล่อยนิ้ว
    tDown = false;
    int dx = tx1 - tx0, dy = ty1 - ty0;
    if ((abs(dx) > 60 && abs(dy) < 50) || (abs(dy) > 40 && abs(dx) < 45)) uiSwipe(dx, dy, tx0, ty0);
    else if (abs(dx) < 25 && abs(dy) < 25) uiTap(tx0, ty0);
  }
}

void setup() {
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, LOW);             // ปิดไฟหลังจอเป็นอย่างแรกสุด (กันจอขาววาบก่อนหน้ารีบูต) ; uiBegin() จะค่อย ๆ เปิดไฟพร้อม splash
  Serial.begin(115200);
  Serial.println("\n[BOOT] NAT gauge start");
  touchSPI.begin(PIN_TOUCH_CLK, PIN_TOUCH_MISO, PIN_TOUCH_MOSI, PIN_TOUCH_CS);
  ts.begin(touchSPI);
  ts.setRotation(1);
  touchCalLoad();                         // ค่าปรับเทียบทัช 5 จุดที่เคยบันทึกไว้ (ถ้าไม่มี = ใช้ค่าใน config.h)

  Serial.println("[BOOT] ecuBegin");
  ecuBegin();     // task อ่าน ECU บน core 0
  Serial.println("[BOOT] uiBegin");
  uiBegin();      // จอ + splash + หน้าแรก (core 1)
  flashBegin();   // ข้อมูลไฟล์แฟลชที่ค้างอยู่ใน LittleFS (ถ้ามี)
  Serial.println("[BOOT] mobileBegin");
  gpsBegin();     // โมดูล GPS NEO-6M (Serial1 รับที่ IO35)
  mobileBegin();  // Wi-Fi + เว็บ/WebSocket สำหรับแอปมือถือ (task แยก core 0)
}

void loop() {
  static bool once = false; if (!once) { once = true; Serial.printf("[BOOT] loop OK, free heap=%u\n", ESP.getFreeHeap()); }
  uint32_t now = millis();
  handleTouch(now);
  gpsLoop();
  if (touchCalActive()) { delay(1); return; }   // ปรับเทียบทัชอยู่ : หยุดวาดหน้าปกติ/หยุดรับคำสั่งมือถือชั่วคราว (ECU ยังอ่านต่อใน task ของมัน)
  uiLoop(now);
  mobileLoop(now);
  delay(1);
}
