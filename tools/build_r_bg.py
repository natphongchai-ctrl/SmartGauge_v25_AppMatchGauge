#!/usr/bin/env python3
"""สร้างพื้นหลังหน้า R1 / R2 จากภาพต้นแบบ assets/R1.png, assets/R2.png (1280x960) -> include/bg_r1.h, bg_r2.h (320x240 RGB565)
ลบส่วนที่ \"ขยับตามค่าจริง\" ออกจากภาพ เหลือเฉพาะส่วนคงที่ (หน้าปัด ขีด ตัวเลขสเกล ป้ายชื่อ หน่วย กรอบ ไอคอน) :
  R1 : เข็มแดง , ค่าตัวเลขทุกช่อง , วงโค้ง 4 มุม (วาดรางมืดไว้ ส่วนสว่างวาดทับจากเฟิร์มแวร์)
  R2 : ค่าตัวเลขทุกช่อง , ช่อง RPM ทั้ง 12 ช่อง (วาดแบบ \"ดับ\" ไว้ ช่องที่ติดวาดทับจากเฟิร์มแวร์)
ใช้:  python3 tools/build_r_bg.py        (รันที่โฟลเดอร์โปรเจกต์ ; ต้องมี numpy scipy pillow)
ผลลัพธ์พรีวิว: assets/R1_bg_preview.png, assets/R2_bg_preview.png (ภาพที่ลบส่วนสดออกแล้ว ขนาดเต็ม)
"""
import numpy as np
from PIL import Image
from scipy import ndimage as ndi

H, W = 960, 1280
yy, xx = np.mgrid[0:H, 0:W]
XC, YC = xx + 0.5, yy + 0.5


def load(p):
    return np.asarray(Image.open(p).convert("RGB")).astype(np.float32)


def fill_box(im, x0, y0, x1, y1, col):
    im[y0:y1 + 1, x0:x1 + 1] = col


def quantize(img8):
    """RGB 8 บิต -> RGB565 (สเกลถูกต้อง 255->31/63 ; ภาพนี้เป็นสีเรียบ จึงไม่ต้อง dither -> เทาไม่เพี้ยนเขียว/ม่วง)"""
    a = img8.astype(np.float32)
    r = np.clip(np.round(a[..., 0] * 31 / 255), 0, 31).astype(np.uint16)
    g = np.clip(np.round(a[..., 1] * 63 / 255), 0, 63).astype(np.uint16)
    b = np.clip(np.round(a[..., 2] * 31 / 255), 0, 31).astype(np.uint16)
    return (r << 11) | (g << 5) | b


def write_header(path, name, v565, title):
    v = v565.flatten()
    with open(path, "w") as f:
        f.write("#pragma once\n#include <pgmspace.h>\n\n// %s 320x240 RGB565 สร้างด้วย tools/build_r_bg.py (อย่าแก้ด้วยมือ)\n" % title)
        f.write("const uint16_t %s[76800] PROGMEM = {\n" % name)
        for i in range(0, len(v), 16):
            f.write("  " + ", ".join("0x%04X" % x for x in v[i:i + 16]) + ",\n")
        f.write("};\n")


def downscale(im):
    pil = Image.fromarray(np.clip(np.round(im), 0, 255).astype(np.uint8))
    return np.asarray(pil.resize((320, 240), Image.LANCZOS))


# ============================================================ R1
def build_r1():
    im = load("assets/R1.png")
    CX, CY = 568.0, 496.0
    r = np.hypot(XC - CX, YC - CY)
    ang = np.degrees(np.arctan2(XC - CX, -(YC - CY)))
    FACE = np.array([244, 244, 244], np.float32)
    INNER = np.array([27, 27, 29], np.float32)
    BG = np.array([11, 11, 12], np.float32)
    rr_dial, ang_dial = r, ang
    RPM_REDLINE_VALUE = 8500.0                                      # ต้องตรงกับ RPM_REDLINE ใน include/config.h

    # ---- 1) ลบเข็ม ----
    red = (im[..., 0] - np.maximum(im[..., 1], im[..., 2]) > 60)
    needle = ndi.binary_dilation(red & (ang > 5) & (ang < 35) & (r < 356) & (r > 150), iterations=2)
    c = np.clip(r - 244 + 0.5, 0, 1)[..., None]                      # วงในรัศมี 244 (ขอบ anti-alias)
    base = INNER + c * (FACE - INNER)
    clean = im.copy()
    clean[needle] = base[needle]
    # ขีดสเกลที่เข็มบัง (แถบ r>=296) : คัดลอกจากขีดข้างเคียงโดยหมุน +9 องศา (ขีดทุกอันเหมือนกัน)
    band = needle & (r >= 296)
    ys, xs = np.where(band)
    a_src = np.radians(ang[ys, xs] - 9.0)
    sx = CX + r[ys, xs] * np.sin(a_src) - 0.5
    sy = CY - r[ys, xs] * np.cos(a_src) - 0.5
    for ch in range(3):
        clean[ys, xs, ch] = ndi.map_coordinates(im[..., ch], [sy, sx], order=1)
    # เลข 7 ที่เข็มบังขอบซ้ายเล็กน้อย : วาดฟอนต์ Oxanium เอียงทับ (ตำแหน่ง/ขนาดได้จากการ fit กับส่วนที่มองเห็น)
    from PIL import ImageDraw, ImageFont
    F = ImageFont.truetype("fonts/Oxanium-Bold.ttf", 400, layout_engine=ImageFont.Layout.BASIC)
    h400 = -F.getbbox("7", anchor="ls")[1]
    size = int(round(400 * 27 / h400))
    f = ImageFont.truetype("fonts/Oxanium-Bold.ttf", size, layout_engine=ImageFont.Layout.BASIC)
    t = Image.new("L", (size * 2, size * 2), 0)
    ImageDraw.Draw(t).text((size // 2, int(size * 1.5)), "7", font=f, fill=255, anchor="ls")
    t = t.resize((int(t.width * 1.1), t.height), Image.BILINEAR)
    t = t.transform(t.size, Image.AFFINE, (1, 0.25, -0.25 * size * 1.5, 0, 1, 0), Image.BILINEAR)
    ta = np.asarray(t).astype(np.float32) / 255
    yy2, xx2 = np.where(ta > 0.5)
    ta = ta[yy2.min():yy2.max() + 1, xx2.min():xx2.max() + 1]
    x7, y7 = 665, 218
    INK = np.array([17, 17, 17], np.float32)
    sub = needle & (r < 297)
    for j in range(ta.shape[0]):
        for i in range(ta.shape[1]):
            if sub[y7 + j, x7 + i] and ta[j, i] > 0:
                a = ta[j, i]
                clean[y7 + j, x7 + i] = clean[y7 + j, x7 + i] * (1 - a) + INK * a

    # ---- 2) ลบตัวเลขสด ----
    fill_box(clean, 496, 324, 662, 430, INNER)                       # ความเร็ว 86
    fill_box(clean, 452, 539, 700, 614, INNER)                       # RPM 6,850 (เส้นคั่นความเร็ว/RPM สูง y=533-538 คงไว้ ; ตัวเลขเดิมทับเส้นอยู่เล็กน้อยแต่เส้นเป็นสีขาวเหมือนกัน)
    fill_box(clean, 98, 168, 182, 222, BG)                           # TPS 35
    fill_box(clean, 922, 168, 1006, 222, np.array([0, 0, 0], np.float32))   # ECT 88 (ในครึ่งวงดำ)
    fill_box(clean, 72, 720, 208, 774, BG)                           # AFR 14.2
    fill_box(clean, 904, 720, 1016, 774, BG)                         # MAP 101
    for y in (167, 471, 775):                                        # INJ / IGN / BAT
        fill_box(clean, 1106, y - 8, 1270, y + 56, BG)

    # ---- 3) วงโค้ง 4 มุม : ลบของเดิมแล้ววาด \"ราง\" มืดทั้งวง ----
    quads = {"TL": (200.0, 280.0, False), "TR": (896.0, 280.0, True), "BL": (200.0, 712.0, False), "BR": (896.0, 712.0, False)}
    DARK = np.array([63, 63, 66], np.float32)
    for q, (cx, cy, black_disc) in quads.items():
        sx = -1 if q[1] == "L" else 1
        sy = -1 if q[0] == "T" else 1
        rr = np.hypot(XC - cx, YC - cy)
        dx, dy = XC - cx, YC - cy
        quad = np.clip(sx * dx + 0.5, 0, 1) * np.clip(sy * dy + 0.5, 0, 1)
        band_ = (rr > 150) & (rr < 198) & (sx * dx > -4) & (sy * dy > -4)
        base_col = np.broadcast_to(BG, (H, W, 3)).copy()
        if black_disc:                                               # ECT : พื้นในวงเป็นสีดำสนิทตามภาพต้นแบบ
            cd = np.clip(160.0 - rr + 0.5, 0, 1) * quad
            base_col = BG + cd[..., None] * (np.array([0, 0, 0], np.float32) - BG)
        ring = np.clip(rr - 160 + 0.5, 0, 1) * np.clip(192 - rr + 0.5, 0, 1) * quad
        newc = base_col + ring[..., None] * (DARK - base_col)
        clean[band_] = newc[band_]

    # ---- 4) เรดไลน์ 8,500 : ต่อโซนแดงริมหน้าปัดให้เริ่มที่ 8,500 รอบ (ภาพต้นแบบเริ่มที่ 10,000) ----
    #  0 รอบ = -135 องศา , 12000 = +135 องศา (0 = ขึ้นบน ตามเข็มนาฬิกา)  ; แถบแดงอยู่รัศมี 344-360 (ไม่ทับขีดสเกลซึ่งจบที่ 344)
    RED_FROM = RPM_REDLINE_VALUE
    a0 = -135.0 + 270.0 * RED_FROM / 12000.0
    red_col = im[int(CY - 352 * np.cos(np.radians(110))), int(CX + 352 * np.sin(np.radians(110)))].copy()
    rad = np.clip(rr_dial - 344.0 + 0.5, 0, 1) * np.clip(360.0 - rr_dial + 0.5, 0, 1)
    arcl = np.clip((ang_dial - a0) * np.radians(1) * rr_dial + 0.5, 0, 1) * np.clip((90.0 - ang_dial) * np.radians(1) * rr_dial + 0.5, 0, 1)
    cov = (rad * arcl)[..., None]
    clean = clean * (1 - cov) + red_col * cov
    return clean


# ============================================================ R2
R2_ARC = dict(cx=395.5, cy=486.0, rb0=212.5, rb1=277.0, rs0=284.0, rs1=302.5)         # วงโค้ง (พิกัด 1280x960)
R2_ANG0, R2_ANGSTEP, R2_ANGLEN = -89.8, 18.4, 15.7                                     # มุมเริ่ม / ระยะห่าง / ความยาวของแต่ละช่องโค้ง (องศา)
R2_BX0, R2_BSTEP, R2_BW, R2_LEAN = 404.3, 119.0, 110.0, 0.28                           # ช่องตรง : x ซ้ายล่างช่องแรก, ระยะห่าง, ความกว้าง, ความเอียง
R2_YS0, R2_YS1, R2_YB0, R2_YB1 = 184.0, 200.0, 208.0, 272.0                            # แถบบน (strip) / ตัวช่อง (body) : y เริ่ม-จบ
SEG_COL = {  # (strip, body) สีตอนติด
    "blue": ((47, 140, 255), (15, 79, 176)), "green": ((47, 191, 90), (23, 137, 59)),
    "amber": ((255, 194, 26), (185, 129, 10)), "orange": ((255, 138, 26), (180, 72, 10)),
    "red": ((255, 64, 64), (190, 32, 36))}
SEG_NAME = ["blue"] * 7 + ["green", "amber", "red", "red", "red"]          # ช่อง 9-11 แดง ; ช่อง 8 คร่อมเรดไลน์ 8,500 (ครึ่งขวาแดง ดูด้านล่าง)
R2_SPLIT_SEG, R2_REDLINE_RPM = 8, 8500.0                                            # ต้องตรงกับ R2_SPLIT / RPM_REDLINE ใน gauge_pages5.inc / config.h
OFF_STRIP, OFF_BODY = 0.16, 0.14                                                       # ความสว่างตอนดับ (เทียบสีตอนติด) วัดจากช่องสุดท้ายในภาพ


def seg_polys(k):
    """รูปหลายเหลี่ยม (1280x960) ของช่อง k : (strip, body) ; ช่องโค้ง = รายการจุดบนส่วนโค้ง"""
    if k < 5:
        a = R2_ARC
        s, e = R2_ANG0 + R2_ANGSTEP * k, R2_ANG0 + R2_ANGSTEP * k + R2_ANGLEN
        def band(r0, r1):
            th = np.radians(np.linspace(s, e, 24))
            outer = [(a["cx"] + r1 * np.sin(t), a["cy"] - r1 * np.cos(t)) for t in th]
            inner = [(a["cx"] + r0 * np.sin(t), a["cy"] - r0 * np.cos(t)) for t in th[::-1]]
            return outer + inner
        return band(a["rs0"], a["rs1"]), band(a["rb0"], a["rb1"])
    x = R2_BX0 + R2_BSTEP * (k - 5)
    def para(y0, y1):
        l0 = x + R2_LEAN * (R2_YB1 - y0); l1 = x + R2_LEAN * (R2_YB1 - y1)
        return [(l0, y0), (l0 + R2_BW, y0), (l1 + R2_BW, y1), (l1, y1)]
    return para(R2_YS0, R2_YS1), para(R2_YB0, R2_YB1)


def raster(poly, ss=4):
    """ความครอบคลุม 0..1 (supersample) ของรูปหลายเหลี่ยม บนภาพ 1280x960 -> คืนเฉพาะกรอบ (x0,y0,cov)"""
    pts = np.array(poly)
    x0, y0 = int(np.floor(pts[:, 0].min())) - 1, int(np.floor(pts[:, 1].min())) - 1
    x1, y1 = int(np.ceil(pts[:, 0].max())) + 1, int(np.ceil(pts[:, 1].max())) + 1
    w, h = x1 - x0, y1 - y0
    from PIL import ImageDraw
    m = Image.new("L", (w * ss, h * ss), 0)
    ImageDraw.Draw(m).polygon([((px - x0) * ss, (py - y0) * ss) for px, py in poly], fill=255)
    cov = np.asarray(m.resize((w, h), Image.BOX)).astype(np.float32) / 255
    return x0, y0, cov


def draw_segments(canvas, lit_set, ss=4, alpha=1.0):
    """วาดช่อง RPM ทั้ง 12 ช่องลงภาพ (lit_set = ช่องที่ติด ; ที่เหลือวาดแบบดับ)"""
    for k in range(12):
        strip_poly, body_poly = seg_polys(k)
        sc, bc = SEG_COL[SEG_NAME[k]]
        on = k in lit_set
        cols = (np.array(sc, np.float32) * (1 if on else OFF_STRIP), np.array(bc, np.float32) * (1 if on else OFF_BODY))
        rsc, rbc = SEG_COL["red"]
        rcols = (np.array(rsc, np.float32) * (1 if on else OFF_STRIP), np.array(rbc, np.float32) * (1 if on else OFF_BODY))
        for poly, col, rcol in zip((strip_poly, body_poly), cols, rcols):
            x0, y0, cov = raster(poly, ss)
            sub = canvas[y0:y0 + cov.shape[0], x0:x0 + cov.shape[1]]
            colimg = np.broadcast_to(col, cov.shape + (3,))
            if k == R2_SPLIT_SEG:                                  # ครึ่งขวาของช่องนี้ (>= 8,500) เป็นสีแดง
                yc = y0 + np.arange(cov.shape[0]) + 0.5
                xc = x0 + np.arange(cov.shape[1]) + 0.5
                lft = R2_BX0 + R2_BSTEP * (k - 5) + R2_LEAN * (R2_YB1 - yc)[:, None]
                hr = np.clip(xc[None, :] - lft - R2_BW * 0.5 + 0.5, 0, 1)[..., None]
                colimg = col + hr * (rcol - col)
            sub[:] = sub * (1 - cov[..., None] * alpha) + colimg * (cov[..., None] * alpha)


def build_r2():
    im = load("assets/R2.png")
    clean = im.copy()
    BLK = np.zeros(3, np.float32)
    # ---- ลบแถบ RPM เดิม (วงโค้ง + แถบตรง) แล้ววาดช่องแบบ "ดับ" ทั้ง 12 ช่อง ----
    a = R2_ARC
    rr = np.hypot(XC - a["cx"], YC - a["cy"])
    arc_area = (rr > 205) & (rr < 310) & (XC < 398) & (YC < 492) & (YC > 170)
    clean[arc_area] = 0
    slash = (im.min(2) > 150) & (XC > 1226)
    bar_area = (XC > 396) & (XC < 1258) & (YC > 176) & (YC < 280) & ~slash
    clean[bar_area] = 0
    # ---- ลบค่าตัวเลขสด (ป้ายหน่วย/สัญลักษณ์ % ° V C ms km/h คงไว้ในภาพ) ----
    fill_box(clean, 30, 30, 178, 82, BLK)                            # นาฬิกา
    fill_box(clean, 568, 30, 702, 86, BLK)                           # 14.2 (คง V)
    fill_box(clean, 958, 30, 1040, 86, BLK)                          # 88 (คง °C)
    fill_box(clean, 480, 440, 1160, 640, BLK)                        # 10,200
    fill_box(clean, 262, 794, 386, 844, BLK)                         # AFR 13.6
    fill_box(clean, 262, 870, 331, 920, BLK)                         # TPS 68 (คง %)
    fill_box(clean, 470, 796, 700, 902, BLK)                         # 124 (คง km/h)
    fill_box(clean, 1086, 794, 1176, 844, BLK)                       # INJ 2.0 (คง ms)
    fill_box(clean, 1086, 870, 1207, 920, BLK)                       # IGT 10.8 (คง °)
    return clean


def check_r2_geometry():
    """เทียบการวาดช่อง \"ติด\" (ช่อง 0-10) กับภาพต้นแบบ : ค่าความต่างเฉลี่ยต่ำ = เรขาคณิต/สีถูกต้อง"""
    im = load("assets/R2.png")
    canvas = np.zeros_like(im)
    draw_segments(canvas, set(range(11)))
    reg = np.zeros((H, W), bool); reg[176:280, 396:1226] = True
    a = R2_ARC; rr = np.hypot(XC - a["cx"], YC - a["cy"])
    reg |= (rr > 205) & (rr < 310) & (XC < 398) & (YC < 492) & (YC > 170)
    err = np.abs(canvas - im).mean(2)
    print("R2 geometry check: mean abs err %.2f , >40 on %.2f%% of region" % (err[reg].mean(), 100 * (err[reg] > 40).mean()))
    Image.fromarray(np.clip(np.round(canvas), 0, 255).astype(np.uint8)).save("/tmp/r2_on_model.png")


FLAG_DIM_R1, FLAG_DIM_R2 = 1.0, 1.0                  # ความสว่างของรูปธง (รูปเดิมมืดอยู่แล้ว ; ถ้าจอจริงสว่าง/มืดไป แก้ตรงนี้)
K1 = 112.0 / 90.0                                     # ขยายวงกลม R1 (รัศมี 90 -> 112 px บนจอ) ; จุดกลางใหม่ (160,120)
R1_NEWC = (640.0, 480.0)


def load_flag(dim):
    im = Image.open("assets/flag_bg.png").convert("RGB").resize((W, H), Image.LANCZOS)
    return np.asarray(im).astype(np.float32) * dim


def text_label(canvas, txt, x4, base4, col=(255, 224, 0), cap=34.0):
    """ป้ายเหลือง (Oxanium Bold ตัวตั้ง) วาดที่ความละเอียด 1280x960 ; x4 = ซ้าย , base4 = baseline"""
    from PIL import ImageDraw, ImageFont
    f0 = ImageFont.truetype("fonts/Oxanium-Bold.ttf", 100, layout_engine=ImageFont.Layout.BASIC)
    size = int(round(100 * cap / 69.0))
    f = ImageFont.truetype("fonts/Oxanium-Bold.ttf", size, layout_engine=ImageFont.Layout.BASIC)
    m = Image.new("L", (W, H), 0)
    if x4 is None:                                         # None = กึ่งกลางหน้าจอ (x=640)
        x4 = 640 - f.getlength(txt) / 2
    ImageDraw.Draw(m).text((x4, base4), txt, font=f, fill=255, anchor="ls")
    a = np.asarray(m).astype(np.float32)[..., None] / 255
    canvas[:] = canvas * (1 - a) + np.array(col, np.float32) * a


def build_r1_flag():
    dial_src = build_r1()                               # หน้าปัดที่ลบเข็มแล้ว (ใช้เฉพาะวงกลม r<360)
    cv = load_flag(FLAG_DIM_R1)
    # ฉากหลังจางลงด้านซ้าย/ขวา ให้ตัวหนังสือในคอลัมน์อ่านง่าย
    xs = (np.arange(W) + 0.5) / 4.0
    al = 0.40 * np.clip((54 - xs) / 54, 0, 1) + 0.40 * np.clip((xs - 266) / 54, 0, 1)
    cv *= (1 - al)[None, :, None]
    # หน้าปัด : ตัดวงกลมแล้วขยาย K1
    R = 362
    crop = dial_src[496 - R:496 + R, 568 - R:568 + R]
    n = int(round(2 * R * K1))
    big = np.asarray(Image.fromarray(np.clip(np.round(crop), 0, 255).astype(np.uint8)).resize((n, n), Image.LANCZOS)).astype(np.float32)
    yy2, xx2 = np.mgrid[0:n, 0:n]
    rr = np.hypot(xx2 + 0.5 - n / 2, yy2 + 0.5 - n / 2)
    a = np.clip(360 * K1 + 0.5 - rr, 0, 1)[..., None]
    ox, oy = int(R1_NEWC[0] - n / 2), int(R1_NEWC[1] - n / 2)
    sub = cv[oy:oy + n, ox:ox + n]
    sub[:] = sub * (1 - a) + big * a
    # คอลัมน์ 3 ช่อง ซ้าย (TPS AFR ECT) / ขวา (INJ IGN BAT) : ป้ายเหลือง + เส้นคั่นใต้ช่อง
    base = [104, 408, 712]
    for x4, names in ((19, ["TPS %", "AFR", "ECT °C"]), (1115, ["INJ ms", "IGN °", "BAT V"])):
        for b4, nm in zip(base, names):
            text_label(cv, nm, x4, b4)
    text_label(cv, "PEAK", None, 828, col=(70, 70, 78), cap=24.0)   # ป้ายรอบพีค บนหน้าปัดขาว ระหว่างเลข 0 กับ 12
    for x_a, x_b in ((8, 175), (1104, 1271)):
        for y in (279, 583, 887):
            cv[y:y + 2, x_a:x_b + 1] = np.array([70, 70, 76], np.float32)
    return cv


def build_r2_flag():
    from PIL import ImageDraw, ImageFilter
    static = build_r2()                                 # องค์ประกอบคงที่ บนพื้นดำ (ยังไม่มีช่อง RPM)
    flag = load_flag(FLAG_DIM_R2)
    pm = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(pm)
    for x0, x1 in ((22, 417), (438, 841), (862, 1257)):          # แผ่นมืดหลังการ์ดล่าง
        d.rounded_rectangle((x0, 758, x1, 937), radius=40, fill=150)
    d.rectangle((0, 0, W, 106), fill=110)                         # แถบบน
    d.rounded_rectangle((20, 504, 468, 680), radius=32, fill=150)  # แผ่นมืดหลังช่อง PEAK RPM
    pm = np.asarray(pm.filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32)[..., None] / 255
    base = flag * (1 - pm)
    m = np.clip(static.max(2, keepdims=True) / 255.0, 0, 1)
    out = static + base * (1 - m)
    draw_segments(out, set(), alpha=0.9)                          # ช่อง RPM แบบดับ (กึ่งโปร่งบนธง)
    # (ลบลูกศรเรดไลน์ออกตามที่ขอ — เส้นแบ่งเหลือง/แดงยังอยู่ที่ช่อง 8)
    text_label(out, "PEAK RPM", 40, 560, col=(181, 181, 181), cap=26.0)   # ป้าย (ค่ารอบพีคสดวาดโดยเฟิร์มแวร์)
    return out


BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16.0 - 0.5


def quantize_dither(img8):
    a = img8.astype(np.float32)
    t = np.tile(BAYER, (60, 80))
    r = np.clip(np.floor(a[..., 0] * 31 / 255 + 0.5 + t), 0, 31).astype(np.uint16)
    g = np.clip(np.floor(a[..., 1] * 63 / 255 + 0.5 + t), 0, 63).astype(np.uint16)
    b = np.clip(np.floor(a[..., 2] * 31 / 255 + 0.5 + t), 0, 31).astype(np.uint16)
    return (r << 11) | (g << 5) | b


if __name__ == "__main__":
    c1 = build_r1_flag()
    Image.fromarray(np.clip(np.round(c1), 0, 255).astype(np.uint8)).save("assets/R1_bg_preview.png")
    write_header("include/bg_r1.h", "bg_r1", quantize_dither(downscale(c1)), "พื้นหลังหน้า R1 (เกจกลม + ธงหมากรุก)")
    print("ok R1")
    # R2 ถูกลบแล้ว : ไม่สร้าง include/bg_r2.h อีก (ฟังก์ชัน build_r2_flag ยังอยู่ให้ build_r3/r4 ใช้ธงชุดเดียวกัน)
    # c2 = build_r2_flag()
    # Image.fromarray(np.clip(np.round(c2), 0, 255).astype(np.uint8)).save("assets/R2_bg_preview.png")
    # write_header("include/bg_r2.h", "bg_r2", quantize_dither(downscale(c2)), "พื้นหลังหน้า R2 (แถบ RPM + ธงหมากรุก)")
    # print("ok R2")
