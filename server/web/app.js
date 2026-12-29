// One WebSocket to the Pi carries everything: joystick commands go up (~10 a second while
// driving), status comes down whenever it changes. Video is separate, over WebRTC.
window.robocar = (() => {
  let ws, throttle = 0, steer = 0, active = false, topSpeed = 70;
  const $ = id => document.getElementById(id);
  const send = t => { if (ws && ws.readyState === 1) ws.send(t); };
  const buzz = ms => navigator.vibrate && navigator.vibrate(ms);

  function connect() {
    ws = new WebSocket(`${location.protocol === 'https:' ? 'wss' : 'ws'}://${location.host}/ws`);
    ws.onmessage = e => {
      const m = JSON.parse(e.data);
      if (m.type === 'status') render(m);
    };
    ws.onclose = () => { render({ car: { online: false }, cam: { online: false } }); setTimeout(connect, 1000); };
  }

  // Put the Pi's status on the page.
  const bars = rtt => rtt <= 20 ? 4 : rtt <= 60 ? 3 : rtt <= 150 ? 2 : 1;
  function render({ car, cam, pi }) {
    const ro = (id, html, cls) => { const el = $(id); el.innerHTML = html; el.className = cls || ''; };
    ro('roPing', car.online ? `${car.rtt}<i>ms</i>` : 'OFF', !car.online ? 'bad' : car.rtt <= 60 ? 'ok' : car.rtt <= 150 ? 'warn' : 'bad');
    ro('roFps', cam.online ? `${Math.round(cam.fps)}<i>fps</i>` : '--', cam.online ? (cam.fps >= 20 ? 'ok' : 'warn') : '');
    ro('roTemp', pi && pi.temp ? `${Math.round(pi.temp)}<i>°C</i>` : '--', pi && pi.temp ? (pi.temp < 65 ? '' : pi.temp < 78 ? 'warn' : 'bad') : '');
    $('liveTxt').textContent = cam.online ? 'LIVE' : 'NO VIDEO';
    const chip = $('carChip');
    chip.dataset.bars = car.online ? bars(car.rtt) : 0;
    chip.classList.toggle('off', !car.online);
    chip.title = car.online ? `Car link: ${car.rtt} ms` : 'Car offline';
  }

  // Top speed: remembered on this device.
  function initSpeed() {
    const el = $('speed');
    const apply = () => {
      const v = +el.value;
      topSpeed = v;
      $('speedVal').textContent = v + '%';
      el.style.setProperty('--fill', ((v - 20) / 80 * 100) + '%');
      localStorage.setItem('robocar.speed', v);
      setInput(throttle, steer);
    };
    el.value = localStorage.getItem('robocar.speed') || 70;
    el.addEventListener('input', apply);
    apply();
  }

  // Steering flips in reverse, like a car: back-left swings the back of the car to the left.
  // Spinning in place (no throttle) is unchanged.
  function command() {
    const s = throttle < 0 ? -steer : steer;
    return [Math.round(throttle * topSpeed), Math.round(s * topSpeed)];
  }

  // Wheel gauges: SEGS forward segments above the centre line, SEGS reverse below.
  // gauges.L/R hold forward segments (centre outward) then reverse ones (centre outward).
  const SEGS = 5, gauges = {};
  function initGauges() {
    for (const id of ['L', 'R']) {
      const el = $('gauge' + id), fwd = [], rev = [];
      for (let i = 0; i < SEGS; i++) {
        const f = document.createElement('i'), r = document.createElement('i');
        // Segment i counts outward from the centre line: 0-1 green, 2-3 amber, 4 red.
        f.className = r.className = i >= SEGS - 1 ? 'hi' : i >= 2 ? 'mid' : '';
        fwd.push(f); rev.push(r);
      }
      el.append(...[...fwd].reverse(), document.createElement('hr'), ...rev);
      gauges[id] = [...fwd, ...rev];
    }
  }

  // Power-on: LEDs sweep out from the centre line and back once, like a device switching on.
  function bootSweep() {
    if (matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    const start = performance.now(), ms = 900;
    (function frame(now) {
      if (active) return;                       // the driver has taken over
      const p = Math.min(1, (now - start) / ms), lit = Math.sin(p * Math.PI) * SEGS;
      for (const id of ['L', 'R']) gauges[id].forEach((seg, i) =>
        seg.style.setProperty('--a', Math.max(0, Math.min(1, lit - i % SEGS)).toFixed(2)));
      if (p < 1) requestAnimationFrame(frame); else showWheels(0, 0);
    })(start);
  }

  // Same mixing as the car, so the wheel gauges show what the motors will do.
  function showWheels(t, s) {
    let l = t + s, r = t - s;
    const peak = Math.max(Math.abs(l), Math.abs(r));
    if (peak > 100) { l = l * 100 / peak; r = r * 100 / peak; }
    for (const [id, v] of [['L', l], ['R', r]]) {
      // Light segments outward from the centre line; the last one lights partly.
      gauges[id].forEach((seg, i) => {
        const n = i % SEGS, fwd = i < SEGS;
        const share = (fwd ? v : -v) / (100 / SEGS) - n;
        seg.style.setProperty('--a', Math.max(0, Math.min(1, share)).toFixed(2));
      });
      $('val' + id).textContent = Math.round(v) + '%';
    }
  }

  function setInput(t, s) {
    const was = active;
    throttle = t; steer = s; active = t !== 0 || s !== 0;
    const [ct, cs] = command();
    showWheels(ct, cs);
    if (active) send(`drive ${ct} ${cs}`); else if (was) send('stop');
  }

  // Keep sending while driving so the car's 400 ms safety stop never trips.
  setInterval(() => { if (active) { const [ct, cs] = command(); send(`drive ${ct} ${cs}`); } }, 100);

  // Cross controls: 8 directions from where the thumb is on the D-pad, always at top speed.
  function initDpad() {
    const el = $('dpad');
    let down = false;
    const show = (t, s) => { el.classList.toggle('u', t > 0); el.classList.toggle('d', t < 0); el.classList.toggle('l', s < 0); el.classList.toggle('r', s > 0); };
    function read(e) {
      const r = el.getBoundingClientRect();
      const x = e.clientX - (r.left + r.width / 2), y = e.clientY - (r.top + r.height / 2), d = Math.hypot(x, y);
      let t = 0, s = 0;
      if (d > r.width * 0.08) {                  // a small dead spot over the centre hub
        const k = Math.sin(Math.PI / 8);         // 22.5 degrees either side of each direction
        t = -y / d > k ? 1 : -y / d < -k ? -1 : 0;
        s = x / d > k ? 1 : x / d < -k ? -1 : 0;
      }
      show(t, s);
      if (t !== throttle || s !== steer) { if (t || s) buzz(6); setInput(t, s); }
    }
    const up = () => { down = false; show(0, 0); setInput(0, 0); };
    el.addEventListener('pointerdown', e => { e.preventDefault(); try { el.setPointerCapture(e.pointerId); } catch {} down = true; read(e); });
    el.addEventListener('pointermove', e => { if (down) read(e); });
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
  }

  // Analog joystick or cross D-pad, remembered on this device.
  // Fullscreen: hides the browser bars. iPhones' Safari doesn't allow it for pages, only for videos.
  const fsEl = () => document.fullscreenElement || document.webkitFullscreenElement;
  function toggleFullscreen() {
    const root = document.documentElement;
    if (fsEl()) (document.exitFullscreen || document.webkitExitFullscreen).call(document);
    else (root.requestFullscreen || root.webkitRequestFullscreen).call(root, { navigationUI: 'hide' })?.catch?.(() => { $('fsHint').textContent = 'This browser blocked fullscreen. Try again, or add RoboCar to your home screen.'; });
  }
  function initFullscreen() {
    const sw = $('fsSwitch'), root = document.documentElement;
    if (!root.requestFullscreen && !root.webkitRequestFullscreen) {
      sw.disabled = true;
      $('fsHint').textContent = "This browser doesn't allow fullscreen for pages. On iPhone, tap Share, then Add to Home Screen to open RoboCar without browser bars.";
      return;
    }
    const sync = () => sw.setAttribute('aria-checked', !!fsEl());
    document.addEventListener('fullscreenchange', sync);
    document.addEventListener('webkitfullscreenchange', sync);
  }

  function setControls(mode) {
    if (mode !== 'cross') mode = 'analog';
    $('padCard').classList.toggle('mode-cross', mode === 'cross');
    document.querySelectorAll('.seg [data-mode]').forEach(b => b.setAttribute('aria-checked', b.dataset.mode === mode));
    localStorage.setItem('robocar.controls', mode);
    setInput(0, 0);
  }

  function initPad() {
    const pad = $('pad'), knob = $('knob');
    const moveKnob = (x, y) => { knob.style.transform = `translate(${x}px, ${y}px)`; };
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
    const release = () => { pad.classList.remove('active'); moveKnob(0, 0); setInput(0, 0); };
    pad.addEventListener('pointerdown', e => { e.preventDefault(); try { pad.setPointerCapture(e.pointerId); } catch {} pad.classList.add('active'); buzz(8); fromPointer(e); });
    pad.addEventListener('pointermove', e => { if (pad.classList.contains('active')) fromPointer(e); });
    pad.addEventListener('pointerup', release);
    pad.addEventListener('pointercancel', release);

    const held = new Set();
    const map = { ArrowUp:'f', w:'f', ArrowDown:'b', s:'b', ArrowLeft:'l', a:'l', ArrowRight:'r', d:'r' };
    const keyOf = e => map[e.key.length === 1 ? e.key.toLowerCase() : e.key];
    const fromKeys = () => setInput((held.has('f') ? 1 : 0) - (held.has('b') ? 1 : 0), (held.has('r') ? 1 : 0) - (held.has('l') ? 1 : 0));
    document.addEventListener('keydown', e => {
      if (e.target.matches('input')) return;
      if (e.key === ' ') { e.preventDefault(); held.clear(); release(); send('stop'); return; }
      const k = keyOf(e); if (!k) return;
      e.preventDefault(); held.add(k); fromKeys();
    });
    document.addEventListener('keyup', e => { const k = keyOf(e); if (k) { held.delete(k); fromKeys(); } });
    const stopAll = () => { held.clear(); release(); send('stop'); };
    window.addEventListener('blur', stopAll);
    document.addEventListener('visibilitychange', () => { if (document.hidden) stopAll(); });
  }

  // Camera over WebRTC: post an offer to the Pi, get its answer back, play the track.
  // Reconnects on its own if the link drops.
  function initVideo() {
    const box = $('video'), el = $('cam');
    let pc, retry;

    async function start() {
      clearTimeout(retry);
      if (pc) pc.close();
      const mine = pc = new RTCPeerConnection();
      const tr = pc.addTransceiver('video', { direction: 'recvonly' });
      // Play frames as soon as they arrive instead of building up a smoothing buffer.
      if ('jitterBufferTarget' in tr.receiver) tr.receiver.jitterBufferTarget = 0;
      else if ('playoutDelayHint' in tr.receiver) tr.receiver.playoutDelayHint = 0;
      pc.ontrack = e => { el.srcObject = new MediaStream([e.track]); el.play().catch(() => {}); };
      pc.onconnectionstatechange = () => {
        // Ignore the old connection being closed when we replace it.
        if (mine === pc && ['failed', 'disconnected', 'closed'].includes(pc.connectionState)) again();
      };
      try {
        await pc.setLocalDescription(await pc.createOffer());
        // Wait for our network candidates so the offer is complete (fast on a LAN).
        await new Promise(done => {
          if (pc.iceGatheringState === 'complete') return done();
          pc.addEventListener('icegatheringstatechange', () => pc.iceGatheringState === 'complete' && done());
          setTimeout(done, 1500);
        });
        const res = await fetch('/webrtc', { method: 'POST', headers: { 'Content-Type': 'application/sdp' }, body: pc.localDescription.sdp });
        if (!res.ok) throw new Error(await res.text());
        await pc.setRemoteDescription({ type: 'answer', sdp: await res.text() });
      } catch (err) { console.warn('video:', err); again(); }
    }
    function again() { box.classList.remove('live'); clearTimeout(retry); retry = setTimeout(start, 2000); }

    el.addEventListener('playing', () => box.classList.add('live'));
    start();
  }

  // Turning the camera: drag the picture sideways; double-tap to face ahead again. The wheel
  // on the picture shows only during a drag.
  function initLook() {
    const box = $('video'), wheel = $('look');
    let look = 0, timer = 0, id = null, startX = 0, from = 0, moved = false, lastTap = 0, hide = 0;
    const turn = v => {
      look = Math.max(-100, Math.min(100, v));
      wheel.style.setProperty('--look', look);
      wheel.setAttribute('aria-valuenow', Math.round(look));
      // At most 20 commands a second, always ending on the newest position.
      if (!timer) timer = setTimeout(() => { timer = 0; send(`look ${Math.round(look)}`); }, 50);
    };
    box.addEventListener('pointerdown', e => {
      if (id !== null) return;
      try { box.setPointerCapture(e.pointerId); } catch {}
      id = e.pointerId; startX = e.clientX; from = look; moved = false;
    });
    box.addEventListener('pointermove', e => {
      if (e.pointerId !== id) return;
      const dx = e.clientX - startX;
      if (!moved && Math.abs(dx) > 6) { moved = true; clearTimeout(hide); wheel.classList.add('on'); }
      if (moved) turn(from + dx / box.clientWidth * 200);
    });
    const release = () => { id = null; hide = setTimeout(() => wheel.classList.remove('on'), 500); };
    box.addEventListener('pointerup', e => {
      if (e.pointerId !== id) return;
      release();
      if (moved) return;
      if (e.timeStamp - lastTap < 350) { buzz(8); turn(0); }
      lastTap = e.timeStamp;
    });
    box.addEventListener('pointercancel', e => { if (e.pointerId === id) release(); });
    // Arrow keys turn the camera while the wheel has focus, instead of driving.
    wheel.addEventListener('keydown', e => {
      const step = { ArrowLeft: -10, ArrowRight: 10 }[e.key];
      if (!step && e.key !== 'Home') return;
      e.preventDefault(); e.stopPropagation();
      turn(step ? look + step : 0);
    });
  }

  // Save the frame on screen as a JPEG.
  function snapshot() {
    const el = $('cam');
    if (!el.videoWidth) return;
    buzz(10);
    const flash = $('flash'); flash.classList.remove('go'); void flash.offsetWidth; flash.classList.add('go');
    const c = document.createElement('canvas');
    c.width = el.videoWidth; c.height = el.videoHeight;
    c.getContext('2d').drawImage(el, 0, 0);
    c.toBlob(blob => {
      photos.push({ blob, url: URL.createObjectURL(blob), time: new Date() });
      const count = $('photoCount');
      count.textContent = photos.length;
      count.classList.remove('bump'); void count.offsetWidth; count.classList.add('bump');
      if ($('drawer').classList.contains('open')) renderGrid();
    }, 'image/jpeg', 0.92);
  }

  // Photos from this ride live in memory until the page is closed or reloaded.
  const photos = [];
  let viewing = -1;
  const fileName = p => `robocar-${p.time.toISOString().slice(0, 19).replace(/[:T]/g, '-')}.jpg`;
  const clock = d => d.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });

  function renderGrid() {
    const grid = $('grid');
    $('drawerSub').textContent = photos.length ? `${photos.length}` : '';
    if (!photos.length) {
      grid.innerHTML = '<p class="grid-empty"><b>No photos yet</b>Tap the camera button while you drive.</p>';
      return;
    }
    grid.replaceChildren(...photos.map((p, i) => {
      const b = document.createElement('button');
      b.type = 'button';
      b.setAttribute('aria-label', `Photo taken at ${clock(p.time)}`);
      b.innerHTML = `<img src="${p.url}" alt="">`;
      b.onclick = () => openPhoto(i);
      return b;
    }).reverse());                               // newest first
  }
  function openPhoto(i) {
    viewing = i;
    $('viewImg').src = photos[i].url;
    $('drawerTitle').textContent = clock(photos[i].time);
    $('drawerSub').textContent = '';
    $('backBtn').hidden = false;
    $('drawer').classList.add('viewing');
  }
  function backToGrid() {
    viewing = -1;
    $('drawer').classList.remove('viewing');
    $('drawerTitle').textContent = 'Photos';
    $('backBtn').hidden = true;
    renderGrid();
  }
  // Drawers (gallery, settings) slide up from the bottom; one is open at a time.
  function openDrawer(id) {
    buzz(8);
    closeDrawers();
    $(id).classList.add('open');
    $('scrim').classList.add('open');
  }
  function closeDrawers() {
    document.querySelectorAll('.drawer.open').forEach(d => d.classList.remove('open'));
    $('scrim').classList.remove('open');
  }
  // Swipe a drawer down by its grip or title row to close it.
  function initDrawerSwipe(drawer) {
    let startY = null, lastY = 0, lastT = 0, speed = 0;
    const handle = e => e.target.closest('.grip, .drawer-head') && !e.target.closest('button');
    drawer.addEventListener('pointerdown', e => {
      if (!handle(e)) return;
      startY = lastY = e.clientY; lastT = e.timeStamp; speed = 0;
      try { drawer.setPointerCapture(e.pointerId); } catch {}
      drawer.classList.add('dragging');
    });
    drawer.addEventListener('pointermove', e => {
      if (startY === null) return;
      speed = (e.clientY - lastY) / Math.max(1, e.timeStamp - lastT); lastY = e.clientY; lastT = e.timeStamp;
      drawer.style.transform = `translateY(${Math.max(0, e.clientY - startY)}px)`;
    });
    const end = e => {
      if (startY === null) return;
      const moved = Math.max(0, e.clientY - startY);
      startY = null;
      drawer.classList.remove('dragging');
      drawer.style.transform = '';
      if (moved > 90 || (moved > 20 && speed > 0.6)) closeDrawers();
    };
    drawer.addEventListener('pointerup', end);
    drawer.addEventListener('pointercancel', end);
  }

  function openGallery() { backToGrid(); openDrawer('drawer'); }
  function openSettings() { openDrawer('settings'); }

  // On phones the share sheet offers "Save image" to the camera roll; elsewhere, download.
  async function savePhoto() {
    const p = photos[viewing]; if (!p) return;
    const file = new File([p.blob], fileName(p), { type: 'image/jpeg' });
    if (navigator.canShare?.({ files: [file] })) {
      try { await navigator.share({ files: [file] }); return; } catch (e) { if (e.name === 'AbortError') return; }
    }
    const a = document.createElement('a');
    a.href = p.url; a.download = file.name; a.click();
  }
  function deletePhoto() {
    const p = photos[viewing]; if (!p) return;
    URL.revokeObjectURL(p.url);
    photos.splice(viewing, 1);
    $('photoCount').textContent = photos.length || '';
    backToGrid();
  }
  document.addEventListener('keydown', e => { if (e.key === 'Escape') closeDrawers(); });

  document.addEventListener('DOMContentLoaded', () => { initGauges(); initPad(); initDpad(); initFullscreen(); document.querySelectorAll('.drawer').forEach(initDrawerSwipe); setControls(localStorage.getItem('robocar.controls')); initSpeed(); setTimeout(bootSweep, 150); initVideo(); initLook(); connect(); });
  return { snapshot, setControls, toggleFullscreen, openGallery, openSettings, closeDrawers, backToGrid, savePhoto, deletePhoto };
})();
