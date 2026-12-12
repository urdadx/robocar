#pragma once

// The phone control page, served at /. Live Pi camera on top, a yellow controller attached
// below (or as grips either side in landscape): joystick to drive, A = boost, B = brake.
// Joystick and button art: Kenney "Mobile Controls" (CC0), www.kenney.nl.
const char PAGE[] = R"page(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#0d0d0f">
<title>RoboCar</title>
<style>
  :root {
    --y:#ffd43b; --y-hi:#ffe176; --y-lo:#f3c21a; --y-deep:#e6b400;
    --ink:#5a4700; --ink-soft:#8a7420; --white:#fffdf6; --dark:#1c1c21;
    --ok:#2fbf71; --bad:#ff4d3d; --font:ui-rounded,"SF Pro Rounded","Nunito","Segoe UI",system-ui,sans-serif;
  }
  * { box-sizing:border-box; }
  html, body { height:100%; margin:0; overflow:hidden; }
  body { background:#0d0d0f; font:600 14px/1.2 var(--font); color:var(--ink);
    user-select:none; -webkit-user-select:none; touch-action:none; overscroll-behavior:none; -webkit-tap-highlight-color:transparent; }
  button { font:inherit; color:inherit; cursor:pointer; touch-action:none; -webkit-tap-highlight-color:transparent; }
  button:focus-visible, #pad:focus-visible { outline:3px solid #1d6fe0; outline-offset:3px; }

  /* Portrait: screen on top, the two halves of the controller side by side below it. */
  .app { height:100dvh; display:grid; grid-template:"screen screen" auto "left right" minmax(0,1fr) / minmax(0,1fr) minmax(0,1fr); }
  /* One yellow body behind both halves, overlapping the bottom of the screen a little. */
  .app::before { content:""; grid-row:2; grid-column:1 / -1; z-index:5; margin-top:-22px; border-radius:26px 26px 0 0;
    background:linear-gradient(180deg, var(--y-hi) 0, var(--y) 70px, var(--y) calc(100% - 40px), var(--y-lo)); box-shadow:0 -6px 20px rgba(0,0,0,.25); }

  /* ---------- screen ---------- */
  .screen { grid-area:screen; position:relative; width:100%; aspect-ratio:4/3; max-height:52dvh; overflow:hidden; background:#000;
    padding-top:env(safe-area-inset-top); }
  .screen img { position:absolute; inset:0; width:100%; height:100%; object-fit:cover; opacity:0; transition:opacity .35s; }
  [data-cam=live] .screen img { opacity:1; }
  .screen::after { content:""; position:absolute; inset:0; pointer-events:none; z-index:3; box-shadow:inset 0 0 60px rgba(0,0,0,.35); transition:box-shadow .15s; }
  [data-brake=on] .screen::after { box-shadow:inset 0 0 0 4px var(--bad), inset 0 0 60px rgba(255,77,61,.35); }
  [data-boost=on] .screen::after { box-shadow:inset 0 0 0 4px var(--y), inset 0 0 60px rgba(255,212,59,.3); }

  .nosignal { position:absolute; inset:0; z-index:2; display:grid; place-content:center; text-align:center; gap:8px; color:#f4f4f6;
    background:
      url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='180' height='180'%3E%3Cfilter id='n'%3E%3CfeTurbulence type='fractalNoise' baseFrequency='.85' numOctaves='2' stitchTiles='stitch'/%3E%3CfeColorMatrix values='0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 .13 0'/%3E%3C/filter%3E%3Crect width='100%25' height='100%25' filter='url(%23n)'/%3E%3C/svg%3E"),
      radial-gradient(120% 100% at 50% 40%, #2a2b31, #111114);
    animation:noise .25s steps(3) infinite; }
  .nosignal b { font-size:17px; letter-spacing:.14em; }
  .nosignal span { font-size:12px; font-weight:500; color:#a9aab3; }
  [data-cam=live] .nosignal { display:none; }

  .hud { position:absolute; left:0; right:0; top:env(safe-area-inset-top); z-index:4; display:flex; justify-content:space-between; padding:10px; pointer-events:none; }
  .chip { display:inline-flex; align-items:center; gap:6px; height:26px; padding:0 10px; border-radius:999px;
    background:rgba(12,12,14,.55); color:#fff; font-size:12px; font-weight:700; letter-spacing:.04em;
    -webkit-backdrop-filter:blur(8px); backdrop-filter:blur(8px); font-variant-numeric:tabular-nums; }
  .chip i { width:8px; height:8px; border-radius:50%; background:#8a8a93; }
  [data-cam=live] #camChip i { background:var(--bad); animation:blink 1.2s steps(2) infinite; }
  [data-link=online] #linkChip i { background:var(--ok); }
  [data-link=connecting] #linkChip i { background:var(--y); animation:blink .8s steps(2) infinite; }
  [data-link=offline] #linkChip i { background:var(--bad); }
  .toast { position:absolute; left:50%; top:50%; z-index:5; transform:translate(-50%,-50%) scale(.9); padding:8px 16px; border-radius:999px;
    background:rgba(12,12,14,.65); color:#fff; font-size:15px; font-weight:800; letter-spacing:.12em;
    -webkit-backdrop-filter:blur(8px); backdrop-filter:blur(8px); opacity:0; transition:opacity .2s, transform .2s; pointer-events:none; }
  .toast.show { opacity:1; transform:translate(-50%,-50%) scale(1); }

  /* ---------- controller ---------- */
  .half { position:relative; z-index:6; min-height:0; display:grid; grid-template-rows:auto 1fr auto; align-items:center; justify-items:center;
    gap:8px; padding:14px 16px max(16px, env(safe-area-inset-bottom)); }
  .left { grid-area:left; margin-top:-22px; }
  .right { grid-area:right; margin-top:-22px; }

  .shoulder { justify-self:stretch; display:flex; }
  .right .shoulder { justify-content:flex-end; }
  .tab { height:34px; min-width:74px; padding:0 14px; border:0; border-radius:12px; background:var(--y-lo);
    color:var(--ink); font-size:12px; font-weight:800; letter-spacing:.06em;
    box-shadow:inset 0 2px 3px rgba(90,71,0,.18), 0 1px 0 rgba(255,255,255,.55); display:inline-flex; align-items:center; justify-content:center; gap:6px; }
  .tab:active, .tab.down { background:var(--y-deep); }
  .tab svg { width:14px; height:14px; }

  .control { display:flex; flex-direction:column; align-items:center; gap:10px; }
  .label { font-size:11px; font-weight:800; letter-spacing:.16em; color:var(--ink-soft); }

  #pad { position:relative; width:min(44vw, 30dvh, 210px); aspect-ratio:1; border-radius:50%; touch-action:none; cursor:grab;
    filter:drop-shadow(0 10px 14px rgba(120,90,0,.32)); }
  #pad > svg { width:100%; height:100%; display:block; }
  #knob { position:absolute; left:50%; top:50%; width:44%; aspect-ratio:1; margin:-22%; pointer-events:none; z-index:1;
    transition:transform .14s cubic-bezier(.3,1.5,.6,1); filter:drop-shadow(0 6px 6px rgba(0,0,0,.45)); }
  #pad.active { cursor:grabbing; }
  #pad.active #knob { transition:none; }
  #knob svg { width:100%; height:100%; display:block; }

  .ab { position:relative; width:min(44vw, 30dvh, 210px); aspect-ratio:1; }
  .btn { position:absolute; width:48%; aspect-ratio:1; padding:0; border:0; background:none; border-radius:50%; transition:transform .07s; }
  .btn svg { display:block; }
  .btn .face { width:100%; height:100%; filter:drop-shadow(0 7px 0 rgba(160,120,0,.55)) drop-shadow(0 12px 12px rgba(120,90,0,.28)); transition:filter .07s; }
  .btn .glyph { position:absolute; inset:31%; width:38%; height:38%; }
  .btn .glyph path { fill:#2b2b33; transition:fill .07s; }
  .btn.down { transform:translateY(6px); }
  .btn.down .face { filter:drop-shadow(0 1px 0 rgba(160,120,0,.55)) drop-shadow(0 3px 4px rgba(120,90,0,.25)); }
  #btnA { right:0; top:4%; }
  #btnB { left:0; bottom:4%; }
  #btnA.down .glyph path { fill:#c99400; }
  #btnB.down .glyph path { fill:var(--bad); }
  .btn .label { position:absolute; left:50%; top:calc(100% + 9px); transform:translateX(-50%); pointer-events:none; white-space:nowrap; }

  /* Gear: a segmented switch. */
  .gears { position:relative; display:grid; grid-template-columns:repeat(3,1fr); width:min(100%, 190px); height:38px; padding:4px; border-radius:999px;
    background:var(--y-lo); box-shadow:inset 0 2px 3px rgba(90,71,0,.2), 0 1px 0 rgba(255,255,255,.55); }
  .gears .thumb { position:absolute; top:4px; bottom:4px; left:4px; width:calc((100% - 8px) / 3); border-radius:999px; background:var(--white);
    box-shadow:0 2px 6px rgba(120,90,0,.3); transition:transform .2s cubic-bezier(.3,1.3,.6,1); }
  .gears button { position:relative; z-index:1; border:0; background:none; font-size:12px; font-weight:800; color:var(--ink-soft); padding:0; }
  .gears button[aria-pressed=true] { color:var(--ink); }

  .status { display:flex; align-items:center; gap:8px; height:38px; font-size:12px; font-weight:700; color:var(--ink-soft); font-variant-numeric:tabular-nums; }
  .status i { width:9px; height:9px; border-radius:50%; background:var(--ink-soft); }
  [data-link=online] .status i { background:var(--ok); box-shadow:0 0 0 3px rgba(47,191,113,.2); }
  [data-link=connecting] .status i { animation:blink .8s steps(2) infinite; }
  [data-link=offline] .status i { background:var(--bad); }

  /* Landscape: the screen in the middle, the halves become grips attached to either side. */
  @media (orientation:landscape) {
    .app { grid-template:"left screen right" 100dvh / minmax(0,1fr) auto minmax(0,1fr); }
    .app::before { display:none; }
    .half { background:linear-gradient(180deg, var(--y-hi), var(--y) 30%, var(--y) 80%, var(--y-lo)); }
    .screen { height:100dvh; width:auto; max-height:none; max-width:52vw; padding-top:0; }
    .hud { top:0; }
    .half { margin:0; padding:14px max(14px, env(safe-area-inset-left)) 14px 14px; }
    .left { border-radius:40px 0 0 40px; margin-right:-18px; padding-right:30px; }
    .right { border-radius:0 40px 40px 0; margin-left:-18px; padding-left:30px; padding-right:max(14px, env(safe-area-inset-right)); }
    .screen { z-index:7; border-radius:18px; }
    #pad { width:min(19vw, 46dvh, 200px); }
    .ab { width:min(19vw, 42dvh, 190px); }
    .gears { height:34px; }
    .gears button { font-size:11px; }
    .shoulder { justify-content:center !important; }
  }

  @keyframes blink { 50% { opacity:.3; } }
  @keyframes noise { 0% { background-position:0 0,0 0; } 33% { background-position:-37px 61px,0 0; } 66% { background-position:83px -29px,0 0; } }
  @media (prefers-reduced-motion:reduce) { *, *::after { animation:none !important; transition:none !important; } }
</style>
</head>
<body>
<!-- Shared art (Kenney Mobile Controls, CC0). Kept in the DOM, not display:none, so the gradients render. -->
<svg width="0" height="0" style="position:absolute" aria-hidden="true">
  <defs>
    <linearGradient id="gPad" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 0.078125 -0.078125 0 64 64)"><stop offset="0" stop-color="#333341"/><stop offset="1" stop-color="#1E1E23"/></linearGradient>
    <linearGradient id="gLight0" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 0.0390625 -0.0390625 0 32 32)"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#E9E4D4"/></linearGradient>
    <linearGradient id="gLight1" gradientUnits="userSpaceOnUse" x1="-819.2" x2="819.2" gradientTransform="matrix(0 -0.0390625 -0.0390625 0 32 32)"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#E9E4D4"/></linearGradient>
    <symbol id="kButton" viewBox="0 0 64 64">
      <path fill="url(#gLight0)" d="M64 32Q64 45.25 54.6 54.6 45.25 64 32 64 18.75 64 9.35 54.6 0 45.25 0 32 0 18.75 9.35 9.35 18.75 0 32 0 45.25 0 54.6 9.35 64 18.75 64 32M58 32Q58 21.25 50.35 13.6 42.75 6 32 6 21.25 6 13.6 13.6 6 21.25 6 32 6 42.75 13.6 50.35 21.25 58 32 58 42.75 58 50.35 50.4L50.4 50.35Q58 42.75 58 32"/>
      <path fill="#FBF8EE" stroke="#FFFFFF" d="M58 32Q58 42.75 50.4 50.35L50.35 50.4Q42.75 58 32 58 21.25 58 13.6 50.35 6 42.75 6 32 6 21.25 13.6 13.6 21.25 6 32 6 42.75 6 50.35 13.6 58 21.25 58 32"/>
    </symbol>
  </defs>
</svg>

<div class="app" id="app" data-link="connecting" data-cam="off" data-boost="off" data-brake="off">
  <section class="screen" id="screen">
    <img id="cam" alt="Live view from the car's camera">
    <div class="nosignal"><b>NO SIGNAL</b><span id="camHint">Looking for the camera&hellip;</span></div>
    <div class="hud">
      <span class="chip" id="camChip"><i></i><span id="camState">NO CAM</span></span>
      <span class="chip" id="linkChip"><i></i><span id="linkState">CAR</span></span>
    </div>
    <div class="toast" id="toast"></div>
  </section>

  <section class="half left">
    <div class="shoulder"><button class="tab" id="camBtn" type="button" title="Set camera address">
      <svg viewBox="0 0 24 24" aria-hidden="true"><path fill="currentColor" d="M9 4 7.2 6H4a2 2 0 0 0-2 2v10a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-3.2L15 4H9Zm3 5a4 4 0 1 1 0 8 4 4 0 0 1 0-8Z"/></svg>CAMERA</button></div>
    <div class="control">
      <div id="pad" tabindex="0" role="application" aria-label="Drive joystick. Arrow keys or W A S D also drive.">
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
      <span class="label">DRIVE</span>
    </div>
    <div class="gears" role="group" aria-label="Gear">
      <span class="thumb" id="gearThumb"></span>
      <button type="button" data-gear="0">40%</button>
      <button type="button" data-gear="1">70%</button>
      <button type="button" data-gear="2">100%</button>
    </div>
  </section>

  <section class="half right">
    <div class="shoulder"><button class="tab" id="fullBtn" type="button" title="Full screen">
      <svg viewBox="0 0 24 24" aria-hidden="true"><path fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/></svg>FULL</button></div>
    <div class="control">
      <div class="ab">
        <button class="btn" id="btnA" type="button" aria-label="A: boost. Hold for full speed.">
          <svg class="face" aria-hidden="true"><use href="#kButton"/></svg>
          <svg class="glyph" viewBox="0 0 48 48" aria-hidden="true"><path d="M34.15 44.75L31.45 38 16.55 38 13.85 44.75 13.15 45.65 12 46 4 46Q3.35 46 2.8 45.6L2.1 44.55Q1.9 43.9 2.15 43.25L18.15 3.25Q18.35 2.7 18.9 2.35 19.4 2 20 2L28 2Q28.6 2 29.15 2.35L29.85 3.25 45.85 43.25Q46.1 43.9 45.95 44.55L45.2 45.6Q44.65 46 44 46L36 46 34.9 45.65Q34.35 45.3 34.15 44.75M24 16.7L19.9 27 28.15 27 24 16.7"/></svg>
          <span class="label">BOOST</span>
        </button>
        <button class="btn" id="btnB" type="button" aria-label="B: brake. Hold to stop the car.">
          <svg class="face" aria-hidden="true"><use href="#kButton"/></svg>
          <svg class="glyph" viewBox="0 0 48 48" aria-hidden="true"><path d="M28 2Q33.75 2 37.85 6.1L37.95 6.2Q42 10.25 42 16 42 20.5 39.55 24 42 27.5 42 32 42 37.75 37.95 41.85L37.85 41.95Q33.75 46 28 46L8 46Q7.15 46 6.6 45.45 6 44.85 6 44L6 4Q6 3.15 6.6 2.6 7.15 2 8 2L28 2M28 29L17 29 17 35 28 35Q29.2 35 30 34.2L30.2 34Q31 33.2 31 32 31 30.9 30.4 30.1L30.1 29.9Q29.2 29 28 29M31 16Q31 14.8 30.2 14L30 13.8Q29.2 13 28 13L17 13 17 19 28 19Q29.2 19 30.1 18.1L30.4 17.9Q31 17.1 31 16"/></svg>
          <span class="label">BRAKE</span>
        </button>
      </div>
    </div>
    <div class="status" aria-live="polite"><i></i><span id="statusText">Connecting&hellip;</span></div>
  </section>
</div>

<script>
// Where the Pi camera stream lives. Override with ?cam=http://host:8000/stream or the CAMERA button.
const DEFAULT_CAM = 'http://pi.local:8000/stream';
const GEARS = [40, 70, 100];

const $ = id => document.getElementById(id);
const app = $('app'), pad = $('pad'), knob = $('knob'), cam = $('cam');

let ws, throttle = 0, steer = 0, active = false, boost = false, brake = false;
let gear = Math.min(Number(localStorage.getItem('robocar.gear') ?? 1), GEARS.length - 1);

const buzz = ms => navigator.vibrate && navigator.vibrate(ms);

let toastTimer;
function toast(text) {
  const t = $('toast'); t.textContent = text; t.classList.add('show');
  clearTimeout(toastTimer); toastTimer = setTimeout(() => t.classList.remove('show'), 900);
}

// ---------- car link ----------
function setLink(state, chip, status) {
  app.dataset.link = state;
  $('linkState').textContent = chip;
  $('statusText').textContent = status;
}

function connect() {
  ws = new WebSocket(`ws://${location.host}/ws`);
  ws.onopen = () => setLink('online', 'CAR', 'Car connected');
  ws.onclose = () => { setLink('offline', 'NO CAR', 'Reconnecting…'); setTimeout(connect, 1000); };
  ws.onmessage = e => {
    const [kind, value] = e.data.split(' ');
    if (kind !== 'pong') return;
    const ms = Math.round(performance.now() - Number(value));
    $('linkState').textContent = `${ms} ms`;
    $('statusText').textContent = `Car connected · ${ms} ms`;
  };
}

function send(text) { if (ws && ws.readyState === WebSocket.OPEN) ws.send(text); }

// ---------- driving ----------
function limit() { return boost ? 100 : GEARS[gear]; }
function command() {
  if (brake) return [0, 0];
  return [Math.round(throttle * limit()), Math.round(steer * limit())];
}

function setInput(t, s) {
  const wasActive = active;
  throttle = t; steer = s;
  active = t !== 0 || s !== 0;
  const [ct, cs] = command();
  if (active && !brake) send(`drive ${ct} ${cs}`);
  else if (wasActive) send('stop');
}

// Keep sending while driving so the car's 400 ms safety timeout never trips.
setInterval(() => {
  if (brake) { send('stop'); return; }
  if (active) { const [ct, cs] = command(); send(`drive ${ct} ${cs}`); }
}, 100);
setInterval(() => send(`ping ${Math.round(performance.now())}`), 1000);

function setGear(g, announce) {
  gear = g;
  localStorage.setItem('robocar.gear', gear);
  $('gearThumb').style.transform = `translateX(${gear * 100}%)`;
  document.querySelectorAll('.gears button').forEach(b => b.setAttribute('aria-pressed', Number(b.dataset.gear) === gear));
  setInput(throttle, steer);
  if (announce) toast(`GEAR ${GEARS[gear]}%`);
}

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

// ---------- buttons ----------
// Hold buttons: act on press, undo on release, even if the finger slides off.
function holdButton(el, onDown, onUp) {
  el.addEventListener('pointerdown', e => {
    e.preventDefault();
    try { el.setPointerCapture(e.pointerId); } catch {}
    el.classList.add('down'); buzz(12); onDown();
  });
  const up = () => { if (!el.classList.contains('down')) return; el.classList.remove('down'); onUp(); };
  el.addEventListener('pointerup', up);
  el.addEventListener('pointercancel', up);
  el.addEventListener('keydown', e => { if ((e.key === 'Enter' || e.key === ' ') && !e.repeat) { e.preventDefault(); e.stopPropagation(); el.classList.add('down'); onDown(); } });
  el.addEventListener('keyup', e => { if (e.key === 'Enter' || e.key === ' ') { e.stopPropagation(); up(); } });
}

function setBoost(on) { boost = on; app.dataset.boost = on ? 'on' : 'off'; setInput(throttle, steer); if (on) toast('BOOST'); }
function setBrake(on) { brake = on; app.dataset.brake = on ? 'on' : 'off'; if (on) { send('stop'); toast('BRAKE'); } else setInput(throttle, steer); }
function toggleFullscreen() {
  if (document.fullscreenElement) document.exitFullscreen();
  else document.documentElement.requestFullscreen?.().catch(() => {});
}

holdButton($('btnA'), () => setBoost(true), () => setBoost(false));
holdButton($('btnB'), () => setBrake(true), () => setBrake(false));
document.querySelectorAll('.gears button').forEach(b => b.addEventListener('click', () => { buzz(8); setGear(Number(b.dataset.gear), true); }));
$('fullBtn').addEventListener('click', () => { buzz(8); toggleFullscreen(); });

// ---------- keyboard ----------
const held = new Set();
const keyMap = { ArrowUp:'f', w:'f', ArrowDown:'b', s:'b', ArrowLeft:'l', a:'l', ArrowRight:'r', d:'r' };
const keyOf = e => keyMap[e.key.length === 1 ? e.key.toLowerCase() : e.key];
function fromKeys() { setInput((held.has('f') ? 1 : 0) - (held.has('b') ? 1 : 0), (held.has('r') ? 1 : 0) - (held.has('l') ? 1 : 0)); }
document.addEventListener('keydown', e => {
  if (e.repeat && !keyOf(e)) return;
  if (e.key === ' ') { e.preventDefault(); if (!brake) setBrake(true); return; }
  if (e.key === 'Shift') { if (!boost) setBoost(true); return; }
  if (e.key === 'q' || e.key === 'Q') { setGear((gear + 1) % GEARS.length, true); return; }
  if (e.key >= '1' && e.key <= String(GEARS.length)) { setGear(Number(e.key) - 1, true); return; }
  const k = keyOf(e);
  if (!k) return;
  e.preventDefault(); held.add(k); fromKeys();
});
document.addEventListener('keyup', e => {
  if (e.key === ' ') { setBrake(false); return; }
  if (e.key === 'Shift') { setBoost(false); return; }
  const k = keyOf(e);
  if (k) { held.delete(k); fromKeys(); }
});

function stopAll() { held.clear(); releasePad(); if (boost) setBoost(false); send('stop'); }
window.addEventListener('blur', stopAll);
document.addEventListener('visibilitychange', () => { if (document.hidden) stopAll(); });

// ---------- camera ----------
const params = new URLSearchParams(location.search);
if (params.get('cam')) localStorage.setItem('robocar.cam', params.get('cam'));
let camUrl = localStorage.getItem('robocar.cam') || DEFAULT_CAM;
let camRetry;

function setCam(state) {
  app.dataset.cam = state;
  $('camState').textContent = state === 'live' ? 'LIVE' : 'NO CAM';
}

function loadCam() {
  clearTimeout(camRetry);
  setCam('off');
  $('camHint').textContent = `Looking for ${new URL(camUrl, location.href).host}…`;
  cam.src = camUrl + (camUrl.includes('?') ? '&' : '?') + 't=' + Date.now();
}
// An MJPEG stream may never fire 'load', so watch for the first frame instead.
setInterval(() => { if (app.dataset.cam !== 'live' && cam.naturalWidth > 0) setCam('live'); }, 250);
cam.addEventListener('error', () => {
  setCam('off');
  $('camHint').textContent = 'Tap CAMERA to set its address';
  camRetry = setTimeout(loadCam, 3000);
});

$('camBtn').addEventListener('click', () => {
  const next = prompt('Camera stream address', camUrl);
  if (next === null) return;
  camUrl = next.trim() || DEFAULT_CAM;
  localStorage.setItem('robocar.cam', camUrl);
  loadCam();
});

setGear(gear, false);
loadCam();
connect();
</script>
</body>
</html>
)page";
