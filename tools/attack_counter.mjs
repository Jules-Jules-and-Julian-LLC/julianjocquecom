#!/usr/bin/env node
// Attacks the homepage's HUMANS counter (the script at the bottom of index.html)
// and says which attacks got counted. Run it after changing that script.
//
//   node tools/attack_counter.mjs                  test the copy on this computer
//   node tools/attack_counter.mjs --live           test julianjocque.com itself
//   node tools/attack_counter.mjs --live --real    same, and let requests reach the real counter:
//                                                  prints the count before and after (should not move)
//   node tools/attack_counter.mjs --old FILE       also load an older copy of the page, to compare
//   ...any other word                              only run the attacks whose name contains it
//
// It serves this folder locally, opens it in a real Chromium as if it were julianjocque.com,
// sends input the way bots and AI agents do, and watches for a request to the counter.
// Unless --real is given the counter is never contacted: its name is pointed at a dead port.
// The VISITORS badge, which counts everything, is always blocked so these runs do not inflate it.
// The PERSON lines are the opposite check: input shaped like a person's, which has to count.
// Needs Node 22+ and a Chromium (set CHROME=/path/to/chrome, or have Playwright's installed).
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { spawn } from 'node:child_process';

const argv = process.argv.slice(2);
const flag = name => { const i = argv.indexOf(name); if (i < 0) return false; argv.splice(i, 1); return true; };
const LIVE = flag('--live'), REAL = flag('--real');
let OLD = null; { const i = argv.indexOf('--old'); if (i >= 0) { OLD = argv[i + 1]; argv.splice(i, 2); } }
const only = argv[0];
const HERE = path.dirname(new URL(import.meta.url).pathname);
const REPO = path.dirname(HERE);
const COUNTER = 'views.igorkowalczyk.dev';
function findChrome() {
  if (process.env.CHROME) return process.env.CHROME;
  const base = path.join(os.homedir(), '.cache/ms-playwright');
  for (const d of fs.existsSync(base) ? fs.readdirSync(base).sort().reverse() : []) {
    const c = path.join(base, d, 'chrome-linux/chrome');
    if (/^chromium-\d+$/.test(d) && fs.existsSync(c)) return c;
  }
  console.error('No Chromium found. Set CHROME=/path/to/chrome'); process.exit(2);
}
const CHROME = findChrome();
const PORT = 8765;
const sleep = ms => new Promise(r => setTimeout(r, ms));

const types = { '.html': 'text/html; charset=utf-8', '.css': 'text/css', '.js': 'text/javascript', '.jpg': 'image/jpeg', '.png': 'image/png', '.ico': 'image/x-icon', '.gif': 'image/gif' };
const server = http.createServer((req, res) => {
  let p = decodeURIComponent(req.url.split('?')[0]);
  if (p === '/') p = '/index.html';
  const file = p === '/old.html' ? OLD : path.join(REPO, p);
  fs.readFile(file, (err, data) => {
    if (err) { res.writeHead(404); res.end('nope'); return; }
    res.writeHead(200, { 'content-type': types[path.extname(file)] || 'application/octet-stream' });
    res.end(data);
  });
}).listen(PORT, '127.0.0.1');

async function launch(mode) {
  const dbg = 9400 + Math.floor(Math.random() * 400);
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'counter-attack-'));
  const args = [
    '--headless=new', '--no-sandbox', '--disable-gpu', `--remote-debugging-port=${dbg}`, `--user-data-dir=${dir}`,
    '--window-size=1280,900', '--disable-features=HttpsUpgrades,HttpsFirstBalancedModeAutoEnable',
  ];
  const rules = [];
  if (!LIVE) rules.push(`MAP julianjocque.com 127.0.0.1:${PORT}`, `MAP www.julianjocque.com 127.0.0.1:${PORT}`, 'MAP incr.easrng.net 127.0.0.1:1');
  if (!REAL) rules.push(`MAP ${COUNTER} 127.0.0.1:1`);
  if (rules.length) args.push('--host-resolver-rules=' + rules.join(', '));
  // disguised: hides every self-declared sign of automation. framework: what Playwright/Selenium/Puppeteer look like by default. headless: plain headless Chrome.
  if (mode === 'disguised') args.push('--disable-blink-features=AutomationControlled', '--user-agent=Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36');
  if (mode === 'framework') args.push('--enable-automation', '--user-agent=Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36');
  const proc = spawn(CHROME, args, { stdio: 'ignore' });
  let info;
  for (let i = 0; i < 60; i++) {
    try { info = await (await fetch(`http://127.0.0.1:${dbg}/json/version`)).json(); break; } catch { await sleep(150); }
  }
  if (!info) throw new Error('chrome did not start');
  const ws = new WebSocket(info.webSocketDebuggerUrl);
  await new Promise((r, j) => { ws.onopen = r; ws.onerror = j; });
  let id = 0; const waiting = new Map(); const listeners = new Set();
  ws.onmessage = ev => {
    const msg = JSON.parse(ev.data);
    if (msg.id && waiting.has(msg.id)) { const { r, j } = waiting.get(msg.id); waiting.delete(msg.id); msg.error ? j(new Error(msg.error.message)) : r(msg.result); }
    else for (const l of listeners) l(msg);
  };
  const send = (method, params = {}, sessionId) => new Promise((r, j) => { const i = ++id; waiting.set(i, { r, j }); ws.send(JSON.stringify({ id: i, method, params, sessionId })); });
  return { send, listeners, close: async () => { ws.close(); const gone = new Promise(r => proc.on('exit', r)); proc.kill('SIGKILL'); await gone; await sleep(300); try { fs.rmSync(dir, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 }); } catch {} } };
}

async function openPage(b, url, { touch = false } = {}) {
  const { targetId } = await b.send('Target.createTarget', { url: 'about:blank' });
  const { sessionId } = await b.send('Target.attachToTarget', { targetId, flatten: true });
  const s = (m, p) => b.send(m, p, sessionId);
  const hits = [];
  const l = msg => { if (msg.sessionId === sessionId && msg.method === 'Network.requestWillBeSent' && /-humans\b/.test(msg.params.request.url)) hits.push(msg.params.request.url); };
  b.listeners.add(l);
  await s('Network.enable'); await s('Page.enable'); await s('Runtime.enable');
  await s('Network.setBlockedURLs', { urls: ['*/api/badge/julianjocque.com?*'] });
  if (touch) {
    await s('Emulation.setDeviceMetricsOverride', { width: 390, height: 800, deviceScaleFactor: 3, mobile: true });
    await s('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
  }
  const loaded = new Promise(r => { const w = msg => { if (msg.sessionId === sessionId && msg.method === 'Page.loadEventFired') { b.listeners.delete(w); r(); } }; b.listeners.add(w); });
  await s('Page.navigate', { url });
  await Promise.race([loaded, sleep(8000)]);
  await sleep(400);
  const ev = async expr => (await s('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise: true })).result.value;
  return {
    s, ev, hits,
    mouse: (type, x, y, extra = {}) => s('Input.dispatchMouseEvent', { type, x, y, button: 'none', ...extra }),
    close: async () => { b.listeners.delete(l); await b.send('Target.closeTarget', { targetId }); },
  };
}

// ---------- input styles ----------
const click = async (p, x, y) => {             // how automation clicks: appear, press, release, all at once
  await p.mouse('mouseMoved', x, y);
  await p.mouse('mousePressed', x, y, { button: 'left', clickCount: 1 });
  await p.mouse('mouseReleased', x, y, { button: 'left', clickCount: 1 });
};
const wheel = (p, dy, x = 640, y = 450) => p.mouse('mouseWheel', x, y, { deltaX: 0, deltaY: dy });
const key = async (p, k, code, vk, holdMs = 0) => {
  await p.s('Input.dispatchKeyEvent', { type: 'keyDown', key: k, code, windowsVirtualKeyCode: vk });
  if (holdMs) await sleep(holdMs);
  await p.s('Input.dispatchKeyEvent', { type: 'keyUp', key: k, code, windowsVirtualKeyCode: vk });
};
const linear = async (p, x0, y0, x1, y1, steps, delay = 0) => {
  for (let i = 1; i <= steps; i++) { await p.mouse('mouseMoved', Math.round(x0 + (x1 - x0) * i / steps), Math.round(y0 + (y1 - y0) * i / steps)); if (delay) await sleep(delay); }
};
const handLike = async (p, x0, y0, x1, y1, ms = 450) => {    // curved, eased, jittery: what a careful imitation does
  const cx = (x0 + x1) / 2 + 120, cy = (y0 + y1) / 2 - 90, steps = Math.round(ms / 12);
  for (let i = 1; i <= steps; i++) {
    const t0 = i / steps, t = t0 * t0 * (3 - 2 * t0);
    const x = (1 - t) * (1 - t) * x0 + 2 * (1 - t) * t * cx + t * t * x1 + (Math.random() - 0.5) * 2;
    const y = (1 - t) * (1 - t) * y0 + 2 * (1 - t) * t * cy + t * t * y1 + (Math.random() - 0.5) * 2;
    await p.mouse('mouseMoved', Math.round(x), Math.round(y)); await sleep(8 + Math.random() * 8);
  }
};
const touchEv = (p, type, pts) => p.s('Input.dispatchTouchEvent', { type, touchPoints: pts });

// ---------- the attacks ----------
const SITE = LIVE ? 'https://julianjocque.com/' : 'http://julianjocque.com/';
const tests = [
  // expectation: true = counter requested
  { name: 'OLD page: just load it, do nothing', old: true, url: 'http://julianjocque.com/old.html', expect: true, run: async p => { await sleep(1500); } },
  { name: 'load and sit for 3 seconds (crawler, link preview, screenshot script)', expect: false, run: async p => { await sleep(3000); } },
  { name: 'page script fakes mouse, wheel, key and touch events', expect: false, run: async p => {
      await p.ev(`(async()=>{for(let i=0;i<60;i++){window.dispatchEvent(new MouseEvent('mousemove',{clientX:100+i*7+Math.random()*9,clientY:200+Math.sin(i)*40,bubbles:true}));await new Promise(r=>setTimeout(r,12));}
        for(let i=0;i<6;i++){window.dispatchEvent(new WheelEvent('wheel',{deltaY:100+i*13,bubbles:true}));await new Promise(r=>setTimeout(r,40+i*17));}
        window.dispatchEvent(new KeyboardEvent('keydown',{code:'Space',key:' ',bubbles:true}));await new Promise(r=>setTimeout(r,90));window.dispatchEvent(new KeyboardEvent('keyup',{code:'Space',key:' ',bubbles:true}));
        try{const t=new Touch({identifier:1,target:document.body,clientX:50,clientY:50});window.dispatchEvent(new TouchEvent('touchstart',{touches:[t],bubbles:true}));await new Promise(r=>setTimeout(r,90));window.dispatchEvent(new TouchEvent('touchend',{changedTouches:[t],bubbles:true}));}catch(e){}
        document.querySelector('a').click(); return 1})()`); } },
  { name: 'page script scrolls the page up and down', expect: false, run: async p => { await p.ev(`(async()=>{for(let i=0;i<10;i++){window.scrollTo(0,i*150);await new Promise(r=>setTimeout(r,60+i*9));}return 1})()`); } },
  { name: 'automation click on the theme button (jump, press, release)', expect: false, run: async p => { await click(p, 40, 40); await sleep(300); await click(p, 40, 40); } },
  { name: 'automation scroll: one big wheel step', expect: false, run: async p => { await wheel(p, 600); } },
  { name: 'automation scroll: burst of 5 wheel ticks at once', expect: false, run: async p => { for (let i = 0; i < 5; i++) await wheel(p, 120); } },
  { name: 'automation scroll: 8 wheel ticks on an even 25 ms beat', expect: false, run: async p => { for (let i = 0; i < 8; i++) { await wheel(p, 120); await sleep(25); } } },
  { name: 'automation key presses (PageDown, Space, Tab), instant release', expect: false, run: async p => { await key(p, 'PageDown', 'PageDown', 34); await sleep(200); await key(p, ' ', 'Space', 32); await sleep(200); await key(p, 'Tab', 'Tab', 9); } },
  { name: 'straight-line mouse glide, 25 steps, as fast as possible', expect: false, run: async p => { await linear(p, 100, 100, 900, 560, 25); } },
  { name: 'straight-line mouse glide, 60 steps, 10 ms apart', expect: false, run: async p => { await linear(p, 100, 100, 903, 557, 60, 10); } },
  { name: 'three slow straight glides in a row', expect: false, run: async p => { await linear(p, 50, 50, 700, 300, 30, 12); await sleep(300); await linear(p, 700, 300, 200, 640, 30, 12); await sleep(300); await linear(p, 200, 640, 1100, 120, 30, 12); } },
  { name: 'agent session: look, scroll, click, press keys, over 12 seconds', expect: false, run: async p => {
      for (let i = 0; i < 6; i++) { await sleep(900); await wheel(p, 360); await sleep(700); await click(p, 200 + i * 130, 150 + i * 90); await key(p, 'ArrowDown', 'ArrowDown', 40); }
      await sleep(600); await p.mouse('mouseMoved', 640, 300); await sleep(500); await p.mouse('mouseMoved', 300, 500); } },
  { name: 'phone: automation tap (instant)', touch: true, expect: false, run: async p => { await touchEv(p, 'touchStart', [{ x: 150, y: 300 }]); await touchEv(p, 'touchEnd', []); await sleep(300); await touchEv(p, 'touchStart', [{ x: 200, y: 500 }]); await touchEv(p, 'touchEnd', []); } },
  { name: 'local preview at 127.0.0.1, with a hand-like mouse path', local: true, url: `http://127.0.0.1:${PORT}/`, expect: false, run: async p => { await handLike(p, 100, 600, 900, 200); } },
  { name: 'hand-like mouse path, but a test framework is driving (Playwright, Selenium)', mode: 'framework', expect: false, run: async p => { await handLike(p, 100, 600, 900, 200); } },
  { name: 'hand-like mouse path, plain headless browser', mode: 'headless', expect: false, run: async p => { await handLike(p, 100, 600, 900, 200); } },
  { name: 'automation scroll: 6 wheel ticks on an even 100 ms beat', expect: false, run: async p => { for (let i = 0; i < 6; i++) { await wheel(p, 120); await sleep(100); } } },
  { name: 'fast straight glide whose steps get merged unevenly (OS-level macro)', expect: false, run: async p => { let x = 80, y = 120; for (let i = 0; i < 40; i++) { const k = 1 + (i * 7 % 3); x += 6 * k; y += 3 * k; await p.mouse('mouseMoved', x, y); await sleep(9); } } },
  { name: 'phone: automation swipe (default touch)', touch: true, expect: false, run: async p => { await touchEv(p, 'touchStart', [{ x: 200, y: 600 }]); for (let i = 1; i <= 12; i++) { await sleep(16); await touchEv(p, 'touchMove', [{ x: 200, y: 600 - i * 30 }]); } await touchEv(p, 'touchEnd', []); } },
  // positive controls: these are what a person produces, so they must count
  { name: 'PERSON: curved uneven mouse path', expect: true, run: async p => { await handLike(p, 100, 600, 900, 200); } },
  { name: 'PERSON: 4 wheel notches at an uneven rhythm', expect: true, run: async p => { for (const g of [62, 95, 41, 70]) { await wheel(p, 100); await sleep(g); } } },
  { name: 'PERSON: trackpad scroll (many small uneven steps)', expect: true, run: async p => { for (const d of [3, 9, 17, 24, 22, 15, 9, 5, 2]) { await wheel(p, d); await sleep(16); } } },
  { name: 'PERSON: key held 90 ms', expect: true, run: async p => { await key(p, ' ', 'Space', 32, 90); } },
  { name: 'PERSON phone: tap held 80 ms', touch: true, expect: true, run: async p => { await touchEv(p, 'touchStart', [{ x: 150, y: 300, radiusX: 21, radiusY: 24, force: 0.4 }]); await sleep(80); await touchEv(p, 'touchEnd', []); } },
  { name: 'PERSON phone: swipe to scroll', touch: true, expect: true, run: async p => { await touchEv(p, 'touchStart', [{ x: 200, y: 600, radiusX: 21, radiusY: 24, force: 0.4 }]); for (let i = 1; i <= 10; i++) { await sleep(16); await touchEv(p, 'touchMove', [{ x: 200 + i, y: 600 - i * i * 3, radiusX: 22, radiusY: 25, force: 0.45 }]); } await touchEv(p, 'touchEnd', []); } },
  { name: 'PERSON: slow careful mouse movement', expect: true, run: async p => { let x = 300, y = 400; for (let i = 0; i < 70; i++) { x += 1 + Math.round(Math.random() * 2); y += Math.round(Math.sin(i / 9) * 1.6 + (Math.random() - 0.5)); await p.mouse('mouseMoved', x, y); await sleep(14 + Math.random() * 6); } } },
];

const realCount = async () => (await (await fetch(`https://${COUNTER}/api/json/julianjocque.com-humans`)).json()).views;
const before = REAL ? await realCount() : null;
const browsers = {};
let bad = 0;
for (const t of tests) {
  if (only && !t.name.includes(only)) continue;
  if (t.old && (!OLD || LIVE)) continue;
  if (t.local && LIVE) continue;
  if (REAL && t.expect) continue;            // never push the real number up on purpose
  const mode = t.mode || 'disguised';        // default: the attacker hides every self-declared sign of automation
  const b = browsers[mode] ??= await launch(mode);
  const p = await openPage(b, t.url || SITE, { touch: !!t.touch });
  const flag = mode.padEnd(9) + ' wd=' + await p.ev('navigator.webdriver + (/headless/i.test(navigator.userAgent) ? " ua=headless" : "")');
  let err = '';
  try { await t.run(p); } catch (e) { err = ' ERROR ' + e.message; }
  await sleep(700);
  const badge = await p.ev('!!document.querySelector("img.humans-badge")');
  const counted = p.hits.length > 0;
  const ok = counted === t.expect && !err;
  if (!ok) bad++;
  console.log(`${ok ? 'ok  ' : 'FAIL'} | counted=${counted ? 'YES' : 'no '} (requests ${p.hits.length}, badge in page ${badge}) | ${flag} | ${t.name}${err}`);
  await p.close();
}
for (const b of Object.values(browsers)) await b.close();
server.close();
if (REAL) { await sleep(1500); const after = await realCount(); console.log(`\nreal HUMANS counter: ${before} before, ${after} after` + (after === before ? ' (did not move)' : ' (MOVED: a bot got counted, or a person visited meanwhile)')); }
console.log(bad ? `\n${bad} unexpected result(s)` : '\nall as expected');
process.exit(bad ? 1 : 0);
