# Stage 6

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 6 (done, 11 Nov 2026): sound.** Super Melee has its battle
  music, victory ditties and effects, at 12517 Hz, for **~3% of the CPU**:
  1. **Music is not mixed on the STE** (the Iron Seed lesson): every MOD is
     rendered on the host (libopenmpt, low-passed, 8-bit mono) into
     `MUSIC.PAK` and streamed from disk by main code; the VBL copies it
     into a small DMA ring. A capture of what reaches the DMA is
     byte-identical with the pack (32 s, no gap).
  2. **Effects** are converted to the DMA rate in UQM.PAK; music + two
     effects are mixed four samples at a time with long adds that cannot
     carry between bytes, a third effect with saturation.
  3. A ditty now lasts as long as its tune (the 3 s stand-in is only used
     without MUSIC.PAK).
  4. **Speed:** the pixel collision test in assembler (HEAVY3's slowest
     second 22.6 -> 26.2 fps), filled rectangles past the draw-command
     layers. With sound on: seeded base 36.1 fps (37.5 with NOSOUND.TST =
     stage 5's figure), SEED2 37.9, SEED3 38.9, HEAVY2 37.6, HEAVY3 32.1;
     slowest seconds 29.8 / 23.6 / 23.4 / 35.0 / 26.2. Real-time Smooth:
     24.0 fps with sound. State hashes identical to stage 5, arena frames
     pixel-equal old path vs new. 34 000 unattended frames (CPU2): 44 min
     of audio, 0 resyncs, 0 starved fills, heap 580-820 KB free.
  Details in "Stage 6".

## Details: Stage 6 (sound; collisions, rectangles)
- **Why streamed:** a 4-channel MOD mixed on the 68000 costs ~21 % of the
  CPU at 6258 Hz and ~42 % at 12517 (Iron Seed's measurements); streaming
  pre-rendered PCM cost 3-4 % there and the game needs a hard disk anyway.
  Here: battle music + effects cost 3.2 % of the seeded benchmark (37.5 ->
  36.3 fps), per frame ~2800 cycles asnd_vbl (C, 1.3 calls) + ~2000 mixing.
- **MUSIC.PAK** (tools/mkmusic.py; big-endian): "UQMS", rate, count, 0;
  count x {FNV hash of the content path, offset, total, loop_start,
  once_end} sorted by hash; tunes at 512-byte offsets. A tune plays
  [0,total) and then [loop_start,total) for ever; played once it stops at
  once_end. The loop is found by rendering the MOD twice through: the
  second pass equals the first moved by (n1 - L) samples except while
  notes still ring over the wrap, so the file is the first pass plus that
  bit of the second (battle.mod: 107.8 s, loop from 0.31 s).
  Rendering: libopenmpt at 8x the rate, Kaiser FIR, decimate, soft limit,
  TPDF dither. `GetMusicFileData` (asound.c) only looks the path up; an
  .ogg of the 3DO packs is "not there" and stays silent (to do: render
  them into the pack the same way, and the speech).
- **Kernel** (asnd_dma.c): DMA mono, looping over a 2048-byte ring. Each
  VBL `asnd_vbl` reads the DMA frame counter and fills up to `lead` bytes
  (two VBLs: 512 at 12517 Hz) ahead of it - effects start within 20-40 ms.
  If the DMA got past the write position (a VBL more than 20 ms late) it
  starts again 16 bytes ahead ("resyncs" in the log). Music: a 32 KB
  read-ahead ring; `asnd_poll` (atari_pump: every sleep/wait of the game)
  reads one 4 KB chunk when there is room, through its own GEMDOS handle
  on MUSIC.PAK; the VBL mixes straight from that ring. If main code does
  not poll for 2.5 s the music pauses ("starved fills") and goes on.
  Effects: 5 voices (UQM's channels), at most 3 sounding - a 4th drops
  the oldest. `asnd_log` prints the counters every 1000 battle frames in
  CPU2 runs and at exit.
- **Mixing** (asnd.s): music alone = long copy (5 cycles a byte); + one
  effect 15.5, + two 19; the third effect 34 a byte (saturating). All
  counts are multiples of 4, effect lengths are padded with silence (34).
  Self-test of every loop against C at each start ("sound: mixer
  self-test 0 bad").
- **Tested:** `tools/sndcap.sh /tmp/c CYB2.TST NOSFX.TST` then
  `tools/sndcheck.py /tmp/c/SNDCAP.RAW game/MUSIC.PAK base/battle/battle.mod`
  -> "0 differ"; with effects 11 % of the bytes differ, residual peak 68
  (two effects), nothing at full scale. Listen: add an output name, e.g.
  `... battle.mod /tmp/cap.wav`. Not tested: RATE=6258 packs (the kernel
  takes the rate from MUSIC.PAK / the first effect), the volume options.
- **Pixel collisions** (alogic.s `aisect`, agfx.c
  TFB_DrawCanvas_Intersect): when the test rectangle lies inside both
  sprites (it is the overlap of their boxes) the masks are ANDed 16
  pixels a step in assembler, ~80 cycles a group; the C loop called
  mask16 twice a group at ~550 cycles each. Chenjesu v Mycon spent 75k
  cycles a frame there in its worst second. ISECTCHK: 0 bad of 286.
- **Rectangles** (agfx.c `atari_rect_fast`, from TFB_Prim_FillRect): a
  screen FillRect is clipped, marked and filled in one function instead
  of DrawScreen_Rect -> draw command -> DrawCanvas_Rect -> blit (~11k ->
  ~6k cycles a rectangle, five a frame while a captain's window closes).
  Still C: ~1500 cycles of its own + mark 1000 + afill 2700.

Profile now (seeded base with sound, ~206k cycles/frame): astamp_core
9.6%, astars_layer 8.5%, apost 6%, acoll_skip 5.2%, atari_stars_draw 5%,
tactical_intelligence 3.7%, apre1 3%, MoveGalaxy 2.7%, PlotIntercept 2.7%,
sound 3% (asnd_vbl 1.4, mixing 1.5). HEAVY3 over 200 frames (228k):
astars_layer 10.4% (7900 a call at that zoom), astamp_core 9.8%.
SEED2's explosion second (332k): apost 34k, astamp_core 31k, acoll_skip
26k, apre1 16k, afill 11k, async_rows 10k, abatch 10k, aerase_rects 9k.
