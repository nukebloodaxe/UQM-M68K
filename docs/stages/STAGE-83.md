# Stage 83

## Status entry

- **Stage 83 (21 Dec 2026): the main menu - its graphics and its speed.**
  David: "the main menu needs some loving, it is slow, and prone to the
  same graphical problems that affect other areas. Full analysis and
  fixes applied for speed, ASM where possible."

  **What was measured** (Hatari, TOS 1.62, 8 MHz, the real clock;
  `/home/claude/work/mprof.txt`-style scripts are in "How it works"):
  - A main menu session (settle, 4 moves down, 4 up, then Super Melee):
    **41 036 ticks of work** (1/840 s) in 371 frames; **66 frames over
    200 ms**, the longest 595 ms. A cursor move up to **646 ticks**.
  - The cause: the flash (UQM's pulsing highlight, restart.c
    Flash_createOverlay, 9 cached frames) made each of its frames in
    **230-380 ticks** (0.3-0.45 s) through draw_additive - and made all 8
    again after every move onto an item: 2-3 s of stalls a move.
  - **Opening Setup took 7.04 s** before its first frame, then 1.07 s for
    the first page - every visit. 5.6 s of it was `init_widgets`:
    StringBank_AddOrFindString compared each new string with every string
    already in the bank, byte by byte (~9 KB of setup text, a few hundred
    strings: O(n^2) - the PC never noticed); 0.33 s the string table's
    load; the first page's draw 28 % c2p of the background (loaded again
    each visit) and ~10 % software doubles (the gamma slider's log ()).
  - Leaving Setup: ~0.6 s, a quarter of it SaveResourceIndex walking the
    whole resource map (~12000 keys) with a strncmp each, twice.
  - **The graphics**: one-row coloured streaks in the main menu's picture
    (a green line across the box at line 104, a blue one beside "Super
    Melee!"), in every frame - in the converted picture itself (tools/
    scrpal.py), not the raster timing; the same in the title (lines
    87-90, 120) and the intro / ending slides. And the highlighted item's
    pens were picked against the wrong rows' band palettes (below).
  - In every banded screen ~30 % of the CPU is `cb_split` (the band
    splits' interrupts waiting for their line) - not touched (Next).

  **What it is now:**
  - **The dither** (scrpal.py dither_bands): a band's last row no longer
    carries its error down into the next band, whose 16 colours were
    fitted to its own rows - the error landed on whatever pen absorbed it,
    a one-row streak. Blurred error -10 %, streak rows menu 4 -> 0, title
    8 -> 1. **UQM.PAK** (title, menu, intro and ending slides).
    OLDDITHER=1: as before.
  - **The flash's rows** (agfx.c `atari_add_yoff`, set by flash.c
    Flash_makeFrame to the rectangle's top): an off-screen frame's row j
    was matched against the bands of screen line j (draw_additive's
    spal_row / disp_nearest) - the top of the picture's colours. Now the
    lines the frame will be shown on.
  - **The flash's frames from UQM.PAK** (tools/mkmflash.py, `_mflash/all`,
    60 KB): the 5 items x 9 frames made offline with draw_additive's
    arithmetic (factors 2 x trunc (255 (6k - 24) / 128), add_col's
    clamps, disp_nearest's 3/4/2 search under the item's bands).
    atari_mflash_frame checks the canvas holds the picture's pens under the
    item and copies the frame in (amisc.s `amf_put`: compare, then copy,
    by longs; the last group masked) - else the frame is made at run time.
    MFCHK.TST (made at run time, compared): **45 checked, 0 differ**;
    MFPUTCHK.TST (amf_put's copy against the pack): 45 / 0.
  - **The run-time path, faster too** (another picture, an old pack):
    draw_additive's indexed source in groups - per band a 16-pen map per
    colour (add_col), the colour's pixels as group masks (amisc.s
    `aidx_gm`), the map onto the planes by rounds of plane logic
    (`aadd_grp`): **ADDGCHK.TST 84 checked, 0 differ** with the old loop;
    265 -> 135 ticks a frame. disp_nearest's search from a squares table
    (amisc.s `adisp_near`; ~7000 cycles a call on the STE's bus either
    way - the 64 searches a frame are what is left). NOADDG / NOADN.TST.
  - **The items' frames kept** (flash.c `fl_stash` / `fl_unstash`, 8
    overlays): a move back to an item takes its frames back; dropped by
    Flash_preUpdate, Flash_terminate, Flash_forgetKept (restart.c: after
    Setup and the mouse's message box). NOFLKEEP.TST.
  - **Setup**: the string bank's hash index (stringbank.c: the first copy
    of each string, as the search found it - a host replay of
    setupmenu.txt gives the same positions); the string table, the bank
    and the three backgrounds kept while the main menu is up
    (`SetupMenu_release` when it is left; NOSETKEEP.TST); SplitString's
    answers kept with them (`ste_split`, looked up only once a whole
    init_widgets is kept; NOSPLITMEMO.TST); the backgrounds pre-converted
    in UQM.PAK (mkpack planar_wanted; NOSETPLN=1: not); gammaToSlider /
    sliderToGamma remember their last answer.
  - **Leaving Setup**: SaveResourceIndex keeps a prefix's keys (and their
    values) while the map is unchanged (hashtable.c `changes`: adds and
    removes, so the resizes too). UQM.CFG byte for byte the same
    (NOSAVEKEYS.TST: the walk).
  - UQM.LOG as the menu is left: "main menu: entry N ticks; F frames, work
    W (most M); K moves ...; Setup returns ..." and "main menu: N flash
    frames from UQM.PAK, M made ...".

  **Results** (Hatari, the real clock):
  - The main menu session: **work 41 036 -> 3 979 ticks**; frames over
    200 ms **66 -> 1** (the menu's first, its 0.5 s fade); a move **646 ->
    63 ticks** at most (its menu sound included).
  - **Opening Setup: 7.04 s + 1.07 s (first page) -> 1.32 s + 0.49 s the
    first time, under 0.2 s + 0.44 s after** (while the main menu stays
    up). The first page's draw 655 -> 189 ticks.
  - Leaving Setup ~0.61 s -> 0.37-0.61 s.
  - Five Setup shots (main page, two sub pages, the menu after) byte for
    byte stage 82's.

### How it works
- tools/scrpal.py dither_bands (`nxt`, OLDDITHER).
- agfx.c: `atari_add_yoff`, draw_additive's `yo`; the grouped IDX path
  (atari_noaddgrp, ADDGCHK: chk_pl / chk_res, atari_addg_*); disp_nearest's
  dsq table and adisp_near (atari_noadn); atari_mflash_frame /
  atari_mflash_check / atari_mflash_free (mf_data, atari_mf_*).
- amisc.s: aidx_gm, aadd_grp, adisp_near, amf_put.
- flash.c: Flash_makeFrame (atari_add_yoff, atari_mflash_frame,
  atari_mflash_check); fl_keep / fl_stash / fl_unstash / Flash_forgetKept,
  Flash_setOverlay (lastFrameIndex reset: the new item drawn even at the
  same index), Flash_terminate, Flash_preUpdate; flash.h Flash_forgetKept.
- restart.c: `mm` (the log line), mm_frame; Flash_forgetKept after Setup
  and the popup; atari_mflash_free, SetupMenu_release at the menu's end.
- setupmenu.c: SetupMenu (SetupTab kept), clean_up_widgets (keep:),
  SetupMenu_release, ste_split / ste_split_forget (sm_done), gamma memos.
- libs/resource/stringbank.c sb_hash / sb_find / sb_put / sb_index_of,
  StringBank_AddOrFindSubstring (no strlen of the whole rest);
  stringbank.h `index`.
- libs/uio/hashtable.c / .h `changes`; libs/resource/resinit.c
  SaveResourceIndex (`sk`).
- tools/mkmflash.py (mkpack: NOMFLASH=1 none); tools/mkpack.py
  planar_wanted (setupmenu-00N, NOSETPLN).
- tools/autoplay/rt_menuwalk.txt (the menu walk: 4 moves down, 4 up,
  then Super Melee), rt_setupwalk.txt (Setup and back twice),
  t_setupshots.txt (Setup's shots). Run with strun.sh (no vtime: the
  menu's idle time-out and autoplay's virtual clock do not mix - under
  vtime the menu timed out to the credits after one frame); FLAGS
  "TPROF200.TST MENUTIME.TST" for the long frames and Setup's redraw.

### Test hooks (stage 83)
- NOADDG.TST: draw_additive's indexed source pixel by pixel (stage 21).
- ADDGCHK.TST: the grouped path and the pixel loop both, compared.
- NOADN.TST: disp_nearest's search in C.
- NOFLKEEP.TST: an item's flash frames made again at every move.
- NOMFLASH.TST: the flash frames never from UQM.PAK.
- MFCHK.TST: made at run time and compared with UQM.PAK's.
- MFPUTCHK.TST: amf_put's copy compared with UQM.PAK's frame.
- NOSETKEEP.TST: Setup's strings and pictures freed at every exit.
- NOSPLITMEMO.TST: SplitString every time.
- NOSAVEKEYS.TST: SaveResourceIndex walks the whole map.
- mkpack: NOMFLASH=1, NOSETPLN=1; scrpal: OLDDITHER=1.

### Checks
- tools/autoplay/prgcmp.sh, stage 82's PRG against stage 83's on the same
  UQM.PAK (ALT=-): **10 sessions IDENTICAL, 63 shots identical** (s01,
  s02, s03, t_menus, t_intro, t_comm, s04, t_ip, t_hyper, s12_victory).
  (The shots of the title, menu and intro differ from stage 82's pack's
  - the new dither - but not between the two PRGs.)
- MFCHK 45 / 0, MFPUTCHK 45 / 0, ADDGCHK 84 / 0 (the menu walk).
- The string bank: a host replay of setupmenu.txt (SplitString three times
  over, with plain adds mixed in) - the same positions old and new.
- The Setup shots: 5 of 5 identical to stage 82's; UQM.CFG identical
  with NOSAVEKEYS.TST and without.

## Next
- `cb_split` - the bands' splits waiting for their line - is ~30 % of the
  CPU on every banded screen (menus, title, intro, conversations): each
  split fires a line early and polls ~150-250 bytes (~600-1000 cycles).
  The colours preloaded into registers (movem) and written in the border
  would need far less of a wait; but this is the timing that took stages
  58-82 to make safe on real machines - only with DharkStar's logs at
  hand.
- The main menu's entry (~1.4 s) is mostly its two 0.5 s fades (UQM's own
  "TODO: this fade ... only makes a user wait").
- The first Setup of a run still loads and parses setupmenu.txt (0.33 s)
  and stores its strings (~0.4 s).
- The flash frames are drawn onto the shown screen without regard to the
  beam (a 140 x 27 blit ~7 ms): a pulse step can tear for one frame.
