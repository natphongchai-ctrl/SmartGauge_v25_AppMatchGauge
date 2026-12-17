#!/usr/bin/env python3
# สร้าง include/sk_font.h : ฟอนต์ Oxanium Bold 4bpp ของหน้า HOME / GRID / DATA / DTC / SYS / ตั้งค่า
# ใช้: python3 tools/gen_sk_font.py fonts/Oxanium-Bold.ttf include/sk_font.h
import sys
from PIL import Image, ImageDraw, ImageFont
ttf, out = sys.argv[1], sys.argv[2]
ASCII = ''.join(chr(c) for c in range(32, 127))
NUM = ' +,-.0123456789:'
SETS = [('S', 9, ASCII), ('M', 13, ASCII), ('L', 17, ASCII), ('N', 23, ASCII), ('H', 64, NUM)]   # ชื่อ, ขนาด em (px), อักขระ
code = ['#pragma once', '#include <Arduino.h>', '// สร้างด้วย tools/gen_sk_font.py (อย่าแก้ด้วยมือ)',
        'struct SkGlyph { uint16_t off; uint8_t w, h; int8_t xo, yo; uint8_t adv; };',
        'struct SkFont { const uint8_t* bmp; const SkGlyph* g; const char* chars; uint8_t cap; };']
for name, size, chars in SETS:
    f = ImageFont.truetype(ttf, size)
    bmp, gl = [], []
    for ch in chars:
        x0, y0, x1, y1 = f.getbbox(ch, anchor='ls')
        w, h = x1 - x0, y1 - y0
        adv = round(f.getlength(ch))
        if w <= 0 or h <= 0 or ch == ' ':
            gl.append((len(bmp), 0, 0, 0, 0, adv)); continue
        im = Image.new('L', (w, h)); ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor='ls')
        gl.append((len(bmp), w, h, x0, y0, adv))
        px = im.load()
        for j in range(h):
            for i in range(0, w, 2):
                a = (px[i, j] + 8) // 17
                b = (px[i + 1, j] + 8) // 17 if i + 1 < w else 0
                bmp.append((a << 4) | b)
    assert len(bmp) < 65536
    cap = -f.getbbox('0', anchor='ls')[1]
    esc = chars.replace('\\', '\\\\').replace('"', '\\"').replace('?', '\\?')
    code.append('static const uint8_t SK%s_B[] PROGMEM = {%s};' % (name, ','.join('%d' % v for v in bmp)))
    code.append('static const SkGlyph SK%s_G[] PROGMEM = {%s};' % (name, ','.join('{%d,%d,%d,%d,%d,%d}' % g for g in gl)))
    code.append('static const SkFont SKF_%s = {SK%s_B, SK%s_G, "%s", %d};' % (name, name, name, esc, cap))
    print(name, len(bmp), 'bytes')
open(out, 'w').write('\n'.join(code) + '\n')
