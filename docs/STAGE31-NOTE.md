# UQM -> Atari STE: stage 31 note (19 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage31.tgz` ("Stage 31" in Status and its own section).

## Done
1. **The repository, ready for github.com/nukebloodaxe/UQM-M68K.**
   - Every commit in the port's history is now yours: author and committer are Nuke Bloodaxe <nuke_bloodaxe@nuke-bloodaxe.org>, with Claude as co-author in the message (as in IronSeed-M68K). New commits are made the same way.
   - GPL notices: the port's own files say "Copyright (C) 2026 Nuke Bloodaxe" under GPL v2 or later (UQM's licence; Iron Seed was v3 because ironseed_fpc is). The 90 UQM files the port changed now start with a line saying so, above their original copyright lines. The program itself is unchanged by this, byte for byte.
   - `UQM-M68K.bundle` in the tar is the finished repository: `git clone UQM-M68K.bundle UQM-M68K`, then add your GitHub remote and push `master` (and `oracle` if you want the test build's branch). It has the same layout as the working folder, a README in the style of Iron Seed's, and UQM's COPYING. The packs (UQM.PAK, music, speech, surfaces) are not in it: they come from UQM's content, so they are better as release downloads. `tools/mkrepo.sh` rebuilds it.
2. **Faster start-up.** The sigil now appears about 0.3 s after launch; before, the screen stayed black for about 1.8 s. UQM's splash comes about 1.2 s sooner (about 5.8 s after launch instead of 7.0).
   - The self-tests that check assembler code against C code now run only in test runs. They can't come out differently on a real machine.
   - The BLiTTER self-test still runs every time (on real machines it matters), but now while the sigil turns.
3. **Conversations start a little sooner.** The alien's picture is converted about 0.14 s faster (Hayes' first frame: 1.16 s, down from 1.30 s): opaque pictures skip the transparency work.
4. **Nineteen new test sessions, all matching the PC original exactly.** Four story sessions:
   - `t_vault`: the Syreen vault. A landing gives its report. Then, with the shuttle on board, a second landing: the lander is called back and the vault opens.
   - `t_utwig`: the repaired Ultron brought to the Utwig.
   - `t_supox`: the broken Ultron shown to the Supox.
   - `t_pet`: the Talking Pet, with the Umgah turned into zombie blobbies: two conversations and two fights.
   - Twelve homeworld visits (`t_hw_*`): the Pkunk, Yehat, VUX, Mycon, Druuge, Ilwrath, Spathi, Zoq-Fot-Pik, Thraddash, Slylandro and Orz, each with its conversation, and the Syreen's empty homeworld.
   - Three landings on the Mycon egg-case worlds (`t_land_egg*`); one system has guards, fought and won by cheat.
   - Screenshots, PC above and STE below: `eval/stage31_vault_pet.png`. The comm picture is scrambled only in the test screenshots, which can't show raster bands (as in stage 30).
5. **Hyperspace: measured again, left as it is.** I tried drawing the star sprites in fewer BLiTTER passes. The pictures were identical, but there was no gain: the BLiTTER's time goes on moving the words, not on setting up passes. That's undone.

## Checks
- On the final build, all 51 sessions match the PC original exactly. There are no out-of-memory lines, and no frame lost its bottom border.
- The repository builds: a clone of the bundle gives the same UQM.PRG.
- Super Melee is unchanged: 36.4 fps, the same state hashes.

## For David
1. In Steem: start the game and watch the start-up. The sigil should appear almost at once, with no black pause before it, then UQM's splash.
2. When you're ready, push the repository from the bundle.

## Open, in order
1. The Ultron's story in one session: on the way out of the Utwig system, a group of their ships meets the flagship. A session that deals with them would join t_utwig and t_supox into one.
2. Orbit entry (about 3.0-3.5 s) and conversation start (about 1.65-1.85 s).
3. Hyperspace (about 17 fps): only fewer or smaller blits would help now, e.g. the tiniest stars plotted as single pixels.
4. The last battle (about 13.7 fps); more sessions: the Aqua Helix, the Shofixti maidens and the Taalo protector (each has guards or a conversation on the way in), the shipyard's ship spin, Super Melee's team editor.

(Only UQM.PRG changed this stage; UQM.PAK is the same as stage 30's. The tar leaves out port/obj, so the first `port/build.sh` compiles everything, about 10 minutes.)
