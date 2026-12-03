# UQM -> Atari STE: stage 45 note (3 Dec 2026)

Stage 45's full record is `docs/stages/STAGE-45.md` inside `uqm-ste-stage45.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage worked on two items from the "Next" list: the status panel on the right, which was redrawn in full at every big screen change, and the orbit entry. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 44's program.

## The status panel
At a system entry, at the start and end of a conversation and on the starbase screens, the game redraws the whole panel on the right: the flagship picture, modules, escort ships, names, landers and bays. That took about 0.14 s each time.
- The game now first works out what the redraw would draw, without drawing it. If that's the same as one of the last two full redraws, it puts those pixels straight back. The crew and fuel numbers and the date are still drawn every time. In the starbase session, 15 of the 21 full redraws come back this way.
- A redraw that does come back saves about 0.05 s. One that doesn't costs about 0.035 s more, for the check.
- When you leave the outfit screen, the flagship picture is no longer converted again for the normal colours (about 0.13 s). The game now keeps two older colour versions of a picture instead of one.

## Orbit entry
Entering orbit is about 0.13 s quicker in the scripted sessions:
- Setting up the rotating sphere (lighting and texture positions) takes about 0.07 s less: two loops are now in assembler.
- The direction of the sun's light is no longer worked out again when the location is the same as last time. Entering a moon's orbit uses its planet's location, so this helps there.

## Looked at and left
- Keeping the gradient behind the ship's name between redraws helped the outfit screen, but slowed a landing and a ship's load. It's left out.
- The first try at the status panel cache halved the largest free block of memory later in a session. The cause was the picture record growing by 4 bytes. Four of its flags are now single bytes, so the record keeps its old size and the memory picture is as before.

## Worth a look in Steem
- Nothing should look different. A system entry, conversations and the starbase screens should be a little quicker.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage45.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 44's: the stage-44 commits, then the stage-45 ones. If GitHub holds stage 44's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 44, copy everything except `.git` over your clone instead, then commit and push as usual.
