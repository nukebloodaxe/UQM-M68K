# Stage 8

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 8 (11 Nov 2026, afternoon): start-up, loading, title and main
  menu colours.**
  1. **Start-up 2 min 20 s -> 9.5 s to the title** (emulated time from
     launch). The BLiTTER self-test alone took **130 s** of black screen
     (a 32-bit LCG through `__mulsi3` ~5000 times a case and libcmini's
     byte-loop `memcmp`, 400 cases); `build_lut` made 196608 `__mulsi3`
     calls per palette change (~7 s). Now: per-gun distance tables (adds
     only, LUT identical: `LUTCHK.TST`), `memcmp` in asm (ablit.s, checked
     at start-up), short self-tests (`SELFTEST.TST` = the long ones).
  2. **Loading:** melee menu reached at 33 s (was ~49 s + the 130 s).
     Path joining in one pass, FNV hash without multiplies (both checked on
     the host against the old code, 3 million paths), an 8 KB read window
     over UQM.PAK for small files (one GEMDOS read - on a real disk one seek
     - instead of one per font glyph / .ani / string table), `uio_fgets` by
     runs, log lines below Info no longer formatted or written, the
     per-file "'x' -- N bytes" lines now Debug. Ship load: consecutive
     frames with the same palette reuse its interned table.
  3. **Palettes trimmed** in UQM.PAK: the transparent index is the first
     after the colours (was 255 of a padded 256-entry palette): -2 MB, and
     ~25k cycles less per image at load. Arena frames pixel-equal.
  5. **Intro slideshow** (New Game): its 7 slides in their own colours
     too, subtitles mapped to each slide's palette (they fade blue ->
     white). **Bug fixed:** every subtitle drew as solid white boxes -
     slides.fon glyphs are RGB without alpha (now coverage = intensity as
     on the PC; one glyph each in kohrah/micro/tiny/urquan.fon had the same
     fault).
  4. **Title and main menu in their own colours** (`tools/scrpal.py`):
     16 STE colours fitted per picture (black and white kept), Floyd-
     Steinberg dithered offline; the runtime shows them in hardware only
     (see "Stage 8"). Battle unchanged: seeded base 37.5 fps, state hashes
     identical on all 5 scenarios, arena frames pixel-equal to stage 7.

## Details: Stage 8 (start-up, loading, screen palettes)
- **Where start-up went** (Hatari profile, `b pc = atari_startup` to the
  second `atari_heap_log`): stage 7 spent 130 s in `blt_selftest`, ~7 s per
  `build_lut`, 4 s in the sound mixer self-test, ~1 s in square_root's.
  Every heap line now ends with "(t N s)": time since launch ($4ba; in
  the battle's lean mode it runs on, so compare within the menus).
  Now: kernel (title) 9.5 s, melee menu 33 s (MELEE.TST; the splash shows
  from 9.5 s while BackgroundInitKernel loads: fonts 5.5 s, ships for the
  melee menu 4 s, string tables 3 s, InitSpace 4.5 s).
- **Self-tests:** blitter 48 cases (xorshift16 data, a new sprite every
  4th case, a new background every 8th), square_root every 9th of its 4000
  cases, mixer every 3rd / 4th case (all ops and sizes still met), memcmp
  600 cases (sign, alignments, lengths). SELFTEST.TST = the full sets.
  The blitter self-test still decides whether the blitter is used.
- **build_lut** (agfx.c): dr/dg/db[level][pen] tables, then per (r, g) the
  partial sums, inner loop over b and 16 pens with adds only: ~0.17 s.
  Same first-best tie rule as nearest() - `LUTCHK.TST` compares the full
  LUT with nearest() for the default and 20 random palettes ("lut
  self-test: 0 bad").
- **Pack reads** (auio.c): `pack_read` serves reads under 4 KB from an 8 KB
  window (sector-aligned, refilled on a miss); larger ones go straight to
  GEMDOS. `fnv` = h * (2^24 + 0x193) with shifts and two mulu.w;
  `pack_find` is still ~15k cycles a call (the hash runs per character):
  a cheaper pack hash (e.g. djb2) would need mkpack + auio together.
- **AIMG palettes** (mkpack.py): RGBA-derived images put the transparent
  index right after their colours (palette len + 1 entries, the extra one
  black as the old padding was), so GetTransparentColor and
  SetTransparentColor answer the same. Indexed PNGs keep their palettes
  (colormaps index them).
- **Screen pictures** (tools/scrpal.py, agfx.c `pic_palette`): pictures
  in SCREEN_PICS (title.png, newgame-000.png) are stored as indices into
  16 fitted STE colours (k-means on 12-bit colour bins weighted count^0.5,
  so the logo's yellow and the thrusters' green get slots; near-black left
  to the fixed black; FS dithering, serpentine, the runtime's 3/4/2
  weights), AIMG trans = -2. At load: `spal`. Drawn to the screen
  (atari_stamp, TFB_DrawCanvas_Image), such a picture converts with pens
  = indices and makes `push_palette` use its colours instead of
  atari_pal - the LUT, atari_pal and every cache stay on the default
  palette. (First try changed the LUT: the kernel pre-converts battle
  graphics while the title shows, those caches went stale and the first
  battle re-converted them: -2% in the benchmark.) Any other picture of
  288x180 or more puts the default colours back; the hardware palette
  changes after the picture's blit, so the old picture never shows in the
  new colours for longer than that. Black = pen 0 and white = pen 1 in
  both palettes: the menu's white text frames, the flash highlight (it
  captures the screen and redraws it through the default LUT - the same
  pens) and the version string are right. Other colours drawn over such a
  picture would come out in the picture's colours (the "mouse not
  supported" popup over the main menu, rare). restart.c: leaving the main
  menu with its palette showing fades to black (1/8 s), clears, puts the
  default colours back. `NOSPAL.TST`: pictures without their palettes.
- **Intro slides (done):** cutscene/intro title-001/002 and intro-001..005
  are SCREEN_PICS. Text over a picture palette: `atari_text_begin` takes
  the backing's colour and picks the nearest of the picture's 16 (3/4/2
  weights) - the subtitles' TFC -> white fades stay in the slide's colours.
  (Text through the general glyph path, i.e. clipped sideways, still uses
  the default pen.) `atari_pic_palette_leave` (agfx.c), called when the
  main menu or a slideshow ends: fades the hardware palette out over a few
  VBLs without touching UQM's fade level, clears the screen, default
  colours back - the game after the intro (Sol, no full-screen picture)
  comes up right. Not done: the ending/victory slides (victory1/2 are
  animations: one palette per frame would flicker - fit one palette per
  .ani), credits background.
- **Font glyphs without alpha** (mkpack.py): an RGB glyph inside a .fon
  directory gets coverage (2r + 4g + b) / 7 like UQM's SDL
  GetFontCharData; before, it was fully opaque (white boxes in the intro).
- Harness note: `hplay.sh`'s `key 1` does not reach the game as Esc
  (Setup and the intro ignored it); use scripts that select with Return or
  let a sequence run out.
- Tried: a pack-wide hash change, not done (see above). Test flags added:
  `SELFTEST.TST`, `LUTCHK.TST`, `NOSPAL.TST`.
