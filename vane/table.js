/*
  The drawing and the forms for vane/table.html.
  The game itself (what a move does, what the rules say) is in table-engine.js.
  The saved moves are in table-log.js. Moves made on the page live in the browser until
  someone copies them into table-log.js.
*/
(function () {
  'use strict';
  const T = window.VaneTable, RULES = window.VANE_RULES;
  const LOG = (window.VANE_LOG || []).filter(Boolean).map((m, i) => Object.assign({ uid: 'log-' + i, n: i + 1 }, m));

  /* The room uses Trystero, the same library and version as the chat page. Public relay servers
     only help the devices find each other; the moves go from device to device. The chat page's own
     relay (wss://writeshite.com/nostr) did not answer when this was built. If it comes back, add
     relayUrls: ['wss://writeshite.com/nostr'] to ROOM_CONFIG to use it instead of the public ones. */
  const TRYSTERO = 'https://esm.run/trystero@0.22.0/nostr';
  const ROOM_CONFIG = { appId: 'julianjocquecom-vane-table', rtcConfig: { iceServers: [{ urls: 'stun:stun.l.google.com:19302' }] } };

  const KEY = 'vane-table-unsaved-v1', SEAT = 'vane-table-seat';
  const store = {
    get(k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
    set(k, v) { try { localStorage.setItem(k, v); return true; } catch (e) { return false; } }
  };

  /* ---------- state ---------- */
  let local = [];            // moves made in a browser and not yet in table-log.js
  let at = null;             // null = now; a number = looking at the table after that many moves
  let room = { name: '', bc: null, tr: null, send: null, peers: {}, names: {}, status: '' };
  let remembered = true;

  (function load() {
    try { local = JSON.parse(store.get(KEY) || '[]'); } catch (e) { local = []; }
    if (!Array.isArray(local)) local = [];
    dropSaved();
  })();

  function dropSaved() {
    const saved = {}; LOG.forEach(m => { saved[m.uid] = true; });
    local = local.filter(m => m && m.uid && !saved[m.uid]);
  }
  function persist() { remembered = store.set(KEY, JSON.stringify(local)); }
  function moves() { return LOG.concat(T.order(local)); }
  function stateNow() { return T.replay(RULES, moves()); }
  function nextN() { return moves().reduce((mx, m) => Math.max(mx, m.n || 0), 0) + 1; }
  function uid() { return Date.now().toString(36) + '-' + Math.random().toString(36).slice(2, 9); }

  /* ---------- small DOM helpers ---------- */
  function el(tag, attrs) {
    const e = document.createElement(tag);
    if (attrs) Object.keys(attrs).forEach(k => {
      if (k === 'class') e.className = attrs[k];
      else if (k.slice(0, 2) === 'on') e.addEventListener(k.slice(2), attrs[k]);
      else if (attrs[k] !== false && attrs[k] != null) e.setAttribute(k, attrs[k] === true ? '' : attrs[k]);
    });
    for (let i = 2; i < arguments.length; i++) add(e, arguments[i]);
    return e;
  }
  function add(e, c) {
    if (c == null || c === false) return;
    if (Array.isArray(c)) c.forEach(x => add(e, x));
    else e.appendChild(typeof c === 'string' || typeof c === 'number' ? document.createTextNode(String(c)) : c);
  }
  const $ = id => document.getElementById(id);
  function clear(e) { while (e.firstChild) e.removeChild(e.firstChild); return e; }
  function btn(label, fn, cls) { return el('button', { type: 'button', class: cls || '', onclick: fn }, label); }

  /* A body is plain text. A blank line starts a new paragraph; lines that start with "- " are a list. */
  function prose(text) {
    const out = [];
    String(text || '').split(/\n\s*\n/).forEach(block => {
      let para = [], items = [];
      const flush = () => {
        if (para.length) { out.push(el('p', null, para.join(' '))); para = []; }
        if (items.length) { out.push(el('ul', null, items.map(x => el('li', null, x)))); items = []; }
      };
      block.split('\n').forEach(line => {
        if (/^\s*- /.test(line)) { if (para.length) { out.push(el('p', null, para.join(' '))); para = []; } items.push(line.replace(/^\s*- /, '')); }
        else if (line.trim()) { if (items.length) flush(); para.push(line.trim()); }
      });
      flush();
    });
    return out;
  }

  /* ---------- drawing the table ---------- */
  function drawCard(state, id, depth, live) {
    const c = state.cards[id], H = depth === 0 ? 'h3' : depth === 1 ? 'h4' : 'h5';
    const cls = 'card ' + c.kind.toLowerCase() + (state.fresh.indexOf(id) !== -1 ? ' fresh' : '') + (state.touched.indexOf(id) !== -1 ? ' touched' : '') + (c.cut ? ' cut' : '');
    const box = el('div', { class: cls, id: id },
      el(H, null, el('b', { title: T.kindName(state, c.kind) }, c.kind), c.title + (c.pronouns ? ' (' + c.pronouns + ')' : '')));
    if (c.cut) { add(box, el('p', { class: 'sub' }, 'Cut' + (c.cut.by ? ' by ' + c.cut.by : '') + (c.cut.why ? ': ' + c.cut.why : '.'))); return box; }
    add(box, prose(c.body));
    if (c.true.length) add(box, el('p', { class: 'true' }, c.true.join(' · ')));
    const sub = [c.note, c.by ? 'Played by ' + c.by + (c.session ? ', session ' + c.session : '') + '.' : ''].filter(Boolean).join(' ');
    if (sub) add(box, el('p', { class: 'sub' }, sub));
    if (live) {
      const inside = Object.keys(state.rules.kinds).filter(k => T.list(state.rules.kinds[k].inside).indexOf(c.kind) !== -1);
      add(box, el('p', { class: 'acts' },
        inside.map(k => btn('+ ' + state.rules.kinds[k].name + ' here', () => openForm('card', { kind: k, in: id }), 'mini')),
        btn('Event here', () => openForm('event', { on: id }), 'mini'),
        btn('change', () => openForm('edit', { card: id }), 'mini')));
    }
    c.children.forEach(k => add(box, drawCard(state, k, depth + 1, live)));
    c.events.forEach(k => add(box, drawEvent(state, k, live)));
    return box;
  }

  function drawEvent(state, id, live) {
    const e = state.events[id], one = e.voices.length === 1;
    const voices = e.voices.map(v => v.by + (one && (!v.as || v.as === 'last') ? '' : ', ' + (v.as || 'a voice')) + ': ' + v.text).join(' ');
    const changed = e.changed || e.changes.map(c => {
      const card = state.cards[c.card], bits = [];
      T.list(c.drop).forEach(f => bits.push('lost "' + f + '"'));
      if (c.swap) bits.push('"' + c.swap[0] + '" became "' + c.swap[1] + '"');
      T.list(c.add).forEach(f => bits.push('gained "' + f + '"'));
      if (c.bodyAdd) bits.push('gained the sentence "' + c.bodyAdd + '"');
      return (card ? card.title : c.card) + ': ' + bits.join(', ') + '.';
    }).join(' ');
    const sub = [e.note, e.by ? 'Told by ' + e.by + (e.session ? ', session ' + e.session : '') + '.' : ''].filter(Boolean).join(' ');
    return el('div', { class: 'card e' + (state.fresh.indexOf(id) !== -1 ? ' fresh' : '') + (e.open ? ' open' : ''), id: id },
      el('h5', null, el('b', { title: 'Event' }, 'E'), e.title),
      e.one ? el('p', null, el('strong', null, 'One side. '), e.one) : null,
      voices ? el('p', null, el('strong', null, one ? 'Voice of the city. ' : 'Voices of the city. '), voices) : null,
      changed ? el('p', null, el('strong', null, 'What it changed. '), changed) : null,
      e.other ? el('p', null, el('strong', null, 'The other side. '), e.other) : null,
      sub ? el('p', { class: 'sub' }, sub) : null,
      e.open ? el('p', { class: 'warn' }, 'Open. Everyone answers as a voice of the city, then ' + (e.by || 'whoever told it') + ' closes it.') : null,
      e.open && live ? el('p', { class: 'acts' }, btn('Add your voice', () => openForm('voice', { event: id })), btn('Close it', () => openForm('close', { event: id }), 'mini')) : null);
  }

  function draw() {
    const all = moves(), shown = at == null ? all : all.slice(0, at), live = at == null;
    const state = T.replay(RULES, shown);

    /* time bar */
    const last = shown.length ? shown[shown.length - 1] : null;
    const go = n => { at = n >= all.length ? null : Math.max(0, n); draw(); };
    add(clear($('time')), [
      el('div', { class: 'row' },
        btn('◀', () => go((at == null ? all.length : at) - 1), 'mini'),
        el('input', { type: 'range', min: 0, max: all.length, value: shown.length, 'aria-label': 'Move through the log', oninput: e => go(+e.target.value) }),
        btn('▶', () => go((at == null ? all.length : at) + 1), 'mini'),
        live ? null : btn('Back to now', () => go(all.length), 'mini')),
      el('p', { class: 'sub' }, 'Move ' + shown.length + ' of ' + all.length + (last ? '. ' + T.describe(last, state.rules) : '. Before anything was played.') + (live ? '' : ' You are looking at the past, so the table can\'t be played on from here.'))]);

    /* where the game is */
    const now = clear($('now'));
    if (state.session) {
      const s = state.session, r = state.round;
      add(now, el('p', null, el('strong', null, 'Session ' + s.n), s.date ? ', ' + s.date : '', s.players.length ? '. Players: ' + s.players.join(', ') : '', '. ',
        r ? [el('strong', null, r.name), r.compass ? '. Compass: ' + r.compass + (r.by ? ' (' + r.by + ')' : '') : '. No Compass', '. ',
             r.plays.length ? 'So far this round: ' + r.plays.map(p => p.by + (p.what === 'event' ? ' (Event)' : '')).join(', ') + '.' : 'Nobody has played this round yet.'] : 'No round yet.'));
      if (r && s.players.length) {
        const played = r.plays.filter(p => p.what === 'card').map(p => String(p.by).toLowerCase());
        const left = s.players.filter(n => played.indexOf(String(n).toLowerCase()) === -1);
        if (left.length && left.length < s.players.length) add(now, el('p', { class: 'sub' }, 'Still to play a card this round: ' + left.join(', ') + '.'));
        else if (!left.length && !r.plays.some(p => p.what === 'event')) add(now, el('p', { class: 'sub' }, 'Everyone has played a card. ' + (r.by ? r.by + ' closes the round with an Event.' : 'The round closes with an Event.')));
      }
    }
    Object.keys(state.events).filter(k => state.events[k].open).forEach(k => add(now, el('p', { class: 'warn' }, 'An Event is open: ', el('a', { href: '#' + k }, state.events[k].title), '. Add your voice on its card.')));
    const here = Object.keys(room.peers).map(id => room.names[id] || 'someone');
    if (room.name) add(now, el('p', { class: 'sub' }, here.length ? 'Also at the table: ' + here.join(', ') + '.' : 'Nobody else is in the room yet.'));
    if (live) {
      add(now, el('p', { class: 'acts' },
        btn('Play a card', () => openForm('card', {})), btn('Event', () => openForm('event', {})),
        btn('New round', () => openForm('round', {})), btn('New session', () => openForm('session', {})),
        btn('Change a rule', () => openForm('rule', {})),
        local.some(m => m.t !== 'undo' && !local.some(u => u.t === 'undo' && u.uid_of === m.uid)) ? btn('Take back the last move', takeBack, 'mini') : null));
    }

    /* the table */
    const table = clear($('table'));
    if (state.center) add(table, el('div', { class: 'card middle' }, el('h3', null, state.center.title), el('p', { class: 'true' }, state.center.words.join(' · '))));
    state.top.forEach(id => add(table, drawCard(state, id, 0, live)));
    if (!state.top.length) add(table, el('p', { class: 'sub' }, 'Nothing on the table yet.'));

    /* the log */
    const log = clear($('log-list'));
    all.forEach((m, i) => {
      if (m.t === 'undo') return;
      const undone = all.some(u => u.t === 'undo' && u.uid_of === m.uid);
      const head = m.t === 'session' || m.t === 'round';
      add(log, el('li', { class: (head ? 'head' : '') + (i + 1 === shown.length ? ' here' : '') + (undone ? ' undone' : '') + (i >= LOG.length ? ' unsaved' : '') },
        el('a', { href: '#table-top', onclick: () => { go(i + 1); } }, T.describe(m, state.rules)), i >= LOG.length ? ' (not saved yet)' : '', undone ? ' (taken back)' : ''));
    });

    /* problems with moves already in the log */
    const probs = clear($('problems'));
    state.problems.forEach(p => add(probs, el('p', { class: 'warn' }, T.describe(p.move, state.rules) + ': ' + p.errors.concat(p.warnings).join(' ') + (p.errors.length ? ' This move was skipped.' : ' It was played anyway.'))));

    drawSave(); drawRoom(); drawRules(state);
    const f = live ? state.fresh[0] : null;
    if (pendingScroll && f && $(f)) { $(f).scrollIntoView({ block: 'center' }); }
    pendingScroll = false;
  }
  let pendingScroll = false;

  function drawRules(state) {
    const r = state.rules, box = clear($('rules'));
    add(box, el('ul', null,
      Object.keys(r.kinds).map(k => {
        const inside = T.list(r.kinds[k].inside);
        return el('li', null, el('strong', null, k + ', ' + r.kinds[k].name), inside.length ? ': goes inside ' + inside.map(x => T.kindName(state, x)).join(' or ') + '.' : ': sits on the table by itself.');
      }),
      r.trueName ? el('li', null, 'A true name is ' + r.trueName.min + ' to ' + r.trueName.max + ' images when a card is first played.') : null,
      el('li', null, 'An Event gets voices of the city: ' + T.list(r.voices).join(', ') + '.' + (r.eventMustChange ? ' It changes at least one card.' : '')),
      T.list(r.leaveAlone).length ? el('li', null, 'Left alone: ' + T.list(r.leaveAlone).map(id => state.cards[id] ? state.cards[id].title : id).join(', ') + '.') : null));
    add(box, el('p', { class: 'sub' }, 'The page warns when a move goes against these and lets you play it anyway. The longer version, in words, is on the play page.'));
    if (state.ruleChanges.length) add(box, el('p', null, el('strong', null, 'Changed in play:')), el('ul', null, state.ruleChanges.map(c => el('li', null, (c.session ? 'Session ' + c.session + ', ' : '') + (c.by ? c.by + ': ' : '') + c.note))));
  }

  /* ---------- saving and handing off ---------- */
  function liveLocal() {
    const undone = {}; local.forEach(m => { if (m.t === 'undo') undone[m.uid_of] = true; });
    return T.order(local).filter(m => m.t !== 'undo' && !undone[m.uid]);
  }
  function forRepo() { return liveLocal().map(m => '  ' + JSON.stringify(m) + ',').join('\n'); }

  function forClaude() {
    const state = stateNow(), r = state.rules, L = [];
    L.push('This is the table for Vane, a city being built by playing. Everything on it is PROPOSED. If you have the Vane bible, read it first: nothing LOCKED there changes and no GAP gets filled.');
    L.push('', 'THE RULES AS THEY STAND');
    Object.keys(r.kinds).forEach(k => { const i = T.list(r.kinds[k].inside); L.push('- ' + k + ' is ' + r.kinds[k].name + (i.length ? ', which goes inside ' + i.map(x => T.kindName(state, x)).join(' or ') : ', which sits on the table by itself') + '.'); });
    if (r.trueName) L.push('- A true name is ' + r.trueName.min + ' to ' + r.trueName.max + ' images.');
    L.push('- An Event gets voices of the city (' + T.list(r.voices).join(', ') + ')' + (r.eventMustChange ? ' and changes at least one card.' : '.'));
    if (T.list(r.leaveAlone).length) L.push('- Left alone: ' + T.list(r.leaveAlone).join(', ') + '.');
    state.ruleChanges.forEach(c => L.push('- Changed in play: ' + c.note));
    L.push('', 'WHERE THE GAME IS');
    const s = state.session, rd = state.round;
    L.push(s ? 'Session ' + s.n + '. Players: ' + s.players.join(', ') + '. ' + (rd ? rd.name + (rd.compass ? ', Compass: ' + rd.compass : ', no Compass') + '. Played so far this round: ' + (rd.plays.map(p => p.by).join(', ') || 'nobody') + '.' : '') : 'No session yet.');
    Object.keys(state.events).filter(k => state.events[k].open).forEach(k => {
      const e = state.events[k];
      L.push('An Event is open and waiting for voices: "' + e.title + '" [' + k + '], on ' + e.on + '. ' + e.one + (e.voices.length ? ' Voices so far: ' + e.voices.map(v => v.by + ', ' + v.as + ': ' + v.text).join(' | ') : ''));
    });
    L.push('', 'THE TABLE (the word in [brackets] is the card\'s id)');
    const walk = (id, d) => {
      const c = state.cards[id]; if (c.cut) return;
      const pad = '  '.repeat(d);
      L.push(pad + c.kind + ' ' + c.title + (c.pronouns ? ' (' + c.pronouns + ')' : '') + ' [' + id + ']');
      L.push(pad + '  ' + c.body.replace(/\s+/g, ' '));
      L.push(pad + '  True name: ' + c.true.join(' · '));
      c.events.forEach(e => L.push(pad + '  Event, ' + state.events[e].title + ': ' + state.events[e].one));
      c.children.forEach(k => walk(k, d + 1));
    };
    state.top.forEach(id => walk(id, 0));
    L.push('', 'YOUR MOVE', 'Answer with one move as JSON and nothing else, so it can be pasted into the table. A card looks like this:');
    L.push('{"t":"card","kind":"L","in":"id-of-the-card-it-sits-inside","by":"Claude","title":"...","body":"...","true":["...","...","..."],"note":"what it leans on in the bible"}');
    L.push('A voice on an open Event looks like this (speak as someone in Vane):');
    L.push('{"t":"voice","event":"event-id","by":"Claude","as":"an opinion","text":"..."}');
    L.push('An Event looks like this:');
    L.push('{"t":"event","on":"card-id","by":"Claude","title":"...","one":"...","voices":[{"by":"Claude","as":"a question","text":"..."}],"changes":[{"card":"card-id","add":["..."],"drop":["..."]}],"other":"..."}');
    return L.join('\n');
  }

  function copyBox(label, text) {
    const ta = el('textarea', { readonly: true, rows: 6 }); ta.value = text;
    const said = el('span', { class: 'sub' });
    return el('div', null, el('p', { class: 'acts' }, btn(label, () => {
      ta.select();
      const done = () => { said.textContent = ' Copied.'; };
      if (navigator.clipboard && navigator.clipboard.writeText) navigator.clipboard.writeText(text).then(done, () => { said.textContent = ' Select the text and copy it by hand.'; });
      else { try { document.execCommand('copy'); done(); } catch (e) { said.textContent = ' Select the text and copy it by hand.'; } }
    }), said), ta);
  }

  function drawSave() {
    const box = clear($('save')), mine = liveLocal();
    $('save-count').textContent = mine.length ? mine.length + ' not saved yet' : 'nothing waiting';
    if (!remembered) add(box, el('p', { class: 'warn' }, 'This browser would not let the page keep anything, so these moves are gone when the tab closes. Copy them out before then.'));
    if (mine.length) {
      add(box, el('p', null, mine.length + (mine.length === 1 ? ' move is' : ' moves are') + ' only in this browser' + (room.name ? ' and in the room' : '') + '. The site remembers them once they are in vane/table-log.js: paste the text below just above the last line of that file, or hand it to Claude and say "add these to the log".'));
      add(box, copyBox('Copy the new moves', forRepo()));
      add(box, el('p', { class: 'acts' }, btn('Throw the new moves away', e => { if (confirmTwice(e.currentTarget)) { local = []; persist(); draw(); } }, 'mini')));
    } else add(box, el('p', { class: 'sub' }, 'Every move on the table is in the log file.'));
    add(box, el('p', null, el('strong', null, 'A turn for Claude.'), ' Claude is not in the room. Copy the table into a chat with it, and paste the move it answers with.'));
    add(box, copyBox('Copy the table for Claude', forClaude()));
    add(box, el('p', { class: 'acts' }, btn('Paste a move', () => openForm('paste', {}))));
  }
  function confirmTwice(b) { if (b.dataset.sure) return true; b.dataset.sure = '1'; b.textContent = 'Sure? Press again'; return false; }

  /* ---------- making moves ---------- */
  function commit(list) {
    list.forEach(m => { if (!m.uid) m.uid = uid(); if (!m.n) m.n = nextN(); local.push(m); });
    persist(); send(list); at = null; closeForm(); pendingScroll = true; draw();
  }
  function takeBack() {
    const mine = liveLocal(); if (!mine.length) return;
    commit([{ t: 'undo', uid_of: mine[mine.length - 1].uid }]);
  }

  function field(label, input, hint) { return el('label', null, el('span', null, label), input, hint ? el('small', null, hint) : null); }
  function text(v, ph) { const i = el('input', { type: 'text', placeholder: ph || '' }); i.value = v || ''; return i; }
  function area(v, rows) { const t = el('textarea', { rows: rows || 3 }); t.value = v || ''; return t; }
  function select(options, v) {
    const s = el('select', null, options.map(o => el('option', { value: o[0] }, o[1])));
    if (v != null) s.value = v; return s;
  }
  function cardOptions(state, filter, none) {
    const out = none ? [['', none]] : [];
    const walk = (id, d) => { const c = state.cards[id]; if (c.cut) return; if (!filter || filter(c)) out.push([id, '\u00a0\u00a0'.repeat(d) + c.kind + ' ' + c.title]); c.children.forEach(k => walk(k, d + 1)); };
    state.top.forEach(id => walk(id, 0));
    return out;
  }
  function closeForm() { clear($('form')); }

  function openForm(kind, preset) {
    const state = stateNow(), box = clear($('form'));
    const who = text(store.get(SEAT) || '', 'your name, or your seat');
    const says = el('div', { class: 'says' });
    let build, title, body = [], sure = false;

    if (kind === 'session') {
      title = 'New session';
      const date = text(new Date().toISOString().slice(0, 10)), players = text((state.session ? state.session.players : []).join(', '), 'Julian, Claude, …'), note = text('');
      body = [field('Date', date), field('Who is playing', players, 'Names with commas between them.'), field('Note', note)];
      build = () => [{ t: 'session', n: state.sessions.length + 1, date: date.value.trim(), players: players.value.split(',').map(s => s.trim()).filter(Boolean), note: note.value.trim() }];
    }
    else if (kind === 'round') {
      title = 'New round';
      const n = state.session ? state.session.rounds.filter(r => /^Round /.test(r.name)).length + 1 : 1;
      const name = text('Round ' + n), compass = text('', 'the theme everyone plays to');
      body = [field('Who declares it', who), field('Name', name), field('Compass', compass, 'Leave empty for a round without one.')];
      build = () => [{ t: 'round', name: name.value.trim() || 'Round', compass: compass.value.trim(), by: who.value.trim() }];
    }
    else if (kind === 'card') {
      title = 'Play a card';
      const kinds = Object.keys(state.rules.kinds);
      const k = select(kinds.map(x => [x, x + ', ' + state.rules.kinds[x].name]), preset.kind || kinds[0]);
      const parentWrap = el('div'), bodyWrap = el('div'), proWrap = el('div');
      const ttl = text(''), pro = text('', 'she, he, they…'), bd = area('', 4), note = text('', 'what it leans on in the bible, if anything');
      const facets = el('div'); const addFacet = () => add(facets, text('', 'one image'));
      let parent;
      const sync = () => {
        const def = state.rules.kinds[k.value], inside = T.list(def.inside);
        parent = select(cardOptions(state, inside.length ? c => inside.indexOf(c.kind) !== -1 : null, inside.length ? null : 'nothing, it sits on the table'), preset.in && k.value === preset.kind ? preset.in : undefined);
        clear(parentWrap).appendChild(field('Inside', parent));
        clear(bodyWrap).appendChild(field(def.bodyLabel || 'What it is', bd));
        clear(proWrap); if (def.pronouns) proWrap.appendChild(field('Pronouns', pro));
      };
      k.addEventListener('change', sync); sync();
      const want = (state.rules.trueName && state.rules.trueName.max) || 3; for (let i = 0; i < want; i++) addFacet();
      body = [field('Who is playing it', who), field('Kind of card', k), parentWrap, field('Title', ttl, 'What people call it.'), proWrap, bodyWrap,
        el('label', null, el('span', null, 'True name'), facets, el('small', null, 'Images that make it hard to forget. Something you could see, hear, smell or hold.')),
        el('p', { class: 'acts' }, btn('Another image', addFacet, 'mini')), field('Note', note)];
      build = () => {
        let id = T.slug(ttl.value), base = id, i = 2; while (state.cards[id]) id = base + '-' + i++;
        const m = { t: 'card', kind: k.value, id: id, by: who.value.trim(), title: ttl.value.trim(), body: bd.value.trim(),
          true: Array.from(facets.querySelectorAll('input')).map(x => x.value.trim()).filter(Boolean), note: note.value.trim() };
        if (parent.value) m.in = parent.value;
        if (state.rules.kinds[k.value].pronouns && pro.value.trim()) m.pronouns = pro.value.trim();
        return [m];
      };
    }
    else if (kind === 'event') {
      title = 'Event';
      const on = select(cardOptions(state), preset.on), ttl = text(''), one = area('', 3), other = area('', 3), note = text('');
      const voices = el('div'), changes = el('div');
      const addVoice = () => add(voices, el('div', { class: 'rowset' }, text('', 'who'), select(T.list(state.rules.voices).concat(['last']).map(v => [v, v])), area('', 2)));
      const addChange = () => {
        const card = select(cardOptions(state, null, 'which card?')), drop = el('select'), put = text('', 'the new image, if there is one'), sent = text('', 'or a sentence to add to its description');
        const fill = () => { clear(drop); add(drop, el('option', { value: '' }, 'take nothing away')); if (state.cards[card.value]) state.cards[card.value].true.forEach(f => add(drop, el('option', { value: f }, 'take away: ' + f))); };
        card.addEventListener('change', fill); fill();
        add(changes, el('div', { class: 'rowset' }, card, drop, put, sent));
      };
      for (let i = 0; i < 3; i++) addVoice(); addChange();
      const open = el('input', { type: 'checkbox' }); open.checked = !!room.name;
      const rest = el('div');
      const showRest = () => { rest.style.display = open.checked ? 'none' : ''; };
      open.addEventListener('change', showRest);
      body = [field('Who is telling it', who), field('Which card it happened to', on), field('Title', ttl), field('One side', one, 'What happened.'),
        el('label', { class: 'check' }, open, el('span', null, 'Leave it open, so everyone adds their own voice from their own screen')), rest];
      add(rest, [
        el('label', null, el('span', null, 'Voices of the city'), voices, el('small', null, 'Everyone else answers: who they are, what kind of answer, and what they said.')),
        el('p', { class: 'acts' }, btn('Another voice', addVoice, 'mini')),
        el('label', null, el('span', null, 'What it changed'), changes, el('small', null, 'Pick a card. Take an image away, put one in, or both to swap.')),
        el('p', { class: 'acts' }, btn('Another change', addChange, 'mini')),
        field('The other side', other, 'The complication.'), field('Note', note)]);
      showRest();
      build = () => {
        if (open.checked) {
          const o = { t: 'event', open: true, on: on.value, by: who.value.trim(), title: ttl.value.trim() || 'Event', one: one.value.trim() };
          let oid = T.slug(o.title), obase = oid, j = 2; while (state.events[oid] || state.cards[oid]) oid = obase + '-' + j++; o.id = oid;
          return [o];
        }
        const m = { t: 'event', on: on.value, by: who.value.trim(), title: ttl.value.trim() || 'Event', one: one.value.trim(), other: other.value.trim(), note: note.value.trim(), voices: [], changes: [] };
        let id = T.slug(m.title), base = id, i = 2; while (state.events[id] || state.cards[id]) id = base + '-' + i++; m.id = id;
        voices.querySelectorAll('.rowset').forEach(r => { const [w, as, t] = r.children; if (t.value.trim()) m.voices.push({ by: w.value.trim(), as: as.value, text: t.value.trim() }); });
        changes.querySelectorAll('.rowset').forEach(r => {
          const [card, drop, put, sent] = r.children; if (!card.value) return;
          const c = { card: card.value };
          if (drop.value && put.value.trim()) c.swap = [drop.value, put.value.trim()];
          else if (drop.value) c.drop = [drop.value];
          else if (put.value.trim()) c.add = [put.value.trim()];
          if (sent.value.trim()) c.bodyAdd = sent.value.trim();
          if (Object.keys(c).length > 1) m.changes.push(c);
        });
        return [m];
      };
    }
    else if (kind === 'voice') {
      const ev = state.events[preset.event];
      title = 'Your voice on "' + ev.title + '"';
      const as = select(T.list(state.rules.voices).map(v => [v, v])), said = area('', 3);
      body = [el('p', { class: 'sub' }, ev.one), field('Who you are', who), field('What kind of answer', as), field('What the city says', said, 'Speak as someone in Vane, not as yourself.')];
      build = () => [{ t: 'voice', event: ev.id, by: who.value.trim(), as: as.value, text: said.value.trim() }];
    }
    else if (kind === 'close') {
      const ev = state.events[preset.event];
      title = 'Close "' + ev.title + '"';
      const changes = el('div'), other = area('', 3), note = text('');
      const addChange = () => {
        const card = select(cardOptions(state, null, 'which card?')), drop = el('select'), put = text('', 'the new image, if there is one'), sent = text('', 'or a sentence to add to its description');
        const fill = () => { clear(drop); add(drop, el('option', { value: '' }, 'take nothing away')); if (state.cards[card.value]) state.cards[card.value].true.forEach(f => add(drop, el('option', { value: f }, 'take away: ' + f))); };
        card.addEventListener('change', fill); card.value = ev.on; fill();
        add(changes, el('div', { class: 'rowset' }, card, drop, put, sent));
      };
      addChange();
      body = [el('p', { class: 'sub' }, ev.voices.length + (ev.voices.length === 1 ? ' voice so far.' : ' voices so far.')), field('Who is closing it', who),
        el('label', null, el('span', null, 'What it changed'), changes, el('small', null, 'Pick a card. Take an image away, put one in, or both to swap.')),
        el('p', { class: 'acts' }, btn('Another change', addChange, 'mini')),
        field('The other side', other, 'The complication that came up while people were talking.'), field('Note', note)];
      build = () => {
        const m = { t: 'close', event: ev.id, by: who.value.trim(), other: other.value.trim(), note: note.value.trim(), changes: [] };
        changes.querySelectorAll('.rowset').forEach(r => {
          const [card, drop, put, sent] = r.children; if (!card.value) return;
          const c = { card: card.value };
          if (drop.value && put.value.trim()) c.swap = [drop.value, put.value.trim()];
          else if (drop.value) c.drop = [drop.value];
          else if (put.value.trim()) c.add = [put.value.trim()];
          if (sent.value.trim()) c.bodyAdd = sent.value.trim();
          if (Object.keys(c).length > 1) m.changes.push(c);
        });
        return [m];
      };
    }
    else if (kind === 'rule') {
      title = 'Change a rule';
      const r = state.rules, note = area('', 3);
      const letter = text('', 'one letter'), kname = text('', 'what it is called'), kbody = text('', 'what its description is called');
      const kin = select([['', 'nothing, it sits on the table']].concat(Object.keys(r.kinds).map(x => [x, r.kinds[x].name])));
      const min = text(r.trueName ? r.trueName.min : 2), max = text(r.trueName ? r.trueName.max : 3);
      const must = el('input', { type: 'checkbox' }); must.checked = !!r.eventMustChange;
      body = [field('Who is changing it', who), field('What changes, in words', note, 'This is what the log and the rules list will show.'),
        el('p', { class: 'sub' }, 'The rest is only for changes the page has to enforce. Leave it as it is otherwise.'),
        el('label', null, el('span', null, 'A new kind of card'), el('div', { class: 'rowset' }, letter, kname, kin, kbody)),
        el('label', null, el('span', null, 'Images in a true name'), el('div', { class: 'rowset two' }, min, max), el('small', null, 'Fewest and most, when a card is first played.')),
        el('label', { class: 'check' }, must, el('span', null, 'An Event has to change at least one card'))];
      build = () => {
        const set = {};
        const L = letter.value.trim().toUpperCase().slice(0, 2);
        if (L && kname.value.trim()) set['kinds.' + L] = { name: kname.value.trim(), inside: kin.value || null, bodyLabel: kbody.value.trim() || 'What it is' };
        if (r.trueName && (+min.value !== r.trueName.min || +max.value !== r.trueName.max) && +min.value > 0 && +max.value >= +min.value) set.trueName = { min: +min.value, max: +max.value };
        if (must.checked !== !!r.eventMustChange) set.eventMustChange = must.checked;
        return [{ t: 'rule', by: who.value.trim(), note: note.value.trim(), set: set }];
      };
    }
    else if (kind === 'edit') {
      title = 'Change a card';
      const c = state.cards[preset.card];
      const ttl = text(c.title), pro = text(c.pronouns), bd = area(c.body, 5), tn = area(c.true.join('\n'), 4), note = text(c.note), why = text('', 'only if you are cutting it');
      body = [el('p', { class: 'sub' }, 'For a rename or a correction. If something happened to the card in the city, that is an Event.'),
        field('Who is changing it', who), field('Title', ttl), state.rules.kinds[c.kind] && state.rules.kinds[c.kind].pronouns ? field('Pronouns', pro) : null,
        field('Description', bd), field('True name', tn, 'One image on each line.'), field('Note', note),
        field('Or take it off the table. Why?', why)];
      build = () => {
        if (why.value.trim()) return [{ t: 'cut', card: c.id, by: who.value.trim(), why: why.value.trim() }];
        return [{ t: 'edit', card: c.id, by: who.value.trim(), title: ttl.value.trim(), pronouns: pro.value.trim(), body: bd.value.trim(), true: tn.value.split('\n').map(s => s.trim()).filter(Boolean), note: note.value.trim() }];
      };
    }
    else if (kind === 'paste') {
      title = 'Paste a move';
      const ta = area('', 6);
      body = [field('The move, or several', ta, 'What Claude answered with, or moves copied from someone else\'s table.')];
      build = () => {
        let raw = ta.value.trim().replace(/^```[a-z]*\s*/i, '').replace(/```\s*$/, '').trim(), got;
        try { got = JSON.parse(raw); } catch (e) { try { got = JSON.parse('[' + raw.replace(/,\s*$/, '') + ']'); } catch (e2) { throw new Error('That did not read as a move. It needs to be the JSON exactly as it was given.'); } }
        got = (Array.isArray(got) ? got : [got]).filter(m => m && typeof m === 'object' && typeof m.t === 'string');
        if (!got.length) throw new Error('There was no move in that.');
        const have = {}; moves().forEach(m => { have[m.uid] = true; });
        return got.filter(m => !m.uid || !have[m.uid]).map(m => { const c = T.clone(m); delete c.n; return c; });
      };
    }

    const play = () => {
      let list;
      clear(says);
      try { list = build(); } catch (e) { add(says, el('p', { class: 'warn' }, e.message)); return; }
      if (kind !== 'paste' && kind !== 'session' && who.value.trim() && who.value.trim() !== store.get(SEAT)) { store.set(SEAT, who.value.trim()); sayHere(); }
      if (kind === 'rule' && !list[0].note) { add(says, el('p', { class: 'warn' }, 'Say what changes, in words.')); return; }
      /* check each move against the table as it will be when the ones before it have been played */
      let errors = [], warnings = [], all = moves();
      list.forEach(m => { const res = T.check(T.replay(RULES, all), m); errors = errors.concat(res.errors); warnings = warnings.concat(res.warnings); all = all.concat([m]); });
      if (errors.length) { errors.forEach(x => add(says, el('p', { class: 'warn' }, x))); return; }
      if (warnings.length && !sure) {
        sure = true;
        warnings.forEach(x => add(says, el('p', { class: 'warn' }, 'The rules as they stand: ' + x)));
        add(says, el('p', { class: 'sub' }, 'Press again to play it anyway, or change the rule first.'));
        return;
      }
      commit(list);
    };
    add(box, el('div', { class: 'card formcard' }, el('h3', null, title), body, says,
      el('p', { class: 'acts' }, btn('Put it on the table', play), btn('Never mind', closeForm, 'mini'))));
    box.scrollIntoView({ block: 'start' });
  }

  /* ---------- the room: the same table on several devices ---------- */
  function merge(list) {
    if (!Array.isArray(list)) return;
    const have = {}; moves().forEach(m => { have[m.uid] = true; });
    let got = 0;
    list.forEach(m => { if (m && typeof m === 'object' && typeof m.t === 'string' && typeof m.uid === 'string' && !have[m.uid] && local.length < 5000) { have[m.uid] = true; local.push(m); got++; } });
    if (got) { persist(); draw(); }
  }
  function send(list) {
    const msg = { k: 'moves', moves: list };
    if (room.bc) try { room.bc.postMessage(msg); } catch (e) {}
    if (room.send) try { room.send(msg); } catch (e) {}
  }
  function sayHere(to) { if (room.send) try { room.send({ k: 'here', name: String(store.get(SEAT) || '').slice(0, 40) }, to); } catch (e) {} }
  function receive(msg, from) {
    if (!msg || typeof msg !== 'object') return;
    if (msg.k === 'here') { if (from && room.peers[from]) { room.names[from] = String(msg.name || '').slice(0, 40); draw(); } return; }
    if (msg.k === 'hello') send(local);
    else if (msg.k === 'moves') merge(msg.moves);
  }
  function leave() {
    if (room.bc) try { room.bc.close(); } catch (e) {}
    if (room.tr) try { room.tr.leave(); } catch (e) {}
    room = { name: '', bc: null, tr: null, send: null, peers: {}, names: {}, status: '' };
    try { history.replaceState(null, '', location.pathname + location.search); } catch (e) {}
    drawRoom();
  }
  function join(name) {
    name = String(name || '').trim().toLowerCase().replace(/[^a-z0-9-]+/g, '-').replace(/^-+|-+$/g, '');
    if (!name) return;
    if (room.name) leave();
    room.name = name; room.status = 'Opening the room…';
    try { history.replaceState(null, '', '#room=' + name); } catch (e) {}
    if (typeof BroadcastChannel !== 'undefined') {
      room.bc = new BroadcastChannel('vane-table:' + name);
      room.bc.onmessage = e => receive(e.data);
      room.bc.postMessage({ k: 'hello' });
    }
    drawRoom();
    import(TRYSTERO).then(mod => {
      if (room.name !== name) return;
      const r = mod.joinRoom(Object.assign({ password: name }, ROOM_CONFIG), name);
      const act = r.makeAction('moves');
      room.tr = r; room.send = act[0];
      act[1]((data, from) => receive(data, from));
      r.onPeerJoin(id => { room.peers[id] = true; try { act[0]({ k: 'moves', moves: local }, id); } catch (e) {} sayHere(id); draw(); });
      r.onPeerLeave(id => { delete room.peers[id]; delete room.names[id]; draw(); });
      /* say honestly whether any relay answered, since without one nobody can find the room */
      const look = () => {
        if (room.tr !== r) return;
        let open = 0, total = 0;
        try { const socks = mod.getRelaySockets(); Object.keys(socks).forEach(u => { total++; if (socks[u] && socks[u].readyState === 1) open++; }); } catch (e) { open = -1; }
        const was = room.status;
        room.status = open === 0 ? 'Trying to reach the room. None of the ' + total + ' relay servers has answered yet.' : 'The room is open.';
        if (was !== room.status) drawRoom();
        setTimeout(look, 3000);
      };
      room.status = 'Opening the room…'; drawRoom(); setTimeout(look, 1500);
    }).catch(() => {
      if (room.name !== name) return;
      room.status = 'The room could not be reached from here, so other devices will not see this table. Other tabs in this browser still will.'; drawRoom();
    });
  }
  function drawRoom() {
    const box = clear($('room')), n = Object.keys(room.peers).length;
    $('room-count').textContent = room.name ? '"' + room.name + '", ' + (n ? n + ' other' + (n === 1 ? '' : 's') + ' here' : 'nobody else here yet') : 'not open';
    if (room.name) {
      const link = location.origin + location.pathname + '#room=' + room.name;
      add(box, el('p', null, room.status + ' ' + (n ? n + (n === 1 ? ' other device is' : ' other devices are') + ' at this table.' : 'Nobody else is here yet.')),
        el('p', null, 'Anyone who opens this address is at the same table, and every move shows up for everyone:'),
        copyBox('Copy the address', link), el('p', { class: 'acts' }, btn('Leave the room', leave, 'mini')));
    } else {
      const name = text('', 'a name for the room, like vane-january');
      add(box, el('p', null, 'A room puts the same table on everyone\'s screen. Pick a name, open it, and send the others the address. Moves go straight from device to device; public relay servers only help the devices find each other. Nothing is kept anywhere else, so save the moves into the log when the session ends.'),
        el('div', { class: 'rowset two' }, name, btn('Open the room', () => join(name.value))));
    }
  }

  /* ---------- go ---------- */
  draw();
  const m = /room=([a-z0-9-]+)/.exec(location.hash || '');
  if (m) join(m[1]);
  window.VaneTablePage = { moves: moves, state: stateNow, join: join, local: () => local };
})();
