# UQM -> Atari STE: stage 38 note (26 Nov 2026)

The handoff is now split (see below). Stage 38's own record is `docs/stages/STAGE-38.md` inside `uqm-ste-stage38.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged from stage 36.

In Steem nothing should look or feel different this time. Most of this stage is for real hardware.

## The handoff, split
- `HANDOFF.md` is the part to read first: decisions, where things stand, the stage index, how to run and build, the hard-won facts and the known issues. It is 40 KB now (it was 355 KB).
- `docs/stages/STAGE-01.md` to `STAGE-38.md` hold each stage's full record, word for word.
- `docs/TOOLS.md` holds the folder layout and the tools.

## Hard disk reads on a real STE
Iron Seed's hardware checker ran on two real machines. It showed that while a hard disk read runs, the disk driver holds off interrupts for up to about 5 scan lines at a time. UQM's bottom border has only about 2.7 lines to spare. The music (and speech) stream reads 4 KB from the disk every third of a second, at any moment. So on a real STE with a hard disk, the bottom 40 lines (part of the battle arena) would probably have gone black for a frame several times a second. Hatari and Steem can never show this, because their hard drives answer instantly.

What changed:
- **Every disk read is now timed.** On a drive that's fast enough (Hatari, Steem) nothing else changes.
- **On a slow drive, the stream reads wait for a safe moment.** That's a point in the frame where the read can finish before the next bottom-border switch and colour-band change. Loading reads wait the same way. If the music buffer runs down to half, the read goes ahead anyway, so the sound never gaps.
- **A test switch, SLOWHD.TST, makes Hatari behave like that real STE's disk.** Over the same 4000 frames of Super Melee, frames that lost their bottom border went from **116 to 8**. In conversations they went from **47 to 1**. The trade-off: during conversations a few more colour bands change a little late, because the reads now sit just after the border. A late band is far less visible than a black bottom strip.

**If anyone runs it on a real STE with a hard disk**, UQM.LOG now ends with two `disk:` lines. They give the slowest read and how slow the disk is compared with the measured STE (1.00 means the same speed). They also say how often reads had to wait. The `border:` and `bands:` lines say whether any frame lost its border. That log would tell us a lot.

## Checked
- **Three new scripted sessions match the PC original exactly:**
  - **t_guards**: the Sa-Matra's Ur-Quan guard fleet (14 Dreadnoughts), their talk, a real battle, and the flagship lost.
  - **t_guards2**: the guards beaten by cheat on the way in, the Kohr-Ah at the Sa-Matra, then a real battle against 14 Kohr-Ah Marauders.
  - **t_ships**: Super Melee with the five ship types the default teams leave out.
- **Between s02 and t_ships, all 25 ship types have now flown in sessions that match the original.**
- All 63 earlier sessions were run again and still match the original. 120 screenshots from 15 of them are pixel-identical to stage 37's, and Super Melee is unchanged (36.4 fps, the same state hashes). Details are at the end of `docs/stages/STAGE-38.md`.

## Small speed-ups
- Leaving an orbit is about 0.13 s quicker: the status panel's ship picture keeps its normal-colour version while you're in orbit.
- The first seconds of hyperspace are slightly quicker, because small pictures are converted in one step.

## Tried and dropped
- Smaller disk reads while the colour bands show. That made four times as many reads and came out worse.
- A change to how the colour bands catch up after a late interrupt. Under the simulated slow disk it made the bottom-border timer fire far too early more often, so I reverted it. Instead, the border handler now notices when it has been called too early in the right screen and simply waits for the right line. Without that check, such a frame lost its border.
