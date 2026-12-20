# Stage 79

## Status entry

- **Stage 79 (21 Dec 2026): the C reviewed for old algorithms, not only
  gcc's code.** David: "review the C Code itself, and see if there are
  areas that can be optimized using more modern algorithms and techniques.
  Given the code is from 2002 ... (and 1992) ... a 34 year development
  gap."

  **How**: the waits a player sees were profiled whole (Hatari, 8 MHz,
  stage 78's PRG), each with its call tree (profx.sh + profincl.py), and
  the C under the biggest costs read for its algorithm: a game's load from
  the save list to the first IP frame (t_hyper), the save list's opening,
  a Super Melee battle's start (s02: Battle -> DoBattle, 2.25 s), a
  conversation's start (st_cmd: InitCommunication -> 3rd DoTalkSegue,
  1.24 s), the setup menu's page build and key-press redraws
  (menutime.sh), plus stage 78's per-frame profiles (melee, hyperspace,
  the last battle).

  **What 1992/2002 left that was still there - replaced:**
  1. **The save file read a byte at a time** (load.c): every field went
     read_8 -> ReadResFile -> uio_fread, ~450 cycles a byte; the star scan
     masks (LoadScanInfo) a read_32 and a state-file write per long. Now
     the file is read whole into memory at its opening and parsed from
     there (lb_open / lb_close; a stream it is not for, or no memory for
     it, reads the old way); the scan masks byte-swapped in place and
     written in one go. **A game's load: 1.51 -> 1.11 s** (from the list's
     second frame to the first IP frame). NOLBUF.TST: as before.
  2. **The save list tried every one of its 50 slots** (gameopt.c): each
     empty slot cost two failed opens through the whole resource layer
     (uqmsave.NN, then the legacy starcon2.NN, ~25k cycles). Now a slot
     whose two files the save folder's listing (auio.c's directory cache,
     stage 36) does not have is empty without them
     (atari_file_absent). **The load / save list's opening: 1.17 ->
     1.06 s** (one save). NOSLOTSKIP.TST: as before.

  So a saved game loads ~0.5 s sooner from the menu.

  **Looked at and found already modern** (earlier stages replaced the
  original's algorithm; the remaining cost is the work itself): the
  battle stars (sorted layers, scroll offsets instead of moving 180
  stars - stages 7, 41, 42), the radar (a draw memo, redrawn on change -
  stage 51), hyperspace's star search (one call - stage 19/51), the setup
  menus (partial redraws of what changed - stage 72), the save folder's
  listing (cached - stage 36), the allocator (best fit with a big-block
  list and size bins - stages 16, 25, 33, 39, 43, 51), the orbits' ovals
  (one point batch - stages 30, 43), the images (pre-converted, palettes
  interned, no zeroing before a copy - stages 10, 29, 43, 47, 50), the
  status panel (put back from a snapshot - stage 45), the speech scope
  and clocks (no divides - stages 76, 77).

  **Tried, measured, dropped** (no gain where measured):
  - SortStarBlock (galaxy.c, an O(n^2) exchange sort, 90 stars a layer,
    ~0.4M cycles at a battle's or hyperspace's start) with the star in
    registers: 413k -> 394k cycles - gcc had done most of it already. An
    O(n log n) sort would give another order for equal y (the sort is not
    stable), so the display list would differ.
  - Gradient font backings kept and shared (context.c), their row pens
    remembered (agfx.c): the status panel and the setup menus use solid
    backings - no change there (setup page 609 -> 613 ticks).
  - Every solid-pen string through stage 48's string mask (glyphs ORed
    into one plane, the string drawn once), with the mask cut to the
    string's own columns: slower in the menus (609 -> 647 ticks, a key
    press 155 -> 172): short strings pay more for the mask's set-up than
    the per-glyph planes cost.

### How it works
- load.c: lb_open (the whole file into an HMalloc'd buffer, doubled as
  it fills; on a failed realloc back to the file's start), lb_close (the
  buffer freed, res_CloseResFile mapped to it inside load.c), read_8 /
  read_a8 from the buffer when fp is lb_fp (read_16/32, skip_8 by them);
  LoadScanInfo's in-place swap and one WriteStateFile (flen a multiple of
  4, at most 256 KB).
- gameopt.c LoadGameDescriptions: atari_file_absent for both names of a
  slot (below 100), else LoadGame as before.
- auio.c atari_file_absent: dcache_absent for a host (not pack)
  directory.

### Test hooks (stage 79)
- NOLBUF.TST: the save file read through the stream as before.
- NOSLOTSKIP.TST: LoadGame for every slot of the save list.

### Checks
- tools/autoplay/prgcmp.sh (stage 78's PRG against stage 79's build with
  the buffer and the sort): **14 sessions IDENTICAL, 83 shots identical**
  (s01, s02, s03, s04, s13, s15, t_comm, t_races, t_menus, t_intro,
  t_lander, t_ip, t_hyper, t_sell); the final PRG (buffer + slot skip,
  the sort reverted) against stage 78's, with ALT="NOLBUF.TST
  NOSLOTSKIP.TST": s03, **t_saves** (the save and load screens, two slots
  saved and loaded back), t_hyper, s13 - all IDENTICAL both ways, 38 shots
  identical.
- The profiled t_hyper runs: DUMPS.TXT the same as stage 78's.

### Where the time is now (for the next big steps)
- **A battle's start** (2.25 s for two ships): the ships' images
  (_GetCelData 1.1 s: AIMG frames to indexed + planar canvases, their
  pre-shifted copies), their sounds (0.12 s), malloc ~7 % (~790 cycles a
  call, mostly fixed cost - not its search).
- **A conversation's start** (1.24 s): the band splits running (9 %), the
  alien's frames and the comm set-up, malloc ~7 %, the font and string
  tables' parsing (~6 %).
- **The setup menus**: text is ~70 % of a redraw; per character
  TextRect ~630, _text_blt ~1.1k, atari_text_char ~1.6k, atext ~1.6k
  cycles - the bookkeeping (~3.4k) costs twice the pixels.
- **The last battle** (13.7 fps): astamp_core 17 %, acoll_skip 10 %
  (the O(n^2) collision pre-scan), apost 7 % - assembler already.

## Next
- David / DharkStar: a saved game loads ~0.5 s sooner from the menu (the
  list opens ~0.1 s sooner, the load itself ~0.4 s); everything else as
  stage 78. If a save ever loads wrong: NOLBUF.TST; if the list shows a
  slot empty that is not: NOSLOTSKIP.TST.
- Bigger algorithmic steps, each David's choice:
  1. A broad-phase collision pass (sort-and-sweep) instead of every pair:
     the last battle's biggest structural cost. Its lazy PreProcess order
     (process.c: an element is pre-processed when the scan reaches it)
     must stay exactly as it is, or the oracle's sessions differ.
  2. The text path's per-character bookkeeping in one assembler loop for
     the common case (plain ASCII, solid pen, glyphs cached, unclipped):
     menus ~20-30 % quicker by the numbers above.
  3. A battle's start: which ship frames still go through
     atari_canvas_from_aimg's conversion and copies (~14k cycles a frame,
     ~310 frames for two ships), and whether more of them can come from
     the pack ready (as stage 50 did for the flagship's hyperspace
     frames).
