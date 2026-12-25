# Inverted Stone Tower Temple and Majora: work notes

AI disclosure: these notes, the test scripts and the emulator tests were made by generative artificial intelligence. No person has checked them on a console or Wii VC.
Round 2 is at the end; where it differs from round 1, round 2 is right.

Result: NO new time save that works. One effect is real in the game but does not pay off (Majora intro held off by time stop).
Tested on N64 US in the emulator; the route is for English Wii VC. 20 updates = 1 s.
Labels: PLAYED = seen in the running game. CODE = worked out from the source, not played. KNOWN = on the wiki.

## Cost table (only what I have numbers for)

| Piece | Updates | Seconds | Basis |
|---|---|---|---|
| Majora's Mask intro, trigger to control back | 611 | 30.6 | PLAYED (one run) |
| Twinmold intro | about 463 | 23 | CODE |
| Each Twinmold death scene | about 280-300 | 14-15 | CODE |
| Remains scene in the Mask fight | about 160 | 8 | CODE |
| Mask death scene | about 130 | 6.5 | CODE |
| Incarnation intro | about 250 | 12.5 | CODE, rough |

NOT measured: soar, inversion, temple entry, long jump, Boss Key skip, remains escape, clock tower hover, Oath and
giants scene, moon run to the child, the fights themselves, Wrath's scenes. So this table is not a full picture of the section.

## Ideas for the 30.6 s Majora intro

The scene waits until Link is past z=700 AND no scene slot is taken. While it waits, the Mask on the wall can already be hit,
and a hit on its BACK plate should end the waiting for good (CODE; never seen, because nothing I had reached the back plate).

- Stand still at the entrance: Link has control, the scene never starts. PLAYED.
- Arrow from the entrance: 380 aims (pitch -1740 to -1170, 19 headings), all hit the front plate and bounce. PLAYED.
- Bombchu from the entrance: 12 units per update, 120 updates of fuse; blew up at z=-317. The Mask is at z=-922, 277 up. PLAYED.
- Bomb time stop inside the lair (the KNOWN technique): PLAYED, works.
  Mask or bottle-type item with Z+R on one exact update (81 after the bomb press in my run), then keep Z+R. Costs 1 bomb and half a heart.
  Link then walked from z=825 to z=-743 and stood there 1,200 updates; the scene never started.
  BUT no item came out in that state (bow, bomb, third C item, B: each held 30 updates). CODE reason: items need the main camera active.
  C-up ends time stop, and the scene starts 2 updates after the press, Link back at z=700. Bow or bomb pressed 0-3 updates later never came out.
  So nothing can hit the Mask and nothing is saved.
- Thrown pot in time stop: too low by about 90 units, no ledge under the Mask. CODE for the throw, floor PLAYED (Link placed by memory).
- Talk slot instead (keeps the main camera): Link is fully locked while text is open. CODE.
Best idea left: any way to keep the scene slot taken while the main camera stays active. I found none in this room.
Web: two searches found no mention of a Majora intro skip. That is weak evidence, not proof that it is unknown.

## Other questions from the brief

- Damage flag corruption on Twinmold, Incarnation, Wrath: no use, their damage value is reset. The Mask reads the flags but still uses the same value. CODE.
- Super damage type: none in the tables. Twinmold: plain arrow x1, light x2, fire on blue / ice on red x3, 15 updates of immunity. CODE.
- Twinmold intro: does not check the scene slot, so time stop cannot hold it off. Second worm cannot be hurt while the first dies. CODE.
- Later Majora scenes and Twinmold deaths: they wait for a free slot, so time stop would only delay them. CODE.
- Remains scene: the health check is passed on any hit below 10, also a killing one. CODE.
- Endless knock-down of Incarnation and Wrath (lead c063-1): KNOWN on the wiki as stunlock.
- Bomb in the room centre against Incarnation (c062-0, c063-0): KNOWN.
- Goron roll through the boss door (c014-0): real, but its room lies behind the Eyegore and the start is up a hookshot climb.
  The route's sloped-beam skip starts in the Eyegore room and needs neither. The wiki also has a recoil flip at that door. Judged slower, not timed.
- Beamos lift (c144-0): 212 units at best, same room, same objection. Not timed.
- Twinmold without inverting: the only way in I know of is the boss door / zone of the inverted temple. The door table also names the
  upright temple, but I did not search its exits. OPEN.
- Roof Oath and giants scene: need all four remains. CODE. Faster climb or entry: NOT looked at.

## Not covered

Hits during the Incarnation and Wrath intros (CODE suggests a hit would leave Link locked, not played), faster soar, inversion, clock tower,
moon, Majora child, c063-2 (whip grab).

## Files (scratch, not deliverables)

stm/common.py, stm/m*.py, stm/t*.py (t9.py = control and time stop, m6.py = arrow sweep, m8.py = Bombchu).
Start states in /home/user/ext/glitch-hunt-emu/runs/: _stm_lair.ghs, _stm_lair2.ghs, _stm_lair3.ghs, _stm_ts.ghs (time stop active).
Set by memory: items, ammo, 3 hearts, no magic, day 3, four remains, warp to the lair. In lair2/lair3 the C items were chosen for the test;
whether a runner has them there with the route's equips was not checked.

# Round 2

Result: still NO time save that works, so no play_ or results file was delivered. Every scene length below is now PLAYED except Twinmold's.

## Scene lengths

Scene triggers after the intro (Mask dead, Incarnation dead, Wrath dead, remains scene) were set by memory; the scenes ran by themselves. One run each.

| Scene | Updates | Seconds |
|---|---|---|
| Mask intro, start to control | 619 (round 1: 611) | 31 |
| Remains scene | 169 | 8.5 |
| Mask death, up to Incarnation appearing | 131 | 6.6 |
| Incarnation intro | 309 | 15.5 |
| Incarnation death, up to Wrath intro | 198 | 9.9 |
| Wrath intro | 168 | 8.4 |
| Wrath death to the exit fade | 440 | 22, probably after the timer stops |
| Song of Soaring, ocarina press to control in Clock Town, all owls awake, from Woodfall or Southern Swamp | 420 | 21, about 1 s of it my slack |
| Clock Tower roof, arrival to control, text mashed | 700 | 35 (memory: day 3 01:00, first visit; a runner may have seen part of it) |
| Oath press to control on the moon, text mashed A/B | 5742 | 287, my mashing is not optimal, upper estimate |

Remains scene to Wrath control together: 975 updates, 48.8 s.
ESTIMATE: the site's record video is said to start at 1:10:05 as the Mask fight begins and the run ends at 1:11:53, so about 108 s, of which about 49 s are
scenes and about 59 s fighting.
NOT timed: inversion, temple entry, long jump, Boss Key skip, Twinmold fight, remains escape, clock tower climb and hover, moon run. No numbers were invented.

## 1. Mask intro

- CODE geometry: front plate +-55 at z -912.5, back plate +-40 at z -932.5, 3.5 units behind the wall line at -929. Any accepted hit on the back plate
  stuns; damage value and type do not matter (nuts and rolls are excluded). A hit must come up or sideways at about 37 degrees or steeper from close by.
- Zora fins: at most about 650 units of flight from z 700, then they home to Link, not to the Mask. Excluded by CODE, not played.
- Hookshot, bubble, sword wave from z 700: too short, or flat onto the front plate. CODE. Arrow and Bombchu were PLAYED in round 1. No sword beam without Fierce Deity.
- Weapon held ready before time stop: the held button is cleared every update, so it fires at once. CODE, not played.
- Lit bomb: time stop itself uses the bomb up; a second one has 25-30 updates left at most. Keg needs Goron form and a keg, not in the route. CODE.
- Talk slot: the Mask can be talked about only within lock-on range 1000; at z 700 it is about 1620 away. Under time stop at z -748
  Link did not lock on and C-up with Z held did nothing. PLAYED once.
- MEMORY TEST, not a trick: main camera forced on under time stop. The bow then works, but my shots did not hit the Mask (the first set also ended time stop).
  So even "items work" has not been shown to be enough. OPEN.

## 2. Hits during the later scenes

- Incarnation intro CAN be hit (its damage check runs). One hit, forced by memory: it is stunned, its intro never ends, Link stays locked.
  PLAYED for 800 updates; no way out seen. So a mid-intro hit is bad: it hangs the run.
- A KILL during that intro, forced by memory (health set to 1, two hits): its death scene and Wrath's intro follow normally and Link gets control. PLAYED.
  It would save up to about 14 s, but needs one stun and 30 damage while Link is locked. The longest thing he can leave behind is a Bombchu (120 updates);
  the Mask death scene alone is 131. No way to do it.
- Wrath's intro: immune every update. Death scenes: immune too. CODE.
- Damage in the same update as a form's death: nothing to gain, the next form does not exist yet. CODE.
- Bombs left ticking for the remains scene: the Mask is FROZEN for all 169 updates. PLAYED with a real bomb hit as trigger, Mask and Link placed by memory.
  So no free damage there.
- Skip the remains scene: it starts after any hit that leaves health below 10. From 14 the first hit would have to do 10 or more; the best in the route does 4. CODE.

## 3. Twinmold without inverting, faster roof

- Upright temple: its floors and walls use only exit 1, which leads back to Stone Tower (AA20). Its exit list has no Twinmold entry.
  Read from the loaded area. The inverted temple's list has it as exit 2 (6600). The boss door name in the door table is only a look-up row.
- Blue warp without the fight: only if the temple is already marked cleared. CODE.
- Roof: ZSR lists hover (4b0c, the route's, and 4c), Goron bomb boost, hookslide. Nothing new found; the methods were not timed against each other.

## Files round 2 (scratch)

stm/u1-u6.py, v1-v4.py, x1-x2.py, r1-r2.py. States: _stm_fight.ghs, _stm_incintro.ghs, _stm_inc.ghs, _stm_wrath.ghs.
