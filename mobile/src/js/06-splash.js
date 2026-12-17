/* หน้าโลโก้ตอนเปิดแอป (เฉพาะแอป APK/iOS ; หน้าเว็บบนเกจไม่แสดง) */
(() => {
  if (!(window.Capacitor && window.Capacitor.isNativePlatform())) return;
  const d = document.createElement("div"), img = new Image();
  d.style.cssText = "position:fixed;inset:0;z-index:99999;background:#000;transition:opacity .3s";
  img.style.cssText = "width:100%;height:100%;object-fit:contain";
  img.src = "splash.jpg"; d.appendChild(img); document.body.appendChild(d);
  setTimeout(() => { d.style.opacity = 0; setTimeout(() => d.remove(), 300); }, 2500);   // 2.5 วิ เท่าเกจ
})();
