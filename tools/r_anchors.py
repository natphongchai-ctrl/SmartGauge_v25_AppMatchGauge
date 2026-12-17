#!/usr/bin/env python3
"""คำนวณจุดอ้างอิง (anchor) ของค่าตัวเลขสดในหน้า R1/R2 ให้หมึกตัวเลขทับตำแหน่งในภาพต้นแบบพอดี
(อ่าน ink bbox ที่วัดจากภาพ 1280x960 แล้วหาจุดวาง pen ของฟอนต์ที่สร้างด้วย gen_r_font.py)  -> พิมพ์ค่าเป็น C++ ให้ก๊อปไปใส่ gauge_pages5.inc"""
import sys
sys.path.insert(0, "tools")
import gen_r_font as G

CHARS = G.CHARS
FONTS = {n: (hd, sh, st) for n, hd, sh, st in G.FONTS}
cache = {}
def font(n):
    if n not in cache:
        hd, sh, st = FONTS[n]
        cache[n] = G.build("fonts/Oxanium-Bold.ttf", hd, sh, st)[0]
    return cache[n]

def ink(n, s):
    """คืน (pen_w4, ink_left, ink_right) ของข้อความ s เมื่อ pen เริ่มที่ 0 (หน่วย px ; ตำแหน่ง glyph = round(pen))"""
    g = font(n); pen4 = 0; l = None; r = None
    for ch in s:
        o, w, h, xo, yo, adv = g[CHARS.index(ch)]
        if w:
            x = ((pen4 + 2) >> 2) + xo
            l = x if l is None else min(l, x); r = x + w if r is None else max(r, x + w)
        pen4 += adv
    return pen4, l, r

# (ชื่อ, ฟอนต์, ข้อความตัวอย่างในภาพ, align 0/1/2, ink ซ้าย/ขวา (1280 px) ที่วัดจากภาพ [inclusive], baseline (1280 px) = แถวล่างสุดของตัวเลข+1)
ELEMS = [
    ("R1_SPD", "RI29", "86",    1, 501, 654, 424), ("R1_RPM", "RI14", "6,850", 1, 466, 683, 596),
    ("R1_TPS", "RI10", "35",    1, 106, 174, 216), ("R1_ECT", "RI10", "88",    1, 931, 998, 216),
    ("R1_AFR", "RI10", "14.2",  1, 80, 199, 768),  ("R1_MAP", "RI10", "101",   1, 912, 1008, 768),
    ("R1_INJ", "RI12", "2.45",  2, 1116, 1261, 216), ("R1_IGN", "RI12", "18.5", 2, 1118, 1261, 520), ("R1_BAT", "RI12", "14.2", 2, 1118, 1261, 824),
    ("R2_CLK", "RU9",  "10:38", 0, 36, 172, 76),  ("R2_VBAT", "RU11", "14.2", 2, 573, 692, 80), ("R2_TEMP", "RU11", "88", 2, 964, 1029, 80),
    ("R2_RPM", "RU37", "10,200", 1, 493, 1152, 600), ("R2_AFR", "RU10", "13.6", 2, 268, 380, 840), ("R2_TPS", "RU10", "68", 2, 264, 327, 916),
    ("R2_SPD", "RU23", "124",   2, 478, 696, 896), ("R2_INJ", "RU10", "2.0", 2, 1090, 1169, 840), ("R2_IGT", "RU10", "10.8", 2, 1091, 1203, 916),
]
if __name__ == "__main__":
    for name, fn, s, al, il, ir, base in ELEMS:
        w4, l0, r0 = ink(fn, s)
        tl, tr = il / 4.0, (ir + 1) / 4.0                 # ink ซ้าย/ขวา เป็นพิกเซลจอ
        if al == 0: ax = tl - l0
        elif al == 2: ax = tr - r0 + w4 / 4.0               # pen สิ้นสุดที่ ax
        else: ax = (tl + tr) / 2 - (l0 + r0) / 2 + w4 / 8.0
        print("%-8s %-5s al=%d  ax=%.2ff  base=%d   // '%s' ink %.2f..%.2f (ภาพ %.2f..%.2f)" % (name, fn, al, ax, base // 4, s, l0, r0, tl, tr))
