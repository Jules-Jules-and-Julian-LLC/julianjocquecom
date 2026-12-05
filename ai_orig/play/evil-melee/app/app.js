// Evil Melee page: the ladder/upgrade screen and the fight screen. The sim and the economy live
// in the wasm module (crates/em-web); this file only draws, saves, makes noise and routes one
// button. Everything here is presentation: the sim never reads any of it.
import init, * as em from "./pkg/em_web.js";

const SAVE_KEY = "evilmelee.save.v1";
const TAPS_KEY = "evilmelee.taps.v1";
const MUTE_KEY = "evilmelee.mute";
const UNLOCK_WINS = 3;
let LEVELS = 9, CHAMPION = 9;
const $ = (id) => document.getElementById(id);

const LINES = {
  win: [
    "Adequate. The ladder notices.",
    "They will say you cheated. Let them.",
    "Another one for the pile.",
    "Evil is just winning, repeatedly.",
    "The Champion is watching. Good.",
  ],
  loss: [
    "The Champion thanks you for the warm-up.",
    "Buy something. Hit harder. Come back.",
    "Losing is research.",
    "That one had a face. You remember it.",
    "Spite grows in the dark. So do ranks.",
  ],
  boss: ["The Champion bleeds like the rest.", "Nine is a number. You are a verdict."],
  hour: ["The hours are yours now.", "Nobody fights here. You do.", "The dark is a place. You own it."],
  corrupt: ["Evil does not finish. It starts again, richer.", "Burn it all. The ladder remembers who you were.", "Nothing is yours. Everything pays double."],
};
// The villain's voice, one line per CPU, said as the fight starts.
const TAUNTS = [
  "",
  "A child. With a stick. Go on.",
  "It learned to block. Barely.",
  "This one bites. Let it.",
  "Four has a temper. Borrow it.",
  "Halfway up and already bleeding.",
  "Six remembers every tap you waste.",
  "Seven does not blink. Neither should you.",
  "Eight is the Champion's shadow.",
  "THE CHAMPION. Bleed well.",
  "The first hour. You walk in hurt.",
  "The second hour. The lights are out.",
  "The third hour. It knows your name.",
  "The fourth hour. Nobody has seen this one lose.",
  "The fifth hour. Even spite gets tired.",
  "THE LAST HOUR. There is nothing after this.",
];

let save, kinds, maxTier;

function fresh() {
  return { coins: 0, tiers: [], unlocked: 1, pick: 1, streak: 0, best: 0, fights: 0, wins: 0, corruption: 0, winsAt: Array(LEVELS + 1).fill(0), rec: Array.from({ length: LEVELS + 1 }, () => [0, 0]), seed: (Math.random() * 1e9) >>> 0 };
}
// Corruption (the prestige layer, economy.rs): every rank, every coin and the ladder go; the
// corruption count stays and every payout grows with it. The career totals stay too.
function corrupt() {
  if (!em.can_corrupt(new Uint8Array(save.tiers))) return;
  const keep = { fights: save.fights, wins: save.wins, best: save.best, corruption: save.corruption + 1, seed: save.seed };
  save = Object.assign(fresh(), keep);
  while (save.tiers.length < kinds) save.tiers.push(0);
  store();
  sfx.ko();
  setTimeout(() => sfx.win(), 350);
  vib([60, 40, 120]);
  corruptArmed = 0;
  renderLadder();
  const h = $("ladder");
  h.scrollTo(0, 0);
  h.classList.remove("corrupted");
  void h.offsetWidth;
  h.classList.add("corrupted");
}
let corruptArmed = 0;
function load() {
  let s = fresh();
  try {
    const raw = localStorage.getItem(SAVE_KEY);
    if (raw) s = Object.assign(s, JSON.parse(raw));
  } catch (e) { /* private window or blocked storage: play without saving */ }
  while (s.tiers.length < kinds) s.tiers.push(0);
  s.corruption = Math.max(0, s.corruption | 0);
  // Saves from the 9-level ladder grow into the Evil hours.
  while (s.winsAt.length < LEVELS + 1) s.winsAt.push(0);
  while (s.rec.length < LEVELS + 1) s.rec.push([0, 0]);
  s.unlocked = Math.min(LEVELS, Math.max(1, s.unlocked));
  s.pick = Math.min(s.unlocked, Math.max(1, s.pick));
  return s;
}
function store() {
  try { localStorage.setItem(SAVE_KEY, JSON.stringify(save)); } catch (e) { /* ignore */ }
}
const fmt = (n) => Math.round(n).toLocaleString("en-US");
const meanTier = () => Math.floor(save.tiers.reduce((a, b) => a + b, 0) / kinds);
const lvName = (l) => (l === CHAMPION ? `Level ${l} · THE CHAMPION` : l > CHAMPION ? `Evil hour ${l - CHAMPION} · level ${l}` : `Level ${l}`);
const lvShort = (l) => (l === CHAMPION ? `${l} · CHAMPION` : l > CHAMPION ? `${l} · HOUR ${l - CHAMPION}` : `${l}`);

// ---------------------------------------------------------------------------------------------
// Sound (synthesized, no files), haptics, mute
// ---------------------------------------------------------------------------------------------
const audio = { ctx: null, muted: false, gestures: 0 };
try { audio.muted = localStorage.getItem(MUTE_KEY) === "1"; } catch (e) { /* ignore */ }
// `gesture` is true when called from a user gesture (tap, key): that is when a browser lets the
// context start. If it stays suspended afterwards (iOS Safari, when the first touch does not count
// as activation) a "tap for sound" pill offers one explicit tap; see soundPill().
function ensureAudio(gesture) {
  if (audio.muted) return null;
  try {
    if (!audio.ctx) {
      audio.ctx = new (window.AudioContext || window.webkitAudioContext)();
      audio.ctx.onstatechange = soundPill;
    }
    if (gesture) audio.gestures++;
    if (audio.ctx.state === "suspended") {
      const p = audio.ctx.resume();
      if (p && p.then) p.then(soundPill, soundPill);
      if (gesture) setTimeout(soundPill, 400);
    }
  } catch (e) { audio.ctx = null; }
  return audio.ctx;
}
function soundPill() {
  const show = !audio.muted && !!audio.ctx && audio.ctx.state === "suspended" && audio.gestures > 0;
  $("soundPill").classList.toggle("on", show);
}
$("soundPill").addEventListener("click", (e) => {
  e.preventDefault();
  const c = ensureAudio(true);
  if (!c) return;
  try { const s = c.createBufferSource(); s.buffer = c.createBuffer(1, 1, c.sampleRate); s.connect(c.destination); s.start(0); } catch (err) { /* ignore */ }
  if (c.state === "running") sfx.coin();
});
function tone(freq, dur, { type = "sine", gain = 0.2, to = null, at = 0 } = {}) {
  const c = ensureAudio();
  if (!c) return;
  const t0 = c.currentTime + at;
  const o = c.createOscillator(), g = c.createGain();
  o.type = type;
  o.frequency.setValueAtTime(freq, t0);
  if (to) o.frequency.exponentialRampToValueAtTime(to, t0 + dur);
  g.gain.setValueAtTime(gain, t0);
  g.gain.exponentialRampToValueAtTime(0.001, t0 + dur);
  o.connect(g).connect(c.destination);
  o.start(t0);
  o.stop(t0 + dur + 0.02);
}
let noiseBuf = null;
function noise(dur, { gain = 0.2, at = 0, hp = 800 } = {}) {
  const c = ensureAudio();
  if (!c) return;
  if (!noiseBuf) {
    noiseBuf = c.createBuffer(1, c.sampleRate / 2, c.sampleRate);
    const d = noiseBuf.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  }
  const t0 = c.currentTime + at;
  const s = c.createBufferSource(), g = c.createGain(), f = c.createBiquadFilter();
  s.buffer = noiseBuf;
  f.type = "highpass";
  f.frequency.value = hp;
  g.gain.setValueAtTime(gain, t0);
  g.gain.exponentialRampToValueAtTime(0.001, t0 + dur);
  s.connect(f).connect(g).connect(c.destination);
  s.start(t0);
  s.stop(t0 + dur + 0.02);
}
const sfx = {
  hit(v, mine) {
    const big = v >= 18;
    noise(big ? 0.12 : 0.06, { gain: big ? 0.3 : 0.15, hp: mine ? 600 : 1200 });
    tone(big ? 160 : 220, big ? 0.16 : 0.08, { type: "triangle", gain: big ? 0.3 : 0.15, to: big ? 50 : 90 });
  },
  ko() {
    noise(0.35, { gain: 0.4, hp: 300 });
    tone(220, 0.5, { type: "sawtooth", gain: 0.3, to: 40 });
    tone(880, 0.12, { type: "square", gain: 0.15, at: 0.05 });
    tone(440, 0.4, { type: "square", gain: 0.15, at: 0.17, to: 110 });
  },
  win() { [523, 659, 784, 1047].forEach((f, i) => tone(f, 0.18, { type: "square", gain: 0.12, at: i * 0.09 })); },
  loss() { [330, 262, 196].forEach((f, i) => tone(f, 0.3, { type: "sawtooth", gain: 0.12, at: i * 0.16 })); },
  coin() { tone(1400 + Math.random() * 400, 0.05, { type: "square", gain: 0.06, to: 2200 }); },
  tap() { tone(900, 0.03, { type: "square", gain: 0.03 }); },
};
function vib(ms) {
  try { if (navigator.vibrate) navigator.vibrate(ms); } catch (e) { /* ignore */ }
}
function renderMute() {
  const b = $("muteBtn");
  b.textContent = audio.muted ? "off" : "on";
  b.classList.toggle("on", !audio.muted);
}
$("muteBtn").onclick = () => {
  audio.muted = !audio.muted;
  try { localStorage.setItem(MUTE_KEY, audio.muted ? "1" : "0"); } catch (e) { /* ignore */ }
  renderMute();
  if (!audio.muted) { ensureAudio(true); sfx.coin(); }
  soundPill();
};

// ---------------------------------------------------------------------------------------------
// Tap recorder: what the thumb really does, kept on the phone, exported from the settings corner.
// Events are in sim frames: [frame, kind, dx, oppState]; kind 1 press, 0 release, 2 the opponent
// came within reach, 3 it left. tools/fit_thumb.py turns an export into TapParams.
// ---------------------------------------------------------------------------------------------
const taps = { fights: [] };
try { Object.assign(taps, JSON.parse(localStorage.getItem(TAPS_KEY) || "{}")); } catch (e) { /* ignore */ }
if (!Array.isArray(taps.fights)) taps.fights = [];
let recFight = null;
function recStart() { recFight = { level, tiers: save.tiers.slice(), seed: save.seed, t: Date.now(), ev: [], won: null, frames: 0 }; }
function recEnd(won, frames) {
  if (!recFight) return;
  recFight.won = won;
  recFight.frames = frames;
  taps.fights.push(recFight);
  while (taps.fights.length > 150) taps.fights.shift();
  recFight = null;
  try { localStorage.setItem(TAPS_KEY, JSON.stringify(taps)); } catch (e) { /* ignore */ }
}
async function exportTaps() {
  const text = JSON.stringify({ v: 1, exported: new Date().toISOString(), ua: navigator.userAgent, save: { tiers: save.tiers, unlocked: save.unlocked, fights: save.fights, wins: save.wins }, fights: taps.fights });
  const name = `evilmelee-taps-${new Date().toISOString().slice(0, 10)}.json`;
  try {
    const file = new File([text], name, { type: "application/json" });
    if (navigator.canShare && navigator.canShare({ files: [file] })) { await navigator.share({ files: [file], title: "Evil Melee taps" }); return; }
  } catch (e) { /* fall through to the download */ }
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([text], { type: "application/json" }));
  a.download = name;
  document.body.appendChild(a);
  a.click();
  setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1000);
}
$("exportBtn").onclick = exportTaps;
$("gear").onclick = () => { $("settings").classList.toggle("on"); $("tapCount").textContent = taps.fights.length; };

// ---------------------------------------------------------------------------------------------
// Ladder screen
// ---------------------------------------------------------------------------------------------
function odds(level) {
  const [w, l] = save.rec[level];
  if (w + l >= 5) return { p: w / (w + l), own: true };
  return { p: em.measured_odds(meanTier(), level) / 1000, own: false };
}
function renderLadder() {
  $("coins").textContent = fmt(save.coins);
  $("tagline").textContent = save.corruption ? `CORRUPTION ${save.corruption} · ×${fmt(em.corruption_percent(save.corruption) / 100)} SPITE` : "TAP. ONLY TAP.";
  $("streak").textContent = save.streak;
  $("record").textContent = `${save.wins}W ${save.fights - save.wins}L · best streak ${save.best}`;
  const lv = $("levels");
  lv.innerHTML = "";
  for (let l = 1; l <= LEVELS; l++) {
    const b = document.createElement("div");
    b.className = "lv" + (l <= save.unlocked ? " open" : " lock") + (l === save.pick ? " pick" : "") + (l > CHAMPION ? " hour" : l === CHAMPION ? " champ" : "");
    b.textContent = l;
    b.onclick = () => { if (l <= save.unlocked) { save.pick = l; store(); renderLadder(); } };
    lv.appendChild(b);
  }
  const o = odds(save.pick);
  $("pickName").textContent = lvName(save.pick);
  const hurt = em.hurt(save.pick);
  $("pickOdds").textContent = `${Math.round(o.p * 100)}% odds${o.own ? "" : " (est.)"} · ${save.rec[save.pick][0]}W ${save.rec[save.pick][1]}L${hurt ? ` · you start at ${hurt}%` : ""}`;
  $("pickPay").textContent = `win +${fmt(em.reward(save.pick, true, save.streak, save.corruption))} · loss +${fmt(em.reward(save.pick, false, 0, save.corruption))}`;
  if (save.unlocked < LEVELS && save.pick === save.unlocked) {
    $("pickGate").textContent = `${save.winsAt[save.pick]}/${UNLOCK_WINS} wins to open ${save.pick + 1 > CHAMPION ? "hour " + (save.pick + 1 - CHAMPION) : "level " + (save.pick + 1)}`;
  } else {
    $("pickGate").textContent = "";
  }
  const up = $("upgrades");
  up.innerHTML = "";
  const firstBuy = save.tiers.every((t) => t === 0);
  for (let k = 0; k < kinds; k++) {
    const t = save.tiers[k];
    const c = em.cost(k, t);
    const d = document.createElement("div");
    d.className = "up";
    d.innerHTML = `<div class="name">${em.upgrade_name(k)}<span>rank ${t}</span></div><div class="stat">${em.upgrade_stat(k)}</div><div class="pitch">“${em.upgrade_pitch(k)}”</div><div class="ranks">${Array.from({ length: maxTier }, (_, i) => `<i class="${i < t ? "on" : ""}"></i>`).join("")}</div>`;
    const b = document.createElement("button");
    if (t >= maxTier) { b.textContent = "MAX"; b.className = "max"; b.disabled = true; }
    else { b.textContent = fmt(c); b.disabled = save.coins < c; b.onclick = () => buy(k); if (firstBuy && !b.disabled) b.classList.add("pulse"); }
    d.appendChild(b);
    up.appendChild(d);
  }
  // Corruption: the card is always there so the player knows the ladder does not end.
  const tiers = new Uint8Array(save.tiers);
  const ready = em.can_corrupt(tiers);
  const next = fmt(em.corruption_percent(save.corruption + 1) / 100);
  $("corruptRank").textContent = save.corruption ? `×${fmt(em.corruption_percent(save.corruption) / 100)} now` : "";
  $("corruptStat").textContent = `Burn every rank and every coin. The ladder starts over and pays ×${next}, forever.`;
  $("corruptPitch").textContent = `“${LINES.corrupt[save.corruption % LINES.corrupt.length]}”`;
  const cb = $("corruptBtn");
  cb.disabled = !ready;
  cb.classList.toggle("ready", ready);
  cb.classList.toggle("armed", corruptArmed > 0);
  cb.textContent = ready ? (corruptArmed > 0 ? "SURE?" : "CORRUPT") : `${em.ranks_bought(tiers)}/${em.ranks_total()} ranks`;
}
$("corruptBtn").onclick = () => {
  if (!em.can_corrupt(new Uint8Array(save.tiers))) return;
  if (corruptArmed > 0) { corrupt(); return; }
  // Two taps, three seconds apart at most: no dialog, nothing a stray thumb can do by itself.
  corruptArmed = Date.now();
  sfx.coin();
  renderLadder();
  setTimeout(() => { if (corruptArmed && Date.now() - corruptArmed >= 2900) { corruptArmed = 0; renderLadder(); } }, 3000);
};
function buy(k) {
  const c = em.cost(k, save.tiers[k]);
  if (c <= 0 || save.coins < c) return;
  save.coins -= c;
  save.tiers[k] += 1;
  store();
  sfx.coin();
  vib(8);
  renderLadder();
}

// ---------------------------------------------------------------------------------------------
// Fight screen
// ---------------------------------------------------------------------------------------------
const cv = $("cv");
const ctx = cv.getContext("2d");
let game = null, down = false, wasDown = false, wasNear = false, acc = 0, last = 0, raf = 0;
let fx = null;
let cam = { x: 0, y: 0, span: 120 };
let level = 1;
const H = 10, F = 13, P = 3; // snapshot layout: header, per fighter, per projectile
const STARS = Array.from({ length: 70 }, (_, i) => ({ x: ((i * 97) % 100) / 100, y: ((i * 61) % 55) / 100, r: 0.6 + ((i * 7) % 3) * 0.5 }));
const TOWERS = Array.from({ length: 11 }, (_, i) => ({ x: -160 + i * 32 + ((i * 13) % 9), w: 10 + ((i * 7) % 9), h: 22 + ((i * 17) % 30) }));

function freshFx() {
  return { nums: [], sparks: [], shake: 0, flash: 0, ko: 0, koText: "", prevPct: [0, 0], prevElim: [false, false], tauntT: 0 };
}
// The first fight teaches the two inputs with one word at a time: TAP until two jabs land, HOLD
// until a haymaker comes out, HAYMAKER for a second, then nothing. Never again after that.
let coach = null;
function coachStart() {
  coach = save.fights === 0 && save.corruption === 0 ? { phase: "tap", hits: 0, t: 0 } : null;
  $("hint").classList.toggle("coach", !!coach);
  coachShow(coach ? "TAP" : "TAP ANYWHERE");
}
function coachShow(text) {
  const h = $("hint");
  h.textContent = text;
  h.style.opacity = "0.9";
}
function coachHit() {
  if (coach && coach.phase === "tap" && ++coach.hits >= 2) { coach.phase = "hold"; coachShow("HOLD"); vib(12); }
}
function coachMove(state, slot, dt) {
  if (!coach) return;
  if (coach.phase === "hold" && state === 7 && slot === 2) { coach.phase = "hay"; coach.t = 0; coachShow("HAYMAKER!"); }
  if (coach.phase === "hay" && (coach.t += dt) > 1400) { coach = null; $("hint").classList.remove("coach"); $("hint").style.opacity = "0"; }
}
function startFight() {
  ensureAudio(true);
  level = save.pick;
  save.seed = (save.seed + 0x9E3779B1) >>> 0;
  game = new em.Game(level, new Uint8Array(save.tiers), save.seed);
  fx = freshFx();
  cam = { x: 0, y: 0, span: 120 };
  $("hudLv").textContent = `rank ${save.tiers.reduce((a, b) => a + b, 0)}`;
  $("hudCpu").textContent = lvShort(level);
  coachStart();
  $("result").classList.remove("on");
  const t = $("taunt");
  t.textContent = TAUNTS[level] || "";
  t.classList.add("on");
  setTimeout(() => t.classList.remove("on"), 2600);
  show("fight");
  resize();
  down = false;
  wasDown = false;
  wasNear = false;
  acc = 0;
  recStart();
  last = performance.now();
  cancelAnimationFrame(raf);
  raf = requestAnimationFrame(loop);
}
function loop(now) {
  const dt = Math.min(100, now - last);
  last = now;
  acc += dt;
  let steps = 0;
  while (acc >= 1000 / 60 && steps < 4) {
    acc -= 1000 / 60;
    steps++;
    if (game && !game.over()) {
      if (recFight) {
        const s = game.snapshot();
        const dx = Math.abs(s[H] - s[H + F]), dy = Math.abs(s[H + 1] - s[H + F + 1]);
        const near = dx <= 22 && dy <= 16;
        if (near !== wasNear) recFight.ev.push([s[0], near ? 2 : 3, Math.round(dx), s[H + F + 4]]);
        if (down !== wasDown) recFight.ev.push([s[0], down ? 1 : 0, Math.round(dx), s[H + F + 4]]);
        wasNear = near;
      }
      if (down && !wasDown) sfx.tap();
      wasDown = down;
      game.step(down);
      if (down && !coach) $("hint").style.opacity = "0";
    }
  }
  if (game) {
    const s = game.snapshot();
    draw(s, dt);
    if (game.over() && fx.ko <= 0.05) {
      finish(s);
      return;
    }
  }
  raf = requestAnimationFrame(loop);
}
function resize() {
  const r = cv.getBoundingClientRect();
  const dpr = Math.min(2, window.devicePixelRatio || 1);
  cv.width = Math.round(r.width * dpr);
  cv.height = Math.round(r.height * dpr);
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
}
window.addEventListener("resize", resize);

function spawnSparks(x, y, dir, v, who) {
  const n = v >= 18 ? 18 : 8;
  for (let i = 0; i < n; i++) {
    const a = (Math.random() - 0.5) * 1.6 + (dir > 0 ? 0 : Math.PI);
    const sp = 0.6 + Math.random() * (v >= 18 ? 2.2 : 1.2);
    fx.sparks.push({ x, y: y + 8 + Math.random() * 6, vx: Math.cos(a) * sp, vy: Math.sin(a) * sp + 0.6, t: 0, life: 260 + Math.random() * 240, c: who === 1 ? "#ffcc33" : "#ff6b7d", r: v >= 18 ? 2.2 : 1.4 });
  }
  if (v >= 18) fx.sparks.push({ x, y: y + 9, vx: 0, vy: 0, t: 0, life: 220, ring: true, c: "#fff", r: 1 });
}

function draw(s, dt) {
  const W = cv.clientWidth, Hh = cv.clientHeight;
  const x0 = s[5], x1 = s[6], fy = s[7];
  // Camera: frame both fighters (a Smash camera), never wider than the stage and a bit more,
  // never tighter than 90 u, eased so hits do not yank it.
  const alive = [0, 1].filter((i) => s[H + i * F + 9] === 0);
  const xs = alive.map((i) => s[H + i * F]), ys = alive.map((i) => s[H + i * F + 1]);
  const want = {
    x: xs.length ? xs.reduce((a, b) => a + b, 0) / xs.length : 0,
    y: ys.length ? Math.max(fy, ys.reduce((a, b) => a + b, 0) / ys.length - 10) : fy,
    span: Math.min((x1 - x0) * 1.4, Math.max(90, (xs.length > 1 ? Math.abs(xs[0] - xs[1]) : 0) + 70)),
  };
  const ease = Math.min(1, dt / 160);
  cam.x += (want.x - cam.x) * ease;
  cam.y += (want.y - cam.y) * ease;
  cam.span += (want.span - cam.span) * ease;
  const k = W / cam.span; // px per unit
  const cx = W / 2, cy = Hh * 0.6;
  const X = (u) => cx + (u - cam.x) * k, Y = (u) => cy - (u - cam.y) * k;
  // Juice bookkeeping: every change in the snapshot that deserves a reaction.
  for (let i = 0; i < 2; i++) {
    const o = H + i * F;
    const pct = s[o + 2];
    if (pct > fx.prevPct[i] && fx.prevPct[i] >= 0 && s[1] >= 1) {
      const v = pct - fx.prevPct[i];
      fx.nums.push({ x: s[o], y: s[o + 1] + 18, t: 0, v, who: i });
      fx.shake = Math.max(fx.shake, v >= 18 ? 9 : v >= 10 ? 4 : 1.5);
      spawnSparks(s[o], s[o + 1], s[o + 6] || 1, v, i);
      if (i === 1) coachHit();
      sfx.hit(v, i === 1);
      vib(i === 1 ? (v >= 18 ? 25 : 12) : 18);
    }
    fx.prevPct[i] = pct;
    const elim = s[o + 9] > 0;
    if (elim && !fx.prevElim[i]) {
      fx.flash = 1;
      fx.shake = 16;
      fx.ko = 1;
      fx.koText = i === 1 ? "K.O." : "DOWN";
      sfx.ko();
      vib([60, 40, 120]);
    }
    fx.prevElim[i] = elim;
  }
  coachMove(s[H + 4], s[H + 5], dt);
  fx.shake *= 0.85;
  fx.flash *= 0.9;
  fx.ko = Math.max(0, fx.ko - dt / 900);
  ctx.save();
  ctx.clearRect(0, 0, W, Hh);
  // Backdrop: a night, a moon, the villain's towers, a far ridge. Parallax on the camera.
  const g = ctx.createLinearGradient(0, 0, 0, Hh);
  g.addColorStop(0, s[4] > 0 ? "#2a0a30" : "#140a1f");
  g.addColorStop(0.55, "#2a1030");
  g.addColorStop(1, "#07040a");
  ctx.fillStyle = g;
  ctx.fillRect(0, 0, W, Hh);
  ctx.fillStyle = "#f3e9f7";
  for (const st of STARS) {
    ctx.globalAlpha = 0.35 + 0.4 * Math.abs(Math.sin(s[0] / 40 + st.x * 20));
    ctx.fillRect(((st.x * W * 1.3 - cam.x * 0.3) % (W * 1.3) + W * 1.3) % (W * 1.3) - W * 0.15, st.y * Hh, st.r, st.r);
  }
  ctx.globalAlpha = 1;
  const mx = W * 0.78 - cam.x * 0.4, my = Hh * 0.16;
  ctx.fillStyle = "#ffd7e0";
  ctx.shadowColor = "#ff3d5a";
  ctx.shadowBlur = 30;
  ctx.beginPath();
  ctx.arc(mx, my, Math.min(44, W * 0.11), 0, Math.PI * 2);
  ctx.fill();
  ctx.shadowBlur = 0;
  ctx.fillStyle = "#1a0c22";
  for (const t of TOWERS) {
    const tx = X(t.x * 1.6 - cam.x * 0.4 + cam.x), tw = t.w * k * 0.9, th = t.h * k * 0.9;
    ctx.fillRect(tx, Y(fy) - th, tw, th + Hh);
    ctx.fillStyle = "#ffcc3366";
    ctx.fillRect(tx + tw * 0.3, Y(fy) - th * (0.4 + ((t.w * 3) % 5) / 10), 2, 3);
    ctx.fillStyle = "#1a0c22";
  }
  ctx.fillStyle = "#24122c";
  ctx.beginPath();
  ctx.moveTo(-10, Y(fy) + 4);
  for (let i = 0; i <= 12; i++) ctx.lineTo((W * i) / 12, Y(fy) - (6 + 10 * Math.abs(Math.sin(i * 1.7 + 0.3))) * k * 0.5 - cam.x * 0.05);
  ctx.lineTo(W + 10, Y(fy) + 4);
  ctx.fill();
  if (fx.shake > 0.5) ctx.translate((Math.random() - 0.5) * fx.shake, (Math.random() - 0.5) * fx.shake);
  // Stage: a stone slab with a lit lip and a torch at each end.
  ctx.fillStyle = "#3b2448";
  ctx.fillRect(X(x0), Y(fy), (x1 - x0) * k, Hh * 2);
  ctx.fillStyle = "#2a1834";
  for (let i = 0; i < 6; i++) ctx.fillRect(X(x0) + ((x1 - x0) * k * (i + 0.5)) / 6, Y(fy) + 6 * k, 1.5, Hh);
  ctx.fillStyle = "#6b3f82";
  ctx.fillRect(X(x0), Y(fy), (x1 - x0) * k, Math.max(3, 1.2 * k));
  for (const tx of [x0 + 4, x1 - 4]) {
    ctx.fillStyle = "#1a0c22";
    ctx.fillRect(X(tx) - 1.2 * k, Y(fy) - 14 * k, 2.4 * k, 14 * k);
    const fl = 3 + Math.sin(s[0] / 3 + tx) * 1.2;
    ctx.fillStyle = "#ff8a3d";
    ctx.beginPath();
    ctx.ellipse(X(tx), Y(fy) - 15 * k, 2.2 * k, fl * k, 0, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = "#ffcc33";
    ctx.beginPath();
    ctx.ellipse(X(tx), Y(fy) - 14.6 * k, 1.1 * k, fl * k * 0.5, 0, 0, Math.PI * 2);
    ctx.fill();
  }
  // Projectiles.
  const pc = s[9];
  for (let j = 0; j < pc; j++) {
    const o = H + 2 * F + j * P;
    ctx.fillStyle = s[o + 2] === 0 ? "#d9a6ff" : "#ff9aa8";
    ctx.beginPath();
    ctx.arc(X(s[o]), Y(s[o + 1]), 3.5 * k, 0, Math.PI * 2);
    ctx.fill();
  }
  // Fighters.
  for (let i = 0; i < 2; i++) {
    const o = H + i * F;
    const x = s[o], y = s[o + 1], state = s[o + 4], slot = s[o + 5], facing = s[o + 6] || (i === 0 ? 1 : -1);
    const hitlag = s[o + 7], elim = s[o + 9] > 0, intang = s[o + 10] > 0, sf = s[o + 12], grounded = s[o + 11] > 0;
    if (elim) continue;
    if (intang && Math.floor(s[0] / 4) % 2 === 0) ctx.globalAlpha = 0.45;
    const body = hitlag > 0 && (state === 10 || state === 11) ? "#ffffff" : i === 0 ? "#b44cff" : "#ff3d5a";
    const w = 9 * k, h = 15 * k;
    // Shadow on the slab.
    if (x >= x0 && x <= x1) {
      ctx.fillStyle = "#00000055";
      ctx.beginPath();
      ctx.ellipse(X(x), Y(fy) + 1, w * 0.7 * (grounded ? 1 : 0.6), 2 * k * (grounded ? 1 : 0.6), 0, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.save();
    ctx.translate(X(x), Y(y));
    if (hitlag > 0) ctx.translate((Math.random() - 0.5) * 2 * k, 0);
    let tilt = 0, sx = 1, sy = 1;
    if (state === 10 || state === 11) { tilt = -facing * 0.35; sx = 1.15; sy = 0.85; }
    if (state === 7 && slot === 2) { tilt = facing * (sf < 17 ? -0.25 : 0.2); sx = sf < 17 ? 0.9 : 1.2; sy = sf < 17 ? 1.1 : 0.9; }
    if (state === 7 && slot !== 2) { sx = 1.1; sy = 0.95; }
    if (state === 2 || state === 3) tilt = facing * 0.12;
    if (!grounded && state !== 10 && state !== 11) { sx = 0.92; sy = 1.08; }
    ctx.rotate(tilt);
    ctx.scale(sx, sy);
    ctx.fillStyle = body;
    roundRect(-w / 2, -h, w, h, 3 * k);
    ctx.fill();
    // Horns for the evil one, a crest for the CPU.
    ctx.fillStyle = i === 0 ? "#e7c2ff" : "#ffb3bd";
    if (i === 0) { ctx.fillRect(-w / 2 + 0.5 * k, -h - 2.5 * k, 1.6 * k, 3 * k); ctx.fillRect(w / 2 - 2.1 * k, -h - 2.5 * k, 1.6 * k, 3 * k); }
    else ctx.fillRect(-1 * k, -h - 2 * k, 2 * k, 2.5 * k);
    // Eyes: looking where it faces.
    ctx.fillStyle = "#120a16";
    ctx.fillRect(facing * 1.5 * k - 1.2 * k, -h + 3.5 * k, 2.4 * k, 2.4 * k);
    ctx.fillStyle = state === 10 || state === 11 ? "#ff3d5a" : "#fff";
    ctx.fillRect(facing * 2 * k - 0.6 * k, -h + 4 * k, 1.2 * k, 1.2 * k);
    // Attack arcs.
    if (state === 7) {
      ctx.fillStyle = i === 0 ? "#e7c2ff99" : "#ffb3bd99";
      ctx.beginPath();
      if (slot === 0 || slot === 1) ctx.arc(facing * 9 * k, -9 * k, 5 * k, 0, Math.PI * 2);
      else if (slot === 2) ctx.arc(facing * 10 * k, -8 * k, (sf >= 17 ? 9 : 4) * k, 0, Math.PI * 2);
      else ctx.arc(facing * 7 * k, -8 * k, 6 * k, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.restore();
    ctx.globalAlpha = 1;
    // Name tag.
    ctx.fillStyle = i === 0 ? "#d9a6ff" : "#ff9aa8";
    ctx.font = `700 ${Math.max(10, 3.2 * k)}px system-ui, sans-serif`;
    ctx.textAlign = "center";
    ctx.fillText(i === 0 ? "YOU" : "CPU", X(x), Y(y) - h - 5 * k);
  }
  // Sparks.
  fx.sparks = fx.sparks.filter((p) => p.t < p.life);
  for (const p of fx.sparks) {
    p.t += dt;
    const a = 1 - p.t / p.life;
    ctx.globalAlpha = a;
    if (p.ring) {
      ctx.strokeStyle = p.c;
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.arc(X(p.x), Y(p.y), (1 - a) * 22 * k, 0, Math.PI * 2);
      ctx.stroke();
      continue;
    }
    p.x += p.vx * dt * 0.06;
    p.y += p.vy * dt * 0.06;
    p.vy -= dt * 0.008;
    ctx.fillStyle = p.c;
    ctx.fillRect(X(p.x) - p.r * k * 0.5, Y(p.y) - p.r * k * 0.5, p.r * k, p.r * k);
  }
  ctx.globalAlpha = 1;
  // Floating numbers.
  ctx.textAlign = "center";
  fx.nums = fx.nums.filter((n) => n.t < 700);
  for (const n of fx.nums) {
    n.t += dt;
    const a = 1 - n.t / 700;
    const pop = n.t < 120 ? 1.4 - (n.t / 120) * 0.4 : 1;
    ctx.globalAlpha = a;
    ctx.fillStyle = n.who === 1 ? "#ffcc33" : "#ff6b7d";
    const size = Math.max(14, (4.5 + Math.min(6, n.v * 0.25)) * k) * pop;
    ctx.font = `900 ${size}px system-ui, sans-serif`;
    ctx.lineWidth = 3;
    ctx.strokeStyle = "#120a16";
    const tx = X(n.x), ty = Y(n.y) - n.t * 0.05;
    ctx.strokeText(`${n.who === 1 ? "+" : "-"}${Math.round(n.v)}`, tx, ty);
    ctx.fillText(`${n.who === 1 ? "+" : "-"}${Math.round(n.v)}`, tx, ty);
  }
  ctx.globalAlpha = 1;
  if (fx.flash > 0.05) {
    ctx.fillStyle = `rgba(255,255,255,${fx.flash * 0.7})`;
    ctx.fillRect(-50, -50, W + 100, Hh + 100);
  }
  // Countdown / sudden death / KO banners.
  if (s[1] === 0) banner(W, Hh, "READY", "#ffcc33");
  if (s[1] === 2) banner(W, Hh, "SUDDEN DEATH", "#ff3d5a");
  if (fx.ko > 0) {
    const sc = 1 + Math.max(0, fx.ko - 0.8) * 4;
    ctx.save();
    ctx.translate(W / 2, Hh * 0.32);
    ctx.scale(sc, sc);
    ctx.fillStyle = fx.koText === "K.O." ? "#ffcc33" : "#ff3d5a";
    ctx.font = "900 64px system-ui, sans-serif";
    ctx.textAlign = "center";
    ctx.lineWidth = 6;
    ctx.strokeStyle = "#120a16";
    ctx.strokeText(fx.koText, 0, 0);
    ctx.fillText(fx.koText, 0, 0);
    ctx.restore();
  }
  ctx.restore();
  // HUD.
  const pm = $("pctMe"), pcp = $("pctCpu");
  pm.textContent = `${Math.round(s[H + 2])}%`;
  pcp.textContent = `${Math.round(s[H + F + 2])}%`;
  pm.style.transform = fx.shake > 2 && s[H + 7] > 0 ? "scale(1.15)" : "";
  pcp.style.transform = fx.shake > 2 && s[H + F + 7] > 0 ? "scale(1.15)" : "";
  $("clock").textContent = s[3];
}
function banner(W, Hh, text, color) {
  ctx.fillStyle = color;
  ctx.font = "900 40px system-ui, sans-serif";
  ctx.textAlign = "center";
  ctx.fillText(text, W / 2, Hh * 0.3);
}
function roundRect(x, y, w, h, r) {
  ctx.beginPath();
  ctx.moveTo(x + r, y);
  ctx.arcTo(x + w, y, x + w, y + h, r);
  ctx.arcTo(x + w, y + h, x, y + h, r);
  ctx.arcTo(x, y + h, x, y, r);
  ctx.arcTo(x, y, x + w, y, r);
  ctx.closePath();
}

function finish(s) {
  const won = game.result() === 1;
  const streakBefore = save.streak;
  const pay = em.reward(level, won, streakBefore, save.corruption);
  save.coins += pay;
  save.fights += 1;
  save.rec[level][won ? 0 : 1] += 1;
  let unlocked = "";
  if (won) {
    save.wins += 1;
    save.streak += 1;
    save.best = Math.max(save.best, save.streak);
    save.winsAt[level] += 1;
    if (level === save.unlocked && save.unlocked < LEVELS && save.winsAt[level] >= UNLOCK_WINS) {
      save.unlocked += 1;
      unlocked = save.unlocked > CHAMPION ? `EVIL HOUR ${save.unlocked - CHAMPION} OPENED` : `LEVEL ${save.unlocked} OPENED`;
    }
  } else {
    save.streak = 0;
  }
  store();
  recEnd(won, game.frames());
  const v = $("verdict");
  v.textContent = won ? (level === CHAMPION ? "CHAMPION DOWN" : level === LEVELS ? "THE LAST HOUR" : "WIN") : (s[2] < 0 ? "DRAW" : "LOSS");
  v.className = "verdict " + (won ? "win" : "loss");
  const pool = won ? (level === CHAMPION ? LINES.boss.concat(LINES.win) : level > CHAMPION ? LINES.hour.concat(LINES.win) : LINES.win) : LINES.loss;
  $("line").textContent = pool[(save.fights * 7 + level) % pool.length];
  $("unlock").textContent = unlocked || (won && save.streak > 1 ? `streak ${save.streak}` : "");
  if (won) sfx.win(); else sfx.loss();
  countUp($("earned"), pay);
  fountain(pay, won);
  $("result").classList.add("on");
}
function countUp(el, to) {
  const t0 = performance.now();
  const dur = Math.min(900, 200 + to);
  let lastTick = 0;
  const tick = (now) => {
    const a = Math.min(1, (now - t0) / dur);
    el.textContent = fmt(to * (1 - Math.pow(1 - a, 3)));
    if (now - lastTick > 70 && a < 1) { sfx.coin(); lastTick = now; }
    if (a < 1) requestAnimationFrame(tick);
  };
  requestAnimationFrame(tick);
}
// The spite fountain: coins up from the bottom of the result card, falling back under gravity.
function fountain(pay, won) {
  const c = $("coinsCv");
  const r = c.getBoundingClientRect();
  const dpr = Math.min(2, window.devicePixelRatio || 1);
  c.width = Math.round(r.width * dpr);
  c.height = Math.round(r.height * dpr);
  const g = c.getContext("2d");
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  const n = Math.min(140, 12 + Math.round(Math.sqrt(pay) * (won ? 3 : 1)));
  const coins = Array.from({ length: n }, (_, i) => ({ x: r.width / 2 + (Math.random() - 0.5) * 40, y: r.height + 10, vx: (Math.random() - 0.5) * 9, vy: -(11 + Math.random() * 9), s: 5 + Math.random() * 5, d: i * 12, spin: Math.random() * 6 }));
  const t0 = performance.now();
  let lastT = t0;
  const tick = (now) => {
    const dt = Math.min(50, now - lastT);
    lastT = now;
    g.clearRect(0, 0, r.width, r.height);
    let alive = false;
    for (const q of coins) {
      if (now - t0 < q.d) { alive = true; continue; }
      q.x += q.vx * dt / 16;
      q.y += q.vy * dt / 16;
      q.vy += 0.5 * dt / 16;
      q.spin += dt / 90;
      if (q.y < r.height + 20) alive = true; else continue;
      const wobble = Math.abs(Math.cos(q.spin));
      g.fillStyle = "#ffcc33";
      g.beginPath();
      g.ellipse(q.x, q.y, q.s * Math.max(0.2, wobble), q.s, 0, 0, Math.PI * 2);
      g.fill();
      g.fillStyle = "#c98f0a";
      g.beginPath();
      g.ellipse(q.x, q.y, q.s * 0.55 * Math.max(0.2, wobble), q.s * 0.55, 0, 0, Math.PI * 2);
      g.fill();
    }
    if (alive && now - t0 < 4000 && $("result").classList.contains("on")) requestAnimationFrame(tick);
    else g.clearRect(0, 0, r.width, r.height);
  };
  requestAnimationFrame(tick);
}

// ---------------------------------------------------------------------------------------------
// Input and routing
// ---------------------------------------------------------------------------------------------
function show(id) {
  for (const s of document.querySelectorAll(".screen")) s.classList.toggle("on", s.id === id);
  if (id === "ladder") renderLadder();
}
function pressOn(e) { ensureAudio(true); if (game && !game.over()) { down = true; e.preventDefault(); } }
function pressOff() { down = false; }
cv.addEventListener("pointerdown", pressOn);
window.addEventListener("pointerup", pressOff);
window.addEventListener("pointercancel", pressOff);
cv.addEventListener("contextmenu", (e) => e.preventDefault());
window.addEventListener("keydown", (e) => {
  if (e.code === "Space" || e.code === "Enter") {
    ensureAudio(true);
    if ($("fight").classList.contains("on")) {
      if (game && game.over() && e.code === "Enter") { startFight(); }
      else { down = true; }
      e.preventDefault();
    } else if ($("ladder").classList.contains("on") && e.code === "Enter") {
      startFight();
    }
  }
});
window.addEventListener("keyup", (e) => { if (e.code === "Space") down = false; });
window.addEventListener("blur", pressOff);
$("fightBtn").onclick = startFight;
$("againBtn").onclick = startFight;
$("backBtn").onclick = () => show("ladder");
$("reset").onclick = (e) => { e.preventDefault(); if (confirm("Throw away every rank and every coin?")) { save = fresh(); while (save.tiers.length < kinds) save.tiers.push(0); store(); renderLadder(); } };

// Debug hooks for the headless gate (tools/qa.mjs): never used by the page itself.
window.evil = { get save() { return save; }, set save(s) { save = s; store(); renderLadder(); }, startFight, show, get game() { return game; }, setDown: (d) => { down = d; }, get taps() { return taps; }, get coach() { return coach; }, corrupt, em, audioState: () => (audio.ctx ? audio.ctx.state : "none"), audioSuspend: () => (audio.ctx ? audio.ctx.suspend() : null) };

(async () => {
  try {
    await init();
    kinds = em.kinds();
    maxTier = em.max_tier();
    LEVELS = em.levels();
    CHAMPION = em.champion();
    save = load();
    renderMute();
    renderLadder();
    $("loading").classList.add("off");
  } catch (e) {
    $("status").textContent = "failed to load: " + e;
  }
})();
