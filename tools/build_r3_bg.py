#!/usr/bin/env python3
"""สร้างพื้นหลังหน้า R3 (เกจ A/F ครึ่งวงกลม) -> include/bg_r3.h (320x240 RGB565)
พิกัดทั้งหมดวัดจากภาพต้นแบบ 1152x864 (ตัวแปร K = แปลงเป็นผืนผ้าใบ 1280x960 = 4 เท่าของจอ แล้วย่อ + dither เหมือน R1/R2)
เหลือเฉพาะส่วนคงที่ (ครึ่งวง 4 โซน + ป้ายสเกล + ป้ายโซน + การ์ด + ป้าย/หน่วย + ไอคอน) ; เข็ม/ตัวเลขสดวาดโดย src/gauge_pages5.inc
ใช้:  python3 tools/build_r3_bg.py   (ที่โฟลเดอร์โปรเจกต์ ; ต้องมี numpy scipy pillow ; ต้องมี assets/R3.png ไว้ตัดไอคอน)
"""
import math, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
sys.path.insert(0, "tools")
import build_r_bg as B

W, H = 1280, 960
K = 1280 / 1152.0                                   # พิกัดภาพต้นแบบ -> ผืนผ้าใบ
LAT = "fonts/Prompt-SemiBold-latin.ttf"
THA = "fonts/Prompt-SemiBold-thai.ttf"
CX, CY = 575.9, 628.1                               # จุดกลางวง (พิกัดภาพต้นแบบ)
R_IN, R_OUT, RING0, RING1 = 350.0, 435.5, 443.5, 449.5
Y_CUT = 635.5                                       # ปลายวงตัดแนวนอนที่ y นี้
GAP = 10.0                                          # ร่องดำระหว่างโซน (px ภาพต้นแบบ)
# โซน : (องศาเริ่ม(ซ้าย), องศาจบ(ขวา), สีแถบ, สีวงบาง, ข้อความ)
ZONES = [(190, 132.6, (255, 21, 36), (228, 31, 40), "หนา"),
         (132.6, 99.5, (255, 174, 5), (235, 177, 52), "กำลังดี"),
         (99.5, 50.8, (28, 215, 84), (50, 206, 96), "สมบูรณ์ / เหมาะสม"),
         (50.8, -10, (42, 141, 232), (94, 145, 208), "บาง")]
BG = np.array([1, 2, 7], np.float32)
BAR = np.array([9, 12, 19], np.float32)
BAR0 = BAR.copy()                                   # สีแถบบนของภาพต้นแบบ (ใช้แยกไอคอน)
CARD = np.array([11, 13, 20], np.float32)
EDGE = np.array([55, 58, 67], np.float32)
LBL_W = (252, 252, 254)
GRAY = (143, 147, 160)
SRC = "assets/R3.png"
LABEL_SIZE = 34.0        # ตัวเลขสเกล 10.0 - 20.0
EN_CARD_SIZE = 40.0      # ป้ายอังกฤษบนการ์ด (TPS / RPM / INJECTOR) ชิดซ้ายเหนือตัวเลข
TOP_SIZE = 56.0          # หน่วย V / °C แถบบน
TOP_BASE = 66            # baseline ตัวเลข/หน่วยแถบบน (ต้องตรงกับ r3Enter ใน gauge_pages5.inc)
TOP_CY = 46              # กึ่งกลางแนวตั้งของไอคอน
ICON_SCALE = 1.35        # ขยายไอคอนแบต/อุณหภูมิ
BAT_ICON_X, TMP_ICON_X = 572, 872
BAT_V_X, TMP_C_X = 802, 1054
LABELS = [("10.0", (51, 623, 110, 645)), ("12.0", (115, 382, 172, 403)), ("12.5", (202, 263, 259, 284)), ("12.5", (329, 181, 385, 202)),
          ("13.0", (466, 139, 523, 160)), ("14.7", (669, 147, 726, 168)), ("16.0", (864, 242, 922, 263)), ("18.0", (979, 382, 1036, 403)),
          ("20.0", (1041, 623, 1103, 645))]


def font(path, size):
    return ImageFont.truetype(path, int(round(size * K)), layout_engine=ImageFont.Layout.RAQM)


def over(cv, mask, col):
    a = (mask.astype(np.float32) / 255.0)[..., None] if mask.dtype == np.uint8 else mask[..., None]
    cv[:] = cv * (1 - a) + np.array(col, np.float32) * a


def text_mask(txt, f, x, base, anchor="ls"):
    m = Image.new("L", (W, H), 0)
    ImageDraw.Draw(m).text((x * K, base * K), txt, font=f, fill=255, anchor=anchor)
    return np.asarray(m)


def mixed(cv, parts, x, base, col, anchor="l"):
    """ข้อความผสมไทย+อังกฤษ : parts = [(ข้อความ, ไฟล์ฟอนต์, ขนาด)] ; anchor l/m/r ตามความกว้างรวม"""
    fs = [font(p, s) for _, p, s in parts]
    tw = sum(f.getlength(t) for (t, _, _), f in zip(parts, fs)) / K
    x0 = x if anchor == "l" else (x - tw / 2 if anchor == "m" else x - tw)
    for (t, _, _), f in zip(parts, fs):
        over(cv, text_mask(t, f, x0, base), col)
        x0 += f.getlength(t) / K
    return tw


def fit_size(path, txt, width):
    return 100.0 * width / (ImageFont.truetype(path, 100, layout_engine=ImageFont.Layout.RAQM).getlength(txt) / 1.0)


def polar():
    yy, xx = np.mgrid[0:H, 0:W]
    dx, dy = xx + 0.5 - CX * K, (CY * K) - (yy + 0.5)
    r = np.hypot(dx, dy) / K
    th = np.degrees(np.arctan2(dy, dx))
    th = np.where(th < -90, th + 360, th)
    return xx, yy, dx / K, dy / K, r, th


def draw_arc(cv):
    xx, yy, dx, dy, r, th = polar()
    cut = np.clip(Y_CUT * K - (yy + 0.5), 0, 1)           # ตัดปลายล่าง (AA)
    for a0, a1, cb, cr, _ in ZONES:
        sel = np.ones((H, W), np.float32)
        for edge in (a0, a1):                               # ร่องดำ : ระยะตั้งฉากจากเส้นรัศมีของขอบโซนต้องไม่น้อยกว่า GAP/2
            if edge in (190, -10): continue
            t = math.radians(edge)
            dist = -math.sin(t) * dx + math.cos(t) * dy
            sel *= np.clip((np.abs(dist) - GAP / 2) * K + 0.5, 0, 1)
        inz = ((th <= a0) & (th >= a1)).astype(np.float32)
        band = np.clip((r - R_IN) * K + 0.5, 0, 1) * np.clip((R_OUT - r) * K + 0.5, 0, 1)
        ring = np.clip((r - RING0) * K + 0.5, 0, 1) * np.clip((RING1 - r) * K + 0.5, 0, 1)
        over(cv, band * inz * sel * cut, cb)
        over(cv, ring * inz * sel * cut, cr)


def zone_text(cv):
    xx, yy, dx, dy, r, th = polar()
    rm = (R_IN + R_OUT) / 2
    for a0, a1, cb, _, txt in ZONES:
        a0c, a1c = min(a0, 180), max(a1, 0)
        mid = (a0c + a1c) / 2
        f_size = fit_size(LAT, "สบูรณ์ / เหมาะสม", 1) if False else None
    # ขนาดอักษรเดียวกันทุกโซน : ให้ "สมบูรณ์ / เหมาะสม" ยาว ~250 px บนวง
    size = 31.5
    ft = ImageFont.truetype(THA, int(round(size * K * 2)), layout_engine=ImageFont.Layout.RAQM)
    for a0, a1, cb, _, txt in ZONES:
        a0c, a1c = min(a0, 180), max(a1, 0)
        mid = (a0c + a1c) / 2
        runs = []
        for ch in txt:
            pass
        # วาดข้อความแนวนอน (ผสม "/" ที่ฟอนต์ไทยไม่มี -> ใช้ฟอนต์ละติน)
        fl = ImageFont.truetype(LAT, int(round(size * K * 2)), layout_engine=ImageFont.Layout.RAQM)
        segs, cur, curf = [], "", None
        for ch in txt:
            f = fl if ord(ch) < 0x0E00 else ft
            if f is not curf and cur: segs.append((cur, curf)); cur = ""
            curf = f; cur += ch
        if cur: segs.append((cur, curf))
        tw = int(sum(f.getlength(t) for t, f in segs)) + 8
        th_px = int(size * K * 2 * 2)
        im = Image.new("L", (tw, th_px), 0)
        d = ImageDraw.Draw(im); x = 4; base = int(th_px * 0.62)
        for t, f in segs:
            d.text((x, base), t, font=f, fill=255, anchor="ls"); x += f.getlength(t)
        arr = np.asarray(im).astype(np.float32) / 255.0
        s = 2.0 * K                                     # ผืนผ้าใบ -> ภาพข้อความ (2 เท่า)
        u = tw / 2 + (math.radians(mid) - np.radians(th)) * rm * s       # ไล่ตามเข็มนาฬิกา
        v = base - (r - rm - 3.0 * 0) * s + (-size * 0.30) * s            # บนตัวอักษรชี้ออกนอกวง
        cov = ndi.map_coordinates(arr, [v, u], order=1, mode="constant", cval=0.0)
        band = np.clip((r - R_IN) * K + 0.5, 0, 1) * np.clip((R_OUT - r) * K + 0.5, 0, 1)
        cov = cov * band * ((th <= a0c + 1) & (th >= a1c - 1))
        over(cv, cov.astype(np.float32), np.array(cb, np.float32) * 0.55)


def icons(cv):
    if not __import__("os").path.exists(SRC):
        return
    src = np.asarray(Image.open(SRC).convert("RGB")).astype(np.float32)
    fg = np.array([60, 70, 86] if DAY else [130, 136, 149], np.float32)
    for (x0, y0, x1, y1), dest_x in (((706, 22, 766, 72), BAT_ICON_X), ((934, 20, 996, 72), TMP_ICON_X)):
        sub = src[y0:y1, x0:x1]
        a = np.clip((sub.mean(2) - BAR0.mean()) / (138.3333 - BAR0.mean()), 0, 1)
        sw, sh = (x1 - x0) * ICON_SCALE, (y1 - y0) * ICON_SCALE
        im = Image.fromarray((a * 255).astype(np.uint8)).resize((int(round(sw * K)), int(round(sh * K))), Image.LANCZOS)
        m = np.zeros((H, W), np.uint8)
        ox, oy = int(round(dest_x * K)), int(round((TOP_CY - sh / 2) * K))
        arr = np.asarray(im); m[oy:oy + arr.shape[0], ox:ox + arr.shape[1]] = arr
        over(cv, m, fg)


DAY = False
def day_flag(flag):
    """ธงหมากรุกโทนสว่าง (โหมดกลางวัน) : ดึงสีเข้ม -> เทาอ่อน/ชมพูจาง"""
    return 255.0 - 0.22 * (255.0 - flag)


def build(day=False):
    global DAY, BAR, CARD, EDGE, LBL_W, GRAY, BG
    DAY = day
    if day:
        BAR, CARD, EDGE = np.array([214, 222, 234], np.float32), np.array([228, 234, 243], np.float32), np.array([120, 135, 155], np.float32)
        LBL_W, GRAY, BG = (15, 20, 30), (70, 80, 96), np.array([240, 243, 249], np.float32)
    from PIL import ImageFilter
    flag = B.load_flag(B.FLAG_DIM_R2)                                    # พื้นหลังธงหมากรุกเดียวกับ R1/R2
    if day: flag = day_flag(flag)
    pm = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(pm)
    d.rectangle((0, 0, W, 92 * K), fill=200)                             # แถบบน
    d.pieslice(((CX - 462) * K, (CY - 462) * K, (CX + 462) * K, (CY + 462) * K), 180, 360, fill=190)   # แผ่นมืดหลังครึ่งวง
    d.rectangle((0, CY * K, W, 700 * K), fill=0)
    fpl = font(LAT, LABEL_SIZE)
    for t, (lx0, ly0, lx1, ly1) in LABELS:                                # แผ่นหลังป้ายสเกล (ขนาดตามตัวอักษร)
        hw = fpl.getlength(t) / K / 2 + 7
        d.rounded_rectangle(((lx0 + lx1) / 2 * K - hw * K, (ly1 - LABEL_SIZE * 0.73 - 6) * K, ((lx0 + lx1) / 2 + hw) * K, (ly1 + 6) * K), radius=8 * K, fill=215 if day else 170)
    d.rounded_rectangle((420 * K, 590 * K, 730 * K, 652 * K), radius=20 * K, fill=0)
    pm = np.asarray(pm.filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32)[..., None] / 255
    cv = flag * (1 - pm * (0.82 if day else 1.0)) + BG * pm * (0.82 if day else 1.0)
    draw_arc(cv)
    zone_text(cv)
    lab = font(LAT, LABEL_SIZE)
    for t, (x0, y0, x1, y1) in LABELS:
        over(cv, text_mask(t, lab, (x0 + x1) / 2, y1, "ms"), LBL_W)
    s_th = 39.0                                                             # "อัตราส่วน A/F"
    mixed(cv, [("อัตราส่วน", THA, s_th), (" A/F", LAT, s_th * 0.95)], 575.0, 640, GRAY, "m")
    # การ์ดล่าง 3 ใบ
    cm = Image.new("L", (W, H), 0)
    em = Image.new("L", (W, H), 0)
    for x0, x1 in ((28, 380), (400, 751), (770, 1122)):
        ImageDraw.Draw(em).rounded_rectangle((x0 * K, 698 * K, x1 * K, 834 * K), radius=26 * K, fill=255)
        ImageDraw.Draw(cm).rounded_rectangle(((x0 + 2) * K, 700 * K, (x1 - 2) * K, 832 * K), radius=24 * K, fill=255)
    over(cv, np.asarray(em), EDGE)
    over(cv, (np.asarray(cm).astype(np.float32) / 255.0) * 0.86, CARD)
    cap = font(LAT, EN_CARD_SIZE)
    for lx, en in ((51, "TPS"), (423, "RPM"), (794, "INJECTOR")):
        over(cv, text_mask(en, cap, lx, 741, "ls"), (60, 70, 86) if day else (170, 173, 182))
    over(cv, text_mask("ms", font(LAT, 26), 942, 809, "ls"), (70, 80, 96) if day else (166, 168, 178))
    # แถบบน : หน่วย V / °C + ไอคอน
    fv = font(LAT, TOP_SIZE)
    over(cv, text_mask("V", fv, BAT_V_X, TOP_BASE), (60, 70, 86) if day else (146, 153, 167))
    over(cv, text_mask("°C", fv, TMP_C_X, TOP_BASE), (60, 70, 86) if day else (145, 151, 164))
    icons(cv)
    return cv


if __name__ == "__main__":
    day = len(sys.argv) > 1 and sys.argv[1] == "day"
    cv = build(day)
    out = sys.argv[2] if len(sys.argv) > 2 else ("include/bg_r3d.h" if day else "include/bg_r3.h")
    B.write_header(out, "bg_r3d" if day else "bg_r3", B.quantize_dither(B.downscale(cv)), "พื้นหลังหน้า R3 โหมดกลางวัน" if day else "พื้นหลังหน้า R3 (เกจ A/F ครึ่งวง)")
    print("ok R3", "day" if day else "night")
