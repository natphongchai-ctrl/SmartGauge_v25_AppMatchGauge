/* ============================================================
   แฟลช ECU ผ่าน Wi-Fi — อยู่ในหน้าตั้งค่าของแอป (ไม่เด้งออกเบราว์เซอร์)
   คุยกับเกจที่ http://<ip>/flash/*  (status / info / upload / start / abort / ack)
   ============================================================ */
const FP = { info: null, st: null, busy: false, t: null, lastPhase: "", lastMsg: "" };
const fpBase = () => "http://" + host();
const fpAct = s => !!s && ["prep", "erase", "write", "finish"].includes(s.phase);
const fpHex = (v, n) => "0x" + Number(v).toString(16).toUpperCase().padStart(n || 4, "0");
const fpMs = ms => { ms = Math.max(0, Math.round(ms / 1000)); return pad2(Math.floor(ms / 60)) + ":" + pad2(ms % 60); };
async function fpJson(path, opt) {
  const ac = new AbortController(), t = setTimeout(() => ac.abort(), 5000);
  try { const r = await fetch(fpBase() + path, Object.assign({ signal: ac.signal }, opt || {})); return await r.json(); } finally { clearTimeout(t); }
}
function fpLog(t) { const l = $("#fpLog"); if (!l) return; l.textContent += new Date().toTimeString().slice(0, 8) + "  " + t + "\n"; l.scrollTop = l.scrollHeight; }
function fpUpd() {
  const act = fpAct(FP.st), i = FP.info, all = $$("#fpPane .fpck").every(c => c.checked), ok = !!(i && i.loaded && i.blocks > 0 && i.ok !== 0);
  const arm = FP.st ? (FP.st.arm | 0) : 0;
  $("#fpGo").disabled = !(all && ok && !act && !FP.busy && arm !== 1);
  $("#fpDry").disabled = !(ok && !act && !FP.busy && arm !== 1 && arm !== 2);
  $("#fpArm").disabled = !(all && ok && !act && !FP.busy && arm === 0);
  const am = $("#fpArmMsg"); am.style.display = arm ? "" : "none";
  am.textContent = arm === 1 ? "กำลังเตรียม ECU…" : arm === 2 ? "ECU พร้อมแล้ว (เตรียมไว้ " + FP.st.armSec + " วิ) — กด \"เริ่มแฟลชจริง\" ได้เลย ; ข้อมูลสดบนเกจหยุดชั่วคราว" : arm === 3 ? (FP.st.msg || "เตรียมไม่สำเร็จ — ปิดกุญแจ 10 วิ แล้วเปิดใหม่") : "";
  $("#fpUp").style.opacity = $("#fpGoCard").style.opacity = act ? .45 : 1;
}
function fpShowInfo(i) {
  FP.info = i; const ok = i && i.loaded;
  $("#fpFile").textContent = ok ? "ไฟล์ในเกจ: " + i.size.toLocaleString("en-US") + " ไบต์" + ((i.fid && i.fid !== "--") ? " · " + i.fid : "") : "ยังไม่มีไฟล์ในเกจ";
  fpUpd();
}
async function fpCalc() { try { fpShowInfo(await fpJson("/flash/info")); } catch (e) { $("#fpUpMsg").textContent = "เชื่อมต่อเกจไม่ได้"; } }
function fpRender(s) {
  FP.st = s; const act = fpAct(s), fin = ["done", "error", "abort"].includes(s.phase);
  $("#fpTop").textContent = (s.online ? "ECU ออนไลน์" : "ECU ไม่ได้ต่อ") + " · ID " + s.ecuId + " · แบต " + (s.bat > 0 ? s.bat.toFixed(1) + " V" : "--") + " · " + (s.dry && act ? "โหมดซ้อม" : "เกจพร้อม");
  const ph = $("#fpPhase"); ph.textContent = s.phase.toUpperCase() + (s.dry && s.phase !== "idle" ? " (DRY)" : ""); ph.className = "fpchip " + s.phase;
  $("#fpPct").textContent = s.pct; $("#fpFill").style.width = s.pct + "%";
  $("#fpBlk").textContent = s.blocks ? s.done + " / " + s.blocks : "--";
  $("#fpAddr").textContent = s.cur ? fpHex(s.cur, 5) : "--";
  const eta = s.done > 3 && s.blocks > s.done ? (s.ms / s.done) * (s.blocks - s.done) : 0;
  $("#fpTime").textContent = (act || fin) ? fpMs(s.ms) + (act && s.phase === "write" && eta ? "  /  เหลือ ~" + fpMs(eta) : "") : "--";
  $("#fpRetry").textContent = s.retry; $("#fpSt").textContent = s.ecuSt === 255 ? "--" : fpHex(s.ecuSt, 2);
  const m = $("#fpMsg"); m.textContent = s.msg || (act ? "…" : "พร้อม"); m.className = "fpmsg" + (s.phase === "error" || s.phase === "abort" ? " err" : s.phase === "done" ? " okk" : "");
  $("#fpAbort").classList.toggle("hide", !(act && s.phase === "prep")); $("#fpAck").classList.toggle("hide", !fin);
  if (s.phase !== FP.lastPhase) { fpLog("[" + s.phase + "] " + s.msg); FP.lastPhase = s.phase; FP.lastMsg = s.msg; if (s.phase === "idle" || fin) fpCalc(); }
  else if (s.msg !== FP.lastMsg && act) { FP.lastMsg = s.msg; fpLog(s.msg); }
  if (s.loaded && !FP.info) fpShowInfo({ loaded: 1, ok: 1, size: s.size, blocks: s.blocks, fid: s.fid });
  fpUpd();
}
async function fpPoll() {
  clearTimeout(FP.t); const pane = $("#fpPane"); if (!pane || pane.style.display === "none" || S.page !== "settings") { FP.t = 0; return; }   // ออกจากหน้านี้แล้ว หยุดถาม
  let act = false;
  try { const s = await fpJson("/flash/status"); fpRender(s); act = fpAct(s); }
  catch (e) { $("#fpTop").textContent = "เชื่อมต่อเกจไม่ได้ — ต่อ Wi-Fi NAT-GAUGE แล้วหน้านี้จะต่อให้เอง"; }
  FP.t = setTimeout(fpPoll, (act || (FP.st && FP.st.arm)) ? 700 : 1500);
}
function fpOpen(on) { if (on) { FP.info = null; fpUpd(); fpCalc(); fpPoll(); } else clearTimeout(FP.t); }
async function fpStart(dry) {
  if (!dry && !(await confirmBox("ยืนยันแฟลชจริงลงกล่อง ECU? ห้ามปิดกุญแจ/ถอดสายจนกว่าจะเสร็จ", "แฟลชเลย"))) return;
  FP.busy = true; fpUpd(); $("#fpErr").classList.add("hide");
  try {
    const r = await fpJson("/flash/start", { method: "POST", headers: { "Content-Type": "application/x-www-form-urlencoded" }, body: "confirm=FLASH&dry=" + (dry ? 1 : 0) });
    if (!r.ok) { $("#fpErr").textContent = "เริ่มไม่ได้: " + r.err; $("#fpErr").classList.remove("hide"); } else fpLog(dry ? "เริ่มซ้อม (ไม่ส่งเข้า ECU)" : "เริ่มแฟลชจริง");
  } catch (e) { $("#fpErr").textContent = "เชื่อมต่อเกจไม่ได้"; $("#fpErr").classList.remove("hide"); }
  FP.busy = false; fpPoll();
}
function fpUpload(f) {
  if (!f) return;
  if (f.size > 524288) { $("#fpUpMsg").textContent = "ไฟล์ใหญ่เกิน 512 KB"; return; }
  $("#fpLbl").textContent = f.name + "  (" + f.size.toLocaleString("en-US") + " ไบต์)";
  const fd = new FormData(); fd.append("file", f, "flash.bin");
  const x = new XMLHttpRequest(); x.open("POST", fpBase() + "/flash/upload");
  $("#fpUpBar").classList.remove("hide"); $("#fpUpFill").style.width = "0";
  x.upload.onprogress = e => { if (e.lengthComputable) $("#fpUpFill").style.width = (e.loaded * 100 / e.total) + "%"; };
  x.onload = async () => { let r = {}; try { r = JSON.parse(x.responseText); } catch (e) {}
    $("#fpUpMsg").textContent = r.ok ? "อัปโหลดสำเร็จ" : "อัปโหลดไม่สำเร็จ: " + (r.err || x.status); if (r.ok) { fpLog("อัปโหลดไฟล์ " + f.name); await fpCalc(); } };
  x.onerror = () => { $("#fpUpMsg").textContent = "เชื่อมต่อเกจไม่ได้ / การเชื่อมต่อขาดระหว่างอัปโหลด"; };
  $("#fpUpMsg").textContent = "กำลังอัปโหลด…"; x.send(fd);
}
async function fpArm() {
  if (!(await confirmBox("เตรียม ECU ล่วงหน้า? ECU จะเข้าโหมดโปรแกรมและข้อมูลสดบนเกจหยุด ต้องกด 'เริ่มแฟลชจริง' ต่อภายใน ~90 วินาที (ถ้าไม่ได้แฟลชต้องปิดกุญแจ 10 วินาทีแล้วเปิดใหม่)", "เตรียมเลย"))) return;
  FP.busy = true; fpUpd(); $("#fpErr").classList.add("hide");
  try {
    const r = await fpJson("/flash/arm", { method: "POST" });
    if (!r.ok) { $("#fpErr").textContent = "เตรียมไม่ได้: " + r.err; $("#fpErr").classList.remove("hide"); } else fpLog("เตรียม ECU ล่วงหน้า");
  } catch (e) { $("#fpErr").textContent = "เชื่อมต่อเกจไม่ได้"; $("#fpErr").classList.remove("hide"); }
  FP.busy = false; fpPoll();
}
function initFlashPane() {
  $("#fpArm").onclick = fpArm;
  $$("#fpPane .fpck").forEach(c => c.onchange = fpUpd);
  $("#fpFileIn").onchange = e => { fpUpload(e.target.files[0]); e.target.value = ""; };
  $("#fpGo").onclick = () => fpStart(false); $("#fpDry").onclick = () => fpStart(true);
  $("#fpAbort").onclick = async () => { try { await fpJson("/flash/abort", { method: "POST" }); fpLog("ขอยกเลิก"); } catch (e) {} };
  $("#fpAck").onclick = async () => { try { await fpJson("/flash/ack", { method: "POST" }); } catch (e) {} fpPoll(); };
}
