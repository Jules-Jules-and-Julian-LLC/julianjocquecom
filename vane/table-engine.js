/*
  The part of the table that knows the game: it takes the rules and a list of moves and works
  out what is on the table. It draws nothing. vane/table.js does the drawing and the forms.

  Nothing in here is specific to Neighborhoods, Landmarks or Residents. What kinds of card exist,
  what goes inside what, and how big a true name is all come from the rules, and a "rule" move
  can change them partway through the log. Add a new kind of move by adding a function to APPLY
  (what it does) and, if it can be wrong, to CHECK (what to say about it).
*/
(function (root) {
  'use strict';

  function clone(x) { return JSON.parse(JSON.stringify(x)); }

  function slug(s) {
    return String(s || '').toLowerCase().replace(/['’"“”]/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '') || 'card';
  }

  function list(x) { return x == null ? [] : (Array.isArray(x) ? x : [x]); }

  /* "a Landmark", "an Event" */
  function a(word) { return (/^[aeiou]/i.test(word) ? 'an ' : 'a ') + word; }

  function kindName(state, k) { var d = state.rules.kinds[k]; return d ? d.name : k; }

  /* Is this card, or anything it sits inside, on the leave-alone list? */
  function leftAlone(state, id) {
    var alone = list(state.rules.leaveAlone), seen = 0;
    while (id && state.cards[id] && seen++ < 50) {
      if (alone.indexOf(id) !== -1) return state.cards[id];
      id = state.cards[id].in;
    }
    return null;
  }

  /* CHECK says what is wrong with a move before it is made.
     errors: the move cannot be played at all (it points at a card that is not there).
     warnings: the rules as they stand say otherwise. A table can play it anyway, or change the rule. */
  var CHECK = {
    card: function (state, m, out) {
      var def = state.rules.kinds[m.kind];
      if (!def) { out.errors.push('There is no kind of card called "' + m.kind + '" in the rules as they stand.'); return; }
      if (!m.title || !String(m.title).trim()) out.errors.push('A card needs a title.');
      if (m.id && state.cards[m.id]) out.errors.push('There is already a card called "' + state.cards[m.id].title + '".');
      var inside = list(def.inside), parent = m.in ? state.cards[m.in] : null;
      if (m.in && !parent) out.errors.push('The card this is meant to sit inside ("' + m.in + '") is not on the table.');
      if (inside.length && !m.in) {
        out.warnings.push(cap(a(def.name)) + ' goes inside ' + inside.map(function (k) { return a(kindName(state, k)); }).join(' or ') + '.');
      } else if (parent && inside.length && inside.indexOf(parent.kind) === -1) {
        out.warnings.push(cap(a(def.name)) + ' goes inside ' + inside.map(function (k) { return a(kindName(state, k)); }).join(' or ') + ', and ' + parent.title + ' is ' + a(kindName(state, parent.kind)) + '.');
      } else if (parent && !inside.length) {
        out.warnings.push(cap(a(def.name)) + ' does not sit inside another card.');
      }
      var tn = state.rules.trueName || {}, n = list(m.true).length;
      if ((tn.min && n < tn.min) || (tn.max && n > tn.max)) {
        out.warnings.push('A true name is ' + tn.min + ' to ' + tn.max + ' images when a card is first played. This one has ' + n + '.');
      }
      var alone = m.in && leftAlone(state, m.in);
      if (alone) out.warnings.push(alone.title + ' is being left alone.');
    },
    event: function (state, m, out) {
      if (!state.cards[m.on]) { out.errors.push('The card this Event is about ("' + m.on + '") is not on the table.'); return; }
      if (m.id && state.events[m.id]) out.errors.push('There is already an Event with the id "' + m.id + '".');
      /* an open Event is waiting for voices; what it changes comes when it is closed */
      if (!m.open) checkChanges(state, m.changes, out);
    },
    voice: function (state, m, out) {
      if (!state.events[m.event]) out.errors.push('The Event this voice answers ("' + m.event + '") is not on the table.');
      else if (!String(m.text || '').trim()) out.errors.push('A voice needs something to say.');
    },
    close: function (state, m, out) {
      var ev = state.events[m.event];
      if (!ev) { out.errors.push('The Event to close ("' + m.event + '") is not on the table.'); return; }
      if (!ev.open) out.errors.push('"' + ev.title + '" is already closed.');
      checkChanges(state, m.changes, out);
    },
    edit: function (state, m, out) {
      if (!state.cards[m.card]) out.errors.push('The card to change ("' + m.card + '") is not on the table.');
    },
    cut: function (state, m, out) {
      if (!state.cards[m.card]) out.errors.push('The card to cut ("' + m.card + '") is not on the table.');
    }
  };

  function cap(s) { return s.charAt(0).toUpperCase() + s.slice(1); }

  function checkChanges(state, changes, out) {
    changes = list(changes);
    if (state.rules.eventMustChange && !changes.length) out.warnings.push('An Event changes at least one card.');
    changes.forEach(function (c) {
      var card = state.cards[c.card];
      if (!card) { out.errors.push('A change points at a card that is not on the table ("' + c.card + '").'); return; }
      list(c.drop).concat(c.swap ? [c.swap[0]] : []).forEach(function (f) {
        if (card.true.indexOf(f) === -1) out.errors.push(card.title + ' does not have "' + f + '" in its true name.');
      });
      var alone = leftAlone(state, c.card);
      if (alone) out.warnings.push(alone.title + ' is being left alone.');
    });
  }

  function applyChanges(state, changes) {
    list(changes).forEach(function (c) {
      var card = state.cards[c.card];
      list(c.drop).forEach(function (f) { card.true.splice(card.true.indexOf(f), 1); });
      if (c.swap) card.true[card.true.indexOf(c.swap[0])] = c.swap[1];
      list(c.add).forEach(function (f) { card.true.push(f); });
      if (c.bodyAdd) card.body = card.body ? card.body + ' ' + c.bodyAdd : c.bodyAdd;
      if (state.touched.indexOf(c.card) === -1) state.touched.push(c.card);
    });
  }

  function check(state, m) {
    var out = { errors: [], warnings: [] };
    if (CHECK[m.t]) CHECK[m.t](state, m, out);
    return out;
  }

  /* Set "kinds.S.name" style paths on the rules. A null value removes the thing. */
  function setPath(obj, path, value) {
    var parts = String(path).split('.'), o = obj;
    for (var i = 0; i < parts.length - 1; i++) {
      if (o[parts[i]] == null || typeof o[parts[i]] !== 'object') o[parts[i]] = {};
      o = o[parts[i]];
    }
    if (value === null) delete o[parts[parts.length - 1]]; else o[parts[parts.length - 1]] = clone(value);
  }

  /* APPLY does a move. By the time it runs the move has passed CHECK with no errors. */
  var APPLY = {
    session: function (state, m) {
      state.session = { n: m.n || state.sessions.length + 1, date: m.date || '', players: list(m.players), note: m.note || '', rounds: [] };
      state.sessions.push(state.session);
      state.round = null;
    },
    center: function (state, m) {
      state.center = { title: m.title || '', words: list(m.words) };
    },
    round: function (state, m) {
      state.round = { name: m.name || 'Round', compass: m.compass || '', by: m.by || '', plays: [] };
      if (!state.session) APPLY.session(state, { note: '' });
      state.session.rounds.push(state.round);
    },
    card: function (state, m) {
      var id = m.id || slug(m.title);
      var card = {
        id: id, kind: m.kind, title: m.title, pronouns: m.pronouns || '', in: m.in || null, by: m.by || '',
        body: m.body || '', true: list(m.true).slice(), note: m.note || '',
        children: [], events: [], cut: null,
        session: state.session ? state.session.n : null, round: state.round ? state.round.name : null
      };
      state.cards[id] = card;
      if (card.in && state.cards[card.in]) state.cards[card.in].children.push(id); else state.top.push(id);
      if (state.round) state.round.plays.push({ by: card.by, what: 'card', id: id });
      state.fresh = [id];
    },
    event: function (state, m) {
      var id = m.id || slug(m.title);
      var ev = { id: id, on: m.on, title: m.title || 'Event', by: m.by || '', one: m.one || '', voices: clone(list(m.voices)),
                 changes: m.open ? [] : clone(list(m.changes)), changed: m.changed || '', other: m.other || '', note: m.note || '', open: !!m.open,
                 session: state.session ? state.session.n : null, round: state.round ? state.round.name : null };
      state.events[id] = ev;
      state.cards[m.on].events.push(id);
      if (!ev.open) applyChanges(state, ev.changes);
      if (state.round) state.round.plays.push({ by: ev.by, what: 'event', id: id });
      state.fresh = [id];
    },
    voice: function (state, m) {
      state.events[m.event].voices.push({ by: m.by || '', as: m.as || '', text: m.text });
      state.fresh = [m.event];
    },
    close: function (state, m) {
      var ev = state.events[m.event];
      ev.changes = clone(list(m.changes)); ev.changed = m.changed || ''; ev.other = m.other || ''; ev.open = false;
      if (m.note) ev.note = m.note;
      applyChanges(state, ev.changes);
      state.fresh = [m.event];
    },
    rule: function (state, m) {
      var set = m.set || {};
      Object.keys(set).forEach(function (path) { setPath(state.rules, path, set[path]); });
      state.ruleChanges.push({ by: m.by || '', note: m.note || '', set: clone(set), session: state.session ? state.session.n : null });
    },
    edit: function (state, m) {
      var card = state.cards[m.card];
      ['title', 'pronouns', 'body', 'note'].forEach(function (k) { if (m[k] != null) card[k] = m[k]; });
      if (m.true) card.true = list(m.true).slice();
      state.touched.push(m.card);
    },
    cut: function (state, m) {
      state.cards[m.card].cut = { by: m.by || '', why: m.why || '' };
      state.touched.push(m.card);
    },
    undo: function () {}
  };

  /* Work out the table from the rules and a list of moves. */
  function replay(rules, moves) {
    var state = {
      rules: clone(rules), center: null, sessions: [], session: null, round: null,
      cards: {}, top: [], events: {}, ruleChanges: [], problems: [], fresh: [], touched: [], count: 0
    };
    var undone = {};
    moves.forEach(function (m) { if (m && m.t === 'undo' && m.uid_of) undone[m.uid_of] = true; });
    moves.forEach(function (m, i) {
      if (!m || !m.t) return;
      if (m.uid && undone[m.uid]) return;
      state.fresh = []; state.touched = [];
      if (!APPLY[m.t]) { state.problems.push({ i: i, move: m, errors: ['This table does not know a move called "' + m.t + '".'], warnings: [] }); return; }
      var res = check(state, m);
      if (res.errors.length || res.warnings.length) state.problems.push({ i: i, move: m, errors: res.errors, warnings: res.warnings });
      if (res.errors.length) return;
      APPLY[m.t](state, m);
      state.count++;
    });
    return state;
  }

  /* One line that says what a move was, for the log and the time bar. */
  function describe(m, rules) {
    var who = m.by ? m.by + ': ' : '';
    var kinds = (rules && rules.kinds) || {};
    switch (m.t) {
      case 'session': return 'Session ' + (m.n || '') + (m.date ? ', ' + m.date : '') + (list(m.players).length ? ' (' + list(m.players).join(', ') + ')' : '');
      case 'center': return 'The card in the middle: ' + (m.title || '') + ' (' + list(m.words).join(', ') + ')';
      case 'round': return (m.name || 'Round') + (m.compass ? '. Compass: ' + m.compass : '. No Compass') + (m.by ? ' (' + m.by + ')' : '');
      case 'card': return who + (kinds[m.kind] ? kinds[m.kind].name : m.kind) + ', ' + m.title;
      case 'event': return who + 'Event, ' + (m.title || '') + (m.open ? ' (open for voices)' : '');
      case 'voice': return who + 'a voice on "' + m.event + '"';
      case 'close': return who + 'closed the Event "' + m.event + '"';
      case 'rule': return who + 'rule change' + (m.note ? ': ' + m.note : '');
      case 'edit': return who + 'changed the card "' + m.card + '"';
      case 'cut': return who + 'cut the card "' + m.card + '"';
      case 'undo': return who + 'took a move back';
      default: return m.t;
    }
  }

  /* Moves made in browsers carry a counter (n) one higher than any move their maker had seen,
     and a random uid. Sorting on those gives every device the same order. */
  function order(moves) {
    return moves.slice().sort(function (x, y) {
      return (x.n || 0) - (y.n || 0) || (String(x.uid) < String(y.uid) ? -1 : String(x.uid) > String(y.uid) ? 1 : 0);
    });
  }

  var api = { replay: replay, check: check, describe: describe, order: order, slug: slug, list: list, kindName: kindName, clone: clone };
  root.VaneTable = api;
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof window !== 'undefined' ? window : globalThis);
