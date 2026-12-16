const BUTTONS = [0x1000, 0x2000, 0x4000, 0x8000, 0x0100, 0x0200,
  0, 0, 0x0020, 0x0010, 0x0040, 0x0080, 1, 2, 4, 8];
const clamp = (v, low, high) => Number.isFinite(v) ? Math.min(high, Math.max(low, v)) : 0;

export function gamepadRoute(path, search = location.search) {
  return new URLSearchParams(search).get('gamepad') === '1' ? `${path}?gamepad=1` : path;
}

export function encodePad(pad, seq) {
  const bytes = new Uint8Array(18);
  const v = new DataView(bytes.buffer);
  v.setUint8(0, 7);
  v.setUint32(1, seq, true);
  if (!pad) return bytes;
  let buttons = 0;
  for (let i = 0; i < BUTTONS.length; i++) {
    if (pad.buttons[i]?.pressed) buttons |= BUTTONS[i];
  }
  v.setUint16(5, buttons, true);
  v.setUint8(7, 1);
  v.setUint8(8, Math.round(clamp(pad.buttons[6]?.value, 0, 1) * 255));
  v.setUint8(9, Math.round(clamp(pad.buttons[7]?.value, 0, 1) * 255));
  for (let i = 0; i < 4; i++) {
    const axis = clamp(pad.axes[i], -1, 1) * (i % 2 ? -1 : 1);
    v.setInt16(10 + 2 * i, Math.round(axis * (axis < 0 ? 32768 : 32767)), true);
  }
  return bytes;
}

export function selectPad(pads, index) {
  const supported = Array.from(pads).filter(p => p?.connected && p.mapping === 'standard');
  return supported.find(p => p.index === index) ?? supported[0] ?? null;
}

export function makePadSender(reliable, lowLatency) {
  let seq = 0, last = null, sentAt = -Infinity;
  const ready = ch => ch?.readyState === 'open' && ch.bufferedAmount < 512;
  const send = (ch, packet) => {
    if (!ready(ch)) return false;
    try { ch.send(packet); return true; } catch { return false; }
  };
  return {
    sample(pad, now) {
      if (!pad) {
        if (!last) return;
        const release = encodePad(null, ++seq);
        send(lowLatency, release);
        send(reliable, release);
        last = null;
        return;
      }
      const packet = encodePad(pad, seq + 1);
      if (last && now - sentAt < 100 && packet.slice(5).every((b, i) => b === last[i + 5])) return;
      if (send(lowLatency, packet)) {
        ++seq;
        sentAt = now;
        last = packet;
      }
    },
  };
}

export function startPadForwarding(pc, reliable, lowLatency, isCurrent) {
  if (!window.isSecureContext || typeof navigator.getGamepads !== 'function') return () => {};
  const sender = makePadSender(reliable, lowLatency);
  let frame = 0, index = null, stopped = false;
  const release = () => {
    index = null;
    sender.sample(null, performance.now());
  };
  const usable = () => !stopped && isCurrent() && pc.connectionState === 'connected' &&
    document.visibilityState === 'visible' && document.hasFocus();
  const onVisibility = () => { if (!usable()) release(); };
  const onDisconnect = event => { if (event.gamepad?.index === index) release(); };
  function stop() {
    if (stopped) return;
    stopped = true;
    release();
    cancelAnimationFrame(frame);
    window.removeEventListener('blur', release);
    window.removeEventListener('pagehide', stop);
    window.removeEventListener('gamepaddisconnected', onDisconnect);
    document.removeEventListener('visibilitychange', onVisibility);
    pc.removeEventListener('connectionstatechange', onVisibility);
  }
  function poll(now) {
    if (!isCurrent() || pc.connectionState === 'closed') return stop();
    if (usable()) {
      let pad = null;
      try { pad = selectPad(navigator.getGamepads(), index); } catch { stop(); return; }
      if (index !== null && pad?.index !== index) release();
      index = pad?.index ?? null;
      sender.sample(pad, now);
    } else {
      release();
    }
    if (!stopped) frame = requestAnimationFrame(poll);
  }
  window.addEventListener('blur', release);
  window.addEventListener('pagehide', stop);
  window.addEventListener('gamepaddisconnected', onDisconnect);
  document.addEventListener('visibilitychange', onVisibility);
  pc.addEventListener('connectionstatechange', onVisibility);
  frame = requestAnimationFrame(poll);
  return stop;
}
