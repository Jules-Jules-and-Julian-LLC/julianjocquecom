# Machinist rebuild: handoff notes

Written 2026-12-25 by generative artificial intelligence: an AI coding agent working at the owner's request. The AI read this site's Machinist page, screenshots and trailer and wrote everything below. The rules, architecture and build order are its proposals, and the owner has not reviewed them.

**Status: shelved on 2026-12-27. No game code was written.** The owner has the original source on another computer and will pick the project up from there, so the rebuild described below is on hold. If work continues on the original, read the rest as observations and proposals to port into it.

## Situation

- The original Machinist source (C++20, integer-only simulation, 134 commits) was never pushed to GitHub. It is in no repository the cloud session could reach, and no computer was attached to the session.
- If a working copy still exists on the owner's computer, pushing it to a private repository is still the best outcome. Everything below then becomes "port this content into the original" instead of "rebuild".
- The owner's first instruction after hearing that was to do the best possible without it, which led to the rebuild plan below. Two days later the owner shelved the work until back at the computer that has the original code.
- The full brief is `briefs/03.md` in the artifact the owner linked in the session. Its goals and its list of things needed from the owner are not repeated here.
- New game source should not be committed to this repository, which is public. It needs a private repository of its own (to be asked of the owner).

## What this repository shows of the original

Sources: `ai_orig/work/machinist.html`, `ai_orig/img/games/machinist-*.webp`, `ai_orig/vid/games/machinist-trailer.mp4` (14 s, silent; `ffmpeg -i … -vf fps=1` gives the frames).

### Screen layout

- Dark, warm-grey UI. Menu bar: File, Contract, Run, Reset, View, Briefing, Reference, then a status line such as `PASS - 17.83 s, 24 lines, cost 74.7 (par 22.30 s / 30 / 66.1)`.
- Panes: **Sheet** (left, wide), **Code** (middle), **Cards** (right), **Score** (bottom right).
- Sheet pane: a line such as "Make these parts, anywhere on the sheet" or "Make these parts where they are drawn", one card per part (thumbnail, name, `0 / 2`, `3 marks`), then a low-poly, pixelated, orthographic 3D view of the machine with Turn (15° steps) and Tilt (30°) controls.
- Transport under the view: `|<  <  >  >|  Play  Stop`, speed 1x / 5x / 20x / Instant, `6.00 / 17.83 s  line 15`, and a scrub bar.
- Code pane: line numbers, `>` and a highlight on the running line, `!` and a red line on the alarm line.
- Cards pane: snippet generators. Example "Circle with lead-in": fields Centre X, Centre Y, Radius, Feed F, Lead-in; a Preview of the generated G-code; an Insert button; validation text ("Needs r>0, F>0, and to fit within the sheet."). Punch cards: "Select tool" (dropdown `T1 Ø10 round`) and "Hit at" (X, Y).
- Score pane: contract id and title, a one-line hint, PASS or CRASH, three rows (Cycle time, Lines, Cost) each with par and the difference, a cost breakdown (`material 45.0 · machine 9.7 · rework 20.0`), the remnant (`54 875 mm² (219.5 x 250 mm)`), three small histograms (time, lines, cost) with a par line and the player's marker, "2 seeds, 0 of yours", `runs 1 / fails 0 / alarms 0 / crashes 1`, and "Copy as text".
- Contract-complete dialog: columns You / Par / Your best / Best known; "Faster than 0 of 2 known solutions" (and Shorter, Cheaper); buttons "Keep optimizing" and "Next contract >".
- Job board: a corkboard of paper tickets, each with a part drawing, client, tolerance and batch, and "0 / 9 SHIPPED". Ticket tooltip example: "Client: Meridian Signworks - Pays 0.5 per program line. Stock costs 2x. Teaches: polylines (G01 chains), nesting under 2x stock. Par: 18.2 s / 44 lines / 122.60".
- Machines: laser = dark-blue gantry over a slat bed; punch = yellow C-frame with a turret ring and the current tool labelled (`D10`). The trailer ends with the laser cutting the word MACHINIST.

### The nine contracts

| Id | Title | Client | What is visible |
|---|---|---|---|
| P1 | First Hits | Ferrous Kart Co. | 200 × 50 panel, 6 × D10 at X25..175 step 30, Y25. "hit order (time) vs G91 pattern (lines)" |
| P2 | Bracket Pair | Null Point Robotics | 300 × 200 panel, two large and four small holes |
| P3 | Vent Panel | Ferrous Kart Co. | 400 × 300 panel, 4 rows × 6 slots, 4 corner holes |
| P4 | Sample Panel | Null Point Robotics | 200 × 120 panel, 2 rows × 3 slots, 4 corner holes |
| L1 | Gasket | Lindqvist Audio Restoration | 120 × 120, D60 window, 4 × D8 holes on 90 pitch. "inside-out order, pierces" |
| L2 | Tab Trap | Aldana Aerospace Sub | 6 × 40 × 25 bracket, placed. Tabs or order |
| L3 | Nest Six | Lindqvist Audio Restoration | 2 × D80 disc, 4 × 60 × 40 plate, anywhere on the sheet |
| M1 | Sign Letters | Meridian Signworks | 2 × L shape and 2 × bar, each 60 × 80 |
| M2 | Sign Panels | Meridian Signworks | 3 × 80 × 120 panel with two holes and a slot |

All tickets say tolerance ±0.5 mm. M1 and M2 are laser jobs.

### Dialect seen in the screenshots

```
G21 G90 G17 G94        ; laser header (punch: G21 G90)
F4800                  ; mm/min
G00 X70 Y10            ; rapid
M03                    ; beam on = a pierce
G01 X70 Y90            ; cut
G02 X90 Y140 I-40 J0   ; arc, I/J from the start point; same end as start = full circle
G03 I20
M05                    ; beam off
T1                     ; punch: index a turret station
G00 X25 Y25 M20        ; punch: M20 fires at the position this block moves to
M30
```

Comments start with `;`. The lines score is lower than the number of text lines, so comments are not counted.

### Rules stated on screen

- "freed parts narrower than 2 slat pitches tip; any later move over a tipped part -> ALARM 104 crash. Fix with tabs (gaps) or an order that never crosses freed parts"
- "ALARM 104 TOOL COLLISION - head crashed into a tipped part (line 12)"; hint: "Cut it last, hold it with tabs, or route around it."
- "if the outer profile is finished first the part drops and later inner cuts miss it (scrap); each M03 = a pierce"
- "material cost = max X extent used x width; shared edges save cut time but pierce on the parts (marks, 4.0 each here); lead-ins from the skeleton leave clean edges"
- "parts left on tabs are graded in the dashed boxes"
- Par is about 1.25 × the best known score on each of the three scores (Gasket: par 17.9 s / 35 / 33.30 against best known 14.3 s / 28 / 26.63).

## Decisions made so far

These are proposals. The owner decides anything that is a matter of taste.

### Architecture

- **Core in C++20, integer-only** (positions in µm, time in µs, cost in 1/100 credit), with one stateless entry point: contract JSON + program text in, result JSON out (status, alarm, scores, cost breakdown, per-part grading, motion trace, events, freed pieces). A second call describes a contract for the UI (targets, machine geometry, tool table).
- The core builds three ways: a native CLI (tests, solvers, tools), WebAssembly, and a pure-JS fallback. A parity test requires byte-identical output from all three.
- **UI in plain ES modules** (no framework, no bundler), reproducing the layout above. It runs in a browser for the try-it page and playtests, and in a desktop shell for the store build.
- 3D view: a small custom WebGL renderer (orthographic, flat shaded, drawn at low resolution and scaled up without smoothing). Sound: Web Audio synthesis driven by the motion trace, following the owner's note ("like an organ playing").
- Checked in the cloud container: g++ 13.3, cmake 3.28, node 22, ffmpeg and Playwright are present. `emsdk install latest` works (7.0.5). `em++ -std=c++20 -O2 -sMODULARIZE -sEXPORT_ES6 -sSINGLE_FILE` runs under node. `-sWASM=0` (pure JS) also works but is deprecated upstream, so pin the emsdk version.
- Artifact pages: a page published from files may load its own files; inline or own scripts only (plus a few CDNs); audio only after a click; `localStorage` is per viewer; people outside the organization cannot write to an artifact database, so playtest logs from strangers need a copy button or another host. Whether the page's content policy allows WebAssembly is unknown, which is why the pure-JS build exists.

### Machines and series

- Keep the nine contracts and their ids. P = punch, L = laser, M = laser nesting jobs.
- Two new machines: a 3-axis mill (series V) and a 2-axis lathe (series T). They are the two machines that machining courses teach, which serves the classroom idea in the brief, and they play differently from the sheet machines (depth and tool load on the mill; profile, tool shape and part-off order on the lathe).
- A possible split of 80: P 18, L 14, M 10, V 19, T 19.

### Program rules (all machines)

- Words are a letter and a number with at most 3 decimals, case-insensitive; `;` and `( )` comments; `N` words ignored.
- Lines score = lines with at least one word. `M30` is required.
- Order inside a block: F, S, T, then M-codes that act before motion (M03), then motion, then M-codes that act after motion (M05, M20, M30). One M-code per block.
- `G90`/`G91`, `G52` local offset, `G04` dwell, arcs by `I J` or `R`, `L` repeat count on a motion block, subprograms with `O`, `M98 P L`, `M99`.
- Alarm numbers: 0xx program (syntax, unknown code, modal conflict, missing word, bad arc, no feed, overtravel, no M30, subprogram, cycle limit), 1xx laser (104 stays TOOL COLLISION), 2xx punch, 3xx mill, 4xx lathe.
- A run ends as PASS, REJECT (finished, parts not to drawing) or ALARM nnn at a line.

### Laser

- Slats run along Y at a 25 mm pitch. A freed piece with X-width under 25 falls through (lost unless tabbed), 25 to 50 tips, 50 or more lies flat. Any later move across a tipped piece's bounding box (shrunk 1 mm) is ALARM 104.
- Anything cut free is out of play: later cuts over it have no effect. The largest piece stays the skeleton.
- Tabs: a gap of 0.5 to 2.0 mm holds a part; at program end tabbed parts are broken out and graded.
- `M03` pierces (dwell and a mark of 1 mm radius) unless the head is off the sheet or on an existing cut. `G00` with the beam on is ALARM 101. Feed above the material's maximum is ALARM 102.
- Cuts above the material's clean feed leave dross on part edges (rework cost). `M07`/`M08` choose oxygen (slow, cheap) or nitrogen (fast, costs gas).
- Grading on a 0.25 mm inspection grid: a piece must cover the drawing shrunk by the tolerance and stay inside the drawing grown by it. "Anywhere" jobs accept any of the 8 orientations.
- Cost = material (X extent used × sheet height) + machine time + gas + rework (marks, dross) + line fee, each scaled by the client's terms.
- Implementation: rasterise cuts with a time stamp per cell, then find when each piece separates by adding the cells back in reverse order with union-find. Break-out is an erosion of the remaining sheet.

### Turret punch

- The sheet is held by two clamps on the Y0 edge; a hit whose tool overlaps a clamp zone is ALARM 202.
- `T<n>` indexes the turret (time per station step, shortest way round). `M20` hits after the block's move.
- Pattern cycles in the Amada style for short programs: `G28` line at angle, `G26` bolt circle, `G36`/`G37` grid. `C` rotates a tool in an indexable station.
- Tonnage limit by tool perimeter × thickness × strength (ALARM 203). Forming tools must go last: a later hit within 30 mm of a form crushes it (ALARM 206).
- Graded as a panel against the drawing with the same inspection grid. Cost = material + machine time + wear per hit + set-up per tool used + line fee.

### Mill and lathe (to be specified in full)

- Mill: stock as a height map on a 0.25 mm grid; flat end mills and drills; `T M06`, `M03 S`, `G81`/`G83` with `G98`/`G99`; alarms for rapid into stock, spindle stopped in cut, tool overload, flute length, drill side load, fixture collision; tool wear rising with spindle speed, so speed trades time against cost.
- Lathe: stock as a radius profile along Z; diameter programming; feed per revolution; roughing, finishing, grooving and parting tools with limits on depth and cutting direction; chuck collision; the part must be parted off last; a roughing cycle for short programs.

### Keeping the owner's rules

- No test, no merge: one gate script (build, unit tests, parity, every contract's known solutions) must pass before anything is merged.
- No single best answer: per contract, at least three passing programs, and no program best on all three scores. Checked by script on every build.
- Held-out tests stay outside the game repository. A separate group of agents writes a second hidden set from the rules document alone (expected result: pass, reject, or a named alarm). Builders get the failing rule, never the test.
- Blind solver agents see only the briefing and the reference. Their programs feed the histograms as "known solutions", never a success measure.
- Par = 1.25 × best known, so every par has a program that meets it.
- Replay of accepted programs in an independent open interpreter (grbl's parser through grbl-sim, or the cncjs toolpath library): repeats, patterns and subprograms are first expanded by a tool written separately from the core.

## Build order

1. Rules document (program, laser, punch) and the JSON formats. Then, in parallel lanes: core (program + laser), UI shell, 3D view, sound.
2. Punch in the core; the nine original contracts with known solutions; first playable build; publish the try-it page.
3. Mill and lathe: rules, core, views, cards.
4. Tools: contract checker, par and histogram generator, hidden test runner, independent replay.
5. Contracts 10 to 80, written in batches per machine, each checked by blind solvers.
6. Sound polish, trailer with audio (frame capture plus an offline audio render), demo, store page draft, desktop build.
7. Lesson track and teacher view for the classroom edition.

Not possible from a cloud session alone: the store account and upload, the playtest with twenty strangers, the owner's own held-out tests, and the owner's play of ten unseen contracts.
