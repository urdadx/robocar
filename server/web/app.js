// One WebSocket to the Pi carries everything: commands go up, status comes down whenever it
// changes. Video is separate, over WebRTC. The controls themselves are in controls.js.
window.robocar = (() => {
  let ws, controls, topSpeed = 70;
  const $ = id => document.getElementById(id);
  const send = t => { if (ws && ws.readyState === 1) ws.send(t); };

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
    if (car.online) controls.setLook(car.look);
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
      const { throttle, steer } = controls.input();
      controls.setInput(throttle, steer);
    };
    el.value = localStorage.getItem('robocar.speed') || 70;
    el.addEventListener('input', apply);
    apply();
  }

  // Power-on: LEDs sweep out from the centre line and back once, like a device switching on.
  function bootSweep() {
    if (matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    const { gauges, SEGS } = controls, start = performance.now(), ms = 900;
    (function frame(now) {
      if (controls.input().active) return;                       // the driver has taken over
      const p = Math.min(1, (now - start) / ms), lit = Math.sin(p * Math.PI) * SEGS;
      for (const id of ['L', 'R']) gauges[id].forEach((seg, i) =>
        seg.style.setProperty('--a', Math.max(0, Math.min(1, lit - i % SEGS)).toFixed(2)));
      if (p < 1) requestAnimationFrame(frame); else controls.showWheels(0, 0);
    })(start);
  }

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
      const now = controls.input();
      if (t !== now.throttle || s !== now.steer) { if (t || s) controls.buzz(6); controls.setInput(t, s); }
    }
    const up = () => { down = false; show(0, 0); controls.setInput(0, 0); };
    el.addEventListener('pointerdown', e => { e.preventDefault(); try { el.setPointerCapture(e.pointerId); } catch {} down = true; read(e); });
    el.addEventListener('pointermove', e => { if (down) read(e); });
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
  }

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

  // Analog joystick or cross D-pad, remembered on this device.
  function setControls(mode) {
    if (mode !== 'cross') mode = 'analog';
    $('padCard').classList.toggle('mode-cross', mode === 'cross');
    document.querySelectorAll('.seg [data-mode]').forEach(b => b.setAttribute('aria-checked', b.dataset.mode === mode));
    localStorage.setItem('robocar.controls', mode);
    controls.setInput(0, 0);
  }

  // Save the frame on screen as a JPEG.
  function snapshot() {
    const el = $('cam');
    if (!el.videoWidth) return;
    controls.buzz(10);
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
    controls.buzz(8);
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

  document.addEventListener('DOMContentLoaded', () => {
    controls = initControls({ send, maxSpeed: () => topSpeed, screen: $('video'), webrtcUrl: '/webrtc' });
    initDpad(); initFullscreen(); initSpeed();
    document.querySelectorAll('.drawer').forEach(initDrawerSwipe);
    setControls(localStorage.getItem('robocar.controls'));
    setTimeout(bootSweep, 150);
    connect();
  });
  return { snapshot, setControls, toggleFullscreen, openGallery, openSettings, closeDrawers, backToGrid, savePhoto, deletePhoto };
})();
