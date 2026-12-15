# Stage 63

## Status entry

- **Stage 63 (15 Dec 2026): late band splits away from the disk, found
  and fixed in Steem SSE itself.** David: follow up on what stage 62b's
  Steem log showed - 48 late splits in the first Commander conversation
  (the one with 205 colormap transform steps), 3 in the second, 24 at the
  melee menu, none in a disk read. Hatari never showed one (s03 with full
  packs and 369 transform steps: 0). **Steem SSE 4.2.1 now runs here**,
  headless on Xvfb (tools/steemrun.sh): the first stage 62b run reproduced
  David's numbers - urquan 32, the Commander 114 (184 steps), the main
  menu 38. A ring of the PCs each late split interrupted named the cause:
  libcmini's memcpy (copy256's 11-register movem.l, ~100 cycles each)
  and nothing at a held mask. A histogram of the on-time splits' polls
  said why ~100 cycles mattered: cb_split **never waited** - in Hatari
  and Steem alike it reached its first look at the counter at or after
  the end of line L-1, so its whole margin was line L's left border. Now
  cb_split's entry does ~190 cycles less before that look (the vector
  points at it directly, the target and colours are ready, no IPL 7);
  Hatari's polls now wait 6-7 times (~200 cycles of margin). **Steem:
  the same conversations 0 late, the main menu 28 -> 4** (those 4 right
  after the test harness's own GEMDOS calls - Fopen / Fclose of
  AUTOPLAY.TXT / DUMPS.TXT through Steem's GEMDOS drive - not in play).

### How it works
- **hw.s cb_split**: was `timer_b` (bchk_on? cb_tob? cb_left? - ~74
  cycles) -> `move.w #$2700,sr` -> 13 registers saved -> `clr.b TBCR` ->
  the entry's offset, colours, cb_base, CB_LINE against hw_vis_lines
  (~110 cycles) -> the 16 colours into registers -> poll. Now Timer B's
  vector ($120) points at cb_split while a band split is next, and the
  entry is: 13 registers saved, `clr.b TBCR`, `cb_nx_col` -> the 16
  colours, `cb_nx_tgt` -> d2 (the counter's low word at line L-1's end:
  the poll reads 16 bits), poll. IPL 6 is enough: every MFP interrupt is
  IPL 6, so none can come in; the VBL (4) and HBL (2) cannot either.
  `cb_ptr` is loaded after the palette write (it was the poll's a3).
- **cb_nxt** (a1 = the next entry; d0-d1): `cb_nx_col` (CB_COL or
  hw_pal_shadow by bit 31), `cb_nx_tgt` (the offset's low word + cb_base's),
  `cb_nx_vec` = cb_split, or **cb_stop** when its line is below
  hw_vis_lines (stage 57's check, made one split earlier: cb_stop stops
  Timer B and the chain), and $120 = cb_nx_vec - or `timer_b` when
  cb_tob says the bottom border comes first. Called after each arm in
  cb_split (`.arm`, `.arml`) and by the VBL for the frame's first split.
- **The vector's other states**: the VBL without a chain (`.nocb`) and
  cb_split's `.last` (the border next) put `timer_b` back;
  timer_b_border's resume of the bands below the border (`.late` with
  cb_left) puts `cb_nx_vec` back. tb_check, timer_b_border's `.early`
  re-arm and the border itself always run through `timer_b` as before.
  hw_exit restores TOS's vector as before.
- **Diagnostics** (kept: the late path only): hw.s `hw_cb_lpc` / `hw_cb_lsr`
  / `hw_cb_lpi` - the stacked PC and SR of each late split (54(sp) / 52(sp)
  under the 13 registers), a ring of 32. adiag.c `atari_cb_lpc_log`:
  "bands: late splits at WHERE interrupted (text offset / IPL; last N):
  off/ipl ..." with every "video at" line that had late splits and at a
  conversation's end (agfx.c). Text offsets: `m68k-elf-nm -n
  port/dist/UQM.PRG.elf0` or `tools/addr2sym.sh 0xOFF 0`.
- The on-time poll histogram used to find it (polls waited, in pairs) was
  taken out again: ~60 cycles a split in the on-time path.

### UQM.LOG
- "bands: late splits at comm end interrupted (text offset / IPL; last
  N): db784/3 ..." - only when there were late splits.

### Tools
- **tools/steemrun.sh** SCRIPT OUTDIR [TIMEOUT]: an autoplay script in
  Steem SSE 4.2.1 (Linux build, `xsteem64`) on Xvfb. The game folder is
  Steem's GEMDOS drive C: with `AUTO\ZRUN.PRG` (tools/icdrun) - Steem boots
  from C: (steem.ini `BootDrive=2`) and runs C:\UQM.PRG; the run clicks
  Steem's Run button (xdotool), waits for "== quit" in DUMPS.TXT, closes
  Steem by WM_DELETE_WINDOW (tools/steem/xclose.py, python3-xlib) and
  copies DUMPS.TXT / UQM.LOG / TRACE.txt / last.png. Env STEEM, GAME, PRG,
  TOS, FLAGS, SPEECH=1, DISP (two runs at once on :98 and :99 work).
  Real time: st_cmd (New Game -> the probe -> the Commander) ~4 min, s03
  ~16 min. **tools/steem/steem.ini**: the template (STE, 4 MB, colour,
  GEMDOS C: = @GAME@, boot from C:, sound emulated but Library=0 - no
  audio device here).
- **Set-up** (stage 62b's note said Steem's Linux build segfaults here):
  it crashed in its first alert for want of X fonts - `apt install
  xfonts-base xfonts-75dpi xfonts-100dpi xdotool`, `pip install
  python-xlib`, its libcapsimage.so.5.1 linked as
  /usr/local/lib/libcapsimage.so.5 + ldconfig, `chmod +x xsteem64`.
  **TOS**: David's TOS 1.62 image halts at reset in this build ("HALT PC
  99E8943E ... Exception 2" in TRACE.txt, with or without hard drives, at
  1 or 4 MB); Steem's own tos.img (TOS 2.06) runs - the runs here are TOS
  2.06 on an STE ("machine: _MCH 00010000 (STE), TOS 206"). Why 1.62 halts
  here and not on David's Steem: not found.

## Checks
- **Steem, st_cmd** (New Game -> the probe -> the Commander's first talk,
  music + speech): stage 62b late splits 184 (urquan 32, Commander 114
  with 184 transform steps, the menu 38); a second run 68 (15 / 41 / 12);
  **stage 63: 0** (urquan 0, Commander 0, menu 0).
- **Steem, s03_starbase** (the whole session with music and speech, 17
  min real time): to its end ("== quit 0 at frame 49690", as Hatari's
  with the same packs), 957033 band splits, **0 late**; every bottom
  border opened. (Its dumps differ from Hatari's from the first
  conversation on: the real clock under speech streams differs between
  emulators - frame counts, then the seeds. The oracle check stays
  Hatari's.)
- **Steem, st_melee** (the main menu, Super Melee's menu ~25 s): stage 62b
  28 late, stage 63 4 (after the harness's Fopen / Fclose).
- **Hatari, st_cmd**: 0 late before and after; the polls now wait 6-7
  times (were 0-1: ~200 cycles of margin gained); also at 60Hz 224
  (60HZ.TST) and 50Hz 200 (L200.TST): 0 late, no hang.
- s03_starbase (Hatari): DUMPS identical to stage 62b's (957 lines), the
  11 shots identical, 851300 band splits 0 late. dbench 35.7 fps, hashes
  14 e5a1c0da, 14 d3f27555, 14 d56ac72e (as stage 62).
- DISPTEST.PRG still builds (not reshipped).

## Next
- David: copy **UQM.PRG**. In Steem the "late" counts in UQM.LOG's
  "comm bands: end" and "video at" lines should be 0 or nearly; any left
  come with a "bands: late splits ... interrupted" line - its offsets
  say what code the split interrupted.
- Real hardware: the same margin applies (Steem SSE models the STE's
  timing closely); DharkStar's "jittery picture" may have had this part.
- Remaining latency sources by size: hw_flip's IPL 7 section (~300
  cycles), the 11-register movem.l in memcpy / memset (~100). With ~200
  cycles of margin now, neither made a late split in these runs.
- Steem's TOS 1.62 halt here (a ROM / model setting?) - TOS 2.06 used.
