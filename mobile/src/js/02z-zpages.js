/* ============================================================
   หน้า R4–R11 ของเกจ (ในโค้ดเฟิร์มแวร์ = R5–R12 , gauge_pages6.inc) — วาดตามพิกัดเดียวกับที่เกจ (ผืนผ้าใบ 1280x960 หน่วยออกแบบ)
   รหัสภายในใช้ชื่อตามโค้ดเฟิร์มแวร์ r5..r12 ; ชื่อที่เห็น R4..R11 ; เลขหน้าเกจ (คำสั่ง G) : r5=10 r6=11 r7=12 r8=13 r9=14 r10=15 r11=16 r12=22
   ค่า : รอบ/TPS/AFR/ECT/IAT/MAP/BAT/หัวฉีด/จุดระเบิด/STFT/O2 จากค่าสดของเกจ ; ความเร็วจาก GPS (rSpeed) ; ค่าพีคนับในแอป (แตะหน้า "ค่าพีค" = รีเซ็ต)
   ============================================================ */
const ZP = [["r5", "R4", "ปัดความเร็ว", 10], ["r6", "R5", "RPM ใหญ่", 11], ["r7", "R6", "วง AFR/RPM", 12], ["r8", "R7", "ความเร็วยักษ์", 13],
  ["r9", "R8", "เกจครึ่งวง", 14], ["r10", "R9", "วงแหวน 3 วง", 15], ["r11", "R10", "ค่าพีค", 16], ["r12", "R11", "ข้อมูลรวม", 22]];
const ZC = { BL: "#2f8cff", GR: "#32c85a", YL: "#ffc41e", OR: "#ff821e", RD: "#e8182a" };
const RPM_MAXZ = 12000;

/* ---------- ค่าพีค (นับในแอป) ---------- */
const PK = { rpm: 0, spd: 0, ect: 0, map: 0, ign: -99, bat: 99 };
/* ความเร็วสูงสุด (MAX) : จำข้ามการปิด-เปิดแอป (localStorage) ; รีเซ็ตเองด้วยการแตะที่ป้าย MAX */
let pkSpdSaved = 0;
function pkSpdStore(v) { try { v = Math.round(v); if (v !== pkSpdSaved) { localStorage.setItem("mxSpd", String(v)); pkSpdSaved = v; } } catch (e) {} }
try { const v = Number(localStorage.getItem("mxSpd")); if (v > 0 && v < 1000) { PK.spd = v; pkSpdSaved = v; } } catch (e) {}
function pkResetSpd() { PK.spd = 0; pkSpdStore(0); if (S.link === "on") send("C x"); S.dirty = true; }
function pkReset() { PK.rpm = 0; PK.ect = 0; PK.map = 0; PK.ign = -99; PK.bat = 99; pkResetSpd(); if (S.link === "on") send("C k"); S.dirty = true; }
function pkTick(L) {
  if (!L || !(L.s === 2 || L.s === 3)) return;
  if (Array.isArray(L.pk) && L.pk.length >= 6) {                          // เกจส่งค่าพีคมาเอง (นับตั้งแต่เปิดเครื่อง ; ความเร็วสูงสุดจำในแฟลช) -> ใช้ตรงกับหน้าเกจ
    PK.rpm = L.pk[0]; PK.spd = L.pk[1]; PK.ect = L.pk[2]; PK.map = L.pk[3]; PK.ign = L.pk[4]; PK.bat = L.pk[5]; return;
  }
  if (L.rpm > PK.rpm) PK.rpm = L.rpm;
  const sp = rSpeed(L); if (sp != null && sp > PK.spd) { PK.spd = sp; pkSpdStore(sp); }
  const e = isNum(L.ect) ? L.ect : L.eot; if (e > PK.ect) PK.ect = e;
  if (isNum(L.map) && L.map > PK.map) PK.map = L.map;
  if (L.spk > PK.ign) PK.ign = L.spk;
  if (L.bat > 5 && L.bat < PK.bat) PK.bat = L.bat;
}

/* ---------- ตัวช่วยวาด (หน่วยออกแบบ) ---------- */
const zDeg = (s) => s.replace(/\^/g, "°");
const zPt = (cx, cy, r, t) => { const a = t * Math.PI / 180; return [cx + r * Math.sin(a), cy - r * Math.cos(a)]; };   // มุมตามเข็มจากบน
const zf = n => n.toFixed(1);
function zArcD(cx, cy, r, t0, t1) {
  if (t1 - t0 < 0.05) return "";
  const p = zPt(cx, cy, r, t0), q = zPt(cx, cy, r, t1);
  return "M" + zf(p[0]) + " " + zf(p[1]) + "A" + r + " " + r + " 0 " + (t1 - t0 > 180 ? 1 : 0) + " 1 " + zf(q[0]) + " " + zf(q[1]);
}
function zArcEl(id, cx, cy, r0, r1, t0, t1, col, cls) {
  return '<path' + (id ? ' id="' + id + '"' : "") + ' d="' + zArcD(cx, cy, (r0 + r1) / 2, t0, t1) + '" fill="none" stroke-width="' + (r1 - r0) + '"' + (cls ? ' class="' + cls + '"' : ' stroke="' + col + '"') + "/>";
}
const zCap = em => em <= 38 ? 24 : em <= 48 ? 30 : 36;                      // ความสูงตัวพิมพ์ใหญ่ของฟอนต์ป้าย (หน่วยออกแบบ)
function zLabel(s, x, ymid, em, cls, al) {                                   // al 0 ซ้าย 1 กลาง 2 ขวา
  return '<text x="' + x + '" y="' + zf(ymid + zCap(em) / 2) + '" font-size="' + em + '" class="zl ' + cls + '" text-anchor="' + ["start", "middle", "end"][al || 0] + '">' + zDeg(s) + "</text>";
}
function zNum(id, name, x, ymid, al, txt, up) {                              // name = ความสูงตัวเลข (px จอ) ตามชื่อฟอนต์ ZIxx / ZUxx
  const cap = name * 4;
  return '<text id="' + id + '" x="' + x + '" y="' + zf(ymid + cap / 2) + '" font-size="' + zf(cap / 0.72) + '" class="' + (up ? "zu" : "zn") + '" text-anchor="' + ["start", "middle", "end"][al] + '">' + (txt || "--") + "</text>";
}
function zNumL(id, name, x, ymid, al, txt) {                                 // ตัวเลขชนิดป้าย (MAX xxx) : ZL6 / ZL7 / ZL9
  const cap = { 6: 24, 7: 30, 9: 36 }[name];
  return '<text id="' + id + '" x="' + x + '" y="' + zf(ymid + cap / 2) + '" font-size="' + zf(cap / 0.7) + '" class="zl zlab" text-anchor="' + ["start", "middle", "end"][al] + '">' + (txt || "MAX --") + "</text>";
}
const zRule = (x0, x1, y) => '<line x1="' + x0 + '" y1="' + y + '" x2="' + x1 + '" y2="' + y + '" class="zrule" stroke-width="4"/>';
const zCard = (x, y, w, h) => '<rect x="' + x + '" y="' + y + '" width="' + w + '" height="' + h + '" rx="28" class="zcard"/>';
const zRpmCol = r => r < 5000 ? ZC.BL : r < 7000 ? ZC.GR : r < 8000 ? ZC.YL : r < R_RED ? ZC.OR : ZC.RD;
const zAfrCol = a => a < 1 ? "var(--ztrack)" : a < 12.5 ? ZC.RD : a < 13.5 ? ZC.YL : a <= 15.5 ? ZC.GR : ZC.BL;
const zAfrFrac = a => clamp((a - 10) / 9, 0, 1);
function zDim(hex) {                                                         // สีช่องที่ยังไม่ติด (เหมือน zDimC ของเกจ)
  const n = parseInt(hex.slice(1), 16), c = [n >> 16 & 255, n >> 8 & 255, n & 255];
  const bg = cfg.day ? [235, 238, 244] : [0, 0, 0], k = 26 / 32;
  return "rgb(" + c.map((v, i) => Math.round(v + (bg[i] - v) * k)).join(",") + ")";
}
const zAttr = (id, a, v) => rAttr(id, a, v);
function zFill(id, col) { const e = rE(id); if (e.el && e.fc !== col) { e.el.style.fill = col; e.fc = col; } }
function zStroke(id, col) { const e = rE(id); if (e.el && e.sc !== col) { e.el.style.stroke = col; e.sc = col; } }
const zRpmTxt = v => { const r = (Math.round(v) + 5) / 10 | 0; const x = r * 10; return x >= 1000 ? Math.floor(x / 1000) + "," + ("00" + (x % 1000)).slice(-3) : String(x); };
const zMaxSpd = () => PK.spd >= 0.5 ? "MAX " + Math.round(PK.spd) : "MAX --";
const zMaxRpm = () => PK.rpm > 0 ? "MAX " + zRpmTxt(PK.rpm) : "MAX --";

/* ---------- สร้างแต่ละหน้า ---------- */
function zTri(cx, cy, rt, rb, hw, th) {                                      // สามเหลี่ยมเข็ม ; th องศาตามเข็มจากบน
  const t = th * Math.PI / 180, s = Math.sin(t), c = Math.cos(t);
  return [[cx + rt * s, cy - rt * c], [cx + rb * s + hw * c, cy - rb * c + hw * s], [cx + rb * s - hw * c, cy - rb * c - hw * s]].map(p => zf(p[0]) + "," + zf(p[1])).join(" ");
}
const Z5 = { cx: 640, cy: 480, ro: 430, ri: 362.4 };
function buildZ(t) {
  const p = t + "_";
  let s = "";
  if (t === "r5") {
    s += zArcEl("", Z5.cx, Z5.cy, Z5.ri, Z5.ro, -120, 120, "", "zring") + zArcEl("", Z5.cx, Z5.cy, Z5.ri, Z5.ro, 96, 120, ZC.RD);
    s += '<circle cx="640" cy="480" r="356.5" fill="#080808"/><circle cx="640" cy="480" r="344.3" class="zin"/>';
    for (let i = 0; i <= 20; i++) {
      const th = -120 + i * 12, r0 = i % 2 === 0 ? Z5.ri : 384.2, a = zPt(Z5.cx, Z5.cy, r0, th), b = zPt(Z5.cx, Z5.cy, Z5.ro, th);
      s += '<line x1="' + zf(a[0]) + '" y1="' + zf(a[1]) + '" x2="' + zf(b[0]) + '" y2="' + zf(b[1]) + '" class="ztick" stroke-width="' + (i % 2 === 0 ? 8 : 3.6) + '"/>';
      if (i % 2 === 0) { const q = zPt(Z5.cx, Z5.cy, 316.5, th); s += zLabel(String(i * 10), zf(q[0]), q[1], 31, "ztx", 1); }
    }
    s += zLabel("km/h", 622, 589, 48, "zsub", 2) + zLabel("RPM", 622, 776, 38, "zsub", 2) + '<line x1="435" y1="631" x2="845" y2="631" class="ztx2" stroke-width="5"/>';
    ["TPS %", "AFR", "IAT ^C"].forEach((l, i) => { const y = 70 + i * 300; s += zLabel(l, 40, y + 28, 36, "zlab", 0) + zRule(30, 190, y + 205); });
    ["ECT ^C", "MAP kPa", "BAT V"].forEach((l, i) => { const y = 70 + i * 300; s += zLabel(l, 1105, y + 28, 36, "zlab", 0) + zRule(1095, 1262, y + 205); });
    s += '<polygon id="' + p + 'nd" points="' + zTri(640, 480, 425, 352, 10.8, -120) + '" fill="' + ZC.RD + '"/>';
    s += zNum(p + "spd", 44, 640, 432, 1) + zNum(p + "rpm", 14, 640, 704, 1) + zNumL(p + "ms", 7, 658, 589, 0) + zNumL(p + "mr", 7, 658, 776, 0);
    s += zNum(p + "tps", 14, 40, 198, 0) + zNum(p + "afr", 14, 40, 498, 0) + zNum(p + "iat", 14, 40, 798, 0) + zNum(p + "ect", 14, 1255, 198, 2) + zNum(p + "map", 14, 1255, 498, 2) + zNum(p + "bat", 14, 1255, 798, 2);
  } else if (t === "r6") {
    const w = (1240 - 40 - 15 * 8) / 16;
    for (let i = 0; i < 16; i++) { const xa = 40 + i * (w + 8); s += '<polygon id="' + p + "g" + i + '" points="' + [[xa + 16, 40], [xa + w + 16, 40], [xa + w, 150], [xa, 150]].map(q => zf(q[0]) + "," + q[1]).join(" ") + '"/>'; }
    s += zLabel("RPM", 625, 590, 46, "zsub", 2);
    ["SPD km/h", "TPS %", "AFR"].forEach((l, i) => { const x = 24 + i * 418; s += zCard(x, 690, 392, 240) + zLabel(l, x + 34, 728, 40, "zlab", 0); });
    s += zNum(p + "rpm", 58, 640, 400, 1, "", true) + zNumL(p + "mr", 9, 655, 590, 0) + zNum(p + "spd", 17, 384, 826, 2) + zNumL(p + "ms", 7, 58, 906, 0) + zNum(p + "tps", 17, 802, 826, 2) + zNum(p + "afr", 17, 1220, 826, 2);
  } else if (t === "r7") {
    s += zArcEl("", 330, 330, 214, 260, -120, 120, "", "ztrk") + zArcEl(p + "ra", 330, 330, 214, 260, -120, -120, ZC.GR);
    s += zArcEl("", 950, 330, 214, 260, -120, 120, "", "ztrk") + zArcEl(p + "rr", 950, 330, 214, 260, -120, -120, ZC.BL);
    s += zLabel("AFR", 330, 533, 46, "zlab", 1) + zLabel("RPM", 950, 533, 46, "zlab", 1);
    ["TPS %", "ECT ^C", "MAP kPa"].forEach((l, i) => { const x = 60 + i * 420; s += zLabel(l, x, 718, 40, "zlab", 0) + zRule(x, x + 360, 881); });
    s += zNum(p + "afr", 23, 330, 320, 1) + zNum(p + "rpm", 20, 950, 320, 1) + zNum(p + "tps", 17, 420, 800, 2) + zNum(p + "ect", 17, 840, 800, 2) + zNum(p + "map", 17, 1260, 800, 2);
  } else if (t === "r8") {
    for (let i = 0; i < 40; i++) s += '<rect id="' + p + "g" + i + '" x="' + (40 + i * 30) + '" y="640" width="22" height="60"/>';
    s += zLabel("km/h", 1180, 560, 60, "zsub", 2) + zLabel("RPM", 40, 733, 34, "zlab", 0);
    ["TPS %", "AFR", "ECT ^C"].forEach((l, i) => { const x = 40 + i * 410; s += zLabel(l, x, 818, 34, "zlab", 0) + zRule(x, x + 360, 926); });
    s += zNum(p + "spd", 91, 640, 330, 1) + zNumL(p + "ms", 9, 60, 560, 0) + zNumL(p + "mr", 6, 190, 733, 0) + zNum(p + "rpm", 12, 1240, 730, 2) + zNum(p + "tps", 14, 400, 870, 2) + zNum(p + "afr", 14, 810, 870, 2) + zNum(p + "ect", 14, 1220, 870, 2);
  } else if (t === "r9") {
    for (let k = 0; k < 4; k++) s += zArcEl(p + "d" + k, 640, 560, 380, 470, 0, 0, "#000");
    for (let k = 0; k < 4; k++) s += zArcEl(p + "l" + k, 640, 560, 380, 470, 0, 0, ZC_R9[k]);
    for (let i = 0; i <= 12; i++) { const q = zPt(640, 560, 335, z9Th(i * 1000)); s += zLabel(String(i), zf(q[0]), q[1], 32, "ztx", 1); }
    s += zLabel("RPM", 640, 555, 46, "zsub", 1);
    ["SPD km/h", "TPS %", "AFR"].forEach((l, i) => { const x = 24 + i * 418; s += zCard(x, 650, 392, 280) + zLabel(l, x + 34, 688, 40, "zlab", 0); });
    s += '<polygon id="' + p + 'nd" points="' + zTri(640, 560, 470, 300, 5.6, -90) + '" class="zneedle"/>';
    s += zNum(p + "rpm", 30, 640, 450, 1) + zNumL(p + "mr", 9, 640, 610, 1) + zNum(p + "spd", 20, 384, 800, 2) + zNumL(p + "ms", 7, 58, 900, 0) + zNum(p + "tps", 20, 802, 800, 2) + zNum(p + "afr", 20, 1220, 800, 2);
  } else if (t === "r10") {
    ["TPS %", "AFR", "ECT ^C"].forEach((l, k) => { const cx = 220 + k * 420; s += zArcEl("", cx, 230, 145, 175, -120, 120, "", "ztrk") + zArcEl(p + "r" + k, cx, 230, 145, 175, -120, -120, ZC.BL) + zLabel(l, cx, 366, 34, "zlab", 1); });
    s += zLabel("km/h", 620, 735, 44, "zsub", 2) + '<line x1="380" y1="782" x2="900" y2="782" class="ztx2" stroke-width="4"/>' + zLabel("RPM", 620, 925, 34, "zsub", 2);
    s += zNum(p + "tps", 12, 220, 220, 1) + zNum(p + "afr", 12, 640, 220, 1) + zNum(p + "ect", 12, 1060, 220, 1) + zNum(p + "spd", 44, 640, 600, 1) + zNumL(p + "ms", 7, 660, 735, 0) + zNum(p + "rpm", 17, 640, 846, 1) + zNumL(p + "mr", 6, 660, 925, 0);
  } else if (t === "r11") {
    s += zLabel("PEAK", 40, 54, 48, "zsub", 0);
    ["MAX RPM", "MAX SPEED km/h", "MAX ECT ^C", "MIN BAT V", "MAX MAP kPa", "MAX IGN ^"].forEach((l, i) => {
      const x = 24 + (i % 2) * 630, y = 110 + Math.floor(i / 2) * 270;
      s += zCard(x, y, 602, 246) + zLabel(l, x + 36, y + 44, 40, "zlab", 0) + zNum(p + "p" + i, 23, x + 566, y + 160, 2);
    });
    s += '<rect id="' + p + 'hit" x="0" y="0" width="1280" height="960" fill="transparent"/>';
  } else if (t === "r12") {
    ["RPM", "SPEED km/h", "TPS %", "MAP kPa", "AFR", "ECT ^C", "IAT ^C", "BAT V", "INJ ms", "IGN ^", "FUEL TRIM %", "O2 V"].forEach((l, i) => {
      const x = 40 + (i % 4) * 310, y = 40 + Math.floor(i / 4) * 310;
      s += zLabel(l, x, y + 28, 36, "zlab", 0) + zRule(x, x + 280, y + 235) + zNum(p + "c" + i, 17, x + 280, y + 140, 2);
    });
  }
  return s;
}
const ZC_R9 = [ZC.BL, ZC.GR, ZC.YL, ZC.RD], Z9B = [0, 5000, 7500, 8500, 12000];
const z9Th = r => -90 + clamp(r, 0, RPM_MAXZ) / RPM_MAXZ * 180;

/* ---------- อัปเดตค่า ---------- */
const zV = (ok, f) => ok ? f() : "--";
function renderZ(t, L) {
  const p = t + "_", ok = !!L, sp = rSpeed(L), rpm = ok ? L.rpm : 0;
  const tps = ok ? String(Math.round(tpsShown(L))) : "--", afv = ok && L.af > 1 ? fx(L.af, 1) : "--", af = ok && L.af > 1 ? L.af : 0;
  const ect = ok ? (isNum(L.ect) ? L.ect : L.eot) : null, ectT = ok ? String(Math.round(ect)) : "--";
  const iat = ok && isNum(L.iat) ? String(Math.round(L.iat)) : "--", map = ok && isNum(L.map) ? String(Math.round(L.map)) : "--";
  const bat = ok ? fx(L.bat, 1) : "--", spdT = sp != null ? String(Math.round(sp)) : "--", rpmT = ok ? zRpmTxt(rpm) : "--";
  const red = rRpmCol(rpm), hotE = rEctHot(L) ? "#ff2a3a" : "";
  const T = (k, v) => rTxt(p + k, v);
  switch (t) {
    case "r5": {
      zAttr(p + "nd", "points", zTri(640, 480, 425, 352, 10.8, -120 + clamp(sp || 0, 0, 200) * 1.2));
      T("spd", spdT); T("rpm", rpmT); zFill(p + "rpm", red); T("ms", zMaxSpd()); T("mr", zMaxRpm());
      T("tps", tps); T("afr", afv); T("iat", iat); T("ect", ectT); zFill(p + "ect", hotE); T("map", map); T("bat", bat);
    } break;
    case "r6": {
      for (let i = 0; i < 16; i++) { const c = zRpmCol((i + 0.5) * 750), lit = rpm >= (i + 0.5) * 750 - 1; zAttr(p + "g" + i, "fill", lit ? c : zDim(c)); }
      T("rpm", rpmT); zFill(p + "rpm", red); T("mr", zMaxRpm()); T("spd", spdT); T("ms", zMaxSpd()); T("tps", tps); T("afr", afv);
    } break;
    case "r7": {
      const ac = zAfrCol(af), rc = zRpmCol(rpm);
      zAttr(p + "ra", "d", zArcD(330, 330, 237, -120, -120 + (ok ? zAfrFrac(af) : 0) * 240)); zStroke(p + "ra", ac);
      zAttr(p + "rr", "d", zArcD(950, 330, 237, -120, -120 + clamp(rpm / RPM_MAXZ, 0, 1) * 240)); zStroke(p + "rr", rc);
      T("afr", afv); T("rpm", rpmT); zFill(p + "rpm", red); T("tps", tps); T("ect", ectT); zFill(p + "ect", hotE); T("map", map);
    } break;
    case "r8": {
      for (let i = 0; i < 40; i++) { const c = zRpmCol((i + 0.5) * 300), lit = rpm >= (i + 0.5) * 300 - 1; zAttr(p + "g" + i, "fill", lit ? c : zDim(c)); }
      T("spd", spdT); T("ms", zMaxSpd()); T("mr", zMaxRpm()); T("rpm", rpmT); zFill(p + "rpm", red); T("tps", tps); T("afr", afv); T("ect", ectT); zFill(p + "ect", hotE);
    } break;
    case "r9": {
      for (let k = 0; k < 4; k++) {
        const t0 = z9Th(Z9B[k]) + (k ? 0.7 : 0), t1 = z9Th(Z9B[k + 1]) - (k < 3 ? 0.7 : 0), e = clamp(z9Th(rpm), t0, t1);
        zAttr(p + "d" + k, "d", zArcD(640, 560, 425, t0, t1)); zStroke(p + "d" + k, zDim(ZC_R9[k]));
        zAttr(p + "l" + k, "d", e > t0 + 0.05 ? zArcD(640, 560, 425, t0, e) : "");
      }
      zAttr(p + "nd", "points", zTri(640, 560, 470, 300, 5.6, z9Th(rpm)));
      T("rpm", rpmT); zFill(p + "rpm", red); T("mr", zMaxRpm()); T("spd", spdT); T("ms", zMaxSpd()); T("tps", tps); T("afr", afv);
    } break;
    case "r10": {
      const fr = [ok ? clamp(tps100(L) / 100, 0, 1) : 0, ok ? zAfrFrac(af) : 0, ok ? clamp(L.eot / 150, 0, 1) : 0], co = [ZC.BL, zAfrCol(af), ZC.OR];
      for (let k = 0; k < 3; k++) { zAttr(p + "r" + k, "d", zArcD(220 + k * 420, 230, 160, -120, -120 + fr[k] * 240)); zStroke(p + "r" + k, co[k]); }
      T("tps", tps); T("afr", afv); T("ect", ectT); zFill(p + "ect", hotE); T("spd", spdT); T("ms", zMaxSpd()); T("rpm", rpmT); zFill(p + "rpm", red); T("mr", zMaxRpm());
    } break;
    case "r11": {
      T("p0", PK.rpm > 0 ? zRpmTxt(PK.rpm) : "--"); T("p1", PK.spd >= 0.5 ? String(Math.round(PK.spd)) : "--"); T("p2", PK.ect > 0 ? String(Math.round(PK.ect)) : "--");
      T("p3", PK.bat < 90 ? fx(PK.bat, 1) : "--"); T("p4", PK.map > 0 ? String(Math.round(PK.map)) : "--"); T("p5", PK.ign > -90 ? fx(PK.ign, 1) : "--");
    } break;
    case "r12": {
      const v = [rpmT, spdT, tps, map, afv, ectT, iat, bat, ok ? (L.inj < 10 ? fx(L.inj, 2) : fx(L.inj, 1)) : "--", ok ? fx(L.spk, 1) : "--", ok ? sgn(trimPct(L.st), 1) : "--", ok ? fx(L.o2, 2) : "--"];
      v.forEach((x, i) => T("c" + i, x)); zFill(p + "c5", hotE);
    } break;
  }
}

/* ---------- สร้างปุ่มข้าง + ผืนผ้าใบ แล้วผูกเข้ากับระบบแท็บของ R ---------- */
(function () {
  const side = document.getElementById("rSide"), sp = side.querySelector(".sp"), wrap = document.querySelector("#v-rpages .rwrap");
  ZP.forEach(z => {
    RTABS.push(z[0]); R_GAUGE_PAGE[z[0]] = z[3];
    const b = document.createElement("button"); b.className = "sb"; b.dataset.r = z[0]; b.innerHTML = "<div>" + z[1] + "<small>" + z[2] + "</small></div>";
    side.insertBefore(b, sp);
    const v = document.createElementNS("http://www.w3.org/2000/svg", "svg"); v.setAttribute("class", "rsvg zsvg"); v.id = "rSvg-" + z[0]; v.setAttribute("viewBox", "0 0 1280 960"); v.setAttribute("preserveAspectRatio", "xMidYMid meet");
    wrap.appendChild(v);
  });
  wrap.addEventListener("click", e => {
    const sv = e.target.closest(".zsvg");
    if (sv) {                                                   // แตะที่ป้าย MAX ความเร็ว (เผื่อขอบ 16 px) = รีเซ็ตเฉพาะความเร็วสูงสุด
      const m = sv.querySelector('[id$="ms"]');
      if (m) { const r = m.getBoundingClientRect(); if (e.clientX >= r.left - 16 && e.clientX <= r.right + 16 && e.clientY >= r.top - 16 && e.clientY <= r.bottom + 16) { pkResetSpd(); toast("รีเซ็ตความเร็วสูงสุดแล้ว"); return; } }
    }
    if (RP.tab === "r11" && e.target.closest("#rSvg-r11")) { pkReset(); toast("รีเซ็ตค่าพีคแล้ว"); }
  });
})();
