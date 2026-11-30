# Stage 10

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 10 (12 Nov 2026, night): David's play-test findings.**
  1. **Main menu highlight was an opaque black box** around the flashing
     item. UQM's flash overlays (restart.c) and highlights (melee ship
     pick, the game's SIS menus) draw with DRAW_ADDITIVE, which the STE
     treated as a plain copy. Now `draw_additive` (agfx.c): target +
     source * factor / 255 per pixel, black source pixels unchanged,
     nearest pen of what the screen shows (the picture's own 16 colours
     when one is up). In 16 colours the PC's steps vanish, so small
     factors (|f| < 128: the menu's +-3/16) are doubled - the item
     pulses dark grey -> grey -> white over the picture - and a factor
     above 1.0 also lifts the cell towards white (+76 at 1.5).
  2. **Melee ship-pick cursor was invisible** (same cause: 1.0 <-> 1.5
     times brightness copied as is). Now the cell under the cursor turns
     light blue (blue panel -> light blue, icon brighter).
  3. **Specials work** (checked): Syreen's Siren Song (AI and human),
     crew pods drift as green pixels as on the PC; a human's Right Shift
     reaches the ship (CREWLOG.TST log: "special: player 0 pressed",
     energy drops). The Song only acts on an enemy within 208 pixels
     (display) and costs 5 energy; the crew must then be flown over.
     Controls: keyboard player Right Shift or keypad 0; joystick pull
     back (fire is ignored while pulled back).
  4. Credits: text was transparent in Hatari here (stars between the
     letters) - if Steem shows boxes, a screenshot please.
  5. **Loading:** a ship for battle **~2x faster** (seeded pair 2045 /
     1695 ms -> 919 / 800 ms; soak: 2604 -> 1159, 2970 -> 1104 ms),
     melee menu **14.0 -> 11.9 s** from launch. Needs the new UQM.PAK
     (older packs still work, just slower). See "Stage 10".
  Battle unchanged: state hashes identical to stage 9 on all scenarios
  (base 37.3 fps), arena frames pixel-equal (frzcmp, new pack v old).

## Details: Stage 10 (play-test fixes, loading)
- **Additive draws** (agfx.c `draw_additive`, from TFB_DrawCanvas_Image
  for DRAW_ADDITIVE, unscaled): per pixel, target colour (planar: the
  colour the screen shows for its pen - `spal_col` when a picture palette
  is up) + source * f / 255 (+ lift for f > 255), clamped, then
  `disp_nearest`. Black source pixels are skipped unless lifted.
  |f| < 128 is doubled (16 colours). Used by flash.c: overlay (main
  menu), highlight (melee pick, sis.c menus). mode_skips still skips
  f <= 0 on the screen paths (atari_stamp etc.): nothing draws additive
  straight to the screen.
- **Hatari screenshots and flashing:** hplay's `shot` takes ~1.1 s, about
  a multiple of a 2/16 s flash period - several shots can show the same
  phase. Use uneven waits (0.05, 0.33 ...) when checking a flash.
- **PLN1** (mkpack.py `planar_def`, `planar_wanted`): frames of ships'
  -big/-med/-sml animations and base/battle/ carry "PLN1" + planes +
  mask words after the indices, pens from the default palette's LUT
  (alut_def.h, parsed by mkpack - re-run mkpack after mklut). agfx.c
  takes it as the planar cache when atari_pal is the default
  (`pal_default`), sets `cache_pens` (the image palette's pens, interned,
  memo by palette): ships are drawn through colormap 1, and planar_of
  now first compares the colormap's pens with cache_pens over the whole
  palette (memcmp) before the old used-index scan (that scan of every
  pixel was 0.3 s a ship). `PLNCHK.TST`: each PLN1 is compared with a c2p
  conversion ("PLN1 check: N images, 0 differ" in the heap lines; 471
  checked). `NOPLN1.TST` ignores them; `NOPLN1=1` env: mkpack leaves
  them out. Icons/captain pictures are left out on purpose: their planar
  caches would be made at load even when never drawn (-38 KB of heap at
  the melee menu when they were in).
- **.ani bundles** (mkpack `_bundle/<ani path>`, ships and battle dirs,
  <= 64 KB = ANI_BUNDLE_MAX, 293 of them): "AANB" u16 count (= the .ani's
  lines), per line u32 len (bit 31: same palette bytes as the previous
  image of the bundle) + AIMG. gfxload.c `_GetCelData` still parses the
  .ani text (hot spots, colormap) and takes image k from the bundle (no
  pack lookup, no read per frame, no palette compare when flagged; the
  flag only counts if the previous line made an image). The single files
  stay in the pack (fallback: bundle missing, count mismatch, malloc
  failure). `NOANIB.TST`: file by file. asnd_poll per image (the per-file
  reads used to poll the music read-ahead: a soak starved once without).
  Pack 16.2 -> 21.6 MB.
- **Melee menu:** Melee() sets `meleeStarted` while LoadMeleeConfig sets
  the saved teams (UQM repaired the fleet value - a whole-screen draw
  clipped to 29x13 - after every ship: 20 repairs, InitMelee redraws all
  anyway); RepairMeleeFrame's DrawTeams skips ship boxes outside the
  repair rectangle (team loads from the menu).
- Where a ship's ~0.9 s go now: .ani text lines (uio_fgets ~0.12 s),
  calloc/malloc (~0.2 s: libcmini's first-fit list walk, ~16 nodes a
  call, ~100 cycles a node), canvas set-up and copies, new_planar
  (0.1 s). Melee menu (11.9 s): self-tests ~1.6 s (blitter 0.82 s),
  splash minimum, ship list 1.4 s (25 x icons + strings), InitSpace 1 s
  (make_pre 0.4 s: the pre-shifted copies could also come from the pack),
  string tables ~1 s.
- Test flags: `HEAVY4.TST`, `CREWLOG.TST`, `PLNCHK.TST`, `NOPLN1.TST`,
  `NOANIB.TST`.
