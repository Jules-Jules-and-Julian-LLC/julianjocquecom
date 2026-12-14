/* Wigglesword blender. Mirrors wigglesword2.py step for step, including
   iteration order, so both rank the same blends. */
(function (root) {
  "use strict";
  const VOW = new Set(["a", "e", "i", "o", "u"]);

  function isV(w, i) {
    const c = w[i];
    if (VOW.has(c)) return true;
    return c === "y" && i > 0 && !VOW.has(w[i - 1]);
  }
  function vowelRuns(s) {
    let n = 0, prev = false;
    for (let i = 0; i < s.length; i++) {
      const v = isV(s, i);
      if (v && !prev) n++;
      prev = v;
    }
    return n;
  }
  function splitsVowel(w, i) {
    return (i > 0 && i < w.length && isV(w, i - 1) && isV(w, i) &&
      w.slice(i - 1, i + 1) !== "qu") ? 1 : 0;
  }
  function commonAffix(words, suffix) {
    const rev = (s) => s.split("").reverse().join("");
    const ws = suffix ? words.map(rev) : words;
    let n = 0;
    while (ws.every((w) => w.length > n + 1) && new Set(ws.map((w) => w[n])).size === 1) n++;
    const a = ws[0].slice(0, n);
    return suffix ? rev(a) : a;
  }
  function join(parts) {
    const plain = parts.join("");
    let out = parts[0], merges = 0;
    const kept = [parts[0]];
    for (let j = 1; j < parts.length; j++) {
      const p = parts[j];
      let k = 0;
      for (const n of [3, 2, 1]) {
        if (p.length > n && out.endsWith(p.slice(0, n))) { k = n; break; }
      }
      if (k > 0) merges++;
      out += p.slice(k);
      kept.push(p.slice(k));
    }
    const res = [[plain, 0, parts.slice()]];
    if (merges) res.push([out, merges, kept]);
    return res;
  }
  function permutations(arr) {
    const res = [];
    (function rec(cur, rest) {
      if (!rest.length) { res.push(cur); return; }
      for (let i = 0; i < rest.length; i++) {
        rec(cur.concat([rest[i]]), rest.slice(0, i).concat(rest.slice(i + 1)));
      }
    })([], arr);
    return res;
  }

  function candidates(wordsIn) {
    const words = wordsIn.slice(0, 3);
    const k = words.length;
    const maxlen = Math.max(...words.map((w) => w.length));
    const seen = new Set();
    const out = [];

    function emit(order, pieces, cuts, stems, pre, suf, infix, dropped, full, vdrop, dbl) {
      full = full || order.map((i) => words[i]);
      for (const [body, merges, kept] of join(pieces)) {
        const s = pre + body + suf;
        if (words.includes(s) || s.length < 2) continue;
        const cov = new Array(k).fill(0);
        order.forEach((i, slot) => {
          cov[i] = Math.max(cov[i], (pieces[slot].length + pre.length + suf.length) / words[i].length);
        });
        if (infix) cov[order[0]] = (pieces[0].length + pieces[2].length) / words[order[0]].length;
        if (dbl) cov[order[3]] = (pieces[1].length + pieces[3].length) / words[order[3]].length;
        const present = cov.filter((c) => c > 0);
        let inv = 0;
        for (let a = 0; a < order.length; a++)
          for (let b = a + 1; b < order.length; b++) if (order[a] > order[b]) inv++;
        const opener = pre + pieces[0];
        const last = pieces[pieces.length - 1];
        const closer = last + suf;
        let whole = 0;
        order.forEach((i, slot) => { if (pieces[slot] === stems[i]) whole++; });
        const f = {
          min_cover: Math.min(...present),
          mean_cover: cov.reduce((a, b) => a + b, 0) / k,
          top_cover: cov[0],
          whole_words: whole,
          inversions: inv,
          starts_vowel: VOW.has(s[0]) ? 1 : 0,
          len_ratio: s.length / maxlen,
          len_excess: Math.max(0, s.length - maxlen) / maxlen,
          opener_one_vowel: vowelRuns(opener) === 1 ? 1 : 0,
          opener_ends_cons: isV(opener, opener.length - 1) ? 0 : 1,
          closer_starts_vowel: VOW.has(last[0]) ? 1 : 0,
          closer_cover: closer.length / full[full.length - 1].length,
          merges: merges,
          infix: infix,
          mid_len: (pieces.length === 3 && !infix) ? pieces[1].length / 4 : 0,
          vowel_splits: cuts,
          dropped: dropped,
          shared_once: (pre || suf) ? 1 : 0,
          min_piece: Math.min(3, Math.min(...pieces.map((p) => p.length))) / 3,
          one_letter: pieces.filter((p) => p.length === 1).length,
          vowel_dropped: vdrop,
          double: dbl || 0,
        };
        const key = s + "|" + order.join(",") + "|" + infix;
        if (!seen.has(key)) {
          seen.add(key);
          // segments for display: [text, source index or -1 for shared]
          const segs = [];
          if (pre) segs.push([pre, -1]);
          kept.forEach((t, slot) => { if (t) segs.push([t, order[slot]]); });
          if (suf) segs.push([suf, -1]);
          out.push({ out: s, f: f, segs: segs });
        }
      }
    }

    function chains(idx, stems, pre, suf, dropped) {
      const n = idx.length;
      for (const order of permutations(idx)) {
        const opts = order.map((i, slot) => {
          const s = stems[i];
          const o = [];
          const rng = [];
          if (slot === 0 && !pre) {
            for (let e = 1; e <= s.length; e++) rng.push([0, e]);
          } else if (slot === n - 1) {
            for (let b = 0; b < s.length; b++) rng.push([b, s.length]);
          } else {
            for (let b = 0; b < s.length; b++)
              for (let e = b + 1; e <= s.length; e++) rng.push([b, e]);
          }
          const edge = (slot === 0 && !pre) || slot === n - 1;
          for (const [b, e] of rng) o.push([s.slice(b, e), splitsVowel(s, b) + splitsVowel(s, e), 0]);
          const plain = o.length;
          for (let q = 0; q < plain; q++) {
            const piece = o[q][0];
            if (piece.length >= 4 && (edge || piece === s)) {
              for (let j = 1; j < piece.length - 1; j++) {
                if (isV(piece, j)) o.push([piece.slice(0, j) + piece.slice(j + 1), o[q][1], 1]);
              }
            }
          }
          return o;
        });
        (function prod(slot, combo) {
          if (slot === opts.length) {
            emit(order, combo.map((c) => c[0]), combo.reduce((a, c) => a + c[1], 0),
              stems, pre, suf, 0, dropped, null, combo.reduce((a, c) => a + c[2], 0));
            return;
          }
          for (const c of opts[slot]) prod(slot + 1, combo.concat([c]));
        })(0, []);
      }
    }

    const all = [];
    for (let i = 0; i < k; i++) all.push(i);
    const idxSets = [[all, 0]];
    if (k === 3) {
      const keep = all.filter((i) => words[i].length > 2);
      if (keep.length >= 2 && keep.length < k) idxSets.push([keep, k - keep.length]);
    }
    for (const [idx, dropped] of idxSets) {
      const sub = idx.map((i) => words[i]);
      const plainStems = {};
      idx.forEach((i) => { plainStems[i] = words[i]; });
      const stemSets = [[plainStems, "", ""]];
      let pre = commonAffix(sub, false), suf = commonAffix(sub, true);
      if (pre.length < 2) pre = "";
      if (suf.length < 2) suf = "";
      if (pre || suf) {
        const st = {};
        idx.forEach((i) => { st[i] = words[i].slice(pre.length, words[i].length - suf.length); });
        if (idx.every((i) => st[i])) stemSets.push([st, pre, suf]);
      }
      for (const [stems, p, s] of stemSets) chains(idx, stems, p, s, dropped);
    }

    if (k === 3) {
      const stems3 = { 0: words[0], 1: words[1], 2: words[2] };
      for (const [x, y, z] of permutations([0, 1, 2])) {
        const X = words[x], Y = words[y], Z = words[z];
        if (VOW.has(Z[0])) continue;
        let c = 1;
        while (c < Z.length && !isV(Z, c)) c++;
        const heads = [Z.slice(0, 1)];
        if (c > 1 && c < Z.length) heads.push(Z.slice(0, c));
        for (const head of heads)
          for (let e = 1; e <= X.length; e++)
            for (let b = 0; b < Y.length; b++)
              for (let e2 = b + 1; e2 <= Math.min(Y.length, b + 4); e2++)
                for (let t = head.length; t < Z.length; t++) {
                  const cuts = splitsVowel(X, e) + splitsVowel(Y, b) + splitsVowel(Y, e2) + splitsVowel(Z, t);
                  emit([x, z, y, z], [X.slice(0, e), head, Y.slice(b, e2), Z.slice(t)], cuts,
                    stems3, "", "", 0, 0, [X, Z, Y, Z], 0, 1);
                }
      }
    }

    if (k === 2) {
      for (const [fi, si] of [[0, 1], [1, 0]]) {
        const F = words[fi], S = words[si];
        const stems = {};
        stems[fi] = null;
        stems[si] = S;
        for (let a = 1; a < F.length; a++)
          for (let b = a; b < F.length; b++)
            for (let x = 0; x < S.length; x++)
              for (let y = x + 1; y <= S.length; y++) {
                const cuts = splitsVowel(F, a) + splitsVowel(F, b) + splitsVowel(S, x) + splitsVowel(S, y);
                emit([fi, si, fi], [F.slice(0, a), S.slice(x, y), F.slice(b)], cuts,
                  stems, "", "", 1, 0, [F, S, F], 0);
              }
      }
    }
    return out;
  }

  function Blender(model, vocab) {
    this.m = model;
    this.vocab = vocab;
    this.totals = model.ngrams.map((t) => {
      const o = {};
      for (const c in t) { let s = 0; for (const ch in t[c]) s += t[c][ch]; o[c] = s; }
      return o;
    });
  }
  Blender.prototype.wordlike = function (w) {
    const m = this.m, N = m.order;
    const s = "^".repeat(N - 1) + w + "$";
    let lp = 0;
    for (let i = N - 1; i < s.length; i++) {
      const ctx = s.slice(i - N + 1, i), ch = s[i];
      let acc = 0;
      for (let n = 0; n < N; n++) {
        const c = n ? ctx.slice(ctx.length - n) : "";
        const tot = this.totals[n][c] || 0;
        if (tot) acc += m.lambdas[n] * ((m.ngrams[n][c][ch] || 0) / tot);
      }
      lp += Math.log2(0.98 * acc + 0.02 / 27);
    }
    return lp / (w.length + 1);
  };
  Blender.prototype.rank = function (words, top) {
    words = words.slice(0, 3);
    if (words.length === 1) return [{ out: words[0], segs: [[words[0], 0]], score: 0 }];
    const m = this.m;
    const best = new Map();
    for (const c of candidates(words)) {
      if (this.vocab.has(c.out)) continue;
      c.f.wordlike = this.wordlike(c.out);
      let sc = 0;
      for (let j = 0; j < m.feats.length; j++) {
        if (m.w[j]) sc += ((c.f[m.feats[j]] - m.mu[j]) / m.sd[j]) * m.w[j];
      }
      const prev = best.get(c.out);
      if (!prev || sc > prev.score) best.set(c.out, { out: c.out, segs: c.segs, score: sc });
    }
    return Array.from(best.values()).sort((a, b) => b.score - a.score).slice(0, top || 8);
  };

  const api = { Blender: Blender, candidates: candidates };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else root.Wiggle = api;
})(typeof window !== "undefined" ? window : globalThis);
