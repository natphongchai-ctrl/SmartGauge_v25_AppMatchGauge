#!/usr/bin/env python3
"""สร้าง include/z_font.h : ฟอนต์สำหรับหน้า R5-R12 (ธงหมากรุก) — ตัวเลขตั้งหลายขนาด (ชื่อ ZI* เดิมเป็นตัวเอียง ตอนนี้ตั้งแล้ว คงชื่อไว้) + ฟอนต์ป้ายตัวพิมพ์ใหญ่
ต้นฉบับ Oxanium Bold (SIL OFL) ; 4bpp alpha ; adv = 1/4 พิกเซล
ตัวเลข  : อักขระ "0123456789.,-:+% " ดัชนี 0..16 (zfIdx)
ป้าย    : อักขระ "ABC..Z0..9 .,-:+%^/kmhas" (^ = เครื่องหมายองศา) (zlIdx)
ใช้:  python3 tools/gen_z_font.py fonts/Oxanium-Bold.ttf include/z_font.h
"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SS = 4
DIG = "0123456789.,-:+% "
LAB = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,-:+%^/kmhas"
D_ONLY = "0123456789 "          # ตัวเลขยักษ์ : เฉพาะ 0-9
D_NUM = "0123456789., "         # ตัวเลขใหญ่ : มีจุลภาค
# (ชื่อ, ความสูงตัวเลข px บนจอ 320x240, shear, stroke@4x, ชุดอักขระ, ตารางอักขระ)
FONTS = [
    ("ZI91", 91.0, 0.0, 3, D_ONLY, DIG),
    ("ZU58", 58.0, 0.0, 3, D_NUM, DIG),
    ("ZI44", 44.0, 0.0, 2, D_NUM, DIG),
    ("ZI30", 30.0, 0.0, 2, D_NUM, DIG),
    ("ZI23", 23.0, 0.0, 2, D_NUM + "-+%:", DIG),
    ("ZI20", 20.0, 0.0, 1, D_NUM + "-+%:", DIG),
    ("ZI17", 17.0, 0.0, 1, D_NUM + "-+%:", DIG),
    ("ZI14", 14.0, 0.0, 1, D_NUM + "-+%:", DIG),
    ("ZI12", 12.0, 0.0, 1, D_NUM + "-+%:", DIG),
    ("ZL6", 6.0, 0.0, 0, LAB, LAB),
    ("ZL7", 7.5, 0.0, 0, LAB, LAB),
    ("ZL9", 9.0, 0.0, 0, LAB, LAB),
]


def build(src, hd, shear, stroke, only, table):
    f0 = ImageFont.truetype(src, 400, layout_engine=ImageFont.Layout.BASIC)
    h400 = -f0.getbbox("8", anchor="ls")[1]
    size = 400.0 * hd * SS / h400
    big = int(round(size))
    f = ImageFont.truetype(src, big, layout_engine=ImageFont.Layout.BASIC)
    adv_dig = max(f.getlength(c) for c in "0123456789")
    glyphs, bmp = [], bytearray()
    asc = 0
    for c in table:
        ch = "\u00b0" if c == "^" else c
        a_big = adv_dig if c.isdigit() else (f.getlength(ch) if c != " " else adv_dig * 0.4)
        if c in ".,": a_big = max(a_big, f.getlength(ch))
        adv_q = int(round(a_big / SS * 4))
        if c not in only:
            glyphs.append((len(bmp), 0, 0, 0, 0, adv_q)); continue
        W, H = big * 3, big * 3
        im = Image.new("L", (W, H), 0)
        ox, oy = big, int(big * 2)
        if c != " ":
            ImageDraw.Draw(im).text((ox, oy), ch, font=f, fill=255, anchor="ls", stroke_width=stroke, stroke_fill=255)
        if shear:
            im = im.transform(im.size, Image.AFFINE, (1, shear, -shear * oy, 0, 1, 0), Image.BILINEAR)
        if c.isdigit():
            dx = int(round((adv_dig - f.getlength(c)) / 2))
            im = im.transform(im.size, Image.AFFINE, (1, 0, -dx, 0, 1, 0))
        a = np.asarray(im)
        ys, xs = np.where(a > 8)
        if len(ys) == 0:
            glyphs.append((len(bmp), 0, 0, 0, 0, adv_q)); continue
        x0 = (xs.min() // SS) * SS; y0 = (ys.min() // SS) * SS
        x1 = -(-(xs.max() + 1) // SS) * SS; y1 = -(-(ys.max() + 1) // SS) * SS
        crop = a[y0:y1, x0:x1].astype(np.float32)
        h, w = crop.shape[0] // SS, crop.shape[1] // SS
        small = crop.reshape(h, SS, w, SS).mean(axis=(1, 3)) / 255.0
        q = np.clip(np.round(small * 15), 0, 15).astype(np.uint8)
        off = len(bmp)
        for yy in range(h):
            row = list(q[yy])
            if len(row) & 1: row.append(0)
            for i in range(0, len(row), 2):
                bmp.append((row[i] << 4) | row[i + 1])
        xo = (x0 - ox) // SS
        yo = (y0 - oy) // SS
        glyphs.append((off, w, h, xo, yo, adv_q))
        if c.isdigit() or table == LAB: asc = max(asc, -yo)
    return glyphs, bytes(bmp), asc


def main():
    src, out = sys.argv[1], sys.argv[2]
    tot = 0
    with open(out, "w") as f:
        f.write("#pragma once\n#include <Arduino.h>\n#include \"num_font.h\"   // NfGlyph / NumFont\n\n")
        f.write("// ฟอนต์หน้า R5-R12 (4bpp alpha) สร้างด้วย tools/gen_z_font.py (อย่าแก้ด้วยมือ)\n")
        f.write("// ตัวเลข \"%s\" = ดัชนี 0..%d (zfIdx) ; ป้าย \"%s\" (zlIdx, ^ = องศา)\n\n" % (DIG, len(DIG) - 1, LAB))
        f.write("static inline int zfIdx(char c) {\n  if (c >= '0' && c <= '9') return c - '0';\n  switch (c) { case '.': return 10; case ',': return 11; case '-': return 12; case ':': return 13; case '+': return 14; case '%': return 15; case ' ': return 16; }\n  return -1;\n}\n")
        f.write("static inline int zlIdx(char c) {\n  static const char T[] PROGMEM = \"%s\";\n  for (int i = 0; T[i]; i++) if (pgm_read_byte(&T[i]) == c) return i;\n  return -1;\n}\n\n" % LAB)
        for name, hd, shear, stroke, only, table in FONTS:
            g, bmp, asc = build(src, hd, shear, stroke, only, table)
            f.write("static const uint8_t %s_BMP[] PROGMEM = {\n" % name)
            for i in range(0, len(bmp), 24):
                f.write("  " + ",".join("0x%02X" % b for b in bmp[i:i + 24]) + ",\n")
            f.write("};\nstatic const NfGlyph %s_G[] PROGMEM = {\n" % name)
            for (off, w, h, xo, yo, adv) in g:
                f.write("  {%d,%d,%d,%d,%d,%d},\n" % (off, w, h, xo, yo, adv))
            f.write("};\nstatic const NumFont ZF_%s = {%s_BMP, %s_G, %d};\n\n" % (name, name, name, asc))
            tot += len(bmp) + len(g) * 8
            print(name, "digit h %.1f" % hd, "asc", asc, "bmp bytes", len(bmp))
    print("flash total ~%d KB" % (tot // 1024), "->", out)


if __name__ == "__main__":
    main()
