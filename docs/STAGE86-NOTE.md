# UQM -> Atari STE: stage 86 note (22 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

## Conversations
- **Subtitles:** the next page is drawn in small steps while you read the
  one before it. The alien no longer stops at every page.
- **Start:** speech plays after its first 8 KB is read, not after all of
  it. The music's preparation is spread over its first seconds.
- **End:** with Music = Pack the solar system's graphics stay in memory
  through a talk, so the screen after it comes back in half the time.

## In a model of DharkStar's STE
| | stage 85 | stage 86 |
|---|---|---|
| Pack: pauses over 0.2 s in two talks | 10.8 s | 2.5 s |
| Pack: the start of the Commander's talk | 2.7 s | 1.9 s |
| Pack: the freeze after a talk | 2.0 s | 1.05 s |
| Modules: pauses over 0.2 s in two talks | 11.0 s | 8.1 s |
| Modules 6 kHz: the same | 9.9 s | 3.8 s |

Modules gain least: mixing still takes ~29 % of the CPU. His STE has not
run this build, nor stage 84 or 85.

## What to look for
1. Does the alien keep moving when the subtitles change?
2. Speech from its first word, and no gap or click in the first seconds.
3. Rewinding and winding on through a talk.
4. Leaving a talk: into the solar system, and into a battle.
5. The UQM.LOG, please.

If something looks or sounds wrong, an empty file next to UQM.PRG turns one
part off: NOSUBPRE.TST (subtitles), HOLDSYNC.TST (speech), MODEAGER.TST
(modules), NOIPTALK.TST (after a talk).
