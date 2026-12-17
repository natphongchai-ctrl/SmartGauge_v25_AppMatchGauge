#!/usr/bin/env python3
"""รวมตาราง docs/ecu_flash_list.txt (TSV จากโปรแกรมแฟลชบน PC) เข้า src/ecu_db.h
 - เติม/แก้รุ่น+เบอร์ใน ECU_DB (เรียงตาม ID)
 - สร้าง FLASH_DB : ID -> Start (0x8000 / 0x0 / ไม่มี), ขนาด 64 KB ยืนยันแล้วหรือไม่"""
import re, sys
db_path, txt_path = 'src/ecu_db.h', 'docs/ecu_flash_list.txt'
s = open(db_path, encoding='utf-8').read()
s = re.sub(r'\n// ---- FLASH_DB.*?// ---- END FLASH_DB ----\n', '\n', s, flags=re.S)
ent = {}
for m in re.finditer(r'\{\{(0x[0-9A-Fa-f]{2}(?:, 0x[0-9A-Fa-f]{2}){4})\}, "([^"]*)", "([^"]*)"\}', s):
    ent[bytes(int(x, 16) for x in m.group(1).split(', '))] = (m.group(2), m.group(3))
fl = {}
for ln in open(txt_path, encoding='utf-8').read().splitlines()[1:]:
    c = ln.split('\t')
    if len(c) < 9 or not re.fullmatch(r'[0-9A-Fa-f]{10}', c[2].strip()): continue
    idb = bytes.fromhex(c[2].strip()); model = c[0].strip().replace('"', "'"); part = c[3].strip()
    ent[idb] = (model, part)
    st = c[7].strip(); start = int(st, 16) if st.lower().startswith('0x') else 0xFFFF
    ok64 = c[6].strip().upper().startswith('64')
    fl[idb] = (start, ok64)
rows = ''.join('  {{%s}, "%s", "%s"},\n' % (', '.join('0x%02X' % b for b in k), v[0], v[1]) for k, v in sorted(ent.items()))
s = re.sub(r'(static const EcuDbEntry ECU_DB\[\] = \{\n).*?(\};\n)', lambda m: m.group(1) + rows + m.group(2), s, flags=re.S)
fr = ''.join('  {{%s}, 0x%04X, %d},\n' % (', '.join('0x%02X' % b for b in k), v[0], 1 if v[1] else 0) for k, v in sorted(fl.items()))
s = s.rstrip('\n') + '''

// ---- FLASH_DB : ECU ที่โปรแกรมแฟลชบน PC รองรับ (docs/ecu_flash_list.txt)  start 0xFFFF = ไม่มีข้อมูล ----
struct FlashDbEntry { uint8_t id[5]; uint16_t start; uint8_t ok64; };
static const FlashDbEntry FLASH_DB[] = {
''' + fr + '''};
static const size_t FLASH_DB_N = sizeof(FLASH_DB) / sizeof(FLASH_DB[0]);
// ---- END FLASH_DB ----
'''
open(db_path, 'w', encoding='utf-8').write(s)
print(len(ent), 'ECU,', len(fl), 'flash entries')
