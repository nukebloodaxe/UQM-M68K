# Stage 9

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 9 (11 Nov 2026, evening): StampFill fixed, loading, credits,
  setup.**
  1. **Bug fixed: every StampFill was a solid rectangle**, unclipped:
     warp-in trails (orange/red boxes across the arena and into the
     status panel), shield/cloak/flash effects, and DrawFilledStamp in
     menus (melee build picker, status panel, shipyard...). blit()'s
     solid-fill fast path ignored the source mask. Now the sprite's shape
     in one pen, clipped to the context (`atari_stampfill`, BLiTTER
     `blt_fillmask` = 4 mask passes with OP 7 / 4 per plane, CPU
     `fill_mask_cpu`; covered by the blitter self-test). NOBLIT gives the
     same pixels.
  2. **Loading: title 9.5 s -> 4.7 s, melee menu 31 s -> 14.4 s** (Hatari,
     from launch); a ship for battle ~2.1 -> ~1.7 s. Needs the new
     UQM.PAK (format "UQP2", font bundles, planar screen pictures): an
     older pack is refused with a message. See "Stage 9".
  3. **Bug fixed: the credits had no text** (known issue 5): libcmini's
     sscanf counted `%n` as an assignment, so credits.c's
     `2 != sscanf (s, "%d %31s %n", ...)` rejected every block. Fixed in
     tc/cmini (doscan.c). Then the text frames needed SDL's colour key on
     planar canvases (`pkey`, see "Stage 9"): the credits now scroll over
     their starfield (CREDITS.TST shows them from the main menu).
  4. **Setup** shows only what works on the STE (no graphics/advanced/
     resources pages, no speech/remix choices).
  Battle unchanged: state hashes identical to stage 8 on all 5 scenarios,
  seeded base 37.4-37.5 fps; soak clean (65000 frames).

## Details: Stage 9 (StampFill, loading)
- **StampFill** (tfb_prim.c -> agfx.c `atari_stampfill`): screen, unscaled
  -> clip to the context ClipRect (and menu band), planar version from
  `stamp_canvas` (the one the stamps use: filled and normal draws of one
  image share the cache), `blit` mode 1 with a masked source ->
  `blt_fillmask` (blitter, groups x rows >= 3) or `fill_mask_cpu`.
  Images without a mask (or mask_full) still go to afill. The blitter
  self-test does every 3rd case as a fill. `FRZnnn.TST` (nnn <= 60, e.g.
  FRZ016.TST) holds battle frame nnn of the seeded battle; `tools/
  frzshot.sh PRG N OUT.png [flags]` takes the picture (warp-in: 14-24).
  BENCH logs "start, frames 1-100 in N ticks (longest L, frame F)": the
  longest is frame 2 (~0.57 s, the first DoBattle: ships appear).
- **Pack hash** (auio.c `phash`, mkpack.py `fnv()` - name kept): djb2 xor
  h = h * 33 ^ c from 5381; header "UQP2" (a "UQMP" pack is refused with
  "rebuild it with tools/mkpack.py"). FNV cost ~15k cycles a lookup.
  MUSIC.PAK / MUSIC3DO.PAK keep FNV (asnd_dma.c has its own): the sound
  packs did not change. `vjoin_simple`: base + '/' + rel copied when
  neither has upper case, '\\', '.'/'..'/empty components (host-checked
  against vjoin on 260k combinations).
- **Default LUT at build time** (`tools/mklut.py` -> src/atari/alut_def.h,
  from apal.c): atari_set_palette copies it when the palette is the one
  recorded there, else build_lut (now with candidate pruning). LUTCHK.TST
  still checks the table (0 bad). Re-run mklut.py after changing def_pal.
- SetColorMap: the 136 PLUTs via `atari_native_plut` (ablit.s) instead of
  a call per colour (1.4 s). PropFile_from_string (the .rmp indexes):
  pointer scan, inline space test (same semantics). Font glyphs: "%x."
  parsed by hand (sscanf 1 s), GetFontCharData reads the index bytes
  directly (opaque_any per pixel 1.6 s). make_pre: each row's five longs
  shifted one bit per shift step (host-checked equal; 1 s -> 0.4 s).
- **Self-tests** cheaper by default (same checks, SELFTEST.TST = the full
  sets): xorshift16 data and mulu.w ranges instead of LCG + `%` (mixer,
  c2p), blitter test on 128-pixel-wide canvases with a new sprite every
  8th case, memcmp 200 cases, c2p 16 trials. Their times are logged:
  "self-tests (5 ms ticks): c2p 31, memcmp 28, square_root 36, blitter
  164" and the mixer's.
- **Splash** (fmv.c): after loading, wait only for what is left of the PC's
  3.5 s (fade-in + 3 s) since it appeared - the STE loads for longer than
  that, so no extra 3 s.
- libcmini free(): starts its address-ordered search at the last freed
  block when that lies below (`_mchunk_hint`, reset when malloc/realloc
  unlink it); same blocks as before (heap lines identical).
- Tools: `loadtime.sh [PRG] [flags]` (heap lines with times + menu
  screenshot /tmp/lt_menu.png), `profload.sh [OFF [N]]` (profile from
  START=atari_startup (STARTN) to the Nth OFF call; CALLERS=1), 
  `profsum2.py` (seconds per function), `incl.py HPLAY.LOG FUNC...`
  (inclusive seconds from the callers table), `sym.py ADDR...`. Hatari
  breakpoints with count 1 (`:1`) did not start/stop the profile here:
  use 2 or more.
- **Screen pictures planar in the pack**: mkpack appends "PLN0" + the
  picture's planar words (pen = index & 15) to a SCREEN_PICS AIMG;
  LoadFromFile makes it the planar cache (`preplanar`), planar_of returns
  it for a spal picture drawn without a colormap whatever the palette
  version; invalidate() drops the flag. SetTransparentIndex to the index
  the canvas already has no longer invalidates (the .ani loader's "-1"
  did). Title and main menu screenshots identical to stage 8. C2PLOG.TST:
  logs conversions of 8000+ pixels.
- **Font bundles**: mkpack writes `_bundle/<dir>.fon` = "AFNB" u16 count,
  per glyph u16 code (hex prefix of the file name, <= 0xffff), u32 len,
  AIMG (even padded); _GetFontData (gfxload.c) uses it when present (no
  directory listing, one read; `atari_canvas_from_aimg` decodes from
  memory), else the old per-file path. 28 fonts, 2.3 s -> ~0.4 s.
- **Per-file overhead**: auio_load reads a pack file straight into its
  buffer (no stream/stream buffer); `pack_find_rel` hashes only the
  relative name, going on from the directory handle's cached hash (djb2
  streams) when vjoin would copy it unchanged; .ani lines parsed by hand
  (`atari_scan_ani`, sscanf semantics for these lines).
- **planar_of**: a partial last group is converted in the same c2p call
  as the row when the bytes past the row's end are still inside the image
  (their bits cleared after; was a padded copy + a second call per row),
  no memset of planes/mask before an indexed conversion (every word is
  written), the pen table of a colormapped image is reused from the last
  one with the same (colormap, pen serial). Arena frames pixel-equal.
- "ship N loaded in M ms" in UQM.LOG for each battle ship (spawn_ship).
- **Colour keys** (SetTransparentColor): an RGB canvas remembers its key
  (`rgbkey`/`key`: pixels of that colour written later are transparent
  too, as SDL's colour key); a planar canvas gets `pkey` = key pen + 1 and
  planar_of returns `pkey_canvas`: a cache with the planes minus the key
  pen's pixels and a mask, rebuilt when the canvas was written since
  (`kdirty`, set by KD() at every TFB_DrawCanvas_* that writes and in
  blit()). Keys are pens here, so a key that is not black also eats
  picture pixels of that pen: the credits' screen copy (keyed bright blue
  on the PC for the outtakes window) is not keyed on the STE but drawn
  around the window (credits.c). Font bundles skip non-AIMG files (2 .xpm
  in pt13.fon).
- libcmini sscanf: `%n` no longer counts (C standard); resinit.c's colour
  parsing uses `>=` and was not affected.
- **String tables** (getstr.c `_GetStringData`): the resource is read
  whole and split into fgets-like lines (through '\n', <= 1023 chars) by
  pointer; same bookkeeping. `STRHASH.TST` logs a hash per table,
  `STROLD.TST` uses the old loop: all 26 start-up tables equal.
- Soak (stage 9 build, 400 s host): 65000 frames, 118 ship loads, heap
  635-700 KB free, 0 resyncs, no warnings.
- **Setup** (setupmenu.c): the main page lists PC/3DO options, Sound,
  Configure Controls, Quit. Hidden on the STE: Graphics (resolution,
  aspect, window, gamma, scaler, scanlines), Advanced (FPS, audio driver,
  resampler quality), Resources (a placeholder on the PC too), and on the
  Sound page the speech volume, speech and remix choices (no speech
  player / remix packs yet - put them back with the speech player). The
  values stay in UQM.CFG.
- Where the melee menu's 14.6 s go now (from the title at 4.7 s): splash
  loading ~7 s (LoadMasterShipList 2.1, InitSpace 2.5 with the battle
  graphics' conversion 1.4, string tables 1.6, fonts ~0.4), Melee() 2.7 s,
  fades. A battle ship: ~0.9 s conversion (planar_of + pre-shift, 130
  images), ~0.6 s its ~140 files. Battle's first frame (0.57 s): the
  status panel (InitShipStatus 0.28 s: 188 small rectangles, stamps),
  captain windows 0.1 s.
