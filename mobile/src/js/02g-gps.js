/* ============================================================
   หน้า GPS : ความเร็ว GPS ใหญ่ + MAX/เฉลี่ย/ระยะทริป/เวลา + กราฟ 60 วินาที + ดาวเทียม
   เลือกแหล่งความเร็ว (อัตโนมัติ/ECU/มือถือ/โมดูล) + สถานะโมดูล NEO-6M ที่เกจ + GPS มือถือ
   ค่าจาก : S.st (gok gfx gsat spd) , S.live.gs (ความเร็วจากโมดูล) , S.gps (มือถือ) , GPSX (สถิติ — 01-core.js)
   ============================================================ */
function gpsSeenNew() { LS.set("nat.gpsSeen", "1"); const e = document.getElementById("gpsNew"); if (e) e.style.display = "none"; }
function gpsFmtTime(s) { s = Math.floor(s); const h = Math.floor(s / 3600), m = Math.floor(s / 60 % 60), x = s % 60; return h ? h + ":" + pad2(m) + ":" + pad2(x) : Math.floor(s / 60) + ":" + pad2(x); }
function gpsGraph(svg, hist) {
  const W = 520, H = 150, n = hist.length;
  if (n < 2) { if (svg._h !== "") { svg.innerHTML = ""; svg._h = ""; } return; }
  const top = Math.max(60, Math.ceil(Math.max.apply(null, hist) / 20) * 20), X = i => (W - (n - 1 - i) * (W / 59)), Y = v => H - 6 - (v / top) * (H - 14);
  let d = ""; hist.forEach((v, i) => { d += (i ? "L" : "M") + X(i).toFixed(1) + " " + Y(v).toFixed(1); });
  const x0 = X(0).toFixed(1), h = '<defs><linearGradient id="gpFill" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#37dbff" stop-opacity=".45"/><stop offset="1" stop-color="#37dbff" stop-opacity="0"/></linearGradient></defs>' +
    '<path d="' + d + "L" + W + " " + H + "L" + x0 + " " + H + 'Z" fill="url(#gpFill)"/><path d="' + d + '" fill="none" stroke="#37dbff" stroke-width="3" stroke-linejoin="round" vector-effect="non-scaling-stroke"/>';
  if (svg._h !== h) { svg.innerHTML = h; svg._h = h; }
}
function renderGps() {
  const st = S.st || {}, L = S.live, on = S.link === "on" && !!L && nowMs() - S.liveT < 2500;
  const src = st.spd || 0, gok = !!st.gok, gfx = !!st.gfx, sats = gok ? (st.gsat || 0) : 0;
  const phOk = (S.gps.state === "ok") && S.gps.kmh != null && nowMs() - S.gps.t < 3500;
  const gs = on && L.gs != null ? L.gs : null;
  const useMod = src === 3 || (src === 0 && gfx), usePh = src === 2 || (src === 0 && !gfx && phOk), useEcu = src === 1 || (src === 0 && !gfx && !phOk);
  // หัว
  const pill = $("#gpPill"), pc = gfx ? "ok" : (gok ? "wait" : (phOk ? "ok" : "bad"));
  pill.className = "gppill " + pc;
  put("gpPillT", gfx ? "ล็อกแล้ว · " + sats + " ดาว" : gok ? "กำลังหาดาว… " + sats + " ดาว" : phOk ? "GPS มือถือใช้งานได้" : "ไม่พบสัญญาณ GPS");
  // ความเร็ว
  const g = gpsKmh();
  put("gpSpd", g != null ? String(Math.round(g)) : "--");
  put("gpTag", useMod ? "โมดูล GPS" : usePh ? "GPS มือถือ" : useEcu ? "ECU" : "--");
  put("gpMax", GPSX.max >= 0.5 ? String(Math.round(GPSX.max)) : "--");
  const avg = GPSX.avg != null ? GPSX.avg : (GPSX.time > 5 ? GPSX.dist / GPSX.time * 3600 : null);
  put("gpAvg", avg != null ? String(Math.round(avg)) : "--");
  put("gpDist", GPSX.dist.toFixed(1)); put("gpTime", gpsFmtTime(GPSX.time));
  gpsGraph($("#gpGraph"), GPSX.hist);
  // ดาวเทียม
  const box = $("#gpSats");
  if (!box._b) { box._b = 1; box.innerHTML = Array.from({ length: 12 }, (_, i) => '<i id="gsat' + i + '"></i>').join(""); }
  for (let i = 0; i < 12; i++) { const e = document.getElementById("gsat" + i), v = i < sats; if (e._v !== v) { e._v = v; e.classList.toggle("on", v); } }
  const chip = (id, v) => { const e = document.getElementById(id); if (e._v !== v) { e._v = v; e.classList.toggle("on", v); } };
  chip("gcFound", gok); chip("gcSearch", gok && (sats > 0 || gfx)); chip("gcLock", gfx);
  // แหล่งความเร็ว
  $$("#gpSrc button").forEach(b => { const v = +b.dataset.v === src; if (b._v !== v) { b._v = v; b.classList.toggle("on", v); } });
  // โมดูล
  put("gmSt", gfx ? "ล็อกแล้ว" : gok ? "กำลังหาดาว…" : "ไม่พบโมดูล", gfx ? "#2cf53a" : gok ? "#ffd400" : "#ff3b3b");
  put("gmSpd", gs != null ? String(gs) : "--");
  const mu = $("#gmUse"), mt = useMod ? "ใช้อยู่" : "สำรอง"; put("gmUse", mt); mu.classList.toggle("on", useMod);
  // มือถือ
  put("gpSt", phOk ? "ทำงาน" : (GPSTXT[S.gps.state] || "--"), phOk ? "#2cf53a" : "#ffd400");
  put("gpAcc", phOk && S.gps.acc ? "± " + Math.round(S.gps.acc) + " m" : "--");
  put("gpPhSpd", phOk ? String(Math.round(S.gps.kmh)) : "--");
}
function initGps() {
  if (LS.get("nat.gpsSeen")) { const e = document.getElementById("gpsNew"); if (e) e.style.display = "none"; }
  $("#gpSrc").onclick = e => { const b = e.target.closest("button"); if (!b) return; if (S.link !== "on") return toast("ยังไม่ได้เชื่อมต่อเกจ"); gset("spd", +b.dataset.v); };
  $("#gpReset").onclick = () => { gpsxReset(true); toast("รีเซ็ต MAX / ระยะทริปแล้ว (เกจล้าง MAX ที่หน้า R3 ด้วย)"); };
}
