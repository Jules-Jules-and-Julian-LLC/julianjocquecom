// The coffee cup on the front page. Click it and a slow, rainy coffee-shop jazz loop plays; click again and it stops.
// Nothing is downloaded: the music is made right here by the browser, a little different every time.
// It is an original loop played on the sounds of an old game console: a square-wave "horn" for the tune,
// soft held chords, a walking triangle bass, noise for the brushes and cymbal, and a hiss of rain.
// It is not a recording and not a copy of any game's music.
//
// While it plays, the cup rocks and a note pops off it for every note of the tune. Both follow the music's
// own clock, so they stay in time: the cup leans one way on a beat and the other way on the next.
//
// Things you might want to change:
//   BPM     how fast it is
//   SWING   how lazy the off-beats are (0.5 is straight, 0.67 is a full shuffle)
//   VOLUME  how loud it is (0 to 1)
//   RAIN    how loud the rain is (0 for none)
//   BARS    the chords, one per bar, as piano-key numbers (60 is middle C)
//   LEAN    how far the cup rocks, in degrees
(function () {
  var btn = document.getElementById('coffee');
  var AC = window.AudioContext || window.webkitAudioContext;
  if (!btn || !AC) return;
  var wrap = btn.parentNode;
  var notes = wrap.querySelector('.notes');

  var BPM = 92;
  var SWING = 0.64;
  var VOLUME = 0.7;
  var RAIN = 0.03;
  var LEAN = 5;
  var BEAT = 60 / BPM;

  // One bar each, a minor-key round of eight:
  //   walk   the four bass notes, one per beat (the last one leans into the next bar)
  //   chord  the notes the soft keys hold
  //   lead   notes the horn may pick, low to high
  var BARS = [
    { walk: [41, 44, 48, 47], chord: [56, 60, 63, 67], lead: [60, 63, 65, 67, 68, 72, 75] }, // F minor 9
    { walk: [46, 44, 41, 40], chord: [56, 60, 62, 67], lead: [62, 65, 67, 68, 70, 72, 74] }, // B flat 13
    { walk: [39, 43, 46, 45], chord: [55, 58, 62, 65], lead: [62, 63, 65, 67, 70, 72, 74] }, // E flat major 9
    { walk: [44, 48, 51, 49], chord: [55, 60, 63, 67], lead: [60, 63, 65, 67, 68, 72, 75] }, // A flat major 7
    { walk: [50, 53, 48, 44], chord: [53, 56, 60, 62], lead: [60, 62, 65, 68, 72, 74, 77] }, // D half-diminished
    { walk: [43, 47, 50, 49], chord: [53, 56, 59, 62], lead: [59, 62, 65, 67, 68, 71, 74] }, // G 7 flat 9
    { walk: [48, 46, 43, 37], chord: [51, 55, 58, 62], lead: [60, 62, 63, 67, 70, 72, 74] }, // C minor 9
    { walk: [36, 40, 43, 42], chord: [52, 58, 63, 67], lead: [60, 63, 64, 67, 70, 72, 75] }  // C 7, turning back to the top
  ];

  var session = null; // everything that belongs to the music that is playing now

  function hz(key) { return 440 * Math.pow(2, (key - 69) / 12); }

  // Where the eight half-beats of a bar fall. The off-beats come late: that is the swing.
  function slot(t, i) { return t + Math.floor(i / 2) * BEAT + (i % 2 ? SWING * BEAT : 0); }

  // The square wave of an old console ("duty" is how much of each wave is high).
  function pulse(ctx, duty) {
    var n = 32, real = new Float32Array(n), imag = new Float32Array(n);
    for (var i = 1; i < n; i++) real[i] = (2 / (i * Math.PI)) * Math.sin(i * Math.PI * duty);
    return ctx.createPeriodicWave(real, imag);
  }

  function start() {
    var ctx = new AC();
    var s = { ctx: ctx, bar: 0, next: 0, timer: 0, frame: 0, t0: 0, leadAt: 4, rest: 3, run: 0, pops: [] };

    // Everything goes into "mix", then a filter that takes the top off (a worn tape), a limiter and the volume knob.
    s.out = ctx.createGain();
    s.out.gain.value = 0;
    var limit = ctx.createDynamicsCompressor();
    limit.threshold.value = -14; limit.ratio.value = 6; limit.attack.value = 0.01; limit.release.value = 0.3;
    var worn = ctx.createBiquadFilter();
    worn.type = 'lowpass'; worn.frequency.value = 6500; worn.Q.value = 0.2;
    s.mix = ctx.createGain();
    s.mix.connect(worn); worn.connect(limit); limit.connect(s.out); s.out.connect(ctx.destination);

    // The horn goes through a dark filter and a quiet echo, like the back of a room.
    s.lead = ctx.createBiquadFilter();
    s.lead.type = 'lowpass'; s.lead.frequency.value = 1500; s.lead.Q.value = 0.9;
    s.lead.connect(s.mix);
    var echo = ctx.createDelay(1.5), back = ctx.createGain(), dull = ctx.createBiquadFilter(), wet = ctx.createGain();
    echo.delayTime.value = BEAT * 1.5; back.gain.value = 0.25; wet.gain.value = 0.22;
    dull.type = 'lowpass'; dull.frequency.value = 1100;
    s.lead.connect(echo); echo.connect(dull); dull.connect(back); back.connect(echo); dull.connect(wet); wet.connect(s.mix);

    // The held chords go through a filter too, so they sit behind the horn.
    s.keys = ctx.createBiquadFilter();
    s.keys.type = 'lowpass'; s.keys.frequency.value = 1800; s.keys.Q.value = 0.3;
    s.keys.connect(s.mix);

    s.horn = pulse(ctx, 0.5);
    s.reed = pulse(ctx, 0.25);
    s.hiss = hiss(ctx);
    if (RAIN > 0) rain(s);

    var now = ctx.currentTime;
    s.out.gain.setValueAtTime(0, now);
    s.out.gain.linearRampToValueAtTime(VOLUME, now + 1.2);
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
    s.out.gain.linearRampToValueAtTime(0, now + 0.6);
    setTimeout(function () { if (s.ctx.state !== 'closed') s.ctx.close(); }, 800);
  }

  // Write the music a bar at a time, a little ahead of where the playing is.
  function fill(s) {
    var now = s.ctx.currentTime;
    if (s.next < now) {
      // The page was in the background and fell behind: pick up on the next whole beat, so the cup stays in time.
      s.next = s.t0 + Math.ceil((now + 0.05 - s.t0) / BEAT) * BEAT;
    }
    while (s.next < now + 1.5) {
      bar(s, BARS[s.bar % BARS.length], BARS[(s.bar + 1) % BARS.length], s.next);
      s.next += 4 * BEAT;
      s.bar++;
    }
  }

  function bar(s, b, after, t) {
    var i;

    // Bass: it walks, one note to a beat.
    for (i = 0; i < 4; i++) tone(s, 'triangle', hz(b.walk[i]), t + i * BEAT, 0.3, 0.012, BEAT * 0.92, s.mix);

    // Keys: the chord on the first beat, left to ring. Now and then they come in early with the next bar's chord.
    chord(s, b.chord, t, BEAT * 3.1, 0.034);
    if (Math.random() < 0.4) chord(s, after.chord, slot(t, 7), BEAT * 0.3, 0.028);

    // Drums: the cymbal goes "ding, ding-a-ding", and a brush sweeps on two and four.
    for (i = 0; i < 4; i++) {
      noise(s, t + i * BEAT, 0.02, 0.09, 8000, 'highpass');
      if (i % 2) {
        noise(s, slot(t, i * 2 + 1), 0.012, 0.05, 8000, 'highpass');
        sweep(s, t + i * BEAT);
      }
    }

    // Horn: a short phrase, then it waits. It mostly drifts downward and ends on a long note.
    for (i = 0; i < 8; i++) {
      if (s.rest > 0) { s.rest--; continue; }
      if (s.run === 0) {
        s.run = 2 + Math.floor(Math.random() * 4);
        s.leadAt = 3 + Math.floor(Math.random() * 4); // start a phrase high-ish
      } else {
        s.leadAt += Math.random() < 0.65 ? -1 : 1;
        if (Math.random() < 0.2) s.leadAt += Math.random() < 0.5 ? -1 : 1;
      }
      s.leadAt = Math.max(0, Math.min(b.lead.length - 1, s.leadAt));
      var last = --s.run === 0;
      var when = slot(t, i);
      if (last) {
        sing(s, b.lead[s.leadAt], when, BEAT * (2 + Math.random() * 1.2), true);
        s.rest = 4 + Math.floor(Math.random() * 4); // let it ring, then breathe
      } else if (i % 2 === 0 && Math.random() < 0.35) {
        sing(s, b.lead[s.leadAt], when, BEAT * 0.95, true); // a whole beat, taking the off-beat with it
        i++;
      } else {
        sing(s, b.lead[s.leadAt], when, (slot(t, i + 1) - when) * 0.95, false);
      }
      s.pops.push(when);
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

  // The keys: each note is struck and dies away, like an electric piano.
  function chord(s, keys, when, len, peak) {
    for (var i = 0; i < keys.length; i++) {
      var o = s.ctx.createOscillator(), g = s.ctx.createGain(), at = when + i * 0.012; // rolled a touch, bottom to top
      o.setPeriodicWave(s.reed);
      o.frequency.value = hz(keys[i]);
      g.gain.setValueAtTime(0.0001, at);
      g.gain.exponentialRampToValueAtTime(peak, at + 0.015);
      g.gain.exponentialRampToValueAtTime(peak * 0.35, at + len * 0.5);
      g.gain.exponentialRampToValueAtTime(0.0001, at + len);
      o.connect(g); g.connect(s.keys);
      o.start(at); o.stop(at + len + 0.05);
    }
  }

  // The horn: a square wave that swells in, scoops up into its longer notes, and wobbles once it has been held a while.
  function sing(s, key, when, len, long) {
    var o = tone(s, s.horn, hz(key), when, 0.085, 0.035, len, s.lead);
    if (long) {
      o.frequency.setValueAtTime(hz(key - 1), when);
      o.frequency.exponentialRampToValueAtTime(hz(key), when + 0.09);
    }
    if (len > BEAT * 1.5) {
      var wob = s.ctx.createOscillator(), depth = s.ctx.createGain();
      wob.frequency.value = 5;
      depth.gain.setValueAtTime(0, when + len * 0.3);
      depth.gain.linearRampToValueAtTime(hz(key) * 0.009, when + len * 0.75);
      wob.connect(depth); depth.connect(o.frequency);
      wob.start(when); wob.stop(when + len + 0.05);
    }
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

  // A brush across the snare: noise that swells and fades instead of hitting.
  function sweep(s, when) {
    var src = s.ctx.createBufferSource(), f = s.ctx.createBiquadFilter(), g = s.ctx.createGain();
    src.buffer = s.hiss;
    f.type = 'bandpass'; f.frequency.value = 2400; f.Q.value = 0.7;
    g.gain.setValueAtTime(0.0001, when - 0.06);
    g.gain.exponentialRampToValueAtTime(0.03, when);
    g.gain.exponentialRampToValueAtTime(0.0001, when + 0.22);
    src.connect(f); f.connect(g); g.connect(s.mix);
    src.start(Math.max(0, when - 0.06), Math.random() * 0.5); src.stop(when + 0.3);
  }

  // Rain on the window: a steady hiss that slowly comes and goes.
  function rain(s) {
    var src = s.ctx.createBufferSource(), hi = s.ctx.createBiquadFilter(), lo = s.ctx.createBiquadFilter(), g = s.ctx.createGain();
    src.buffer = s.hiss; src.loop = true;
    hi.type = 'highpass'; hi.frequency.value = 1200;
    lo.type = 'lowpass'; lo.frequency.value = 5200;
    g.gain.value = RAIN;
    var gust = s.ctx.createOscillator(), amount = s.ctx.createGain();
    gust.frequency.value = 0.11; amount.gain.value = RAIN * 0.35;
    gust.connect(amount); amount.connect(g.gain);
    src.connect(hi); hi.connect(lo); lo.connect(g); g.connect(s.mix);
    src.start(); gust.start();
  }

  function hiss(ctx) {
    var buf = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate), d = buf.getChannelData(0);
    for (var i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    return buf;
  }

  // Many times a second: put the cup where the music is, and pop a note for each horn note that has just sounded.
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
