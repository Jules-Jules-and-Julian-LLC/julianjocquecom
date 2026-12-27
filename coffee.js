// The coffee cup on the front page. Click it and a small video-game cafe loop plays; click again and it stops.
// Nothing is downloaded: the music is made right here by the browser, a little different every time.
// It is an original loop in the style of an old game console: two square-wave voices, a triangle bass
// and noise for drums. It is not a recording and not a copy of any game's music.
//
// While it plays, the cup rocks and the notes pop off it. Both follow the music's own clock,
// so they stay in time: the cup leans one way on a beat and the other way on the next,
// and a note pops each time the melody plays one.
//
// Things you might want to change:
//   BPM     how fast it is
//   VOLUME  how loud it is (0 to 1)
//   BARS    the chords, one per bar, as piano-key numbers (60 is middle C)
//   LEAN    how far the cup rocks, in degrees
(function () {
  var btn = document.getElementById('coffee');
  var AC = window.AudioContext || window.webkitAudioContext;
  if (!btn || !AC) return;
  var wrap = btn.parentNode;
  var notes = wrap.querySelector('.notes');

  var BPM = 88;
  var VOLUME = 0.7;
  var LEAN = 7;
  var BEAT = 60 / BPM;

  // One bar each: bass (the root and the note it hops to), chord (four notes the quiet voice runs up and down),
  // lead (notes the melody may pick).
  var BARS = [
    { bass: [45, 52], chord: [57, 60, 64, 67], lead: [69, 72, 74, 76, 79] }, // A minor 7
    { bass: [45, 52], chord: [57, 60, 64, 67], lead: [69, 72, 74, 76, 79] }, // A minor 7
    { bass: [38, 45], chord: [57, 60, 62, 65], lead: [69, 72, 74, 77, 81] }, // D minor 7
    { bass: [43, 50], chord: [55, 59, 62, 65], lead: [67, 71, 74, 77, 79] }, // G 7
    { bass: [48, 43], chord: [55, 59, 60, 64], lead: [67, 72, 74, 76, 79] }, // C major 7
    { bass: [41, 48], chord: [57, 60, 64, 65], lead: [69, 72, 76, 77, 81] }, // F major 7
    { bass: [47, 41], chord: [57, 59, 62, 65], lead: [69, 71, 74, 77, 81] }, // B half-diminished
    { bass: [40, 47], chord: [56, 59, 62, 64], lead: [68, 71, 74, 76, 80] }  // E 7
  ];
  var RUN = [0, 1, 2, 3, 2, 1, 2, 3]; // the order the quiet voice plays the chord's notes in, eight to a bar

  var session = null; // everything that belongs to the music that is playing now

  function hz(key) { return 440 * Math.pow(2, (key - 69) / 12); }

  // The thin, nasal square wave of an old console ("duty" is how much of each wave is high).
  function pulse(ctx, duty) {
    var n = 32, real = new Float32Array(n), imag = new Float32Array(n);
    for (var i = 1; i < n; i++) real[i] = (2 / (i * Math.PI)) * Math.sin(i * Math.PI * duty);
    return ctx.createPeriodicWave(real, imag);
  }

  function start() {
    var ctx = new AC();
    var s = { ctx: ctx, bar: 0, next: 0, timer: 0, frame: 0, t0: 0, leadAt: 2, rest: 2, run: 0, pops: [] };

    // Everything goes into "mix", then a limiter and the volume knob.
    s.out = ctx.createGain();
    s.out.gain.value = 0;
    var limit = ctx.createDynamicsCompressor();
    limit.threshold.value = -14; limit.ratio.value = 6; limit.attack.value = 0.01; limit.release.value = 0.3;
    s.mix = ctx.createGain();
    s.mix.connect(limit); limit.connect(s.out); s.out.connect(ctx.destination);

    // The two square voices go through a filter that takes the sharp edge off.
    s.soft = ctx.createBiquadFilter();
    s.soft.type = 'lowpass'; s.soft.frequency.value = 2600; s.soft.Q.value = 0.3;
    s.soft.connect(s.mix);

    // The melody also gets an echo, the way old game music fakes a big room.
    s.lead = ctx.createGain();
    s.lead.connect(s.soft);
    var echo = ctx.createDelay(1.5), back = ctx.createGain(), dull = ctx.createBiquadFilter(), wet = ctx.createGain();
    echo.delayTime.value = BEAT * 0.75; back.gain.value = 0.3; wet.gain.value = 0.3;
    dull.type = 'lowpass'; dull.frequency.value = 1500;
    s.lead.connect(echo); echo.connect(dull); dull.connect(back); back.connect(echo); dull.connect(wet); wet.connect(s.mix);

    s.thin = pulse(ctx, 0.25);
    s.wide = pulse(ctx, 0.5);
    s.hiss = hiss(ctx);

    var now = ctx.currentTime;
    s.out.gain.setValueAtTime(0, now);
    s.out.gain.linearRampToValueAtTime(VOLUME, now + 0.8);
    s.next = s.t0 = now + 0.12;
    s.timer = setInterval(function () { fill(s); }, 100);
    fill(s);
    if (ctx.state === 'suspended' && ctx.resume) ctx.resume();
    s.frame = requestAnimationFrame(function () { draw(s); });
    return s;
  }

  function stop(s) {
    clearInterval(s.timer);
    cancelAnimationFrame(s.frame);
    btn.style.transform = '';
    var now = s.ctx.currentTime;
    s.out.gain.cancelScheduledValues(now);
    s.out.gain.setValueAtTime(s.out.gain.value, now);
    s.out.gain.linearRampToValueAtTime(0, now + 0.5);
    setTimeout(function () { if (s.ctx.state !== 'closed') s.ctx.close(); }, 700);
  }

  // Write the music a bar at a time, a little ahead of where the playing is.
  function fill(s) {
    var now = s.ctx.currentTime;
    if (s.next < now) {
      // The page was in the background and fell behind: pick up on the next whole beat, so the cup stays in time.
      s.next = s.t0 + Math.ceil((now + 0.05 - s.t0) / BEAT) * BEAT;
    }
    while (s.next < now + 1.5) {
      bar(s, BARS[s.bar % BARS.length], s.bar, s.next);
      s.next += 4 * BEAT;
      s.bar++;
    }
  }

  function bar(s, b, n, t) {
    var i, half = BEAT / 2;

    // Bass: root, a hop up, root, a hop up. The rhythm of a bossa nova.
    var steps = [[0, 0, 1.4], [1.5, 1, 0.45], [2, 0, 1.4], [3.5, 1, 0.45]];
    for (i = 0; i < steps.length; i++) bass(s, b.bass[steps[i][1]], t + steps[i][0] * BEAT, steps[i][2] * BEAT);

    // The quiet voice runs up and down the chord, eight notes to the bar.
    for (i = 0; i < 8; i++) tone(s, s.thin, hz(b.chord[RUN[i]]), t + i * half, 0.035, 0.004, half * 0.85, s.soft);

    // Drums: a soft thump on one and three, a tick on every off-beat, a tap on two and four.
    for (i = 0; i < 4; i++) {
      if (i % 2 === 0) thump(s, t + i * BEAT);
      else noise(s, t + i * BEAT, 0.035, 0.07, 1800, 'bandpass');
      noise(s, t + i * BEAT + half, 0.016, 0.03, 7000, 'highpass');
    }

    // Melody: a few notes, then a rest, wandering up and down the notes that fit the chord.
    for (i = 0; i < 8; i++) {
      var when = t + i * half;
      if (s.rest > 0) { s.rest--; continue; }
      if (s.run === 0) s.run = 3 + Math.floor(Math.random() * 4);
      s.leadAt += Math.random() < 0.5 ? -1 : 1;
      if (Math.random() < 0.25) s.leadAt += Math.random() < 0.5 ? -1 : 1;
      s.leadAt = Math.max(0, Math.min(b.lead.length - 1, s.leadAt));
      var last = --s.run === 0;
      var held = last || Math.random() < 0.3; // the last note of a phrase rings, and so does the odd one in the middle
      sing(s, b.lead[s.leadAt], when, held ? BEAT * 1.4 : half * 0.9);
      s.pops.push(when);
      if (held) { i++; }
      if (last) s.rest = 2 + Math.floor(Math.random() * 4);
    }
  }

  // One voice: an oscillator with a fade, started at "when" and gone "len" seconds later.
  // "shape" is a wave name ('triangle', 'sine') or one of the square waves made above.
  function tone(s, shape, freq, when, peak, attack, len, into) {
    var o = s.ctx.createOscillator(), g = s.ctx.createGain();
    if (typeof shape === 'string') o.type = shape; else o.setPeriodicWave(shape);
    o.frequency.value = freq;
    g.gain.setValueAtTime(0.0001, when);
    g.gain.exponentialRampToValueAtTime(peak, when + attack);
    g.gain.setValueAtTime(peak, when + Math.max(attack, len * 0.6));
    g.gain.exponentialRampToValueAtTime(0.0001, when + len);
    o.connect(g); g.connect(into);
    o.start(when); o.stop(when + len + 0.05);
    return o;
  }

  function bass(s, key, when, len) {
    tone(s, 'triangle', hz(key), when, 0.3, 0.008, len, s.mix);
  }

  // The melody: a square wave with a little wobble once the note has been held a moment.
  function sing(s, key, when, len) {
    var o = tone(s, s.wide, hz(key), when, 0.06, 0.006, len, s.lead);
    if (len > BEAT) {
      var wob = s.ctx.createOscillator(), depth = s.ctx.createGain();
      wob.frequency.value = 5.5;
      depth.gain.setValueAtTime(0, when);
      depth.gain.linearRampToValueAtTime(hz(key) * 0.008, when + len * 0.6);
      wob.connect(depth); depth.connect(o.frequency);
      wob.start(when); wob.stop(when + len + 0.05);
    }
  }

  function thump(s, when) {
    var o = s.ctx.createOscillator(), g = s.ctx.createGain();
    o.type = 'triangle';
    o.frequency.setValueAtTime(140, when);
    o.frequency.exponentialRampToValueAtTime(45, when + 0.09);
    g.gain.setValueAtTime(0.0001, when);
    g.gain.exponentialRampToValueAtTime(0.28, when + 0.004);
    g.gain.exponentialRampToValueAtTime(0.0001, when + 0.14);
    o.connect(g); g.connect(s.mix);
    o.start(when); o.stop(when + 0.2);
  }

  function noise(s, when, loud, len, freq, kind) {
    var src = s.ctx.createBufferSource(), f = s.ctx.createBiquadFilter(), g = s.ctx.createGain();
    src.buffer = s.hiss;
    f.type = kind; f.frequency.value = freq;
    g.gain.setValueAtTime(0.0001, when);
    g.gain.exponentialRampToValueAtTime(loud, when + 0.003);
    g.gain.exponentialRampToValueAtTime(0.0001, when + len);
    src.connect(f); f.connect(g); g.connect(s.mix);
    src.start(when, Math.random() * 0.5); src.stop(when + len + 0.05);
  }

  function hiss(ctx) {
    var buf = ctx.createBuffer(1, ctx.sampleRate, ctx.sampleRate), d = buf.getChannelData(0);
    for (var i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    return buf;
  }

  // Many times a second: put the cup where the music is, and pop a note for each melody note that has just sounded.
  function draw(s) {
    if (session !== s) return;
    // What you hear now was written a moment ago: the sound takes a few hundredths of a second to reach the speaker.
    var heard = s.ctx.currentTime - (s.ctx.outputLatency || s.ctx.baseLatency || 0);
    var beats = (heard - s.t0) / BEAT;
    if (beats > 0) btn.style.transform = 'rotate(' + (-LEAN * Math.cos(Math.PI * beats)).toFixed(2) + 'deg)';
    while (s.pops.length && s.pops[0] <= heard) {
      var late = heard - s.pops.shift();
      if (late < 0.25) pop();
    }
    s.frame = requestAnimationFrame(function () { draw(s); });
  }

  var side = 1;
  function pop() {
    if (!notes) return;
    var b = document.createElement('b');
    b.textContent = Math.random() < 0.5 ? '\u266A' : '\u266B';
    side = -side;
    b.style.setProperty('--x', side * (26 + Math.random() * 14) + 'px');
    b.style.setProperty('--drift', side * (18 + Math.random() * 26) + 'px');
    b.style.setProperty('--turn', side * (8 + Math.random() * 16) + 'deg');
    notes.appendChild(b);
    setTimeout(function () { if (b.parentNode) b.parentNode.removeChild(b); }, 1500);
  }

  btn.addEventListener('click', function () {
    if (session) { stop(session); session = null; }
    else session = start();
    wrap.classList.toggle('playing', !!session);
    btn.setAttribute('aria-pressed', session ? 'true' : 'false');
  });
})();
