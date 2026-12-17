#!/usr/bin/env python3
"""สร้างภาพพื้นหลังหน้า R5-R12 (ธงหมากรุก) โหมดกลางวัน : src/bg_flagd.h  (320x240 RGB565)
ใช้:  python3 tools/img2bg_day.py assets/flag_bg.png src/bg_flagd.h
ใช้รูปธงชุดเดียวกับ tools/img2bg.py (โหมดกลางคืน) แต่ปรับเป็นโทนสว่างด้วยสูตรเดียวกับหน้า R1-R3 กลางวัน (tools/build_r_day.py : day_flag)
เฟิร์มแวร์เลือกภาพตามสวิตช์ DAY MODE (zShow ใน src/gauge_pages6.inc)
"""
import sys
import numpy as np
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
W, H = 320, 240
f = np.asarray(Image.open(src).convert("RGB").resize((W, H), Image.LANCZOS)).astype(np.float32)
d = 255.0 - 0.22 * (255.0 - f)                       # ธงโทนสว่าง (เหมือน day_flag ของ R1-R3)
rgb = np.clip(np.round(d), 0, 255).astype(np.uint8)
v = ((rgb[..., 0].astype(np.uint16) & 0xF8) << 8) | ((rgb[..., 1].astype(np.uint16) & 0xFC) << 3) | (rgb[..., 2].astype(np.uint16) >> 3)
vals = v.reshape(-1)
with open(out, "w") as fo:
    fo.write("#pragma once\n#include <pgmspace.h>\n\n")
    fo.write("// พื้นหลังหน้า R5-R12 (ธงหมากรุก) โหมดกลางวัน %dx%d RGB565 สร้างด้วย tools/img2bg_day.py\n" % (W, H))
    fo.write("const uint16_t bg_flagd[%d] PROGMEM = {\n" % (W * H))
    for i in range(0, len(vals), 16):
        fo.write("  " + ", ".join("0x%04X" % int(x) for x in vals[i:i + 16]) + ",\n")
    fo.write("};\n")
Image.fromarray(rgb).save("/tmp/bg_s_day_preview.png")
print("ok", out)
