// The coffee cup on the front page. Click it and a slow, quiet jazz loop plays; click again and it stops.
// Nothing is downloaded: the music is made right here by the browser, a little different every time.
// It is an original loop (electric piano, walking bass, brushes, a few vibraphone notes), not a recording.
//
// Things you might want to change:
//   BPM     how fast it is
//   VOLUME  how loud it is (0 to 1)
//   BARS    the chords, one per bar, as piano-key numbers (60 is middle C)
(function () {
  var btn = document.getElementById('coffee');
  var AC = window.AudioContext || window.webkitAudioContext;
  if (!btn || !AC) return;
  var wrap = btn.parentNode;

  var BPM = 76;
  var VOLUME = 0.7;
  var BEAT = 60 / BPM;
  var SWING = 2 / 3; // where the off-beat falls inside a beat

  // One bar each: bass (four walking notes), keys (the chord), lead (notes the vibraphone may pick).
  var BARS = [
    { bass: [38, 41, 45, 44], keys: [53, 57, 60, 64], lead: [72, 74, 76, 77, 81] }, // D minor 9
    { bass: [43, 47, 50, 49], keys: [53, 57, 59, 64], lead: [71, 74, 76, 79, 81] }, // G 13
    { bass: [48, 43, 40, 46], keys: [52, 55, 59, 62], lead: [72, 74, 76, 79, 83] }, // C major 9
    { bass: [45, 49, 52, 51], keys: [55, 58, 61, 65], lead: [73, 76, 77, 79] },     // A 7
    { bass: [50, 45, 41, 38], keys: [53, 57, 60, 64], lead: [72, 74, 76, 77, 81] }, // D minor 9
    { bass: [37, 41, 44, 47], keys: [53, 56, 59, 63], lead: [75, 77, 79, 80, 83] }, // D flat 9
    { bass: [48, 52, 55, 52], keys: [52, 55, 59, 62], lead: [72, 74, 76, 79, 83] }, // C major 9
    { bass: [48, 45, 43, 39], keys: [52, 57, 62, 67], lead: [72, 74, 76, 79, 81] }  // C 6/9
  ];

  var session = null; // everything that belongs to the music that is playing now

  function hz(key) { return 440 * Math.pow(2, (key - 69) / 12); }

  function start() {
    var ctx = new AC();
    var s = { ctx: ctx, bar: 0, next: 0, timer: 0, leadAt: 2, rest: 3, run: 0 };

    // Everything goes into "mix", then a little room echo, a limiter and the volume knob.
    s.out = ctx.createGain();
    s.out.gain.value = 0;
    var limit = ctx.createDynamicsCompressor();
    limit.threshold.value = -14; limit.ratio.value = 6; limit.attack.value = 0.01; limit.release.value = 0.3;
    s.mix = ctx.createGain();
    var room = ctx.createConvolver();
    room.buffer = roomSound(ctx);
    var wet = ctx.createGain();
    wet.gain.value = 0.22;
    s.mix.connect(limit);
    s.mix.connect(room); room.connect(wet); wet.connect(limit);
    limit.connect(s.out); s.out.connect(ctx.destination);

    // The electric piano goes through a soft filter and a slow wobble.
    s.keys = ctx.createGain();
    var soft = ctx.createBiquadFilter();
    soft.type = 'lowpass'; soft.frequency.value = 2000;
    var wobble = ctx.createOscillator(), depth = ctx.createGain();
    wobble.frequency.value = 4.2; depth.gain.value = 0.12;
    wobble.connect(depth); depth.connect(s.keys.gain); wobble.start();
    s.keys.connect(soft); soft.connect(s.mix);

    s.hiss = hiss(ctx);

    var now = ctx.currentTime;
    s.out.gain.setValueAtTime(0, now);
    s.out.gain.linearRampToValueAtTime(VOLUME, now + 1.5);
    s.next = now + 0.12;
    s.timer = setInterval(function () { fill(s); }, 100);
    fill(s);
    if (ctx.state === 'suspended' && ctx.resume) ctx.resume();
    return s;
  }

  function stop(s) {
    clearInterval(s.timer);
    var now = s.ctx.currentTime;
    s.out.gain.cancelScheduledValues(now);
    s.out.gain.setValueAtTime(s.out.gain.value, now);
    s.out.gain.linearRampToValueAtTime(0, now + 0.7);
    setTimeout(function () { if (s.ctx.state !== 'closed') s.ctx.close(); }, 900);
  }

  // Write the music a bar at a time, a little ahead of where the playing is.
  function fill(s) {
    var now = s.ctx.currentTime;
    if (s.next < now) s.next = now + 0.05;
    while (s.next < now + 1.5) {
      bar(s, BARS[s.bar % BARS.length], s.bar, s.next);
      s.next += 4 * BEAT;
      s.bar++;
    }
  }

  function bar(s, b, n, t) {
    var i;
    // Walking bass, one note a beat.
    for (i = 0; i < 4; i++) bass(s, b.bass[i], t + i * BEAT, i === 0 ? 0.3 : 0.24);

    // Piano chords, twice a bar, never quite on the same beats two bars running.
    var hits = n % 2 === 0 ? [0, 1 + SWING] : [SWING, 2 + SWING];
    for (i = 0; i < hits.length; i++) {
      for (var k = 0; k < b.keys.length; k++) {
        // The notes of a chord land a hair apart, like fingers do.
        piano(s, b.keys[k], t + hits[i] * BEAT + k * 0.012 + Math.random() * 0.006, 0.085);
      }
    }

    // Brushes: ding, ding-a, ding, ding-a.
    var taps = [0, 1, 1 + SWING, 2, 3, 3 + SWING];
    for (i = 0; i < taps.length; i++) {
      var backbeat = taps[i] === 1 || taps[i] === 3;
      brush(s, t + taps[i] * BEAT, backbeat ? 0.05 : 0.03, backbeat ? 0.06 : 0.13);
    }

    // Vibraphone: a few notes, then a rest, wandering up and down the notes that fit the chord.
    for (i = 0; i < 8; i++) {
      var when = t + (Math.floor(i / 2) + (i % 2 ? SWING : 0)) * BEAT;
      if (s.rest > 0) { s.rest--; continue; }
      if (s.run === 0) s.run = 2 + Math.floor(Math.random() * 3);
      s.leadAt += Math.random() < 0.5 ? -1 : 1;
      if (Math.random() < 0.25) s.leadAt += Math.random() < 0.5 ? -1 : 1;
      s.leadAt = Math.max(0, Math.min(b.lead.length - 1, s.leadAt));
      vibes(s, b.lead[s.leadAt], when + Math.random() * 0.02, 0.075);
      if (--s.run === 0) s.rest = 3 + Math.floor(Math.random() * 6);
    }
  }

  // One voice: an oscillator with a fade, started at "when" and gone "len" seconds later.
  function tone(s, type, freq, when, peak, attack, len, into) {
    var o = s.ctx.createOscillator(), g = s.ctx.createGain();
    o.type = type;
    o.frequency.value = freq;
    g.gain.setValueAtTime(0.0001, when);
    g.gain.exponentialRampToValueAtTime(peak, when + attack);
    g.gain.exponentialRampToValueAtTime(0.0001, when + len);
    o.connect(g); g.connect(into);
    o.start(when); o.stop(when + len + 0.05);
  }

  function piano(s, key, when, loud) {
    var f = hz(key);
    tone(s, 'sine', f, when, loud, 0.008, 2.4, s.keys);
    tone(s, 'triangle', f * 1.003, when, loud * 0.35, 0.008, 1.6, s.keys);
    tone(s, 'sine', f * 2, when, loud * 0.3, 0.004, 0.5, s.keys); // the bell at the front of the note
  }

  function bass(s, key, when, loud) {
    var f = hz(key);
    tone(s, 'sine', f, when, loud, 0.015, BEAT * 1.05, s.mix);
    tone(s, 'triangle', f * 2, when, loud * 0.28, 0.01, BEAT * 0.7, s.mix); // so small speakers can hear it
  }

  function vibes(s, key, when, loud) {
    var f = hz(key);
    tone(s, 'sine', f, when, loud, 0.006, 1.8, s.mix);
    tone(s, 'sine', f * 4, when, loud * 0.12, 0.003, 0.25, s.mix);
  }

  function brush(s, when, loud, len) {
    var src = s.ctx.createBufferSource(), hp = s.ctx.createBiquadFilter(), g = s.ctx.createGain();
    src.buffer = s.hiss;
    hp.type = 'highpass'; hp.frequency.value = 6500;
    g.gain.setValueAtTime(0.0001, when);
    g.gain.exponentialRampToValueAtTime(loud, when + 0.006);
    g.gain.exponentialRampToValueAtTime(0.0001, when + len);
    src.connect(hp); hp.connect(g); g.connect(s.mix);
    src.start(when, Math.random() * 0.5); src.stop(when + len + 0.05);
  }

  function hiss(ctx) {
    var buf = ctx.createBuffer(1, ctx.sampleRate, ctx.sampleRate), d = buf.getChannelData(0);
    for (var i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    return buf;
  }

  // A made-up room: two seconds of hiss that dies away.
  function roomSound(ctx) {
    var len = Math.floor(ctx.sampleRate * 2.2), buf = ctx.createBuffer(2, len, ctx.sampleRate);
    for (var c = 0; c < 2; c++) {
      var d = buf.getChannelData(c);
      for (var i = 0; i < len; i++) d[i] = (Math.random() * 2 - 1) * Math.pow(1 - i / len, 2.6);
    }
    return buf;
  }

  btn.addEventListener('click', function () {
    if (session) { stop(session); session = null; }
    else session = start();
    wrap.classList.toggle('playing', !!session);
    btn.setAttribute('aria-pressed', session ? 'true' : 'false');
  });
})();
