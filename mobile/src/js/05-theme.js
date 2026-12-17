/* ============================================================
   สีหน้าจอเกจ : ตั้งธีม / กำหนดสีเองได้จากมือถือเท่านั้น (เกจไม่มีเมนูปรับสี)
   5 กลุ่มหน้า x จานสี 12 บทบาท  ;  คำสั่งไปเกจ:
     T <กลุ่ม> <โหมด 0|1|2> <ธีม>   เลือก ดั้งเดิม / ธีมสำเร็จรูป / กำหนดเอง
     K <กลุ่ม> <บทบาท> <RGB565>     ตั้งสีทีละบทบาท (เกจเปลี่ยนเป็นกำหนดเองอัตโนมัติ)
     W                               บันทึกลง flash          G <หน้า>   สั่งเกจเด้งไปหน้านั้น
   ============================================================ */
const TH_ROLES = [["bg", "พื้นหลัง"], ["panel", "การ์ด / แถบ"], ["edge", "เส้นขอบรอง"], ["grid", "เส้นตาราง"], ["txt", "ตัวหนังสือหลัก"], ["dim", "ตัวหนังสือรอง"],
  ["frame", "กรอบ / สีเน้น"], ["label", "หัวข้อ / ฟ้า"], ["good", "สีปกติ (เขียว)"], ["warn", "สีเตือน (เหลือง)"], ["bad", "สีอันตราย (แดง)"], ["mag", "ม่วง / ชมพู"]];
const TH_GROUPS = [
  { n: "เกจหลัก", p: "HOME", pg: 0, img: true },
  { n: "เกจ R", p: "R1, R2, R3", pg: 17, img: true },
  { n: "เกจ R4–R11", p: "R4, R5, R6, R7, R8, R9, R10, R11", pg: 10, img: true },
  { n: "ข้อมูล", p: "GRID, DATA, DTC, SYS", pg: 1, img: false },
  { n: "ตั้งค่า", p: "ALERT, VEHICLE, DISPLAY, PHONE, QR", pg: 5, img: false }];
const H = a => a.map(h => parseInt(h.slice(1), 16));                       // "#rrggbb" -> เลข
const TH_ORIG = H(["#000000", "#141924", "#465268", "#222834", "#f5f8ff", "#a5b0c4", "#00a3fc", "#02f0fd", "#2af933", "#fdee03", "#fc0a20", "#fa0efc"]);
const TH_PRESETS = [
  ["แดงแข่ง", H(["#050000", "#1a0606", "#6a2a2a", "#2a1414", "#fff2f2", "#c9a0a0", "#ff2d2d", "#ff9a3c", "#3dff6b", "#ffd400", "#ff2d2d", "#ff5ab0"])],
  ["เขียวมาโทริกซ์", H(["#000a02", "#041a0a", "#1f6b34", "#0f2b18", "#d8ffe0", "#6fb585", "#2bd64a", "#b6ff4a", "#39ff14", "#e5ff00", "#ff3b30", "#4affd0"])],
  ["ส้มอำพัน", H(["#0a0500", "#1d1204", "#7a5410", "#2e1f08", "#fff3d6", "#c9a25a", "#ff9a00", "#ffd24a", "#7dff4a", "#ffe14a", "#ff3b30", "#ff6aa8"])],
  ["ม่วงนีออน", H(["#06020c", "#150c26", "#5b3b92", "#251a3d", "#f6eeff", "#b9a3da", "#a54dff", "#ff7be6", "#3dffa0", "#ffe14a", "#ff3b6b", "#ff7be6"])],
  ["ขาวคาร์บอน", H(["#0b0b0c", "#18191b", "#5a5e66", "#282a2d", "#ffffff", "#aaafb8", "#c9ced6", "#ffffff", "#46f07a", "#ffd24a", "#ff4d4d", "#b8a2ff"])],
  ["ฟ้าน้ำแข็ง", H(["#03080f", "#0c1a2b", "#35608f", "#152a42", "#eef6ff", "#9ab8d8", "#4cc9ff", "#8ce6ff", "#46f0b0", "#ffd24a", "#ff4d5e", "#b48cff"])]];
const TH = { g: null, sel: null, wT: 0 };                  // g[i] = {m, p, c:[12 สีเป็นเลข RGB888]}
const hex6 = n => "#" + (n & 0xffffff).toString(16).padStart(6, "0");
const to565 = n => { const r = n >> 16 & 255, g = n >> 8 & 255, b = n & 255; return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); };
const from565 = v => { const r = (v >> 11 & 31) * 255 / 31 | 0, g = (v >> 5 & 63) * 255 / 63 | 0, b = (v & 31) * 255 / 31 | 0; return (r << 16) | (g << 8) | b; };
function thLoad(o) {                                       // รับ {"t":"th","g":[{m,p,c:[RGB565 x12]} x5]} จากเกจ
  TH.g = o.g.map(x => ({ m: x.m, p: x.p, c: x.c.map(from565) }));
  if (typeof S !== "undefined" && S.page === "settings" && typeof setSub !== "undefined" && setSub === "theme" && !(document.activeElement && document.activeElement.type === "color")) thRender();
}
function thSaveSoon() { clearTimeout(TH.wT); TH.wT = setTimeout(() => send("W"), 900); }
function thSetMode(g, m, p) {
  const x = TH.g[g]; send("T " + g + " " + m + " " + p);
  x.m = m; if (m === 1) { x.p = p; x.c = TH_PRESETS[p][1].slice(); } else if (m === 0) x.c = TH_ORIG.slice();
  thSaveSoon();
}
function thSetRole(g, r, rgb) { const x = TH.g[g]; send("K " + g + " " + r + " " + to565(rgb)); x.m = 2; x.c[r] = rgb; thSaveSoon(); }
function thPreview(c) {
  const k = i => hex6(c[i]);
  const tile = (l, v, vc, fr) => '<div class="thTile" style="background:' + k(1) + ';border-color:' + fr + '"><i style="color:' + k(7) + '">' + l + '</i><b style="color:' + vc + '">' + v + "</b></div>";
  return '<div class="thMini" style="background:' + k(0) + ';border-color:' + k(6) + '"><div class="thBar" style="background:' + k(1) + ';border-color:' + k(2) + ';color:' + k(8) + '">● ONLINE<span style="color:' + k(5) + '">12.6V</span></div><div class="thGrid">' +
    tile("RPM", "6400", k(4), k(6)) + tile("ECT", "91", k(10), k(10)) + tile("AFR", "14.7", k(8), k(6)) + tile("BATT", "12.6", k(9), k(6)) + "</div></div>";
}
function thRender() {
  const pane = $("#thPane"); if (!pane) return;
  if (!TH.g) { pane.innerHTML = '<div class="note">' + (S.link === "on" ? "กำลังอ่านค่าธีมจากเกจ…" : "ยังไม่ได้เชื่อมต่อเกจ — ต่อ Wi-Fi NAT-GAUGE ก่อน") + "</div>"; return; }
  let h = "";
  if (TH.sel == null) {
    h += '<div class="opt"><div class="t">ใช้ธีมเดียวกันทุกกลุ่ม<small>แตะแล้วทุกหน้าเปลี่ยนพร้อมกัน</small></div></div><div class="thChips">' +
      '<button data-thall="0:0">ดั้งเดิม</button>' + TH_PRESETS.map((p, i) => '<button data-thall="1:' + i + '">' + p[0] + "</button>").join("") + "</div>";
    h += '<div class="opt"><div class="t">หรือตั้งแยกตามกลุ่มหน้า<small>แตะกลุ่มเพื่อเลือกธีม / กำหนดสีเอง</small></div></div>';
    h += TH_GROUPS.map((g, i) => {
      const x = TH.g[i], nm = x.m === 0 ? "ดั้งเดิม" : x.m === 1 ? TH_PRESETS[x.p][0] : "กำหนดเอง";
      return '<button class="srowbtn thRow" data-thg="' + i + '"><span class="t">' + g.n + "<small>" + g.p + " · " + nm + '</small></span><span class="thSw">' +
        [6, 7, 8, 10].map(j => '<i style="background:' + hex6(x.c[j]) + '"></i>').join("") + '</span><span class="ch" data-ic="chev"></span></button>';
    }).join("");
  } else {
    const i = TH.sel, g = TH_GROUPS[i], x = TH.g[i];
    h += '<button class="btn ghost sm thBack" data-thback="1">‹ กลับรายการกลุ่ม</button><div class="opt"><div class="t">' + g.n + "<small>" + g.p + "</small></div></div>" + thPreview(x.c);
    h += '<div class="thChips"><button data-thm="0:0" class="' + (x.m === 0 ? "on" : "") + '">ดั้งเดิม</button>' +
      TH_PRESETS.map((p, j) => '<button data-thm="1:' + j + '" class="' + (x.m === 1 && x.p === j ? "on" : "") + '">' + p[0] + "</button>").join("") + "</div>";
    if (g.img) h += '<div class="note">กลุ่มนี้ใช้ภาพพื้นหลังสำเร็จรูป สีพื้นหลังและกรอบที่อยู่ในภาพจะไม่เปลี่ยน (เปลี่ยนเฉพาะตัวเลข ข้อความ และแถบที่เกจวาดทับ)</div>';
    h += '<div class="opt"><div class="t">กำหนดสีเอง' + (x.m === 2 ? "<small>ตอนนี้ใช้ค่ากำหนดเอง</small>" : "<small>แตะช่องสีเพื่อแก้ (เริ่มจากธีมที่เลือกอยู่)</small>") + "</div></div>";
    h += '<div class="thPick">' + TH_ROLES.map((r, j) => '<label><span>' + r[1] + '</span><input type="color" data-thc="' + j + '" value="' + hex6(x.c[j]) + '"></label>').join("") + "</div>";
    h += '<div class="thBtns"><button class="btn sm" data-thpeek="1">ดูบนเกจ</button><button class="btn sm ghost" data-thmsg="1">บันทึกแล้วอัตโนมัติ</button></div>';
  }
  if (pane._h !== h) { pane.innerHTML = h; pane._h = h; if (typeof injectIcons === "function") injectIcons(pane); }
}
function thOpen() { if (!TH.g) { send("Q t"); } TH.sel = null; $("#thPane")._h = null; thRender(); }
function initTheme() {
  const pane = $("#thPane"); if (!pane) return;
  pane.addEventListener("click", e => {
    const t = e.target.closest("[data-thall],[data-thg],[data-thback],[data-thm],[data-thpeek],[data-thmsg]"); if (!t || !TH.g) return;
    if (t.dataset.thall) { const [m, p] = t.dataset.thall.split(":").map(Number); TH_GROUPS.forEach((_, g) => thSetMode(g, m, p)); toast("เปลี่ยนทุกกลุ่มแล้ว"); }
    else if (t.dataset.thg != null) TH.sel = +t.dataset.thg;
    else if (t.dataset.thback) TH.sel = null;
    else if (t.dataset.thm) { const [m, p] = t.dataset.thm.split(":").map(Number); thSetMode(TH.sel, m, p); }
    else if (t.dataset.thpeek) { send("G " + TH_GROUPS[TH.sel].pg); toast("สั่งเกจเด้งไปหน้า " + TH_GROUPS[TH.sel].p.split(",")[0]); }
    else if (t.dataset.thmsg) toast("สีถูกบันทึกลงเกจอัตโนมัติหลังแก้");
    pane._h = null; thRender();
  });
  pane.addEventListener("input", e => {                    // ลากเลือกสี : เปลี่ยนพรีวิวทันที ส่งไปเกจแบบหน่วงเล็กน้อย
    const j = e.target.dataset.thc; if (j == null || TH.sel == null) return;
    clearTimeout(TH.cT); const v = parseInt(e.target.value.slice(1), 16), g = TH.sel;
    TH.g[g].c[+j] = v; TH.g[g].m = 2;
    const mini = pane.querySelector(".thMini"); if (mini) mini.outerHTML = thPreview(TH.g[g].c);
    TH.cT = setTimeout(() => { thSetRole(g, +j, v); pane._h = null; }, 250);
  });
}
initTheme();
