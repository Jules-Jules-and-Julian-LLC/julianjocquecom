# Harness: rewards the game notes too late

Runs the game's own code, compiled unchanged with `gcc -m32` from the US version of the decompilation, to see whether a reward can be
collected twice. Covers Koume's desk, Madame Aroma and the town banker. The write-up is `../reward-before-record.md`.

## How to run

```
./build.sh [MM_DIR]                          # about 5 seconds; writes build/, which git ignores
./build/twice SCENARIO [no-item-camera]      # one scenario
./run.sh SCENARIO                            # build and run; shows where it stopped if it crashes
```

| Scenario | What it does |
|---|---|
| `koume-control`, `koume-trick`, `koume-loop` | two rides with nothing pressed; three rides with the ocarina; nine rides in a row |
| `aroma-control`, `aroma-trick` | the same for Madame Aroma, over two and three cycles |
| `sweep-koume`, `sweep-aroma` | nine different presses, each on frames 1 to 14 after the closing A press |
| `taps` | the ocarina button tapped at a steady speed, every possible phase |
| `lockon` | Z-targeting somebody else at Koume's desk |
| `hearts21` | four more pieces on a file with 20 hearts |
| `bank-control`, `bank-trick`, `bank-ztarget` | three cycles at the bank: nobody near; somebody steps nearer after the talk; somebody nearer all the time and the banker Z-targeted |
| `bank-sweep`, `bank-who` | on which frame the nearer person counts; who answers when you press A |
| `bank-far` | Z-target the banker, step back, then talk: how far it works, and who has to be nearer |

`results/` holds the output of every scenario.

## What was verified

- Koume: 9 rides, 9 heart pieces, the "already given" mark not set until she was allowed to talk after the ninth. With nothing pressed: 1 heart piece, then 50 rupees.
- Aroma: 3 cycles, 3 bottles, mark not set until she was allowed to talk in the third. With nothing pressed: 1 bottle, then 50 rupees.
- The ocarina wins on frame 4 only, for both. Tapping it every 2 frames works in 1 of 2 cases, every 4 frames in 1 of 4.
- Bank: Adult's Wallet, then the Giant's Wallet in the next cycle, with a made-up person standing nearer. With nobody near: one wallet, then blue rupees.

## What is real and what is made up

Real: Link (`z_player.c`), the three characters, the talk scripts, text boxes, item and ocarina handling, the songs' effect on the save
(including the Song of Time's reset), the boat archery's record check, collision and the frame loop (`Play_UpdateMain`).

Made up, because it comes from the game file or from code left out:

- a flat floor, the positions of everybody, blank poses, and one-line texts that say "Hi";
- the boat ride: its score is set by hand, then the real record check runs;
- Aroma's timetable ("she sits at the Milk Bar table") and the letter she needs;
- the rupee amount typed at the bank;
- the second person at the bank and at Koume's desk; he only offers an ordinary talk through the game's own function. Tatl is told whom to hover over;
- notes on the ocarina count as played right, the songs' light effects are cut short, and the owl map always picks the Southern Swamp;
- the camera list of the room, and "everybody is on screen", which the game works out while drawing.

## Not done

- Nothing was run on a ROM, an emulator or a console.
- The boat ride, the walk between places, and real room layouts.
- Who could really stand nearer than the banker.
