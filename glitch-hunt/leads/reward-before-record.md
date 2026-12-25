# Some rewards are noted too late and can be collected twice

Status, 25 Dec 2026: **all three work in the real game** (US version, in an emulator, played with buttons only). Not tried on a console.
Reader's finds c071-0 (Koume) and c071-1 (Madame Aroma). The bank's wallet turned up while looking for more of the same.

## In the real game

| Reward | With the trick | Without it |
|---|---|---|
| Koume | three rides, **three heart pieces** (20, 21 and 22 points) | heart piece, then 50 rupees |
| Madame Aroma | two cycles, **two bottles** | bottle, then 50 rupees |
| The bank | Adult's Wallet, next cycle the **Giant's Wallet** | Adult's Wallet, then a few rupees |

- **Koume and Aroma:** the ocarina works on frame 4 and on no other frame from 1 to 14, just as below.
- **The bank:** the postman really does it. On day 1 at **11:49** he runs right past the bank's window.
- **Played for real:** the boat rides with their shooting, the songs, the flight and the walk back into the hut. A small aiming routine scored 44 in one ride,
  so from the starting record of 19 there is room for about 25 heart pieces.
- **Written into memory:** items, starting place and clock, and the walk to the bar or the bank at the start of the second cycle.
- **Rerun:** `machine/real/play_reward-before-record.py`; details in `machine/real/results/reward-before-record.json`.

## Short version

The game hands over some rewards first and notes "given" only in the next line of talk. If Link gets away before that line,
the note is never made and he can win the reward again.

| Reward | Does it work? | How often |
|---|---|---|
| Heart piece from Koume's boat archery | **Yes.** Take out the ocarina on the one frame Link is free, then soar away | every ride, same cycle. Nine in a row in the test; hearts have no limit |
| Madame Aroma's bottle of Chateau Romani | **Yes**, the same way, then the Song of Time. Known on the Japanese version, which never checks; this gets past the check in the US version | once per cycle |
| The bank's wallet for 200 rupees | **Yes**, with the postman beside you at 11:49 on day 1. The A press has about 0.3 seconds | once more, in the next cycle, as the **Giant's Wallet** |

The bank is worth the most to a runner, because it is open from the first cycle.

## What to try

**Copy your file first.** One miss and the note is made for good. The Song of Time does not clear it.

### Heart pieces from Koume

You need the boat archery (in this cycle: Koume saved, Woodfall Temple beaten), full hearts, the Song of Soaring, one owl statue already
struck, and the ocarina on C-Left, C-Down or C-Right.

1. Beat the best score. A new file starts with a best of 19, so the first prize takes 20 points. Koume hands you the heart piece.
2. Press A to close its text. Press the ocarina button exactly **4 frames later** (0.2 seconds; a frame is 1/20 second).
3. The ocarina comes out and Koume stays silent. Play the Song of Soaring and pick an owl statue. Do not put the ocarina away.
4. Walk back into the hut and ride again for 10 rupees. Score at least one point more than last time.

**Easier:** tap the ocarina button fast while you press A. Ten taps per second worked in 1 of 2 cases, five per second in 1 of 4.
Taps that come too early do no harm.

**What you should see:** a second heart piece instead of 50 rupees.

### Bottles from Madame Aroma

1. Give her the letter as usual, wearing Kafei's Mask, with full hearts. She gives you the bottle.
2. Close its text with A. If you have the Bombers' Notebook, one more text follows ("noted in the notebook"). Press the ocarina button 4 frames
   after the A press that closes the **last** text.
3. Play the Song of Time. The bottle stays with you, but it is empty now.
4. Bring her a new letter in the next cycle.

**What you should see:** another bottle instead of 50 rupees.

### The bank's wallet, with the postman

On day 1 the postman passes the bank only once, at **11:49**. He comes up the slope from the south. His other rounds that day stay far away.
Days 2 and 3 have the same pass at 11:49, and day 3 has one more at 14:49.

1. Have just under 200 rupees in the bank and a few in your wallet. By 11:45, stand right at the bank's window.
2. Look at the banker and hold Z on him. Wait for the postman.
3. When the postman is about to touch you (one to two Link heights away), press A. The banker should answer, and the postman stops where he is.
4. Deposit past 200. You get the Adult's Wallet. Close the text.
5. If it worked, the banker says nothing more and Link can walk away. Play the Song of Time.
6. In the next cycle, withdraw until less than 200 is left, then deposit past 200 again.

**What you should see:** the Giant's Wallet, without the Oceanside Spider House.
If the postman answers, or nobody, you were too late. Nothing is lost: try again the next day.

## What makes it fail

- **Wrong frame** (Koume, Aroma). One frame early or late and she talks as usual.
- **You put the ocarina away.** The talk is still waiting and caught Link every time. The Goron Mask on frame 4 has the same problem: Link changes, then she talks.
- **Hearts are missing.** The game refills them first. With one heart missing the frame is 7 instead of 4.
- **Your score was not higher.** The best score stays in the save, also after the Song of Time. So start low: 20, then 21, then 22.
- **Another button.** START opens the menu, but nothing more. A bottle, the Bunny Hood, A and B did nothing. Z-targeting somebody else on
  frame 4 does free Link, but Koume caught him 3 seconds later, when the lock broke. That only helps right beside a door.

## What the native run showed

| Run | Prizes, in order | Note "given" |
|---|---|---|
| Koume, nothing pressed | heart piece, 50 rupees | made after the first |
| Koume, ocarina on frame 4, Song of Soaring | three heart pieces in three rides | not made until I let her talk after the third |
| Koume, nine rides in one cycle | nine heart pieces: 3 hearts became 5 and a quarter | not made until I let her talk after the ninth |
| Koume, file with 20 hearts | four heart pieces: 21 hearts | not looked at |
| Aroma, nothing pressed | bottle, 50 rupees | made after the first |
| Aroma, ocarina on frame 4, Song of Time | three bottles in three cycles | not made until I let her talk in the third |
| Bank, nobody near | Adult's Wallet, then a blue rupee in each later cycle | made after the first |
| Bank, somebody nearer, banker Z-targeted | Adult's Wallet, next cycle the Giant's Wallet | not made |

- **The frame:** the ocarina was tried on each frame from 1 to 14 after the A press. Only frame 4 worked, for Koume and for Aroma.
- **The bank:** all that counts is who is nearer. With the banker 75 units away and the other person 81, the note was made. At 96 and 82 it was not.
  With Z held the banker still answered from 194 units away.

## Code trace

All in `src/`. "player" is `overlays/actors/ovl_player_actor/z_player.c`, "koume" is `ovl_En_Dnh/z_en_dnh.c`, "aroma" is `ovl_En_Al/z_en_al.c`,
"bank" is `ovl_En_Ginko_Man/z_en_ginko_man.c`.

1. Koume's script gives the heart piece (koume:184), asks for a forced talk (187) and sets `WEEKEVENTREG_26_40` only after it (190).
   Aroma: bottle at aroma:220, `WEEKEVENTREG_57_08` at 236.
2. When the item text has closed, `Player_Action_65` (player:17566) looks at the waiting talk. If it was offered with `PLAYER_IA_MINUS1`, Link goes
   straight into it. That is the protection. Scripts offer it with `PLAYER_IA_NONE` (`MsgEvent_Autotalk`, `code/z_msgevent.c`), so Link first turns idle.
3. On the next frame Link's item buttons are read first (`Player_ProcessItemButtons`, player:3797), and `Player_ActionHandler_0` (8095) takes out the
   ocarina before `Player_ActionHandler_Talk` (7978) gets its turn.
4. The Song of Soaring (`code/z_message.c`:5767-5807) or a new cycle (6011-6044) leaves the room. The script is gone and the mark was never set.
5. Through the door Koume runs her normal desk talk (koume:315-323), so you can pay for another ride.
   The prize only checks "best score beaten" (`func_80B76980`, `ovl_En_Tru_Mt/z_en_tru_mt.c`:337-351). Hearts are added without a limit (`code/z_parameter.c`:2570).
6. The banker gives "the wallet after the one you have" (bank:547) and notes it when his next talk starts (567-569). He offers that talk with
   `PLAYER_IA_MINUS1` (587), so he is protected. But the nearest offer replaces all others (`Actor_OfferTalkExchange`, `code/z_actor.c`:2059-2076).
   An ordinary offer from somebody nearer, on the 2nd frame after the A press, makes the test in point 2 fail.
7. The bank's "200 reached" mark (`WEEKEVENTREG_59_40`, bank:169-171) is cleared by the Song of Time, so the reward opens again.

## Every other reward with this order

I went through every talk script and every character that hands something over. Only rewards that could be worth a second copy are listed.
"Protected" means that Link is pulled into the next line without a free frame.

| Reward | When the game notes it | Verdict |
|---|---|---|
| Bank, 200 rupees: wallet (first cycle) | in the next line | protected, except when somebody stands nearer |
| Swordsman's School: heart piece | in the next line | protected; I know of nobody else in that room |
| Honey & Darling: heart piece | in the next line | the same, and it takes all three days |
| Bank, 5000 rupees: heart piece | on the A press that closes the text | safe |
| Oceanside Spider House: wallet | before the reward | safe |
| Both shooting galleries: quiver, heart piece | when Link takes it | safe |
| Bottles: Kotake, aliens, Goron race, beavers | when Link takes it, or before | safe |
| Heart pieces: Deku Playground, Postman, Keaton, mayor, dog race, jumping game, Evan, spirit house, seahorses, Rosa sisters, frog choir, beavers, gossip stones, toilet hand, postbox, Anju's grandmother, swamp photo contest, scrub in the field | when Link takes it, or before | safe |

- **Late, but worth nothing:** Kafei's Mask, Kamaro's Mask, Romani's Mask and the Pictograph Box. A second copy changes nothing.
- **Not covered:** chests and loose items, which have no talk. Rupee prizes I only skimmed.

## How sure this is

- **Known already?** Koume and the bank: not in our catalogue of about 300 glitches, and nothing turned up in web searches on 25 December 2026. Madame Aroma: players know
  a "Madame Aroma glitch" on the **Japanese** version, which never checks whether she already gave the bottle (The Cutting Room Floor, read as a search extract). The US version
  added the check; this way around it was not found. Endless heart pieces are also known from **chests**, with the Time Stop bottle trick (GameFAQs thread, 2009).
- **Made up in the native run** (not in the real game above): the room, the positions, one-line texts, the boat ride itself, Aroma's timetable
  and her letter, the amount typed at the bank, and the second person there.
- **By reading only:** after you soar away, Koume may still be flying over the swamp. Hitting her there should not give a prize.
- **For runners:** each extra heart piece costs a whole ride, so it only helps where hearts count. The Giant's Wallet is needed for anything above
  200 rupees, such as the All-Night Mask. I did not check any category's rules.
- **Rerun:** `leads/harness-reward-before-record/build.sh`, then `build/twice` with a scenario name. Output is in `results/` there.
