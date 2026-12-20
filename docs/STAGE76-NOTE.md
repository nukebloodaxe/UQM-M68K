# UQM -> Atari STE: stage 76 note (20 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## Conversations, rewritten in assembler where gcc was slow
The conversation screen's busiest code was measured frame by frame and
the worst of gcc's output replaced:
- The alien's animation frames under the subtitle are now drawn straight
  onto the screen around the text (the text is never touched), instead
  of being put together in a work copy and copied back.
- The subtitle is no longer drawn again after every animation step that
  passed under it, when that step left it whole.
- The alien's frames are drawn by tighter assembler loops.
- gcc's multiply and divide helpers are new assembler versions for the
  whole game (the same results, quicker), and the clock and the speech
  slider no longer call gcc's slow divide routines.
- The music module player (Setup -> Audio -> Music = Modules / Mod 6 kHz)
  mixes two channels at a time: the same sound, less CPU.

In Hatari at 8 MHz, a conversation frame:
- Music Pack (default): 40.9 -> 32.6 ms (it now keeps the animation's
  pace with time to spare).
- Music Modules: 89.2 -> 60.4 ms.
- Mod 6 kHz: 69.4 -> 45.4 ms.

Modules in conversations were too slow at stage 73; they should now be
much more usable - worth a try.

## What to look for
1. Conversations look exactly as before (the Ur-Quan probe's subtitle
   stays whole while the eyes move), only smoother.
2. In UQM.LOG: **"comm: N stamps composed with the subtitle (M of them
   under it by its mask)"** - M should be close to N.
3. If anything in a conversation ever looks wrong, an empty file next to
   UQM.PRG switches each part back: NOSUBMSK.TST (the old way of drawing
   under the subtitle), NOSUBSKP.TST, NOALBLIT.TST, NOMODPR.TST - say
   which one fixes it.
