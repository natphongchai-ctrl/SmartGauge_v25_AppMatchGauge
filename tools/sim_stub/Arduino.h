#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>
using std::min; using std::max;
#define PROGMEM
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define memcpy_P memcpy
#define DEG_TO_RAD 0.017453292519943295
static uint32_t g_fakeMs = 1234567;                         // ตัวจำลองตั้งเวลาเองได้ (tools/sim_drag.cpp)
static inline uint32_t millis() { return g_fakeMs; }
