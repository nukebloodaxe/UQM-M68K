# UQM -> Atari STE: stage 50 note (5 Dec 2026)

Stage 50's full record is `docs/stages/STAGE-50.md` inside `uqm-ste-stage50.tgz`.

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK and SURF.PAK are unchanged. An older UQM.PAK still works, but the jump into hyperspace then takes as long as before.

## Your two open items
Both were fixed in stage 41 and were waiting for your Steem test, so I checked them myself in Hatari:
- **The intro's music to the last slide**: a new test switch (CAPEND.TST) records the last 32 seconds of sound before the program quits. Run over the whole intro, the music plays without a break to the very end. The last slide ends 108.6 s into the tune's second time round, and the music only stops because the intro stops it.
- **"Atari STE Options"**: it is on the setup menu with its description, and it is the heading of its own page.

Nothing more is needed from you on either. If you're in Steem anyway, a listen to the intro's end is still welcome.

## Is the main menu supposed to have music?
No, not with the 0.8.0 packages. The game asks for a tune called `music.mainmenu`, but neither the 0.8.0 content nor the 3DO music pack contains one, so the PC version's main menu is silent too. Without a tune, the menu goes back to the intro after 20 seconds instead of 120. Only the optional remix addon packs (not part of 0.8.0's downloads) add a main menu tune.

## Shorter waits
- **Arriving in a star system from hyperspace**: about 1.43 s down to 0.86 s. The ship, planet and sun pictures for the system view used to be thrown away whenever you left a system and loaded again at the next one. Now they are kept while you fly in hyperspace, and given up before an encounter or whenever memory runs short. Hyperspace still has about 600 KB free with them.
- **Jumping into hyperspace**: about 1.26 s down to 0.73 s. The flagship's hyperspace pictures now come ready-converted in UQM.PAK, as the battle ships' already did, and they are read as one bundle.
- **Every load a little quicker**: battle ships, aliens and the system view. Small pictures are now read straight from the disk buffer, without being copied out first. Four large ship animations (the Sa-Matra, the Shofixti's self-destruct, the Umgah's cone) are now read as a bundle rather than one file per frame.
- Over all 71 scripted sessions, the game spends about 138 s (0.7 %) less time working. Every session gives the same game state and the same screenshots as stage 49.

## Real hardware
A trace of every disk call in a hyperspace session found none made each frame. The pack is only read during loads. UQM.LOG still writes one line at a time, about 8 at the end of each conversation. **That one's your call:** I can buffer the log and write it in 2 KB pieces, which saves those disk writes, but the last few lines before a crash would then be lost.

## Worth a look in Steem
- Nothing should look different. Arriving in a system and jumping into hyperspace should feel noticeably quicker.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk, it's worth noting how arriving in a system, starting a conversation and entering an orbit feel.

## The repository
`UQM-M68K-stage50.tar.gz` is the repository folder, with `.git`. Its history carries on from stage 49's: the stage 49 commits, then the stage 50 ones. If GitHub holds stage 49's repository, a push from GitHub Desktop should go straight through. `origin` points at github.com/nukebloodaxe/UQM-M68K.

If you've committed anything yourself on top of stage 49, copy everything except `.git` over your clone instead, then commit and push as usual.
