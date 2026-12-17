// สร้างอัตโนมัติจาก tools/embed_flash.py — อย่าแก้ไฟล์นี้ตรง ๆ
#pragma once
#include <pgmspace.h>
static const char FLASH_HTML[] PROGMEM =
R"NATFL(<!doctype html>
<html lang="th">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="theme-color" content="#000000">
<title>แฟลช ECU</title>
<style>
:root{--bg:#05080f;--card:#101826;--edge:#243247;--tx:#eef3fb;--dim:#8fa1bb;--cy:#18e0ff;--gr:#2bf25a;--yl:#ffe500;--rd:#ff3045;--or:#ff9a1f}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--tx);font-family:system-ui,-apple-system,"Segoe UI",Roboto,"Noto Sans Thai",sans-serif}
body{padding:12px 12px 40px;max-width:560px;margin:0 auto;font-size:15px}
h1{font-size:19px;margin:4px 0 2px;letter-spacing:.3px}
.sub{color:var(--dim);font-size:12.5px;margin-bottom:10px}
.card{background:var(--card);border:1px solid var(--edge);border-radius:12px;padding:12px;margin:10px 0}
.card h2{font-size:14px;margin:0 0 8px;color:var(--cy);text-transform:uppercase;letter-spacing:.8px}
.row{display:flex;justify-content:space-between;gap:10px;padding:5px 0;border-bottom:1px dashed #1b283b}
.row:last-child{border:0}
.row span:first-child{color:var(--dim)}
.row b{font-variant-numeric:tabular-nums;text-align:right;word-break:break-all}
.mono{font-family:ui-monospace,Menlo,Consolas,monospace}
button{font:inherit;color:var(--tx);background:#18263b;border:1px solid var(--edge);border-radius:10px;padding:11px 14px;min-height:44px}
button.go{background:linear-gradient(#e0182d,#a60f1f);border-color:#ff5b6b;font-weight:700}
button.dry{background:#12324a;border-color:#2a89c9}
button.ok{background:#12401f;border-color:#2bf25a}
button:disabled{opacity:.35}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}.btns button{flex:1;min-width:130px}
input[type=text]{width:100%;background:#0a111c;color:var(--tx);border:1px solid var(--edge);border-radius:8px;padding:9px;font:inherit;font-family:ui-monospace,Menlo,monospace}
label.f{display:block;color:var(--dim);font-size:12px;margin:8px 0 3px}
.two{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.bar{height:22px;border-radius:11px;background:#0a111c;border:1px solid var(--edge);overflow:hidden;margin:8px 0}
.bar i{display:block;height:100%;width:0;background:linear-gradient(90deg,#0a7cff,#18e0ff 60%,#2bf25a);transition:width .25s}
.pct{font-size:54px;font-weight:800;line-height:1;font-variant-numeric:tabular-nums}
.pct small{font-size:24px;color:var(--dim)}
.chip{display:inline-block;padding:3px 10px;border-radius:99px;font-size:12px;font-weight:700;background:#1a2638;color:var(--dim)}
.chip.prep,.chip.erase,.chip.finish{background:#4a3a05;color:var(--yl)}.chip.write{background:#073a52;color:var(--cy)}
.chip.done{background:#0b3d1a;color:var(--gr)}.chip.error,.chip.abort{background:#4a0b14;color:var(--rd)}
.msg{margin-top:8px;padding:9px;border-radius:8px;background:#0a111c;border:1px solid var(--edge);font-size:13.5px}
.msg.err{border-color:var(--rd);color:#ffb4bc}.msg.ok{border-color:var(--gr);color:#b8ffcb}
.warn{color:var(--or);font-size:13px;line-height:1.5}
.chk{display:flex;gap:9px;align-items:flex-start;padding:7px 0;font-size:14px}.chk input{width:22px;height:22px;margin-top:1px;flex:none}
.up{display:none}.fileBtn{display:block;text-align:center;border:2px dashed var(--edge);border-radius:12px;padding:16px;color:var(--cy);cursor:pointer}
.top{display:flex;justify-content:space-between;align-items:center}
a{color:var(--cy)}
.log{max-height:130px;overflow:auto;font-size:12px;color:var(--dim);font-family:ui-monospace,Menlo,monospace;white-space:pre-wrap}
.hide{display:none!important}
</style>
</head>
<body>
<div class="top"><h1>⚡ แฟลช ECU ผ่าน Wi-Fi</h1><a href="/">← ตั้งค่า</a></div>
<div class="sub" id="top">กำลังเชื่อมต่อเกจ…</div>

<div class="card" id="cUp">
  <h2>1 · ไฟล์ (.bin)</h2>
  <label class="fileBtn" for="file" id="fileLbl">แตะเพื่อเลือกไฟล์ .bin จากมือถือ</label>
  <input class="up" type="file" id="file" accept=".bin,.BIN,.rom,.hex,application/octet-stream">
  <div class="bar hide" id="upBar"><i id="upFill"></i></div>
  <div class="sub" id="upMsg" style="margin:6px 0 0"></div>
  <div class="sub" id="fileInfo" style="margin:4px 0 0">ยังไม่มีไฟล์ในเกจ</div>
</div>

<div class="card" id="cGo">
  <h2>2 · เริ่มแฟลช</h2>
  <div class="warn">⚠ แฟลชผิดไฟล์/ไฟตกระหว่างเขียน อาจทำให้กล่องใช้ไม่ได้ ใช้ได้กับกล่องรุ่นเดียวกับที่โปรแกรมแฟลชเดิมใช้ (ตรวจ ID ในไฟล์ให้ตรงรุ่น)</div>
  <label class="chk"><input type="checkbox" class="ck"> กุญแจ ON เครื่องดับ แบตเตอรี่เต็ม (ต่อที่ชาร์จถ้าได้)</label>
  <label class="chk"><input type="checkbox" class="ck"> ไฟล์เป็นของกล่องรุ่นนี้ถูกต้องแล้ว</label>
  <label class="chk"><input type="checkbox" class="ck"> จะไม่ปิดกุญแจ ไม่ถอดสาย ไม่ปิด Wi-Fi จนกว่าจะขึ้น DONE</label>
  <div class="btns"><button class="dry" id="bDry" disabled>ซ้อม (ไม่ส่งเข้า ECU)</button><button class="go" id="bGo" disabled>เริ่มแฟลชจริง</button></div>
  <div class="sub" style="margin-top:8px">หน้าแฟลชบนจอเกจจะขึ้นเองเฉพาะตอนกดแฟลชจากหน้านี้เท่านั้น</div>
  <div class="msg err hide" id="goErr"></div>
</div>

<div class="card" id="cRun">
  <div class="top"><h2 style="margin:0">สถานะ</h2><span class="chip" id="phase">IDLE</span></div>
  <div class="pct"><span id="pct">0</span><small>%</small></div>
  <div class="bar"><i id="fill"></i></div>
  <div class="row"><span>บล็อก</span><b id="rBlk">--</b></div>
  <div class="row"><span>ที่อยู่ที่กำลังเขียน</span><b class="mono" id="rAddr">--</b></div>
  <div class="row"><span>เช็คซัมบล็อกนี้</span><b class="mono" id="rCk">--</b></div>
  <div class="row"><span>เช็คซัมไฟล์ / CRC32</span><b class="mono" id="rSum">--</b></div>
  <div class="row"><span>Start Offset</span><b class="mono" id="rOff">--</b></div>
  <div class="row"><span>เวลา / เหลือ</span><b id="rTime">--</b></div>
  <div class="row"><span>ส่งซ้ำ</span><b id="rRetry">0</b></div>
  <div class="row"><span>สถานะ ECU</span><b class="mono" id="rSt">--</b></div>
  <div class="row"><span>แบตเตอรี่</span><b id="rBat">--</b></div>
  <div class="msg" id="rMsg">พร้อม</div>
  <div class="btns"><button id="bAbort" class="hide">ยกเลิก (ก่อนลบเท่านั้น)</button><button id="bAck" class="ok hide">ปิดผลลัพธ์</button></div>
  <div class="log" id="log"></div>
</div>

<script>
"use strict";
const $=s=>document.querySelector(s), $$=s=>Array.from(document.querySelectorAll(s));
const hex=(v,n)=>"0x"+Number(v).toString(16).toUpperCase().padStart(n||4,"0");
const mmss=ms=>{ms=Math.max(0,Math.round(ms/1000));return String(Math.floor(ms/60)).padStart(2,"0")+":"+String(ms%60).padStart(2,"0")};
let S=null, info=null, lastPhase="", lastMsg="", busy=false;
async function jf(u,o){const r=await fetch(u,o);return r.json()}
function log(t){const l=$("#log");l.textContent+=new Date().toTimeString().slice(0,8)+"  "+t+"\n";l.scrollTop=l.scrollHeight}
function paramQ(){return ""}   // Start Offset / Base = อัตโนมัติเสมอ (เกจคำนวณเอง)
function showInfo(i){
  info=i; const ok=i&&i.loaded;
  $("#fileInfo").textContent=ok?"ไฟล์ในเกจ: "+i.size.toLocaleString("en-US")+" ไบต์"+()NATFL"
R"NATFL((i.fid&&i.fid!=="--")?" · "+i.fid:""):"ยังไม่มีไฟล์ในเกจ";
  updGo();
}
function updGo(){
  const act=S&&["prep","erase","write","finish"].includes(S.phase);
  const all=$$(".ck").every(c=>c.checked), ok=info&&info.loaded&&info.blocks>0&&(info.ok!==0);
  $("#bGo").disabled=!(all&&ok&&!act&&!busy); $("#bDry").disabled=!(ok&&!act&&!busy);
  $("#cUp").style.opacity=$("#cGo").style.opacity=act?.45:1;
}
$$(".ck").forEach(c=>c.onchange=updGo);
async function calc(){ try{ showInfo(await jf("/flash/info")); }catch(e){ $("#upMsg").textContent="เชื่อมต่อเกจไม่ได้"; } }
$("#file").onchange=()=>{
  const f=$("#file").files[0]; if(!f)return;
  if(f.size>524288){$("#upMsg").textContent="ไฟล์ใหญ่เกิน 512 KB";return}
  $("#fileLbl").textContent=f.name+"  ("+f.size.toLocaleString("en-US")+" ไบต์)";
  const fd=new FormData(); fd.append("file",f,"flash.bin");
  const x=new XMLHttpRequest(); x.open("POST","/flash/upload");
  $("#upBar").classList.remove("hide"); $("#upFill").style.width="0";
  x.upload.onprogress=e=>{ if(e.lengthComputable)$("#upFill").style.width=(e.loaded*100/e.total)+"%" };
  x.onload=async()=>{ let r={}; try{r=JSON.parse(x.responseText)}catch(e){}
    $("#upMsg").textContent=r.ok?"อัปโหลดสำเร็จ":"อัปโหลดไม่สำเร็จ: "+(r.err||x.status); if(r.ok){ log("อัปโหลดไฟล์ "+f.name); await calc();} };
  x.onerror=()=>{$("#upMsg").textContent="การเชื่อมต่อขาดระหว่างอัปโหลด"};
  $("#upMsg").textContent="กำลังอัปโหลด…"; x.send(fd);
};
async function start(dry){
  if(!dry && !confirm("ยืนยันแฟลชจริงลงกล่อง ECU?\nห้ามปิดกุญแจ/ถอดสายจนกว่าจะเสร็จ")) return;
  busy=true; updGo(); $("#goErr").classList.add("hide");
  const q=paramQ(); const body="confirm=FLASH&dry="+(dry?1:0)+(q?"&"+q:"");
  try{ const r=await jf("/flash/start",{method:"POST",headers:{"Content-Type":"application/x-www-form-urlencoded"},body});
    if(!r.ok){$("#goErr").textContent="เริ่มไม่ได้: "+r.err;$("#goErr").classList.remove("hide")} else log(dry?"เริ่มซ้อม (ไม่ส่งเข้า ECU)":"เริ่มแฟลชจริง"); }
  catch(e){$("#goErr").textContent="เชื่อมต่อเกจไม่ได้";$("#goErr").classList.remove("hide")}
  busy=false; poll(true);
}
$("#bGo").onclick=()=>start(false); $("#bDry").onclick=()=>start(true);
$("#bAbort").onclick=async()=>{await jf("/flash/abort",{method:"POST"});log("ขอยกเลิก")};
$("#bAck").onclick=async()=>{await jf("/flash/ack",{method:"POST"});poll(true)};
function render(s){
  S=s; const act=["prep","erase","write","finish"].includes(s.phase), fin=["done","error","abort"].includes(s.phase);
  $("#top").textContent=(s.online?"ECU ออนไลน์":"ECU ไม่ได้ต่อ")+" · ID "+s.ecuId+" · แบต "+(s.bat>0?s.bat.toFixed(1)+" V":"--")+" · "+(s.dry&&act?"โหมดซ้อม":"เกจพร้อม");
  const ph=$("#phase"); ph.textContent=s.phase.toUpperCase()+(s.dry&&s.phase!=="idle"?" (DRY)":""); ph.className="chip "+s.phase;
  $("#pct").textContent=s.pct; $("#fill").style.width=s.pct+"%";
  $("#rBlk").textContent=s.blocks?s.done+" / "+s.blocks:"--";
  $("#rAddr").textContent=s.cur?hex(s.cur,5):"--"; $("#rCk").textContent=s.cur?hex(s.curck,4):"--";
  $("#rSum").textContent=s.loaded?Number(s.sum).toString(16).toUpperCase()+"  /  CRC "+s.crc:"--"; $("#rOff").textContent=s.loaded?(Number(s.base)+Number(s.off)).toString(16).toUpperCase():"--";
  const eta=s.done>3&&s.blocks>s.done?(s.ms/s.done)*(s.blocks-s.done):0;
  $("#rTime").textContent=(act||fin)?mmss(s.ms)+(act&&s.phase==="write"&&eta?"  /  เหลือ ~"+mmss(eta):""):"--";
  $("#rRetry").textContent=s.retry; $("#rSt").textContent=s.ecuSt===255?"--":hex(s.ecuSt,2); $("#rBat").textContent=s.bat>0?s.bat.toFixed(1)+" V":"--";
  const m=$("#rMsg"); m.textContent=s.msg||(act?"…":"พร้อม"); m.className="msg"+(s.phase==="error"||s.phase==="abort"?" err":s.phase==="done"?" ok":"");
  $("#bAbort").classList.toggle("hide",!(act&&s.phase==="prep")); $("#bAck").classList.toggle("hide",!fin);
  if(s.phase!==lastPhase){ log("["+s.phase+"] "+s.msg); lastPhase=s.phase; lastMsg=s.msg; if(s.phase==="idle"||fin)calc(); }
  else if(s.msg!==lastMsg&&act){ lastMsg=s.msg; log(s.msg); }
  if(s.loaded&&!info)showInfo({loaded:1,ok:1,size:s.size,off:s.off,base:s.base,first:s.first,last:s.last,sum:s.sum,crc:s.crc,blocks:s.blocks,fid:s.fid});
  updGo();
}
let pt=null;
async function poll(now){ clearTimeout(pt);
  try{ const s=await jf("/flash/status"); render(s); const act=["prep","erase","write","finish"].includes(s.phase); pt=setTimeout(poll,act?350:1500); }
  catch(e){ $("#top").textContent="เชื่อมต่อเกจไม่ได้ — ต่อ Wi-Fi ของเกจแล้วหน้านี้จะต่อให้เอง"; pt=setTimeout(poll,1500); } }
poll(); calc();
</script>
</body>
</html>
)NATFL";
