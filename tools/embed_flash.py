#!/usr/bin/env python3
"""สร้าง src/flash_web.h จาก mobile/src/flash.html (หน้า http://192.168.4.1/flash ฝังในเฟิร์มแวร์)
รัน:  python3 tools/embed_flash.py     (รันซ้ำทุกครั้งที่แก้ flash.html)"""
import os, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(root, "mobile", "src", "flash.html"), encoding="utf-8").read()
if ')NATFL"' in src: sys.exit("flash.html มี delimiter ชนกัน")
chunks = [src[i:i + 7000] for i in range(0, len(src), 7000)]
out = ["// สร้างอัตโนมัติจาก tools/embed_flash.py — อย่าแก้ไฟล์นี้ตรง ๆ", "#pragma once", "#include <pgmspace.h>", "static const char FLASH_HTML[] PROGMEM ="]
for c in chunks: out.append('R"NATFL(' + c + ')NATFL"')
out[-1] += ";"
open(os.path.join(root, "src", "flash_web.h"), "w", encoding="utf-8").write("\n".join(out) + "\n")
print("flash_web.h", len(src.encode("utf-8")), "bytes")
