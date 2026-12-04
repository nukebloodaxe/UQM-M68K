# UQM -> Atari STE: stage 49 note (5 Dec 2026)

Stage 49's full record is `docs/stages/STAGE-49.md` inside `uqm-ste-stage49.tgz`.

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK and SURF.PAK are unchanged. An older UQM.PAK still works, but orbits then take as long as before.

This stage started on the first item of the "Next" list, the wait before an orbit's fly-in, and then took what the profiles showed along the way. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 48's program.

## Orbits start sooner
- Entering orbit used to work out, every time, two things that depend only on the world's map: the orbit view's own colours, and the shade table that lights the sphere. The second one meant 160 to 320 colour searches. On a gas giant the two together took about 1.1 s.
- UQM.PAK now holds both for every world, about 3.6 MB more. They were made on the PC by the STE's own code, from a list of every world's map colours that the Linux build of the original game produced. The STE takes a world's entry only when its colours and how much of the map each one covers match the entry exactly. If anything differs (Earth, say), it works them out as before.
- The map's dithered drawing (the scan map) also takes its colour pairs from the same entry.
- From arrival to the rotating planet, before the fly-in: a gas giant or a varied world about 0.9 to 1.1 s quicker, a small rocky moon about 0.25 s quicker.

## Loading in general
- Each picture of an animation is listed in a small text file. That list is now read by assembler where it lies, instead of each line being copied out and read in C. Every load of a picture set gains a little from this (entering a star system or starting a conversation: a few hundredths of a second).

## More memory
- 56 KB more free memory at start (2239 KB instead of 2183 KB). Most of it was buffers for an error box that the STE never shows, and the orbit palette's working space, which now only exists while it is needed.

## Real hardware
- The test switch files (*.TST) are now looked up once at start. Before, the game asked GEMDOS for them again and again, and in a planet's inner system it asked for three of them on every frame of flight. In Hatari that cost little, but on a real hard disk every check means a directory search, so flying around a planet's moons should be smoother on a real STE now.

## Worth a look in Steem
- Nothing should look different. An orbit should start sooner, most of all around gas giants and colourful worlds.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk, it's worth a note on how an orbit entry and a conversation's start feel.

## The repository
`UQM-M68K-stage49.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 48's: the stage 48 commits, then the stage 49 ones. If GitHub holds stage 48's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 48, copy everything except `.git` over your clone instead, then commit and push as usual.
