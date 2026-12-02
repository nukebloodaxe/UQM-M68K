# UQM -> Atari STE: stage 44 note (2 Dec 2026)

Stage 44's full record is `docs/stages/STAGE-44.md` inside `uqm-ste-stage44.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage worked on the orbit entry (the first item on the "Next" list) and, on the way, found a slow spot in loading and saving games. Nothing should look or play differently: every scripted session gives the same game state and the same screenshots as stage 43's program.

## Quicker orbit entry
Entering orbit spends about three seconds working out the planet before the fly-in starts. About 0.3 s of that is gone:
- **The orbit's palette.** The step that moves some pens to the planet's colours did its distance sums with slow library multiplications. It now looks them up in small tables.
- **The map at the bottom of the screen.** The dithered map's colour pairs were worked out for all 128 colours of the planet's palette. A map uses only 19 to 96 of them, and now only those are worked out.
- **Smaller pieces.** The colour-pair search is shared in assembler with the sphere's shading, and the sphere's texture set-up checks its bounds once per row instead of once per pixel.

## Loading and saving games
The game reads and writes its save files one byte at a time, and on the STE each byte was its own disk call to TOS, about 2,200 calls for one load. Hatari answers those calls instantly, so the problem never showed up in testing there. On a real hard disk each call goes through TOS and the disk driver, so it can add real time.
- Save files, UQM.CFG and the team files now go through a 2 KB buffer, so it takes one disk call for every 2 KB.
- The cost of reading a byte inside the program is also smaller, and the list of save slots no longer builds file names the slow way.
- In Hatari, a load is about 0.65 s shorter (4.0 s down to 3.35 s of work). On a real disk it should gain more.
- The save files written are byte-for-byte the same as before.

## Looked at and left
- The colour-pair search behind the sphere's shading (about 0.7 s of an orbit entry). Two shortcuts were tried, and neither gained enough to keep.
- The status panel on the right is redrawn in full at every big screen change: about 0.25 s each time, and 0.45 s at the outfit screen. That's next on the list.

## Worth a look in Steem
- Entering orbit should be a little quicker.
- Loading and saving games should be quicker, and more so if you try it on a real machine with a hard disk.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage44.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 43's: the stage-43 commits, then the stage-44 ones. If GitHub holds stage 43's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 43, copy everything except `.git` over your clone instead, then commit and push as usual.
