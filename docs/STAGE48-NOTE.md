# UQM -> Atari STE: stage 48 note (4 Dec 2026)

Stage 48's full record is `docs/stages/STAGE-48.md` inside `uqm-ste-stage48.tgz`.

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK and SURF.PAK are unchanged. An older UQM.PAK still works, but conversations then start as slowly as before.

This stage worked through the "Next" list: the conversation start and what was left of a subtitle page's cost. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 47's program.

## Conversations start sooner
- Every conversation used to convert each of the alien's pictures (the background and every animation frame) for the raster-band colours the first time it was shown. That took about 1.1 s of work at the start of a conversation and more as new frames appeared.
- UQM.PAK now holds those pictures already converted, about 1.5 MB more. The STE checks every colour it would have used against the file and reads the picture straight into place. If anything differs, it converts the picture the old way, so the result is always the same.
- From the start of a conversation to its third talking frame: the Ur-Quan probe takes 1.56 s (was 2.57), Hayes 1.40 s (was 1.99). Aliens with many frames (the Arilou, the Orz, the VUX) gain the most.

## Subtitles
- Each new subtitle page holds the alien's animation about a fifth less than in stage 47.
- The outline ("trace") and the letters are now drawn as one picture per line. The letters reuse the outline's mask instead of going glyph by glyph a second time.
- Line breaking no longer measures the whole line again after every word.
- A font's letters are now loaded into a single block with the font, which makes a conversation's font quicker to load.

## Worth a look in Steem
- Nothing should look different. A conversation should start sooner, and subtitle pages should interrupt the alien's animation for less time.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk: a conversation's pictures now come from the disk the first time each is shown, the background being about 14 KB. How a conversation's start feels there is worth a note.

## The repository
`UQM-M68K-stage48.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 47's: the stage 47 commits, then the stage 48 ones. If GitHub holds stage 47's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 47, copy everything except `.git` over your clone instead, then commit and push as usual.
