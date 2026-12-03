# UQM -> Atari STE: stage 47 note (4 Dec 2026)

Stage 47's full record is `docs/stages/STAGE-47.md` inside `uqm-ste-stage47.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged.

This stage worked through the "Next" list: the starbase's menu, how resources are loaded, and a cost turned up on the way, the subtitles in conversations. Nothing should look or play differently. Every scripted session gives the same game state and the same screenshots as stage 46's program.

## Conversations
- Each new subtitle page used to hold the alien's animation for 0.3-0.5 s while the text was drawn. Now it's 0.2-0.4 s, about a third less. A conversation has dozens of these pages, so this is the change you're most likely to notice.
- The work behind it: the subtitle's see-through version is rebuilt in assembler, and only for the rows the text uses. The outline ("trace") and letter masks are made in assembler too, and the outline pass no longer measures the line twice.
- The alien's animation frames are a little cheaper to prepare the first time they're shown.

## The starbase
- Each return to the starbase's menu (from the outfit or the shipyard) is about 0.19 s quicker. The 33 frames of the rotating station are now read straight into place instead of into a buffer and then copied. The outfit's first visit is about 0.15 s quicker for the same reason.

## Loading in general
- Pictures that the pack already holds in the STE's planar format are read straight into their final memory, and that memory is no longer cleared first.

## Worth a look in Steem
- Nothing should look different. Subtitle pages in a conversation should interrupt the alien's animation for less time. The starbase menu should come back a little faster.
- Still open from stage 41: the intro's music to the last slide, and "Atari STE Options" in Setup.
- Still open from stage 40: the 60 Hz picture.

## The repository
`UQM-M68K-stage47.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 46's: the stage-46 commits, then the stage-47 ones. If GitHub holds stage 46's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 46, copy everything except `.git` over your clone instead, then commit and push as usual.
