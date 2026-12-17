#!/usr/bin/env python3
"""สร้าง include/d_font.h : ฟอนต์ตัวเลขหน้า R4 (DRAG) จาก Oxanium Bold ตัวตั้ง (SIL OFL) สไตล์เดียวกับ R2
อักขระ: 0-9 . , - : % และเว้นวรรค  (ดัชนีดูใน afIdx())   adv เก็บเป็น 1/4 พิกเซล เหมือน r_font.h
ใช้:  python3 tools/gen_d_font.py fonts/Oxanium-Bold.ttf include/d_font.h
"""
import sys
sys.path.insert(0, "tools")
import gen_r_font as G

G.CHARS = "0123456789.,-:% "
# (ชื่อ, ความสูงตัวเลขบนจอ px, shear, stroke ที่ความละเอียด 4x) วัดจากภาพต้นแบบ 1152x864 (x 0.2778)
FONTS = [
    ("D43", 41.93, 0.0, 3),   # เวลา (ตัวใหญ่สุด)
    ("D33", 32.0, 0.0, 3),    # ความเร็ว
    ("D13", 11.88, 0.0, 2),   # ค่าในการ์ดล่าง / ระยะ
    ("D9", 10.89, 0.0, 2),    # ค่าดีที่สุด / จำนวนดาว GPS
]


def main():
    src, out = sys.argv[1], sys.argv[2]
    with open(out, "w") as f:
        f.write("#pragma once\n#include <Arduino.h>\n#include \"num_font.h\"   // NfGlyph / NumFont\n\n")
        f.write("// ฟอนต์ตัวเลขหน้า R4 (4bpp alpha) สร้างด้วย tools/gen_d_font.py (อย่าแก้ด้วยมือ)\n")
        f.write("// อักขระ \"%s\" = ดัชนี 0..%d ; adv = 1/4 พิกเซล ; yo = ระยะจาก baseline (ลบ = เหนือ baseline)\n" % (G.CHARS, len(G.CHARS) - 1))
        if False: f.write("static inline int afIdx(char c) {\n  if (c >= '0' && c <= '9') return c - '0';\n  if (c == '.') return 10;\n  if (c == ',') return 11;\n  if (c == '-') return 12;\n  if (c == ':') return 13;\n  if (c == '%') return 14;\n  if (c == ' ') return 15;\n  return -1;\n}\n\n")
        for name, hd, shear, stroke in FONTS:
            g, bmp, asc = G.build(src, hd, shear, stroke)
            f.write("static const uint8_t %s_BMP[] PROGMEM = {\n" % name)
            for i in range(0, len(bmp), 24):
                f.write("  " + ",".join("0x%02X" % b for b in bmp[i:i + 24]) + ",\n")
            f.write("};\nstatic const NfGlyph %s_G[] PROGMEM = {\n" % name)
            for (off, w, h, xo, yo, adv) in g:
                f.write("  {%d,%d,%d,%d,%d,%d},\n" % (off, w, h, xo, yo, adv))
            f.write("};\nstatic const NumFont DF_%s = {%s_BMP, %s_G, %d};\n\n" % (name, name, name, asc))
            print(name, "digit h %.2f" % hd, "asc", asc, "bytes", len(bmp), "adv0(1/4px)", g[0][5])
    print("ok", out)


if __name__ == "__main__":
    main()
