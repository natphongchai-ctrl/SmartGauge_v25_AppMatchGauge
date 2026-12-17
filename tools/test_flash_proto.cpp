// ทดสอบ src/flash_proto.h กับแคปเจอร์จริง : สร้างเฟรมเขียนบล็อกจากภาพที่กู้จากแคปเจอร์ แล้วเทียบ "ทุกไบต์" กับที่โปรแกรมแฟลชส่งจริง
//   g++ -std=c++17 -I../src test_flash_proto.cpp -o t && ./t image_full.bin stream.bin
#include "flash_proto.h"
#include <cstdio>
#include <vector>
#include <fstream>
#include <iterator>
using namespace std;
static vector<uint8_t> rd(const char* p) { ifstream f(p, ios::binary); return vector<uint8_t>((istreambuf_iterator<char>(f)), {}); }
static bool rdFn(void* c, uint32_t off, uint8_t* b, size_t n) { auto& v = *(vector<uint8_t>*)c; if (off + n > v.size()) return false; memcpy(b, &v[off], n); return true; }
int main(int argc, char** argv) {
  if (argc < 3) return 2;
  auto img = rd(argv[1]); auto st = rd(argv[2]);
  // 1) ดึงเฟรมเขียนบล็อกจากสตรีมที่แคปมา
  vector<vector<uint8_t>> cap;
  for (size_t i = 0; i + 139 <= st.size();) {
    if (st[i] == 0x7E && st[i + 1] == 0x8B && st[i + 2] == 1 && st[i + 3] == 6 && (fp::ck8(&st[i], 138) == st[i + 138])) { cap.emplace_back(st.begin() + i, st.begin() + i + 139); i += 139; }
    else i++;
  }
  fp::Plan p; p.fileSize = img.size(); p.startOff = 0x8000; p.baseAddr = 0;
  fp::Scan s = fp::scan(rdFn, &img, p);
  printf("captured blocks=%zu  scan: blocks=%u first=0x%X last=0x%X sum16=0x%04X crc32=%08X\n", cap.size(), s.blocks, s.firstOff, s.lastOff, s.sum16, s.crc32);
  int bad = 0, n = 0; uint32_t off = p.startOff; uint8_t d[128], d2[128], fr[139];
  while (fp::findBlock(rdFn, &img, p, off, d)) {
    uint32_t nx = off + 128; bool has = fp::findBlock(rdFn, &img, p, nx, d2);
    uint16_t next16 = has ? fp::addr16Of(p, nx) : 0;
    fp::blockFrame(fr, fp::addr16Of(p, off), d, next16);
    if (n >= (int)cap.size() || memcmp(fr, cap[n].data(), 139)) { bad++; if (bad < 4) printf("MISMATCH block %d addr16=%04X\n", n, fp::addr16Of(p, off)); }
    n++; off += 128;
  }
  printf("generated=%d mismatches=%d\n", n, bad);
  // 2) เฟรมคำสั่งควบคุม : สร้างด้วย mk() ต้องได้ไบต์เหมือนที่เห็นใน log
  struct T { uint8_t h; vector<uint8_t> pl; const char* hex; };
  vector<T> t = {
    {0x72, {0x00, 0xF0}, "720500F099"}, {0x72, {0x72, 0x00, 0x00, 0x05}, "72077200000510"}, {0x7D, {1, 1, 3}, "7D0601010378"},
    {0x7D, {1, 2, 'P', 'G', 'M'}, "7D08010250474D94"}, {0x7D, {1, 3, '-', 'F', 'I'}, "7D0801032D4649BB"},
    {0x7E, {1, 1, 0}, "7E060101007A"}, {0x7E, {1, 2}, "7E0501027A"}, {0x7E, {1, 3, 0, 0}, "7E070103000077"},
    {0x7E, {1, 0x0B, 0, 0, 0, 0xFF, 0xFF, 0xFF}, "7E0B010B000000FFFFFF6E"}, {0x7E, {1, 0x0E, 1, 0x90}, "7E07010E0190DB"},
    {0x7E, {1, 4, 0xFF}, "7E060104FF78"}, {0x7E, {1, 5}, "7E05010577"}, {0x7E, {1, 8}, "7E05010874"}, {0x7E, {1, 9}, "7E05010973"},
    {0x7E, {1, 0x0A}, "7E05010A72"}, {0x7E, {1, 0x0C}, "7E05010C70"}, {0x7E, {1, 0x0D}, "7E05010D6F"}};
  int cb = 0;
  for (auto& x : t) {
    uint8_t o[32]; size_t l = fp::mk(o, x.h, x.pl.data(), x.pl.size()); char hx[80] = ""; for (size_t i = 0; i < l; i++) sprintf(hx + 2 * i, "%02X", o[i]);
    if (strcmp(hx, x.hex)) { cb++; printf("CMD MISMATCH %s != %s\n", hx, x.hex); }
  }
  printf("control frames mismatches=%d\n", cb);
  return (bad || cb || n != (int)cap.size()) ? 1 : 0;
}
