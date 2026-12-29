#pragma once

// The backup phone control page, served at /, for when the Pi's own page isn't open. The camera
// screen asks the Pi (pi.local) for video, so it shows the live view when the Pi is on and
// "No camera" when it's off. Below it: the joystick and the wheel gauges.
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

  /* The camera screen on top, then the yellow controller, as one column centred on the page. */
  .app { width:min(100%, 428px); display:flex; flex-direction:column; gap:18px; }
  .card { position:relative; isolation:isolate; display:flex; flex-direction:column; gap:18px; padding:16px 20px 18px; border-radius:30px;
    background:
      radial-gradient(120% 70% at 30% 0%, rgba(255,255,255,.55), rgba(255,255,255,0) 60%),
      linear-gradient(180deg, #ffe066 0%, var(--y) 50%, #fcc81f 100%);
    box-shadow:
      inset 0 2px 0 rgba(255,255,255,.85), inset 0 0 0 1px rgba(255,255,255,.25),
      0 1px 2px rgba(0,0,0,.08), 0 12px 28px -8px rgba(0,0,0,.18); }
  /* Soft sheen along the top edge, as on the Pi controller. */
  .card::before { content:""; position:absolute; inset:0; border-radius:inherit; pointer-events:none; z-index:-1;
    background:radial-gradient(ellipse 75% 38% at 50% 2%, rgba(255,255,255,.5), rgba(255,255,255,0) 72%); }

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

  /* Camera screen: a glossy black bezel with a silver screw in each corner, like the Pi page's. */
  .screen { --in:18px; --screw:18px; --sp:calc(var(--in) * .625 - var(--screw) / 2);
    position:relative; aspect-ratio:4/3; border-radius:12px; overflow:hidden; isolation:isolate;
    box-shadow:inset 0 1.5px 0 rgba(255,255,255,.28), inset 0 -3px 0 rgba(0,0,0,.55), 0 1px 2px rgba(0,0,0,.1), 0 12px 28px rgba(0,0,0,.22);
    background:
    url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Cdefs%3E%3CradialGradient id='h' cx='35%' cy='30%' r='80%'%3E%3Cstop offset='0' stop-color='%23f6f6f8'/%3E%3Cstop offset='.4' stop-color='%23b3b5bc'/%3E%3Cstop offset='1' stop-color='%2345474d'/%3E%3C/radialGradient%3E%3C/defs%3E%3Ccircle cx='12' cy='12.9' r='10.6' fill='%23000' opacity='.6'/%3E%3Ccircle cx='12' cy='12' r='10' fill='%232a2b30'/%3E%3Ccircle cx='12' cy='12' r='9' fill='url(%23h)'/%3E%3Cg transform='rotate(22 12 12)' stroke-linecap='round'%3E%3Cpath d='M12 6.2v11.6M6.2 12h11.6' stroke='%231f2024' stroke-width='2.4'/%3E%3Cpath d='M12.9 7v3.9M17 12.9h-3.9' stroke='%23fff' stroke-opacity='.45' stroke-width='.7'/%3E%3C/g%3E%3C/svg%3E") left var(--sp) top var(--sp) / var(--screw) no-repeat,
    url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Cdefs%3E%3CradialGradient id='h' cx='35%' cy='30%' r='80%'%3E%3Cstop offset='0' stop-color='%23f6f6f8'/%3E%3Cstop offset='.4' stop-color='%23b3b5bc'/%3E%3Cstop offset='1' stop-color='%2345474d'/%3E%3C/radialGradient%3E%3C/defs%3E%3Ccircle cx='12' cy='12.9' r='10.6' fill='%23000' opacity='.6'/%3E%3Ccircle cx='12' cy='12' r='10' fill='%232a2b30'/%3E%3Ccircle cx='12' cy='12' r='9' fill='url(%23h)'/%3E%3Cg transform='rotate(-14 12 12)' stroke-linecap='round'%3E%3Cpath d='M12 6.2v11.6M6.2 12h11.6' stroke='%231f2024' stroke-width='2.4'/%3E%3Cpath d='M12.9 7v3.9M17 12.9h-3.9' stroke='%23fff' stroke-opacity='.45' stroke-width='.7'/%3E%3C/g%3E%3C/svg%3E") right var(--sp) top var(--sp) / var(--screw) no-repeat,
    url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Cdefs%3E%3CradialGradient id='h' cx='35%' cy='30%' r='80%'%3E%3Cstop offset='0' stop-color='%23f6f6f8'/%3E%3Cstop offset='.4' stop-color='%23b3b5bc'/%3E%3Cstop offset='1' stop-color='%2345474d'/%3E%3C/radialGradient%3E%3C/defs%3E%3Ccircle cx='12' cy='12.9' r='10.6' fill='%23000' opacity='.6'/%3E%3Ccircle cx='12' cy='12' r='10' fill='%232a2b30'/%3E%3Ccircle cx='12' cy='12' r='9' fill='url(%23h)'/%3E%3Cg transform='rotate(57 12 12)' stroke-linecap='round'%3E%3Cpath d='M12 6.2v11.6M6.2 12h11.6' stroke='%231f2024' stroke-width='2.4'/%3E%3Cpath d='M12.9 7v3.9M17 12.9h-3.9' stroke='%23fff' stroke-opacity='.45' stroke-width='.7'/%3E%3C/g%3E%3C/svg%3E") left var(--sp) bottom var(--sp) / var(--screw) no-repeat,
    url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'%3E%3Cdefs%3E%3CradialGradient id='h' cx='35%' cy='30%' r='80%'%3E%3Cstop offset='0' stop-color='%23f6f6f8'/%3E%3Cstop offset='.4' stop-color='%23b3b5bc'/%3E%3Cstop offset='1' stop-color='%2345474d'/%3E%3C/radialGradient%3E%3C/defs%3E%3Ccircle cx='12' cy='12.9' r='10.6' fill='%23000' opacity='.6'/%3E%3Ccircle cx='12' cy='12' r='10' fill='%232a2b30'/%3E%3Ccircle cx='12' cy='12' r='9' fill='url(%23h)'/%3E%3Cg transform='rotate(8 12 12)' stroke-linecap='round'%3E%3Cpath d='M12 6.2v11.6M6.2 12h11.6' stroke='%231f2024' stroke-width='2.4'/%3E%3Cpath d='M12.9 7v3.9M17 12.9h-3.9' stroke='%23fff' stroke-opacity='.45' stroke-width='.7'/%3E%3C/g%3E%3C/svg%3E") right var(--sp) bottom var(--sp) / var(--screw) no-repeat,
      linear-gradient(180deg, rgba(255,255,255,.2), rgba(255,255,255,.05) 38%, #0000 52%),
      radial-gradient(120% 60% at 30% 0%, rgba(255,255,255,.12), #0000 60%),
      linear-gradient(180deg, #2e2e34, #141417 60%, #0a0a0c); }
  .screen > video, .screen > .empty, .screen > .chip { position:absolute; }
  .screen > video, .screen > .empty { inset:var(--in); width:calc(100% - 2 * var(--in)); height:calc(100% - 2 * var(--in));
    border-radius:5px; object-fit:cover; background:#0b0b0d; }
  .screen > video { opacity:0; transition:opacity .4s; }
  .screen { touch-action:none; cursor:ew-resize; }
  .screen.live > video { opacity:1; }
  .screen > .empty { display:grid; place-content:center; justify-items:center; gap:6px; text-align:center; }
  .screen.live > .empty { display:none; }
  .empty b { font-size:14px; font-weight:700; color:#d8d8de; }
  .empty span { font-size:12px; font-weight:600; color:#8e8e98; }
  .screen::after { content:""; position:absolute; inset:var(--in); border-radius:5px; pointer-events:none; z-index:2;
    box-shadow:inset 0 0 0 1px rgba(0,0,0,.7), inset 0 2px 6px rgba(0,0,0,.5), 0 0 0 1px rgba(255,255,255,.08); }
  .chip { top:calc(var(--in) + 10px); left:calc(var(--in) + 10px); z-index:3; display:inline-flex; align-items:center; gap:6px;
    height:24px; padding:0 10px; border-radius:999px; background:rgba(15,15,18,.55); color:#fff; font-size:11px; font-weight:800;
    letter-spacing:.04em; -webkit-backdrop-filter:blur(10px); backdrop-filter:blur(10px); }
  .chip i { width:7px; height:7px; border-radius:50%; background:#9a9aa3; }
  .screen.live .chip i { background:var(--bad); animation:blink 1.2s steps(2) infinite; }


  @keyframes blink { 50% { opacity:.3; } }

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
  <section class="screen" id="screen">
    <video id="cam" autoplay muted playsinline disablepictureinpicture aria-label="Live view from the car's camera"></video>
    <div class="empty"><b>No camera</b><span id="camHint">Looking for the Pi&hellip;</span></div>
    <span class="chip"><i></i><span id="liveTxt">NO VIDEO</span></span>
  </section>

  <div class="card">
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

// ---------- camera ----------
// The camera is on the Pi, which streams it over WebRTC. Post an offer to the Pi and play the
// answer's track; retry while the Pi is off. ?pi=<host> for a Pi with another name.
const PI = new URLSearchParams(location.search).get('pi') || 'pi.local';
function initVideo() {
  const box = $('screen'), el = $('cam');
  let pc, retry;
  async function start() {
    clearTimeout(retry);
    if (pc) pc.close();
    const mine = pc = new RTCPeerConnection();
    const tr = pc.addTransceiver('video', { direction:'recvonly' });
    // Play frames as soon as they arrive instead of building up a smoothing buffer.
    if ('jitterBufferTarget' in tr.receiver) tr.receiver.jitterBufferTarget = 0;
    pc.ontrack = e => { el.srcObject = new MediaStream([e.track]); el.play().catch(() => {}); };
    pc.onconnectionstatechange = () => {
      if (mine === pc && ['failed', 'disconnected', 'closed'].includes(pc.connectionState)) again();
    };
    try {
      await pc.setLocalDescription(await pc.createOffer());
      await new Promise(done => {
        if (pc.iceGatheringState === 'complete') return done();
        pc.addEventListener('icegatheringstatechange', () => pc.iceGatheringState === 'complete' && done());
        setTimeout(done, 1500);
      });
      // text/plain keeps this a "simple" cross-site request, so the browser skips the preflight.
      const res = await fetch(`http://${PI}/webrtc`, { method:'POST', headers:{ 'Content-Type':'text/plain' }, body:pc.localDescription.sdp });
      if (!res.ok) throw new Error(await res.text());
      await pc.setRemoteDescription({ type:'answer', sdp:await res.text() });
      $('camHint').textContent = 'Starting the camera…';
    } catch { $('camHint').textContent = `Pi not found at ${PI}`; again(); }
  }
  function again() { box.classList.remove('live'); $('liveTxt').textContent = 'NO VIDEO'; clearTimeout(retry); retry = setTimeout(start, 3000); }
  el.addEventListener('playing', () => { box.classList.add('live'); $('liveTxt').textContent = 'LIVE'; });
  start();
}

// ---------- turning the camera ----------
// Drag left or right on the picture to turn the camera; double-tap to face ahead again.
function initLook() {
  const box = $('screen');
  let look = 0, from = 0, startX = null, moved = false, lastTap = 0, timer = 0;
  // At most 20 commands a second, always ending on the newest position.
  const turn = v => {
    look = Math.max(-100, Math.min(100, v));
    if (!timer) timer = setTimeout(() => { timer = 0; send(`look ${Math.round(look)}`); }, 50);
  };
  box.addEventListener('pointerdown', e => {
    if (startX !== null) return;
    try { box.setPointerCapture(e.pointerId); } catch {}
    startX = e.clientX; from = look; moved = false;
  });
  box.addEventListener('pointermove', e => {
    if (startX === null) return;
    const dx = e.clientX - startX;
    if (Math.abs(dx) > 6) moved = true;
    if (moved) turn(from + dx / box.clientWidth * 200);
  });
  box.addEventListener('pointerup', e => {
    if (startX !== null && !moved) {
      if (e.timeStamp - lastTap < 350) { buzz(8); turn(0); }
      lastTap = e.timeStamp;
    }
    startX = null;
  });
  box.addEventListener('pointercancel', () => { startX = null; });
}

connect();
initVideo();
initLook();
</script>
</body>
</html>
)page";
