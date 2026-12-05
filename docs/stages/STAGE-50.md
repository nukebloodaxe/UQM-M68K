# Stage 50

## Status entry

- **Stage 50 (5 Dec 2026): David's two open items checked in Hatari (the
  intro's music plays to the last slide; "Atari STE Options" on the setup
  menu and its page); a system entry from hyperspace 1.43 -> 0.86 s and
  a hyperspace entry 1.26 -> 0.73 s (t_worlds, under autoplay's clock);
  every ship's, alien's and IP load a little quicker.** (**UQM.PRG and
  UQM.PAK**; MUSIC.PAK, SURF.PAK unchanged. An older UQM.PAK works: the
  flagship's hyperspace frames are then converted at each entry, and the
  four big ship animations read a file a frame, as before.)
  1. **David's items** (open since stage 41, for his Steem test): both
     were done in stage 41 and are checked here. `rt_intro` with a
     MUSIC.PAK holding introx.mod and the new CAPEND.TST (the capture
     keeps the last ~400 KB before the exit, a ring): the music runs
     unbroken to the intro's end - the last slide ends 108.6 s into the
     tune's second pass (189 s of music in all, the loop from 57.9 s as
     on the PC), and only the intro's own StopMusic ends it (4 s of
     silence after, while the IP view loads). `t_setup2`: "ATARI STE
     OPTIONS" as the setup menu's button with its description, and as
     the page's subtitle.
  2. **The main menu has no music, on the PC too**: restart.c asks for
     `music.mainmenu`, which neither the 0.8.0 content (uqm.rmp) nor the
     3DO music pack (3domusic.rmp) defines - LoadMusic gives 0, and the
     menu then times out to the intro after 20 s instead of 120 s. Only
     the remix addon packs (not part of 0.8.0's packages) define it.
  3. **The IP graphics kept between systems** (solarsys.c: the flagship,
     the planets, the sun, the space junk - ~120 KB, 139 frames, ~0.57 s
     of every system entry since stage 24 freed them at a system's exit):
     kept when a system is left, used again at the next system entry;
     given up at the starcon.c loop's START_ENCOUNTER branch (before an
     encounter, a starbase visit, the bomb) and by atari_squeeze when
     memory runs out - never while a system shows them (`ste_ip_kept`).
     The heap in hyperspace: 598-800 KB free with them (the pre-shifted
     sprites' 400 KB threshold stays clear). NOIPKEEP.TST: freed at once.
     A new "heap at hyperspace" line in UQM.LOG.
  4. **The flagship in hyperspace pre-converted in UQM.PAK** (mkpack.py
     planar_wanted: `base/ships/flagship/hyperspace-NNN.png`, PLN1): its
     32 frames were converted by c2p at every hyperspace entry (load_ship
     -> atari_preconvert_frames, 4.2M cycles). The Umgah's spritz and the
     VUX's slime (load_animation's frames with no size in their names) too.
  5. **Every base/ships .ani bundle up to 256 KB** (streamed frame by frame
     as base/nav's): the flagship's hyperspace frames with their planes,
     the Sa-Matra's, the Shofixti's destruct and the Umgah's cone were over
     64 KB and read a file a frame (a path hash, a lookup, a read each).
     NOHSPLN=1 at mkpack: neither 4 nor 5 - the pack is stage 49's, byte
     for byte. ANIBLOG=1: the .ani files left out of bundles.
  6. **A streamed bundle frame read in place** (auio.c `auio_pack_peek`,
     agfx.c atari_canvas_from_pack): a frame under 4 KB was copied from
     the pack's window into a buffer and then out of it into the canvas;
     now canvas_from_aimg reads it where it lies in the window (an even
     offset: the copies out of it stay word-aligned). NOPEEK.TST: as
     before. Not for TFB_DrawCanvas_LoadFromFile's small files: their
     buffer is malloc'ed and held while the canvas is allocated, and
     without it s03's largest free block was 590 -> 325 KB from its third
     conversation on (see "Hard-won facts").
  7. **The .ani lines read in place for any text** (gfxload.c): stage 49
     read a line in place only when the whole .ani text was under 1 KB,
     so most (a ship's, the IP's, an alien's: 2-6 KB) still went through
     ani_gets' copies twice (the count and the scan). Now any text that
     ends with a newline and whose lines fit CurrentLine (fgets would read
     each whole) is counted once (memchr) and scanned in place.
  8. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 50).** David: copy UQM.PRG **and UQM.PAK**. In
  Steem nothing should look different; a system entry from hyperspace
  and the jump into hyperspace should be noticeably shorter, a battle's,
  a conversation's and an orbit's loads a little. The intro's music and
  "Atari STE Options" are checked in Hatari (item 1): worth a listen in
  Steem when convenient, nothing more to do there. From stage 40: the
  60 Hz picture and a 60 Hz-only display. Real STE with a hard disk:
  UQM.LOG's "disk:", "border:", "bands:" lines, how a save, a load, a
  conversation's start, an orbit entry and now a system entry feel. A
  GEMDOS trace of t_hyper (HTRACE=gemdos) shows no per-frame disk call
  in hyperspace (UQM.LOG: 51 writes in the session; the pack's reads only
  at loads). David's call: UQM.LOG buffered (a GEMDOS write a line now -
  at a conversation's end ~8; a 2 KB buffer flushed at exit and when full
  would save them, at the cost of a crash's last lines). Then: the
  conversation start (atari_comm_begin 1.64M - its C 0.93M, spread;
  the alien's frames 1.39M; the string tables 0.95M, of it
  StringHashTable_add 0.23M; the font 0.57M); the hyperspace frame
  (~423k cycles, ~19 fps - it skips to keep the game's speed: the radar's
  memo replays ~55k a frame, the star field ~107k, the arena's erase
  ~52k); the orbit entry (~1.9 s before the fly-in, every part in
  assembler already: SURF.PAK's decode, the light map, ap_setup_fast,
  atexrow, ap_shade's levels, adither_c2p); a load's per-frame costs
  (malloc ~2-3k a call, new_planar 3.7k, the data's copies into the
  canvas; the battle sprites' indexed copies could go - 410 KB in
  battle - but scaling, colormaps and collisions read them); known
  issues 0c, 0d.

## Details: Stage 50

Measured under autoplay's virtual clock (pure 8 MHz work), stage 49's
source rebuilt here as the reference (its PRG differs from the shipped one
only in the build time: 6 bytes), with stage 49's UQM.PAK for the
reference and the new one for this stage (prgcmp.sh's new GAMEOLD).

- **Where a system entry's time went** (t_worlds, LoadIPData's 2nd call
  to the first DoIpFlight, 1.43 s): the IP graphics' load 4.6M (139
  frames: their reads and copies, mallocs, the .ani lines), DrawSystem
  2.3M, the status panel 2.2M (a snapshot miss in that entry - the probe
  log below), the transition 1.0M. After items 3 and 7: 0.86 s
  (ablit_mask 15 %, push_palette 8 %, afill 8 %).
- **The status panel's snapshot** (SNAPLOG.TST, new: each probe's key,
  palette version and outcome): in t_worlds the first three full redraws
  miss (Sol's, the panel after the fuel cheat), every later one is put
  back (12 hits) - stage 49's "probed but not put back" system entry was
  the third, not the usual case.
- **Where a hyperspace entry's time went** (t_worlds, LoadHyperspace's
  first call to DoBattle, 1.26 s): load_ship of the flagship 5.5M, of it
  the 32 hyperspace frames' c2p 4.2M. With item 4: 0.96 s (the bundle
  was then dropped: over 64 KB with the planes - a lookup a frame); with
  5 and 6: 0.73 s (malloc 12 %, the canvases' copies, make_pre 7 %).
- **A battle start** (s02_melee, InitShips to the first DoBattle, two
  ships): 2.19 s; load_ship 12.3M of it: canvas_from_aimg 4.9M (~15.8k a
  frame: new_idx_z 3.4k, new_planar 3.7k, the copies ~5k), the .ani
  lines 0.9M, path hashes 0.4M (92 lookups), mallocs 1.8M in all.
- **The conversation start** (s03's first, InitCommunication to the
  first DoTalkSegue, 1.23 s): the comm bands' set-up 1.64M, the alien's
  frames 1.39M, the status panel 1.32M (the first conversation: no
  snapshot yet), the string tables 0.95M, the font 0.57M; over the sweep
  DoCommunication -2.7 s (the .ani lines, the frames read in place).
- **The heap**: the IP graphics in hyperspace ~120 KB (heap at hyperspace
  598 KB free at the least in the sweep). An intermediate build read
  LoadFromFile's small files in place too: free memory the same, but
  s03's (and t_report's, t_sbase2's) largest free block 590 -> 325 KB
  from the third conversation - that buffer is held while the canvas is
  allocated. Kept as before; the streamed frames' buffer was a static
  one, so reading them in place leaves the layout alone.
- **GEMDOS in hyperspace** (t_hyper with HTRACE=gemdos, new in strun.sh):
  7798 calls in the session, 6158 of them autoplay's DUMPS.TXT; UQM.LOG
  51 writes; the pack 921 reads and 300 seeks, all at loads; no file
  opened or searched per frame.
- **The 3DO music pack** also defines `music.credits` (credits.ogg); the
  main menu's `music.mainmenu` is in neither pack (item 2).
- Test hooks (stage 50): CAPEND.TST, NOIPKEEP.TST, NOPEEK.TST,
  SNAPLOG.TST.
- **Checks** (UQM.PRG md5 5a703fb544f8c1493abcb3c199914557; UQM.PAK md5
  0e2bc463e81f8ab22d04a88d245446dc - built with NOHSPLN=1 it is stage
  49's, md5 08a7e1c95ec9d943d9656506c7c862ff, byte for byte; MUSIC.PAK,
  SURF.PAK as stage 43):
  * **71 sessions IDENTICAL to stage 49's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump: `prgcmp.sh` with ALT=-, SAVES =
    s03's save made by the stage 49 PRG here, GAMEOLD = stage 49's
    UQM.PAK for the reference, GAME = the new one, SURF.PAK for both):
    18484 dump lines; 345 shots pixel-identical, 0 differ; "switch 50-50
    bytes past the sync point, 0 late" in every run; no "out of memory".
    Run on the PRG before the last change (the genocide's release, item 3:
    t_genocide, s07_gameover, t_worlds, s01_luna again on the final PRG -
    identical, t_genocide's comm end with the reference's free memory).
    A first sweep of an earlier build (LoadFromFile's small files read in
    place) was identical too, but moved s03's heap (item 6): reverted
    there, the whole sweep again.
  * Timings from the sweep's logs (tprof totals): all 71 sessions 20969.4
    -> 20831.4 s (-138.0 s; the most: t_races2 -10.8 s, t_races -9.6 s,
    t_ultron -4.2 s, t_worlds -4.0 s, s04_hyper -4.0 s, t_guards2 -3.3 s);
    by function DoIpFlight -89.0 s (system entries, the IP's loads),
    DoBattle -43.9 s (hyperspace entries, the ships' loads),
    DoCommunication -2.7 s; slower: DoTalkSegue +2.05 s (s12_victory's
    +1.17 s of its 1387 s, s05 +0.28, s03 +0.14 - the heap's layout),
    s02_melee +0.18 s (DoBattle +0.2 s of its 866 s); no other session
    slower by more than 0.01 s.
  * The heap: of the 679 "heap at" lines 345 have the same largest block,
    18 a larger one, 316 a smaller one - the hyperspace starts (the IP
    graphics held: 635 -> 519 KB, free 639 -> 520 KB) and the systems
    after a hyperspace flight (694 -> 614 KB, free ~8 KB less: they are
    where the last system put them); "heap at hyperspace" 598 KB free at
    the least. s03, t_report, t_sbase2 (no hyperspace) as the reference.
  * PLNCHK.TST (s04_hyper: "PLN1 check: 187 images, 0 differ" - the
    flagship's hyperspace frames among them), ANICHK.TST (t_races: "ani
    scan check: 3072 lines, 0 differ" with item 7).
  * rt_intro (SNDCAP.TST CAPEND.TST, a MUSIC.PAK with introx.mod only):
    the capture's last 27 s are the tune's 81.6-108.6 s of its second
    pass, then silence; "0 resyncs, 0 starved fills". t_setup2's two shots
    as stage 41's.
