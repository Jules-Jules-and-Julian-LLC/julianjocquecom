# Koume's heart piece and Madame Aroma's bottle can be won again and again

Status, 25 Dec 2026: seen in the game's own player, talk, item, ocarina and save code, run natively on a PC. Not tried on a ROM or a console.
Reader's finds c071-0 and c071-1.

## Short version

When Koume has given you the heart piece from her boat archery, Link stands free for one single frame before she talks again.
The game only notes "heart piece given" during that talk. Take out the ocarina on that frame, soar away, and the note is never made.
Come back and win another heart piece in the same three days. Nine in a row worked in the test, and there is no limit on hearts.
Madame Aroma's bottle of Chateau Romani works the same way, once per cycle.

## What to try

**Copy your file first.** One miss and the note is made for good; the Song of Time does not clear it.

### Heart pieces from Koume

You need:

- **The boat archery**, and a score that beats your best. A new file starts with a best of 19, so the first prize takes 20 hits.
- **Full hearts** when the ride ends.
- **The ocarina on C-Left, C-Down or C-Right**, the Song of Soaring, and one owl statue already struck.

1. Win the ride. Koume hands you the heart piece.
2. When its text is complete, press A to close it.
3. Press the ocarina button exactly **4 frames after that A press**. A frame is 1/20 second, so that is 0.2 seconds later.
4. The ocarina comes out and Koume stays silent. Play the Song of Soaring and fly to any owl statue. Do not put the ocarina away first.
5. Walk back into the hut, take another ride and beat your last score by at least one.

**What you should see:** a second heart piece instead of 50 rupees. Four of them make a heart, also past 20 hearts.

### Bottles from Madame Aroma

1. Bring her the letter as usual, with Kafei's Mask on. She gives you the Chateau Romani.
2. Close the text with A and press the ocarina button 4 frames later, with full hearts.
3. Play the Song of Time. The bottle stays, the note is not made.
4. Bring her a new letter in the next cycle.

**What you should see:** another bottle instead of 50 rupees.

## What makes it fail

- **Wrong frame.** One frame early or late and she talks as usual. The note is made.
- **You put the ocarina away.** The talk was still waiting and caught Link every time.
- **Hearts were missing.** The game refills them first and the frame moves. With one heart missing it is frame 7 instead of 4.
- **Your score was not higher.** The best score is kept in the save, also after the Song of Time. So each extra heart piece needs one more hit
  than the last. Start low: 20, then 21, then 22. How high the ride can go is the real limit, and I do not know it.
- **You used something else.** Only the ocarina won the frame. START opens the menu, but the talk is still waiting behind it.
  A bottle, the Bunny Hood, A and B did nothing.

## What the native run showed

| Run | Prizes, in order | Note "already given" |
|---|---|---|
| Koume, nothing pressed | heart piece, 50 rupees | made after the first |
| Koume, ocarina on frame 4, Song of Soaring | heart piece, heart piece, heart piece | not made until I let her talk |
| Koume, nine rides in one cycle | nine heart pieces: 3 hearts became 5 and a quarter | not made |
| Koume, file with 20 hearts | four heart pieces: 21 hearts | not made |
| Aroma, nothing pressed | bottle, next cycle 50 rupees | made after the first |
| Aroma, ocarina on frame 4, Song of Time | one bottle in each of three cycles | not made |

Pressing the ocarina on each frame from 1 to 14 after the A press worked on frame 4 only, for both of them.

## How sure this is

- **Known already?** Not in our catalogue of about 300 glitches. I did not search the web for it.
