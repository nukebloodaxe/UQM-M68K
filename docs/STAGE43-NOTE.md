# UQM -> Atari STE: stage 43 note (2 Dec 2026)

Stage 43's full record is `docs/stages/STAGE-43.md` inside `uqm-ste-stage43.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage went through the speed items on the "Next" list again and took a fresh profile of the screens a player sees most. Apart from the shield picture (below), nothing should look or play differently: every scripted session gives the same game state and the same screenshots as stage 42's program.

## Quicker screen changes
- **Fades.** Every fade worked out the 16 colours with slow library multiplications and divisions, about 7 ms of work per step. A fade step now takes about a fifth of that. Arriving in a solar system from hyperspace spent a quarter of a second on this alone.
- **The solar system's orbits.** The orbit rings were drawn a few points per call, with the call's set-up costing more than the points. A whole ring now goes in one call.
- Together, arriving in a solar system is about 18 % quicker (1.70 s down to 1.40 s of work).

## Elsewhere
- **Conversation start.** A conversation's lines used to be copied one by one into their own memory blocks, about 470 for Commander Hayes. They now stay where they were read. Hayes' start is about 0.1 s shorter.
- **A ship's load** is about 7 % shorter. Small images now take one memory block instead of two or three.

## The shield around a planet
The slave shield (the Chmmr's world at Procyon, for example) is drawn over the planet again, the way the PC draws it. Early on in the port the BLiTTER seemed to damage the planet when the shield went on top, so the shield was drawn first. That damage no longer happens. The BLiTTER and the CPU now give the same picture, and the shield's inner rim shows over the planet's edge as on the PC.

## Looked at and left
- **The last battle.** Most of its frame is the BLiTTER drawing the big ships, which is the chip's own speed.
- **The outfit and shipyard screens.** Their time is spread thinly, with nothing big to take out.
- A faster memory allocator was tried and left switched off. It saved little and broke the free memory into smaller pieces.

## Worth a look in Steem
- Moving into and out of solar systems, conversations and the starbase should feel a little quicker.
- Orbit a shielded world: the shield's rim should sit over the planet's edge.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage43.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 42's: the stage-42 commits, then the stage-43 ones. If GitHub holds stage 42's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 42, copy everything except `.git` over your clone instead, then commit and push as usual.
