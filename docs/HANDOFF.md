# UQM (Star Control II) -> Atari STE: handoff

Read this first in a fresh session. It holds what is always needed: the
decisions, where things stand, how to run and build, the hard-won facts
and the known issues. **Each stage's own record** (its Status entry, the
"Next" list written after it, its details section) is in
`docs/stages/STAGE-NN.md`; the tools and folder layout in
`docs/TOOLS.md`. Evaluation: `UQM-STE-EVALUATION.md` (also in the Project
as `claude/uqm-ste-evaluation.md`).

(Stage 38 split the old single HANDOFF.md, 355 KB, this way. Nothing was
dropped: `cat docs/stages/STAGE-*.md` has every stage entry and details
section word for word. When a stage ends: write its STAGE-NN.md, add a
line to the index below, replace "Where things stand" and "Next".)

## Decisions (David, 8 Nov 2026)
1. Architecture: UQM's C code cross-compiled + a vasm hardware kernel.
   Hot spots (melee AI, blits, mixer) move to assembler as needed.
2. (28 Dec, stage 94: and a 320 x 200 layout, Setup -> Display.) 320x240 via
   bottom-border overscan (PAL 50 Hz forced). Re-evaluate
   other display options at the end of the project. (Stage 40: a 60 Hz
   option in Setup -> Display, 224 lines - the most a 60 Hz frame holds.)
3. Melee frame-rate floor 12.5 fps on an 8 MHz STE; R&D to raise it later.
4. 3DO speech: optional extra pack, streamed.
5. (9 Nov) Battle Speed "Real Time" is a menu option, off by default.
6. (11 Nov, after David pointed at Iron Seed's final audio) Sound: music
   pre-rendered and streamed, 12517 Hz mono, effects mixed on top.
7. (11 Nov, stage 7) Sound packs in four variants - 12517 / 6258 Hz x
   mono / stereo - and the player downloads the one they want (Iron Seed:
   user choice is key). 12517 mono is the default. David approved the
   stage-6 music/effects balance (cap.wav).
Goal now: something **playable** first (Super Melee), then grow.

## Where things stand (after stage 98)
- **Playable from start to end** on a 4 MB STE (Hatari, TOS 1.62 US): Super
  Melee (36.2 fps seeded benchmark - stage 57: 36.4 before its per-frame display checks - 24 fps real play), the whole adventure,
  the ending, outtakes and credits. 3DO music and speech as optional packs,
  planet surfaces as an optional pack (SURF.PAK).
- **Checked against the original**: 66 scripted sessions run IDENTICAL on
  the STE and the Linux oracle (pristine UQM 0.8.0 + the same autoplay
  code): every dump of game state, every frame count. See STAGE-14 (the
  method), STAGE-37 / STAGE-38 / STAGE-39 (the last full sweeps). With s02
  and t_ships every one of the 25 ship types has flown in Super Melee.
- **David's tests in Steem** (latest, 5 Dec 2026: stage 51 - hyperspace
  "a very acceptable speed", dialogue too, planets fine; two findings,
  fixed in stage 52: the cargo window at Hayes' mineral sale in the
  alien's band colours, and Earth's orbit entry long enough to look like a
  crash). Earlier (26 Nov): stage 37's lander
  cursor and Starmap passed; the ending (credits' border) not reached yet.
  His observation for stage 39: the banding "paused" when a conversation
  ended (the alien's picture stayed in the plain palette's colours while
  the next screen loaded) - now the window goes black with
  "Communications terminated" in red first (STAGE-39).
- **Real hardware** (stage 57): the first two reports (Atari-forum, 10
  Dec 2026) - DharkStar's 1040STE (TOS 1.62 DE, 50 Hz, SC1435): good speed
  but flickering streaks, a jittery picture, an unclear bottom edge;
  DarkLord's Mega STE (TOS 2.06 US, 60 Hz desktop): first screens
  appearing and disappearing, glitches, black screens for seconds on
  every screen. Neither sent a log. Stage 57 added the logging that can
  tell the causes apart ("Reading a real machine's video lines" below),
  a 200-line picture without the border trick, the desktop's rate as the
  default and the border switch centred in its safe stretch. **Stage 58:
  DharkStar's first log** (50 Hz, 200 lines, Alternate held): the STE
  itself clean (every frame 246 ticks, no register writes), the streaks
  on the title and the menu only - band splits late in disk reads, 9 %,
  up to 20 lines (a late split delayed the rest of the frame; the music's
  stream reads placed blind in the borders). In Hatari's model of his
  disk (title and menu, 60 s): 50Hz 200 10382 -> 7010 late, the latest
  18 -> 7 lines; 50Hz 240 11815 -> 8707 and lost borders 105 -> 45; 60Hz
  224 lost borders 42 -> 52 (its weak point); 0 late, 0 lost without slow
  reads (STAGE-58). DarkLord's log not yet. Earlier: stage 38 hardened the one thing Hatari
  and Steem can never show: a hard disk driver holding interrupts during
  reads (measured on two real machines by Iron Seed's HWCHECK) would cost
  the bottom border and band splits; reads are now timed and, on a slow
  drive, placed where the raster timing allows (STAGE-38). A real-STE
  UQM.LOG's "disk:" lines will say how slow the disk is.
- What a player still waits for (Hatari, 8 MHz): a system entry from
  hyperspace ~0.86 s (stage 50: was 1.43 - the IP graphics kept between
  systems), a hyperspace entry ~0.73 s (stage 50: was 1.26 - the
  flagship's hyperspace frames pre-converted in UQM.PAK); orbit entry ~1.9-2.1 s
  with SURF.PAK before the fly-in (stage 44: was 3.1; stage 45 -0.13 s;
  stage 49: -0.9 to -1.1 s on a world with many colours, each world's
  orbit palette and shade searches made offline in UQM.PAK; stage 52:
  Earth, a shielded defined world, 18.7 -> 5.9 s on the real clock),
  the status panel's full redraw at every big transition (stage 45: put
  back from a snapshot when unchanged - ~0.05 s less), the starbase's
  screens (stage 46: a second visit of the outfit 1.6 -> 0.8 s, of the
  shipyard 1.5 -> 0.6 s; a return to the starbase's menu ~1.5 s, most of
  it the transition - stage 47: -0.19 s), a conversation's subtitle page
  (stage 47: the alien's animation held 0.2-0.38 s, was 0.31-0.52; stage
  48: ~1/5 less again), the load screen
  and a game's load ~3.35 s of work to the first IP frame (stage 44: was
  4.0; a real disk also saves ~2200 one-byte GEMDOS calls), a
  conversation start ~1.0-1.6 s to its third talk frame (stage 48: the
  alien's frames come converted in UQM.PAK - the probe 2.57 -> 1.56 s,
  Hayes 1.99 -> 1.40 s; most of what is left is loading the frames'
  indexed images, the font, the string tables; stage 49: the .ani lines
  in assembler), a system entry (above),
  the shipyard / outfit screens ~1.5-2.7 s, a battle ship's load 0.6-1.3
  s (image decoding, pre-shifted copies, mallocs); frame rates:
  hyperspace 14-16 frames drawn a second on the real clock (stage 51: was
  9-10.5 - its Real Time pacing skips drawing when behind, and a frame
  not shown still cost the radar; logic at 24), the lander ~19 fps
  (Smooth), the last battle ~13.7 fps (81 ms a frame of work under
  autoplay).
- **60 Hz** (stage 40): Setup -> Display -> 60 Hz keeps the bottom border
  open at 60 Hz: 224 of the 240 lines, chosen by screen (STAGE-40: the
  GLUE's 60 Hz frame cannot hold more). 50 Hz stays the default.
- **Stage 41**: the intro's music plays to the end (a MOD that loops by
  itself keeps looping when played once, as the PC's MikMod does); the
  setup page with Battle Speed, Lander Speed and Display is "Atari STE
  Options"; a 60 Hz top border does not exist to open (STAGE-41).
- **Stage 42**: hyperspace's star field keeps the layers' offsets as the
  battle's does (each twinkling star with its own frame); a full
  pre-shifted pool gives up the copies of earlier screens (hyperspace's
  stars had none); MUL16 kept as one muls.w; the alien's background
  without a row copy (Hayes 1.95 -> 1.84 s); a ship's load -6 % (planar_of's
  pen check remembered, calloc's mulu.w) (STAGE-42).
- **Stage 43**: a fade's palette push without __mulsi3 / __divsi3
  (system entry 1.70 -> 1.40 s with the orbits' points in one call); a
  conversation's strings left in their parse buffers (Hayes -0.1 s);
  small canvases in one block with their planes / mask / indices (a
  ship's load -7 %); the shield halo over the sphere as on the PC
  (known issue 8 closed: the BLiTTER's picture equals the CPU's);
  libcmini fast bins written but off (FASTBIN.TST: they fragment the
  heap) (STAGE-43).
- **Stage 44**: the orbit entry's surface phase -0.3 s (the orbit
  palette's distances from tables, ap_pair_n's searches in assembler
  shared with ap_shade_row, a dithered picture's pairs only for the
  colours it has, ap_setup_fast's texel offsets); host files (saves,
  UQM.CFG, teams) through a 2 KB buffer - the save game was one GEMDOS
  call a byte - and the byte reads' per-call costs (a load 4.0 -> 3.35 s)
  (STAGE-44).
- **Stage 45**: the status panel's fixed part (DeltaSISGauges' full
  redraw) probed and, when it would draw what one of the last two drew,
  put back from a snapshot (s03: 15 of 21); two parked planar versions a
  canvas (the outfit's way out -1M cycles); the sphere set-up's light rows
  and texel offsets in assembler (orbit entry -0.13 s) (STAGE-45).
- **Stage 46**: the outfit's or the shipyard's pictures kept for the
  starbase stay, one screen's at a time (starbase.c ste_sb_*); four
  non-default palettes remembered for their versions; free()'s search
  back from its hint (tc/cmini free.c); afill's one-group rows in their
  own loop (DrawSISFrame's frame -0.12M cycles) (STAGE-46).
- **Stage 47**: a subtitle page ~1/3 quicker (the subtitle cache's
  masked version in assembler and by the rows written, the trace and
  glyph masks in assembler, the trace pass's TextRect kept); image files
  of 4-8 KB and the pack's planar versions read into their places (the
  starbase's menu -0.19 s at each return) (STAGE-47).
- **Stage 48**: the aliens' frames converted through the comm bands by
  mkpack (`_cbpl/<race>`, tools/cbplan.py), checked pen by pen at run
  time and read straight into place (a conversation's start -0.6 to
  -1.0 s); cb_pens' loops in assembler; a traced string as one mask, its
  text pass from the trace pass's mask; the line breaking without
  TextRect at every word (a subtitle page ~1/5 quicker); a font's glyphs
  in its own block (STAGE-48). **UQM.PAK changed** (copy it with the PRG).
- **Stage 49**: every world's orbit palette, shade searches and map
  dither pairs made offline by aplanet.c's own code on the host
  (`_orbt/all`, tools/mkorbit.py, the oracle's orbdump), taken only where
  the map's colours and counts are the record's (an orbit entry -0.9 to
  -1.1 s on a world with many colours, -0.25 s on a small one); the .ani
  lines scanned in assembler and in place (aani_scan); 56 KB of BSS to the
  heap (2183 -> 2239 KB at start: the log's message-box queue,
  ap_orbit_palette's arrays); the test hooks listed once, asked from
  memory (in an inner system every IP frame had asked GEMDOS for three:
  IP frames ~0.7 ms quicker here, three directory searches a frame fewer
  on a real disk) (STAGE-49). **UQM.PAK changed** (copy it with the PRG).
- **Stage 50**: David's two open items (stage 41's intro music to the last
  slide, "Atari STE Options") checked in Hatari - both work; the main menu
  is silent on the PC too (no `music.mainmenu` in 0.8.0's packages); the IP
  graphics kept from a system's exit to the next system entry, given up
  before an encounter and by atari_squeeze (a system entry 1.43 -> 0.86 s);
  the flagship's hyperspace frames (and two weapons) pre-converted in
  UQM.PAK and every ship bundle up to 256 KB streamed (a hyperspace entry
  1.26 -> 0.73 s); a streamed frame read in place in the pack's window;
  the .ani lines in place for a text of any size (STAGE-50). **UQM.PAK
  changed** (copy it with the PRG).
- **Stage 51**: David's log call - a conversation's UQM.LOG lines held
  and written in one GEMDOS call (s03: 235 -> 168 writes); every quit
  since stage 1 ended in a bus error (TOS's Super (ssp) returns with the
  USP of the start-up's Super (0L): atari_shutdown's rts popped $18 -
  bombs, Pterm (-1), the log's atexit handler never ran) - fixed;
  hyperspace's frames not shown skip the radar's drawing, the radar's memo
  redrawn whole, the twinkles deferred, the radar's stars in one call
  (real clock: 9.0-10.5 -> 14.1-15.7 frames drawn a second); malloc's
  large requests walk a list of the big free blocks only (the same
  choices: the heap byte for byte as before; a conversation start's malloc
  -25 %) (STAGE-51). **UQM.PRG only.**
- **Stage 52**: David's findings - the cargo display at Hayes' (and the
  Melnorme's) sale keeps its own colours beside the comm bands (each band
  keeps the panel's colours and most used pens, at least 8 free pens left
  for the alien, which is drawn again for them; the rest of the panel's
  pixels to the nearest kept pen); Earth's orbit entry 18.7 -> 5.9 s on
  the real clock (the shield's halo in integers, its frame written a
  group at a time, Earth's light map and orbit record made offline in
  UQM.PAK `_orbt/defd` / type 254); shots with the raster bands
  (BANDS=1); 60 KB kept back from malloc, not 64 (the heap at start as
  before) (STAGE-52). **UQM.PRG and UQM.PAK.**
- **Stage 53**: cold code (the conversations' scripts, menus, save /
  load, the starbase screens' logic, Super Melee's menus, start-up) built
  -Os - 116 KB less text, the heap at start 2239 -> 2349 KB; the heap's
  first chunk taken exactly (52 KB kept for TOS): no more 8 KB steps, code
  costs the heap byte for byte; a sale's start 1.53 -> 0.64 s (the panel's
  pens counted and fixed in assembler, the commander's and the Melnorme's
  frames for the sale's pens in UQM.PAK `_cbps/<race>`); hyperspace's
  erase in assembler (-2.3 % a frame); every frame with input ~2k cycles
  cheaper, and in real play with a key held and nothing new from the IKBD
  the input state's copies skipped (NOSTILL.TST: not); a conversation's
  string tables' hash set-up in integers; DrawSISFrame's frame (every big
  transition) put back from its 7 distinct rows, -47 ms a transition
  (STAGE-53). **UQM.PRG and UQM.PAK.**
- **Stage 54**: David's three items - a sale's start (Hayes', the
  Melnorme's) behind black: every comm band black while the cargo display
  is drawn, then the window black with "Preparing to offload minerals" in
  a pen the panel does not use on its lines while the pens are counted,
  black for the alien's redraw, then everything at once in its colours;
  the main menu's transition all black (the flash's end had put the
  selected item back on the cleared screen); MAINMENU.PAK, an optional
  main-menu tune (tools/mkmenumus.py; 0.8.0 has none); the status frame's
  restore by runs of rows (~11 ms less every big transition) (STAGE-54).
  **UQM.PRG only.**
- **Stage 55** (release preparation, David: "tidying and making sure
  nothing evil lurks"): a start-up guard - before the game touches the
  hardware it checks the monitor (mono: refused), the machine (_MCH: STE
  or Mega STE only), UQM.PAK and the memory (under ~1.7 MB free: refused
  - a 2 MB STE had bombed; under ~2.4 MB: a warning, Esc quits), each
  with a message on TOS's screen; low resolution set (a medium-res
  desktop showed garbage before) and the desktop's put back; a Mega
  STE at 8 MHz with the cache off (hw.s hw_mste_speed: the register
  probed under a bus-error trap, whatever TOS's _MCH says); a crash
  handler (hw.s cr_*: bus / address error, illegal, divide by zero,
  privilege - the machine restored, the fault and registers in UQM.LOG,
  the reason on the screen; before, a bomb hung the machine with the
  game's interrupts installed); a fatal error's reason on the screen
  (UQM.PAK missing, damaged, incomplete, of another version); an
  incomplete sound pack logged; MUSIC.LOC (the sound packs' folder, as
  SURF.LOC / SPEECH.LOC); SAVE and TEAMS made when missing;
  game/README.TXT and game/COPYING for players; known issue 6b closed
  (the "starved fills" were the opening silence of each tune counted
  while its first reads ran - never a dropout: soak 21 -> 0); 73
  sessions identical to stage 54 (STAGE-55). **UQM.PRG only.**
- **Stage 56** (David: two-player Super Melee "not mapping the joysticks
  properly ... critical"): the bottom player's set "Keys+sticks" reads the
  arrows and every joystick the other human player does not use -
  keyboard v joystick and joystick v joystick (the second stick in the
  mouse port) melees need no set-up, the adventure flies with keys or
  either stick; a stick's pull-back is also "down" (the ship picker's
  cursor could not go down); Setup -> Controls Setup names the six sets
  (its choices were blank) with a help line, Edit Controls hidden; tested
  with real IKBD joystick packets from two sticks in Hatari (tools/joy,
  hplay.sh JOY=1) - no session had ever sent one (STAGE-56). **UQM.PRG
  only** (and README.TXT).
- **Stage 57** (David: more logging for screen problems - the game is
  "essentially unplayable" on both testers' real machines): every frame
  hw.s checks that the bottom border opened (Timer B counts the lines
  below 199), times the frame (MFP Timer A: 246 / 205 ticks), watches
  the video registers and counts late Timer Bs with and without a disk
  read running; UQM.LOG gets "video" lines at start, at screen changes
  when anything went wrong (or a minute passed), at **Alt+Help** (the
  player's mark) and at the end; **UQMOLD.LOG** keeps the run before.
  **Display: 50Hz 240 / 60Hz 224 / 50Hz 200 / 60Hz 200** (no overscan:
  never a rate switch), **Alternate held at start** = 200 lines for that
  run; no saved choice = the desktop's rate (hw_init no longer forces 50
  Hz); the switch at 476 (was 472: HSYNC 460-496 on the STE), UQM.CFG
  `atari_border_shift` to move it; band splits never wait for a line
  that is not displayed (the first 200-line build hung at the title) and
  a late split waits for its line's end (no mid-line streak);
  **game/DISPTEST.PRG** (tools/disptest): the display kernel with a test
  pattern, F1-F4 the four choices, Left / Right the switch's shift, the
  counters live (STAGE-57). **UQM.PRG** (and README.TXT, DISPTEST.PRG).
- **Stage 58** (DharkStar's log: streaks on the title and the main menu
  only, the band splits under disk reads): a late band split no longer
  delays the rest of the frame (hw.s cb_split takes off every whole line
  it is late, from the counter read just before Timer B is armed - the
  on-time path untouched: it has ~80 cycles to spare); the stream reads'
  gate knows where the beam is in the borders (MFP Timer A noted at the
  last splits and the border switch: `rd_anchor`), counts only displayed
  splits (at 200 lines every read had waited for a half-empty ring and
  then read anywhere), and reads 1-2 KB where that fits the bands' gap
  (`rd_fit`), never so that it reaches the next border's Timer B; the
  border's Timer B 2 lines earlier while a read runs (`hw_bl_eff`, the
  band hand-over at 194: a lost border came <1 line late); UQM.LOG "disk:
  late band splits during UQM.PAK reads / stream reads; bottom borders
  lost"; the 200-line SIS view from line 27 (no half ship's name
  at the top, a margin under the menu); DISPTEST's **S** saves the choice
  in UQM.CFG; no 'music.mainmenu' warning with MAINMENU.PAK (STAGE-58).
  **UQM.PRG**, **DISPTEST.PRG** (and README.TXT).
- **Stage 60** (DharkStar's second log, stage 59b at 50Hz 200: text cut
  at the top, streaks in conversations): the conversations' subtitles and
  responses kept inside the 200 (224) lines shown; the read gate's disk
  factor ~7 reads in 8 instead of the slowest read held (his ended at
  3.23 x: nothing "fit"); reads filled to the stretch in whole sectors
  (512 bytes up), 8 KB when nothing fits by far; music and speech read
  in the drive's logical sectors (Getbpb), ending on one; UQM.LOG: each
  stream read's time and late splits at every Alt+Help mark, the cookie
  jar and AUTO programs (STAGE-60). **UQM.PRG** (and README.TXT).
- **Stage 61** (David: "a better disk handler than TOS"): the music and
  speech packs on an ACSI drive are read by the game itself (adisk.s:
  READ(6) / ICD READ(10) through the DMA chip with the interrupts left
  alone; adisk.c: the drive found by its boot sector - PUN_INFO, else the
  partition tables - the FAT walked, the file proven byte for byte
  against GEMDOS before use; anything else stays on GEMDOS). Hatari with
  ACSI images: 492 reads compared, 0 differ, late band splits 0
  (STAGE-61). Not yet seen with a real driver. **UQM.PRG** (and README.TXT).
- **Stage 62** (David: "background reads"): the streams' own reads run
  in the background - a poll starts one (adisk_start: the command sent,
  the DMA left running, flock held), a later poll lands it (adisk_poll),
  straight into the ring once in step; GEMDOS / BIOS / XBIOS trap guards
  (XBRA UQMD) wait for a read in flight; UQM.PAK read without the driver
  too (64 KB commands, sound polled between). With HWCHECK's drive timing
  (SLOWACSI.TST) the CPU's waits for stream reads 3461 -> 79 ms in
  rt_commend. **First runs under a real driver**: ICD 6.5.5 from a
  floppy's AUTO folder (tools/icdrun.sh, tools/mkacsi.py) - C: by
  PUN_INFO, DDCHK 333 UQM.PAK + 568 stream reads 0 differ; v everything
  through ICD: New Game -> first flight 19.4 -> 4.8 s, the talk 114 -> 41
  ms a frame, starved fills 13 -> 0 (STAGE-62). **UQM.PRG** (and
  README.TXT).
- **Stage 62b** (David, Steem: the sigil spun for ever): asking the BIOS
  about drive C: (UQM.PAK's mapping) went to TOS's critical error handler
  - a GEM alert behind the game's screen - on a drive with no hard disk
  driver. No BIOS question without a driver (hdv_rw in ROM) or about a
  floppy, etv_critic replaced around Getbpb / Rwabs (STAGE-62).
  **UQM.PRG**.
- **Stage 63** (David: the late band splits of his stage 62b Steem log -
  48 in the Commander's first talk, 24 at the melee menu, none in a disk
  read): **Steem SSE 4.2.1 runs here** (tools/steemrun.sh, Xvfb; TOS 2.06)
  and showed them (114 in the Commander's talk); the PCs the late splits
  interrupted: memcpy's 11-register movem.l (~100 cycles) - cb_split had
  reached its first counter look only after line L-1's end, its margin
  line L's left border. Its entry now does ~190 cycles less (Timer B's
  vector straight at it, the target and colours made ready by the split
  before - cb_nxt, no IPL 7): Steem 0 late in both talks (main menu 28 ->
  4, those after the harness's Fopens); a ring of the interrupted PCs in
  UQM.LOG (STAGE-63). **UQM.PRG**.
- **Stage 64** (DharkStar's stage 63 log, 1040STE from an ACSI disk:
  3407 late splits, 3113 in disk reads, all interrupting the resident
  driver at $12C0E-$12C1A just after it lets interrupts back in): his
  own reads never started - every 2-sector read "DMA error -3" (status
  byte 0, the DMA status's bit 0 low), so every pack went through the
  driver. A read's end is now the DMA's address counter (buffer + count
  x 512); the bit only counted; a short multi-sector read retried a
  sector at a time and, if that works, one-sector commands from then on
  (STAGE-64). **UQM.PRG**.
- **Stage 65** (DharkStar's stage 64 log: own reads now working - 563 of
  567 complete with the DMA error bit low; still 2299 late splits,
  interrupting adisk_wait and any main code at IPL 3 - the DMA chip's bus
  bursts slowing the handler): band splits fire a line early while an
  ACSI transfer may run (`adisk_state` 1 or `hw_rd_busy`); Timer B's
  pending bit cleared before each arm (a split fired early left one
  pending - the border came at once in Hatari); own read timeout 8 s,
  the DMA reset after it, a stream gives up after three failures
  (STAGE-65). **UQM.PRG**.
- **Stage 66** (DharkStar: **SD4ST+ Mini, PP's ACSI driver 1.10m**;
  stage 65 log: late splits 2299 -> 1374, menus clean, but the Ur-Quan
  talk 1321 late, up to 24 lines, interrupting any code at IPL 3; three
  "no end" music reads, 1311 starved fills): the MFP's FDC/HDC interrupt
  (IERB bit 7) off while an own command runs (a driver's GPIP5 handler -
  suspected); timeout back to 2 s; "mfp:" lines at the start list the
  enabled MFP channels with their vectors' owners, etv_timer and the VBL
  queue (STAGE-66). **UQM.PRG**.
- **Stage 67** (DharkStar's stage 66 log: no GPIP5 / timer / VBL hooks
  by PP's driver - stage 66's theory out; starved 1311 -> 41; still 1098
  late, runs of 30 at one PC - one hold snowballing): a late split whose
  next split's line is past skips such entries (`hw_cb_skip`); the late
  ring logs bytes late and o/d/b (own read, driver read, BLiTTER);
  adisk_wait measures the CPU with the DMA counter moving vs standing
  (STAGE-67). **UQM.PRG**.
- **Stage 68** (DharkStar's stage 67 log: late 599 of 121 895, the
  conversation 1050 -> 195, worst 25 -> 5 lines; **the DMA leaves his
  CPU 51 %**; the late splits left "o" and one line late - reads started
  mid-chain, the split already armed without stage 65's extra line): own
  reads (stream polls and a load's commands) start only when `cb_left` is
  0 - after the frame's band chain - 40 ms at most (STAGE-68). **UQM.PRG**.
- **Stage 69** (DharkStar's stage 68 log: late 0.44 %, nearly all one
  line at a line's end - yet "no change" for him; David: "are we looking
  at the right thing?"): no count ever measured when a band split's 16
  colours were *in* - at his half-speed CPU (DMA) the write could end ~70
  pixels into line L while "on time": left-edge streaks that move. The
  wait's last 24 bytes now look at the counter's low byte (18-cycle
  looks); each on-time write's end measured ("colours went in after the
  line's pixels began"); questions for him (where, Super Melee, 50Hz
  200, no music/speech, DISPTEST, a video) (STAGE-69). **UQM.PRG**.
- **Stage 70** (DharkStar's answers: nothing in Super Melee, DISPTEST
  steady, 50Hz 200 the same, the Commander flickers throughout even
  without music/speech): the band splits' margin was a few dozen cycles
  (Hatari: 60 cycles more before the first look = 566 late in 240k) -
  real STE timing, long instructions or the DMA took it. Now every split
  fires a line early and arms Timer B for the next at its start (no
  deadline after the write); the border's resume a line early too;
  margin logged (Hatari 136-154 bytes, Steem 126). 50Hz 200 keeps stage
  69's handler (`cb_split2`) (STAGE-70). **UQM.PRG**.
- **Stage 71** (David's idea: test with the CPU slowed to 4 MHz all the
  time - a disk read's DMA "chug" continuously): `tools/hatari-slow`
  (Hatari 2.4.1, env `HATARI_CPU_DIV=2`). Stage 70 there: 92 815 of
  101 459 splits late (the split's ~570-cycle prologue is longer than a
  half-speed CPU's two lines of notice). Now **chained splits**: a
  first look under 64 bytes short (or past) starts a chain - the handler
  polls on to each next split up to 8 lines away instead of returning
  (50 frames, then interrupts again). 4 MHz: 188 of 273 862 late (with
  ACSI reads + SLOWACSI 222 of 385 269; 60Hz 236; 50Hz 200 4 551 of
  243 570); the Commander's picture as at 8 MHz. 8 MHz unchanged (never
  chains; s03 dumps and shots identical). At 4 MHz the border never
  opens (its CPU-timed switch) - not a real machine's case (STAGE-71).
  **UQM.PRG**.
- **Stage 72** (DharkStar on stage 71: streaks better, but joystick menu
  skipping, input repetition, sluggish menus): the chain held the ACIA
  out ~7 ms (Timer B's in-service bit) - the 6850 overran, a lost $FF
  header made "up" read as Esc. Now the chain drains the ACIA between
  bands (`acia_drain`, 256 bytes to spare); an overrun lets everything go
  and asks the IKBD for the sticks ($16); a stick-held menu direction
  repeats only after a second (gameinp.c); the chain starts under 32
  bytes (25 frames); a per-frame margin histogram. Found: cb_split's
  tail has a deadline (the next split, armed at the start, fires two
  lines after the write) - ~70 cycles more there made 8 MHz splits late
  in Hatari (STAGE-72). **UQM.PRG**.
- **Stage 73** (David: why stream so much? play the modules on the STE,
  a setup choice, measure): comm animations are cels (efficient, read
  once); the streams are music + speech. amod.s = Iron Seed's MOD replay +
  a mono mixer; MODULES.PAK (tools/mkmods.py, 2.4 MB, per-song gain);
  setup Audio "Music": Pack (default) / Modules / Mod 6 kHz. Mixer alone:
  12-32 % (median 22.7) at 12517 Hz, 10-21 % (15.7) at 6 kHz; in the game
  conversations had ~10 % to spare and slow down (42 -> 132 ms a frame).
  Pack mode unchanged (STAGE-73). **UQM.PRG + MODULES.PAK**.
- **Stage 74** (David: per-clip speech loading, short tunes held in RAM):
  a conversation's tune (<= 320 KB) and its speech tracks' clips (<= 256
  KB) read whole at their start (own ACSI reads / GEMDOS), played from
  RAM; tunes held only in conversations; hold_alloc at the top of the
  largest block (no fragmentation). st_cmd: stream reads 817 -> 414. Fixed
  ablit.s memcmp (n >= 64 KB). **UQM.PRG**.
- **Stage 75** (David: the Ur-Quan's eyes over the subtitle again): stage
  74's holds left under 96 KB free, so stage 20's composition (eye frame +
  text off screen) switched itself off for good; and the tune hold took a
  whole tune when only part fitted (424 KB past the 320 KB cap and the
  192 KB keep). Scratch copy made at the conversation's start, never
  switched off; tunes held only whole (cap 448 KB). SUBCHK.TST checks the
  text pixels after each step. Steem: 9 of 13 checks bad -> 0. **UQM.PRG**.
- **Stage 76** (David: gcc's output for the conversation screen, "hit that
  area hard"): a conversation frame's work 211k -> 147k cycles (st_cmd,
  Hatari). The alien's frames under the subtitle go straight onto the
  screen through their mask less the text's (ablit.s ablit_maskx: no
  scratch copy - its two gcc copy loops were 44k cycles a frame), the
  text is not stamped again after a step that left it whole, ablit_mask's
  aligned loops tighter, gcc's multiply / divide helpers in assembler for
  the whole game (alibgcc.s, bit for bit as libgcc's), the clock and the
  speech slider without libgcc's divides, the module mixer two voices at a time
  (the same bytes). Conversation frames on the real clock: Pack 40.9 ->
  32.6 ms, Modules 89.2 -> 60.4 ms, Mod 6 kHz 69.4 -> 45.4 ms. 21 sessions
  identical to stage 75 (dumps and shots) (STAGE-76). **UQM.PRG**.
- **Stage 77** (David: more of gcc's code in assembler, "the more we
  squeeze out, the more CPU time is free"): with Music = Modules the mixer
  was the game's biggest cost (Super Melee 35.7 -> 25.6 fps against the
  Pack). Each sample now has a copy scaled to its own volume (86 % of
  what the tunes play): two such voices 52 cycles a sample, were 80 - all
  63 tunes byte for byte as before, the mixer 19.2 -> 14.8 % on average;
  volume rows made on demand, pads by copies (a module's start ~0.4 s
  shorter); TOS's interrupt work skipped everywhere (lean, as battle's);
  cb_nxt inline in cb_split's on-time path; c2p_row_op's one-colour groups
  (setup pages -34 %); the speech scope and slider without divides;
  polls / clock / fade fast paths; cb_scan memo. Conversations: Pack 32.6
  -> 30.9 ms, Modules 60.4 -> 46.3, Mod 6 kHz 45.4 -> 38.7, speech 45.7 ->
  39.6; melee Modules 25.6 -> 29.0 fps, Mod 6 kHz 29.2 -> 31.1 (slowest
  second 24.7). 21 sessions identical to stage 76 (STAGE-77). **UQM.PRG**.
- **Stage 78** (David: more of gcc's C in assembler, "hit hot areas
  hard"): measured first - gcc -O2's straight code is within ~15 % of
  hand-written (star_fast by hand: no gain, dropped); what it loses is in
  loops. Hyperspace's star stamps in one assembler loop (astars_mix), the
  twinkle's k steps at once (atw_steps), CalculateGravity's scan (agrav),
  getGameState (agame.s, new). Hyperspace 551.7k -> 526.7k cycles a frame
  (-4.5 %), melee 35.8 -> 36.0 fps; sessions identical to stage 77
  (STAGE-78). tools/dprof.sh (unpaced battle profile: prof.sh's paced one
  is ~15 % idle polls), tools/profloops.py. **UQM.PRG**.
- **Stage 79** (David: review the C for old algorithms - "a 34 year
  development gap"): the waits profiled whole and the C under them read.
  The save file was read a byte at a time through the resource layer
  (~450 cycles a byte) - now read whole and parsed from memory; the save
  list tried all 50 slots with two failed opens each - now only the slots
  the folder's listing has. A game's load 1.51 -> 1.11 s, the list's
  opening 1.17 -> 1.06 s. Most of the original's algorithms were already
  replaced in stages 7-77 (STAGE-79 lists them); three tries measured no
  gain and were dropped. Sessions identical to stage 78 (STAGE-79).
  **UQM.PRG**.
- **Stage 80** (David chose stage 79's option 2): the text path's
  per-character bookkeeping in assembler - _text_blt's loop with
  atari_text_char's usual path inline (agame.s atext_run), TextRect's
  loop (atextrect_run); anything else through the C as before. Setup
  menu key presses -7 to -16 %, the page 609 -> 571 ticks; 15 sessions
  identical to stage 79, with NOATR.TST too (STAGE-80, which also answers
  the quad-tree question for the collision broad phase). **UQM.PRG**.
- **Stage 81** (David: "continue with the x-sorted list"): a broad
  phase for the collision scans - the solid elements' list with their
  boxes' columns kept (alogic.s abp_build), scanned by acoll_vec instead of
  walking every element (non-solid ones never visited), valid while
  nothing may have changed (process.c atari_bp_gen); a queue under 32
  elements keeps acoll_skip. Exact; last battle 81.9 -> 80.7 ms a frame,
  melee unchanged. Sorting by x did not pay: the list is made again at
  every real collision (STAGE-81). 18 sessions identical to stage 80
  (t_ships, s12, s16 included). **UQM.PRG**.
- **Stage 82** (DharkStar's stage-77 logs: "very playable", but the
  bottom edge flickers in the first menus and during loads): the late
  splits are down to 0.03 %; the flicker is the bottom border not opening
  (NOT 6-11 % of the menus' and loads' frames, 0 in conversations) - in
  frames with a DMA read running, which halves his CPU's speed, so the
  counted cycles to the 60 Hz write ran past the check at 500. Now the
  switch is timed by MFP Timer D (free-running, hw_init) whenever the DMA
  may run, or for 200 frames after a lost border; the counted path
  otherwise (476 / 16). Hatari with a DMA-like bus model
  (hatari-slow HATARI_CPU_BURST=83,40): lost or plane-shifted 215 of ~350 -> 14.
  Own ACSI read failures forgiven one a 32 good reads (his third failure
  had sent the music through the driver). BTIMED / NOBTIMED.TST. And
  (David) the setup pages' changed bands kept as rows under their look
  and copied back instead of drawn: key presses 54-97 -> 12-13 ticks
  (sub pages 84-156 -> 29-34) once seen; NOMBC / MBCHK.TST
  (STAGE-82). **UQM.PRG** (and DISPTEST.PRG).
- **Stage 83** (David: the main menu is slow and shows the same
  graphical problems as elsewhere): the menu's pulsing highlight made
  each of its 9 steps in 0.3-0.45 s and all of them again after every
  move (2-3 s stalls) - now made offline in UQM.PAK (`_mflash/all`,
  tools/mkmflash.py; checked against the canvas, copied by amisc.s
  amf_put; MFCHK 45 / 0), the run-time path in groups (aidx_gm, aadd_grp;
  ADDGCHK 84 / 0) and an item's steps kept between moves: a menu
  session's work 41 036 -> 3 979 ticks, 200 ms+ frames 66 -> 1. The
  highlight's pens had been matched against the picture's top bands
  (`atari_add_yoff`). Opening Setup took 7.0 s + 1.1 s every visit -
  StringBank_AddOrFindString's byte-by-byte search of every earlier
  string (O(n^2)): a hash index, the strings / pictures / SplitString's
  answers kept while the menu is up, the backgrounds planar in UQM.PAK:
  1.3 + 0.5 s the first time, < 0.2 + 0.44 s after; shots identical.
  Leaving it: SaveResourceIndex's walk of every resource kept per
  prefix. The one-row streaks in the title / menu / intro pictures were
  the converter's (scrpal.py: error carried into the next band) - gone
  (STAGE-83). **UQM.PRG and UQM.PAK.**
- **Stage 85** (22 Dec): DharkStar's two stage 83 logs (Modules, Modules 6
  kHz: "unplayable"). His lost bottom edge = stage 84's fault; the frozen
  frames = mixer 34 % + band interrupts ~31 % of the CPU. **Lean splits**
  (Timer B as a clock from split to split), the chain only while the DMA
  runs, the mixer paced, MODULES.PAK by own reads, a stream's lost read
  given up after 0.6 s. In a model of his STE (tools/autoplay/
  dharkstar.sh) a Modules talk frame 113.8 -> 67 ms, long frames 42.5 ->
  10.3 s (STAGE-85). Not run on his machine yet. **UQM.PRG only.**
- **Stage 86** (22 Dec): conversations. The next subtitle page drawn a
  line at a time into a second cache frame (comm.c STE_PAGE); speech and
  tunes held in RAM filled while they play; a module's scaled copies made
  while it plays (amod_prestep); with Music = Pack the IP graphics stay
  through a talk. In the model of DharkStar's STE, Pack: pauses in two
  talks 10.8 -> 2.5 s, after a talk 2.0 -> 1.05 s; Modules 11.0 -> 8.1 s
  (STAGE-86). COMMTIME.TST times a talk's start and end. **UQM.PRG only.**
- **Stage 87** (22 Dec): Music = Modules around a talk. A module's file
  read in the background (asnd_music_ahead), a system's picture shown
  before its module starts (ste_mus_late): after a talk 2.05 -> 1.65 s to
  the picture in the model of DharkStar's STE; no starved fills
  (STAGE-87). Lean splits for the title / menu / intro wait for his log.
  **UQM.PRG only.**
- **Stage 88** (23 Dec): DharkStar's stage 87 logs - streaks while the
  disk's DMA runs, Pack the worst. Background reads are requests that the
  frame's last display interrupt starts (adisk_req / adisk_hook,
  atari_beam_win), in pieces that end before the next frame's first split;
  a talk's loads wait for the bands' end. Model: late colours in two talks
  6184 -> 1 (Pack), 2365 -> 24 (Modules); a talk's start +0.6 to 1.1 s;
  60 Hz as before (STAGE-88). NOGAPRD.TST: the old way. **UQM.PRG only.**
- **Stage 89** (24 Dec): stage 88 was a "graphical disaster" on DharkStar's
  STE: his drive answers after 6-9 ms and then sends fast, the model had
  the opposite, so its reads' bytes came in on the next frame's bands. Now
  a read's command goes out so early that its bytes land where nothing is
  timed (asnd_dma.c bw_aim, hw.s dsk_spl), from the drive's answer as
  measured at run time (adisk.s ad_end, bw_note); no pieces, never over the
  border's switch, stage 87's guard back. Corrected model (dharkstar.sh):
  late splits in two talks 14 / 2532 / 1 (87 / 88 / 89), borders lost 93 /
  78 / 22 (STAGE-89). NOGAPRD.TST: as stage 87. **UQM.PRG only.**
- **Stage 90** (26 Dec): DharkStar's stage 89 logs. **A driver's WRITE was
  lost after a read without its end signal** (holes in UQM.LOG): ad_sync
  asks the drive again before anyone else has it. His drive has two
  answers (20-60 lines for a read that goes on, 120-140 else): bw_class.
  Loads keep off the border's switch; an alien's frames in RAM before it
  shows. **Pack and Modules have their own rules** (memory in a talk, the
  polls): stage 89's changes for Pack had slowed Modules. Test every build
  with tools/autoplay/paths.sh (all three settings) (STAGE-90). **UQM.PRG
  only.**
- **Stage 91** (27 Dec): DharkStar's stage 90 logs. Pack's "disaster" was
  **one intro slide's band table (160 -> 176) keeping the splits chained for
  ~1900 frames** (hw.s .ea1: armed from the chain a line earlier); older than
  stage 90, unseen because st_cmd skips the intro - test with
  autoplay/st_dhark.txt. **Lost disk writes: stage 90's reason was wrong.**
  His drive saves for up to 3.4 s after a WRITE; giving up on a read then
  loses it. For 6 s after a write a read may take 4 s (adisk.s ad_wrec);
  UQM.LOG is written at most once a minute from the main menu on
  (NOLOGHLD.TST: a write a line) (STAGE-91). **UQM.PRG only.**
- **Stage 92** (28 Dec): **the modules compiled on the PC** (tools/mktiles.py:
  rows as sums of finished pieces of sound, atile.s adds them: 1-3 % of the
  CPU, was 12-32; talks with Modules 69 -> 37 ms a frame). **The late colours
  were not the music's**: 2645 of DharkStar's 2754 came from the 176 small
  files loaded under the title picture; now side by side in UQM.PAK
  (tools/mkhot.py) and read before it (auio_pack_hot): ~700 -> ~90-210 on the
  model, borders lost ~33 -> ~20. "status 255" taken for no end (ad_poll0
  .cwe), a failed read repeated by our own way before GEMDOS. Stage 91 with
  Modules crashed in the ending and had black ground on the Moon:
  memory, right now (STAGE-92). **UQM.PRG + UQM.PAK + MODULES.PAK.**
- **Stage 93** (28 Dec): David, stage 92 with Modules: the Ilwrath battle did
  not end. 15 victory tunes played live stopped 2 bytes short of their end
  since stage 73 (st_mix), and a battle waits for the tune. Fixed, with a time
  limit besides. vtime had hidden it: **tools/autoplay/fullsuite.sh before
  every release** (every tune to its end, a battle on the real clock, every
  session) (STAGE-93). **UQM.PRG only.**
- **Stage 94** (28 Dec): David's 320 x 200 build. The two 200-line Display
  choices lay every screen out in 320 x 200 instead of cutting 40 of its 240
  lines (docs/LAYOUT-200.md: the plan and what was done, screen by screen).
  Only the drawing changes: LOGIC_* in units.h is the game's geometry, the
  same in both, so saves and the sessions' dumps are too (tools/autoplay/
  l200.sh). 36.5 fps at 200 lines, 35.7 at 240 (STAGE-94). **UQM.PRG only.**
- **Stage 94b** (28 Dec): David's Steem run of stage 94. At 200 lines the
  subtitles were cut at row 67 of the alien's 107 (a height taken from the
  screen), the summary had 7 lines of 12, the slides one line in the wrong
  colours, a statement given back 3 lines at most. In every layout the
  Zoq-Fot-Pik's subtitles were see-through, long Yehat pages lost their tails.
  All 27 scripts' 10,587 pages checked (tools/autoplay/talkchk.sh)
  (STAGE-94b). **UQM.PRG only.**
- **Stage 95** (30 Dec): DharkStar on 94b: 50Hz 200 "really quite good"
  (docs/LOGS-94b.md); flicker left at the title, menus and intro, two bombs
  after Quit, crackling sound. The bombs were stage 91's (the log's exit
  handler read $4BA in user mode). The menus' flicker was Setup reading 500 KB
  of backgrounds over the menu's bands: a page at a time now, late colours in
  his menus 767-798 -> 5-10 on the model. The intro's: stage 91's chain fix put
  in cb_split2 too (621-694 late splits -> 5-6). 6258 Hz speech / music
  smoothed (8-9 dB less fizz); whether that was his crackle, SNDTEST.PRG will
  tell (STAGE-95). **UQM.PRG only.**
- **Stage 96** (30 Dec): David on 95, both of the 200-line layout: the shipyard
  up to 6 times slower (the power lines drawn in strips instead of as a list of
  pixels: ste_cut_cycle now), the modules' second line of text not cleared, and
  it flashed with the picture (STAGE-96). **UQM.PRG only.**
- **Stage 97** (31 Dec): David: Super Melee's grid stayed black where the ship
  picker had been (RepairMeleeFrame's shortcut of 12 Nov); all 25 ship types
  flown beside the PC original, 104 fights the same (the Orz's marine was not:
  fixed); the ship's panel at 200 lines (STAGE-97). **UQM.PRG only.**
- **Stage 98** (2 Jan 2027): DharkStar on 97. **The modules' crackle was ours,
  since stage 92**: 32 KB of every tile set read ahead by own ACSI reads were
  never read (asnd_music_ahead: two reads moved one counter), and played as
  noise up to 5 times the music. Tunes whose tiles do not fit (the intro) come
  from MUSIC.PAK now, not mixed live. The starbase selector that ran by itself:
  a mouse in its port counted as a stick (hw.s joy_port0). A keyboard that
  died after a lost byte recovers (the VBL). Control + Alt + Undo held 4 s ends a
  hung game and logs where. His freeze at 6 kHz: not reproduced (STAGE-98).
  **UQM.PRG only.**
- Not yet: DarkLord's log; real hardware's border constants,
  BLiTTER self-test, disk timing; a real Mega STE.

## Next (after stage 98)
Copy **UQM.PRG** (UQM.PAK and MODULES.PAK: stage 92's). DharkStar: Modules and 6
kHz again, the starbase with the stick and the mouse plugged in; a freeze:
Control + Alt + Undo held 4 s, then UQM.LOG. In his log: "sum" lines (tools/tilesum.py
MODULES.PAK UQM.LOG), the "input:" lines. SNDTEST is answered: his machine plays
cleanly. **Before a release also: autoplay/tilechk.sh and joytest.sh** (they need
hatari-slow; tilechk an ACSI image, mkacsi.py --sector 8192) - the suites run from
Hatari's GEMDOS drive and never see what own reads bring.

## Next (after stage 97)
As after stage 95, below. **After a change of battles or of Super Melee:
allships.sh, t_pick, t_load** (the oracle from the package mirror: STAGE-97).

## Next (after stage 96)
As after stage 95, below. **After a change of the 200-line layout:
autoplay/tprofcmp.py on l200.sh's folder** (time, which the dumps do not see).

## Next (after stage 95)
Copy **UQM.PRG** (UQM.PAK and MODULES.PAK: stage 92's). DharkStar: SNDTEST.PRG
next to UQM.PAK (which of 1-6 crackle, does D or V change it), then the menus,
Setup and the whole intro at 50Hz 200. **Before a release also: autoplay/
quitchk.sh PRG, and st_dhark2.txt on the model.** STAGE-95 "Next" says what each
answer means.

## Next (after stage 94b)
**DharkStar on 94b at 50Hz 200 (29 Dec): "fantastic", "never been this good",
a slight flicker here and there - docs/LOGS-94b.md** (mostly title / menus /
intro; one "out of memory: planar 320x240" to look into; his 6 kHz log is
missing, that file was the Pack log again).

As after stage 94, below. **After touching comm.c, the bands or the layout:
talkchk.sh OUTDIR CRC, and look at a talk of each race with BANDS=1.**

## Next (after stage 94)
Copy **UQM.PRG** (UQM.PAK and MODULES.PAK: stage 92's). David: a look in Steem
at 50Hz 200 (a talk with long answers, outfit, shipyard, orbit, landing, ships
far apart in a melee). DharkStar and DarkLord: 50Hz 200 / 60Hz 200 first.
**Before a release: fullsuite.sh, then l200.sh, then dbench.sh with and without
L200.TST** (a slow frame shows in neither suite). Ideas: STAGE-94 "Next".

## Next (after stage 93)
Copy **UQM.PRG** (UQM.PAK and MODULES.PAK: stage 92's). DharkStar has not
tried stage 92 yet: everything below holds for 93. **Run fullsuite.sh before a
release.**

## Next (after stage 92)
Stage 92 (28 Dec): copy **UQM.PRG, UQM.PAK and MODULES.PAK**. DharkStar: the
three music settings; for Pack also the 6258 Hz mono packs (made in stage 9,
David has them: half the music's reads). In his log: "pack: the start's files
... held", colours in late before the first talk, "end signals in the middle
of a read", "tunes stopped for memory". **After any change of what memory
holds, run s01_luna, t_lander and t_victory with MODS.TST**, not only talks.
**A new UQM.PAK from mkpack.py needs mkhot.py after it.** Ideas: STAGE-92
"Next" (reads paused by the DMA's sector count - a test program first).

## Next (after stage 91)
**First read docs/RESEARCH-92.md** (28 Dec, DharkStar's stage 91 logs): the
lost writes have another cause than stage 91 says; the plan for stage 92 is
its section 7. Model: acsi-model-5.patch, HATARI_ACSI_ODD=15.

Stage 91 (27 Dec): copy **UQM.PRG** (UQM.PAK as stage 83); it replaces every
older one (a disk write could be lost). DharkStar: the three music settings,
the intro watched. In his log: no hole, "the drive's end signal came late",
"first looks at or past it" in tens, starved fills. Open (STAGE-91 "Next"):
"odd" frames at the border, the load as the main menu opens, 6 kHz in talks
(David's choice).

## Next (after stage 90)
Stage 90 (26 Dec): copy **UQM.PRG** (UQM.PAK as stage 83); it replaces
every older one (a disk write could be lost). DharkStar: the three music
settings, Modules first; his saves from stage 89 looked at. In his log: no
holes, "the drive asked again", "reads that go on", "region ... with the
scaled copies"; tools/logseg.py splits it by parts of the game. Open
(STAGE-90 "Next"): Modules' 28 % CPU in talks (6 kHz there? David's
choice), 60 Hz at the border.

## Next (after stage 89)
Stage 89 (24 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). DharkStar: the
three music settings, against stage 87; worse = one Pack run with
NOGAPRD.TST. First thing in his log: "disk: the drive: loads / streams
answered after ..." - put those figures into tools/autoplay/dharkstar.sh
before anything else is tuned. Open (STAGE-89 "Next"): a talk's start with
Modules, loads over 16 KB under full-screen pictures, more of a tune in
RAM.

## Next (after stage 88)
Stage 88 (23 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). DharkStar: the
three music settings again, Pack first; one Pack run with NOGAPRD.TST. In
the log: "reads kept to the frame's free lines", "comm bands: N splits'
colours in after", "no end ... bytes short". Open (STAGE-88 "Next"): loads
at menus / title / changes of screen still streak, a talk's longer start,
late colours in the intro without a disk, lean splits for pictures (his
logs: steady), borders lost while the PRG loads.

## Next (after stage 87)
Stage 87 (22 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). DharkStar:
Modules - leaving a talk (the picture, then the tune), the tune's first
second; the log's "lean splits" line. Wrong: NOMODLATE, NOMODAHEAD.TST.
Open (STAGE-87 "Next"): the IP graphics' load (~1.05 s), the probe's first
step, lean splits for pictures (bands of ~8 lines: a second prescaler).

## Next (after stage 86)
Stage 86 (22 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). David /
DharkStar: subtitles changing while the alien moves, speech's first
seconds, rewinding, leaving a talk into flight and into a battle. Wrong:
NOSUBPRE, HOLDSYNC, MODEAGER, NOIPTALK.TST. Open (STAGE-86 "Next"): a
talk's start with Modules (~3.6 s for the probe), the alien's frames
(370-430 ms); stage 85's list.

## Next (after stage 85)
Stage 85 (22 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). DharkStar:
conversations with Modules / Modules 6 kHz, the title / menu / intro's
bottom edge (stage 84), and the log: "bands: N frames with lean splits".
Colours that flicker in talks: NOLEANB.TST; music that stutters:
MODEAGER.TST. Open (STAGE-85 "Next"): a conversation's start (1.0-1.6 s),
lean splits for pictures with bands below the border; stage 84's list.

## Next (after stage 84)
Stage 84 (22 Dec): copy **UQM.PRG** (UQM.PAK as stage 83). David /
DharkStar: the bottom of the title, the main menu and the intro (the
chain's lost border arm, stage 71-83); the intro's subtitles (they fade
now); UQM.LOG "frames without the border's interrupt" (0, or 1-2). A wrong
subtitle: NOSLT.TST. Open (STAGE-84 "Next"): 60 Hz's band edges near the
border (view offset by picture), 60 Hz under heavy DMA; the loads after
the intro; stage 83's list.

## Next (after stage 83)
Stage 83 (21 Dec): copy **UQM.PRG and UQM.PAK**. David / DharkStar: the
main menu's cursor and highlight, opening Setup and back, the title /
menu / intro pictures without the thin lines; UQM.LOG's two "main menu:"
lines. If the highlight looks wrong: NOMFLASH.TST; a wrong Setup on a
second visit: NOSETKEEP.TST. Open (STAGE-83 "Next"): cb_split's polling
(~30 % of the CPU on every banded screen - only with real-machine logs);
the menu's two 0.5 s fades; stage 82's list (DharkStar's logs).

## Next (after stage 82)
Stage 82 (21 Dec): copy **UQM.PRG** (and DISPTEST.PRG). DharkStar: the
bottom edge at the title, the menu and during loads; UQM.LOG's "border: N
switches timed by Timer D" and the NOT counts at Alt+Help marks; the log
of his second Mod 6 kHz run ("serious graphical issues"). If the edge is
worse: NOBTIMED.TST; a wrong setup line: NOMBC.TST. Open (STAGE-82
"Next"): band frames' reads started after the border, BT_K1 a tick
earlier; the setup pages' probe pass (what is left of a key press)
keyed by the widgets' state; stage 81's list.

## Next (after stage 81)
Stage 81 (21 Dec): copy **UQM.PRG**. David / DharkStar: the last battle a
little smoother, the rest as stage 80; if a battle ever plays
differently: NOBP.TST. Open: the collision list updated in place instead
of made again at every collision (STAGE-81); stage 80's list.

## Next (after stage 80)
Stage 80 (21 Dec): copy **UQM.PRG**. David / DharkStar: menus and other
text quicker, everything looks as before; if text ever looks wrong:
NOATR.TST. Open: the collision broad phase (an x-sorted index with
margins as acoll_skip's filter - STAGE-80 "Option 1"), the per-string
contrast test (atari_text_begin_on), stage 79's list.

## Next (after stage 79)
Stage 79 (21 Dec): copy **UQM.PRG**. David / DharkStar: a saved game
loads ~0.5 s sooner from the menu; the rest as stage 78. If a save loads
wrong: NOLBUF.TST; a slot shown empty that is not: NOSLOTSKIP.TST.
Bigger algorithmic steps for David to choose (STAGE-79 "Next"): a
broad-phase collision pass (the last battle), the text path's
per-character bookkeeping in assembler (menus), a battle start's image
conversion. Stage 78's list.

## Next (after stage 78)
Stage 78 (20 Dec): copy **UQM.PRG**. David / DharkStar: hyperspace a
little smoother (~4.5 % less work a frame), the rest as before.
Everything should look and play the same. If not: NOAMIX.TST,
NOTWJUMP.TST (hyperspace's stars), NOAGRAV.TST (gravity), NOAGSTATE.TST
(game state reads). Open: the radar blips' divides; astamp_core's set-up
for small sprites; the AI's distance loop with the oracle as the check;
stage 77's list (SUBCHK's "between steps" check, the setup text path).

## Next (after stage 77)
Stage 77 (20 Dec): copy **UQM.PRG**. David / DharkStar: everything as
before, quicker - most of all Music = Modules / Mod 6 kHz (melee 29 / 31
fps), conversations in every music mode and with speech, setup pages,
IP / hyperspace entries with Modules. UQM.LOG "sound: module N: region K
KB (with the scaled copies)". If anything sounds or looks wrong:
NOMODPRE.TST (the mixer's table way), NOLEANALL.TST (TOS's interrupts
outside battle as stage 76), NOC2PUNI.TST. Open: SUBCHK's one "between
steps" check in the Commander's talk (stage 76's PRG too); star_fast /
CalculateGravity in asm (~1-2 % of a melee frame each); the setup menu's
text path (~70 % of a partial redraw); the scaled copies made lazily;
stage 76's list.

## Next (after stage 76)
Stage 76 (20 Dec): copy **UQM.PRG**. David / DharkStar: conversations look
the same and run smoother - most of all with Setup -> Audio -> Music =
Modules or Mod 6 kHz (stage 73's choice: now ~50 % more frames there).
UQM.LOG "comm: N stamps composed with the subtitle (M of them under it by
its mask)": M near N. If an alien's frames or the subtitle ever look
wrong: NOSUBMSK.TST (stage 75's scratch way), NOSUBSKP.TST, NOALBLIT.TST,
NOMODPR.TST say which part (test hook names must fit 8.3: Steem's GEMDOS
drive mangles longer ones). Open: cb_nxt made once per band table (~4 %
of a conversation's CPU), a conversation's start (malloc, cb_scan), the
mixer's volume step; stage 75's list.

## Next (after stage 75)
Stage 75 (20 Dec): copy **UQM.PRG**. David / DharkStar: the Ur-Quan
probe's subtitles with the eyes moving; UQM.LOG "comm: N stamps composed
with the subtitle, M drawn without" (M = 0). Open: page changes tear for a
frame (the wipe and the new text could be composed off screen too); what
a conversation allocates after its holds (~110 KB) vs HOLD_KEEP; stage
74's list.

## Next (after stage 74)
Stage 74 (20 Dec): copy **UQM.PRG**. DharkStar: conversations with fewer
reads (UQM.LOG "sound: held whole in RAM"), plus stage 72's questions.
Test folder used: the Ur-Quan's and Commander's tunes merged into
MUSIC.PAK (tools/mkmusic.py --only), their speech at 6258 Hz
(tools/mkspeech.py, RATE=6258; needs pip soundfile). Open: modules'
place (stage 73), bigger holds.

## Next (after stage 73)
Stage 73 (20 Dec): UQM.PRG and MODULES.PAK (game folder). David listens
to eval/stage73_*.wav and chooses where modules are worth their CPU
(conversations: too much now). Not done from stage 72's list: speech
clips read whole, a tune held whole when it fits. Still waiting: DharkStar
on stage 72 (input, the margin histogram).

## Next (after stage 72)
Stage 72 (20 Dec): copy **UQM.PRG**. DharkStar: menus with the joystick
(one step a push), input repetition gone?; UQM.LOG's "input: keyboard
ACIA overruns" (0 or near), "bands: frames by their least first-look
margin" (his STE's real margins) and "bands: CPU slowed ... chained".
If his margins sit under 32 most frames: cb_split's tail deadline
(STAGE-72). Open: the bottom-border flicker (his stage 71 log: NOT
opened 232 of 17 328), 74 starved sound fills in his stage 71 log, a
short tune kept whole in RAM, 50Hz 200's first split at 4 MHz. Key
tests: HARGS="--cmd-fifo F" + `hatari-event keypress 0x2b` lines.

## Next (after stage 71)
Stage 71 (19 Dec): copy **UQM.PRG**. DharkStar at 50Hz 240: does the
Commander still flicker; UQM.LOG's "bands: margin" line and whether a
"bands: CPU slowed at a first look ... chained" line appears (it says
how often his STE's margin fell under 64 bytes). 4 MHz tests here:
`tools/hatari-slow/build.sh` once, then `HATARI=hatari-slow
HATARI_CPU_DIV=2 tools/autoplay/strun.sh ...` (STAGE-71). Open: 50Hz
200's first split at 4 MHz; the border's switch under DMA.

## Next (after stage 70)
Stage 70 (19 Dec): copy **UQM.PRG**; DharkStar at 50Hz 240: does it still
flicker; the log's "margin at the split's first look" line, late splits
and mid-line colours. 50Hz 200: why Hatari's split timing differs there
(early fire and the start arm gained it nothing).

## Next (after stage 69)
Stage 69 (18 Dec): copy **UQM.PRG**. DharkStar: the log's "colours went
in after the line's pixels began" line, and the six questions in
STAGE69-NOTE (where the streaks are, Super Melee, 50Hz 200, without the
music and speech, DISPTEST, a video). If that count is low: the bottom
border (~1.5 % of frames not opened) or his monitor and the overscan.

## Next (after stage 68)
Stage 68 (17 Dec): copy **UQM.PRG**. DharkStar's log: late total and
"during stream reads" near 0? "started anyway M times" small? sector
11641993's "x n" (STAGE-68 "Next").

## Next (after stage 67)
Stage 67 (17 Dec): copy **UQM.PRG**. DharkStar's log: "splits skipped",
the "interrupted" flags (o / d / b), "the DMA's bus use leaves the CPU
P%" (STAGE-67 "Next": the speech in the VBL if nothing is flagged;
sector 11641993's read).

## Next (after stage 66)
Stage 66 (17 Dec): copy **UQM.PRG**. DharkStar's log: the "mfp:" lines
first (GPIP5 "below the game"? etv_timer / VBL queue below the game?),
then the conversation's late splits and "no end" reads (STAGE-66 "Next").

## Next (after stage 65)
Stage 65 (16 Dec): copy **UQM.PRG**. DharkStar: "late band splits during
UQM.PAK reads" (1162), the total (2299) and "early, counted again" (37)
should fall; "bands: N splits fired a line early" says how often it
applied (STAGE-65 "Next" for what if not). His drive / driver: asked.

## Next (after stage 64)
Stage 64 (16 Dec): copy **UQM.PRG**. DharkStar: a run with UQM.LOG -
"read without the driver" on the packs, the DMA lines (STAGE-64 "Next"),
late splits during reads ~0. David's next session: a 320 x 200 layout.

## Next (after stage 63)
Stage 63 (15 Dec): copy **UQM.PRG** (David, Steem: "comm bands: end ...
late" and the "video at" lines' late splits should be 0 or nearly; any
left come with "bands: late splits ... interrupted" - text offsets, see
STAGE-63). Steem here: `tools/steemrun.sh SCRIPT OUT` (set-up in
STAGE-63 "Tools"; TOS 1.62 halts at reset in this build - Steem's own
2.06 used). Next session (David): a 320 x 200 layout.

Stage 62b (15 Dec): copy **UQM.PRG** (David: does Steem reach the title
now? UQM.LOG should say "disk: no hard disk driver ... read through
GEMDOS"). Stage 62: copy **UQM.PRG** and **game/README.TXT**. Testers on
ACSI drives: UQM.LOG's "own reads in the background" and "UQM.PAK's own
reads ... late band splits during them" (STAGE-62 "Next"). Under a real
driver in Hatari: tools/icdrun.sh (an image from tools/mkacsi.py --atari
with the game folder in its root, LOWMEM.TST on it). Next session
(David): a 320 x 200 layout.

Stage 61 (15 Dec): copy **UQM.PRG** and **game/README.TXT**. Testers on
ACSI drives: UQM.LOG's "disk: ... read without the driver" (or why not)
and the stream reads' late splits (STAGE-61 "Next"). Stage 60's asks
stand (DharkStar: Alt+Help in a conversation and the menu, his drive and
driver). Next session (David): a 320 x 200 layout.

Stage 59b (14 Dec): the crash on leaving Setup with positional turned on
(a playing L = R effect mixed through the pan tables: asnd_smix1's odd
offset) - voices stopped at a format change, effects carry their format,
PlayChannel refuses a mismatch (FXFLIP.TST). Copy UQM.PRG.
Stage 59 (14 Dec): effects on a stereo sound pack are L = R even with
Positional Sound Effects on, because positional effects were silent on
David's Steem (POSITNL.TST brings them back); UQM.LOG counts effects per
battle and warns as they fail. Open: why positional was silent there
(his steem.ini), and why Setup's Positional off did not save (known
issue 0f). Copy UQM.PRG and README.TXT.

Before stage 59: David: copy **UQM.PRG**, **game/DISPTEST.PRG** and **game/README.TXT**
(UQM.PAK is stage 53's). Reply to DharkStar: his 50Hz 200 is Setup ->
Atari STE Options -> Display (saved), or DISPTEST F3 then **S**, or the
three UQM.CFG lines (README.TXT); ask for a run with this PRG with and
without MAINMENU.PAK, Alt+Help on the title and the menu, both logs, and
what he meant by the boundaries (a photo). The new "disk: late band
splits during ..." line says whether stream reads or loads still cost
splits, "fit nowhere" whether his disk is too slow for any read in the
bands' gap; STAGE-58 "Next" says what each would lead to. DarkLord's log
(60 Hz, black screens): "Reading a real machine's video lines" below.
Then as before: a real STE's "disk:" lines, a real Mega STE at 8 MHz,
the conversation start (~6.3M), hyperspace's drawn frame, the comm
bands' splits (~15 % of the CPU); known issues 0c, 0e. The heap moves
byte for byte with the program's size (UQM.LOG "start:").

## Stage index
| Stage | Date | What |
|---|---|---|
| 1 | 8 Nov | toolchain, platform layer, pack builder; title screen 320x240 with the bottom border open |
| 2 | 8 Nov | menus -> Super Melee -> battle (~6 fps) |
| 3, 3b, 3c | 9 Nov | battle 19 -> 28 fps: triple buffer, BLiTTER, stars, Battle Speed option; detail sections "Battle drawing", "Game logic", "Speed plan" |
| 4 | 10 Nov | battle 33 fps (astamp.s, pre-shifted sprites), faster menus |
| 5 | 10 Nov | heap (+700 KB), melee past the first kill, 37.5 fps |
| 6 | 11 Nov | sound: streamed music, mixed effects (~3% CPU) |
| 7 | 11 Nov | four sound-pack variants, 3DO music, volumes |
| 8 | 11 Nov | start-up 140 s -> 9.5 s, picture palettes |
| 9 | 11 Nov | StampFill, loading, credits text, setup pages |
| 10 | 12 Nov | additive draws (menu flash), ship loads 2x faster |
| 11 | 12 Nov | New Game -> Sol -> orbit, lander, hyperspace |
| 12 | 12 Nov | raster bands (comm screens, pictures) |
| 13 | 12 Nov | lander surface in asm, orbit entry, save/load |
| 14 | 12 Nov | autoplay + the Linux oracle; planet masks, the melee crash |
| 15 | 12 Nov | s03-s06 identical to the oracle, clocks, conversation leaks |
| 16 | 12 Nov | 3DO speech, track player, two-ended malloc |
| 17 | 13 Nov | Sol view flashing bottom (border race), arena outside melee, draw memo |
| 18 | 13 Nov | shipyard / comm speed, the scope, band-table race |
| 19 | 13 Nov | conversations 2x, the split base write (missing border), faults |
| 20 | 13 Nov | David's Steem findings: music hash, held keys, border v BLiTTER, on-display blits |
| 21 | 15 Nov | main menu speed, comm start, view changes, light map |
| 22 | 15 Nov | moonbase report (nothing modal inside an arena frame), lander 1.5x |
| 23 | 17 Nov | cheats, QuasiSpace, the Sa-Matra, the ending (rotozoom), text contrast |
| 24 | 17 Nov | memory by resource; the game playable to the end; menus' selected item |
| 25 | 18 Nov | last battle speed, malloc, team files, t_saves / t_genocide |
| 26 | 18 Nov | Super Melee navy, t_races, palette versions |
| 27 | 18 Nov | Lander Speed option, SURF.PAK, the orbit's own pens |
| 28 | 18 Nov | orbit entry -40% (sphere tables in the pack), t_chmmr |
| 29 | 18 Nov | SRF3 + gas giants, conversation start, IP return |
| 30 | 18 Nov | the publishing sigil, four story sessions |
| 31 | 19 Nov | GitHub repository, start-up, 51 sessions |
| 32 | 24 Nov | the lander's launch, orbit pens v status panel, surface in the orbit's spare time |
| 33 | 24 Nov | AANP comm bundles, orbit entry, shipyard teal |
| 34 | 24 Nov | Steem's 227-line window, SURF.PAK shipped, LUT on demand |
| 35 | 24 Nov | the lander picture at the first landing, save summaries, blackcheck |
| 36 | 25 Nov | lander surface 10.9 -> 6.7 s, PLNP pictures, save-slot directory cache |
| 37 | 25 Nov | the bug-hunt sweep (63 sessions), lander cursor, lean screen stamp, Starmap oval |
| 38 | 26 Nov | handoff split; disk reads timed and placed for the raster timing (SLOWHD.TST); t_guards / t_guards2 / t_ships; an early border Timer B counted again; parked planar versions; one-call c2p |
| 39 | 26 Nov | "Communications terminated" (the bands' window black before the plain palette); hyperspace's coordinates by changed characters; malloc's size bins on a long free list |
| 40 | 30 Nov | 60 Hz with the bottom border open (224 lines, Setup -> Display; which lines by screen); the STE's base low byte written last |
| 41 | 1 Dec | the intro's music to the end (self-looping MODs played once); "Atari STE Options"; no 60 Hz top border to open |
| 42 | 1 Dec | hyperspace's frame -13 % (the star layers' offsets, pre-shifted stars); the pre-shifted pool gives up older copies; MUL16 as muls.w; the alien's background rows without a copy; a ship's load -6 % (pen check memo, calloc) |
| 43 | 2 Dec | system entry -18 % (a fade's palette push by mulu.w, a DrawOval's points in one call); a conversation's strings in its parse buffers; small canvases in one block (a ship's load -7 %); the shield halo as on the PC (known issue 8 closed); libcmini fast bins (off) |
| 44 | 2 Dec | orbit entry -0.3 s (orbit palette by tables, ap_pair_n in asm, a dithered picture's pairs only for its colours, ap_setup_fast's texel offsets); host files through a 2 KB buffer (the save game: one GEMDOS call a byte before), a game's load 4.0 -> 3.35 s |
| 45 | 3 Dec | the status panel's full redraw put back from a snapshot when unchanged (probe hash; NOSISSNAP / SISCHK); two parked planar versions a canvas; the sphere set-up's light rows and texel offsets in asm (orbit entry -0.13 s); Canvas `born` |
| 46 | 3 Dec | the starbase: the outfit's / shipyard's pictures kept for the stay, one screen's at a time (2nd visit 1.6 -> 0.8 s / 1.5 -> 0.6 s; NOSBKEEP); four palettes remembered; free()'s search back from its hint; afill's one-group rows (DrawSISFrame's frame -0.12M); t_sbase2 |
| 47 | 4 Dec | a subtitle page ~1/3 quicker (apkey, atrace, aglyph; the masked version by rows; the trace pass's TextRect kept); image files of 4-8 KB and the pack's planar versions read into their places (the starbase's menu -0.19 s a return); cb_planar's band divide; uncleared planar blocks |
| 48 | 4 Dec | the aliens' frames converted for the comm bands by mkpack (`_cbpl`, cbplan.py; checked pen by pen, read into place: a conversation's start -0.6 to -1.0 s); cb_pens in asm (acb_moves, acb_pm); a traced string as one mask (aglor, atrline), its text pass from the trace's mask; getLineWithinWidth without TextRect at each word (a subtitle page ~1/5 quicker); a font's glyphs in its block; UQM.PAK changed |
| 49 | 5 Dec | every world's orbit palette, shade searches and map dither pairs made offline (`_orbt/all`, mkorbit.py + orbgen.c, the oracle's orbdump; checked input by input: an orbit entry -0.9 to -1.1 s on a world with many colours); the .ani lines in asm and in place (aani_scan); 56 KB of BSS to the heap (2239 KB at start); the test hooks listed once (three GEMDOS calls an inner-system IP frame gone); UQM.PAK changed |
| 50 | 5 Dec | David's two items checked (the intro's music to its end, "Atari STE Options"; the main menu silent on the PC too); the IP graphics kept between systems (a system entry 1.43 -> 0.86 s; NOIPKEEP); the flagship's hyperspace frames PLN1 + ship bundles to 256 KB streamed (a hyperspace entry 1.26 -> 0.73 s; NOHSPLN); streamed frames read in the pack's window (auio_pack_peek; NOPEEK); the .ani lines in place for any size; CAPEND, SNAPLOG; UQM.PAK changed |
| 51 | 5 Dec | a conversation's UQM.LOG lines in one write (log_hold; NOLOGHLD); the quit's bus error since stage 1 fixed (Super's USP); hyperspace 9.0-10.5 -> 14.1-15.7 frames drawn a second on the real clock (the radar not drawn in frames not shown, its memo redrawn whole - RADARBOX, the twinkles deferred - NOTWDEFER, the stars in one call; rt_hyper); malloc's big blocks' list (the same choices, MALLOCCHK); UQM.PRG only |
| 52 | 5 Dec | David's findings: the cargo display beside the comm bands (the panel's pens kept per band, the alien drawn again, the rest to the nearest kept pen; NOCOMMRS, CARGOSHT, SLOWSALE; t_sell); Earth's orbit 18.7 -> 5.9 s real clock (the halo in integers - SHIELDDB, its frame a group at a time, Earth's light map and orbit record offline - `_orbt/defd`, type 254, DEFDUMP, NODEFLM, DEFLMCHK; t_earth, rt_earth); shots with the bands (BANDS=1); 60 KB kept back from malloc; UQM.PAK changed |
| 53 | 6 Dec | cold code -Os (-116 KB text, the heap at start 2239 -> 2349 KB; NOOS=1); the heap's first chunk exact (52 KB kept: no 8 KB steps); a sale's start 1.53 -> 0.64 s (acb_count, acb_remap, the distance table, `_cbps/<race>` - NOCBPS, PCNTCHK); hyperspace's erase in asm (aprist_pts, aclip_rects - PRISTC: -2.3 %); input: BeginInputFrame by words, held keys' still frames (NOSTILL, STILLAP); the string tables' hash sizes in integers; DrawSISFrame's frame from its rows (FSCHK, NOFSNAP: -47 ms a transition); UQM.PAK changed |
| 54 | 8 Dec | David's items: a sale's start behind black with "Preparing to offload minerals" (the bands black, the message in a pen the panel does not use on its lines, the reveal at once; NOSALEBK, SALESHOT); the main menu's transition all black (the flash ended before the picture's leave; MENUSHOT); MAINMENU.PAK, the optional main-menu tune (mkmenumus.py); arows_put by runs (-11 ms a big transition); UQM.PRG only |
| 55 | 8 Dec | release preparation: the start-up guard (monitor, _MCH, UQM.PAK, memory - messages on TOS's screen; MEDRES, LOWMEM, ANYMACH); low resolution set and put back; a Mega STE at 8 MHz, cache off (hw_mste_speed); the crash handler (hw.s cr_*, amain.c atari_crash: machine restored, UQM.LOG, the screen; CRASHT); fatal reasons on the screen (atari_set_fatal); UQM.PAK / sound packs checked against their indexes; SAVE / TEAMS made; game/README.TXT, COPYING; tools/hprobe.sh; UQM.PRG only |
| 56 | 9 Dec | two-player Super Melee with joysticks: set 0 "Keys+sticks" (the arrows + every stick the other human player does not use: `auto_sticks`), a stick's pull-back also "down" (the ship picker), the six sets named on Setup -> Controls Setup (blank before), Edit Controls hidden; real IKBD joystick packets in Hatari (tools/joy/fakejoy.so, hplay.sh JOY=1); INPLOG, HUM2; UQM.PRG only |
| 98 | 2 Jan | the modules' crackle (asnd_music_ahead: a block of each tile set never read, since 92), want of room = MUSIC.PAK's stream (tile_pick STREAM_IT, mod_in_pack); a mouse told from a stick (joy_port0), the ACIA's overrun and lost edge (acia_drain, the VBL), sticks asked ($16); Control + Alt + Undo held (cr_g1, vector 9), the stack's text addresses in a crash's log; tilechk.sh, joytest.sh, tilesum.py, hatari-slow joyraw / dmaraw, autoplay "real" / "hang"; UQM.PRG only |
| 94 | 28 Dec | the 320 x 200 layout behind 50Hz 200 / 60Hz 200 (ste200.c, units.h LOGIC_*, process.c ste_fit_prims, agame.s afit, agfx.c atari_layout200); docs/LAYOUT-200.md, l200.sh, t_l200*.txt; UQM.PRG only |
| 97 | 31 Dec | Super Melee's grid after the ship picker (melee.c DrawTeams' repair), its panel at 200 lines, the Orz marine's collision shape (gfxload.c); every ship type beside the original: allships.sh / .py, t_pick, t_load; UQM.PRG only |
| 96 | 30 Dec | the shipyard's power lines quick at 200 lines (ste200.c ste_cut_cycle, agfx.c atari_sparse_cut), the modules' and ships' names cleared and out of the flash (RADAR_NAME_ROWS); tprofcmp.py, t_modules.txt; UQM.PRG only |
| 95 | 30 Dec | DharkStar's 94b reports: Quit's two bombs (uqmlog.c log_burst_end), Setup's backgrounds a page at a time (ste_setup_bg, atari_cel_only), cb_split2's chain end (.nch), half-rate speech / music smoothed (asnd_spk_dbl, asnd_smooth), SNDTEST.PRG; quitchk.sh, st_dhark2, t_setup, recsnd.sh, sndclick.py; UQM.PRG only |
| 94b | 28 Dec | subtitles and talks checked in both layouts (comm.c ALIEN_TEXT_H, ste_sub_fit, MoveResponse, FeedbackPlayerPhrase; zoqfotc.c text colours), agfx.c hwb_push lines 196-199 at 200 lines; talkchk.sh, talkcmp.py, introcmp.py, t_talk_*.txt, t_introshots, t_endshots; UQM.PRG only |
| 93 | 28 Dec | a tune played once ends (st_mix, mlast in asnd_dma.c): a Vindicator victory with Modules hung the battle since stage 73; autoplay "tunes", tunes.sh, rt_battle.txt, fullsuite.sh; UQM.PRG only |
| 92 | 28 Dec | modules compiled (mktiles.py, atile.s, `tile_*` in asnd_dma.c, NOTILES.TST; MODULES.PAK 21 MB); the start's 176 files side by side (mkhot.py, hot_title.txt, auio_pack_hot, NOHOT.TST; UQM.PAK +0.5 MB); a false end signal ignored, a failed read repeated by our own way (adisk.s, adisk.c); bw_note's quick outliers; asnd_copyhalf; model: acsi-model-6.patch (ODD, GLITCH); UQM.PRG + UQM.PAK + MODULES.PAK |
| 91 | 27 Dec | DharkStar's stage 90 logs: the intro's slide 160 -> 176 kept the chain on by itself (cb_split .ea1); a read after a disk write waited for (ad_wr, ad_wrec: 4 s) - stage 90's reason for the lost writes wrong; UQM.LOG in few writes (log_burst, log_idle); model: acsi-model-4.patch (MIX, BUSY); autoplay/st_dhark.txt; UQM.PRG only |
| 90 | 26 Dec | DharkStar's stage 89 logs: a lost disk write after a read without its end (ad_sync, TEST UNIT READY), two answer times (bw_class), loads off the border's switch (bw_lines, bw_load), alien frames in RAM (auio_pack_keep), Modules' own memory order and poll figure (sp_lo); model: acsi-model-3.patch; tools logseg.py, autoplay/paths.sh; UQM.PRG only |
| 89 | 24 Dec | DharkStar's stage 88 logs ("graphical disaster"): the model of his drive wrong (6-9 ms to answer, ~5 lines a sector, CPU ~53 %) - corrected (acsi-model-2.patch, dharkstar.sh); reads aimed by when their bytes land (bw_aim, bw_load, atari_beam_cap, dsk_spl, adisk_fln), the drive measured at run time (ad_end on MFP channel 7, bw_note), no pieces, 8 KB stream reads, 60 Hz too, stage 87's chain guard back; "the drive" log lines; UQM.PRG only |
| 88 | 23 Dec | DharkStar's stage 87 logs: background ACSI reads start from the frame's last display interrupt, in pieces kept to its free lines (adisk_req, adisk_hook, adisk_cut, atari_beam_win, bw_fit / bw_note), a talk's loads below the bands (bw_talk), no chain forced by a live DMA; not at 60 Hz (atari_gap_set); "comm bands" and "free lines" log lines; NOGAPRD.TST; UQM.PRG only |
| 87 | 22 Dec | Music = Modules around a talk: a module's file read ahead in the background (asnd_music_ahead, ar_who 5), a system's picture before its module (ste_mus_late), 0.8 s mixed at a start outside talks; NOMODAHEAD, NOMODLATE.TST; COMMTIME.TST's lines for a system's entry; UQM.PRG only |
| 86 | 22 Dec | conversations: the next subtitle page drawn ahead (comm.c STE_PAGE, atari_pkey_swap, atari_next_subtitle), holds filled in the background (hold_bg, ar_who 3 / 4), a module's scaled copies while it plays (amod_prestep, am_pend), its pace figures once a tune, phrases without a name table, FAT runs in one loop, the IP graphics kept through a talk (ste_ip_talk, Music = Pack); COMMTIME, NOSUBPRE, HOLDSYNC, NOIPTALK.TST, rt_seek.txt, modtest PRESTEP=; UQM.PRG only |
| 85 | 22 Dec | DharkStar's stage 83 logs (Modules unplayable): lean splits (Timer B as a clock: cb_lean, cb_lnf / _lnre / _lnwr, cb_lnt50 / 60, `hw_ln_*`), the chain only while the DMA runs (hw_dma_live) and 3 frames (was 25), low-byte waits end at or past the target; the module mixer paced (asnd_mix_wait), MODULES.PAK by own reads, background reads after the border switch, a stream's lost read given up after 0.6 s (adisk_tmo), UQM.PAK three strikes; hatari-slow acsi-model.patch, autoplay/dharkstar.sh; NOLEANB, MODEAGER.TST; UQM.PRG only |
| 84 | 22 Dec | the bottom border lost for 25 frames after a slow split where bands follow below it (CB_CHAIN left `cb_pre` set; `hw_tb_none` counts such frames now); the timed switch arms the split below itself; the intro: subtitles as masks faded by pens (atari_slt_*, aslt_rows, atari_trans_hook), text rows redrawn only, the tune fades with the last slide, splash flash; INTROTIME / NOSLT.TST; steemtwice.sh; UQM.PRG only |
| 83 | 21 Dec | the main menu: the flash's 9 frames a item offline in UQM.PAK (mkmflash.py, `_mflash/all`, amf_put; MFCHK) and in groups at run time (aidx_gm, aadd_grp, adisp_near; ADDGCHK), kept between moves (fl_stash), matched against their own lines' bands (atari_add_yoff): menu work 41 036 -> 3 979 ticks; Setup's string bank hashed, its strings / pictures / SplitString answers kept at the menu, backgrounds planar in the pack: opening Setup 7.0 + 1.1 s -> 1.3 + 0.5 s (later < 0.2 + 0.44); SaveResourceIndex by prefix (hashtable `changes`); scrpal's band-start streaks gone; NOADDG, ADDGCHK, NOADN, NOFLKEEP, NOMFLASH, MFCHK, MFPUTCHK, NOSETKEEP, NOSPLITMEMO, NOSAVEKEYS; UQM.PRG and UQM.PAK |
| 82 | 21 Dec | DharkStar's stage-77 logs: the bottom border lost in DMA frames (his CPU at half speed under a read); the switch timed by MFP Timer D when the DMA may run (hw.s .bt, Timer D free-running from hw_init), the border's Timer B 2 lines earlier then; own read failures forgiven after 32 good reads; hatari-slow HATARI_CPU_BURST (a DMA's bus bursts): bottoms lost or shifted 215 -> 14 of ~350; the setup pages' bands kept as rows and copied back (key presses ~5x quicker; atari_mb_*, tools/menuwalk.sh); BTIMED, NOBTIMED, NOMBC, MBCHK; UQM.PRG only |
| 81 | 21 Dec | collision broad phase: the solid elements' list with kept columns (alogic.s abp_build, acoll_vec), valid by a generation counter (process.c atari_bp_gen), not for queues under 32; exact, last battle -1.5 %; x-sorting measured and dropped; NOBP; UQM.PRG only |
| 80 | 21 Dec | the text path's per-character bookkeeping in assembler: agame.s atext_run (_text_blt + atari_text_char's usual path), atextrect_run (TextRect); setup menu key presses -7 to -16 %; the quad-tree question answered (x-sort with margins planned); NOATR; UQM.PRG only |
| 79 | 21 Dec | the C reviewed for old algorithms: the save file read whole and parsed from memory (was a byte at a time through the resource layer), the save list without the failed opens of empty slots; a game's load 1.51 -> 1.11 s, the list 1.17 -> 1.06 s; what was already modern, three tries dropped, where the time is now; NOLBUF, NOSLOTSKIP; UQM.PRG only |
| 78 | 20 Dec | gcc vs hand-written measured (straight code within ~15 %, loops not): hyperspace star stamps in one loop (astamp.s astars_mix), the twinkle k steps at once (atw_steps), CalculateGravity's scan (agrav), getGameState (agame.s, new); hyperspace -4.5 % a frame, melee 36.0 fps; tools/dprof.sh, profloops.py; NOAMIX, NOTWJUMP, NOAGRAV, NOAGSTATE; UQM.PRG only |
| 77 | 20 Dec | the module mixer's scaled copies (a voice at its sample's own volume: no table look-up; pairs 52 cycles a sample, were 80; 63 tunes byte for byte), volume rows on demand, pads by copies, amod_size; lean interrupts everywhere (atari_lean_all); cb_nxt inline in cb_split (cb_vec, cb_alim); c2p_row_op's one-index groups; the speech scope / slider without divides; asnd_poll / clock / fade fast paths; cb_scan memo; modtest NOPRE; NOMODPRE / NOLEANALL / NOC2PUNI.TST; UQM.PRG only |
| 76 | 20 Dec | the conversation screen in assembler: the alien's frames under the subtitle by a mask (ablit_maskx, no scratch copies), no re-stamp of an untouched text, ablit_mask's aligned loops, alibgcc.s (gcc's mul / div helpers, bit for bit), the clock and the slider without libgcc's divides, the module mixer in pairs; tools/profcomm.sh, divtest, blittest; NOSUBMSK / NOSUBROW / NOSUBSKP / NOALBLIT / NOMODPR / NOFILCVM.TST; UQM.PRG only |
| 75 | 20 Dec | the subtitle overlay's scratch copy made at the conversation's start (stage 74's holds left < 96 KB and switched the composition off for good: the eyes ate the text again); a tune held only if all of it fits (cap 448 KB); SUBCHK.TST (text pixels checked after each comm step); UQM.PRG only |
| 74 | 20 Dec | conversations' tune and speech tracks held whole in RAM (st_hold, sp_hold; asnd_hold_tunes from comm.c; hold_alloc at the block's top); NOHOLD.TST; DDCHK covers held reads; memcmp and.l fix; UQM.PRG only |
| 73 | 20 Dec | module playback: amod.s (Iron Seed's replay, mono mixer), MODULES.PAK (tools/mkmods.py), setup Music Pack/Modules/Mod 6 kHz (config.atari_musmode); measured: mixer 12-32 % / 10-21 %, conversations slow; tools/modtest; MODS.TST, MODS6.TST |
| 72 | 20 Dec | the chain drains the keyboard ACIA (acia_drain; overrun -> all let go, IKBD $16, $FD decoded); stick-held menu directions repeat after 1 s (gameinp.c, atari_menu_stick); chain under 32 bytes, 25 frames; per-frame margin histogram (VBL); cb_split's tail deadline found; NOACIAPOLL.TST, CHAIN.TST; UQM.PRG only |
| 71 | 19 Dec | a 4 MHz CPU in Hatari (tools/hatari-slow: HATARI_CPU_DIV=2; strun.sh HATARI=): stage 70's bands collapse there (91 % late); chained splits (`cb_starved`, `CB_CHAIN` macro in cb_split and cb_split2: a slowed first look -> poll on to each next split up to 8 lines away, 50 frames, catch-up skip) - 4 MHz 0.07 % late, 8 MHz unchanged; NOCHAIN.TST; UQM.PRG only |
| 70 | 19 Dec | every split a line early, Timer B armed at the handler's start (`cb_pre`); margin logged (`hw_cb_mgmin`, `hw_cb_nomg`); border resume L-202; 50Hz 200: `cb_split2` (stage 69's); UQM.PRG only |
| 69 | 18 Dec | cb_split's tight last wait (`.fin`: `cmp.b`/`dbeq` on $FF8209); the write's end measured (`cb_wpos`, `hw_cb_wp`, `hw_cb_wpo`, `hw_cb_wpmax`); UQM.PRG only |
| 68 | 17 Dec | own reads held until the band chain's end (`ar_chain_busy`, `ar_chain_wait`, `cb_left` xdef); "no end" with its count; the re-arm-at-start idea tried and dropped; UQM.PRG only |
| 67 | 17 Dec | late splits skip entries already past (`hw_cb_skip`); late ring bytes + flags (`hw_cb_lby`, `hw_cb_lfl`); adisk_wait's DMA bus-cost measure (`adisk_lst/lmv/tst/tmv`); UQM.PRG only |
| 66 | 17 Dec | MFP FDC/HDC interrupt off during own commands (`ad_ierb`, `adisk_gpoff`); timeout 2 s again; `atari_mfp_log` ("mfp:" lines); UQM.PRG only |
| 65 | 16 Dec | band splits a line early during ACSI transfers (`.ear`, `hw_cb_early`); IPRA bit 0 cleared before each arm; own read timeout 8 s + DMA reset; three strikes per stream; UQM.PRG only |
| 64 | 16 Dec | own ACSI reads judged by the DMA address counter (`adisk_end` / `adisk_got`), not the status's error bit (DharkStar: every 2-sector read refused); `adisk_cap` one-sector fallback, `aerr`, "its FAT would not read"; SHORTDMA.TST; UQM.PRG only |
| 63 | 15 Dec | late band splits away from the disk (Steem): cb_split's entry ~190 cycles shorter - Timer B's vector straight at it (`cb_nxt`: cb_split / cb_stop / timer_b), target and colours made ready, IPL 6; the interrupted PCs' ring (hw_cb_lpc, "bands: late splits ... interrupted"); **Steem SSE runs here** (tools/steemrun.sh, tools/steem/); st_cmd / st_melee; UQM.PRG only |
| 62 | 15 Dec | own reads in the background (adisk_start / adisk_poll; trap guards XBRA UQMD; ar_poll lands a read, straight into the ring when in step, a tune's / clip's change drops it); UQM.PAK through own reads (atari_pk_dread, 64 KB commands); the drive searched from a floppy; DUMPS.TXT buffered; first runs under ICD's driver (tools/icdrun.sh, tools/mkacsi.py); NOBGREAD / SLOWACSI / NOPKDIRECT / STARVLOG.TST; UQM.PRG only |
| 61 | 15 Dec | the streams' own ACSI reads: adisk.s (READ(6) / ICD READ(10), interrupts left on), adisk.c (drive by boot sector: PUN_INFO / partition tables; FAT12/16 path walk, runs, byte-for-byte proof vs GEMDOS); asnd_dma.c rd_dread; UQM.CFG atari_direct_disk, NODIRECT / ACSITEST / DDCHK.TST; strun.sh / spkcap.sh HARGS; the command bytes' A1 (mode before the byte); UQM.PRG only |
| 60 | 15 Dec | DharkStar's 2nd log: comm subtitles / responses inside the 200 (224) lines shown (ste_view_top, ste_resp_bottom); the gate's disk factor ~7 in 8 reads (OLDSLOW.TST: the old), rd_fit fills the stretch in sectors, 8 KB when nothing fits; streams in the drive's logical sectors (rd_unit, Getbpb; UNIT8K.TST); per-read times and late splits at each mark, cookies / AUTO in UQM.LOG; SLOWX15/X2/X3, SLOWJIT.TST; UQM.PRG only |
| 59, 59b | 14 Dec | (59b: the crash on leaving Setup with positional on - a playing L = R effect through the pan tables; voices stopped at a format change, `fmt` per effect, asnd_fx_convert, PlayChannel refuses a mismatch, FXFLIP.TST) David: effects silent with the 6258 Hz stereo packs. The positional path (pan tables) is silent on his Steem SSE while the kernel mixes the effects in (his logs; Steem here and Hatari play them). Effects on a stereo DMA are now L = R whatever the option (POSITNL.TST: positional); UQM.LOG effect counts at battle start and exit, positional bytes per pan, warnings as they happen (refused, not in the pack, re-read failed, freed while playing, data changed since load: fx_sum); UQM.PRG only |
| 58 | 13 Dec | DharkStar's log: band splits late under disk reads - a late split no longer delays the rest of the frame (cb_split `cb_lines`; the on-time path's ~80 spare cycles kept), the stream reads' gate finds the beam in the borders by Timer A (`cb_anchor`, `rd_anchor`), counts displayed splits only, reads 1-2 KB where that fits (`rd_fit`, NORDFIT), keeps long reads off the next border; the border's Timer B 2 lines earlier in a read (`hw_bl_eff`, hand-over at 194); loads wait 1.5 frames (NOPKWAIT); "disk: late band splits / borders lost during ..." lines; the 200-line SIS view from 27; DISPTEST S saves to UQM.CFG; MAINMENU.PAK asked first; rt_menu.txt; UQM.PRG, DISPTEST.PRG |
| 57 | 10 Dec | real hardware's screen: the border's lines checked (tb_check), frame lengths by Timer A, the video registers watched, late Timer Bs in / out of disk reads; "video" lines in UQM.LOG (adiag.c), Alt+Help marks, UQMOLD.LOG; Display 50Hz 240 / 60Hz 224 / 50Hz 200 / 60Hz 200 (no overscan), Alternate at start, the desktop's rate by default; the switch at 476 (`atari_border_shift`); band splits bounded, late ones wait for the line's end; DISPTEST.PRG; L200, NOBCHK, NOFPCHK, NOCBWAIT; UQM.PRG only |

## Running it (Steem / Hatari / real STE)
`game/` in the tar is a ready folder: copy it to the hard disk (e.g. C:\UQM)
and run UQM.PRG from the desktop. `MUSIC.PAK` (next to UQM.PRG) is the
sound pack: music + effects. The tar's (12517 Hz mono) has the battle tune
and the ditties; `packs/<variant>/MUSIC.PAK` are the same for 12517s,
6258m, 6258s - copy ONE of them over game/MUSIC.PAK. The whole game's
tunes: 12517 mono 60 MB, stereo 120 MB, 6258 half of that
(`tools/mkmusic.py`, see "Build from scratch"). Optional `MUSIC3DO.PAK`
(same variant!) = the 3DO soundtrack: 17 MB 12517 mono, 34 MB stereo,
9 / 17 MB at 6258; Setup -> 3DO music on, then restart. A pack of another
variant than MUSIC.PAK is ignored (UQM.LOG says so). Without MUSIC.PAK
there are effects but no music. **Speech** (optional, stage 16): make
the packs with `tools/mkspeech.py` (see "Build from scratch") and copy
the races you want into a folder `SPEECH` next to UQM.PRG - or anywhere
else, with a one-line text file `SPEECH.LOC` next to UQM.PRG naming the
folder (e.g. `D:\UQMSPCH`: all 27 packs are 515 MB at 12517 Hz, 258 MB at
6258 Hz). A speech pack needs the sound pack's rate or half of it.
Setup -> Sound: Speech on/off (restart), speech volume. (Stage 28: the
orbit sphere's tables are in UQM.PAK - copy the new one with the PRG; an
older pack works, orbit entries ~1 s slower. Stage 29: UQM.PAK also holds
the parsed conversation tables and the base/nav bundles - copy it with the
PRG; an older one works, slower. Stage 30: and the start-up sigil - an
older UQM.PAK starts without it. Stage 49: and every world's orbit
palette and shade searches - with an older one orbit entries take ~1 s
longer. Stage 50: and the flagship's hyperspace frames pre-converted -
with an older one a hyperspace entry takes ~0.5 s longer. Stage 51: no
change - the PRG only. Stage 52: and Earth's light map and orbit record -
with an older one Earth's orbit entry takes ~7 s longer. Stage 53: and
the commander's and the Melnorme's frames for a sale. Stage 54: no change.
Stage 55: no change. Stage 56: no change. Stage 57: no change. Stage
58: no change. Stages 59, 60: no change.)
(Stage 55) The game folder has **README.TXT** (for players: what is
needed, the packs, controls, options, what to do when something goes
wrong) and **COPYING** (the GPL). At start the game checks the monitor,
the machine, UQM.PAK and the memory and says on the screen what is
missing; a crash or fatal error is shown on the screen and logged.
**Main-menu tune** (optional, stage 54): `MAINMENU.PAK` next to UQM.PRG,
the same variant as MUSIC.PAK (`tools/mkmenumus.py TUNE.wav OUT.PAK`, env
RATE / CH; the stage tar's packs/mainmenu/<variant>/ have David's) - 0.8.0
has no main-menu music, so without it the menu is silent, as on the PC. **Planet
surfaces** (optional, stage 27; stage 29: format SRF3 with the gas giants,
36.4 MB - an SRF2 pack still works; stage 36: 50.4 MB with the final
terrain, orbit entries 0.16-0.36 s shorter - the 36 MB one still works): `SURF.PAK` (`tools/mksurf.py`)
next to UQM.PRG, or a file `SURF.LOC` naming its full path: a landable
world's orbit entry ~6 s shorter. Setup -> **Lander Speed**: Smooth
(default) or Real Time. 4 MB STE, colour monitor, PAL 50 Hz is
forced. (Stage 56: corrected - before it this line had the sides swapped.)
Bottom player (PlayerControls[0], also the adventure) = set 0 "Keys+sticks":
arrows + Ctrl/Return (fire) + Right Shift (special) + every joystick the
other human player's set does not read; top player (PlayerControls[1]) = set
3 "Joystick" (the joystick port). Keyboard v joystick and joystick v
joystick (the second in the mouse port) Super Melees need no set-up; Setup
-> Controls Setup names the six sets (STAGE-56). A stick: fire = weapon,
pull back = special and "down". Menus: arrows/either stick, Return/Space. Esc backs out,
Ctrl+Alt+Undo quits to the desktop at once. (Stage 41: the setup page
called "PC/3DO Compatibility Options" / "3do/PC Options" on the PC is
**Atari STE Options** on the STE - Battle Speed, Lander Speed and Display
are on it.) (Stage 40, stage 57) Setup -> **Display**: 50Hz 240, 60Hz 224 (for displays that will not take 50 Hz), 50Hz 200 / 60Hz 200 (no overscan; stage 94: every screen laid out in 320 x 200); without a saved choice the desktop's rate; Alternate held at start = 200 lines for that run (UQM.CFG `atari_hz60`, `atari_lines200`, `atari_view60 = INT32:n` to fix the lines left out above, `atari_border_shift = INT32:n` the switch's position, -8 to 6; stage 58: DISPTEST.PRG's **S** writes the three). **Alt+Help** writes a mark in UQM.LOG; the run before is UQMOLD.LOG. (Stage 38) **On a real STE with a hard disk**, UQM.LOG's two "disk:" lines at exit give the slowest read and how slow the disk is against Iron Seed's measured STE (1.00 = that disk; Hatari ~0.1), and how often reads waited for the raster timing; the "border:" and "bands:" lines whether any frame lost its border or band colours. (Stage 34) **Steem: show the whole bottom border** (Options -> Display -> Borders large): the game uses 240 lines; with fewer shown, the last rows - a discovery report's "(MORE)", the lander icons - are off the window. `UQM.LOG` is written next to the
program. Setup -> Atari STE Options -> **Battle Speed**:
Smooth (every frame drawn; below 24 fps the battle is slower than real
time) or Real Time (true game speed, frames skipped when behind). UQM's
choice widgets: left/right highlights, Return confirms. Saved in UQM.CFG as
`config.atari_realtime`. Test hooks: empty files next to UQM.PRG (the
battle's in docs/stages/STAGE-03.md "Battle drawing", each stage's in its
file: `grep -n "Test hooks" docs/stages/*.md`); don't ship them. (Sections
named "Stage N" in this file are in docs/stages/STAGE-NN.md.) Smooth now reaches the full 24 fps.
After a kill the winner flies alone while its victory tune plays (3 s
without MUSIC.PAK), then the loser picks the next ship.

## Build from scratch
```
apt-get update   # (a fresh container finds no hatari / libgmp-dev without it)
apt install gcc-m68k-linux-gnu hatari libgmp-dev libmpfr-dev libmpc-dev libopenmpt0t64 ; pip install pillow pyelftools numpy scipy
sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/ubuntu.sources; apt-get update
tc/build-gcc.sh                                # m68k-elf-gcc into /opt/m68k-elf (~20 min)
#   (stage 38: David attaches the source as gcc-13_13_3_0_orig_tar.gz - copy it to
#    /tmp/gccsrc/gcc-13_13.3.0.orig.tar.gz first: the script then skips apt; 2 cores ~13 min)
#   if apt's source download crawls (16 KB/s seen): first fetch
#   https://security.ubuntu.com/ubuntu/pool/main/g/gcc-13/gcc-13_13.3.0.orig.tar.gz
#   into /tmp/gccsrc (10 s); the script then skips the apt step
# vasm: unzip vasm-mirror (Project file) ; make CPU=m68k SYNTAX=mot ; put vasmm68k_mot on PATH
tc/build-libs.sh
port/build.sh                                  # -> port/dist/UQM.PRG
python3 -I tools/mkpack.py game/UQM.PAK uqm-0.8.0-content.uqm uqm-0.8.0-3domusic.uqm uqm-0.8.0-voice.uqm
#   (stage 29: + <txt>.cvb for the 27 conversations (NOCVB=1: none), base/nav
#    .ani bundles up to 256 KB (NOBIGANIB=1: 64 KB as before))
#   (stage 30: + _sigil/anim, the start-up sigil (NOSIGIL=1: none))
#   (stage 48: + _cbpl/<race>, the aliens' frames through the comm bands,
#    tools/cbplan.py, 1.5 MB (NOCBPL=1: none - then the pack is stage 43's))
#   (stage 49: + _orbt/all, every world's orbit palette and shade searches,
#    tools/mkorbit.py from tools/orbraw.gz (the oracle's orbdump:
#    tools/autoplay/orbdump.txt), 3.6 MB (NOORBT=1: none))
#   (stage 50: + PLN1 for base/ships/flagship/hyperspace-*, umgah/spritz-*,
#    vux/slime-*, and base/ships .ani bundles up to 256 KB (streamed), 0.5 MB
#    (NOHSPLN=1: neither - then the pack is stage 49's, byte for byte))
#   (stage 53: + _cbps/<race>, the commander's and the Melnorme's frames
#    for a sale's kept pens, 75 KB (NOCBPS=1: none - then the pack is
#    stage 52's, byte for byte))
#   (stage 52: + Earth's orbit record in _orbt/all (tools/deforb.gz) and
#    _orbt/defd, Earth's light map (tools/deflmap.gz), 40 KB (NODEFORB=1
#    NODEFLM=1: neither - then the pack is stage 50's, byte for byte); both
#    files come from the STE's DEFDUMP.TST at Earth (t_earth.txt))
# SURF.PAK (optional; stage 29: SRF3 + gas giants): build the oracle
#   (tools/autoplay/build-oracle.sh uqm-0.8.0-src.tgz; its branch has the
#   gas-giant surfdump), put the content zip in /home/claude/oracle/content/packages/,
#   tools/autoplay/oracle.sh tools/autoplay/surfdump.txt /tmp/sd/out 600
#   python3 -I tools/mksurf.py /tmp/sd/SURF.RAW game/SURF.PAK   (~25 s; SRF=2: the old format;
#   stage 36: the final terrain by default, 50 MB - FINAL=0: 36 MB, slower orbit entries)
#   (~15 s; stage 28: compiles tools/hostcheck/sphgen.c with the host's cc
#    for the sphere tables and stops if they do not match ap_setup;
#    the addon zips only give their small files; stage 9+ PRGs need
#    this "UQP2" pack - an older UQM.PAK is refused; stage 10's PLN1 data
#    and .ani bundles are optional: a stage-9 pack still runs, slower)
python3 -I tools/mkmusic.py game/MUSIC.PAK uqm-0.8.0-content.uqm --only base/battle/,base/ships/
#   (without --only: all tunes, ~4 min; RATE=6258 / CH=2 for the other
#    variants; pip install soundfile for the .ogg)
python3 -I tools/mkmusic.py game/MUSIC3DO.PAK uqm-0.8.0-3domusic.uqm --nosfx
python3 -I tools/mkspeech.py game/SPEECH uqm-0.8.0-voice.uqm
#   (~1 min, 515 MB; RATE=6258: 258 MB; --only commander,spathi = some races)
python3 -I tools/mkmenumus.py UQM-Main-Menu.wav game/MAINMENU.PAK
#   (stage 54, optional: the main menu's tune; RATE / CH as mkmusic.py, ~10 s)
cp port/dist/UQM.PRG game/ ; ROM=.../tos162us.img tools/hrun.sh game UQM.PRG 50 2500 shot.png
```
(stage 42: David wants the repository as a tar.gz, not a bundle:
`tools/repoadd.sh PREV /tmp/UQM-M68K SINCE "msg"` carries the last
stage's repository forward (PREV = its folder: the stage tar holds
UQM-M68K-stageNN.tar.gz - unpack it; SINCE = the last stage's port/ tip,
stage 42: ad60062, stage 43: 671c948, stage 44: c72515e,
stage 45: b68801b, stage 46: a6b8398, stage 47: c113dfb, stage 48: 0864161,
stage 49: 0d92dd7, stage 50: 6380852, stage 51: d36024b, stage 52: 550abd5, stage 53: 4db9f58, stage 54: 8911217, stage 55: 52fa7e5, stage 56: ab8c8cc, stage 57: be67193, stage 58: 32d7e56, stage 59b: 6a73a23, stage 60: edded37, stage 61: 1b3037f, stage 62: bf3b735, stage 62b: 0e6139b, stage 63: b1a6e7f, stage 64: fb67e11, stage 65: 68564f8, stage 66: eefbe2d, stage 67: 5c1b94f, stage 68: 7bd4881, stage 69: c2a73b5, stage 70: 060a6fa, stage 71: 590e48e, stage 72: 9403f77, stage 73: ba4553a, stage 74: f890e31, stage 75: 773caa7, stage 76: 3923a7c, stage 77: 6577f8b, stage 78: 912c233, stage 79: ba24348, stage 80: e691cfd, stage 81: 08fac9b, stage 82: 73b3df6, stage 83: a617e9b, stage 84: aa2cdbe, stage 85: c340cd7, stage 86: 7852384, stage 87: 9865cd4, stage 88: 264392b, stage 89: 2919a0f, stage 90: 522eb8f, stage 91: fed1d8a, stage 92: 5f038f1, stage 93: 363e7f5, stage 94: 91efe8d, stage 94b: 3bc5d71, stage 95: ba5bafe, stage 96: d8ae29b, stage 97: 9c4f80f, stage 98: 9931ded), then `tar czf UQM-M68K-stageNN.tar.gz -C /tmp
UQM-M68K`, sent on its own and put in the stage tar for the next one.)
(stage 31: `tools/mkrepo.sh /tmp/UQM-M68K` = the GitHub repository; new
files: `python3 -I tools/gplhdr.py . --check` lists any without the GPL
notice, without --check adds them. Commits in port/ and the oracle tree:
author Nuke Bloodaxe - set in their git config - with the Claude co-author
trailer.)
(stage 13: tc/cmini's malloc.c has `__malloc_squeeze`: run tc/build-libs.sh
after a fresh unpack if tc/lib is older than tc/cmini. Stage 39: malloc.c,
free.c, realloc.c and mallint.h keep the size bins - run it again after
any change there, then `FORCE=1 port/build.sh`. Stage 42: calloc.c's
mulu.w - the same. Stage 43: malloc.c, free.c, mallint.h - the fast
bins - the same. Stage 51: mallint.h, malloc.c - the big blocks' list -
the same. Stage 53: malloc.c - the first chunk exact - the same. Stage
53: port/build.sh builds cold files -Os (its list; NOOS=1: all -O2) and
does not see a change to an #included .c - FORCE=1 for a stage's PRG.)
TOS image: David's `TOS_v1.62_1990Atari_CorpSTEUS.img` (attach; tools expect
`/home/claude/rom/tos162us.img`, override with `ROM=`). The game reaches the
title at about VBL 2400 in Hatari fast-forward. `UQM.LOG` in the game folder
is UQM's log (flushed per line).

## Platform layer (port/src/atari)
| File | What |
|---|---|
| hw.s | kernel: hw_init/exit, VBL (palette shadow, screen flip confirmed by the video counter, Timer B set-up, hook, TOS VBL every 8th frame when `hw_lean` - stage 77: from hw_init on, atari_lean_all), Timer C (lean: tick only), IKBD ACIA handler (keys state+FIFO, joystick 0/1 event mode, `hw_input_seq`), bottom border, 200 Hz ticks |
| astamp.s | astamp (battle sprite: clip, dirty rect, BLiTTER passes / pre-shifted / CPU), abatch (DrawBatch's loop over sprite runs), astars_mix (stage 78: hyperspace's star stamps), aerase_rects, c2p_row_op (stage 77: one-index groups from the plane bits) |
| agame.s (stage 78, 80) | game loops by hand: agrav (CalculateGravity's scan), atw_steps (hyperspace twinkle), getGameState; atext_run / atextrect_run (stage 80: text) |
| amod.s (stage 73, 77) | Iron Seed's MOD replay + the mono mixer: voices in pairs (am_pair kinds: table / scaled+table / scaled), am_pvoice, am_voice; per-sample scaled copies (SMP_PRE), rows on demand (am_vneed), amod_size |
| alogic.s | (stage 81: abp_build, acoll_vec - the collision list) acoll_skip (collision loop pre-scan, pre-processes on the way), apreq + apre1 (PreProcessQueue loop, PreProcess), apost (PostProcessQueue loop) |
| ablit.s | ablit_mask (CPU masked shifted blit), afill, aerase (row masks), aerase_list (star groups), async_rows (buffer sync), apoints (star runs from the prim list), astars_layer (visible runs of a sorted star layer: plot or list), atext (solid-pen glyphs, 16 pen variants), c2p_row (indexed -> planar), square_root, star_project / star_project2 (MoveGalaxy loops) |
| amain.c | Super(), malloc arena (`__mallocChunkSize`), atexit restore, main pump |
| athread.c | single thread: sleeps/condvars/semaphores call `atari_pump()` |
| atime.c | ONE_SECOND=840 from `$4ba` |
| auio.c/h | uio replacement: PACK (UQM.PAK, FNV hash index, dir entries) + HOST (8.3 GEMDOS files for config/save/teams) |
| aoptions.inc | Atari prepare*Dir (included by options.c) |
| agfx.c/h | canvases PLANAR / IDX / RGB, 16-entry palette + 4096 LUT, planar blit (BLiTTER `blt_masked`/`blt_fill` with start-up self-test, else asm/C), fonts, mask-AND intersect, scale/rotate (nearest), fades via palette, triple-buffered battle arena, screens |
| apal.c | stage-1 hand-picked default palette |
| ainput.c | menu + 6 flight templates (stage 56: Keys+sticks / WASD / Arrow keys / Joystick port / Mouse port / Any stick, named for the setup page; `auto_sticks`: the sticks no other human player uses; one-button sticks: pull back = special and down; INPLOG.TST), Ctrl+Alt+Undo quits; tap latches (kbd_latch/joy_latch from hw.s); `atari_input_quiet` for UpdateInputState |
| asound.c/h | UQM's sound API: effect banks (from the sound pack, else ASFX from UQM.PAK in place), music = a tune handle (pack << 16 + index + 1), volumes (`levels`: LMC1992 master + software part), effects registry (re-read on a volume change), positional pan |
| asnd_dma.c | the sound kernel's C side: DMA ring fill (`asnd_vbl`, called by hw.s's VBL), music read-ahead (`asnd_poll`, main code), voices, sound packs (MUSIC.PAK, MUSIC3DO.PAK), pan tables, LMC1992 (`asnd_master`), self-test, capture; (stage 38) "disk reads": every read timed (`rd_clock`, `rd_learn`), `rd_safe` / `rd_may` / `rd_wait` place reads for the raster timing on a slow drive, `atari_rd_begin` / `_end` for auio.c |
| asnd.s | its loops: copy, zero, volume table, music + 1 / + 2 effects by long adds, saturating add; stereo: the same through pan tables (`asnd_smix1/2`, `asnd_saddsat`); DMA registers |
| atrack.c | (stage 16) the track player: UQM's trackplayer.c logic on the game clock or, with a speech pack, on the kernel's speech stream; also the oracle's trackplayer.c |
| alsurf.s | (stage 13, generated by tools/mklsurf.py) `ls_cells` (lander surface cells -> planar bands), `ls_rand` (lagged Fibonacci block), `ls_wrap` |
| asurf.c / asurf.s (stage 27) | the optional planet-surface pack SURF.PAK: lookup, `asurf_dec` (Huffman + MED streams; terrain, light-map residual) |
| amisc.s (stage 18) | `asparse` (a pixel list in one pen: colour-cycled overlays), `ascope` (the comm oscilloscope's trace, one run a column) |
| amath.h (stage 18) | `atari_divs16`, `atari_umod16`: divs.w / divu.w where the quotient is known to fit; (stage 19) `atari_mulu16` |
| ainput.c (stage 20) | `kign` / `jign`: keys held at a reset stay up until released |
| amisc.s (stage 19) | `acm_same` / `acm_copy` (colormaps as the STE shows them), `acb_words` / `acb_bands` (comm band palette words) |
| aplan.s (stage 13) | also `lm_cols` / `lm_pass` (light map rows), `dt_rows` / `dt_flush_a` (faults) |
| (stage 12) | hw.s `cb_split` (raster band chain, Timer B), agfx.c "comm bands" (atari_comm_begin/suspend/end, cb_planar) and "hardware bands" (hwb_push/hwb_off: the tables hw.s walks), picture bands (pic_palette, spal_row, pb_push) |
| amisc.s (stage 21) | `amark` (palette indices present in a byte run: cb_planar) |
| amisc.s (stage 26) | `apath_hash` (auio.c pack_find_rel's path hash) |
| alibgcc.s (stage 76) | gcc's `__mulsi3` / `__udivsi3` / `__umodsi3` / `__divsi3` / `__modsi3`, linked ahead of libgcc (the same results, checked by tools/divtest; remainders straight from divu) |
| ablit.s (stage 76) | `acopy_grp` (group rows), `ablit_maskx` (an aligned masked copy less a second mask: the alien's frame under the subtitle), `afill_cvm` (a whole masked canvas in one pen); ablit_mask's aligned loops (transparent runs by dbne) |
| asigil.c (stage 30) | the start-up sigil: VBL hook (amisc.s `asigil_copy`), data at the heap's low end, freed after |
| (stage 31) | amain.c `atari_dev_run` (a *.TST or AUTOPLAY.TXT: the CPU self-tests run, the sigil does not), agfx.c `atari_blitter_init` (the BLiTTER's self-test, while the sigil turns) |
| amisc.s (stage 28) | `axlat` (bytes through a table), `acount` (byte counts), `atexrow` (orbit texture rows), `avalid` (ValidateMap), `alut_free` (the orbit pens' LUT) |
| aplan.s (stage 21) | `lms_blk` / `lms_nxt` / `lms_suf` / `lms_pre` (light map blocks from sliding column state) |
| (stage 39) | agfx.c `atari_comm_blackout` / `atari_comm_hold` with comm.c `ste_comm_black` (the bands' window black, "Communications terminated", before the plain palette); sis.c `ste_DrawHyperCoords` (hyperspace's coordinates by changed characters, `ste_title_gen`); tc/cmini malloc's size bins (mallint.h `_mbin_add` / `_mbin_del`) |
| (stage 40) | hw.s `hw_set_hz` (50/60 Hz), `.b60` (the 60 Hz border switch), `hw_vofs` / `hw_set_vofs` (buffer line on display line 0), `flip_lim`, `hw_vis_lines`; agfx.c `atari_set_hz60`, `atari_view60_base/_push/_pop/_sis` (agfx.h `V60_*`), hwb_push in display lines |
| (stage 41) | asnd_dma.c `self_loop[]` / `TUNE_SELFLOOP` (MODs that loop by themselves play looped even when played once), CAPLATE.TST; setupmenu.c "Atari STE Options" |
| (stage 42) | galaxy.c `hq_margins` / `atari_stars.mixed` (hyperspace's stars by layer offsets, frame.c atari_stars_draw's per-star frames); agfx.c `pre_room` / `pre_gen` / `pre_old_n` (older pre-shifted copies given up), MUL16 = amath.h atari_muls16, cb_planar's direct rows, planar_of's pen-check memo (`pm_*`, reset in blob_release); tc/cmini calloc.c's mulu.w |
| (stage 43) | agfx.c `blk` (BLK_PL / BLK_MASK / BLK_IDX: parts in the Canvas's own block), push_palette by mulu.w; getstr.c / strings.c `pool[4]` (a conversation table owns its parse buffers); oval.c `oval_flush` (a DrawOval's points in one call); pl_stuff.c the halo after the sphere; tc/cmini malloc.c / free.c fast bins (`_mfast`, off unless FASTBIN.TST) |
| (stage 44) | aplan.s `ap_pair_sub` (ap_shade_row's pair search, a subroutine) and `ap_pair_na` (aplanet.c ap_pair_n's searches); agfx.c the dither memo's `mdone` and `atari_dith_hint_idx` / `_used` (plangen.c's count of the orbit's map); auio.c host streams' `hmode` / `hb` (2 KB buffer for read-only / write-only host files), uio_fread / uio_fwrite fast paths |
| (stage 45) | agfx.c `atari_snap_begin` / `_hit` / `_take` / `snap_copy` (the status panel's snapshot: probe hash, two slots allocated at start by `atari_snap_init`), Canvas `born` (`atari_cv_born`: probe identity of a picture), park's `age` / `park_slot_drop` (two versions a canvas), `idx_used`; sis.c DeltaSISGauges' probe / snapshot path and `ste_sis_core`; aplan.s `ap_light_row2`, `ap_tex_rows` |
| (stage 46) | ablit.s afill `.fone` (one group a row: its own loop), `afill_no1`; starbase.c `ste_sb_get` / `_put` / `_release` (the outfit's / shipyard's kept pictures; amain.c's squeeze calls the release); agfx.c atari_set_palette's `seen[5]`; tc/cmini free.c the back walk (`__mfree_nobackwalk`); autoplay.c TPROF200.TST |
| (stage 47) | amisc.s `apkey` (pkey_canvas's loop), `atrace` (a glyph's trace mask), `aglyph` (glyph_mask's loop); agfx.c `pkr_*` / `KDR` / `atari_pkey_rows` (a colour-keyed canvas's masked version by the rows written: comm.c's subtitle cache), `aimg_pln_stream`, `new_planar_zero`; auio.c `auio_pack_read_in` / `_raw` / `auio_pack_in_window`; font.c `atari_tr_memo` |
| (stage 48) | agfx.c `cbp_fill` / `atari_cb_tag` / `cbt` (an alien frame's banded conversion from UQM.PAK's `_cbpl/<race>`: gfxload.c tags an AANP bundle's frames), `atari_text_line_begin` / `_end` / `_memo`, `tl_add` (a traced string as one mask on font_DrawTracedText's stack: `atari_tl_keep`, `atari_tl_pass`); amisc.s `acbp_pens`, `acbp_mask`, `acb_moves`, `acb_pm`, `aglor`, `atrline`; font.c `atari_char_box` (comm.c getLineWithinWidth's running width); gfxload.c a font's glyph data in its block (font.h `atari_inl`) |
| (stage 49) | plangen.c `ste_orbt_find` (a world's `_orbt/all` record: inputs compared, palette, `ap_shade_memo` prefilled, the map's dither pairs), aplanet.c `ap_shade_memo` / `ap_shade_prefilled`, agfx.c `atari_dith_hint_pr` / `_hw` / `_haspr`, `atari_orbt_chk`; amisc.s `aani_scan` (gfxload.c's .ani lines, in place); amain.c atari_flag_present's *.TST list (`flag_83`); uqmlog.c `MAX_LOG_ENTRIES` 8, `LOG_MSGBUF` 2 KB on the STE |
| (stage 50) | solarsys.c `ste_ip_kept` / `ste_ip_release` (the IP graphics kept from a system's exit to the next entry; starcon.c's START_ENCOUNTER branch and amain.c's atari_squeeze give them up), hyper.c "heap at hyperspace"; auio.c `auio_pack_peek` (a range in place in the pack's window) for agfx.c atari_canvas_from_pack; gfxload.c the .ani text's line count and longest line (`ainpl`); agfx.c SNAPLOG.TST; asnd_dma.c CAPEND.TST (`cap_roll`) |
| (stage 51) | uqmlog.c `log_hold` (comm.c HailAlien: a conversation's lines in msgBuf, one write; exitCallback flushes them); amain.c atari_shutdown's return to user mode (USP set before the Super trap), the "memo:" line; battle.c the Real Time skip decided before the frame callback; hyper.c SeedUniverse `ste_draw`, frame.c `atari_memo_abandon` / `atari_memo_begin_whole`; galaxy.c `ste_tw_steps` / `ste_tw_pending`; starmap.c `ste_find_stars`; sis.c ste_coord_str by divu.w; tc/cmini mallint.h / malloc.c the big blocks' list (`_mchunk_big`, `bigfit`) |
| (stage 52) | agfx.c `atari_comm_panel_pens` / `atari_comm_panel_fix` / `atari_comm_rescan_done` (`cbf`, `cb_wish`, `cb_hold`, `cb_name`: the panel's pens kept beside the comm bands, the fit read again), TFB_DrawCanvas_SetPixelColors's planar path; comm.c `ste_comm_panel_drawn` (cargo.c DrawCargoStrings / ShowRemainingCapacity call it); plangen.c CreateShieldMask's integer path, `ste_defd_light` (`_orbt/defd`), `STE_ORB_DEFINED` (254), DEFDUMP.TST; aautoplay.c the shot's "BAND" trailer; amain.c the 60 KB kept back, "start:" line |
| (stage 53) | amisc.s `acb_count` / `acb_remap` (atari_comm_panel_pens' count and atari_comm_panel_fix's full pass), `aprist_pts` / `aclip_rects` (arena_erase's pristine path); agfx.c `cbp_sale` (`_cbps/<race>` after a sale's panel pens grew), the panel's 16 x 16 pen distances; ainput.c BeginInputFrame by words, atari_input_quiet's 1 / 2; gameinp.c the still frames (`ste_input_reset`); libs/uio/hashtable.c the 0.85 / 0.9 sizes in integers; tc/cmini malloc.c the first chunk exact; port/build.sh's -Os list; agfx.c `atari_fsnap_try` / `_take`, amisc.s `arows_put`, border.c `sis_frame_part` (DrawSISFrame's frame from its rows) |
| (stage 54) | agfx.c `atari_comm_sale_black` / `_pen` / `_show` / `_dark` / `_end` (`sale_on`, `sale_bands`: a sale's start behind black, cb_push held meanwhile); comm.c `ste_comm_sale_black` / `ste_comm_sale_text` / `ste_sale_msg`, ste_comm_panel_drawn redraws the alien whenever the sale's black was shown; cargo.c DrawCargoStrings calls them; asnd_dma.c `pack_name[2]` = MAINMENU.PAK; restart.c the flash ended before atari_pic_palette_leave, LoadMusicFile ("ste/mainmenu"); amisc.s arows_put by runs |
| (stage 55) | amain.c `atari_preflight` (before atari_startup: Getrez, `get_mch` - the _MCH cookie, Fopen UQM.PAK, Malloc (-1); `pf_say` / `pf_wait`), `restore_display` (the fatal text, then Setscreen back to the desktop's resolution), `atari_crash`, `atari_set_fatal`, `atari_fatal_msg`, the "machine:" line; hw.s `hw_crash_on` / `_off` (vectors 2, 3, 4, 5, 8; line-A / line-F are TOS's) and `cr_*` (the record, a stack at the planet pool's end, MFP in-service bits cleared, hw_exit, IPL 3, atari_crash), `hw_mste_speed`; auio.c auio_pack_open's index and size checks; asnd_dma.c the packs' size check; aoptions.inc Dcreate SAVE / TEAMS; uqmlog.c log_showBox's fallback text, no stream writes without UQM.LOG |
| (stage 56) | ainput.c `templ_sticks`, `auto_sticks` / `auto_sticks_update` (the sticks no other human player's set reads: PlayerControls[], PlayerControl[]'s HUMAN bit), `stick_down` / `arrows_down`, `templ_name` (input_templates[].name in TFB_InitInput), `atari_templ_help` (setupmenu.c's help lines for choices 18 / 19), `inp_log` (INPLOG.TST); setupmenu.c keyconfig_widgets without Edit Controls; melee.c HUM2.TST |
| (stage 57) | hw.s `tb_check` (the border's lines below 199: opened / not / their length every 8th frame), the VBL's frame timer (Timer A, `hw_fp_*`), the register watch (`rw_note`, `hw_rw_*`), `hw_tb_sh` / `hw_tb_lrd` / `hw_cb_lrd` (late Timer Bs, in a disk read: `hw_rd_busy`), `hw_set_lines` (200 lines), `hw_bsh` / `hw_bhold` (the switch's position), hw_init keeps the desktop's rate (`hw_old_sync`); adiag.c (new: the "video" lines, Alt+Help's mark, UQMOLD.LOG); agfx.c `atari_set_display` (mode: bit 0 60 Hz, bit 1 200 lines), the 200-line view offsets; setupmenu.c Display's 4 choices; ainput.c Alt+Help; amain.c Alternate at start (`atari_safe_display`) |
| (stage 58) | hw.s cb_split's late path `cb_lines` / `.arml` (whole lines late, the counter read just before the arm), `cb_anchor` (Timer A, display line, VBL: `hw_an_ta` / `_line` / `_vbl`, after the arm, late splits too; also timer_b_border `.nob2`), `hw_bl_eff` (the border's count, 194 in a disk read); agfx.c the hand-over to the border at 194; asnd_dma.c `rd_points` / `rd_gmax` / `rd_anchor` / `rd_fit`, the late splits per kind of read (`pk_late`, `rd_late`); adiag.c `cb_lhist_log`; agfx.c the 200-line SIS view 27; restart.c MAINMENU.PAK first; tools/disptest `cfg_save` |
| (stage 60) | asnd_dma.c rd_learn's 7-in-8 factor (`rd_smax`, OLDSLOW.TST), rd_fit (n, unit, space), `rd_unit` (Getbpb, `pack[].unit`, `st_unit` / `sp_unit`, UNIT8K.TST), `rd_note` / `asnd_rd_report` (adiag.c's mark), `hd_sim` (SLOWX15/X2/X3, SLOWJIT); hw.s `hw_hdsim_us`; amain.c `get_mch`'s cookie names, `log_auto`; comm.c `ste_view_top`, `ste_resp_bottom` / RESP_BOTTOM |
| (stage 61) | adisk.s `adisk_cmd`; adisk.c / adisk.h `adisk_map`, `adisk_read`, `locate` (Rwabs, PUN_INFO, `starts`), `bpb`, `fat_next`, `dir_find`, `runs`; asnd_dma.c `rd_dread`, `pack[].df`, `st_df` / `sp_df`, DDCHK; build.sh atari_adisks.o |
| (stage 63) | hw.s `cb_nxt` (the next split's `cb_nx_col` / `cb_nx_tgt` / `cb_nx_vec`, Timer B's vector), `cb_stop`, cb_split's lean entry (no dispatch, no IPL 7, `cb_ptr` after the write), `hw_cb_lpc` / `hw_cb_lsr` / `hw_cb_lpi` (late splits' stacked PC / SR); adiag.c `atari_cb_lpc_log` |
| (stage 83) | amisc.s `aidx_gm` (an indexed row's pixels of one index as group masks), `aadd_grp` (a 16-pen map onto masked planar groups by plane-logic rounds), `adisp_near` (the 3/4/2 nearest of 16 from a squares table), `amf_put` (a planar canvas checked against one and overwritten by another); agfx.c `atari_add_yoff`, `atari_mflash_frame` / `_check` / `_free`; flash.c `fl_stash` / `fl_unstash` / `Flash_forgetKept`; setupmenu.c `SetupMenu_release`, `ste_split`; stringbank.c `sb_*`; resinit.c SaveResourceIndex's `sk` |
| avideo.c, afile.c, amath.c | stubs / small libm / strtod |

UQM changes outside atari/ are all `#ifdef __ATARI__` or ATARI_ALIGN2 (stage
83: libs/resource/stringbank.c / .h, resinit.c, libs/uio/hashtable.c / .h too; see
`git log -p` in port/).

## Hard-won facts
- (Stage 98) **Compare the bytes, not the symptoms**: a tester's "crackling"
  passed stage 95's hunt for gaps, clipping and clicks; the DAC's bytes against the
  pack's (HATARI_DMARAW) and the memory against the file (TILECHK.TST) named it in
  minutes. And check on the tester's path: own ACSI reads, not the GEMDOS drive.
- (Stage 98) **With $12 and $14 the IKBD reports a mouse in port 0 as a stick**,
  and where it rests a contact or two may stay closed. Opposite contacts at once
  tell it from a stick.
- (Stage 98) **The ACIAs' MFP interrupt is an edge**: whatever leaves the line low
  (an overrun not read, an edge lost) ends keyboard and sticks for good, as they
  last were. GPIP 4 low in the VBL = nobody is coming.
- (Stage 98) **The live mixer's nearest sample costs more than it looks**: what
  folds back stands 11-19 dB under the tune.
- (Stage 77) **Look for what the data repeats before tuning the loop**:
  86 % of the module voices play at their instrument's own volume (a
  scaled copy drops the table look-up: -35 % for a pair), 56-73 % of a
  menu background's 16-pixel groups are one colour (c2p ~4x faster
  there) - each found by a simulation or a count on the host first.
- (Stage 77) **gcc's noinline and -O3 are not wins here**: noinline on
  frame.c's star helpers cost 0.3 % of a melee frame, -O3 on the battle's
  hot files bought 0.7 % for 7 KB of code.
- (Stage 77) **strun.sh measures game/UQM.PRG unless PRG= is given**;
  Hatari's breakpoint skip count must be >= 2.
- (Stage 76) **Test hook names must fit 8.3** (8 characters, then .TST):
  atari_flag_present compares GEMDOS's 8.3 form, and Steem's GEMDOS drive
  mangles a longer name (NOSUBMASK.TST was never seen there; Hatari cuts
  it to NOSUBMAS.TST, which matched). Stage 76's hooks were renamed.
- (Stage 76) **Hatari's "profile callers" exclusive cycles include the
  interrupts that came inside a function**: in a conversation the band
  splits are ~30 % of the CPU, so e.g. blit_core showed 407k "exclusive"
  where the flat profile has 24k. Exclusive costs from the flat profile
  (profsum.py, the address list); the callers table for calls and
  inclusive costs.
- (Stage 76) **What is on the screen already need not be composed**: a
  frame drawn under a text that is on the screen equals the frame drawn
  through (its mask less the text's) - one write a group, the text never
  touched, no copy. The text is only where its stamp's clip put it
  (ovl_v*), not the whole cache.
- (Stage 70) **Measure the margin, not only the misses**: the band
  split's first look came a few dozen cycles before its line's end in
  both emulators - 0 late there, yet any real-hardware difference
  tipped it. A whole line of margin (early fire) costs ~8 % CPU in
  banded screens and removes the dependency. Also: a TBDR write to a
  *running* MFP timer only sets the reload - stop it (TBCR=0) first;
  and an `addq` between a `tst` and the branch that reads its flags is
  a whole-line bug.
- (Stage 69) **"On time" must mean "the colours were in before the line's
  pixels", not "the handler looked before the line"**: a raster write
  takes time (a 16-colour movem.l ~72 cycles, doubled under the DMA's bus
  use) and the blank between lines is ~190 cycles. Measure where the write
  ended, not only where the wait began - eleven stages chased a count
  that could not see the streak the tester described.
- (Stage 68) **On DharkStar's STE with an SD4ST+ Mini the ACSI DMA leaves
  the CPU ~51 %** while data comes in (adisk_wait's measure). Any raster
  work that can overlap a transfer needs its margin decided *before* the
  transfer starts: start reads in the gap after the band chain, never
  mid-chain. And the autoplay's virtual clock skips the sleeps where the
  real game polls - timing of polls in Hatari runs is not the real one.
- (Stage 65) **The ACSI DMA's bus use slows interrupt handlers on a real
  STE** (DharkStar: late splits at IPL 3 in any code while own reads ran,
  no mask held); emulators don't show it. And **a Timer B fired before
  its line can leave the next event pending**: clear IPRA bit 0 before
  re-arming, or the next interrupt (the border's) comes at once.
- (Stage 64) **On a real STE the DMA status's bit 0 can be low after a
  complete ACSI read** (DharkStar: every 2-sector read, target status 0;
  1-sector reads not). TOS's dmaread and AHDI never test it; Hatari never
  sets it. Judge an ACSI read by the DMA address counter (it must stand
  at buffer + count x 512) and the target's status byte.
- (Stage 63) **A raster handler that never waits has no margin left**:
  cb_split was armed a line early so that it could wait for line L-1's
  end, but its dispatch, register saves and table work took that whole
  line - in Hatari and Steem alike its poll never waited (a histogram of
  polls: all 0-1). Its margin was line L's left border, and in Steem one
  ~100-cycle movem.l where the interrupt came made a split late. Measure
  the wait (polls before the line end), not only "late": 0 late in
  Hatari meant nothing. And an interrupted PC ring on the late path names
  the cause at once (memcpy, not a held mask).
- (Stage 63) **Steem SSE's Linux build crashes in its first alert without
  X fonts** (xfonts-base / -75dpi / -100dpi); with them it runs headless
  on Xvfb, boots TOS from a GEMDOS drive's AUTO folder (BootDrive=2) and
  quits cleanly on WM_DELETE_WINDOW. TOS 1.62 halts at reset in it here;
  its own TOS 2.06 runs.
- (Stage 61) **An ACSI command byte goes out with the mode already set**:
  a long write to $FF8604 is $8604 (the byte) then $8606 (the mode for the
  next byte). Set $088 before the first byte and carry $8A in every long
  write ($0A in the last). With $88 in the first byte's own long write
  the second byte has A1 low - tolerated at byte 2 only (Hatari's hdc.c),
  fatal after ICD's $1F marker.
- (Stage 61) **A driver's held interrupt mask is the driver's, not the
  bus's**: the game's own ACSI read leaves the mask alone and the DMA
  chip moves the data; Hatari: 0 late band splits in a conversation
  streaming music and speech from an ACSI image.
- (Stage 60) **An estimate that holds the worst case can stop a gate
  from ever choosing**: the read gate's disk factor went up at once to
  the slowest read and decayed 1/32 a read - one read with a 10-15 ms VBL
  in it put a real STE at 3.23 x, and then no read size "fit" anything.
  Keep the worst apart (for the log) and steer by a high percentile (up
  1/16 above, down 1/112 below: ~7 in 8).
- (Stage 60) **GEMDOS reads in logical sectors**: a partition over 32 MB
  has 1-8 KB logical sectors (a 60-120 MB sound pack is on one); part of
  a sector costs the whole sector into GEMDOS's buffer plus a copy, an
  unaligned read two or three driver calls. Read streams in whole
  logical sectors of their drive (BIOS Getbpb), ending on one.
- (Stage 60) **The autoplay shot starts at display line 0** (the video
  base registers): at 200 lines rows 0-199 of the PNG are what the
  monitor shows, rows 200-239 are not.
- (Stage 58) **A raster chain's re-arm must count from where the beam
  is, not from where it should have been**: each band split arms Timer B
  with a DE-end count relative to the moment it runs; a split held off q
  lines that corrects only one line makes the next q - 1 late, and a disk
  read's repeated holds add up down the chain (a real STE: 20 lines). Read
  the counter again just before the arm (a late split written near its
  line's end sees that DE end pass first) and take off every whole line.
- (Stage 58) **The band handler's on-time path has ~80 cycles to spare**:
  agfx.c's count (L' - L - 1) assumes Timer B is armed before line L's DE
  end. 60 cycles more between the palette write and the arm made one split
  in ten a line late in Hatari, a divu there one in two (and the same for
  the bands below the border in timer_b_border). Anything new in a Timer
  B handler goes after the arm; measure with rt_menu.txt and no slow-disk
  hook: "late 0" is the baseline.
- (Stage 58) **The bottom border's Timer B needs more slack while a disk
  read runs**: every border lost under SLOWHD.TST came less than a line
  past the sync point (both stages, instrumented). 3 lines of slack (TBDR
  196) suit TOS's Timer C; a driver's ~5-line holds need 5 (hw_bl_eff
  194 during reads). And a disk read that cannot avoid the band splits
  must still not reach the next border's Timer B: a lost border is a
  black bottom for a frame (and perhaps a scaler's resync), a late band
  edge a few lines.
- (Stage 58) **Main code polls come once or twice a frame**: a gate
  that wants a read to start in a 16-line window rarely gets a poll there;
  spinning for it was tried - in Hatari the VBL (with the sound fill)
  comes ~89 lines before display line 0, i.e. right at a 240-line
  picture's gap start, so the window was often taken.
- (Stage 58) **In the borders the video counter cannot say where the beam
  is**: it stands still from the display's end to the VBL's reload, then
  at the base until display line 0. A gate that placed disk reads by it
  took 113 lines for one. MFP Timer A (free-running, 12288 Hz, 1.27 lines
  a tick) noted by an on-time split near the display's end gives the line
  to ~1. Hatari's VBL comes ~89 lines before display line 0 at 50 Hz -
  timing from the VBL is not portable.
- (Stage 58) **A 200-line picture's band table still has the bands below
  line 200** (the pictures are 240 lines): hw.s stops the chain there,
  but anything else that reads the table (the read gate) must skip them.
- (Stage 57) **What the CPU can see of a picture problem**: not the
  monitor, but everything the machine does to the signal - whether the
  bottom border opened (Timer B counting the lines below 199: they exist
  only if it did), each frame's length (MFP Timer A, free-running, read at
  the VBL), the video registers, and whether a disk read held the
  interrupts when a Timer B came late. Count it every frame in hw.s and
  log it at screen changes (a GEMDOS write there disturbs nothing) and at
  a player's key (Alt+Help): a tester's log then says which of the causes
  it was. A log written only at exit is lost when the player resets.
- (Stage 82) **A DMA read slows a counted wait, not just one
  instruction**: an ACSI read's 16-byte bursts took ~half of DharkStar's
  bus, so the ~200 counted cycles from the border's sync point to the 60
  Hz write took ~400 and missed the check at 500 - the bottom border
  lost in 6-11 % of the frames with reads. Stage 71 set the uniform 4 MHz
  case aside as "not a real machine's"; for any wait across the DMA it
  is. Time such waits by a clock the DMA does not slow (MFP Timer D, 13
  cycles a tick) and model it with hatari-slow's HATARI_CPU_BURST.
- (Stage 57) **The bottom-border switch has a safe stretch, not just a
  deadline**: 60 Hz must be in force at the check (STE cycle 500), but
  written before HSYNC starts (460; 456 at 60 Hz) it moves the pulse's
  leading edge - a phase jump every frame - and written between 496 and
  500 the GLUE misses the pulse's end at 60 Hz. Hatari shows neither: it
  emulates the GLUE, not the monitor. Stage 1's 472 was 12 cycles from
  one edge; 476 is centred (Hatari 2.4.1 video.c's STE timings).
- (Stage 57) **Every raster wait at IPL 7 needs a bound**: cb_split
  waited for the counter to pass the end of line L-1 - in a 200-line
  picture (and in a real frame whose bottom border failed to open) a
  split below the display's end never sees that line, the counter stands
  still, and the machine hangs with interrupts off. Hatari's 240 and 224
  lines always had the lines (60 Hz: 226 DE lines), so it never showed.
- (Stage 57) **A US TOS desktop is 60 Hz**: Hatari's and Steem's US TOS
  1.62 boot at 60 Hz, so "the desktop's rate" as a default changes what a
  US-TOS emulator user sees; test runs (*.TST) keep 50 Hz.
- (Stage 56) **No session had ever sent a joystick packet**: autoplay
  writes UQM's control arrays, the benchmarks run the computer, and hplay's
  keys are IKBD key codes - so a whole player's path (a stick in the mouse
  port, the sets, the picker's "down") was never exercised. tools/joy's
  fakejoy.so gives Hatari two SDL sticks driven by a file: real $fe / $ff
  packets. A feature with two players needs a test with two inputs.
- (Stage 56) **The setup page's control-set names come from the PC's
  uqm.key** (libs/input/sdl/input.c): a platform without that input
  driver must fill input_templates[].name itself, or the page shows
  blank choices that look like nothing to choose.
- (Stage 55) **The game never set the resolution or checked the
  machine**: TOS starts a .PRG in the desktop's resolution, and a colour
  desktop is often medium - the game drew 4 planes into a 2-plane
  mode. Hatari always booted low, so no session ever showed it. Before
  anything touches the hardware, amain.c atari_preflight checks what a
  player's machine can differ in (monitor, _MCH, memory, UQM.PAK) and
  says so on TOS's screen; low resolution is set and put back.
- (Stage 55) **A bomb with the game's interrupts installed hangs the
  machine**: TOS's bomb handler returns to the desktop with the game's
  VBL, Timer B, Timer C and ACIA handlers (and freed code under them).
  hw.s's crash handler puts the vectors and the MFP back first, clears
  the MFP's in-service bits (a fault inside a handler), then logs. The
  log's "text + X" is the PC's offset in the text (addr2sym.sh X 0).
- (Stage 55) **m68k-elf gcc reads an odd constant address a byte at a
  time**: `*(volatile long *) 1` became four move.b (strict alignment) -
  no address error. A deliberate fault needs inline asm.
- (Stage 55) **Hatari refuses TOS 1.06 / 1.62 as a Mega STE**: a Mega STE
  needs a TOS 2.0x image (or EmuTOS) to be tried in emulation; none here.
  The speed register is probed under a bus-error trap, so the code does
  not depend on TOS reporting a Mega STE in _MCH.
- (Stage 55) UQM's log level log_User is log_Fatal: the start-up banner
  is "fatal". A screen message keyed on the level showed the banner;
  the reasons are set where they are known (atari_set_fatal).
- (Stage 55) **A counter is only as good as its "when"**: known issue 6b
  sat open for 45 stages as a rare music dropout; the starve counter ran
  from the moment st_on was set, before the ring's first fill. Log the
  cause next to the count (the longest poll gap and its call sites)
  before hunting the effect.
- (Stage 55) **UQM.PAK's index: bit 31 of an entry's size marks a
  directory listing** (its offset + size is not a file range).
- (Stage 54) **A palette that hides drawing must hold every pusher**: the
  sale's start is drawn behind band tables that are all black, but the
  comm screen pushes its band colours from several places (colormap steps,
  fades, the rescan's end); cb_push does nothing while the sale's black
  shows, and the sale's own end pushes the colours. And a pen made visible
  for a message shows wherever it is used on those lines: pick one the
  rest of the line does not use (counted over whole bands - a band's
  colours hold for all its lines, not only the message's rows).
- (Stage 54) **Something drawn after a clear stays on the black**: UQM's
  Flash_terminate restores the flashing item's own picture - after the
  STE's picture leave had already faded and cleared the screen, so the
  selected main-menu item stood alone in the plain colours through the
  fade. Look at what runs between a screen's "clear" and the next screen
  (a shot there: MENUSHOT.TST).
- (Stage 54) **rtburst.sh's timing is loose under fast-forward**: the burst
  polls DUMPS.TXT every 0.5 s of wall time, which can be many seconds of
  game - a run can pass the key, or end, before the burst starts (and the
  burst then blocks writing to the dead fifo: pkill it). Use it to see a
  thing; check it with autoplay shots at fixed points (SALESHOT.TST,
  MENUSHOT.TST, CARGOSHT.TST), converted with BANDS=1.
- (Stage 53) **-Os pays on cold code, and the test driver is not cold**:
  the conversations' scripts, menus and save / load built -Os gave 116 KB
  of heap and no measurable cost - but uqm/autoplay.c at -Os made every
  session ~0.2 % slower under the virtual clock (it runs every frame and
  its work is counted). Bisect a timing change by building halves of the
  file list; keep the measuring code's speed fixed.
- (Stage 53) **Rounding a heap chunk to 8 KB makes code cost 8 KB at a
  time**: the first chunk (__mallocChunkSize) is now taken exactly and TOS
  keeps 52 KB - the program's size moves the heap byte for byte. BSS too:
  a static array is heap (two rectangle lists cost 3.8 KB until shared).
- (Stage 53) **A probed snapshot needs a cheap probe**: DrawSISFrame's
  frame (~0.6M of fills) put back from 7 distinct rows - but the probe
  walks the whole C draw chain (~0.38M for ~45 primitives) and the restore
  through libcmini's memcpy (160-byte rows: ~1k cycles each) cost 0.25M:
  a hit cost more than drawing. Stage 45's panel snapshot works because
  the panel's text and stamps cost far more than their probe. The frame's
  drawing has fixed inputs, so it is keyed on them instead (palette
  version, canvas, the context's clip and draw mode), checked by FSCHK.TST
  in every session (draw and compare); a movem row copy restores it.
  FSLOG.TST showed the canvas's scissor flag varying with no effect - a
  key part that varies with no effect on the pixels only costs hits.
- (Stage 53) **A loop moved to assembler can lose where the count is
  small**: arena_erase's rectangles in one aclip_rects call saved ~10k a
  hyperspace frame (~26 rectangles) and cost ~600 cycles an IP frame (a
  few): the call's set-up outweighed the C it replaced. A threshold (10)
  keeps both.
- (Stage 53) **port/build.sh does not see #included .c files**:
  libs/uio/hashtable.c is compiled through stringhashtable.c and
  charhashtable.c - a change to it alone rebuilt nothing (the first test
  "measured" an unchanged PRG). Touch the includers, and make the stage's
  PRG with FORCE=1.
- (Stage 53) **Autoplay can check a real-play-only path**: the held keys'
  shortcut depends on the IKBD's events, which autoplay never sends;
  STILLAP.TST applies the same rule where autoplay set the same controls
  as the frame before (a memcmp) - the sessions then exercise it
  (s02's battles -7.8 s of work, dumps identical).
- (Stage 52) **The comm bands' kept pens are read once**: the pens the
  frame and the status panel use on the window's lines are found when the
  window opens (cb_scan) - anything drawn there later in another pen
  (the cargo display of a sale) shows the alien's band colour. Keep them
  when it is drawn (atari_comm_panel_pens), and judge the result with a
  shot that has the bands (`BANDS=1`): the autoplay shots before stage 52
  had only the top palette, so a comm screen always looked "rainbow" and
  a fix that took the alien's pens looked right.
- (Stage 52) **`mark_rows` is NULL outside an arena frame**: mark () then
  writes into the exception vectors (address y * 4) and the program dies
  later somewhere else (bus errors in lm_cols). Any new code that writes
  to mainc's planes itself must check it, as mark's other callers do.
- (Stage 52) **The comm fit is freed once the pens are made**
  (atari_comm_begin): cb.band[] points into freed memory afterwards - a
  second cb_pens must read `_comm/<race>` again.
- (Stage 52) **Malloc's 8 KB step at start, again**: ~5 KB of new code
  cost 8 KB of heap. amain.c keeps 60 KB back (was 64: TOS keeps 52-60
  KB); `__attribute__ ((optimize ("Os")))` on code that runs once a
  screen saved ~1 KB; a static function with a second caller is emitted
  twice (inlined and out of line) - `noinline` saved 1.2 KB. UQM.LOG's
  "start:" line gives what TOS had: the PRG must keep it at or above
  2609153 bytes for the 2239 KB heap (stage 52's: ~40 bytes over).
- (Stage 52) **Defined worlds are outside every offline table**: Earth's
  map is a picture (SurfDefFrame), so SURF.PAK and stage 49's orbit
  records (from the oracle's orbdump) skipped it, and its shield halo was
  computed in doubles: 16 s of a 19 s orbit entry. The STE itself can
  write a table's inputs (DEFDUMP.TST) where the oracle never goes.
- (Stage 51) **TOS's Super (ssp) does not give user mode the stack you
  are on**: from supervisor mode it sets SSP = ssp and returns with the
  USP register as the start-up's Super (0L) left it. A program that goes
  back to user mode at another stack depth than it left (atari_shutdown,
  an atexit handler, v atari_startup) must set USP first (`move.l sp,a0;
  move.l a0,usp` before the trap). Hatari's TOS caught the stray rts
  quietly (Pterm (-1) in a GEMDOS trace); only the missing log lines of
  the handlers after it showed it.
- (Stage 51) **Measure a frame rate on the real clock where the game
  paces itself**: hyperspace's Real Time pacing skips drawing when behind,
  so "cycles a drawn frame" said ~19 fps while ~10 were drawn - each
  frame not shown still cost its logic and the radar (the frame callback
  ran before the skip was decided). `rt_hyper.txt` with FPSLOG.TST gives
  the frames drawn; LOGIC.TST profiles a frame not shown.
- (Stage 51) **A partial redraw can cost more than a whole one**: the draw
  memo's changed boxes (made for the lander's scan map, whose stamps are
  expensive) cost hyperspace's radar ~176k cycles a changed frame more
  than one whole replay - each box replays every entry clipped, with its
  own clear. Count what each path does on the screen that uses it
  (`memo:` line at exit).
- (Stage 51) **A cache that turns itself off by a threshold may never be
  on where it is needed**: stage 39's size bins were dropped under 16 big
  free blocks - and a heap of ~100 free blocks is mostly small pieces, so
  the large requests walked every piece. A list of only the blocks that
  can answer (n >= MB_MIN: a free block under MB_MIN never fits) gives
  the same choice exactly; MALLOCCHK.TST proves it per request, the "heap
  at" lines (identical) for the whole run.
- (Stage 50) **Which temporary buffers are part of the heap's layout,
  again**: a small image file's malloc'ed buffer, held while its canvas is
  allocated, removed (the file read in place in the pack's window) - free
  memory the same, s03's largest block 590 -> 325 KB from its third
  conversation on. A static buffer (the streamed frames') can go without
  any such effect. Run the session with the new path's test hook off
  (NOPEEK.TST here) to see which change moved the layout.
- (Stage 50) **A resource the PC keeps for ever can be kept on the STE
  for the path that needs it**: the IP graphics (~120 KB) from a system's
  exit to the next system entry - free memory in hyperspace stays above
  the screens' thresholds - and given up where the next screen needs the
  heap (the encounter branch of starcon.c's loop) or when malloc fails
  (atari_squeeze). A flag says whether they are in use: the squeeze must
  never free what a system shows.
- (Stage 50) **A bundle limit set for one reason can outlive it**:
  mkpack's 64 KB .ani bundle limit was for bundles read whole; over 64 KB
  the STE streams them frame by frame anyway, so four ship animations (and
  the flagship's hyperspace frames once their planes were added) read a
  file a frame for nothing. ANIBLOG=1 lists what is left out.
- (Stage 49) **A temporary buffer's size can move the heap for the rest
  of the game**: the .ani text read into a buffer one byte longer (a NUL
  after it) - malloc's rounding made some of those blocks 4 bytes bigger,
  and the frames' canvases are allocated while it is held - took s03's
  largest free block from 534 to ~300 KB from its third conversation on
  (a lander arena then had no room for its copy: 150 full redraws). A
  buffer freed before anything else is allocated is harmless; one held
  across long-lived allocations is part of the layout. Compare the "heap
  at" lines against a reference with the same heap at start (the 8 KB
  steps hide everything else: build the reference with the same BSS).
- (Stage 49) **Work that depends only on data the pack already decides
  can be done offline exactly**: an orbit's palette fit and shade
  searches are functions of the map's colours and counts - the oracle
  (pristine UQM + autoplay) can enumerate every world's map and the
  STE's own C, compiled for the host, can do the work; store the inputs
  with the outputs and take a record only where the inputs match
  (stage 48's rule). The run-time check mode (ORBCHK.TST) proves the
  host and the STE agree.
- (Stage 49) **A test hook check was a GEMDOS Fopen**: atari_flag_present
  is called at many screens, not only at start, and atari_test_flag of a
  missing file asked GEMDOS at every call - CheckShipLocation's three
  inner-system hooks did it at every IP frame since stage 11 (three
  Fopen calls a frame; ~0.7 ms of libcmini code, a directory search each
  on a real disk). Hatari's GEMDOS drive makes the trap free, a real disk
  does not: count the GEMDOS calls of a per-frame path. The *.TST names are now listed
  once (8.3 form, as GEMDOS truncates: "ANISCANCHK.TST" is
  "ANISCANC.TST" - keep hook names 8.3).
- (Stage 48) **An offline conversion can be exact without replaying every
  run-time choice**: store the inputs it was made for (here each band's
  pens of the indices a frame uses) and let the run time make its own
  lookups as before - with their side effects, cb_nearest's entries in the
  pen table - and compare; take the file only where all agree, else do
  the work as before. CBPLCHK.TST-style "both, compared" proves it; a
  pack made for other inputs (CBPL_RESV) proves the fallback.
- (Stage 48) **Moving per-item work into one buffer saves little unless
  it removes work**: ORing each glyph into a string mask cost what each
  glyph's atext did; the gain was the text pass (the same glyphs) reusing
  that mask, and getLineWithinWidth no longer re-measuring the line from
  its start at every word (quadratic). Look for repeated passes over the
  same data before tuning the per-item loop.
- (Stage 48) **A state reset in a shared "begin" can undo a memo**: the
  text pass's line set-up reset the rows the trace pass had recorded, and
  it drew nothing - only prgcmp's shots (t_comm) showed it. Keep a memo's
  own copy of what it needs.
- (Stage 47) **A cache of many small blocks can cost more after its
  screen than it saves on it**: the comm subtitle's trace masks kept per
  glyph while a conversation ran (freed at its end) made each page ~10 ms
  quicker - and every load later in t_races 2-5 % slower (DoIpFlight
  +2.5 s over the session). Judge a cache by a whole session's tprof
  totals (prgcmp's a/ and b/ UQM.LOG), not by the screen it is for.
- (Stage 47) **The PRG's size moves the heap by 8 KB steps**: amain.c's
  chunk (free memory - 64 KB) is rounded up to 8 KB by malloc, so 4 KB
  more text cost 8 KB of heap at start (2199 -> 2191 KB). Read the "heap
  at start" line when the text grows.
- (Stage 47) **Look where a memcpy is called from before blaming the
  read**: stage 46 read the station's 1.6M memcpy as copies out of the
  pack's read buffer; profincl.py ... memcpy in showed
  atari_canvas_from_aimg copying each 6.3 KB file out of its malloc'ed
  buffer (the station's .ani has no bundle; its frames were under the
  8 KB stream threshold).
- (Stage 46) **Keeping a resource for later is a heap decision first**:
  the starbase's rotating station looked like 1.1 s of loading at each
  return to its menu, but its 33 frames (one 320 x 240) are ~470 KB with
  their planar versions. Kept, the heap at the shipyard fell to ~225 KB
  free - and under 256 KB free agfx.c's sparse path (the power lines'
  colour cycle) gives up, so the hangar converted 0.3 s of picture every
  second frame. Log "heap at" where a kept thing will sit (atari_heap_log)
  and read the screens' thresholds (sparse 256 KB, parking 150 KB,
  pre-shifted 400 KB) before keeping anything big.
- (Stage 46) **A search hint that only works one way works half the
  time**: free()'s address-ordered insert started at its hint only when
  the hint lay below the block; with the two-ended malloc a resource's
  frees alternate between the heap's ends, so the walk began at the head
  most of the time. The list is doubly linked: walk back from the hint.
- (Stage 45) **The heap's layout moves with the size of a Canvas**: 4
  bytes more in every Canvas (a new field) took s03's largest free block
  from 554 to 271 KB from its third conversation on (a ship's load +0.09 s)
  - nothing else changed. A block kept from mid-game on (11 KB) did the
  same. Compare the "heap at" lines' largest blocks of both PRGs after any
  change to a struct that is allocated often or to a long-lived
  allocation; keep sizes (pack flags into bytes) and allocate what lives
  for ever at start.
- (Stage 45) **The probe (atari_probe_begin / _end) is a way to cache
  any screen drawing**: draws to the screen are hashed, not done. What
  the hash must also know: which picture (a pointer is not enough - freed
  and made again at the same address: Canvas `born`), the colormap's
  version, the context's origin for strings, the palette version. Verify
  a cache like this with a mode that draws anyway and compares
  (SISCHK.TST). A probe still costs ~1/3 of the drawing (the draw calls'
  own plumbing).
- (Stage 45) **A font effect's image backing has the pens of the palette
  it was made in** (the shipyard's "FUEL" label in the outfit's pens when
  a kept one was reused): anything made by drawing into a planar image is
  keyed by the palette version.
- (Stage 44) **Hatari's GEMDOS drive hides the cost of GEMDOS calls**: a
  trap is answered on the host, so a profile or the autoplay clock shows
  only the trap. The save game was read and written one GEMDOS call a
  byte (load.c read_8 -> uio_fread -> libcmini fread -> Fread, which is
  unbuffered) and it looked like 0.05 s. On a real disk each is a trip
  through GEMDOS and the driver. Count the calls (profincl.py ... fread
  in), not the cycles, for anything reading host files; auio.c's host
  streams are buffered now (NOHOSTBUF.TST: not).
- (Stage 44) **libcmini's stdio is not stdio**: fread / fwrite are one
  Fread / Fwrite each (no FILE buffer), and size * nmemb, rc / size are a
  __mulsi3 and a __udivsi3 a call. Byte-at-a-time callers need a buffer
  and a fast path of their own.
- (Stage 44) **A tight search may not prune**: ap_shade's pen-pair search
  (15 candidates, ~600 cycles each) - a bound that skips a candidate whose
  line cannot beat the best reached only ~10 % of them (one dither mix
  seldom gains much on the nearest pen); per-pair tables of the mix steps
  cost more to build per orbit than they saved. Count what a shortcut
  would skip (profaddr.py's execution counts) before writing it.
- (Stage 43) **Look for library arithmetic in code that runs per frame
  of a transition**: push_palette's `r * fade / 255` was 3 __mulsi3 + 3
  __divsi3 a colour, 53k cycles a push, pushed every frame of every fade
  (0.25 s of a system entry). `tools/profincl.py DIR 0 __divsi3,__mulsi3_internal,L2 in`
  names the callers (libgcc's __divsi3 shows as "L2" calling __udivsi3).
- (Stage 43) **A free list that never merges costs the heap its large
  blocks**: libcmini fast bins (exact-size LIFO lists of freed small
  chunks) took ~2 % off a ship's load but the chunks they held split the
  free space - the largest block at s08's battle start 308 -> 206 KB.
  Left off (FASTBIN.TST). Compare the "heap at" lines' largest blocks of
  both PRGs (prgcmp's a/ and b/ UQM.LOG) after any allocator change.
- (Stage 43) **Known issue 8 was not the BLiTTER**: the halo blitted
  last through the BLiTTER (VISBLT.TST) equals the CPU's picture; the
  damage stage 11 saw was most likely planes half written while a blit
  ran on the screen on display (stage 20's finding).
- (Stage 42) **gcc turns `(long) (short) a * (short) b` back into a
  __mulsi3 call** when its loop optimiser rewrites the induction (40 such
  places, 3 a row in cb_planar): agfx.c's MUL16 is now amath.h's
  atari_muls16 (asm), which it cannot touch. Count `jsr __mulsi3` per
  function in `m68k-elf-objdump -d` after changing a hot loop.
- (Stage 42) **A cache that only fills can be full of another screen's
  things**: hyperspace found the pre-shifted pool full of the menus'
  copies and its own stars went to the BLiTTER at ~4.8x the cost. A pool
  needs a way to give up what an earlier screen made (pre_room).
- (Stage 41) **"Played once" is not "stops at the end of the song" for a
  MOD**: UQM's MikMod is opened with loop = 1, so a MOD whose order list
  ends with a jump back (Bxx) never ends on the PC, whatever PlayMusic's
  Continuous says; libopenmpt's first pass (the pack's once_end) stops
  there. `tools/modflow.py` tells the two kinds apart; asnd_dma.c's
  `self_loop[]` lists the ones the game plays once (introx, victoryf).
- (Stage 41) **No rate starts the display before line 34** (50 Hz: 63,
  60 / 71 Hz: 34). Opening the top border is a 50 Hz display starting at
  34; at 60 Hz there is nothing above to open.
- (Stage 40) **On the STE a write to the base's high or mid byte
  ($FF8201/03) clears the low byte ($FF820D)**: write low last. Every
  256-aligned base hides it; a base 1600 bytes into a buffer showed it (a
  flip that never latched). And write mid before high: hw_flip's torn
  check (stage 19) knows a half-written base by its middle byte.
- (Stage 40) **The GLUE's 60 Hz frame**: 263 lines of 508 cycles, display
  34-233, blank from 258, VSYNC/reload at 260. Its bottom border opens
  with 50 Hz across the check at line 233 (cycle ~500): 224 lines, never
  240 (the display cannot start before 34). See STAGE-40.
- (Stage 39) **Turning raster bands off with their picture still on the
  screen shows that picture in the plain palette** until something draws
  over it. Black the banded area first, while the bands still show (a
  band table with the picture's pens black, then a fill with plain pens),
  then switch: atari_comm_blackout.
- (Stage 39) **A cheaper algorithm can lose on a short list**: malloc's
  bins cost more to keep than the best-fit walk where the free list is
  short (Super Melee: +25 % of a ship's load). Measure both ends (a
  fresh melee, a late adventure screen) before keeping a data structure;
  the bins are now only kept while the list is long.
- (Stage 38) **A real hard disk read holds the interrupt mask** for up to
  ~5 lines at a time (Iron Seed's HWCHECK, two real machines: 80-98 % of
  Timer B interrupts late while a read runs). The bottom border has ~2.7
  lines of slack, a band split less. Hatari's and Steem's GEMDOS drives
  never show it: test with SLOWHD.TST. Any new disk read in a screen that
  shows (a stream, a load during play) should go through asnd_dma.c's
  timing (`atari_rd_begin` / `atari_rd_end`, or rd_fread for a stream).
- (Stage 38) **A log line is a GEMDOS write**: it delays Timer B by itself.
  A diagnostic that logs per event inside a timing measurement measures
  itself (RDLOG.TST did) - count in memory, log at the end.
- (Stage 38) **`cheat win` loads the battle's ships and skips the battle**
  (battle.c tests instantVictory once, after InitShips): good for memory,
  not for the battle's frames - for those, `fight MAX soft`.
- (Stage 24) **UQM keeps the lander, solar-system and hyperspace data
  loaded for the rest of the game** once seen (their frees are commented
  out in solarsys.c) - ~500 KB with the unused orbview.ani. On the STE
  they go when their screen is left. Before blaming fragmentation, run
  with MEMMAP.TST and read the "res:" lines.
- (Stage 24) **A pen that differs is not a pen that shows**: cyan on
  light blue, dark blue or near-black on black. Look at every new screen
  next to the oracle's shot for *missing* things (the starmap's grid and
  fuel range, a menu's selected item), not only wrong ones.
- (Stage 24) **A context's clip rectangle moves the drawing origin** to
  its corner: a stamp drawn "at 0, 0" under a clip rectangle at (0, 112)
  lands 112 lines down.
- (Stage 24) Under autoplay's virtual clock a wait can be an artefact:
  ScreenTransition's sleep loop runs there (stage 15) and each sleep
  flushes the screen - with a fade running on a banded screen that was
  61 palette pushes. Check a long "tprof" frame with a real-time run
  before optimising it.
- (Stage 23) **RGB canvases are a trap on the STE**: anything that makes
  one (RotateFrame, a scaled draw, CreateDrawable without WANT_PIXMAP) is
  4 bytes a pixel and per-pixel C. Search UQM.LOG for "out of memory: rgb"
  after any new screen.
- (Stage 23) **A file read whole and then decoded needs two blocks of its
  size**; late in a session the largest free block is ~50-100 KB. Decode
  from the pack in parts (auio_pack_locate / auio_pack_read).
- (Stage 23) **Two colours the PC tells apart can share a pen**: text on
  its own background then vanishes without any error. The contrast rule
  catches strings; look at new screens next to the oracle's shot
  (same script, `shot NAME`: OUT/o/NAME.bmp v OUT/NAME.png).
- (Stage 23) `until F` needs F to run two frames: DoCommunication between
  talk segues runs one - wait for DoTalkSegue instead. strun.sh takes the
  PRG at its start: a build during a run does not change that run.
- (Stage 22) **Inside an arena frame a black DrawFilledRectangle is the
  arena's erase, and its rectangle is the arena's window** (arena_erase:
  "another window: every buffer starts again"). The lander fills its
  whole window at the map's edges; filling only the uncovered rows (tried)
  changed the window every frame: async_rows 12k -> 55k a frame.
- (Stage 22) **Nothing modal may draw inside an arena frame.** Between
  `atari_arena_begin` and `atari_arena_end` mainc draws into a back
  buffer that is only shown at the end's flip; a wait for the player in
  between (the lander's discovery report, from the collision check) is
  invisible. The PC's UnbatchGraphics around such a wait is the marker:
  wrap it in `atari_arena_suspend` / `atari_arena_resume`.
- **ABI trap (solved by switching compiler):** gcc's m68k-linux target
  hard-codes STRICT_ALIGNMENT 0 (config/m68k/linux.h), so it emits word/long
  accesses to odd addresses (struct copies, memset of char arrays, bit-fields)
  - fatal on a 68000. Stage 2 builds a proper m68k-elf gcc. Stage-1 notes:
  gcc's m68k-linux target lets byte-only structs sit at odd
  addresses and still copies them with move.l (and ignores -mstrict-align).
  `tools/align1.py` found 5 such types (Color, joy_char, LIFEFORM_DESC,
  ELEMENT_ENTRY, bool_option) -> `ATARI_ALIGN2`. Bit-fields after a char
  (GNU regex) do the same -> regex dropped, auio matches suffixes instead.
  Re-run both scans after adding C code: compile with -g -O0 into a temp
  dir, then `python3 -I tools/align1.py *.o`.
- **Bottom border (Hatari STE):** the 50 Hz bottom check is at cycle ~502 of
  the last display line (HBL 262); 60 Hz must cover it and 50 Hz must be
  back before line 200's DE start (~cycle 56). Polling alone jitters by
  70 cycles under load, so timer_b syncs on the video counter
  (SYNC_OFS=110 bytes into line 199) and cancels jitter with `lsl.l dN`
  (8+2n cycles). Result: switch at cycle 472, back at 16 of the next
  line, every frame. Timer B fires 3 lines early (TBDR=196): at 2 lines
  TOS's Timer C occasionally delayed it past the sync point.
  Real hardware may need SYNC_OFS/BORDER_NOPS/HOLD_NOPS tweaks
  (`trc.sh`-style Hatari trace: `--trace video_sync,video_border_v`).
- libcmini's malloc asks GEMDOS for chunks; amain sets one big chunk.
  An allocated chunk's two link fields are unused: malloc/calloc/realloc
  and HMalloc put their caller's address there, `atari_heap_map` (amain.c,
  MEMMAP.TST at battle start) adds them up per caller and
  `tools/memmap.sh UQM.LOG` names the functions. `atari_heap_log (where)`
  logs free / largest block (start, kernel, melee menu, battle start).
- **Watch the heap** (4 MB STE: 2.49 MB at start). At a battle's start
  ~1.75 MB is in use: indexed image data 410 KB, planar caches 330 KB,
  pre-shifted sprites up to 240 KB (skipped under 400 KB free), colormaps
  138 KB (136 x 1 KB, could shrink), pack index 125 KB, three display
  buffers 140 KB. Per-image tables must be shared (`blob_intern`, agfx.c):
  a 1 KB palette per image was 590 KB.
- **The sound kernel must end tunes that do not loop.** The battle waits
  on `DittyPlaying ()` (tactrans.c) before the loser's next ship; a kernel
  that reports "playing" for ever freezes the melee after the first kill.
- `atari_test_flag` is one-shot per name (first 16 names): asking twice
  for the same flag gives 0 the second time. `atari_flag_present` just
  looks for the file.
- The benchmark seeds the planet and the captains' names too (melee.c),
  else frozen frames differ from run to run where the planet shows.
- **Screen base is latched before the VBL handler runs**: a base written in
  the VBL shows from the next frame. Timer B's `border_target` moves with
  the frame that really shows the buffer (stage 3c: see "Video base
  writes" below).
- **BLiTTER quirk** (found by `blt_selftest`): with X count 1 and FXSR the
  Y increment is applied after the prefetch; such blits are widened to 2
  words with end mask 3 = 0. Use shared bus mode + `tas` restart loop
  (HOG would hold off Timer B).
- **File writes during battle** (UQM.LOG via GEMDOS) can delay Timer B and
  flash the bottom border; periodic battle logging is opt-in (FPSLOG.TST).
- UQM calls `PLRPlaying ((MUSIC_REF)~0)` meaning "any music": stubs must
  not dereference it.
- **build.sh has no header dependencies**: after editing a header (struct
  layouts!) run `FORCE=1 port/build.sh`.
- UQM's setup menu redrew the whole screen every frame (~0.5 s each on the
  STE, drawn straight to the screen). It now redraws after input or a page
  change only. Key taps shorter than a redraw were lost: the IKBD handler
  now latches presses until the next poll.
- Text: UQM draws glyphs through a "backing" image of the text colour,
  recreated when the colour changes. A canvas filled whole by one pen is
  flagged `solid`; such glyphs go to `atext`. Fully opaque converted
  images get `mask_full` and are copied without mask passes.
- Logic speed-ups must keep game behaviour bit-exact (AI uses the RNG and
  sqrt): check `dbench.sh` state hashes against the previous build on
  several seeds (`SEED2.TST CYB2.TST`, `SEED3.TST CYB2.TST`).
- A tried-and-reverted lesson: replacing WrapStarBlock's y-sorted ring by a
  per-star wrap loop was *slower*; the win was not moving stars at all
  (per-layer offsets, `star_project2`).
- Hatari screenshots include borders (832x552); line 0 is at y=58.
- **Test in real play too, not only the seeded benchmark.** Stage 3c had a
  crash that the benchmark never hit (pt_mktab clobbered registers, but
  only when the very first star plot came from the new routine; in BENCH
  an earlier path had built the table). `tools/rtshot.sh` after any
  drawing change; three bombs in the arena = address error.
- **The battle display list runs from star 179 down to 0** (InitGalaxy puts
  each new star at the head: small, medium, big stars), then the elements.
  Of the ~180 star primitives only ~30 are on screen at the 1x zoom of the
  benchmark; walking them all cost ~75k cycles a frame.
- UQM's Smooth pacing waits a frame period *from the end of the last wait*;
  with the 200 Hz clock (ONE_SECOND = 840, 4.2 per tick) every wait
  overshoots by 2.5 ms on average: 22 fps at best. Now a schedule.
- **Video base writes:** `hw_flip` writes the base at once when the video
  counter is inside displayed lines 0-235 (the next latch is far away),
  else the VBL writes it; the VBL confirms a flip only when the latched
  counter points into the new buffer. Flips now complete in <= 1 VBL;
  the arena never waits for one at 27 fps (BENCH logs "flips N, waited W,
  bad B"; bad = the new back buffer was on display, must stay 0).
- **Timer B slack:** BENCH logs the smallest distance (bytes, 2 cycles
  each) between Timer B's entry and its sync point. With TOS's Timer C it
  went down to 52 bytes (near a miss); with the lean Timer C it stays at
  ~440. One unexplained miss was seen in ~25 runs while hw_flip still
  masked to IPL 7 (now IPL 5); a miss logs counter/target/armed/VBL.

- **Sound levels are part of the mixer** (asnd.s): music |m| <= 58, an
  effect stored as s + 34 with |s| <= 34 (tools/sndconv.py). The long adds
  rely on these bounds: a pack built with other levels gives garbage, not
  just clipping. UQM's NORMAL_VOLUME (160) at the option's 100 % is full
  level: anything lower goes through a volume table (30 cycles a byte -
  that was 5 % of the CPU when 160 was read as "63 %").
- C called from the VBL (asnd_vbl) is fine: the handler saves
  d0-d7/a0-a1, gcc keeps the rest. Shared state is one writer each side
  (ring read index: VBL; write index: main; a voice's length is written
  last by main, counted down by the VBL). No GEMDOS in the VBL.
- **Captain names in frozen frames differ from run to run** in some
  scenarios (seen on HEAVY3 and SEED2 at frame 500/650, two runs of one
  PRG): compare the arena, and the panel by eye.
- Hatari's text base can change with the Hatari version: `tools/textbase.sh`
  measures it (UQM.LOG has "ref atari_startup = ...").
- A profile run needs `wait 140` in tools/profile/bench2.txt on a slow
  host (was 60: the breakpoints were never reached).
- **UQM.CFG lines have no `config.` prefix** (LoadResourceIndex adds it):
  a test folder's UQM.CFG is e.g. `positionalsfx = BOOLEAN:true`,
  `3domusic = BOOLEAN:true`, `musicvol = INT32:50`.
- **Battle start does not call atari_pump for ~0.65 s** (after the battle
  tune has started; "longest poll gap" in the SNDCAP log line): the music
  ring must hold more than that - it is filled whole at a tune's start.
- **Raster bands (stage 12):** Timer B fires at the end of line L-2, the
  handler loads the 16 colours, polls the video counter until it stands
  at the end of line L-1 (it does not move in the blank) and writes them
  (72 cycles of the 192-cycle blank). Interrupt latency must stay under
  ~250 cycles: the **BLiTTER in shared mode is too slow** (64 bus
  accesses at a time) - it is off while bands show; ACIA and TOS's Timer
  C run at IPL 5 (Iron Seed's wrappers). Hatari screenshots apply palette
  changes per line, so they cannot show a split that is late within a
  line: `CBLOG.TST` logs splits / late ones (and per position).
- **No split on lines 196-202** (the bottom border's Timer B). A chain
  entry before it with `next` bit 15 counts to the border instead; the
  border handler then arms the next split (hw.s `cb_tob`).
- (**Stage 24: no longer so** - 704 KB free at the intro, see "Stage 24".
  The rule about BSS still saves heap.) **The heap at the intro is ~64 KB
  from failing**: each slide's 320x200
  index array is one 64000-byte block. 12 KB more BSS made New Game crash
  (memcpy to NULL in atari_canvas_from_aimg). Allocate new state while it
  is used, not in BSS.
- `atari_flag_present` is a GEMDOS call: never in a per-frame path (read
  test flags once at start-up: agfx.c TFB_InitGraphics).
- Stereo DMA: a frame is L then R at an even address; the ring, every
  fill and every pack point (loop, total, once) are multiples of 4 bytes,
  else L and R swap (sndcheck says "STEREO PHASE WRONG").

### Stage 62's facts (own disk reads, real drivers)
- Hatari's ACSI (hdc.c) is instant: the data and the INT come the moment
  the last command byte is written. Any time an own read "takes" there is
  our code and the interrupts; SLOWACSI.TST models a real drive.
- ICD's PRO driver runs in Hatari (floppy AUTO folder; tools/icdrun.sh)
  and fills PUN_INFO; its own reads cost ~2.5 x HWCHECK's STE even on
  Hatari's instant HDC (the driver's work); it does not hold the
  interrupt mask there (0 late band splits through it).
- TOS 1.62: a program Pexec'd from the AUTO folder gets A: from Dgetdrv
  even after Dsetdrv (2), while its relative Fopens land on C:.
- libcmini's stdio is unbuffered: fprintf = one Fwrite a byte (8954 for
  rt_commend's DUMPS.TXT). Free on Hatari's GEMDOS drive, seconds through
  a real driver. autoplay.c buffers its own; anything else written often
  should too.
- (62b) Never ask the BIOS about a drive while the game holds the screen
  and keyboard without replacing etv_critic ($404): TOS's own disk code
  fails an unknown drive through it, and under the desktop that is a GEM
  alert nobody can see or click (Steem: a hang at the sigil).
- atari_test_flag (amain.c) answers 1 once per name; a second asker of
  the same hook must use atari_flag_present.
- The DMA chip may be driven by one party at a time: while an own read
  runs, flock is set (TOS's floppy VBL keeps off) and the trap guards make
  any GEMDOS / BIOS / XBIOS call wait - the drivers never meet it.

### Stage 84's facts (timer_b_border has no spare cycles)
- With bands below the border, the time from the switch's return write to
  the end of line 200's display must hold the arm of the next split, and
  the handler must be gone soon after: ~100 cycles added anywhere in
  timer_b_border's normal path make a split below late in Steem (Hatari
  still shows 0). Count things in the VBL instead.
- A flag that says "Timer B is armed" must be cleared by whoever stops it.
- "NOT opened 0" in a log says nothing about frames whose handler never
  ran: look at "frames without the border's interrupt" and compare
  "border: N frames" with the VBLs.
- Steem SSE 4.2.1 here runs David's TOS 1.62 image now (TOS=...); a player
  without UQM.CFG on a 60 Hz desktop gets 60 Hz, 224 lines.

## Reading a real machine's video lines (stage 57)
UQM.LOG's "video" lines (adiag.c). At start: the desktop's rate and sync,
TOS and PAL / NTSC, what the game shows. "video at <screen>": what changed
since the last line (written only when something went wrong, or a minute
passed). "video: MARK n": the player pressed Alt+Help. "video total": the
whole run. Their figures:
- **border opened / NOT / odd / unchecked**: NOT = the switch was made but
  no display lines came below line 199 (the border did not open: the
  bottom 40 lines black for that frame - a flickering bottom edge); odd =
  lines of another length than 160 bytes (plane-shifted bottom); unchecked
  = bands below the border (the intro, pictures). "with the check's
  interrupt 2+ lines late" is a held interrupt mask, not a fault.
- **border Timer B ... 2+ lines to spare / 1-2 / under 1 / too late (in a
  disk read / not)**: how much slack the border's interrupt had; too late
  = no switch that frame (the same black bottom); "in a disk read" = the
  hard disk driver held the mask - expected now and then, a lot means
  reads to move (asnd_dma.c rd_safe).
- **frame lengths ... short / long, the last ones**: Timer A ticks between
  VBLs (246 at 50 Hz, 205 at 60 Hz). Others mean the machine itself made a
  frame of another length - a roll or a scaler's black seconds - or a VBL
  held off (then a long one is followed by a short one: "VBLs 8+ lines
  late" says so). A rate change from Setup makes one such frame.
- **registers changed**: something else wrote the resolution, the rate,
  the line offset or the fine scroll (put back at once).
- **band splits ... late (in a disk read), latest N bytes**: a band's
  palette written after its line had begun (a streak across that line
  from the point it landed); N / 160 = lines late.
- **the switch a-b bytes past its sync point**: 50-50 in Hatari; another
  value means the counter and the CPU's cycles relate differently on that
  machine (then `atari_border_shift` may be needed). 0-0 at 200 lines.
- (Stage 58) **disk: late band splits during UQM.PAK reads N (KB, reads
  over 16 KB), during stream reads N (KB)**: which reads the late splits
  came with (a few per read is the floor on a slow disk; many per stream
  read: see the next line); **"... made smaller to fit the bands' gap, N
  fit nowhere"**: stream reads cut to 1-2 KB, and polls where even 1 KB
  could not fit at the measured disk speed (then 4 KB at the gap's start).
- (Stage 58) **video total: late band splits by splits left in the
  frame**: where in the frame (1 = the last split): late splits spread
  evenly over many frames' worth = long holds (loads); bunched at the top
  of the frame (high numbers) = stream reads running past the gap.
What it suggests: STAGE-57 "Next".

## Known issues / next steps
0f. (Stage 59) Positional effects on a stereo pack silent on David's
   Steem SSE 4.2.1, though mixed in (UQM.LOG) and heard in Hatari and in
   Steem here; now off on stereo packs (POSITNL.TST). Setup ->
   Positional Sound Effects off did not save for him (he edited
   UQM.CFG); not reproduced yet.
0. Speed, what is left and what it should give (cycles a frame of ~205k):
   stars - the C set-up and the big-star stamp loop in atari_stars_draw
   (~12k, no hotspot), the astars_layer listing path (~4k);
   status panel - done in part (stage 6 atari_rect_fast); left: the
   closing captain's window as one routine, mark + async_rows (~20k in
   the heavy seconds);
   collisions - cache each element's swept box per frame (~8k heavy);
   CalculateGravity 4.7k and __mulsi3 4k (18 calls a frame: find them);
   Timer B could fire one line later in lean mode (~1.6k).
   Menus: a glyph still costs ~4-5k cycles (atext ~2000, C around it);
   page draws are half c2p of the 320x240 background (0.5 s). (Stage 9:
   the PC-only setup options are hidden.)
0b. (**Resolved in stage 19**: hw_flip's base write split by the frame's
   end.) One bottom-border miss in a NOBLIT benchmark run in stage 4 ("last
   miss: counter 285f92 target 27dace"): the counter was in another
   buffer than the target's. ~1 in 25 runs then, none seen in stage 5's
   ~50 runs; not understood: flip/target race in hw.s. Stage 8 saw it
   once more (SEED2, "border misses 1" with "flips ... bad 1" in the same
   run; three reruns clean): the miss comes with a bad flip.
   **Stage 17:** probably the border race (hw_set_screen moved the
   target before the screen changed); now guarded and counted
   (`hw_tb_wrong`, exit log). Watch the "border:" line.
0c. (Stage 37) One late bottom-border switch (166 bytes past the sync
   point, the usual 50) in s12_victory's credits on the stage 36 PRG;
   0 on stage 37's. See "Stage 37". Real hardware: watch the credits.
   (Stage 43: seen again once, the same 166 bytes in the credits, on an
   intermediate build with the fast bins on - it moves with the heap's
   layout; see STAGE-43 "Checks" for the final PRG's run.)
0e. (Stage 58) Under SLOWHD.TST at 60Hz 224 one band split comes ~185
   lines late (29696 bytes, "latest" in the video total) while the title
   loads - in stage 57 too, once a run. Not looked into. 60Hz 224 also
   loses a few more borders than stage 57 in that model (52 v 42 in
   rt_menu), where 50 Hz loses fewer (45 v 105).
0d. (**Stage 58: a late split now takes off all of its lateness** - the
   rest is history.) (Stage 38) **The band chain under heavy lateness**: hw.s cb_split
   corrects at most one line of its own lateness when it arms the next
   split, so a split held off q lines delays the next q - 1 lines (2-3 %
   of splits are up to 2 lines late on a real STE: harmless; a 5-line
   hold during a disk read: a few bands). Under SLOWHD.TST without the
   read gate, Timer B for the border sometimes also fired ~65 lines early
   (13 frames in t_comm) - most likely a Timer B request left pending
   while the interrupt was held; stage 38's border handler counts again
   to line 196 then (13 -> 0). A chain that subtracts every late line made
   the early ones more frequent and was reverted. See STAGE-38.
1. (Stage 38: disk reads v the raster timing - done in software: reads
   timed and, on a slow drive, placed between the border and the bands;
   SLOWHD.TST shows the effect in Hatari. Left: see it on a real disk.)
   Sound, what is left: (speech: done in stage 16 - left: the
   oscilloscope, hearing it on hardware); positional stereo
   effects cost ~2.5 fps in explosions (an effects-only smixz path and a
   cheaper third voice would help); asnd_vbl's C (~2000 cycles a VBL)
   could go to assembler. On real
   hardware: check that disk reads (4 KB every ~0.16 s in stereo 12517)
   do not disturb the bottom border, and the LMC1992 volume.
2. Palette: comm screens, title, main menu, intro slides are banded
   (stage 12). Next with the same machinery: the orbit view (the planet
   sphere's rows: a runtime fit per latitude band at orbit entry, per-band
   shade tables in aplan.s), the shipyard/outfit screens, the ending/victory
   slides (animations: one fit per .ani), credits background; a melee
   fitted palette (tools/meleepal.py; needs every battle sprite
   reconverted). Comm fits could improve with dithering for busy
   textures (VUX's window, the Mycon) and more free pens: the subtitle
   pens are reserved on every band even where no text goes.
2b. Loading (stage 8 figures, Hatari): melee menu 33 s after launch; ship
   load before a battle ~2 s a ship (sprite files ~1 s, conversion ~1.3 s,
   pre-shifted copies). On a real disk add the seeks (fewer since the read
   window). Battle start: the ships' warp-in draws through
   TFB_Prim_StampFill -> draw commands -> C blit (~20% of the first 2 s:
   an astamp fill path would fix it); one ~0.55 s frame at the very start.
3. Memory (stage 16: malloc is two-ended best fit now - an adventure
   session that died of fragmentation runs with 200+ KB to spare; the
   figures below are from before). (stage 15, s03: the Ilwrath battle at the starbase started with
   **140 KB free**, largest block 59 KB - it ran; free heap at orbit start
   494 KB (Luna) -> 484 (Io) -> 454 (Luna again): partly a conversation
   leak (fixed: ~10 KB a conversation), the rest image caches. Stage 13: an adventure battle in a solar system started with
   169 KB free, largest block 59 KB - it ran; when malloc fails now the
   kept lander surface and then the pre-shifted sprites are dropped
   first (`__malloc_squeeze`). Stage 12: the intro was ~64 KB from failing - a slide's index
   array is one 64000-byte block; spal pictures could drop their index
   arrays once the planar version is made). BSS ~300 KB (stage 11: -180 KB of PC sphere tables), minus
   the 120 KB planet pool; 650-880 KB of heap free in melee, ~560 KB at
   an adventure battle's start. Colormaps
   (136 KB) and the indexed copies of pre-converted battle sprites
   (410 KB) are what could still go. Running out of heap for pre-shifted
   sprites is handled (they are skipped); other failures still log and
   limp ("out of memory: planar").
4. Battle start: the first 5 s of a fight log ~20 fps (one 0.6 s frame at
   the ship load, a few slow ones after it); 24.0 from then on.
5. (Stage 9: fixed - credits text, see above. Stage 24: the outtakes
   after the final victory run - s12_victory - and the credits copy
   around their window is drawn at its place.)
6. (Stage 40: a 60 Hz option - 224 of the 240 lines, by screen; the GLUE
   cannot show more at 60 Hz - stage 41: nor with the top border, which
   a 60 Hz frame does not have. Unseen on a real 60 Hz-only display.)
6b. (**Closed in stage 55**: every "starved fill" was a VBL during a
   tune's first reads - st_on was set before the ring was filled, so the
   opening silence was counted; never a dropout. Soak 21 -> 0.)
   (Stage 10) Soak: one "starved fill" (music ring empty for a VBL) in
   23000 unattended frames, after two ship loads; stage 9's 400 s soak
   had none. Not found yet (longest poll gap: SNDCAP's log line).
7. Real STE: check the bottom border constants and the BLiTTER self-test
   result in UQM.LOG ("blitter: on (self-test 0 bad)"), and the heap lines.
8. (**Closed in stage 43**: the halo is drawn after the sphere again, as
   on the PC; with the BLiTTER forced on the screen on display
   (VISBLT.TST) the picture equals the CPU's - see "Hard-won facts".)
   (Stage 11) **BLiTTER masked blit bug, not understood**: the 89x89
   shield halo (planar, mask with a 75-pixel transparent hole, planes 0
   there) blitted over the planet sphere changed the sphere's pixels
   under the hole (colours of some planes cleared: green/grey/black
   bands); with NOBLIT.TST (CPU) it is right, and SELFTEST.TST (the full
   blitter self-test) passes. Worked around by drawing the halo first
   (pl_stuff.c). A case for blt_selftest: a wide source (6 groups, last
   partial) with a large interior hole, at the halo's shift. Battle
   sprites are smaller; the arena is pixel-equal to stage 10.
8b. (Stage 11) A one-frame flash at the lander's dispatch and take-off:
   the bottom 40 lines show the screen with its colours rotated - the
   bottom-border switch landed late (a line fetched 2 bytes more, so the
   lines below are off by one plane word) while files load. Same family
   as 0b / "File writes during battle" in "Hard-won facts". Watch for it
   on real hardware. **Stage 17:** the same picture as the Sol view's
   flashing bottom (fixed: hw_set_screen); the dispatch / take-off
   switch screens through it, so this is very likely gone - check in
   Steem.
8c. (Stage 21) s08: after the autopilot's last battle, back in a solar
   system, `base/ui/segue-000.png` (243x227, one 55 KB block) cannot be
   allocated ("out of memory: image 243x227", "_GetCelData: Unable to
   load image!") - the same in stage 20 (stage 21's heap at that point is
   better: 435 KB free / 97 KB largest v 444 / 81). The frame is skipped;
   s08 still matches the oracle. A big image needs one block: the
   fragmented adventure heap (known issue 3).
9. (Stage 13) Orbit and lander times on 8 MHz (Luna): orbit 15.6 s from
   arrival to the rotating planet (stage 11: ~25 s; then the fly-in
   ~3.2 s), landing ~10.5 s of surface work, less the time spent in the
   site picker; a second landing in the same orbit is instant. Left: the
   light map's block columns (3.4 s), the fault rows (~2.2 s), sphere
   set-up (2.4 s), dither/map/shade ~2 s. Not tried: approximations of
   the light map (it is exact now).
