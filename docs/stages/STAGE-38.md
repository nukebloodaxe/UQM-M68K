# Stage 38

## Status entry

- **Stage 38 (26 Nov 2026): the handoff split; disk reads made safe for
  the raster timing on a real hard disk; the Sa-Matra's guard fleets and
  every ship type in Super Melee checked against the original; two small
  speed-ups.** David: stage 37's checks passed (the ending not
  reached yet); the handoff is getting big - divide it. (UQM.PRG only;
  UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **HANDOFF.md split**: the core (decisions, where things stand, stage
     index, running, build, platform layer, hard-won facts, known issues)
     stays in HANDOFF.md, ~40 KB instead of 355; every stage's Status entry,
     the "Next" list written after it and its details section are in
     `docs/stages/STAGE-NN.md` word for word (checked: every line of the
     old file is in one of the new ones); the folder layout and tools in
     `docs/TOOLS.md`.
  2. **Disk reads and the raster timing** (asnd_dma.c "disk reads", auio.c
     pack_read_raw, hw.s hw_hdsim). Iron Seed's HWCHECK on two real
     machines (Project `ref-hwcheck-measurements.md`): while a hard disk
     read runs, 80-98 % of Timer B interrupts arrive late, by up to ~5
     lines - the driver holds the interrupt mask. UQM's bottom border gets
     ~2.7 lines of slack (Timer B at line 196, sync at 199 + 110 bytes), and
     the music stream reads 4 KB from main code at any moment (every 0.33 s
     at 12517 mono, 0.16 s stereo; speech as well). Hatari's and Steem's
     GEMDOS drives are instant, so it never showed. Now:
     * **SLOWHD.TST** makes Hatari behave like that machine: after each
       read the interrupt mask is held at 7 for as long as the real STE's
       read took (3.5 ms + 0.72 us a byte) in 300 us bursts. SLOWSTR.TST:
       the streams' reads only.
     * Every read is **timed** (200 Hz ticks + Timer C's count: 26 us) and
       kept as a factor of that real STE's reads (`rd_slow`: up at once to
       the slowest, down 1/32 a read). Reads expected under 3 ms (an
       emulator's drive) are never held back: on Hatari and Steem nothing
       changes (the whole ring at a tune's start as before, no waits).
     * On a slow drive, a stream's poll starts a 4 KB read only where the
       next border switch and band split leave room for it (`rd_safe`:
       the video counter's line against the border's Timer B at line 196
       and the band table's splits); where no stretch of the frame is long
       enough (comm bands: 27 splits + the border), at the start of the
       longest one - right after the border. A ring down to half reads at
       once (never a gap in the sound for this).
     * A tune's start reads ~1 s of it (each read waiting up to 20 ms for a
       safe moment), the polls the rest (it was the whole 32 KB ring: 8
       reads, ~50 ms on that disk - two borders); a speech clip's start
       half its ring.
     * UQM.PAK reads up to 16 KB wait for a safe moment the same way while
       the drive is slow (loading: more for the flicker than for speed).
     * UQM.LOG at exit: "disk: reads N ms at most, F x the real STE's" and
       "disk: N UQM.PAK reads (N waited); sound: N stream reads, N polls
       waited, N read at once" - on real hardware the first line is a free
       measurement of the disk; "bands: N splits, N late"; autoplay adds
       "bands: N late in DoX" per input function.
     Measured under SLOWHD.TST on the final build, stage 37's behaviour
     (NORDGATE.TST NOREARM.TST) -> stage 38's; lost borders in frames of
     play (autoplay's "border: late at frame N (DoX)") and in all frames
     (with start-up and loading):
     | session | lost borders, play | all frames | late band splits |
     |---|---|---|---|
     | Super Melee, 4000 frames (m4k = s02's first 4000) | 116 -> 8 | 347 -> 89 | - |
     | t_comm with the full MUSIC.PAK: the talk (DoTalkSegue) | 47 -> 1 | 187 -> 78 | 5368 -> 8747 |
     | t_comm: comm start (DoCommunication) / IP flight | 12 -> 0 / 13 -> 2 | | 996 -> 1902 |
     The gate alone (the re-arm on in both) gave 110 -> 11 and 41 -> 1.
     The bands' splits suffer more (the reads now start right after the
     border and run into the next frame's first bands); a lost border is a
     black bottom 40 lines, a late split a few lines of the alien window in
     the band before's colours - the border has priority. Tried and
     dropped: smaller stream reads while bands show (1 / 2 KB: the read's
     fixed cost dominates, 4x the reads, worse); a band chain that subtracts
     every line a split was late (hw.s cb_split corrects 1 at most) - it
     made the border's Timer B fire ~65 lines early more often under heavy
     lateness ("with a target in another screen" 1 -> 12 / 13 -> 36),
     reverted; item 4 catches those frames now.
  3. **New sessions, all IDENTICAL to the oracle**: **t_guards** (s11
     without URQUAN_MESSED_UP: the Sa-Matra's Ur-Quan guards - 14
     Dreadnoughts - meet the flagship; their words, a real battle of 1500
     frames flown by `fight` (cheat god 1), then the flagship idle until it
     is lost: game over, main menu; 351 lines) and **t_guards2** (the
     guards beaten by `cheat win` on the way in - their ships loaded, the
     battles skipped - to the Sa-Matra's planet: the Kohr-Ah there, then a
     fleet of 14 Kohr-Ah Marauders: their talk, a real battle of 1500
     frames; 567 lines). Heap at those battles' start: 391 / 341 KB free.
     And **t_ships** (Super Melee: the top team's first five slots made the
     five ship types the default teams leave out - melee indices 6, 9, 14,
     19, 22: Ilwrath, Mmrnmhrm, Slylandro, Umgah, VUX - in the ship picker,
     both sides Weak Cyborg, 24000 frames, 13 picks; 1082 lines,
     IDENTICAL): with s02, every one of the 25 species has flown (UQM.LOG
     "ship N loaded" - N is the race id, not the melee index).
     Autoplay: `fight MAX soft` (at MAX the script goes on, the battle with
     it; both builds, oracle branch commit "Stage 38: autoplay 'fight MAX
     soft'").
  4. **An early border Timer B counted again** (hw.s timer_b_border
     `.early`): more than 8 lines early but in its own screen above line
     196 - a request left pending while interrupts were held, after the
     band chain handed over (seen only under SLOWHD.TST) - Timer B counts
     again to line 194 and the handler returns, instead of giving that
     frame no border ("with a target in another screen"). t_comm, slow
     disk, gate off: 13 such frames -> 0 (14 counted again), lost borders
     in the talk 47 -> 36; the switch still lands 50 bytes past the sync
     point. Never taken in a normal run (0 in every session). UQM.LOG
     "border: ... N early, counted again". NOREARM.TST: stage 37's way.
  5. **A second planar version across a palette change** (agfx.c "park"):
     big IDX pictures (4096+ pixels: the status panel's flagship) keep the
     conversion of the palette they leave and take it back when it
     returns: t_smap's orbit exit 1150 -> 1020 ms. NOPARK.TST: off.
  6. **A picture converted in one c2p call** (agfx.c c2p_whole): rows padded
     to whole 16-pixel groups are the planar canvas's groups in order; one
     call instead of one (and two __mulsi3) a row. t_hyper -60 ms (214
     pictures; hyperspace's star frames are converted again at each
     entry). C2P1CHK.TST: both ways, compared (0 differ); NOC2P1.TST: the
     loop.
  7. Checks: see "Checks" below.

## Details: Stage 38

- **The gate, in numbers** (asnd_dma.c): `rd_model_us (n)` = 3500 + 0.72 n
  us; `rd_need (n)` = that x rd_slow / 256 / 64 us + 16 lines (0 under
  3 ms); `rd_safe (need)`: d = (video counter - hw_shown) / 160 (the top
  border: -1, after the display: 249, another screen: "not now"), the
  critical lines = 196 (border on) and each band split's L - 2
  (hw_cb_active's table, in order), gaps cyclic over 313 lines; need is
  cut to (the longest gap - 16) when no gap is that long. `rd_may`
  (polls): safe, or the ring down to half (counted "read at once").
  `rd_wait (n)`: spins up to 4 ticks (20 ms) for rd_safe - a tune's /
  clip's first reads and UQM.PAK reads <= 16 KB.
- **hw_hdsim (bytes)** (hw.s): (bytes >> 8) x 185 + 3500 us, in bursts of
  240 dbf passes (300 us at 8 MHz) at IPL 7 and 16 passes (20 us) open.
  It runs after Hatari's real (instant) read, so the time adds up as on
  the real disk; Timer C and the VBL are delayed like Timer B (no ticks
  lost: one pending each).
- **Why the per-read log line disturbed the measurement**: RDLOG.TST's
  line per read is a GEMDOS write (UQM.LOG) - itself a delay for Timer B
  (hard-won fact "File writes during battle"). Measure without it.
- **"starved fills" under SLOWHD**: the same with and without the gate -
  a VBL lands inside the first (slowed) read of each new tune, the ring is
  empty then. Not a real gap (the tune starts ~5 ms later).
- **park** (agfx.c): `park[4]` {canvas, planar, palette version, colormap
  serial, pen serial, colormap index, pens blob}. planar_of: a CV_IDX
  canvas whose cache is for another palette version (not -1), no bc_ser,
  no pre-shifted copies, not spal / dither / penidx / preplanar, 4096+
  pixels: a slot of this canvas with the current version -> swap and
  start again (`again:`); else, with 150 KB free, the cache goes into a
  slot (round robin, or this canvas's slot) and a new one is made.
  park_drop from invalidate and free_canvas (CV_IDX); atari_park_squeeze
  first in amain.c atari_squeeze. UQM.LOG "park: N planar versions
  parked, N taken back".
- **c2p_whole** (agfx.c): `c2p1_buf[4096]` (BSS +4 KB); transparent
  pictures padded with the transparent index (planes and mask 0 there),
  opaque ones with 0 and the last group's bits cleared after (keep); a
  transparent index past 255 takes the loop. UQM.LOG "c2p: N pictures in
  one call (N differ ...)".
- **Session recipes learnt**: the Sa-Matra's guards intercept the flagship
  on the way to planet 4 (after `ipgo 4`, `ipgo out`, `ipgo 4`), one group
  after another (~110 frames apart while it stays put: Ur-Quan, then
  Kohr-Ah); their talk has no responses (DoTalkSegue -> DoLastReplay ->
  DoPickBattleShip); the Kohr-Ah's talk is ~3000 frames (until DoIpFlight
  9000). With `cheat win` the battle's ships are loaded (InitShips) and the
  battle skipped (battle.c tests instantVictory once, after InitShips).
  The flagship's emergency warp did not save it there.
  Super Melee's ship picker (DoPickShip, from edit mode: `press cancel` on
  the melee menu, then select on a slot) opens on the slot's ship, 5 a row,
  left / right wrap within the row; after a pick the cursor is on the next
  slot; `press cancel` leaves edit mode.
- Test hooks (stage 38): SLOWHD.TST, SLOWSTR.TST, NORDGATE.TST, RDLOG.TST,
  NOREARM.TST,
  NOPARK.TST, NOC2P1.TST, C2P1CHK.TST.
- Tools: `tools/autoplay/abrun.sh PRG SCRIPT OUT "FLAGS"...` (one session
  per set of test hooks, border / bands / disk lines side by side) - the
  stage's measurements above; `GAME=` a folder with the full MUSIC.PAK for streams in every
  screen (`tools/mkmusic.py OUT content.uqm`, ~4 min, 60 MB).
- **Checks** (final build, UQM.PRG md5 4252d1562facfad0496f28d916c27725 -
  the shipped one; UQM.PAK 170278284b7b0d9aa96c97885cc6a9aa and SURF.PAK
  (FINAL) c0d95800d7cee84e0a930eb21bed22ee as stage 36 - SURF.PAK rebuilt
  here from the oracle's surfdump came out byte-identical):
  * **66 sessions IDENTICAL to the oracle**: the full sweep of stage 37's
    63 (s01-s16, t_lander, t_lunaret, t_saves, t_report, t_land_egg0..2,
    t_smap, t_orbits, t_worlds, t_ip, t_comm, t_hyper, t_relics,
    t_land_helix / maidens / taalo, t_menus, t_menus2, t_teamedit, t_teams,
    t_chmmr, t_intro, t_burv, t_vault, t_victory, t_genocide, the 12
    t_hw_*, t_shofixti, t_devices, t_ultron, t_utwig, t_supox, t_pet,
    t_races, t_races2) on the build before the last two commits (the
    border re-arm, the 3 ms fast-drive line: neither changes anything on
    Hatari - "0 early" and no read waited in any run), and t_guards,
    t_guards2, t_ships; on the final build again s01, s02, s12_victory,
    t_comm, t_hyper, t_lander, t_ships, t_guards: IDENTICAL, shots equal to
    the sweep's. t_utwig's first oracle run died in its known sound-loading
    race (dumps 6 lines): rerun, IDENTICAL. Border "switch 50-50, 0 late"
    and no "out of memory" in every run; "disk: ... 0 waited" in all.
  * **120 shots of 15 sessions pixel-identical to the stage 37 PRG's**
    (t_comm 9, t_lander 13, t_orbits 5, t_ip 3, t_smap 4, t_menus 6,
    t_menus2 9, t_victory 9, t_report 9, t_saves 9, t_hyper 9, t_lunaret 6,
    t_worlds 8, t_relics 7, t_intro 4), their dumps identical; t_setup
    (STE only) its shot equal to stage 37's.
  * dball (stage 37 PRG / this one, one after the other here): base 36.4 / 36.4 fps,
    14 e5a1c0da / 14 d3f27555 / 14 d56ac72e; SEED2 38.6 / 38.6, 9 6afb0555 /
    28 d79f84b0 / 8 f6ef2bd9; SEED3 37.9 / 37.9, 11 27d99d78 / 9 e6cde6ec /
    8 5d6580fc; HEAVY2 36.7 / 36.6, 11 cc3af40e / 11 5672c92f / 11
    6ccaf91a; HEAVY3 31.5 / 31.5, 11 73e475ac / 13 e929ce33 / 13 1e3cb106 -
    all hashes the same. (SEED2 / SEED3 are not the figures stage 34
    wrote down; stage 37's PRG gives these too, so some stage between
    changed them - the reference from now on is this line.)
