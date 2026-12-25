# Harness: a Bombchu goes off in Link's hands while the stray fairy's text is open

For `../fairy-bombchu.md` (lead c079-0). The game's own code, read from the decomp and compiled unmodified as a 32-bit PC program,
in a **made-up** flat square with one pot. No game file, nothing run on a console.

    ./build.sh [MM_DIR]    # gcc-multilib, python3; one core, about 20 seconds
    ./run_all.sh           # every experiment, writes results/run.txt; about a second
    build/fairy drop=19 close=20 after=1     # one run, event by event

Options (`name=value`): `drop` pot content 0-31, `boe=1` Boe pot, `pot` distance (0 none), `close` frames between blast and A, `early` close the text n frames
after it opens, `fairy=0`, `redead=1`, `hand` height of the hands, `after=1` walk and put it down, `rooms=1` two rooms, `seen=0/1` force the held thing not
drawn / drawn, `late=ID wait=N` make an actor N frames after the memory is free, `fill` and `seed` made-up neighbours, and the sweeps `drops`, `hands`, `timing`, `dist`, `heap`.

**Real:** Link (update, carrying, and the draw step that moves what he holds), Bombchu, bomb, explosion smoke, stray fairy, pot, dropped items, mushroom, Boe,
ReDead, room openings, cutscene manager, collision, actor lists, actor heap with console sizes.
**Made up:** the square, the neighbours, the text box (waits for A, closes with the real timing), the hand height (52 unless given), the camera, "everything is
on screen", a load time of 2 frames, the `late` arrival, ReDead's animations. Actors without code here have the right size and do nothing.

`harness/fairy.c` started from `../harness-room-loads-twice`, as did `harness/glue.c`, `harness/sim.h` and `tools/`.

Not done: no real room list, no real hand height, no crates or grass (their code was only read), no program code landing on the spot, no AddressSanitizer run.
Runs in one sweep share the random numbers, so single lines of a sweep can miss because the pot happened to be out of reach.
