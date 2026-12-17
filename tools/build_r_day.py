#!/usr/bin/env python3
"""สร้างพื้นหลังโหมดกลางวันของหน้า R1 / R2 -> include/bg_r1d.h , include/bg_r2d.h (320x240 RGB565)
(R3 โหมดกลางวันสร้างด้วย  python3 tools/build_r3_bg.py day  -> include/bg_r3d.h)
ใช้ชุดภาพ/เลย์เอาต์เดียวกับ tools/build_r_bg.py แต่ธงเป็นโทนสว่าง แผ่นรอง/การ์ดสีเทาอ่อน ตัวหนังสือเข้ม ; เฟิร์มแวร์เลือกภาพตามสวิตช์ DAY MODE
ใช้:  python3 tools/build_r_day.py   (ที่โฟลเดอร์โปรเจกต์)
"""
import sys, subprocess, numpy as np
sys.path.insert(0, "tools")
import build_r_bg as B
from PIL import Image, ImageDraw, ImageFilter
W, H = B.W, B.H
def day_flag(f): return 255.0 - 0.22 * (255.0 - f)
LIGHT = np.array([238, 241, 247], np.float32)
def grey_invert(c):
    s = c.max(-1, keepdims=True) - c.min(-1, keepdims=True)
    w = np.clip(1 - s / 70.0, 0, 1)
    return w * (255.0 - c) + (1 - w) * c
def r1_day():
    dial_src = B.build_r1()
    yy, xx = np.mgrid[0:dial_src.shape[0], 0:dial_src.shape[1]]
    rin = np.hypot(xx + 0.5 - 568.0, yy + 0.5 - 496.0)
    mi = np.clip(244 - rin + 0.5, 0, 1)[..., None]                       # วงใน r<244 : กลับสีเป็นพื้นสว่าง ตัวอักษรเข้ม
    inv = np.clip(grey_invert(dial_src), 0, 255)
    inv = np.where(dial_src.max(2, keepdims=True) < 60, np.array([226, 231, 239], np.float32), inv)
    dial_src = dial_src * (1 - mi) + inv * mi
    cv = day_flag(B.load_flag(1.0))
    xs = (np.arange(W) + 0.5) / 4.0
    al = 0.55 * np.clip((54 - xs) / 54, 0, 1) + 0.55 * np.clip((xs - 266) / 54, 0, 1)
    cv = cv * (1 - al)[None, :, None] + LIGHT * al[None, :, None]
    R = 362
    crop = dial_src[496 - R:496 + R, 568 - R:568 + R]
    n = int(round(2 * R * B.K1))
    big = np.asarray(Image.fromarray(np.clip(np.round(crop), 0, 255).astype(np.uint8)).resize((n, n), Image.LANCZOS)).astype(np.float32)
    yy2, xx2 = np.mgrid[0:n, 0:n]
    rr = np.hypot(xx2 + 0.5 - n / 2, yy2 + 0.5 - n / 2)
    a = np.clip(360 * B.K1 + 0.5 - rr, 0, 1)[..., None]
    ox, oy = int(B.R1_NEWC[0] - n / 2), int(B.R1_NEWC[1] - n / 2)
    sub = cv[oy:oy + n, ox:ox + n]; sub[:] = sub * (1 - a) + big * a
    base = [104, 408, 712]
    for x4, names in ((19, ["TPS %", "AFR", "ECT °C"]), (1115, ["INJ ms", "IGN °", "BAT V"])):
        for b4, nm in zip(base, names): B.text_label(cv, nm, x4, b4, col=(0, 85, 165))
    B.text_label(cv, "PEAK", None, 828, col=(70, 70, 78), cap=24.0)
    for x_a, x_b in ((8, 175), (1104, 1271)):
        for y in (279, 583, 887): cv[y:y + 2, x_a:x_b + 1] = np.array([150, 160, 175], np.float32)
    return cv
def r2_day():
    static = B.build_r2()
    flag = day_flag(B.load_flag(1.0))
    pm = Image.new("L", (W, H), 0); d = ImageDraw.Draw(pm)
    for x0, x1 in ((22, 417), (438, 841), (862, 1257)): d.rounded_rectangle((x0, 758, x1, 937), radius=40, fill=190)
    d.rectangle((0, 0, W, 106), fill=170); d.rounded_rectangle((20, 504, 468, 680), radius=32, fill=190)
    pm = np.asarray(pm.filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32)[..., None] / 255
    base = flag * (1 - pm) + np.array([226, 232, 242], np.float32) * pm
    m = np.clip(static.max(2, keepdims=True) / 255.0, 0, 1)
    col = np.where(m > 0.02, static / np.maximum(m, 1e-3), 0)
    col = np.clip(grey_invert(col), 0, 255)
    out = col * m + base * (1 - m)
    B.OFF_STRIP = B.OFF_BODY = 1.0
    B.draw_segments(out, set(), alpha=0.22)
    B.text_label(out, "PEAK RPM", 40, 560, col=(70, 78, 92), cap=26.0)
    return out
if __name__ == "__main__":
    for nm, fn, title in (("bg_r1d", r1_day, "พื้นหลังหน้า R1 โหมดกลางวัน")):
        cv = fn()
        B.write_header("include/%s.h" % nm, nm, B.quantize_dither(B.downscale(cv)), title)
        print("ok", nm)
    subprocess.check_call([sys.executable, "tools/build_r3_bg.py", "day"])
