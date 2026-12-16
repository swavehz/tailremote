import assert from 'node:assert/strict';
import test from 'node:test';
import * as gamepad from '../web/gamepad.js';
const { encodePad, selectPad, makePadSender, startPadForwarding } = gamepad;

test('viewer routes preserve gamepad opt-in on refresh, without copying secrets', () => {
  assert.equal(gamepad.gamepadRoute('/display/DISPLAY1', '?gamepad=1&token=private'), '/display/DISPLAY1?gamepad=1');
  assert.equal(gamepad.gamepadRoute('/', '?gamepad=1'), '/?gamepad=1');
  assert.equal(gamepad.gamepadRoute('/display/DISPLAY2', '?gamepad=0'), '/display/DISPLAY2');
  assert.equal(gamepad.gamepadRoute('/display/DISPLAY2', ''), '/display/DISPLAY2');
});

test('viewer stops forwarding when it loses focus and retires its animation loop', t => {
  const saved = new Map();
  const set = (key, value) => {
    saved.set(key, Object.getOwnPropertyDescriptor(globalThis, key));
    Object.defineProperty(globalThis, key, { value, configurable: true });
  };
  t.after(() => {
    for (const [key, descriptor] of saved) {
      if (descriptor) Object.defineProperty(globalThis, key, descriptor);
      else delete globalThis[key];
    }
  });
  let next, focused = true, current = true;
  const win = Object.assign(new EventTarget(), { isSecureContext: true });
  const doc = Object.assign(new EventTarget(), { visibilityState: 'visible', hasFocus: () => focused });
  const pc = Object.assign(new EventTarget(), { connectionState: 'connected' });
  set('window', win);
  set('document', doc);
  set('navigator', { getGamepads: () => [pad] });
  set('requestAnimationFrame', callback => { next = callback; return 1; });
  set('cancelAnimationFrame', () => { next = null; });
  const active = [], reliable = [];
  const channel = out => ({ readyState: 'open', bufferedAmount: 0, send: p => out.push(p[7]) });
  startPadForwarding(pc, channel(reliable), channel(active), () => current);
  next(1);
  focused = false;
  win.dispatchEvent(new Event('blur'));
  next(101);
  assert.deepEqual(active, [1, 0]);
  assert.deepEqual(reliable, [0]);
  focused = true;
  next(201);
  doc.visibilityState = 'hidden';
  doc.dispatchEvent(new Event('visibilitychange'));
  assert.deepEqual(active, [1, 0, 1, 0]);
  current = false;
  next(301);
  assert.equal(next, null);
});

const pad = { connected: true, mapping: 'standard', index: 1, buttons: Array.from({length: 17}, () => ({value: 0, pressed: false})), axes: [1, -1, -1, 0.5] };
pad.buttons[0] = {value: 1, pressed: true};
pad.buttons[12] = {value: 1, pressed: true};
pad.buttons[6] = {value: 0.5, pressed: false};
pad.buttons[7] = {value: 1, pressed: true};

test('W3C Xbox layout packs XInput masks, analog triggers and signed Y axes', () => {
  assert.equal(Buffer.from(encodePad(pad, 0x12345678)).toString('hex'), '077856341201100180ffff7fff7f008000c0');
});

test('invalid axes neutralize; unsupported layout is not selected', () => {
  assert.equal(selectPad([null, {...pad, mapping: ''}, pad], 1), pad);
  assert.equal(selectPad([{...pad, connected: false}], null), null);
  const invalid = {...pad, axes: [NaN, Infinity, -2, 2]};
  assert.deepEqual([...new Int16Array(encodePad(invalid, 1).buffer.slice(10))], [0, 0, -32768, -32768]);
});

test('sends changes and heartbeat, drops backpressure, stops with newer neutral release', () => {
  const packets = [];
  const low = { readyState: 'open', bufferedAmount: 0, send: p => packets.push(p) };
  const reliable = {...low};
  const tx = makePadSender(reliable, low);
  tx.sample(pad, 0);
  tx.sample(pad, 20);
  assert.equal(packets.length, 1);
  tx.sample(pad, 100);
  low.bufferedAmount = 1024;
  tx.sample({...pad, axes: [0,0,0,0]}, 120);
  assert.equal(packets.length, 2);
  tx.sample(null, 130);
  assert.equal(packets.length, 3);
  assert.deepEqual([...packets[2].slice(5)], Array(13).fill(0));
  assert.ok(packets[2][1] > packets[1][1]);
  tx.sample(null, 200);
  assert.equal(packets.length, 3);
});
