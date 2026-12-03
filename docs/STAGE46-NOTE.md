# UQM -> Atari STE: stage 46 note (3 Dec 2026)

Stage 46's full record is `docs/stages/STAGE-46.md` inside `uqm-ste-stage46.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage worked on the starbase screens and on what was left of the status panel's frame from the "Next" list. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 45's program.

## The starbase
- Going back into the outfit or the shipyard during one starbase stay is much quicker: a second outfit visit takes about 0.8 s instead of 1.6 s, a second shipyard visit about 0.6 s instead of 1.5 s. The game now keeps that screen's pictures (and their converted versions) until you depart.
- Only one screen's pictures are kept at a time (about 45-75 KB). Entering the other screen, talking to the commander, departing or loading a game frees them. If memory runs short they're dropped as well.
- The first shipyard visit after the outfit is about 0.1 s slower, because the outfit's pictures are freed at that point instead of when you leave the outfit.
- The rotating starbase on the menu is not kept. It would cost about 470 KB, which left the shipyard short of memory in a test and made it slower.
- Freeing memory is cheaper in general. The memory manager now searches from its last position in both directions, not only upwards. Each return to the starbase menu is about 0.1-0.2 s quicker, and every screen that releases a lot of pictures gains a little.

## The status panel's frame
- The thin lines and box edges of the frame around the screen are drawn with a faster loop, about a sixth less work for the frame.

## Worth a look in Steem
- Nothing should look different. Going back into the outfit or the shipyard during one visit should be quicker.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage46.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 45's: the stage-45 commits, then the stage-46 ones. If GitHub holds stage 45's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 45, copy everything except `.git` over your clone instead, then commit and push as usual.
