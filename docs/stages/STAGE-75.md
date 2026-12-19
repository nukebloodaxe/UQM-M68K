# Stage 75

## Status entry

- **Stage 75 (20 Dec 2026): the subtitle eaten by the Ur-Quan's eyes again
  (stage 74's holds took the overlay's memory).** David, testing stage 74:
  "the subtitles are glitching with the Ur Quan's eye animations again in
  the probe dialogue. That's probably an order of layers issue."

  **Cause:** it was the layer order, but the order was undone by memory,
  not by the drawing code. Stage 20's fix composes a frame that meets the
  subtitle in a scratch copy (frame, then text over it, copied back in one
  pass). That scratch copy (~22 KB) was made at the first such stamp, and
  if the heap had under 96 KB free then, the composition was switched off
  for good. Stage 74's holds are read at a conversation's start, and they
  leave too little: the Ur-Quan tune's hold (424 560 bytes) left 162 KB
  free, and the conversation's own allocations took it down to 49 KB
  under Steem (its heap is ~60 KB smaller than Hatari's here). Then every
  eye frame was drawn straight onto the subtitle.

  A second bug made the holds bigger than meant: the tune hold asked
  hold_room for the tune's length and went ahead if *any* room came back,
  then took the whole tune - past ST_HOLD_MAX (320 KB) and past the 192 KB
  meant to stay free (424 KB taken with 391 KB of room).

  **Fixes:**
  - The scratch copy is made at the conversation's start
    (atari_overlay_prep from atari_comm_begin), before any hold; if it
    cannot be had it is tried again at the next stamp, never switched off
    for good; stamps drawn without it are counted ("comm: N stamps
    composed with the subtitle, M drawn without").
  - A tune is held only when all of it fits (hold_room == the length);
    ST_HOLD_MAX 320 -> 448 KB, so the Ur-Quan's tune (414 KB) is still held
    where the heap has room for it and the 192 KB left (Hatari: yes;
    Steem here: no - it streams).

  **SUBCHK.TST** (new, a test): the subtitle's text pixels on the screen
  are noted after each animation step's redraw and compared at the next
  step's start and after its frames; changes are logged ("SUBCHK: after
  the frames: N of M text pixels changed at x, y"). Slow (a pixel at a
  time). Screenshots could not show this - the eyes' white glints look
  like text to a picture compare.

  **Results:** Steem, the probe talk with the stage 74 test folder and
  SUBCHK (which itself takes 48 KB, enough to tip stage 74 over): stage 74
  9 of 13 checks after the frames bad (up to 564 text pixels gone at x
  93-161, the eyes), 0 stamps composed; stage 75 0 bad, all composed.
  Without SUBCHK: 1787 composed, 0 without. Hatari t_comm: 0 bad (1677 +
  1665 checks). st_cmd (8 MHz, test folder): 0 late, 0 starved, 414 stream
  reads, tune 414 KB + 3 speech tracks held, largest block 556 KB after
  the conversations; s03 DUMPS and shots identical to stage 74.

  **Seen on the way (not changed):** at a page change the old text is
  wiped (the alien's rows drawn again) and the new one drawn over a few
  frames: Steem's picture shows one frame with the old text half wiped or
  the new one half drawn (eval/stage75_steem_pagechange.png). The PC
  draws into a back buffer; here it is a tear of a frame or two per page.

### How it works
- agfx.c: ovl_scratch (new_planar 320 x OVL_H), atari_overlay_prep,
  ovl_nomem; ovl_compose no longer checks the heap or sets ovl_off.
- asnd_dma.c: asnd_music_play's hold test `== st_end`; ST_HOLD_MAX 448 KB.
- comm.c UpdateAnimations: atari_ovl_check (0) at the step's start,
  atari_ovl_check (1) after the frames, atari_ovl_snap at its end (both
  nothing without SUBCHK.TST).
- Finding it: tools/steemrun.sh with SPEECH=1 and the stage 74 test
  folder, and a 50 fps x11grab of Steem's window (ffmpeg -f x11grab), then
  SUBCHK in the game.

## Checks
- Steem probe talk (SUBCHK): 0 bad; composed with 0 drawn without.
- Hatari t_comm (SUBCHK): 0 bad.
- st_cmd: 0 late, 0 starved, holds as stage 74.
- s03_starbase: DUMPS and 11 shots identical to stage 74's.

## Next
- David / DharkStar: the Ur-Quan conversations' subtitles (and UQM.LOG's
  "stamps composed ... drawn without" line: 0 is right).
- Page changes: the wipe and the new text as one pass (compose the new
  page off screen like the frames) if the tear shows on hardware.
- Holds: what a conversation allocates after its start (~110 KB here) -
  HOLD_KEEP may want to be larger on a machine with less free.
