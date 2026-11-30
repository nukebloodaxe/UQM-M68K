# UQM -> Atari STE: stage 37 note (25 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage37.tgz` ("Stage 37" in Status and its own section).

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged from stage 36.

This stage was a bug-hunting sweep through every scripted session, plus three speed-ups. No game bugs turned up. One display timing blip did, in the credits (see below).

## What got faster
All times are from Hatari on an emulated 8 MHz STE, stage 36 → stage 37.

| Where | Before | Now |
|---|---|---|
| A lander frame (t_lander, Luna) | 56.8 ms | 53.4 ms (about 6% more frames) |
| Opening the Starmap from an orbit (16000 fuel) | 1.59 s | 1.32 s |
| Small pictures drawn outside battles and the lander's window (Starmap stars, the scan map, menus) | ~10.5k cycles each | ~8.5k |

1. **The lander's cursor on the scan map.** The scan map was being drawn again every frame because the cursor was redrawn on top of itself. Now the cursor is only drawn when it moves or when something has drawn over it.
2. **A shorter path for small pictures drawn straight to the screen** outside the battle and lander windows. It uses the same clipping, conversion and blit as before, minus the general-purpose layers.
3. **The Starmap's fuel-range circle.** Its rows that fall outside the map are no longer drawn one by one. With a lot of fuel the circle is much bigger than the screen.

## Checks
- **All 31 regular test sessions match the PC original exactly**, plus 32 more (s11 to s16, the victory and genocide endings, the 12 homeworld visits, the story landings, the Shofixti, Devices, Ultron, Utwig, Supox, Talking Pet and races sessions). t_setup has no PC counterpart, and its screenshot matches stage 36's.
- **228 screenshots from 44 of those sessions are pixel-identical to stage 36's**, the lander's surface included. The other sessions had no stage 36 run to compare against.
- Super Melee is unchanged: 36.4 fps and the same state hashes.
- Every frame of the bottom border opened in every session except one frame of s12 (below). There are no out-of-memory lines.
- Each speed-up has a test file that switches it off (CURALWAYS.TST, NOLEANSTAMP.TST, NOOVALCLIP.TST), and with those the old timings come back.

## Found while bug-hunting
- **s12_victory (the whole ending: the last battle won, the outtakes, the credits)**: on the stage 36 build, one frame in the credits had its bottom-border switch land late, about 116 bytes after where it normally lands. That one frame's bottom 40 lines may flicker. s12 last showed no late switches in stage 26. On stage 37 the same session had no late switches in 107,539 frames, so it looks like a rare timing race, not something broken. It looks like a bus hold-up inside the border handler (it is not a missed timer). See HANDOFF "Known issues" 0c.
- Nothing else: all 63 sessions match the PC game logic, step for step.

## For David
1. Copy UQM.PRG.
2. Land on Luna and fly around: it should feel a little quicker, and the cursor on the scan map should still follow the lander.
3. In orbit, open the Starmap: it should open sooner, with the same picture.
4. If you watch the full ending, keep an eye on the bottom of the screen during the credits for a one-frame flicker.

## Tried and dropped
- Giving a cached picture's conversion a second life when the palette changes but its pens stay the same. The status panel's flagship picture gets different pens under the orbit palette, so nothing was saved.
- Remembering more palettes for the conversion caches. The Starmap round trip doesn't go through a third palette, so this didn't help either.
