// The joystick, keyboard, wheel gauges, camera turning and video, shared by the Pi's page and the
// ESP32's backup page (`make` builds this file into the firmware as controls.h).
//
//   send(text)       sends one command to the car
//   maxSpeed()       top speed in percent
//   screen           the element that holds the video; dragging it turns the camera
//   webrtcUrl        where to post the video offer
//   onVideo(state)   'starting', 'live', 'lost' or 'failed'
window.initControls = ({ send, maxSpeed = () => 100, screen, webrtcUrl, onVideo = () => {} }) => {
  const $ = id => document.getElementById(id);
  const buzz = ms => navigator.vibrate && navigator.vibrate(ms);

  // ---------- wheel gauges ----------
  // SEGS forward segments above the centre line, SEGS reverse below.
  // gauges.L/R hold forward segments (centre outward) then reverse ones (centre outward).
  const SEGS = 5, gauges = {};
  for (const id of ['L', 'R']) {
    const fwd = [], rev = [];
    for (let i = 0; i < SEGS; i++) {
      const f = document.createElement('i'), r = document.createElement('i');
      // Segment i counts outward from the centre line: 0-1 green, 2-3 amber, 4 red.
      f.className = r.className = i >= SEGS - 1 ? 'hi' : i >= 2 ? 'mid' : '';
      fwd.push(f); rev.push(r);
    }
    $('gauge' + id).append(...[...fwd].reverse(), document.createElement('hr'), ...rev);
    gauges[id] = [...fwd, ...rev];
  }

  // Same mixing as the car, so the gauges show what the motors will do.
  function showWheels(t, s) {
    let l = t + s, r = t - s;
    const peak = Math.max(Math.abs(l), Math.abs(r));
    if (peak > 100) { l = l * 100 / peak; r = r * 100 / peak; }
    for (const [id, v] of [['L', l], ['R', r]]) {
      // Light segments outward from the centre line; the last one lights partly.
      gauges[id].forEach((seg, i) => {
        const share = (i < SEGS ? v : -v) / (100 / SEGS) - i % SEGS;
        seg.style.setProperty('--a', Math.max(0, Math.min(1, share)).toFixed(2));
      });
      $('val' + id).textContent = Math.round(v) + '%';
    }
  }

  // ---------- driving ----------
  const DRIVE_MS = 50;   // at most 20 commands a second, so they can't pile up on slow Wi-Fi
  let throttle = 0, steer = 0, active = false, lastDrive = 0, driveTimer = 0;

  // Steering flips in reverse, like a car: back-left swings the back of the car to the left.
  // Spinning in place (no throttle) is unchanged.
  function command() {
    const s = throttle < 0 ? -steer : steer, top = maxSpeed();
    return [Math.round(throttle * top), Math.round(s * top)];
  }
  // Sends now, or as soon as DRIVE_MS allows, always with the newest position.
  function drive() {
    if (driveTimer) return;
    const go = () => { driveTimer = 0; lastDrive = performance.now(); send(`drive ${command().join(' ')}`); };
    const wait = lastDrive + DRIVE_MS - performance.now();
    if (wait <= 0) go(); else driveTimer = setTimeout(go, wait);
  }
  function stop() { clearTimeout(driveTimer); driveTimer = 0; send('stop'); }
  function setInput(t, s) {
    const was = active;
    throttle = t; steer = s; active = t !== 0 || s !== 0;
    showWheels(...command());
    if (active) drive(); else if (was) stop();
  }
  // Keep sending while driving so the car's 400 ms safety stop never trips.
  setInterval(() => { if (active) drive(); }, 100);

  // ---------- joystick ----------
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

  // ---------- keyboard ----------
  const held = new Set();
  const map = { ArrowUp:'f', w:'f', ArrowDown:'b', s:'b', ArrowLeft:'l', a:'l', ArrowRight:'r', d:'r' };
  const keyOf = e => map[e.key.length === 1 ? e.key.toLowerCase() : e.key];
  const fromKeys = () => setInput((held.has('f') ? 1 : 0) - (held.has('b') ? 1 : 0), (held.has('r') ? 1 : 0) - (held.has('l') ? 1 : 0));
  const stopAll = () => { held.clear(); release(); stop(); };
  document.addEventListener('keydown', e => {
    if (e.target.matches('input')) return;
    if (e.key === ' ') { e.preventDefault(); stopAll(); return; }
    const k = keyOf(e); if (!k) return;
    e.preventDefault(); held.add(k); fromKeys();
  });
  document.addEventListener('keyup', e => { const k = keyOf(e); if (k) { held.delete(k); fromKeys(); } });
  window.addEventListener('blur', stopAll);
  document.addEventListener('visibilitychange', () => { if (document.hidden) stopAll(); });

  // ---------- turning the camera ----------
  // Drag the picture sideways; double-tap to face ahead again. The Pi's page also has a wheel
  // (#look) with the angle above it (#lookDeg) on the picture, shown only during a drag.
  const LOOK_DEG = 80;   // how far the camera turns each way; LOOK_RANGE_DEG in config.h
  const wheel = $('look'), label = $('lookDeg');
  let look = 0, lookTimer = 0, lookAt = -Infinity, dragId = null, startX = 0, from = 0, moved = false, lastTap = 0, hide = 0;
  function showLook(v) {
    look = Math.max(-100, Math.min(100, v));
    if (!wheel) return;
    const deg = Math.round(look * LOOK_DEG / 100);
    label.textContent = `${Math.abs(deg)}°${deg < 0 ? ' L' : deg > 0 ? ' R' : ''}`;
    screen.style.setProperty('--look', look);
    wheel.setAttribute('aria-valuenow', Math.round(look));
    wheel.setAttribute('aria-valuetext', deg ? `${Math.abs(deg)} degrees ${deg < 0 ? 'left' : 'right'}` : 'straight ahead');
  }
  function turn(v) {
    showLook(v);
    lookAt = performance.now();
    // At most 20 commands a second, always ending on the newest position.
    if (!lookTimer) lookTimer = setTimeout(() => { lookTimer = 0; send(`look ${Math.round(look)}`); }, 50);
  }
  // The position the car reports, e.g. after a reload or when another phone turned the camera.
  // Reports lag a little, so they're ignored during a drag and for a second after it.
  function setLook(v) { if (dragId === null && performance.now() - lookAt > 1000) showLook(v); }

  screen.addEventListener('pointerdown', e => {
    if (dragId !== null) return;
    try { screen.setPointerCapture(e.pointerId); } catch {}
    dragId = e.pointerId; startX = e.clientX; from = look; moved = false;
  });
  screen.addEventListener('pointermove', e => {
    if (e.pointerId !== dragId) return;
    const dx = e.clientX - startX;
    if (!moved && Math.abs(dx) > 6) { moved = true; clearTimeout(hide); wheel?.classList.add('on'); }
    if (moved) turn(from + dx / screen.clientWidth * 200);
  });
  const endDrag = () => { dragId = null; clearTimeout(hide); hide = setTimeout(() => wheel?.classList.remove('on'), 500); };
  screen.addEventListener('pointerup', e => {
    if (e.pointerId !== dragId) return;
    endDrag();
    if (moved) return;
    if (e.timeStamp - lastTap < 350) { buzz(8); turn(0); }
    lastTap = e.timeStamp;
  });
  screen.addEventListener('pointercancel', e => { if (e.pointerId === dragId) endDrag(); });
  // Arrow keys turn the camera while the wheel has focus, instead of driving.
  wheel?.addEventListener('keydown', e => {
    const step = { ArrowLeft: -10, ArrowRight: 10 }[e.key];
    if (!step && e.key !== 'Home') return;
    e.preventDefault(); e.stopPropagation();
    turn(step ? look + step : 0);
  });

  // ---------- video ----------
  // WebRTC: post an offer to the Pi, get its answer back, play the track. Reconnects on its own
  // if the link drops.
  const cam = $('cam');
  let pc, retry;
  async function startVideo() {
    clearTimeout(retry);
    if (pc) pc.close();
    const mine = pc = new RTCPeerConnection();
    const tr = pc.addTransceiver('video', { direction: 'recvonly' });
    // Play frames as soon as they arrive instead of building up a smoothing buffer.
    if ('jitterBufferTarget' in tr.receiver) tr.receiver.jitterBufferTarget = 0;
    else if ('playoutDelayHint' in tr.receiver) tr.receiver.playoutDelayHint = 0;
    pc.ontrack = e => { cam.srcObject = new MediaStream([e.track]); cam.play().catch(() => {}); };
    pc.onconnectionstatechange = () => {
      // Ignore the old connection being closed when we replace it.
      if (mine === pc && ['failed', 'disconnected', 'closed'].includes(pc.connectionState)) again('lost');
    };
    try {
      await pc.setLocalDescription(await pc.createOffer());
      // Wait for our network candidates so the offer is complete (fast on a LAN).
      await new Promise(done => {
        if (pc.iceGatheringState === 'complete') return done();
        pc.addEventListener('icegatheringstatechange', () => pc.iceGatheringState === 'complete' && done());
        setTimeout(done, 1500);
      });
      // text/plain keeps this a "simple" request from the backup page, so the browser skips the preflight.
      const res = await fetch(webrtcUrl, { method: 'POST', headers: { 'Content-Type': 'text/plain' }, body: pc.localDescription.sdp });
      if (!res.ok) throw new Error(await res.text());
      await pc.setRemoteDescription({ type: 'answer', sdp: await res.text() });
      onVideo('starting');
    } catch (err) { console.warn('video:', err); again('failed'); }
  }
  function again(state) { screen.classList.remove('live'); onVideo(state); clearTimeout(retry); retry = setTimeout(startVideo, 2000); }
  cam.addEventListener('playing', () => { screen.classList.add('live'); onVideo('live'); });
  startVideo();

  return { buzz, setInput, setLook, showWheels, gauges, SEGS, input: () => ({ throttle, steer, active }) };
};
