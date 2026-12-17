#!/usr/bin/env python3
"""สร้าง include/r_font.h : ฟอนต์ตัวเลขสำหรับหน้า R1 / R2 (ขนาด/ความเอียง/ความหนา วัดจากภาพ assets/R1.png, R2.png)
ต้นฉบับ Oxanium Bold (SIL OFL) ; R1 = ตัวตั้งเหมือน R2 (เดิมเอียง shear 0.25 ; ชื่อฟอนต์ RI* คงไว้ไม่ต้องแก้โค้ด) , R2 = ตัวตั้งหนาขึ้นเล็กน้อย
อักขระ: 0-9 . , - : และเว้นวรรค   (ดัชนีดูใน rfIdx() ในไฟล์ผลลัพธ์)
ความกว้างตัวอักษร (adv) เก็บเป็น 1/4 พิกเซล เพื่อให้ความกว้างข้อความตรงกับภาพต้นแบบ (วาง glyph ที่ round(pen))
ใช้:  python3 tools/gen_r_font.py fonts/Oxanium-Bold.ttf include/r_font.h
"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

CHARS = "0123456789.,-: "
SS = 4                                  # ภาพต้นแบบ 1280x960 = 4 เท่าของจอ 320x240
# (ชื่อ, ความสูงตัวเลขบนจอ px, shear, stroke ที่ความละเอียด 4x)
FONTS = [
    ("RI29", 29.0, 0.0, 2),            # R1 : ความเร็ว (วงกลมขยาย x1.244)
    ("RI20", 20.0, 0.0, 1),            # R1 : RPM (ขยายใหญ่กว่าสเกลวง)
    ("RI12", 49 / 4, 0.0, 1),          # R1 : คอลัมน์ซ้าย TPS/AFR/ECT และขวา INJ/IGN/BAT
    ("RU37", 149 / 4, 0.0, 2),          # R2 : RPM ใหญ่
    ("RU23", 93 / 4, 0.0, 2),           # R2 : ความเร็ว
    ("RU11", 44 / 4, 0.0, 1),           # R2 : แบต / อุณหภูมิ
    ("RU10", 41 / 4, 0.0, 1),           # R2 : ค่าในการ์ดล่าง
    ("RU15", 15.0, 0.0, 1),             # R2 : รอบพีค
    ("RU9",  39 / 4, 0.0, 1),           # R2 : นาฬิกา
]


def build(src, hd, shear, stroke):
    f0 = ImageFont.truetype(src, 400, layout_engine=ImageFont.Layout.BASIC)
    h400 = -f0.getbbox("8", anchor="ls")[1]
    size = 400.0 * hd * SS / h400
    f = ImageFont.truetype(src, int(round(size)), layout_engine=ImageFont.Layout.BASIC)
    big = int(round(size))
    adv_dig = max(f.getlength(c) for c in "0123456789")
    glyphs, bmp = [], bytearray()
    asc = 0
    for c in CHARS:
        a_big = adv_dig if c.isdigit() else (f.getlength(c) if c != " " else adv_dig * 0.4)
        adv_q = int(round(a_big / SS * 4))                       # 1/4 พิกเซล
        W, H = big * 3, big * 3
        im = Image.new("L", (W, H), 0)
        ox, oy = big, int(big * 2)
        if c != " ":
            ImageDraw.Draw(im).text((ox, oy), c, font=f, fill=255, anchor="ls", stroke_width=stroke, stroke_fill=255)
        if shear:
            im = im.transform(im.size, Image.AFFINE, (1, shear, -shear * oy, 0, 1, 0), Image.BILINEAR)
        if c.isdigit():                                          # จัดกึ่งกลางช่องกว้างเท่ากัน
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
        if c.isdigit(): asc = max(asc, -yo)
    return glyphs, bytes(bmp), asc


def main():
    src, out = sys.argv[1], sys.argv[2]
    with open(out, "w") as f:
        f.write("#pragma once\n#include <Arduino.h>\n#include \"num_font.h\"   // NfGlyph / NumFont\n\n")
        f.write("// ฟอนต์ตัวเลขหน้า R1/R2 (4bpp alpha) สร้างด้วย tools/gen_r_font.py (อย่าแก้ด้วยมือ)\n")
        f.write("// อักขระ \"%s\" = ดัชนี 0..%d ; adv = ความกว้างหน่วย 1/4 พิกเซล ; yo = ระยะจาก baseline (ลบ = เหนือ baseline)\n\n" % (CHARS, len(CHARS) - 1))
        f.write("static inline int rfIdx(char c) {\n  if (c >= '0' && c <= '9') return c - '0';\n  if (c == '.') return 10;\n  if (c == ',') return 11;\n  if (c == '-') return 12;\n  if (c == ':') return 13;\n  if (c == ' ') return 14;\n  return -1;\n}\n\n")
        for name, hd, shear, stroke in FONTS:
            g, bmp, asc = build(src, hd, shear, stroke)
            f.write("static const uint8_t %s_BMP[] PROGMEM = {\n" % name)
            for i in range(0, len(bmp), 24):
                f.write("  " + ",".join("0x%02X" % b for b in bmp[i:i + 24]) + ",\n")
            f.write("};\nstatic const NfGlyph %s_G[] PROGMEM = {\n" % name)
            for (off, w, h, xo, yo, adv) in g:
                f.write("  {%d,%d,%d,%d,%d,%d},\n" % (off, w, h, xo, yo, adv))
            f.write("};\nstatic const NumFont RF_%s = {%s_BMP, %s_G, %d};\n\n" % (name, name, name, asc))
            print(name, "digit h %.2f" % hd, "asc", asc, "bytes", len(bmp), "digit adv(1/4px)", g[0][5])
    print("ok", out)


if __name__ == "__main__":
    main()
