# Stage 16

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 16 (12 Nov 2026, night): 3DO speech, the heap, two more
  sessions.**
  1. **3DO speech works** (decision 4): `tools/mkspeech.py` renders the
     voice pack into one pack per race (`SPEECH\<RACE>.SPK`, mono, 12517
     or 6258 Hz: 515 / 258 MB for all 27, 2-54 MB each); the sound kernel
     streams the clips as a second stream on top of music (at half volume,
     as on the PC) and effects. A 6258 Hz speech pack plays under 12517 Hz
     music, mono speech under stereo music. Hayes' greeting (25.7 s, 8
     pages) reaches the DMA **byte for byte** (`tools/spkcap.sh`,
     `spkcheck.py`); its subtitle pages follow the .ts time stamps.
     Setup -> Sound shows Speech and the speech volume again. On when
     SPEECH\ has packs (config.speech), a race without its pack: subtitles
     only. See "Stage 16".
  2. **A real track player** (`atari/atrack.c` = UQM's trackplayer.c
     logic: pages, time stamps, tags, page / smooth seeking, rewind):
     subtitles are now split into the PC's pages and timed as the PC does
     without voice files (80 ms a character, >= 1 s; the stage-1 stub
     showed a whole phrase as one page for 1 s + 50 ms a character). The
     oracle uses the same file, so sessions were re-run: all identical.
  3. **Bug found by s08 and fixed: out of memory in the adventure** (the
     game quit: "HRealloc(36864) FATAL" with **384 KB free, largest block
     29 KB** - a conversation after an orbit and two battles). libcmini's
     first-fit malloc left the heap in pieces. Now two ends + best fit
     (tc/cmini malloc.c: blocks <= 96 bytes from the top, the others from
     the smallest free block that fits). Same session: in orbit
     largest block **112 -> 393 KB**, the low point (second battle's
     start) **21 -> 212 KB free**, no failure. Run tc/build-libs.sh.
  4. **s07_gameover**: a hyperspace encounter *battle* (four Spathi
     Eluders: the cruiser under the game's Cyborg AI, then the flagship)
     lost -> game over -> main menu. **s08_autopilot**: the lander burns
     up on Venus (crew lost, no lander left), the starmap's autopilot
     takes the ship out of Sol by itself, a Slylandro probe (talk,
     battle, cruiser lost, the flagship's emergency warp), out of fuel ->
     the Melnorme rescue -> the autopilot arrives.
  **s01-s08 IDENTICAL on the STE and the oracle** (s03's saves
  byte-identical). Those runs were on the build before the last kernel
  change (speech ring filled whole at a start; speech is off under
  autoplay); on the final build s01 was re-run: identical. dbench: same
  state hashes as stage 15 (14 e5a1c0da, 14 d3f27555, 14 d56ac72e),
  36.7 fps.

## Details: Stage 16 (speech, track player, heap)
- **Speech packs** (mkspeech.py docstring): "UQMS", rate, count, 1;
  entries {FNV hash of `addons/3dovoice/<race>/<clip>.ogg`, offset, bytes,
  0xfffffffe, 0}; clips signed 8-bit, |s| <= 96 (music at half volume is
  <= 29: no clipping without effects), one gain per race (its 99.95th
  percentile at the limiter's knee), TPDF dither. File = the race
  folder's first 8 letters + .SPK (COMMANDE, SLYLANDR, TALKINGP, THRADDAS,
  YEHATREB, ZOQFOTPI...). Largest: MELNORME 54 MB, STARBASE 37 MB at
  12517 Hz.
- **Kernel** (asnd_dma.c "speech", asnd.s `asnd_spk_add`): one race's pack
  open at a time (`asnd_spk_open` from the clip path; table + a 32 KB ring
  malloc'd, freed by `asnd_spk_close` at comm.c's end). The track player
  hands over a list of segments {pack offset, bytes} (offset < 0:
  silence) and a start point; `sp_read` (from asnd_poll) reads 4 KB at a
  time through the pack's own handle; the VBL's `fill` adds the speech
  last, with saturation, through a volume table, each byte to 1, 2 or 4
  DMA bytes (`sp_rep`: stereo, half-rate pack). `asnd_spk_played` = speech
  bytes mixed: the track's clock. ~30 cycles a byte.
  `asnd_addon_ok ("3dovoice")` = any *.SPK in the speech folder.
- **Volumes**: the speech option joins `levels` (master = the loudest of
  the three, the others in software). comm.c halves the music while
  `usingSpeech` (BACKGROUND_VOL) - through the music volume table.
- **Track player** (atrack.c): chunks as the PC's (one per page: the part
  of the clip from the pages before it, as long as its time stamp; the
  last to the clip's end; without the clip |stamp| ms of nothing),
  `tag_me` chunks change the subtitle and call the callback. All in the
  game thread: tags fire when PlayingTrack / GetTrackSubtitle /
  GetTrackPosition are polled (the comm loop: up to ~0.5 s after the
  speech on the STE). Parts of one clip are byte-contiguous (`next_b`:
  rounding the ms offsets repeated a few bytes at every page - found by
  spkcheck). Under autoplay's virtual time speech is off (the oracle has
  none). `SPKLOG.TST`: a log line per page ("track: page at ...").
  **After changing atrack.c: copy it to the oracle worktree's
  src/libs/sound/trackplayer.c, rebuild, commit on `oracle`.**
- **malloc** (tc/cmini/sources/malloc.c): MALLOC_SMALL 96. The free list
  is address-ordered and doubly linked: small requests walk it from the
  top, the others take the best fit. Heap lines of the same run before /
  after: in orbit 419/112 -> 411/393 KB (free / largest), battle start
  314/148 -> 306/189, the probe battle 21/16 -> 212/102, the flagship's
  471/59 -> 467/102. "memory low: N pre-shifted sprites dropped" still
  shows before adventure battles (the squeeze works as meant).
- **Sessions**: s07 and s08 need SAVES=dir with s03's UQMSAVE.00 - **of
  this stage** (the track player changed every conversation's length:
  s01 9006 -> 12089 frames; stage-15 saves still load but give other
  play). Facts learnt: the shipyard's cursor starts on the flagship,
  down = escort slot 0, select = crew mode; after the shipyard the
  starbase menu's cursor is on Shipyard (one down = Depart; after Outfit
  two); the starmap: `press right 40` / `press up 25` move the cursor,
  select sets the autopilot and **leaves the orbit / IP menu at once**
  (no until DoPlanetOrbit after it); at a fleet's DoSelectAction down +
  select = Attack; `fly escape 3` in battle = the flagship's emergency
  warp (it takes ~1700 frames and fuel); with no fuel in hyperspace the
  Melnorme come by themselves, the first responses buy fuel on credit.
  strun.sh waits for "== quit": a game that died (out of memory) shows
  as a run that never ends - look at UQM.LOG's tail.
- Checked (spkcap + spkcheck, Hayes' 25.7 s greeting): 12517 Hz pack /
  12517 mono sound, 6258 Hz pack / 12517 mono (REP=2), 12517 Hz pack /
  12517 stereo (REP=2): every byte the pack's. The stereo run first had a
  50 ms hole 1.3 s in (the ring started with 8 KB; the comm loop polls
  unevenly while it sets up): the ring is now filled whole at each start
  or seek. "starved fills (speech N)" in the sound log line counts holes
  - watch it on a real disk. The tar's game/SPEECH has COMMANDE.SPK
  (12517 Hz) to hear Hayes at once.
- Not done: the comm oscilloscope with speech (GraphForegroundStream
  still says no data); speech under positional stereo effects is
  untested; `SpliceMultiTrack` (a few races' name splicing) is ported
  but only compiled, not heard.
