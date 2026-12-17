#pragma once
#include <Arduino.h>
#include "config.h"

// ============================================================
//  โลโก้หน้าบูตที่ผู้ใช้เปลี่ยนเองผ่านมือถือ
//   - มือถือย่อ/แปลงรูปเป็น RGB565 ขนาดเต็มจอ (SCREEN_W x SCREEN_H) แล้วอัปโหลดมาที่ /logo/upload
//   - เก็บเป็นไฟล์ดิบใน LittleFS ("/logo.bin", ไบต์ต่ำก่อน = uint16_t ของ ESP32 ใช้ pushImage + setSwapBytes(true) ได้ตรง ๆ)
//   - ถ้าไม่มีไฟล์/ขนาดไม่ตรง หน้าบูตใช้ภาพที่ฝังในเฟิร์มแวร์ตามเดิม
// ============================================================
constexpr size_t LOGO_BYTES = (size_t)SCREEN_W * SCREEN_H * 2;

bool   logoExists();                                  // มีรูปที่ผู้ใช้อัปโหลดไว้ (ขนาดถูกต้อง)
bool   logoOpen();                                    // เปิดอ่านจากต้นไฟล์ (false = ไม่มี/ขนาดผิด)
size_t logoRead(uint8_t* dst, size_t n);              // อ่านต่อจากที่ค้างไว้
void   logoClose();
bool   logoStream(class WebServer& http);             // ส่งไฟล์ให้เว็บ (true = ส่งแล้ว)
bool   logoDelete();                                  // กลับไปใช้โลโก้เดิม
size_t logoFreeBytes();                               // พื้นที่ว่างใน LittleFS

// รับไฟล์อัปโหลด (เรียกจาก handler ของ WebServer ตามลำดับ Begin -> Write... -> End)
bool logoUploadBegin();
bool logoUploadWrite(const uint8_t* p, size_t n);
bool logoUploadEnd(bool ok);                          // ok=false หรือขนาดไม่ครบ = ทิ้งไฟล์ชั่วคราว เก็บรูปเดิมไว้
