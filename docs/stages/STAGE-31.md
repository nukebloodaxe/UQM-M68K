# Stage 31

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 31 (19 Nov 2026): the repository made ready, start-up ~1.2 s
  shorter, 19 more sessions (51 in all).** David's requests first, then the open list.
  1. **Repository for github.com/nukebloodaxe/UQM-M68K** (as IronSeed-M68K):
     * **Commits:** port/'s whole history (master, oracle, lms-c) rewritten
       so every commit's author and committer is **Nuke Bloodaxe
       <nuke_bloodaxe@nuke-bloodaxe.org>**, Claude as co-author in the
       message (`Co-Authored-By:` - the earlier sessions' trailers kept,
       one added where there was none); the pristine import's message
       names UQM 0.8.0. port/.git's config: that name and e-mail, commit
       signing off (the session's key is Claude's, not David's). **New
       commits: the same author** (git config in port/ and the oracle
       tree) and the co-author trailer.
     * **GPL notices** (tools/gplhdr.py; `--check` lists what lacks one):
       the port's own files (port/src/atari, uqm/autoplay.[ch], build.sh,
       triage.sh, tools/, tc/'s scripts and header shims) carry "UQM-M68K -
       The Ur-Quan Masters for the Atari STE / Copyright (C) 2026 Nuke
       Bloodaxe" + GPL v2-or-later (UQM's licence; Iron Seed's v3 came
       from ironseed_fpc); the 90 UQM files the port changed have one
       first line "Atari STE port (UQM-M68K): changed 2026 by Nuke
       Bloodaxe; see the git history." above their own copyright lines
       (GPL v2 2a). Generated sources get theirs from mklut.py,
       mkplantab.py, mklsurf.py. The oracle branch the same. The PRG was
       byte-identical before and after (but the build date).
     * **tools/mkrepo.sh OUTDIR**: the repository as a fresh git repo laid
       out as the working folder - port/ (its history moved under port/,
       master and oracle), tools/, tc/ (no build output), assets/, eval/,
       docs/ (HANDOFF, stage notes, evaluation), README.md (from
       README-REPO.md here), COPYING (UQM's GPL v2), .gitignore. 167 + 39
       commits, one author, 26 MB. Packs stay out (content-derived, big:
       release assets). The tar has it as `UQM-M68K.bundle` (`git clone
       UQM-M68K.bundle UQM-M68K`, then add the GitHub remote and push).
  2. **Start-up** (Hatari, player run: no *.TST, no AUTOPLAY.TXT): the
     sigil now starts at ~0.34 s (was ~1.84 s: a black screen) and UQM's
     splash comes ~1.2 s sooner (~5.8 s from launch, was ~7.0):
     * the CPU-only self-tests (c2p, memcmp, square_root, the aligned
       blit, the sound mixer: ~1.2 s) run in development runs only
       (amain.c `atari_dev_run`: a *.TST or AUTOPLAY.TXT - the same test
       that hides the sigil). They check assembler against C references;
       nothing a real machine could change.
     * the BLiTTER's self-test (~0.8 s; on real machines it matters)
       moved from TFB_InitGraphics to `atari_blitter_init` (agfx.c),
       called by starcon.c right after atari_sigil_start: it runs while
       the sigil turns (the kernel then loads within the sigil's 4.6 s
       anyway). Until then atari_blitter = 0 (the CPU draws the same
       pixels). "heap at kernel loaded" 1329 KB as before.
  3. **New sessions, all IDENTICAL to the oracle:** **t_vault** (the
     Syreen vault on Epsilon Camelopardalis I's moon: a landing with its
     report; with the shuttle on board, out of orbit and back, a second
     landing - the lander recalled, the vault unlocked), **t_utwig** (the
     Ultron made whole, to the Utwig homeworld: the encounter, their
     conversation), **t_supox** (the broken Ultron at the Supox
     homeworld), **t_pet** (the Umgah as zombie blobbies: the Talking
     Pet's conversation, two fights won by cheat, its second
     conversation). Autoplay: `ipgo N MAX direct` (no steering around
     other bodies: the vault's moon is close to its planet and the push
     around the planet kept the ship circling), `cheat gs
     UMGAH_ZOMBIE_BLOBBIES`. Both builds. tools/autoplay/batch.sh PRG
     NAME... runs sessions one line each (the oracle side cached).
     **And 15 more**, from two generators: **t_hw_RACE** (mkhw.sh: a
     homeworld visit - orbit, the encounter's Converse, their conversation
     with goodbye at each turn) for the Pkunk, Yehat, VUX, Mycon, Druuge,
     Ilwrath, Spathi (Spathiwa, a moon), Zoq-Fot-Pik, Thraddash, Slylandro
     (planet 3, no encounter menu), Orz, and the Syreen's empty homeworld
     (orbit only); **t_land_egg0/1/2** (mkland.sh: orbit, autoscan, a
     landing - the Mycon egg-case worlds; egg 2's system has guards: the
     "fight" option attacks them, won by cheat). All IDENTICAL.
  4. **Conversation start**: cb_planar (the alien's banded picture) takes
     c2p_row_op for an opaque frame (no mask lane: its mask is all ones)
     and looks at a band's used indices four at a time. Hayes' first frame
     1295 -> 1155 ms (t_comm tprof); t_comm's 9 shots identical.
     NOCBOP.TST = as before.
  5. **Hyperspace, measured again and left**: the star stamps (24 a frame
     through the BLiTTER, ~3.3k cycles each) were drawn as one pass per
     destination group over all 4 planes for sources one group wide (2-4
     passes instead of 8; checked against the general path at start-up).
     Pixel-identical, ~80% of the stamps took it - and the BLiTTER time
     stayed the same (2.94M cycles either way): the cost is the bus
     transfer per word, not the passes. Reverted. See "Stage 31".
  **Checks (final build): 51 sessions IDENTICAL to the oracle**, border
  "0 late" in every run, no "out of memory". Melee unchanged: dbench 36.4
  fps, the same state hashes. Details: "Stage 31".

## Details: Stage 31 (the repository, start-up, t_vault / t_utwig / t_supox / t_pet, hyperspace measured)
- **Authorship** (David: the repository goes to github.com/nukebloodaxe as
  UQM-M68K; commits and GPL lines for him, as IronSeed-M68K): `git
  filter-branch --env-filter` (author + committer = Nuke Bloodaxe
  <nuke_bloodaxe@nuke-bloodaxe.org>) `--msg-filter` (a `Co-Authored-By:
  Claude <noreply@anthropic.com>` trailer where the message had none) over
  `--all`; refs/original dropped, gc. **The oracle worktree's link broke**
  (the port folder was replaced by a copy in between): its `.git` file must
  name `port/.git/worktrees/<name>` - fixed by hand (`git worktree repair`
  could not). port/.git/config and the oracle tree's: user.name / email =
  Nuke Bloodaxe, commit.gpgsign false.
- **tools/gplhdr.py ROOT [--check]**: the notices (see Status). It reads
  which files the port added (A) or changed (M) from `git diff
  --name-status <root commit> master`, so a new atari/ file is found by
  `--check`. tools/hostcheck's *_orig.inc are UQM's code: left alone.
  tc/cmini is libcmini (LGPL, LICENSE.txt): left alone.
- **tools/mkrepo.sh OUTDIR [SRC_TGZ]**: clone of port/, `filter-branch
  --index-filter` (every path prefixed `port/`, master and oracle), the
  other folders copied by tar (no __pycache__, *.log, tc/build, tc/lib,
  *.o), README-REPO.md -> README.md, COPYING from the source tgz, one
  commit. The oracle branch is under port/ there too (build-oracle.sh
  expects the branch at the worktree's root: in the exported repo use
  `git worktree add T oracle` and build in T/port - not needed for
  playing).
- **Start-up** (agfx.c TFB_InitGraphics, amain.c `atari_dev_run`,
  asnd_dma.c asnd_init, agfx.c `atari_blitter_init`, starcon.c): player
  run UQM.LOG: "self-tests (5 ms ticks): blitter ..." is gone from the
  init, "blitter: on (self-test 0 bad)" + "blitter self-test: N ticks"
  come after "sigil: 60 frames"; "heap at kernel loaded ... (t 5.26 s)"
  (was 6.10), "sigil: shown 273 VBLs (246 while the kernel loaded)" (was
  257 / 213: the kernel now finishes inside the sigil's minimum, which
  then decides). In development runs (any *.TST / AUTOPLAY.TXT) the CPU
  self-tests run as before; the BLiTTER's moved the same way (no sigil
  there: same total).
- **Tried and reverted: column blits for one-group sources** (astamp.s:
  for w <= 16 not offset in its group, one BLiTTER pass per destination
  group with X count 4 over the 4 plane words - mask with source X inc 0,
  endmasks = the group's mask, FXSR for the second group so the shifter's
  previous word is the plane itself; a start-up check against the general
  path). Exact (t_hyper's 9 shots identical, astamp's C-blit self-test 0
  bad), took ~80% of the hyperspace star stamps - and saved nothing: the
  two paths' BLiTTER instructions summed to 2.94M cycles either way
  (Hatari). The blit costs its words, ~12 cycles each for a masked pass
  (read source, read and write destination); set-up per pass is small.
  Hyperspace's frame: astamp_core ~80k (BLiTTER), abatch ~43k (~110
  primitives looked at, ~70 culled), acopy_rects ~41k (the window's
  erase from its copy), apoints ~29k, star_project ~22k, arena_erase
  ~20k, SeedUniverse ~18k, MoveGalaxy ~16k, WrapStarBlock ~12k, c2p_row
  ~12k, FindStar ~11k (per frame, t_hyper, profx from SeedUniverse's 5th
  call to the next shot).
- **Session recipes learnt**: the Syreen vault is moon 0 of planet 0 at
  5937,3937 (`ipgo 0`, then `ipgo 0 6000 direct`); a second landing in
  the same orbit with the shuttle cheated on after the first did not
  reach the vault (the land command saw no surface): leave orbit (cancel,
  down x4, select) and orbit again. The Utwig (8630,8693) and the Umgah
  (1978,5968) homeworlds: `ipgo 0`, `ipgo -1`, then the encounter menu
  (DoSelectAction: select = Converse); the Supox (7414,9124) talk at once.
  Leaving the Utwig system after their conversation, three Utwig ships
  meet the flagship (encounter menu, "Encounter at Beta Aquarii Planet
  I"; seen with `fly left 24`, `ipgo out`): one homeworld visit per
  session for now. The Talking Pet (zombie
  blobbies): talk, a fight, back in IP the orbit again: the encounter, the
  Pet's second talk, a second fight (both `cheat win`). **Shot names are
  8.3 on the STE**: `vault_rep` and `vault_rep2` were one file (renamed
  vrep1 / vrep2).
- **The oracle sometimes dies** ("double free or corruption" in stdout.log
  while loading sounds after New Game / Load; ~1 run in 3 here, with the
  Hatari sweep running beside it): rerun it (batch.sh reruns when the
  cached dumps have no "== quit").
- **Lander surface (looked at, left)**: ~11 s of work (ls_cells 58%,
  ~234 cycles a pixel: one mulu a point, the pens; exact straight-line
  assembler already) made while the site is picked (the planet stands
  still there). The scan menu has almost no idle time to start it
  earlier: a rotation frame takes ~70 of its ~83 ms. Its randoms are its
  own (frandom), never game state.
- **Pauses ranked** (tprof "N ms before frame" over all sessions): orbit
  entry without SURF.PAK 15-17 s (the pack: ~3 s), the lander surface
  ~11.8 s (above), a conversation start 1.6-2.9 s, the outfit / shipyard
  screens 2.1-2.9 s, a battle's ship load 1.1-1.9 s.
- Test hooks (stage 31): NOCBOP.TST (an opaque alien frame through
  c2p_row's mask lane, as before).
- **Checks (the final build)**: all **51 sessions IDENTICAL** to the
  oracle (stage 30's 31, t_hyper, t_vault, t_utwig, t_supox, t_pet, the 12
  t_hw_*, the 3 t_land_egg*; tools/autoplay/batch.sh, two halves at once),
  border switch 50-50 / "0 late" in every run, no "out of memory". dbench
  36.4 fps, state hashes 14 e5a1c0da, 14 d3f27555, 14 d56ac72e
  (unchanged). The repository: tools/mkrepo.sh, cloned from its bundle,
  tc/build-libs.sh + port/build.sh -> the same PRG (but the build date).
