#!/usr/bin/env python3
"""สร้างพื้นหลังหน้า R4 (DRAG จับเวลาแข่ง) -> include/bg_r4.h (กลางคืน) , include/bg_r4d.h (กลางวัน)
ลายธงหมากรุกเดียวกับ R1/R2/R3 + แผ่นรองโปร่งหลังแถบบน/ความเร็ว-เวลา/ระยะ/การ์ดล่าง 4 ช่อง
ป้ายที่เปลี่ยนตามสถานะ (แถบสถานะบนสุด , ป้าย+หน่วยของแถวระยะ) เก็บเป็นแผ่นภาพเล็ก ๆ (strip) ในไฟล์เดียวกัน ให้เฟิร์มแวร์วางทับตามสถานะ
เหลือเฉพาะส่วนคงที่ ; ตัวเลขสด/แถบระยะ/จุดสถานะ GPS วาดโดย src/gauge_pages5.inc (ตำแหน่งต้องตรงกับค่าคงที่ R4_* ที่นั่น)
ใช้:  python3 tools/build_r4_bg.py          (ที่โฟลเดอร์โปรเจกต์ ; ต้องมี numpy pillow)
"""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, "tools")
import build_r_bg as B

W, H, S = 1280, 960, 4                     # ผืนผ้าใบ = 4 เท่าของจอ 320x240 (พิกัดในไฟล์นี้เป็นหน่วยจอ)
LAT, THA = "fonts/Prompt-SemiBold-latin.ttf", "fonts/Prompt-SemiBold-thai.ttf"
# พิกัดแผ่นภาพ (x, y, w, h) หน่วยจอ ; ต้องตรงกับ R4_ST / R4_LB / R4_UN ใน gauge_pages5.inc
ST = (58, 3, 178, 18)
LB = (12, 134, 72, 16)
UN = (142, 134, 48, 16)
STATUS = ["รอสัญญาณ GPS…", "แตะ = ARM พร้อมออกตัว", "พร้อม · ออกตัวได้เลย", "กำลังวิ่ง", "จบรอบ · แตะ = รอบใหม่"]
LABEL = ["ระยะ", "ท้ายระยะ"]
UNIT = ["m", "km/h"]
CELLS = [(6, "0-60", "km/h"), (84, "0-100", "km/h"), (162, "201 m", "1/8 mile"), (240, "402 m", "1/4 mile")]

NIGHT = dict(panel=(8, 10, 16), edge=(74, 78, 88), lab=(255, 224, 0), dim=(170, 173, 182), txt=(245, 247, 252), track=(44, 47, 53), pa=0.78,
             stc=[(255, 174, 5), (245, 247, 252), (44, 245, 138), (255, 70, 70), (44, 245, 138)])
DAY = dict(panel=(228, 234, 243), edge=(120, 135, 155), lab=(10, 79, 179), dim=(70, 80, 96), txt=(15, 20, 30), track=(185, 193, 204), pa=0.78,
           stc=[(176, 110, 0), (15, 20, 30), (8, 128, 60), (200, 20, 30), (8, 128, 60)])
_flag = {}


def font(path, size):
    return ImageFont.truetype(path, int(round(size * S)), layout_engine=ImageFont.Layout.RAQM)


def tmask(txt, f, x, base, anchor="ls"):
    m = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m).text((x * S, base * S), txt, font=f, fill=255, anchor=anchor)
    return np.asarray(m).astype(np.float32) / 255.0


def over(cv, m, col):
    cv[:] = cv * (1 - m[..., None]) + np.array(col, np.float32) * m[..., None]


def mixed(txt, size, x, base, anchor="l"):
    """ข้อความผสมไทย/อังกฤษ : แยกท่อนตามอักขระ แล้วเลือกฟอนต์ ; คืน (รายการท่อน, ความกว้างรวม) """
    parts, cur, th = [], "", None
    for ch in txt:
        t = "฀" <= ch <= "๿"
        if th is None or t == th: cur += ch
        else: parts.append((cur, th)); cur = ch
        th = t
    parts.append((cur, th))
    fs = [font(THA if t else LAT, size) for _, t in parts]
    tw = sum(f.getlength(p) for (p, _), f in zip(parts, fs)) / S
    x0 = x if anchor == "l" else (x - tw / 2 if anchor == "m" else x - tw)
    out = []
    for (p, _), f in zip(parts, fs):
        out.append((p, f, x0)); x0 += f.getlength(p) / S
    return out


def put(cv, txt, size, x, base, col, anchor="l"):
    for p, f, x0 in mixed(txt, size, x, base, anchor):
        over(cv, tmask(p, f, x0, base), col)


def render(day, st=None, lb=None, un=None):
    C = DAY if day else NIGHT
    if day not in _flag:
        fl = B.load_flag(B.FLAG_DIM_R2)
        _flag[day] = 255.0 - 0.22 * (255.0 - fl) if day else fl
    pm = Image.new("L", (W, H), 0); d = ImageDraw.Draw(pm)
    em = Image.new("L", (W, H), 0); e = ImageDraw.Draw(em)
    d.rectangle((0, 0, W, 24 * S), fill=int(255 * (0.78 if not day else 0.84)))                      # แถบบน
    boxes = [(6, 28, 314, 122, 14), (6, 126, 314, 162, 10)] + [(x, 166, x + 74, 236, 12) for x, _, _ in CELLS]
    for x0, y0, x1, y1, r in boxes:
        e.rounded_rectangle((x0 * S, y0 * S, x1 * S, y1 * S), radius=r * S, fill=255)
        d.rounded_rectangle(((x0 + 1) * S, (y0 + 1) * S, (x1 - 1) * S, (y1 - 1) * S), radius=(r - 1) * S, fill=int(255 * C["pa"]))
    pa = np.asarray(pm.filter(ImageFilter.GaussianBlur(0.8))).astype(np.float32) / 255.0
    ea = np.asarray(em).astype(np.float32) / 255.0
    cv = _flag[day].copy()
    over(cv, pa, C["panel"])
    over(cv, np.clip(ea - pa * 0.0, 0, 1) * (1 - pa) * 0 + 0, C["edge"])                                # (ขอบวาดด้านล่างแยก)
    # ขอบ = กรอบนอก - กรอบใน
    inner = Image.new("L", (W, H), 0); di = ImageDraw.Draw(inner)
    for x0, y0, x1, y1, r in boxes:
        di.rounded_rectangle(((x0 + 1.1) * S, (y0 + 1.1) * S, (x1 - 1.1) * S, (y1 - 1.1) * S), radius=(r - 1.1) * S, fill=255)
    over(cv, np.clip(ea - np.asarray(inner).astype(np.float32) / 255.0, 0, 1), C["edge"])
    ln = Image.new("L", (W, H), 0); dl = ImageDraw.Draw(ln)
    dl.rectangle((0, 24 * S - 1, W, 24 * S + 1), fill=255)                                           # เส้นใต้แถบบน
    dl.rectangle((122 * S - 1, 36 * S, 122 * S + 1, 114 * S), fill=255)                              # เส้นแบ่ง ความเร็ว | เวลา
    over(cv, np.asarray(ln).astype(np.float32) / 255.0 * 0.8, C["edge"])
    # ป้ายแถบบน
    put(cv, "DRAG", 15, 8, 18, C["lab"])
    put(cv, "GPS", 10, 246, 18, C["dim"])
    # ความเร็ว | เวลา
    put(cv, "SPEED", 9.5, 14, 43, C["lab"]); put(cv, "km/h", 9.5, 52, 43, C["dim"])
    put(cv, "TIME", 9.5, 132, 43, C["lab"]); put(cv, "s", 9.5, 160, 43, C["dim"])
    put(cv, "MAX", 8.5, 14, 117, C["dim"]); put(cv, "km/h", 8.5, 67, 117, C["dim"])
    put(cv, "BEST", 8.5, 132, 117, C["dim"]); put(cv, "s", 8.5, 293, 117, C["dim"])
    # แถวระยะ : ราง + ขีด 201 / 402
    tr = Image.new("L", (W, H), 0)
    ImageDraw.Draw(tr).rounded_rectangle((198 * S, 138 * S, 306 * S, 148 * S), radius=5 * S, fill=255)
    over(cv, np.asarray(tr).astype(np.float32) / 255.0, C["track"])
    tk = Image.new("L", (W, H), 0)
    ImageDraw.Draw(tk).rectangle((251.4 * S, 135 * S, 252.6 * S, 151 * S), fill=255)
    over(cv, np.asarray(tk).astype(np.float32) / 255.0, C["dim"])
    put(cv, "0", 7, 198, 159, C["dim"]); put(cv, "201", 7, 252, 159, C["dim"], "m"); put(cv, "402 m", 7, 306, 159, C["dim"], "r")
    # การ์ด 4 ช่อง
    for x, lab, sub in CELLS:
        put(cv, lab, 11, x + 8, 181, C["lab"]); put(cv, sub, 8.5, x + 8, 229, C["dim"]); put(cv, "s", 10, x + 64, 209, C["dim"])
    # ป้ายตามสถานะ
    if st is not None: put(cv, STATUS[st], 12.5, ST[0] + ST[2] / 2, 17, C["stc"][st], "m")
    if lb is not None: put(cv, LABEL[lb], 12, LB[0], 146, C["lab"])
    if un is not None: put(cv, UNIT[un], 12, UN[0], 146, C["dim"])
    return cv


def q(cv):
    return B.quantize_dither(B.downscale(cv))


def crop(img, r):
    x, y, w, h = r
    return img[y:y + h, x:x + w]


def write(path, tag, base, strips):
    with open(path, "w") as f:
        f.write("#pragma once\n#include <pgmspace.h>\n\n// พื้นหลังหน้า R4 (DRAG) %s 320x240 RGB565 + แผ่นป้ายตามสถานะ สร้างด้วย tools/build_r4_bg.py (อย่าแก้ด้วยมือ)\n" % tag)
        f.write("const uint16_t bg_r4%s[76800] PROGMEM = {\n" % ("d" if tag == "day" else ""))
        v = base.flatten()
        for i in range(0, len(v), 16): f.write("  " + ", ".join("0x%04X" % x for x in v[i:i + 16]) + ",\n")
        f.write("};\n")
        for name, arr in strips:
            n, h, w = arr.shape
            f.write("const uint16_t %s[%d][%d] PROGMEM = {\n" % (name, n, w * h))
            for k in range(n):
                v = arr[k].flatten()
                f.write("  {" + ", ".join("0x%04X" % x for x in v) + "},\n")
            f.write("};\n")


if __name__ == "__main__":
    for day in (False, True):
        tag = "day" if day else "night"; sfx = "d" if day else ""
        base = q(render(day))
        sts = np.stack([crop(q(render(day, st=i)), ST) for i in range(len(STATUS))])
        lbs = np.stack([crop(q(render(day, lb=i)), LB) for i in range(len(LABEL))])
        uns = np.stack([crop(q(render(day, un=i)), UN) for i in range(len(UNIT))])
        write("include/bg_r4%s.h" % sfx, tag, base, [("r4%s_st" % sfx, sts), ("r4%s_lb" % sfx, lbs), ("r4%s_un" % sfx, uns)])
        Image.fromarray(np.clip(np.round(render(day, st=2, lb=0, un=0)), 0, 255).astype(np.uint8)).save("/tmp/r4_%s_preview.png" % tag)
        print("ok R4", tag)
