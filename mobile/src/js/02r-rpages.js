/* ============================================================
   หน้า R1 / R2 / R3 (เกจกลม · A/F ครึ่งวง · DRAG) — ชื่อที่เห็นเรียงใหม่ ; รหัสภายในยังเป็น r1 / r3 / r4 — วาดตามภาพต้นแบบเดียวกับที่เกจ
   ค่ามาจากค่าสดของเกจ (L) ; ความเร็วใช้ GPS มือถือ ; สีเปลี่ยนตามโหมดกลางวันของแอป (ตัวแปร --r* ใน app.css)
   หน้าเกจ: R1=17  R3=21  (ปุ่ม "ดูบนเกจ" ส่งคำสั่ง G)
   ============================================================ */
const RNAME = { r1: "R1", r3: "R2", r4: "R3", r5: "R4", r6: "R5", r7: "R6", r8: "R7", r9: "R8", r10: "R9", r11: "R10", r12: "R11" };
const RP = { tab: "r1", els: {}, built: {} };
const R_RED = 8500;                                      // เรดไลน์เดียวกับเฟิร์มแวร์ (RPM_REDLINE)
const R_GAUGE_PAGE = { r1: 17, r3: 21, r4: 23 };
const RTABS = ["r1", "r3", "r4"];                      // แท็บทั้งหมด (02z-zpages.js เพิ่ม r5..r12)
const rE = id => RP.els[id] || (RP.els[id] = { el: document.getElementById(id) });
function rTxt(id, t) { const e = rE(id); if (e.el && e.v !== t) { e.el.textContent = t; e.v = t; } }
function rAttr(id, a, v) { const e = rE(id), k = "a_" + a; if (e.el && e[k] !== v) { e.el.setAttribute(a, v); e[k] = v; } }
const rRad = d => d * Math.PI / 180;
const rPt = (cx, cy, r, deg) => [cx + r * Math.cos(rRad(deg)), cy + r * Math.sin(rRad(deg))];
const r1f = n => n.toFixed(1);
function rArc(cx, cy, r, a0, a1) {                       // เส้นโค้งตามเข็มนาฬิกาบนจอ (องศาวัดจากแกน +x ลงล่างเป็นบวก)
  const p = rPt(cx, cy, r, a0), q = rPt(cx, cy, r, a1);
  return "M" + r1f(p[0]) + " " + r1f(p[1]) + "A" + r + " " + r + " 0 " + (a1 - a0 > 180 ? 1 : 0) + " 1 " + r1f(q[0]) + " " + r1f(q[1]);
}
function rRing(cx, cy, r0, r1, a0, a1) {                 // ชิ้นวงแหวนทึบ
  const a = rPt(cx, cy, r1, a0), b = rPt(cx, cy, r1, a1), c = rPt(cx, cy, r0, a1), d = rPt(cx, cy, r0, a0), L = a1 - a0 > 180 ? 1 : 0;
  return "M" + r1f(a[0]) + " " + r1f(a[1]) + "A" + r1 + " " + r1 + " 0 " + L + " 1 " + r1f(b[0]) + " " + r1f(b[1]) + "L" + r1f(c[0]) + " " + r1f(c[1]) + "A" + r0 + " " + r0 + " 0 " + L + " 0 " + r1f(d[0]) + " " + r1f(d[1]) + "Z";
}
const rN = v => Math.round(v).toLocaleString("en-US");
const rSpeed = L => {                                    // แหล่งความเร็วเดียวกับเกจ : 0 AUTO (โมดูล GPS > มือถือ > ECU) 1 ECU 2 มือถือ 3 โมดูล GPS
  const src = S.st && S.st.spd, ecu = L && isNum(L.spd) && L.spd > 0 ? L.spd : null, g = gpsKmh();
  if (src === 1) return ecu;
  if (src === 2) return (S.gps.kmh != null && nowMs() - S.gps.t < 3500) ? S.gps.kmh : null;
  if (src === 3) return (L && L.gs != null && S.link === "on" && nowMs() - S.liveT < 2000) ? L.gs : null;
  return g != null ? g : ecu;
};
const rRpmCol = r => r >= R_RED ? "#ff2a3a" : r >= 8000 ? "#ff9a1f" : "";                                  // สีตัวเลข RPM เหมือน colRpm ของเกจ
const rInj = v => isNum(v) ? (v < 10 ? v.toFixed(2) : v.toFixed(1)) : "--";                              // INJ : < 10 ms 2 ทศนิยม , อื่น ๆ 1 ทศนิยม
const rEctHot = L => !!L && (!!L.ta || (isNum(L.ect) ? L.ect : L.eot) >= 125);                           // เกจ : sEot >= EOT_CRIT (125) หรือเตือนอุณหภูมิ
const rAfrCol = a => !(a > 1) ? "" : a < 11 ? "#00c8ff" : a <= 16 ? "" : a <= 17.5 ? "#ffdc00" : "#fe9002";   // สี AFR หน้า R1 เหมือน rAfrCol ของเกจ
let r1Peak = 0;                                                                                          // รอบพีคใต้วง R1 : เกจรีเซ็ตเมื่อเข้าหน้า
const RCHECK = '';

/* ---------- R1 : เกจกลม ---------- */
const R1C = { cx: 160, cy: 120, R: 112 };
const r1Ang = v => 135 + 270 * clamp(v, 0, 12000) / 12000;
function buildR1() {
  const { cx, cy, R } = R1C;
  let s = '<defs>' + RCHECK + '</defs>';
  s += '<circle cx="' + cx + '" cy="' + cy + '" r="' + R + '" class="r1Ring"/>';
  s += '<path d="' + rArc(cx, cy, R - 3.5, r1Ang(R_RED), r1Ang(12000)) + '" fill="none" stroke="#e8192c" stroke-width="5.5"/>';
  for (let v = 0; v <= 12000; v += 250) {
    const maj = v % 1000 === 0, a = r1Ang(v), p0 = rPt(cx, cy, maj ? R * 0.80 : R * 0.865, a), p1 = rPt(cx, cy, R * 0.935, a);
    s += '<line x1="' + r1f(p0[0]) + '" y1="' + r1f(p0[1]) + '" x2="' + r1f(p1[0]) + '" y2="' + r1f(p1[1]) + '" stroke="#16161a" stroke-width="' + (maj ? 2.3 : 0.9) + '"/>';
    if (maj) { const q = rPt(cx, cy, R * 0.705, a); s += '<text x="' + r1f(q[0]) + '" y="' + r1f(q[1] + 3.4) + '" class="rn r1Num" text-anchor="middle" font-size="10">' + (v / 1000) + '</text>'; }
  }
  s += '<circle cx="' + cx + '" cy="' + cy + '" r="' + (R * 0.60).toFixed(1) + '" class="r1In"/>';
  s += '<g id="r1Needle"><polygon points="' + (R * 0.58) + ',-3.4 ' + (R * 0.95) + ',-0.9 ' + (R * 0.95) + ',0.9 ' + (R * 0.58) + ',3.4" fill="#e8192c"/></g>';
  s += '<text id="r1Spd" x="160" y="106" class="rn rTx" text-anchor="middle" font-size="34">--</text>';
  s += '<text x="160" y="122" class="rt rTx2" text-anchor="middle" font-size="9">km/h</text>';
  s += '<rect x="132" y="128" width="56" height="1.4" class="rTxF"/>';
  s += '<text id="r1Rpm" x="160" y="148" class="rn rTx" text-anchor="middle" font-size="19">0</text>';
  s += '<text x="160" y="160" class="rt rTx2" text-anchor="middle" font-size="9">RPM</text>';
  s += '<text x="160" y="206" class="rt rTx2" text-anchor="middle" font-size="7.5">PEAK</text><text id="r1Peak" x="160" y="222" class="rn rTx" text-anchor="middle" font-size="14">0</text>';
  const col = (x, rows) => rows.map((r, i) => {
    const y = [26, 102, 178][i];
    return '<text x="' + x + '" y="' + y + '" class="rt rLbl" text-anchor="middle" font-size="9.5">' + r[0] + '</text><text id="' + r[1] + '" x="' + x + '" y="' + (y + 31) + '" class="rn rTx" text-anchor="middle" font-size="17">--</text><rect x="' + (x - 22) + '" y="' + (y + 43) + '" width="44" height="1" class="rLine"/>';
  }).join("");
  s += col(25, [["TPS %", "r1Tps"], ["AFR", "r1Afr"], ["ECT °C", "r1Ect"]]) + col(296, [["INJ ms", "r1Inj"], ["IGN °", "r1Ign"], ["BAT V", "r1Bat"]]);
  return s;
}
function renderR1(L) {
  const ok = !!L, rpm = ok ? L.rpm : 0, sp = rSpeed(L);
  rAttr("r1Needle", "transform", "translate(160 120) rotate(" + r1Ang(rpm).toFixed(1) + ")");
  rTxt("r1Spd", sp != null ? String(Math.round(sp)) : "--");
  rTxt("r1Rpm", zRpmTxt(rpm));
  rE("r1Rpm").el.style.fill = ok ? rRpmCol(rpm) : "";
  if (rpm > r1Peak) r1Peak = rpm;
  rTxt("r1Peak", zRpmTxt(r1Peak)); rE("r1Peak").el.style.fill = r1Peak >= R_RED ? "#ff2a3a" : "";
  const hot = rEctHot(L), ect = ok ? (isNum(L.ect) ? L.ect : L.eot) : null;
  rTxt("r1Tps", ok ? String(Math.round(tpsShown(L))) : "--");
  rTxt("r1Afr", ok && L.af > 1 ? fx(L.af, 1) : "--"); rE("r1Afr").el.style.fill = ok ? rAfrCol(L.af) : "";
  rTxt("r1Ect", ok ? String(Math.round(ect)) : "--"); rE("r1Ect").el.style.fill = hot ? "#ff2a3a" : "";
  rTxt("r1Inj", ok ? rInj(L.inj) : "--");
  rTxt("r1Ign", ok ? fx(L.spk, 1) : "--");
  rTxt("r1Bat", ok ? fx(L.bat, 1) : "--");
}

/* ---------- R2 (รหัส r3) : A/F ครึ่งวง ---------- */
const R3C = { cx: 143.97, cy: 157.02 };                                                                                                    // = จุดกลางของเกจ (159.97 , 174.47) x 0.9
const R3Z = [[180, 227.4, "#ff1a26", "หนา"], [227.4, 260.5, "#ffa30d", "กำลังดี"], [260.5, 309.2, "#18d84a", "สมบูรณ์ / เหมาะสม"], [309.2, 360, "#2b8cf0", "บาง"]];   // มุมบนจอ
const R3MAP = [[10, 180], [12.5, 132.6], [13, 99.5], [16, 50.8], [20, 0]];                                                                                                // A/F -> มุมครึ่งวง (180 = ซ้าย , 0 = ขวา)
function r3Deg(af) {
  const a = clamp(af, 10, 20);
  for (let i = 1; i < R3MAP.length; i++) if (a <= R3MAP[i][0]) { const A = R3MAP[i - 1], B = R3MAP[i], t = (a - A[0]) / (B[0] - A[0]); return A[1] + (B[1] - A[1]) * t; }
  return 0;
}
function buildR3() {
  const { cx, cy } = R3C, g = 0.9;
  let s = '<defs>' + RCHECK + '<filter id="r3glow" filterUnits="userSpaceOnUse" x="0" y="0" width="288" height="216"><feGaussianBlur stdDeviation="2.2" result="b"/><feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>';
  s += '<rect width="288" height="23" class="r2Top"/>';
  s += '<g class="rIco" transform="translate(126 5)" fill="none" stroke-width="1.5"><rect x="0" y="3" width="16" height="9" rx="2"/><path d="M4 1.4v1.6M12 1.4v1.6M4 7.5h3M10 7.5h3M11.5 6v3"/></g>';
  s += '<text id="r3Bat" x="146" y="17" class="rt rTx" font-size="13">-- V</text>';
  s += '<g class="rIco" transform="translate(196 3)" fill="none" stroke-width="1.5"><path d="M5 13V3a1.8 1.8 0 013.6 0v10a3.6 3.6 0 11-3.6 0z"/><path d="M11 4h3M11 7h2"/></g>';
  s += '<text id="r3Ect" x="216" y="17" class="rt rTx" font-size="13" text-anchor="start">-- °C</text>';
  R3Z.forEach(z => {
    s += '<path d="' + rRing(cx, cy, 86, 111, z[0] + g, z[1] - g) + '" fill="' + z[2] + '"/>';
    s += '<path d="' + rArc(cx, cy, 113.6, z[0] + g, z[1] - g) + '" stroke="' + z[2] + '" stroke-width="1.4" fill="none"/>';
    const mid = (z[0] + z[1]) / 2, th = 360 - mid, p = rPt(cx, cy, 98.5, mid);
    s += '<text transform="translate(' + r1f(p[0]) + " " + r1f(p[1]) + ") rotate(" + (90 - th).toFixed(1) + ')" text-anchor="middle" dy="3" font-size="' + (z[3].length > 8 ? 8.2 : 10.5) + '" font-weight="800" fill="#000" fill-opacity=".42">' + z[3] + '</text>';
  });
  [[10, "10.0"], [12, "12.0"], [12.5, "12.5"], [13, "13.0"], [14.7, "14.7"], [16, "16.0"], [18, "18.0"], [20, "20.0"]].forEach(l => {
    const m = r3Deg(l[0]), p = rPt(cx, cy, 124, 360 - m), end = l[0] === 10 || l[0] === 20;
    s += '<text x="' + r1f(end ? (l[0] === 10 ? cx - 113 : cx + 113) : p[0]) + '" y="' + r1f(end ? cy + 12 : p[1] + 3.4) + '" class="rt rTx" text-anchor="middle" font-size="9.5">' + l[1] + '</text>';
  });
  s += '<g id="r3Ptr" style="display:none" transform="rotate(270 ' + cx + " " + cy + ')"><line x1="' + (cx + 86.1) + '" y1="' + cy + '" x2="' + (cx + 111.5) + '" y2="' + cy + '" class="r3PtrO" stroke-width="5.4" stroke-linecap="round"/><line x1="' + (cx + 86.1) + '" y1="' + cy + '" x2="' + (cx + 111.5) + '" y2="' + cy + '" class="r3PtrI" stroke-width="3.1" stroke-linecap="round" filter="url(#r3glow)"/></g>';
  s += '<text id="r3Af" x="144" y="147" class="rt rTx" text-anchor="middle" font-size="62">--</text>';
  s += '<text x="144" y="166" class="rt rTx2" text-anchor="middle" font-size="12.5">อัตราส่วน A/F</text>';
  const card = (x, w, th, en, id, unit) =>
    '<rect x="' + x + '" y="174" width="' + w + '" height="35" rx="6" class="rCard"/><text x="' + (x + 7) + '" y="186" class="rt rTx2" font-size="8">' + th + '</text><text x="' + (x + w - 7) + '" y="186" class="rt rTx2" text-anchor="end" font-size="7">' + en + '</text>' +
    '<text id="' + id + '" x="' + (x + 7) + '" y="204" class="rt rTx" font-size="19">--</text>' + (unit ? '<text id="' + id + 'U" x="' + (x + 56) + '" y="204" class="rt rTx2" font-size="9">' + unit + '</text>' : "");
  s += card(7, 88, "องศาลิ้นเร่ง", "TPS", "r3Tps") + card(100, 88, "รอบเครื่องยนต์", "RPM", "r3Rpm") + card(192.5, 88, "ค่าหัวฉีด", "INJECTOR", "r3Inj", "ms");
  return s;
}
function renderR3(L) {
  const ok = !!L, af = ok ? L.af : 0, has = ok && af > 1, now = new Date();
  const ptr = rE("r3Ptr").el;
  if (ptr) { const d = has ? "" : "none"; if (ptr.style.display !== d) ptr.style.display = d; if (has) rAttr("r3Ptr", "transform", "rotate(" + (360 - r3Deg(af)).toFixed(1) + " " + R3C.cx + " " + R3C.cy + ")"); }
  rTxt("r3Af", has ? fx(af, 1) : "--");
  rTxt("r3Bat", ok ? fx(L.bat, 1) + " V" : "-- V");
  const ect = ok ? (isNum(L.ect) ? L.ect : L.eot) : null, hot = rEctHot(L);
  rTxt("r3Ect", ok ? Math.round(ect) + " °C" : "-- °C"); rE("r3Ect").el.style.fill = hot ? "#ff2a3a" : "";
  rTxt("r3Tps", ok ? Math.round(tpsShown(L)) + "%" : "--");
  rTxt("r3Rpm", ok ? zRpmTxt(L.rpm) : "--"); rE("r3Rpm").el.style.fill = ok ? rRpmCol(L.rpm) : "";
  rTxt("r3Inj", ok ? rInj(L.inj) : "--");
}

/* ---------- R3 (รหัส r4) : DRAG จับเวลาแข่ง (ตรรกะจับเวลาอยู่ที่เกจ แอปแสดงผล + สั่ง ARM) ---------- */
const R4_STAT = [["รอสัญญาณ GPS…", "#ffae05"], ["แตะ = ARM พร้อมออกตัว", ""], ["พร้อม · ออกตัวได้เลย", "#2cf58a"], ["กำลังวิ่ง", "#ff4646"], ["จบรอบ · แตะ = รอบใหม่", "#2cf58a"]];
function buildR4() {
  let s = '<rect width="320" height="24" class="r2Top"/>';
  s += '<text x="8" y="18" class="rt rLbl" font-size="15">DRAG</text><text id="r4Stat" x="147" y="17" class="rt rTx" text-anchor="middle" font-size="12.5">--</text>';
  s += '<text x="246" y="18" class="rt rTx2" font-size="10">GPS</text><circle id="r4Dot" cx="240" cy="12" r="4" fill="#ff3c3c"/><text id="r4Sat" x="312" y="18" class="rt rTx2" text-anchor="end" font-size="11">--</text>';
  s += '<rect x="6" y="28" width="308" height="94" rx="14" class="rCard"/><rect x="122" y="36" width="1" height="78" class="rLine"/>';
  s += '<text x="14" y="43" class="rt rLbl" font-size="9.5">SPEED</text><text x="52" y="43" class="rt rTx2" font-size="9.5">km/h</text><text x="132" y="43" class="rt rLbl" font-size="9.5">TIME</text><text x="160" y="43" class="rt rTx2" font-size="9.5">s</text>';
  s += '<text id="r4Spd" x="114" y="98" class="rt rTx" text-anchor="end" font-size="45">--</text><text id="r4Time" x="308" y="98" class="rt rTx" text-anchor="end" font-size="60">0.00</text>';
  s += '<text x="14" y="117" class="rt rTx2" font-size="8.5">MAX</text><text id="r4Max" x="64" y="117" class="rt rLbl" text-anchor="end" font-size="12">--</text><text x="67" y="117" class="rt rTx2" font-size="8.5">km/h</text>';
  s += '<text x="132" y="117" class="rt rTx2" font-size="8.5">BEST</text><text id="r4Best" x="288" y="117" class="rt rTx" text-anchor="end" font-size="12">--.--</text><text x="293" y="117" class="rt rTx2" font-size="8.5">s</text>';
  s += '<rect x="6" y="126" width="308" height="36" rx="10" class="rCard"/>';
  s += '<text id="r4Lb" x="12" y="146" class="rt rLbl" font-size="12">ระยะ</text><text id="r4Dist" x="138" y="151" class="rt rTx" text-anchor="end" font-size="17">0</text><text id="r4Un" x="142" y="146" class="rt rTx2" font-size="12">m</text>';
  s += '<rect x="198" y="138" width="108" height="10" rx="5" class="rLine" opacity=".35"/><rect id="r4Bar" x="198" y="138" width="0" height="10" rx="5" fill="#2da0ff"/><rect x="251.4" y="135" width="1.2" height="16" class="rTx2"/>';
  s += '<text x="198" y="159" class="rt rTx2" font-size="7">0</text><text x="252" y="159" class="rt rTx2" text-anchor="middle" font-size="7">201</text><text x="306" y="159" class="rt rTx2" text-anchor="end" font-size="7">402 m</text>';
  [[6, "0-60", "km/h"], [84, "0-100", "km/h"], [162, "201 m", "1/8 mile"], [240, "402 m", "1/4 mile"]].forEach((c, i) => {
    s += '<rect x="' + c[0] + '" y="166" width="74" height="70" rx="12" class="rCard"/><text x="' + (c[0] + 8) + '" y="181" class="rt rLbl" font-size="11">' + c[1] + '</text>';
    s += '<text id="r4S' + i + '" x="' + (c[0] + 8) + '" y="209" class="rt rTx" font-size="17">--.--</text><text x="' + (c[0] + 64) + '" y="209" class="rt rTx2" font-size="10">s</text><text x="' + (c[0] + 8) + '" y="229" class="rt rTx2" font-size="8.5">' + c[2] + '</text>';
  });
  s += '<rect x="0" y="0" width="320" height="240" fill="transparent" id="r4Hit"/>';
  return s;
}
function renderR4(L) {
  const dg = L && L.dg, btn = $("#rDg");
  const st = dg ? dg[0] : 0, gps = dg ? dg[1] === 1 : false, el = dg ? dg[2] : 0, dist = dg ? dg[3] : 0, res = dg ? dg.slice(4, 8) : [-1, -1, -1, -1], trap = dg ? dg[8] : -1, best = dg ? dg[9] : -1;
  const sidx = (st === 0 && !gps) ? 0 : st + 1, sp = rSpeed(L), grn = "#18c45a";
  const stat = dg ? R4_STAT[sidx] : ["ต้องอัปเดตเฟิร์มแวร์เกจ", "#ffae05"];
  rTxt("r4Stat", stat[0]); rE("r4Stat").el.style.fill = stat[1];
  rAttr("r4Dot", "fill", gps ? "#2cf564" : (S.link === "on" ? "#ffae05" : "#ff3c3c"));
  rTxt("r4Sat", S.st && S.st.gsat != null && S.st.gok ? String(S.st.gsat) : "--");
  rTxt("r4Spd", sp != null ? String(Math.round(sp)) : "--");
  rTxt("r4Max", PK.spd >= 0.5 ? String(Math.round(PK.spd)) : "--");     // MAX ความเร็วของเกจ (g_dgMax)
  rTxt("r4Time", (el >= 100 ? el.toFixed(0) : el.toFixed(2))); rE("r4Time").el.style.fill = st === 3 && res[3] >= 0 ? grn : (st === 0 || st === 1 ? "var(--rtx2)" : "");
  const f2 = v => v >= 100 ? v.toFixed(0) : v >= 0 ? v.toFixed(2) : "--.--";               // เหมือน dgNum ของเกจ : >= 100 วินาทีไม่มีทศนิยม
  rTxt("r4Best", f2(best));
  const done = st === 3 && trap > 0;
  rTxt("r4Lb", done ? "ท้ายระยะ" : "ระยะ"); rTxt("r4Dist", String(Math.round(done ? trap : dist))); rTxt("r4Un", done ? "km/h" : "m");
  for (let i = 0; i < 4; i++) { rTxt("r4S" + i, f2(res[i])); rE("r4S" + i).el.style.fill = res[i] >= 0 ? grn : "var(--rtx2)"; }
  const fr = Math.min(1, Math.max(0, (st === 3 && res[3] >= 0 ? 402.336 : dist) / 402.336));
  rAttr("r4Bar", "width", (108 * fr).toFixed(1)); rAttr("r4Bar", "fill", st === 3 && res[3] >= 0 ? grn : "#2da0ff");
  if (btn) { btn.textContent = st === 0 ? "ARM" : st === 3 ? "ล้างผล" : "ยกเลิก"; btn.disabled = !dg || (st === 0 && !gps); btn.classList.toggle("grn", st === 0 || st === 1); btn.classList.toggle("red", st === 2); }
}

/* ---------- ควบคุมแท็บ / วาดหน้า ---------- */
function rBuild(t) {
  if (RP.built[t]) return;
  const svg = document.getElementById("rSvg-" + t); if (!svg) return;
  svg.innerHTML = t === "r1" ? buildR1() : t === "r3" ? buildR3() : t === "r4" ? buildR4() : buildZ(t);
  RP.built[t] = true;
}
function setRTab(t) {
  if (!RTABS.includes(t)) t = "r1";
  if (t === "r1" && RP.tab !== "r1") { const L0 = live(); r1Peak = L0 ? L0.rpm : 0; }   // เกจรีเซ็ตรอบพีคตอนเข้าหน้า R1
  RP.tab = t; LS.set("nat.rtab", t); rBuild(t);
  $$("#rSide .sb").forEach(b => b.classList.toggle("on", b.dataset.r === t));
  $$(".rsvg").forEach(v => v.classList.toggle("on", v.id === "rSvg-" + t));
  $("#rDg").classList.toggle("hide", t !== "r4");
  S.dirty = true;
}
function renderRpages() {
  const L = live();
  if (RP.tab === "r1") renderR1(L); else if (RP.tab === "r3") renderR3(L); else if (RP.tab === "r4") renderR4(S.live && nowMs() - S.liveT < 2500 ? S.live : null); else renderZ(RP.tab, L);
}
function initRpages() {
  $$("#rSide .sb").forEach(b => b.onclick = () => setRTab(b.dataset.r));
  $("#rGo").onclick = () => { if (S.link !== "on") return toast("ยังไม่ได้เชื่อมต่อเกจ"); send("G " + R_GAUGE_PAGE[RP.tab]); toast("สั่งเกจเด้งไปหน้า " + ((RNAME[RP.tab]) || RP.tab.toUpperCase())); };
  $("#rDg").onclick = () => { if (S.link !== "on") return toast("ยังไม่ได้เชื่อมต่อเกจ"); send("D"); };
  setRTab(QS.get("r") || LS.get("nat.rtab") || "r1");
}
