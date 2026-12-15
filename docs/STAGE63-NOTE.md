# UQM -> Atari STE: stage 63 note (15 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## The late band splits in your Steem log
Your stage 62b log had late band splits away from the disk: 48 in the
first Commander conversation, 3 in the second, 24 at the melee menu.
Hatari never shows one. **Steem SSE now runs here** (its Linux build,
headless), and the first run reproduced your numbers: 32 in the probe's
talk, 114 in the Commander's, 38 at the main menu.

The game now notes what each late split interrupted. Every one was in
the C library's memory copy, which moves 44 bytes per instruction.
Nothing had interrupts switched off. One such instruction takes ~100
cycles, and ~100 cycles was all the band handler had to spare: it only
reached the video counter after line L-1 had already ended, so its whole
margin was the left border of the line it recolours. The Commander's
blinking lights (palette steps) mean more copying, so more hits.

The handler now does ~190 cycles less before it looks at the counter:
- Timer B's vector points straight at it.
- The previous split has already worked out the target and the colours.
- It no longer raises the interrupt mask to 7.

Results in Steem, same session:

| Where | Stage 62b | Stage 63 |
|---|---|---|
| Probe's conversation | 32 | 0 |
| Commander's conversation | 114 | 0 |
| Main menu | 38 | 0 |
| Melee menu run | 28 | 4 |

The 4 left come right after the test harness's own file opens on Steem's
GEMDOS drive, so they don't happen in normal play. A late split means a
band's edge one line lower for one frame, so on a real STE this may be
part of the "jittery picture".

## For you and the testers
If UQM.LOG still shows late splits, a new line comes with them: "bands:
late splits at ... interrupted (text offset / IPL ...)". Its numbers say
which code was running.

Steem here runs TOS 2.06 (Steem's own image). Your TOS 1.62 image halts
at reset in this Linux build, and I haven't found why.
