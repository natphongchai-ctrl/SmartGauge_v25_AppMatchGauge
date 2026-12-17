#!/usr/bin/env python3
"""แปลงแคปเจอร์ K-Line ของโปรแกรมแฟลช (HTerm: kline_hex_*.txt หรือ kline_timed_*.csv) เป็น
   1) stream.bin           : ไบต์ดิบทั้งหมดที่เห็นบนสาย
   2) image_full.bin       : ภาพ ECU ที่ถูกเขียน วางตามที่อยู่จริง (addr16*16) ช่องที่ไม่ได้เขียน = 0xFF
   3) image_trim.bin       : เหมือนข้อ 2 แต่ตัดตั้งแต่ที่อยู่แรกที่เขียน
   และพิมพ์สรุปลำดับคำสั่ง  ใช้:  python3 capture_to_bin.py kline_hex_xxx.txt [outdir]"""
import sys, os, csv
src = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else "."
os.makedirs(out, exist_ok=True)
if src.lower().endswith(".csv"):
    data = b"".join(bytes.fromhex(r["hex"]) for r in csv.DictReader(open(src)))
else:
    data = bytes.fromhex("".join(open(src).read().split()))
open(os.path.join(out, "stream.bin"), "wb").write(data)
i, frames = 0, []
while i < len(data):
    h = data[i]
    if h in (0x72, 0x7D, 0x7E, 0xFE, 0x81, 0x02, 0x0D, 0x0E) and i + 1 < len(data):
        L = data[i + 1]
        if 3 <= L and i + L <= len(data) and sum(data[i:i + L]) & 0xFF == 0:
            frames.append(data[i:i + L]); i += L; continue
    i += 1
W = [f for f in frames if f[0] == 0x7E and f[1] == 0x8B and f[2:4] == b"\x01\x06"]
img = {((f[4] << 8) | f[5]) * 16: f[6:134] for f in W}
lo, hi = min(img), max(img) + 128
buf = bytearray(b"\xff" * hi)
for a, d in img.items(): buf[a:a + 128] = d
open(os.path.join(out, "image_full.bin"), "wb").write(bytes(buf))
open(os.path.join(out, "image_trim.bin"), "wb").write(bytes(buf[lo:]))
print("bytes", len(data), "frames", len(frames), "write blocks", len(W))
print("flash range 0x%X .. 0x%X (%d bytes)  startOffset(full image)=0x%X" % (lo, hi, hi - lo, lo))
