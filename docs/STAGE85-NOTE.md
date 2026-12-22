# UQM -> Atari STE: stage 85 note (22 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

## What DharkStar's two logs showed
- **Stutters:** in stage 83 the bottom of the title, menu and intro kept
  disappearing: in one stretch it was there in only 2 % of the frames.
  Stage 84 fixed that fault; he has not run it yet.
- **Frozen frames:** in conversations with Modules, mixing the music took
  34 % of the CPU and the raster colours ~31 %. The game had about a
  quarter left.
- **One disk read in each run never ended.** Anything that wanted the disk
  next stood still for up to 2 seconds.

## What changed
- The raster colours need far less CPU (timed, not waited for).
- The slow "safe" way of drawing them runs only while the disk is moving
  data, not for half a second after.
- The module mixer makes way when a new subtitle page is drawn.
- MODULES.PAK is read by the game's own fast reads.
- A sound read that never ends is given up after 0.6 s and read another way.

## The result, in a model of his machine
| Conversations, Modules | stage 83 | stage 85 |
|---|---|---|
| time a frame | 114 ms | 67 ms |
| pauses over 0.2 s, in total | 42.5 s | 10.3 s |

Modules 6 kHz: 89 -> 55 ms a frame. The model matches his log closely, but
his STE has not run this build.

## What to look for
1. Conversations with Modules and Modules 6 kHz: does the alien keep
   moving, are the colours steady?
2. The bottom of the title, menu and intro.
3. If colours flicker in conversations: an empty file NOLEANB.TST next to
   UQM.PRG draws them the old way. If the music stutters: MODEAGER.TST.
4. Music = Pack takes the least CPU of all (38 ms a frame in the model).
5. The UQM.LOG, please, whatever happens.
