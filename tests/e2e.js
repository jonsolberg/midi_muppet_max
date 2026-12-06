// Part of MIDI Muppet Max – Copyright (C) 2026 Jon Solberg – GPL v3 or later, see LICENSE.
// End-to-end test: the real editor page in headless Chrome, with navigator.serial replaced by a
// fake port wired to the firmware running in simavr (optionally behind a real Arduino bootloader).
const {spawn} = require('child_process');
const LOG = process.env.SIMLOG ? require('fs').createWriteStream(process.env.SIMLOG) : null;
const T0 = Date.now();
const log = s => LOG && LOG.write(((Date.now() - T0) / 1000).toFixed(3) + ' ' + s + '\n');
const fs = require('fs');
const puppeteer = require('puppeteer-core');

const [,, appElf, mcu, bootHex, tag, mhzArg] = process.argv;
const MHZ = mhzArg || '16';
const path = require('path');
const ROOT = path.join(__dirname, '..');
const EDITOR = 'file://' + path.join(ROOT, 'editor', 'index.html');
const SHOTS = path.join(ROOT, 'build', 'shots');
fs.mkdirSync(SHOTS, {recursive: true});

// ---------------------------------------------------------------- harness bridge
const args = [appElf, mcu]; if (bootHex) args.push(bootHex);
const sim = spawn(path.join(__dirname, 'harness'), args);
let outBuf = '', waiting = null, lineQ = [];
sim.stdout.on('data', d => {
  outBuf += d; let i;
  while ((i = outBuf.indexOf('\n')) >= 0) { const l = outBuf.slice(0, i); outBuf = outBuf.slice(i + 1); lineQ.push(l); if (waiting) waiting(); }
});
sim.stderr.on('data', () => {});
const nextLine = () => new Promise(r => { if (lineQ.length) r(lineQ.shift()); else waiting = () => { waiting = null; r(lineQ.shift()); }; });
async function simCmd(c, until) {           // send a command, collect output lines until 'until' matches
  sim.stdin.write(c + '\n');
  if (!until) return [];
  const out = [];
  for (;;) { const l = await nextLine(); out.push(l); if (until(l)) return out; }
}

let page = null, pending = [], busy = false, txLog = [], portOpen = false;
async function pump() {
  if (busy) return; busy = true;
  try {
    const cmds = pending; pending = [];
    for (const c of cmds) { log('> ' + c); await simCmd(c); }
    const out = await simCmd('run 10', l => l === 'DONE');
    for (const l of out) if (l.startsWith('TX ')) {
      const h = l.slice(3); txLog.push(h); log('< ' + h);
      if (page && portOpen) await page.evaluate(h => window.__simRx(h), h).catch(() => {});
    }
  } finally { busy = false; }
}
const timer = setInterval(pump, 10);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const simQuery = async (c, prefix) => { while (busy) await sleep(2); busy = true; try { const o = await simCmd(c, l => l.startsWith(prefix)); return o[o.length - 1].slice(prefix.length); } finally { busy = false; } };

// ---------------------------------------------------------------- fake Web Serial
const FAKE_SERIAL = (firefox, dead) => {
  // firefox: like Firefox, end the incoming stream when the line glitches (port opened, Arduino
  // restarted) and offer a new port.readable, which the editor has to pick up.
  let rx = null;
  const port = {
    readable: null, writable: null, _dtrLow: false,
    _newStream() {
      if (dead) {   // like Firefox with a CH340 on Windows: every stream is already finished
        Object.defineProperty(this, 'readable', {configurable: true, get: () => this._open ? new ReadableStream({start(c) { c.close(); }}) : null});
        return;
      }
      this.readable = new ReadableStream({start(c) { rx = c; }, cancel() { rx = null; }});
    },
    _glitch() { if (!firefox || !this.readable) return; setTimeout(() => { try { rx && rx.close(); } catch (e) {} this._newStream(); }, 5); },
    async open(o) {
      if (this._open) throw new Error('already open');
      this._open = true;
      this._newStream();
      this.writable = new WritableStream({write(chunk) { window.__simWrite(Array.from(chunk)); }});
      await window.__simOpen(true, o.baudRate);  // opening a port pulses DTR: the Arduino restarts
      this._glitch();
    },
    async close() {
      try { rx && rx.close(); } catch (e) {}
      this._open = false;
      if (!dead) this.readable = null;
      rx = null; this.writable = null;
      await window.__simOpen(false);
    },
    async setSignals(s) {
      if (s.dataTerminalReady === false) this._dtrLow = true;
      else if (s.dataTerminalReady && this._dtrLow) { this._dtrLow = false; await window.__simReset(); this._glitch(); }
    },
    getInfo() { return {usbVendorId: 0x1a86, usbProductId: 0x7523}; },
  };
  window.__simRx = h => { if (rx) try { rx.enqueue(new Uint8Array(h.match(/../g).map(x => parseInt(x, 16)))); } catch (e) {} };
  Object.defineProperty(navigator, 'serial', {value: {requestPort: async () => port, getPorts: async () => [port], addEventListener() {}}});
};

// ---------------------------------------------------------------- fake WebUSB CH340 (Android)
// Like Chrome on Android: Web Serial only lists Bluetooth devices, so the editor must use WebUSB.
// The fake decodes the CH340 vendor requests: baud rate registers and the DTR line.
const FAKE_USB = () => {
  Object.defineProperty(navigator, 'serial', {value: {requestPort: async () => { throw new Error('Web Serial used on Android'); }, addEventListener() {}}});
  let rxQ = [], rxWait = null, isOpen = false, dtr = false, reg = {}, baud = 0;
  const dev = {
    vendorId: 0x1a86, productId: 0x7523, configuration: null, opened: false,
    async open() { this.opened = true; isOpen = true; },
    async close() { this.opened = false; isOpen = false; dtr = false; if (rxWait) { const w = rxWait; rxWait = null; w.reject(new DOMException('closed', 'NetworkError')); } await window.__simOpen(false); },
    async selectConfiguration() { this.configuration = {interfaces: [{interfaceNumber: 0, alternate: {interfaceClass: 0xff, endpoints: [
      {endpointNumber: 2, direction: 'in', type: 'bulk', packetSize: 32},
      {endpointNumber: 2, direction: 'out', type: 'bulk', packetSize: 32},
      {endpointNumber: 1, direction: 'in', type: 'interrupt', packetSize: 8}]}}]}; },
    async claimInterface() {},
    async controlTransferIn(p, n) { return {status: 'ok', data: new DataView(new Uint8Array(n).buffer)}; },
    async controlTransferOut(p) {
      if (p.requestType !== 'vendor') throw new Error('CH340 got a non-vendor request');
      if (p.request === 0x9a) {
        reg[p.value] = p.index;
        if (p.value === 0x0f2c && reg[0x1312] !== undefined) {   // both baud registers written
          const v1 = reg[0x1312], f = 0x10000 - ((v1 & 0xff00) | p.index), d = v1 & 7;
          baud = Math.round(1532620800 / (f * Math.pow(8, 3 - d)));
          await window.__simBaud(baud);
        }
      }
      if (p.request === 0xa4) {
        const on = !(p.value & 0x20);
        if (on && !dtr) await window.__simOpen(true, baud);    // DTR goes active: the Arduino restarts
        dtr = on;
      }
      return {status: 'ok'};
    },
    transferIn(ep, n) {
      if (!isOpen) return Promise.reject(new DOMException('not open', 'InvalidStateError'));
      if (rxQ.length) { const b = rxQ.splice(0, n); return Promise.resolve({status: 'ok', data: new DataView(new Uint8Array(b).buffer)}); }
      return new Promise((resolve, reject) => { rxWait = {resolve: () => resolve(dev.transferIn(ep, n)), reject}; });
    },
    async transferOut(ep, data) { window.__simWrite(Array.from(new Uint8Array(data.buffer || data, data.byteOffset || 0, data.byteLength))); return {status: 'ok', bytesWritten: data.byteLength}; },
  };
  window.__simRx = h => { if (!isOpen) return; rxQ.push(...h.match(/../g).map(x => parseInt(x, 16))); if (rxWait) { const w = rxWait; rxWait = null; w.resolve(); } };
  Object.defineProperty(navigator, 'usb', {value: {requestDevice: async o => { window.__usbFilters = o.filters; return dev; }, addEventListener() {}}});
};


// ---------------------------------------------------------------- fake Android app bridge
// As in the Android app: no Web Serial, no WebUSB – only window.AndroidUsb (UsbBridge.java), turned into
// navigator.usb by android/app/src/main/assets/android-usb.js. The fake "native" side drives the fake CH340.
const FAKE_ANDROID = fakeUsbSrc => {
  const realDP = Object.defineProperty;
  let fake;
  Object.defineProperty = function (o, p, d) { if (o === navigator && p === 'usb') { fake = d.value; return o; } return realDP.apply(this, arguments); };
  (0, eval)('(' + fakeUsbSrc + ')()');
  Object.defineProperty = realDP;
  const TYPES = ['standard', 'class', 'vendor'], RECIP = ['device', 'interface', 'endpoint', 'other'];
  const b64 = u8 => { let s = ''; for (const x of u8) s += String.fromCharCode(x); return btoa(s); };
  const unb64 = s => Uint8Array.from(atob(s || ''), c => c.charCodeAt(0));
  const bytes = r => new Uint8Array(r.data.buffer, r.data.byteOffset, r.data.byteLength);
  let dev;
  const ops = {
    async request(filters) { dev = await fake.requestDevice({filters: JSON.parse(filters)}); await dev.selectConfiguration(1);
      window.__androidRequested = true; return JSON.stringify({id: '/dev/bus/usb/001/002', vendorId: dev.vendorId, productId: dev.productId, configuration: dev.configuration}); },
    async granted() { return '[]'; },
    async open() { await dev.open(); return true; },
    async close() { await dev.close(); return true; },
    async claim() { return true; },
    async release() { return true; },
    async ctrl(id, rt, request, value, index, data, length) {
      const s = {requestType: TYPES[(rt >> 5) & 3], recipient: RECIP[rt & 31], request, value, index};
      if (rt & 0x80) return b64(bytes(await dev.controlTransferIn(s, length)));
      const u = unb64(data);
      await (u.length ? dev.controlTransferOut(s, u.buffer) : dev.controlTransferOut(s));
      return u.length;
    },
    async bulkIn(id, ep, length) { return b64(bytes(await dev.transferIn(ep, length))); },
    async bulkOut(id, ep, data) { const u = unb64(data); await dev.transferOut(ep, u); return u.length; },
  };
  window.AndroidUsb = {call(id, method, args) {
    ops[method](...JSON.parse(args)).then(v => window.__usbDone(id, true, v), e => window.__usbDone(id, false, e.message));
  }};
};

// ---------------------------------------------------------------- tests
let failures = 0;
const check = (name, ok, extra = '') => { if (!ok) failures++; console.log((ok ? 'PASS ' : 'FAIL ') + name + (ok ? '' : ' ' + extra)); };
const text = sel => page.$eval(sel, e => e.textContent);
async function waitText(sel, re, ms) {
  const end = Date.now() + ms;
  while (Date.now() < end) { const t = await text(sel).catch(() => ''); if (re.test(t)) return t; await sleep(100); }
  return await text(sel).catch(() => '');
}

(async () => {
  const browser = await puppeteer.launch({executablePath: process.env.CHROME || '/usr/bin/google-chrome', headless: true, args: ['--no-sandbox', '--allow-file-access-from-files']});
  page = await browser.newPage();
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  page.on('dialog', d => d.accept());
  await page.exposeFunction('__simWrite', bytes => { pending.push('sendhex ' + Buffer.from(bytes).toString('hex')); });
  await page.exposeFunction('__simReset', () => { pending.push('reset'); });
  await page.exposeFunction('__simOpen', (open, baud) => { portOpen = open; if (open) { pending.push('baud ' + baud); pending.push('reset'); } });
  await page.exposeFunction('__simBaud', b => { pending.push('baud ' + b); });
  if (process.env.ANDROID_APP) {
    await page.setUserAgent('Mozilla/5.0 (Linux; Android 16; Pixel 9; wv) AppleWebKit/537.36 (KHTML, like Gecko) Version/4.0 Chrome/148.0.0.0 Mobile Safari/537.36');
    await page.evaluateOnNewDocument(FAKE_ANDROID, FAKE_USB.toString());
    await page.evaluateOnNewDocument(require('fs').readFileSync(require('path').join(__dirname, '../android/app/src/main/assets/android-usb.js'), 'utf8'));
  } else if (process.env.USB_CH340) {
    await page.setUserAgent('Mozilla/5.0 (Linux; Android 16; Pixel 9) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/148.0.0.0 Mobile Safari/537.36');
    await page.evaluateOnNewDocument(FAKE_USB);
  } else await page.evaluateOnNewDocument(FAKE_SERIAL, !!process.env.FIREFOX_LIKE, !!process.env.FIREFOX_DEAD);
  await page.setViewport({width: 1280, height: 1000});
  await page.goto(EDITOR);
  await page.screenshot({path: `${SHOTS}/${tag}-1-start.png`, fullPage: true});
  check('page loads without script errors', errors.length === 0, errors.join('; '));

  if (process.env.FIREFOX_DEAD) {     // only check that the editor gives up with a clear message
    const t0 = Date.now();
    await page.click('#btnConnect');
    const m = await waitText('#pedalMsg', /CH340|did not answer/, 20000);
    check('dead stream: clear message about Firefox and CH340: ' + m, /CH340/.test(m));
    check('dead stream: gives up within 6 s (' + ((Date.now() - t0) / 1000).toFixed(1) + ' s)', Date.now() - t0 < 6000);
    await browser.close(); clearInterval(timer); sim.stdin.write('quit\n');
    console.log(`\n${tag}: ${failures} failures`); process.exit(failures ? 1 : 0);
  }

  // 1. install the firmware through the bootloader
  if (bootHex) {
    await page.select('#board', MHZ);
    await page.click('#btnFlash');
    const m = await waitText('#flashMsg', /✓|failed|No bootloader|not an/, 240000);
    check('firmware installed through the bootloader: ' + m, /✓/.test(m), m);
    const hexText = fs.readFileSync(path.join(ROOT, 'firmware', `midi_muppet_max_config-${mcu}-${MHZ}mhz.hex`), 'utf8');
    const img = Buffer.alloc(32768, 0xff); let top = 0;
    for (const l of hexText.split('\n')) if (l.startsWith(':') && l.slice(7, 9) === '00') {
      const b = Buffer.from(l.slice(1).trim(), 'hex'); const a = b.readUInt16BE(1); b.copy(img, a, 4, 4 + b[0]); top = Math.max(top, a + b[0]); }
    const flash = await simQuery(`flash 0 ${top}`, 'FL ');
    check(`flash memory holds the new firmware (${top} bytes)`, flash === img.slice(0, top).toString('hex').toUpperCase());
  }

  // 2. connect
  await page.click('#btnConnect');
  const st = await waitText('#statusText', /^Connected|Not connected/, 20000);
  check('connects to the pedal', st === 'Connected', st + ' / ' + await text('#pedalMsg'));
  if (process.env.USB_CH340 || process.env.ANDROID_APP) check('went through WebUSB (CH340 driver)', /usb: ch340 ready/.test(await text('#log')));
  if (process.env.ANDROID_APP) check('used the Android app bridge', await page.evaluate(() => !!window.__androidRequested));
  const info = await text('#pedalInfo');
  check('shows firmware, chip and clock: ' + info, info.includes(mcu === 'atmega168' ? 'ATmega168' : 'ATmega328P') && info.includes(MHZ + ' MHz'));
  const legend = await page.$$eval('#legend li', l => l.map(x => x.textContent));
  check('default setup read from the pedal', /PC 1 · long: PC 5/.test(legend[0]), legend[0]);
  await page.screenshot({path: `${SHOTS}/${tag}-2-connected.png`, fullPage: true});

  // 3. physical button press shows up live
  pending.push('pin 3 0'); await sleep(400);
  const live = await page.$eval('#legend li[data-b="2"]', e => e.className);
  check('pressing switch 3 on the pedal highlights it', live.includes('live'), live);
  check('pressing switch 3 selects it in the editor', (await text('#btnTitle')) === 'Switch 3');
  pending.push('pin 3 1'); await sleep(300);

  // 4. edit: switch 1 short = HX tap tempo, long = RC-500 next memory; switch 3 long = CC toggle 80
  // each press has two lists: the pedal, then that pedal's commands
  await page.click('#legend li[data-b="0"]');
  await page.select('.press[data-slot="0"] select[data-dev]', 'hx');
  await page.select('.press[data-slot="0"] select[data-choice]', 'hx-tap');
  await page.select('.press[data-slot="1"] select[data-dev]', 'rc500');
  const rcCmds = await page.$$eval('.press[data-slot="1"] select[data-choice] option', o => o.map(x => x.value));
  check('the command list follows the chosen pedal (RC-500)', rcCmds.includes('rc-next') && !rcCmds.includes('hx-tap'), rcCmds.join(','));
  await page.select('.press[data-slot="1"] select[data-choice]', 'rc-next');
  await page.click('#legend li[data-b="2"]');
  await page.select('.press[data-slot="5"] select[data-dev]', 'any');
  await page.select('.press[data-slot="5"] select[data-choice]', 'toggle');
  await page.$eval('.press[data-slot="5"] input[data-f="0"]', e => { e.value = '80'; e.dispatchEvent(new Event('change')); });
  await page.select('.press[data-slot="5"] select[data-ch]', '10');
  await page.select('#channel', '1');
  check('unsaved marker shows', !(await page.$eval('#dirty', e => e.hidden)));
  await page.click('#btnSave');
  const sm = await waitText('#pedalMsg', /✓|failed/, 15000);
  check('saves to the pedal: ' + sm, /✓/.test(sm), sm);
  if (process.env.DUMPLOG) console.log('status=', await text('#statusText').catch(e=>e.message), 'saveDisabled=', await page.$eval('#btnSave', e => e.disabled), 'LOG:', await page.evaluate(() => LOG.slice(-30).join('\n')), 'errors', errors);
  const want = await page.evaluate(() => Array.from(__mm.encode(__mm.state.cfg), b => b.toString(16).padStart(2, '0')).join('').toUpperCase());
  const ee = await simQuery('eeprom ' + want.length / 2, 'EE ');
  check('pedal EEPROM matches the editor', ee === want, `\n ee   ${ee}\n want ${want}`);
  const cmd = (press, k = 0) => want.slice(2 * (20 + press * 20 + k * 5), 2 * (20 + press * 20 + k * 5) + 10);
  check('switch 1 short = CC 64/127, long = next 0..98, switch 3 long = toggle CC80 ch10',
    cmd(0) === '0200407F00' && cmd(1) === '0500006200' && cmd(5) === '030A507F00', want);
  await page.screenshot({path: `${SHOTS}/${tag}-3-edited.png`, fullPage: true});

  // 5. HX template
  await page.select('#template', 'hx'); await page.click('#btnTemplate');
  check('HX template switches profile', (await page.$eval('#profile', e => e.value)) === '1');
  await page.click('#legend li[data-b="0"]');
  check('HX profile explains UP/DN', /MIDI Muppet HX/.test(await text('#btnBody')));
  await page.click('#btnSave');
  check('HX setup saved', /✓/.test(await waitText('#pedalMsg', /✓|failed/, 15000)));
  await page.screenshot({path: `${SHOTS}/${tag}-4-hx.png`, fullPage: true});

  // 6. read back after reconnect
  txLog = [];
  await page.click('#btnDisconnect'); await sleep(800);
  check('disconnects', (await text('#statusText')) === 'Not connected');
  pending.push('baud 31250');          // listen on the MIDI side now
  await sleep(1500);
  pending.push('pin 3 0'); await sleep(150); pending.push('pin 3 1'); await sleep(300);
  check('after disconnect the pedal plays: tap tempo on switch 3 (MIDI channel 2)', txLog.join('').endsWith('B1407F'), txLog.join(''));
  await page.click('#btnConnect');
  check('reconnects', (await waitText('#statusText', /^Connected|Not connected/, 20000)) === 'Connected');
  check('reads the HX setup back', (await page.$eval('#profile', e => e.value)) === '1');

  // 6b. MIDI clock: tap tempo on switch 1, start tempo 100 BPM
  await page.select('#template', 'empty'); await page.click('#btnTemplate');
  await page.click('#legend li[data-b="0"]');
  await page.select('.press[data-slot="0"] select[data-dev]', 'clock');
  await page.select('.press[data-slot="0"] select[data-choice]', 'clk-tap');
  check('clock commands have no MIDI channel', (await page.$('.press[data-slot="0"] select[data-ch]')) === null);
  await page.$eval('#bpm', e => { e.value = '100'; e.dispatchEvent(new Event('change')); });
  await page.click('#btnSave');
  check('clock setup saved', /✓/.test(await waitText('#pedalMsg', /✓|failed/, 15000)));
  const eec = await simQuery('eeprom 180', 'EE ');
  check('pedal stores tap tempo and 100 BPM', eec.slice(40, 42) === '09' && eec.slice(24, 30) === '640000', eec);
  txLog = [];
  await page.click('#btnDisconnect'); await sleep(800);
  pending.push('baud 31250');
  await sleep(1500);
  check('clock off until the first tap', !txLog.join('').includes('F8'), txLog.join(''));
  pending.push('pin 1 0'); await sleep(100); pending.push('pin 1 1'); await sleep(500);
  check('tap tempo starts the MIDI clock', (txLog.join('').match(/F8/g) || []).length >= 3, txLog.join(''));
  await page.click('#btnConnect');
  check('reconnects after the clock test', (await waitText('#statusText', /^Connected|Not connected/, 20000)) === 'Connected');
  check('reads the tempo back', (await page.$eval('#bpm', e => e.value)) === '100');

  // 7. export / import round trip
  const exported = await page.evaluate(() => JSON.stringify({format: 'midi-muppet-max', setup: Array.from(__mm.encode(__mm.state.cfg), b => b.toString(16).padStart(2, '0')).join('')}));
  check('export format is plain JSON', JSON.parse(exported).setup.length === 360);

  // 7a. three pedals on three pages: songs, effects, looper
  await page.select('#template', 'board3'); await page.click('#btnTemplate');
  check('three-pedal setup has three page tabs', (await page.$$eval('#pageBar .tab[data-p]', l => l.length)) === 3);
  await page.click('#legend li[data-b="0"]');
  check('song 1 shows four commands on one press', (await page.$$eval('.press[data-slot="0"] .cmd', l => l.length)) === 4);
  check('song 1 commands go to the MD-200, TimeLine, RC-500 and the clock',
    (await page.$$eval('.press[data-slot="0"] select[data-dev]', l => l.map(e => e.value).join())) === 'md200,timeline,rc500,clock');
  check('a fifth command can not be added', (await page.$('.press[data-slot="0"] [data-add]')) === null);
  await page.click('#pageBar .tab[data-p="2"]');
  check('page 3 shows the RC-500 looper', /Current track rec\/play/.test(await text('#legend')), await text('#legend'));
  await page.click('#pageBar .tab[data-p="0"]');
  await page.click('#btnSave');
  check('three-page setup saved', /✓/.test(await waitText('#pedalMsg', /✓|failed/, 30000)), await text('#pedalMsg'));
  const want3 = await page.evaluate(() => Array.from(__mm.encode(__mm.state.cfg), b => b.toString(16).padStart(2, '0')).join('').toUpperCase());
  check('pedal EEPROM holds all three pages', (await simQuery('eeprom 500', 'EE ')) === want3 && want3.length === 1000);
  txLog = [];
  await page.click('#btnDisconnect'); await sleep(800);
  pending.push('baud 31250');
  await sleep(1500); txLog = [];
  pending.push('pin 1 0'); await sleep(150); pending.push('pin 1 1'); await sleep(300);
  const song1 = txLog.join('').replace(/F8|FA|FC/g, '');
  check('switch 1 on page 1: MD-200 memory 1, TimeLine 00A, RC-500 memory 1', song1 === 'C001B10000C100C200', song1);
  pending.push('pin 1 0'); await sleep(30); pending.push('pin 2 0'); await sleep(700); pending.push('pin 1 1'); pending.push('pin 2 1'); await sleep(300);
  txLog = [];
  pending.push('pin 2 0'); await sleep(150); pending.push('pin 2 1'); await sleep(300);
  const fx = txLog.join('').replace(/F8|FA|FC/g, '');
  check('hold 1+2, then switch 2 on page 2: MD-200 effect on/off', fx === 'B01B00', fx);
  await page.click('#btnConnect');
  check('reconnects after the page test', (await waitText('#statusText', /^Connected|Not connected/, 20000)) === 'Connected');
  check('reads three pages back', (await page.$$eval('#pageBar .tab[data-p]', l => l.length)) === 3);

  // 7b. original two button MIDI Muppet HX
  await page.select('#template', 'original'); await page.click('#btnTemplate');
  check('original template: pedal is the 2 switch MIDI Muppet HX', (await page.$eval('#hardware', e => e.value)) === '2');
  check('original template: picture and list show 2 switches',
    (await page.$$eval('#pedal .sw', l => l.length)) === 2 && (await page.$$eval('#legend li', l => l.length)) === 2);
  const lr = await page.$$eval('#legend li small', l => l.map(x => x.textContent));
  check('original template: UP on the right, DN on the left', /^Right/.test(lr[0]) && /^Left/.test(lr[1]), lr.join(' | '));
  await page.screenshot({path: `${SHOTS}/${tag}-6-original.png`, fullPage: true});
  await page.click('#btnSave');
  check('original setup saved', /✓/.test(await waitText('#pedalMsg', /✓|failed/, 15000)));
  const ee2 = await simQuery('eeprom 56', 'EE ');
  check('pedal stores two-switch flag and HX profile', (parseInt(ee2.slice(10, 12), 16) & 4) === 4 && ee2.slice(6, 8) === '01', ee2);
  await page.select('#hardware', '4');
  check('back to 4 switches shows 4 switches', (await page.$$eval('#pedal .sw', l => l.length)) === 4);

  // 8. mobile layout
  await page.setViewport({width: 390, height: 900, isMobile: true});
  await sleep(300);
  await page.screenshot({path: `${SHOTS}/${tag}-5-mobile.png`, fullPage: true});
  check('no script errors during the test', errors.length === 0, errors.join('; '));

  await browser.close();
  clearInterval(timer); sim.stdin.write('quit\n');
  console.log(`\n${tag}: ${failures} failures`);
  process.exit(failures ? 1 : 0);
})().catch(e => { console.error('CRASH', e); process.exit(2); });
