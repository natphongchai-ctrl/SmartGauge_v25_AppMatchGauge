/* ============================================================
   เปลี่ยนชื่อ / รหัสผ่าน Wi-Fi ของเกจ (ตั้งค่า > เปลี่ยนชื่อ / รหัส Wi-Fi ของเกจ)
   คุยกับเกจที่ http://<ip>/wifi/*  (info / set / reset) ; เกจเก็บลง flash แล้วรีสตาร์ท Wi-Fi ของตัวเอง
   หมายเหตุ: ไฟล์นี้ถูกรวมหลัง 03-pages.js ที่เรียก initWifiPane() ตอนโหลด -> ห้ามมีตัวแปร const/let ระดับบนสุดในไฟล์นี้
   ============================================================ */
function wlMsg(t, cls) { const m = $("#wlMsg"); m.textContent = t; m.className = "fpmsg" + (cls ? " " + cls : ""); }
function wlBytes(s) { try { return new TextEncoder().encode(s).length; } catch (e) { return unescape(encodeURIComponent(s)).length; } }
function wlCheck() {
  const ss = $("#wlSsid").value.trim(), p1 = $("#wlPass").value, p2 = $("#wlPass2").value, old = $("#wlOld").value;
  const ok = ss.length > 0 && wlBytes(ss) <= 32 && /^[\x20-\x7e]{8,63}$/.test(p1) && p1 === p2 && old.length > 0;
  $("#wlSave").disabled = !ok; $("#wlReset").disabled = !old.length;
  return ok;
}
function wlErr(code) {
  const m = { "WRONG PASSWORD": "รหัสผ่านปัจจุบันไม่ถูกต้อง", "BAD SSID (1-32 BYTES)": "ชื่อ Wi-Fi ไม่ถูกต้อง (ต้องยาว 1–32 ไบต์)", "BAD PASSWORD (8-63 CHARS)": "รหัสผ่านใหม่ไม่ถูกต้อง (ต้อง 8–63 ตัว ใช้ตัวอังกฤษ/เลข/สัญลักษณ์)", "BUSY": "เกจกำลังรีสตาร์ท Wi-Fi อยู่ ลองใหม่อีกครั้ง" };
  return m[code] || (code && code.indexOf("BUSY") === 0 ? "เกจกำลังแฟลช ECU อยู่ ลองใหม่ภายหลัง" : code || "ไม่สำเร็จ");
}
async function wlPost(path, body) {
  const ac = new AbortController(), t = setTimeout(() => ac.abort(), 6000);
  try {
    const r = await fetch(fpBase() + path, { method: "POST", headers: { "Content-Type": "application/x-www-form-urlencoded" }, body: body, signal: ac.signal });
    return await r.json();
  } finally { clearTimeout(t); }
}
function wlDone(newName) {
  if (newName) { cfg.wifiName = newName; saveCfg(); }
  ["#wlPass", "#wlPass2", "#wlOld"].forEach(i => $(i).value = "");
  $("#wlSave").disabled = $("#wlReset").disabled = true;
  wlMsg("บันทึกแล้ว — เกจกำลังรีสตาร์ท Wi-Fi ในอีก 2–3 วินาที มือถือจะหลุดจากเกจ\nให้ไปที่ตั้งค่า Wi-Fi ของมือถือ แล้วต่อ " + (newName ? "ชื่อ \"" + newName + "\" ด้วยรหัสผ่านใหม่" : "ชื่อและรหัสผ่านเดิมจากโรงงาน (ตาม config.h)") + " (เลือก \"คงการเชื่อมต่อไว้\") จากนั้นเปิดแอปอีกครั้ง", "okk");
  $("#wlMsg").style.whiteSpace = "pre-line";
}
async function wlOpen(on) {
  if (!on) return;
  $("#wlMsg").style.whiteSpace = ""; wlMsg('เมื่อกด "บันทึก" เกจจะรีสตาร์ท Wi-Fi และมือถือจะหลุด ให้ไปต่อ Wi-Fi ชื่อใหม่ในตั้งค่าของมือถือ แล้วเปิดแอปอีกครั้ง');
  $("#wlSsid").value = (S.st && S.st.ssid) || cfg.wifiName || "";
  wlCheck();
  try { const r = await fpJson("/wifi/info"); $("#wlTop").textContent = "Wi-Fi ปัจจุบันของเกจ: " + r.ssid; if (!$("#wlSsid").value) $("#wlSsid").value = r.ssid; }
  catch (e) { $("#wlTop").textContent = "เชื่อมต่อเกจไม่ได้ — ต่อ Wi-Fi ของเกจก่อน (ถ้าเฟิร์มแวร์เกจเป็นรุ่นเก่า ต้องอัปโหลดเฟิร์มแวร์ใหม่ก่อน)"; }
}
function initWifiPane() {
  ["#wlSsid", "#wlPass", "#wlPass2", "#wlOld"].forEach(i => $(i).addEventListener("input", wlCheck));
  $("#wlShow").onclick = () => {
    const on = !$("#wlShow").classList.contains("on"); $("#wlShow").classList.toggle("on", on);
    ["#wlPass", "#wlPass2", "#wlOld"].forEach(i => $(i).type = on ? "text" : "password");
  };
  $("#wlSave").onclick = async () => {
    if (!wlCheck()) return;
    const ss = $("#wlSsid").value.trim(), p1 = $("#wlPass").value, old = $("#wlOld").value;
    if (!(await confirmBox("เปลี่ยนชื่อ Wi-Fi เป็น \"" + ss + "\" และตั้งรหัสผ่านใหม่? มือถือจะหลุดจากเกจทันที ต้องต่อชื่อใหม่เอง", "บันทึก"))) return;
    $("#wlSave").disabled = true; wlMsg("กำลังส่งไปเกจ…");
    try {
      const r = await wlPost("/wifi/set", "ssid=" + encodeURIComponent(ss) + "&pass=" + encodeURIComponent(p1) + "&old=" + encodeURIComponent(old));
      if (r.ok) wlDone(ss); else { wlMsg("ไม่สำเร็จ: " + wlErr(r.err), "err"); wlCheck(); }
    } catch (e) { wlMsg("เชื่อมต่อเกจไม่ได้ — ตรวจว่าต่อ Wi-Fi ของเกจอยู่", "err"); wlCheck(); }
  };
  $("#wlReset").onclick = async () => {
    const old = $("#wlOld").value; if (!old) return;
    if (!(await confirmBox("กลับไปใช้ชื่อและรหัสผ่าน Wi-Fi เดิมจากโรงงาน (ค่าใน config.h ของเฟิร์มแวร์)? มือถือจะหลุดจากเกจ", "กลับเป็นค่าเดิม"))) return;
    wlMsg("กำลังส่งไปเกจ…");
    try {
      const r = await wlPost("/wifi/reset", "old=" + encodeURIComponent(old));
      if (r.ok) { cfg.wifiName = ""; saveCfg(); wlDone(""); } else { wlMsg("ไม่สำเร็จ: " + wlErr(r.err), "err"); wlCheck(); }
    } catch (e) { wlMsg("เชื่อมต่อเกจไม่ได้ — ตรวจว่าต่อ Wi-Fi ของเกจอยู่", "err"); wlCheck(); }
  };
}
