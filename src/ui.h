#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
#include "mirror.h"
#include "ecu.h"

extern MirrorTFT tft;      // = TFT_eSPI (ไม่มีการส่งภาพไปมือถืออีกแล้ว)

void uiBegin();                      // init จอ + โหลดค่าที่บันทึก + splash (NAT ssk Remap)
void uiLoop(uint32_t now);           // เรียกทุก loop (คุมเฟรมเรตภายใน)
void uiTap(int x, int y);
// ปัด: dx,dy = ระยะที่ปัด, x0,y0 = จุดเริ่มแตะ (หน้า MAP ใช้ปัดเลื่อนตาราง, หน้าอื่นใช้เปลี่ยนหน้า)
void uiSwipe(int dx, int dy, int x0, int y0);
void uiPreviewSplash();              // โชว์หน้าบูต (โลโก้) ทันทีแล้ววาดหน้าเดิมกลับ — ใช้หลังเปลี่ยนโลโก้ผ่านมือถือ (เรียกจาก loop())
bool uiDefaultSplash(const uint8_t** data, size_t* bytes);   // ภาพโลโก้ที่ฝังในเฟิร์มแวร์ (RGB565 เต็มจอ)
void uiForceRedraw();                // วาดหน้าปัจจุบันซ้ำทั้งหน้า (ใช้ตอนมือถือเพิ่งต่อ เพื่อให้ได้ภาพครบ)

// ---- สำหรับแอปมือถือ (mobile.cpp) : อ่าน/ตั้งค่าของเกจ โดยไม่ต้องวาดภาพ ----
struct UiInfo {
  uint8_t  bri, lang, spdSrc, tempC;
  uint16_t shiftRpm;
  bool     tempOn, shiftOn, rec, bounce, tempAct, shiftAct, day;   // day = โหมดกลางวัน (ตั้งจากแอปหรือเมนู DISPLAY ที่เกจ)
};
// ---- หน้า DRAG (R4) : สถานะจับเวลาให้แอปมือถือแสดง ----
struct UiDrag { uint8_t st; bool gps; float el, dist, res[4], trap, best; };   // st 0 ยังไม่ ARM / 1 ARMED / 2 วิ่ง / 3 จบ ; res = 0-60,0-100,201 m,402 m (วินาที , -1 = ยังไม่ถึง)
void uiDragGet(UiDrag& o);
void uiSpeedMaxReset();                                           // ล้างความเร็วสูงสุด (หน้า R3 DRAG) ; เรียกจาก loop() เท่านั้น
float uiSpeedMax();                                               // ความเร็วสูงสุด km/h (0 = ยังไม่มี)
void uiDragTap();                                                 // ARM / ยกเลิก / ล้างผล (เรียกจาก loop() เท่านั้น)
void uiPeakGet(float* o);                                         // ค่าพีค 6 ค่า : RPM, ความเร็ว, ECT, MAP, IGN, BAT ต่ำสุด (ให้แอปแสดงตรงกับหน้า R10 ของเกจ)
void uiPeakReset();                                               // ล้างค่าพีคทั้งหมด ; เรียกจาก loop() เท่านั้น
void uiGetInfo(UiInfo& o);                       // อ่านค่าตั้งค่า/สถานะเตือนปัจจุบัน (เรียกจาก task ไหนก็ได้)
// ตั้งค่าจากมือถือ (เรียกจาก loop() เท่านั้น) key: bri lang veh ecu tOn tC sOn sR rec spd mc(ล้างแมพ) ms(เซฟแมพ)
void uiRemoteSet(const char* key, int val);

// ---- ธีมสี (ตั้งจากแอปมือถือเท่านั้น) : 5 กลุ่มหน้า x จานสี 12 บทบาท ----
struct ThemeInfo { uint8_t mode, preset; uint16_t role[12]; };   // mode 0 ดั้งเดิม / 1 ธีมสำเร็จรูป / 2 กำหนดเอง ; role = สีที่ใช้อยู่จริง (RGB565)
void uiThemeGet(int group, ThemeInfo& o);
void uiThemeSetMode(int group, int mode, int preset);            // เรียกจาก loop() เท่านั้น
void uiThemeSetRole(int group, int role, uint16_t rgb565);       // เรียกจาก loop() เท่านั้น (เปลี่ยนเป็นโหมดกำหนดเองอัตโนมัติ)
void uiThemeSave();                                              // บันทึกลง flash (เฉพาะเมื่อมีการแก้)
void uiGoto(int page);                                           // เด้งไปหน้าที่ต้องการ (ให้แอปดูสีจริงบนเกจ)
int  uiPageCount();

// ---- ปรับเทียบทัช 5 จุด (touchcal.cpp เรียกมาวาด) ----
void uiCalDrawTarget(int idx, int n, int tx, int ty);   // หน้าจอเป้าจุดที่ idx (0..n-1)
void uiCalDrawCaptured(int tx, int ty);                 // เป้าเปลี่ยนเป็นสีเขียว = จับค่าได้แล้ว
void uiCalDrawResult(int kind, float errPx);            // kind 0 สำเร็จ / 1 ไม่แม่น ทำใหม่ / 2 หมดเวลา
void uiCalRestore();                                    // วาดหน้าตั้งค่ากลับ
