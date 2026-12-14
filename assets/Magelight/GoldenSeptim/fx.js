/* The Golden Septim 1.06 - the pages' small effects (his wish: "make more immersive and add some lore friendly effects").
   A page asks for them on its <body data-fx="...">:
     fade      - the page's panel comes in softly (opacity and a little drop) instead of popping up
     candle    - a warm candle-light flicker over the page
     embers    - a few sparks rising (the Pit, the fights);  embers-purple: Daedric (the Daedric Wheel)
     petals    - a few rose petals drifting at the edges (Dibella's pages)
     mist      - dark mist creeping along the bottom (the Gauntlet)
   GSFX.glint(el): a gold gleam sweeps over el once (a big win).
   All of it is off when the DLL sets window.GS_FX = 0 (GoldenSeptim.ini UiEffects=0). Drawing is capped at 30 frames a
   second and a few dozen particles, so it costs next to nothing. */
(function () {
  var want = ((document.body && document.body.getAttribute('data-fx')) || '').split(/\s+/);
  function has(k) { return want.indexOf(k) >= 0; }
  function on() { return window.GS_FX !== 0; }
  var style = document.createElement('style');
  style.textContent =
    '@keyframes gsfxIn { from { opacity: 0; transform: translateY(0.9rem); } to { opacity: 1; transform: none; } }' +
    '.gsfx-in { animation: gsfxIn 0.45s ease-out both; }' +
    '#gsfx-canvas { position: fixed; left: 0; top: 0; width: 100%; height: 100%; pointer-events: none; z-index: 40; }' +
    '#gsfx-candle { position: fixed; inset: 0; pointer-events: none; z-index: 39; opacity: 0;' +
    '  background: radial-gradient(ellipse at 50% 30%, rgba(255,190,110,0.55), rgba(255,150,60,0.18) 45%, rgba(0,0,0,0) 75%); }' +
    '.gsfx-glint { position: relative; overflow: hidden; }' +
    '.gsfx-glint::after { content: ""; position: absolute; top: -20%; bottom: -20%; left: -60%; width: 40%; pointer-events: none;' +
    '  background: linear-gradient(100deg, rgba(255,240,190,0), rgba(255,240,190,0.75), rgba(255,240,190,0)); animation: gsfxGlint 1.1s ease-out forwards; }' +
    '@keyframes gsfxGlint { to { left: 130%; } }';
  document.head.appendChild(style);

  window.GSFX = {
    glint: function (el) {
      if (!el || !on()) return;
      el.classList.remove('gsfx-glint'); void el.offsetWidth; el.classList.add('gsfx-glint');
      setTimeout(function () { el.classList.remove('gsfx-glint'); }, 1200);
    }
  };

  // fade: the page's main panel
  if (has('fade') && on()) {
    ['box', 'board', 'panel', 'hud', 'wrap'].some(function (id) {
      var el = document.getElementById(id);
      if (el) { el.classList.add('gsfx-in'); return true; }
      return false;
    });
  }

  // candle: a slow, uneven warm flicker (two sines + a little noise)
  var candle = null;
  if (has('candle')) { candle = document.createElement('div'); candle.id = 'gsfx-candle'; document.body.appendChild(candle); }

  // particles
  var kinds = { embers: has('embers'), purple: has('embers-purple'), petals: has('petals'), mist: has('mist') };
  var any = kinds.embers || kinds.purple || kinds.petals || kinds.mist;
  var cv = null, cx = null, W = 0, H = 0, parts = [];
  // (half resolution, stretched by CSS: soft sparks look the same and it costs a quarter)
  function size() { if (!cv) return; W = window.innerWidth; H = window.innerHeight; cv.width = Math.ceil(W / 2); cv.height = Math.ceil(H / 2); if (cx) cx.setTransform(0.5, 0, 0, 0.5, 0, 0); }
  function R(a, b) { return a + Math.random() * (b - a); }
  function spawn(k, first) {
    var p = { k: k };
    if (k === 'petal') {
      var left = Math.random() < 0.5;   // (the edges only, never over the middle of the page)
      p.x = left ? R(0, W * 0.2) : R(W * 0.8, W); p.y = first ? R(0, H) : -20;
      p.vx = R(-12, 12); p.vy = R(18, 34); p.s = R(6, 11) * H / 1080; p.a = R(0, 6.28); p.va = R(-1.2, 1.2); p.o = R(0.45, 0.8);
      p.c = Math.random() < 0.7 ? [196, 40, 70] : [232, 120, 150];
    } else if (k === 'mist') {
      p.x = R(-0.1 * W, 1.1 * W); p.y = R(H * 0.82, H * 1.05); p.r = R(0.12, 0.25) * H; p.vx = R(-14, 14); p.o = R(0.18, 0.32); p.t = R(0, 6.28);
    } else {   // an ember
      p.x = R(0, W); p.y = first ? R(H * 0.3, H) : H + 10; p.vx = R(-10, 10); p.vy = -R(25, 70) * H / 1080; p.s = R(1.2, 2.8) * H / 1080;
      p.life = R(4, 9); p.t = 0; p.o = R(0.5, 0.95); if (k === 'purple') { p.s *= 1.35; p.o = Math.min(1, p.o + 0.15); }
      p.c = k === 'purple' ? (Math.random() < 0.6 ? [170, 90, 255] : [255, 120, 210]) : (Math.random() < 0.6 ? [255, 150, 60] : [255, 90, 40]);
    }
    return p;
  }
  if (any) {
    cv = document.createElement('canvas'); cv.id = 'gsfx-canvas'; document.body.appendChild(cv); cx = cv.getContext('2d'); size();   // (size() after cx: the transform)
    window.addEventListener('resize', size);
    var i;
    if (kinds.embers) for (i = 0; i < 22; ++i) parts.push(spawn('ember', true));
    if (kinds.purple) for (i = 0; i < 26; ++i) parts.push(spawn('purple', true));
    if (kinds.petals) for (i = 0; i < 14; ++i) parts.push(spawn('petal', true));
    if (kinds.mist) for (i = 0; i < 10; ++i) parts.push(spawn('mist', true));
  }

  var last = 0, t0 = 0, stopped = false, lastCandle = 0;
  function stop() {
    stopped = true;
    if (cv && cv.parentNode) cv.parentNode.removeChild(cv);
    if (candle && candle.parentNode) candle.parentNode.removeChild(candle);
  }
  function frame(t) {
    if (stopped) return;
    if (!on()) { stop(); return; }
    requestAnimationFrame(frame);
    if (t - last < 33) return;   // (30 a second)
    var dt = Math.min(0.1, (t - last) / 1000); last = t; if (!t0) t0 = t;
    var s = (t - t0) / 1000;
    if (candle && t - lastCandle > 120 && (lastCandle = t)) candle.style.opacity = (0.07 + 0.035 * Math.sin(s * 2.3) + 0.025 * Math.sin(s * 5.7 + 1.3) + 0.02 * Math.random()).toFixed(3);
    if (!cx) return;
    cx.clearRect(0, 0, W, H);
    for (var j = 0; j < parts.length; ++j) {
      var p = parts[j];
      if (p.k === 'mist') {
        p.x += p.vx * dt; p.t += dt * 0.4;
        if (p.x < -0.3 * W) p.x = 1.25 * W; if (p.x > 1.3 * W) p.x = -0.25 * W;
        var o = p.o * (0.75 + 0.25 * Math.sin(p.t));
        var g = cx.createRadialGradient(p.x, p.y, 0, p.x, p.y, p.r);
        g.addColorStop(0, 'rgba(40,8,8,' + o.toFixed(3) + ')'); g.addColorStop(1, 'rgba(10,2,2,0)');
        cx.fillStyle = g; cx.beginPath(); cx.arc(p.x, p.y, p.r, 0, 6.2832); cx.fill();
      } else if (p.k === 'petal') {
        p.x += (p.vx + 10 * Math.sin(s + j)) * dt; p.y += p.vy * dt; p.a += p.va * dt;
        if (p.y > H + 20) parts[j] = spawn('petal', false);
        cx.save(); cx.translate(p.x, p.y); cx.rotate(p.a);
        cx.fillStyle = 'rgba(' + p.c[0] + ',' + p.c[1] + ',' + p.c[2] + ',' + p.o + ')';
        cx.scale(1, 0.55); cx.beginPath(); cx.arc(0, 0, p.s, 0, 6.2832); cx.fill(); cx.restore();   // (an ellipse; arc + scale works everywhere)
      } else {
        p.t += dt; p.x += (p.vx + 8 * Math.sin(s * 1.7 + j)) * dt; p.y += p.vy * dt;
        if (p.t > p.life || p.y < -10) { parts[j] = spawn(p.k, false); continue; }
        var f = Math.min(1, p.t / 0.8) * Math.max(0, 1 - p.t / p.life);
        var a = (p.o * f * (0.7 + 0.3 * Math.sin(s * 9 + j))).toFixed(3);
        cx.fillStyle = 'rgba(' + p.c[0] + ',' + p.c[1] + ',' + p.c[2] + ',' + a + ')';
        cx.beginPath(); cx.arc(p.x, p.y, p.s, 0, 6.2832); cx.fill();
        cx.fillStyle = 'rgba(' + p.c[0] + ',' + p.c[1] + ',' + p.c[2] + ',' + (a * 0.25).toFixed(3) + ')';
        cx.beginPath(); cx.arc(p.x, p.y, p.s * 3, 0, 6.2832); cx.fill();
      }
    }
  }
  if (any || candle) requestAnimationFrame(frame);
})();
