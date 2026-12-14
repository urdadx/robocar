#pragma once

// The backup phone control page, served at /. Driving only, no camera: use it when the Pi
// is off. A yellow controller with the joystick on the left and the wheel gauges on the right.
// Joystick art: Kenney "Mobile Controls" (CC0), www.kenney.nl.
const char PAGE[] = R"page(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#ffd43b">
<title>RoboCar</title>
<style>
  :root {
    --y:#ffd43b; --y-hi:#ffe176; --y-lo:#f3c21a; --y-deep:#e6b400;
    --ink:#5a4700; --ink-soft:#8a7420; --white:#fffdf6;
    --ok:#2fbf71; --bad:#ff4d3d; --font:ui-rounded,"SF Pro Rounded","Nunito","Segoe UI",system-ui,sans-serif;
  }
  /* Served by the car when the firmware was built with the font (see Makefile); otherwise the fallback. */
  @font-face { font-family:"Roguepunk"; src:url("/title.ttf") format("truetype"); font-display:swap; }
  * { box-sizing:border-box; }
  html, body { height:100%; margin:0; }
  body { font:600 14px/1.2 var(--font); color:var(--ink); background:#fff;
    display:grid; place-items:center; min-height:100dvh;
    padding:max(16px, env(safe-area-inset-top)) max(16px, env(safe-area-inset-right)) max(16px, env(safe-area-inset-bottom)) max(16px, env(safe-area-inset-left));
    user-select:none; -webkit-user-select:none; touch-action:none; overscroll-behavior:none; -webkit-tap-highlight-color:transparent; }
  button { font:inherit; color:inherit; cursor:pointer; touch-action:none; -webkit-tap-highlight-color:transparent; }
  button:focus-visible, #pad:focus-visible { outline:3px solid #1d6fe0; outline-offset:3px; }

  /* A fixed-size yellow controller card, centred on the page, sized like the Pi controller. */
  .app { width:min(100%, 428px); display:flex; flex-direction:column; gap:18px; padding:16px 20px 18px; border-radius:30px;
    background:
      radial-gradient(120% 70% at 30% 0%, rgba(255,255,255,.55), rgba(255,255,255,0) 60%),
      linear-gradient(180deg, #ffe066 0%, var(--y) 45%, #fcc419 85%, #f2b705 100%);
    box-shadow:
      inset 0 2px 0 rgba(255,255,255,.85), inset 0 0 0 1px rgba(255,255,255,.25),
      inset 0 -5px 0 rgba(176,124,0,.28), inset 0 -10px 18px rgba(176,124,0,.12),
      0 2px 0 #e0a800, 0 16px 28px rgba(214,160,0,.32); }

  header { display:flex; align-items:center; gap:10px; }
  h1 { flex:1; margin:0; font:400 26px/1 "Roguepunk", var(--font); color:#111114; }

  .deck { display:flex; align-items:center; justify-content:center; gap:clamp(18px, 6vw, 40px); }
  .control { display:flex; flex-direction:column; align-items:center; gap:10px; }

  #pad { position:relative; width:min(46vw, 176px); aspect-ratio:1; border-radius:50%; touch-action:none; cursor:grab;
    filter:drop-shadow(0 10px 14px rgba(120,90,0,.32)); }
  #pad > svg { width:100%; height:100%; display:block; }
  #knob { position:absolute; left:50%; top:50%; width:44%; aspect-ratio:1; margin:-22%; pointer-events:none; z-index:1;
    transition:transform .14s cubic-bezier(.3,1.5,.6,1); filter:drop-shadow(0 6px 6px rgba(0,0,0,.45)); }
  #pad.active { cursor:grabbing; }
  #pad.active #knob { transition:none; }
  #knob svg { width:100%; height:100%; display:block; }

  /* LED meter behind dark glass, the same as the Pi controller's. */
  .wheels { position:relative; padding:9px 12px 8px; border-radius:14px; overflow:hidden;
    background:linear-gradient(180deg, #2b2b31, #151519);
    box-shadow:inset 0 2px 6px rgba(0,0,0,.6), inset 0 0 0 1px rgba(255,255,255,.05), 0 1px 0 rgba(255,255,255,.7), 0 0 0 3px rgba(150,105,0,.18); }
  .wheels::after { content:""; position:absolute; inset:0; pointer-events:none; border-radius:inherit;
    background:linear-gradient(155deg, rgba(255,255,255,.16) 0%, rgba(255,255,255,.05) 38%, rgba(255,255,255,0) 40%); }
  .bars { display:flex; gap:12px; }
  .bar { display:flex; flex-direction:column; align-items:center; gap:5px; }
  /* 5 LEDs up for forward, 5 down for reverse, 20% each: green, green, yellow, yellow, red. */
  .gauge { display:flex; flex-direction:column; gap:2px; width:20px; height:118px; }
  .gauge i { --c:#40c057; flex:1; position:relative; border-radius:2px;
    background:color-mix(in srgb, var(--c) 16%, #1b1b20); box-shadow:inset 0 1px 1px rgba(0,0,0,.5); }
  .gauge i.mid { --c:#fcc419; }
  .gauge i.hi { --c:#ff4d4d; }
  .gauge i::after { content:""; position:absolute; inset:0; border-radius:inherit; opacity:var(--a, 0); transition:opacity .08s;
    background:linear-gradient(180deg, color-mix(in srgb, var(--c) 55%, #fff), var(--c) 55%);
    box-shadow:0 0 6px var(--c), inset 0 0 2px rgba(255,255,255,.6); }
  .gauge hr { flex:none; width:100%; height:1px; margin:2px 0; border:0; border-radius:1px; background:rgba(255,255,255,.22); }
  .bar b { font-size:11px; font-weight:700; color:#f1f1f4; font-variant-numeric:tabular-nums; width:5.2ch; text-align:center; white-space:nowrap; }
  .bar small { font-size:8.5px; font-weight:800; letter-spacing:.1em; color:rgba(255,255,255,.45); }

  /* Link LED: green when the car is connected, red when it isn't. */
  .led { width:12px; height:12px; border-radius:50%; background:var(--bad); box-shadow:0 0 0 3px rgba(255,77,61,.2); }
  [data-link=online] .led { background:var(--ok); box-shadow:0 0 0 3px rgba(47,191,113,.2); }

  @media (prefers-reduced-motion:reduce) { *, *::after { animation:none !important; transition:none !important; } }
</style>
</head>
<body>
<!-- Joystick art (Kenney Mobile Controls, CC0). Kept in the DOM, not display:none, so the gradients render. -->
<svg width="0" height="0" style="position:absolute" aria-hidden="true">
  <defs>
    <linearGradient id="gPad" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 0.078125 -0.078125 0 64 64)"><stop offset="0" stop-color="#333341"/><stop offset="1" stop-color="#1E1E23"/></linearGradient>
    <linearGradient id="gLight0" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 0.0390625 -0.0390625 0 32 32)"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#E9E4D4"/></linearGradient>
    <linearGradient id="gLight1" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 -0.0390625 -0.0390625 0 32 32)"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#E9E4D4"/></linearGradient>
  </defs>
</svg>

<div class="app" id="app" data-link="connecting">
  <header>
    <h1>ROBOCAR</h1>
    <i class="led" id="led" role="img" aria-label="Connecting to the car" title="Connecting to the car"></i>
  </header>

  <main class="deck">
    <div class="control">
      <div id="pad" tabindex="0" role="application" aria-label="Drive joystick. Arrow keys or W A S D also drive; Space stops.">
        <svg viewBox="0 0 128 128" aria-hidden="true">
          <path fill="url(#gPad)" d="M128 64Q128 90.5 109.25 109.25 90.5 128 64 128 37.5 128 18.75 109.25 7.45 97.95 2.95 83.8 0 74.5 0 64 0 53.5 2.95 44.2 7.45 30.05 18.75 18.75 37.5 0 64 0 90.5 0 109.25 18.75 128 37.5 128 64M105 23Q88 6 64 6 40 6 23 23 6 40 6 64 6 88 23 105 40 122 64 122 88 122 105 105 122 88 122 64 122 40 105 23"/>
          <path fill="#1E1E23" stroke="#151519" d="M105 23Q122 40 122 64 122 88 105 105 88 122 64 122 40 122 23 105 6 88 6 64 6 40 23 23 40 6 64 6 88 6 105 23"/>
        </svg>
        <div id="knob">
          <svg viewBox="0 0 64 64" aria-hidden="true">
            <path fill="url(#gLight0)" d="M32 61Q44 61 52.5 52.5 61 44 61 32 61 20 52.5 11.5 44 3 32 3 20 3 11.5 11.5 3 20 3 32 3 44 11.5 52.5 20 61 32 61M64 32Q64 45.25 54.6 54.6 45.25 64 32 64 18.75 64 9.35 54.6 0 45.25 0 32 0 18.75 9.35 9.35 18.75 0 32 0 45.25 0 54.6 9.35 64 18.75 64 32"/>
            <path fill="url(#gLight1)" stroke="#FFFFFF" d="M32 61Q20 61 11.5 52.5 3 44 3 32 3 20 11.5 11.5 20 3 32 3 44 3 52.5 11.5 61 20 61 32 61 44 52.5 52.5 44 61 32 61"/>
          </svg>
        </div>
      </div>
    </div>

    <div class="wheels" aria-label="Wheel power">
      <div class="bars">
        <div class="bar"><b id="valL">0%</b><div class="gauge" id="gaugeL" aria-hidden="true"></div><small>LEFT</small></div>
        <div class="bar"><b id="valR">0%</b><div class="gauge" id="gaugeR" aria-hidden="true"></div><small>RIGHT</small></div>
      </div>
    </div>
  </main>

</div>

<script>
const $ = id => document.getElementById(id);
const app = $('app'), pad = $('pad'), knob = $('knob');

let ws, throttle = 0, steer = 0, active = false;

const buzz = ms => navigator.vibrate && navigator.vibrate(ms);

// ---------- car link ----------
// The LED's label and tooltip keep the details: connected or not, and the lag.
function setLink(state, status) { app.dataset.link = state; setLedLabel(status); }
function setLedLabel(text) { $('led').title = text; $('led').setAttribute('aria-label', text); }

function connect() {
  ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = () => setLink('online', 'Car connected');
  ws.onclose = () => { setLink('offline', 'Reconnecting…'); setTimeout(connect, 1000); };
  ws.onmessage = e => {
    const [kind, value] = e.data.split(' ');
    if (kind === 'pong') setLedLabel(`Car connected · ${Math.round(performance.now() - Number(value))} ms`);
  };
}

function send(text) { if (ws && ws.readyState === WebSocket.OPEN) ws.send(text); }

// ---------- wheel gauges ----------
// SEGS forward segments above the centre line, SEGS reverse below.
// gauges.L/R hold forward segments (centre outward) then reverse ones (centre outward).
const SEGS = 5, gauges = {};
for (const id of ['L', 'R']) {
  const el = $('gauge' + id), fwd = [], rev = [];
  for (let i = 0; i < SEGS; i++) {
    const f = document.createElement('i'), r = document.createElement('i');
    f.className = r.className = i >= SEGS - 1 ? 'hi' : i >= 2 ? 'mid' : '';
    fwd.push(f); rev.push(r);
  }
  el.append(...[...fwd].reverse(), document.createElement('hr'), ...rev);
  gauges[id] = [...fwd, ...rev];
}

// Same mixing as the car, so the gauges show what the motors will do.
function showWheels(t, s) {
  let l = t + s, r = t - s;
  const peak = Math.max(Math.abs(l), Math.abs(r));
  if (peak > 100) { l = l * 100 / peak; r = r * 100 / peak; }
  for (const [id, v] of [['L', l], ['R', r]]) {
    gauges[id].forEach((seg, i) => {
      const share = (i < SEGS ? v : -v) / (100 / SEGS) - i % SEGS;
      seg.style.setProperty('--a', Math.max(0, Math.min(1, share)).toFixed(2));
    });
    $('val' + id).textContent = Math.round(v) + '%';
  }
}

// ---------- driving ----------
// Steering flips in reverse, like a car, matching the Pi controller.
// The joystick's distance from centre sets the speed, up to full power at the edge.
function command() {
  const s = throttle < 0 ? -steer : steer;
  return [Math.round(throttle * 100), Math.round(s * 100)];
}

function setInput(t, s) {
  const wasActive = active;
  throttle = t; steer = s;
  active = t !== 0 || s !== 0;
  const [ct, cs] = command();
  showWheels(ct, cs);
  if (active) send(`drive ${ct} ${cs}`);
  else if (wasActive) send('stop');
}

// Keep sending while driving so the car's 400 ms safety timeout never trips.
setInterval(() => { if (active) { const [ct, cs] = command(); send(`drive ${ct} ${cs}`); } }, 100);
setInterval(() => send(`ping ${Math.round(performance.now())}`), 1000);

// ---------- joystick ----------
function moveKnob(x, y) { knob.style.transform = `translate(${x}px, ${y}px)`; }
function fromPointer(e) {
  const r = pad.getBoundingClientRect(), radius = r.width / 2 - knob.offsetWidth / 4;
  let x = e.clientX - (r.left + r.width / 2), y = e.clientY - (r.top + r.height / 2);
  const d = Math.hypot(x, y);
  if (d > radius) { x *= radius / d; y *= radius / d; }
  moveKnob(x, y);
  let t = -y / radius, s = x / radius;
  // Snap to straight lines near the axes so a slightly off-center thumb doesn't stall one wheel.
  const angle = Math.atan2(Math.abs(x), Math.abs(y)), snap = 0.2;
  if (angle < snap) s = 0;
  if (angle > Math.PI / 2 - snap) t = 0;
  const dead = 0.08;
  setInput(Math.abs(t) < dead ? 0 : t, Math.abs(s) < dead ? 0 : s);
}
function releasePad() { pad.classList.remove('active'); moveKnob(0, 0); setInput(0, 0); }
pad.addEventListener('pointerdown', e => {
  e.preventDefault();
  try { pad.setPointerCapture(e.pointerId); } catch {}
  pad.classList.add('active'); buzz(8); fromPointer(e);
});
pad.addEventListener('pointermove', e => { if (pad.classList.contains('active')) fromPointer(e); });
pad.addEventListener('pointerup', releasePad);
pad.addEventListener('pointercancel', releasePad);

// ---------- keyboard ----------
const held = new Set();
const keyMap = { ArrowUp:'f', w:'f', ArrowDown:'b', s:'b', ArrowLeft:'l', a:'l', ArrowRight:'r', d:'r' };
const keyOf = e => keyMap[e.key.length === 1 ? e.key.toLowerCase() : e.key];
function fromKeys() { setInput((held.has('f') ? 1 : 0) - (held.has('b') ? 1 : 0), (held.has('r') ? 1 : 0) - (held.has('l') ? 1 : 0)); }
function stopAll() { held.clear(); releasePad(); send('stop'); }
document.addEventListener('keydown', e => {
  if (e.key === ' ') { e.preventDefault(); stopAll(); return; }
  const k = keyOf(e);
  if (!k) return;
  e.preventDefault(); held.add(k); fromKeys();
});
document.addEventListener('keyup', e => { const k = keyOf(e); if (k) { held.delete(k); fromKeys(); } });

window.addEventListener('blur', stopAll);
document.addEventListener('visibilitychange', () => { if (document.hidden) stopAll(); });

connect();
</script>
</body>
</html>
)page";
