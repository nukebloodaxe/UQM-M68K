# UQM -> Atari STE: stage 42 note (1 Dec 2026)

Stage 42's full record is `docs/stages/STAGE-42.md` inside `uqm-ste-stage42.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage worked through the speed items on the "Next" list. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 41's program.

## Hyperspace: about 13 % less work a frame
- **The star field.** In battle, the background stars stay where they are and each layer keeps a scroll offset; only the stars on screen get placed. Hyperspace didn't do this: it moved all 180 stars every frame. Now it does, with one addition: in hyperspace each star twinkles with its own frame, so each one is drawn with that frame.
- **The stars' pre-shifted copies.** Small sprites have ready-shifted copies that draw about 4-5 times faster than the BLiTTER's eight passes. The 240 KB pool for those copies was found full of copies from the menus by the time hyperspace started, so hyperspace's stars got none. Now a full pool gives up copies from earlier screens.
- By the cycles, that takes hyperspace from about 17 to about 19 fps. Hyperspace paces on the real clock, so on the STE this means fewer frames left out rather than faster travel.

## Elsewhere
- **Conversation start** (Hayes): 1.95 s down to 1.84 s. The alien's background no longer copies each row byte by byte first. The compiler had also turned 40 of the fast 16-bit multiplications back into slow library calls, and those now stay single instructions.
- **A ship's load** is about 6 % shorter (the benchmark's two ships: 820 / 800 ms down to 770 / 754 ms). A colour check ran once per image with the same answer every time (about 170 images a ship); it now reuses the answer. `calloc` also lost a slow multiply.
- **Super Melee**: the benchmarks are a little faster (36.4 / 38.6 / 38.1 / 36.6 / 31.7 fps), and the slowest second of the heaviest fights improved most (21.1 to 23.4 fps). The game-state hashes are unchanged.
- **The last battle**: 83 to 81 ms of work a frame.

## Looked at and left
- **The lander.** The surface copy runs at the BLiTTER's copy rate already.
- **The conversation's chunky-to-planar conversion.** It is near what a table method can do.

## Worth a look in Steem
- Hyperspace: it should feel a little smoother.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage42.tar.gz` is the repository folder, with `.git`, and replaces the bundle. Its history carries on from stage 41's: the stage-41 commits, then the stage-42 ones. If GitHub holds stage 41's repository, a push from GitHub Desktop should go straight through without a force push. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 41 (a README edit, say), copy everything except `.git` over your clone instead, then commit and push as usual.
