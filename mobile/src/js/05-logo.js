/* ============================================================
   เปลี่ยนโลโก้หน้าบูตของเกจผ่านมือถือ — อยู่ในหน้าตั้งค่าของแอป
   มือถือย่อ/ครอปรูปเป็นขนาดจอเกจ (ค่าจริงอ่านจาก /logo/status, ปกติ 320x240) แปลงเป็น RGB565 ในเบราว์เซอร์
   แล้วส่งไปที่ http://<ip>/logo/upload ; เกจเก็บใน flash และแสดงตอนเปิดเครื่อง
   คุยกับเกจที่ /logo/*  (status / raw / upload / show / reset)
   หมายเหตุ: ไฟล์นี้ถูกรวมหลัง 03-pages.js ที่เรียก initLogoPane() ตอนโหลด -> initLogoPane ห้ามแตะตัวแปร const ระดับบนสุดของไฟล์นี้
   ============================================================ */
const LG = { W: 320, H: 240, fit: "cover", dither: true, img: null, bytes: null, st: null, busy: false, name: "" };
function lgMsg(t) { const m = $("#lgMsg"); if (m) m.textContent = t || ""; }
function lgUpd() { const b = $("#lgSend"); if (b) b.disabled = !(LG.bytes && !LG.busy); }

// RGB565 (ไบต์ต่ำก่อน) -> วาดลง canvas
function lgDraw565(cv, u8, W, H) {
  cv.width = W; cv.height = H;
  const c = cv.getContext("2d"), id = c.createImageData(W, H), d = id.data;
  for (let i = 0, n = W * H; i < n; i++) {
    const v = u8[2 * i] | (u8[2 * i + 1] << 8), r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    d[4 * i] = (r << 3) | (r >> 2); d[4 * i + 1] = (g << 2) | (g >> 4); d[4 * i + 2] = (b << 3) | (b >> 2); d[4 * i + 3] = 255;
  }
  c.putImageData(id, 0, 0);
}

// canvas RGBA -> RGB565 (ปัดค่าใกล้สุด + Floyd-Steinberg แบบสลับทิศ ถ้าเปิด dither) คืนไบต์ที่จะส่งให้เกจ
function lgQuant(rgba, W, H, dither) {
  const out = new Uint8Array(W * H * 2), e = new Float32Array(W * H * 3), mx = [31, 63, 31];
  for (let i = 0; i < W * H; i++) { e[3 * i] = rgba[4 * i]; e[3 * i + 1] = rgba[4 * i + 1]; e[3 * i + 2] = rgba[4 * i + 2]; }
  const code = [0, 0, 0];
  for (let y = 0; y < H; y++) {
    const ltr = !dither || (y & 1) === 0, x0 = ltr ? 0 : W - 1, x1 = ltr ? W : -1, st = ltr ? 1 : -1;
    for (let x = x0; x !== x1; x += st) {
      const p = (y * W + x) * 3;
      for (let k = 0; k < 3; k++) {
        const v = Math.min(255, Math.max(0, e[p + k])), q = Math.round(v * mx[k] / 255); code[k] = q;
        const back = k === 1 ? (q << 2) | (q >> 4) : (q << 3) | (q >> 2), err = v - back;
        if (dither) {
          if (x + st >= 0 && x + st < W) e[p + 3 * st + k] += err * 7 / 16;
          if (y + 1 < H) {
            if (x - st >= 0 && x - st < W) e[p + 3 * W - 3 * st + k] += err * 3 / 16;
            e[p + 3 * W + k] += err * 5 / 16;
            if (x + st >= 0 && x + st < W) e[p + 3 * W + 3 * st + k] += err * 1 / 16;
          }
        }
      }
      const v565 = (code[0] << 11) | (code[1] << 5) | code[2], o = (y * W + x) * 2;
      out[o] = v565 & 255; out[o + 1] = v565 >> 8;
    }
  }
  return out;
}

// วางรูปลงพื้นดำขนาดจอเกจตามโหมด (cover = เต็มจอครอปส่วนเกิน, contain = เห็นครบมีขอบดำ, stretch = ยืดเต็ม) แล้วแปลง
function lgRender() {
  if (!LG.img) return;
  const W = LG.W, H = LG.H, iw = LG.img.naturalWidth || LG.img.width, ih = LG.img.naturalHeight || LG.img.height;
  const cv = document.createElement("canvas"); cv.width = W; cv.height = H;
  const c = cv.getContext("2d"); c.fillStyle = "#000"; c.fillRect(0, 0, W, H);
  c.imageSmoothingEnabled = true; c.imageSmoothingQuality = "high";
  let dw = W, dh = H;
  if (LG.fit !== "stretch") { const s = (LG.fit === "cover" ? Math.max : Math.min)(W / iw, H / ih); dw = iw * s; dh = ih * s; }
  c.drawImage(LG.img, (W - dw) / 2, (H - dh) / 2, dw, dh);
  LG.bytes = lgQuant(c.getImageData(0, 0, W, H).data, W, H, LG.dither);
  const pv = $("#lgPrev"); pv.classList.remove("hide"); lgDraw565(pv, LG.bytes, W, H);   // โชว์ผลหลังลดเหลือ 16 บิตแล้ว = ตรงกับที่จะเห็นบนจอเกจ
  lgUpd();
}

function lgPick(f) {
  if (!f) return;
  if (!/^image\//.test(f.type) && !/\.(jpe?g|png|gif|webp|bmp|heic|heif)$/i.test(f.name)) { lgMsg("ไฟล์นี้ไม่ใช่รูปภาพ"); return; }
  lgMsg("กำลังประมวลผลรูป…");
  const url = URL.createObjectURL(f), im = new Image();
  im.onload = () => { LG.img = im; LG.name = f.name; $("#lgLbl").textContent = f.name + "  (" + im.naturalWidth + "×" + im.naturalHeight + ")  — แตะเพื่อเลือกใหม่"; lgRender(); lgMsg("ตัวอย่างด้านบนคือภาพที่จะแสดงบนจอเกจ กด \"อัปโหลดไปเกจ\" เพื่อบันทึก"); };
  im.onerror = () => { lgMsg("เปิดรูปนี้ไม่ได้ (ลองรูป JPG / PNG)"); URL.revokeObjectURL(url); };
  im.src = url;
}

async function lgRefresh() {
  const top = $("#lgTop");
  try {
    const st = await fpJson("/logo/status"); LG.st = st; LG.W = st.w || 320; LG.H = st.h || 240;
    top.textContent = "เชื่อมต่อเกจแล้ว · พื้นที่ว่างในเกจ " + Math.round((st.free || 0) / 1024) + " KB";
    $("#lgCurTxt").textContent = st.custom ? "ตอนนี้ใช้รูปที่คุณอัปโหลด" : "ตอนนี้ใช้โลโก้เดิมของเฟิร์มแวร์";
    $("#lgReset").disabled = !st.custom;
    $("#lgShow").disabled = false;
    try {
      const r = await fetch(fpBase() + "/logo/raw", { cache: "no-store" });
      if (!r.ok) throw 0;
      const u8 = new Uint8Array(await r.arrayBuffer());
      if (u8.length === LG.W * LG.H * 2) { $("#lgCur").classList.remove("hide"); lgDraw565($("#lgCur"), u8, LG.W, LG.H); } else $("#lgCur").classList.add("hide");
    } catch (e) { $("#lgCur").classList.add("hide"); }
  } catch (e) {
    top.textContent = "เชื่อมต่อเกจไม่ได้ — ต่อ Wi-Fi ของเกจก่อน";
    $("#lgShow").disabled = true; $("#lgReset").disabled = true;
  }
}
function lgOpen(on) { if (on) { LG.busy = false; lgUpd(); lgRefresh(); } }

function lgUpload() {
  if (!LG.bytes || LG.busy) return;
  LG.busy = true; lgUpd();
  const fd = new FormData(); fd.append("file", new Blob([LG.bytes], { type: "application/octet-stream" }), "logo.bin");
  const x = new XMLHttpRequest(); x.open("POST", fpBase() + "/logo/upload"); x.timeout = 30000;
  const bar = $("#lgBar"), fill = $("#lgFill"); bar.classList.remove("hide"); fill.style.width = "0";
  x.upload.onprogress = e => { if (e.lengthComputable) fill.style.width = (e.loaded * 100 / e.total) + "%"; };
  const done = () => { LG.busy = false; lgUpd(); setTimeout(() => bar.classList.add("hide"), 800); };
  x.onload = async () => {
    let r = {}; try { r = JSON.parse(x.responseText); } catch (e) {}
    done();
    if (r.ok) { lgMsg("บันทึกโลโก้ลงเกจแล้ว — จะแสดงตอนเปิดเครื่องครั้งถัดไป (กด \"ดูบนจอเกจ\" เพื่อดูเลย)"); toast("เปลี่ยนโลโก้สำเร็จ"); await lgRefresh(); }
    else lgMsg("อัปโหลดไม่สำเร็จ: " + (r.err || x.status));
  };
  x.onerror = x.ontimeout = () => { done(); lgMsg("เชื่อมต่อเกจไม่ได้ / การเชื่อมต่อขาดระหว่างอัปโหลด"); };
  lgMsg("กำลังอัปโหลด…"); x.send(fd);
}

function initLogoPane() {
  $("#lgFile").onchange = e => { lgPick(e.target.files[0]); e.target.value = ""; };
  $$("#lgFit button").forEach(b => b.onclick = () => { LG.fit = b.dataset.v; $$("#lgFit button").forEach(o => o.classList.toggle("on", o === b)); lgRender(); });
  $("#lgDith").onclick = () => { LG.dither = !LG.dither; $("#lgDith").classList.toggle("on", LG.dither); lgRender(); };
  $("#lgSend").onclick = lgUpload;
  $("#lgShow").onclick = async () => {
    try { const r = await fpJson("/logo/show", { method: "POST" }); toast(r.ok ? "สั่งเกจแสดงหน้าบูตแล้ว" : "เกจไม่ว่าง: " + (r.err || "")); } catch (e) { toast("เชื่อมต่อเกจไม่ได้"); }
  };
  $("#lgReset").onclick = async () => {
    if (!(await confirmBox("ลบรูปที่อัปโหลดและกลับไปใช้โลโก้เดิมของเฟิร์มแวร์?", "กลับเป็นโลโก้เดิม"))) return;
    try { const r = await fpJson("/logo/reset", { method: "POST" }); toast(r.ok ? "กลับเป็นโลโก้เดิมแล้ว" : "ลบไม่สำเร็จ: " + (r.err || "")); } catch (e) { toast("เชื่อมต่อเกจไม่ได้"); }
    lgRefresh();
  };
}
