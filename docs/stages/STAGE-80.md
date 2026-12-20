# Stage 80

## Status entry

- **Stage 80 (21 Dec 2026): the text path's per-character bookkeeping in
  assembler.** David chose stage 79's option 2 ("Fixing 2 is a good
  call") and asked whether a quad-tree would do for option 1 (the
  collision broad phase) - see "Option 1" below.

  **Before** (stage 79, a setup menu key-press redraw, Hatari 8 MHz): per
  character TextRect ~630 cycles, _text_blt ~1.1k, atari_text_char ~1.6k
  around atext's ~1.6k of pixels - the bookkeeping cost twice the drawing.

  **What changed:**
  1. **agame.s atext_run**: font.c _text_blt's character loop for a plain
     string with agfx.c atari_text_char's usual path inline - the ASCII
     page's frame by index, BoxIntersect against the string's clip, the
     glyph clamped to the backing, its row clip, the glyph-mask cache
     probe, atr_mark when the screen records draws, the canvas' solid =
     -1, atext. A glyph clipped sideways or not cached goes through
     atari_text_char itself (atr_char_c); a byte over 127 hands the rest
     of the string back to font.c's loop. agfx.c atari_text_run sets the
     job up once a string and only for the plain case (no gradient rows,
     no string mask, not probing, no colour-key canvas, planar).
  2. **agame.s atextrect_run**: TextRect's loop over ASCII characters,
     its state (the character read ahead, the count, CharCount's cut at a
     NUL, top / bottom / width, the advances) in and out; it stops before
     any step that needs a character over 127.
  Both: NOATR.TST - font.c's loops as before.

  **Results** (Hatari, 8 MHz, tools/menutime.sh, ticks of 1/840 s,
  stage 79 -> 80): the setup page **609 -> 571**, key-press redraws **155
  -> 135, 142 -> 122, 117 -> 101, 185 -> 156, 113 -> 105** (-7 to -16 %);
  a profiled key-press redraw 0.709 -> ~0.60M cycles. The screenshots the
  same bytes. A game's load (status panel text) 1.108 -> 1.094 s.

### How it works
- agame.s: atext_run (struct atr_job, offsets _Static_assert'ed in
  agfx.c), atextrect_run (font.c's struct R, in TextRect).
- agfx.c: atari_text_run (the job from txt, gcache, mark_rows; returns 0
  when the plain case does not hold), atr_char_c, atr_mark, atari_noatr.
- font.c _text_blt: after the string-mask set-up, atari_text_run on the
  ASCII page (pageStart 0), then the old loop from where it stopped;
  TextRect: atextrect_run after the first character is read.

### Test hooks (stage 80)
- NOATR.TST: the C loops of _text_blt and TextRect.

### Checks
- menutime.sh's two screenshots identical to stage 79's.
- tools/autoplay/prgcmp.sh, stage 79's PRG against stage 80's, ALT =
  NOATR.TST: **15 sessions IDENTICAL both ways, 92 shots identical**
  (s01, s02, s03, s04, s13, s15, t_comm, t_races, t_menus, t_intro,
  t_lander, t_ip, t_hyper, t_sell, t_saves) - text is on nearly every
  shot.

### Option 1: a quad-tree for the collisions?
It would work, but it is not the best fit here. With 30-100 elements
moving every frame the tree is rebuilt or re-filed each frame, and on a
68000 the pointer chasing and node bookkeeping eat much of what it saves;
a sort on x with a sweep (or a coarse uniform grid) culls nearly as well
for a few compares an element. The arena wraps (a torus): a grid or an
x-sort wraps its index, a quad-tree must file an element near an edge
twice. And the hard part is not the structure: ProcessCollisions
pre-processes an element when the scan reaches it, and a collision moves
elements, so any broad phase can only be a conservative filter - a pair
skipped only when it cannot touch even after those changes, the pairs
kept visited in the old order - checked against the oracle's sessions.
Planned shape: an x-sorted index rebuilt per frame with a margin of each
element's possible move, used by acoll_skip to jump over the elements
that cannot reach e.

## Next
- David / DharkStar: menus and other text quicker (setup menu key
  presses ~13 % on average); everything looks as before. If any text
  looks wrong: NOATR.TST.
- Option 1 (collision broad phase) as planned above, if David wants it.
- The text set-up left per string: atari_text_begin_on's contrast test
  (~10k cycles a string: 12 sampled pixels, divides).
