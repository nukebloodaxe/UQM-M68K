# Stage 20

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 20 (13 Nov 2026, night): David's Steem findings after stage 19.**
  1. **No music with a sound pack made by tools/mkmusic.py** (any pack
     built since stage 9): in stage 9 UQM.PAK's hash became djb2 in
     `mkpack.py` (its function kept the name `fnv`), and `mkmusic.py`
     imported that function - every tune and effect got a djb2 hash while
     the kernel looks up FNV-1a: no tune was found (effects fell back to
     UQM.PAK's, so the game was not silent). The tar's MUSIC.PAK was older
     and fine, which hid it. Fixed both ways: mkmusic.py has its own FNV-1a
     again, and the kernel (asnd_dma.c `pack_find`) also accepts the djb2
     hash, so **packs already built work as they are** (no rebuild).
     Also: the intro's and the endings' music never played (`LoadMusicFile`
     was a stub; the slideshows load their tunes by path) - done. Checked:
     the full pack (63 tunes, 102 effects), the intro's introx.mod and
     Sol's space.mod reach the DMA byte for byte (31.6 s captures).
  2. **The quit dialog vanished and answered "No"**: the Return that chose
     "Quit Game" was still down when the dialog opened; FlushInput reset
     the controls and the STE read the keyboard again: a fresh press of
     Select on "No". (The PC's controls are event driven: a held key stays
     up until its next key-down.) ainput.c: keys and stick bits held at a
     reset count as up until released (or pressed again). The same held
     Return also dropped stage 19 from the Game menu straight into Save
     Game. Checked in Hatari (hplay, real speed): the dialog stays up.
  3. **Orbit and scan: the planet flickered, the bottom of the screen
     flickered and was distorted.** Two causes:
     a. **The BLiTTER took the bus in the bottom-border handler.** In
        shared mode it keeps taking 64 bus accesses at a time while an
        interrupt runs (even at IPL 7): a burst between the sync on the
        video counter and the two SYNC writes made the switch late - no
        bottom border (black), or a late 50 Hz write (lines below shifted
        by a plane word: "distortion"). The old diagnostics only saw a
        missed sync point, never a late switch. Now the handler halts a
        running blit (clears BUSY, as Atari's BLiTTER manual allows an
        ISR) and restarts it after the switch; the switch's position is
        measured: "border: switch N-N bytes past the sync point, N late by
        24+ bytes; N with a blit halted around it" in UQM.LOG. s01 (Luna
        orbit, autoscan, lander) with stage 19's way: switches 50-166
        bytes past the sync point, **159 late**; now 50-50, 0 late (672
        blits halted). Battles were affected too, less (small blits).
     b. **BLiTTER blits onto the screen on display** show planes half
        written where the beam passes (a masked stamp is two passes a
        plane, a copy one plane after another, each over the whole
        rectangle): the sphere (stamped every rotation frame) and the scan
        map at the screen's bottom (the whole map and its tint redrawn at
        every scan step). Now blits onto the screen on display go through
        the CPU (each group's four planes written together) outside the
        arena; the arena (battle, lander, Sol, hyperspace) keeps the
        BLiTTER (melee unchanged, 36.3 fps). A scan step draws only its
        new tinted rows (pl_stuff.c; the PC redraws the whole map).
     Real-time Hatari bursts (tools/autoplay/rtburst.sh): stage 19's way
     shows a frame without the bottom border and the map flipping between
     tinted and untinted rows during the autoscan, and a dim, patchy
     sphere; stage 20 shows neither.
  4. **The Ur-Quan probe's subtitles: the eye animations ate the text.**
     Each animation step draws its frames onto the screen on display, then
     comm.c stamps the subtitle back over them; where the beam passed in
     between, the frame showed without its text - with the probe's six
     eyes at 40 frames a second that is a constant flashing over the
     subtitle (real-time Hatari shots: the eye over "space."). Now, while
     an animation step runs with a subtitle up, agfx.c composes any stamp
     that meets the subtitle's box in a scratch copy of its 16-pixel
     groups (screen, frame, text) and copies it back in one pass
     (`ovl_compose`; "comm: N stamps composed with the subtitle" at comm
     end). The t_comm session's 9 shots are pixel-identical to stage 19.
  **Checks**: **s01-s09 IDENTICAL on the STE and the oracle** (s07: the
  oracle's first run died in its known sound-loading race after a load -
  re-run, identical; s02 and s09 again on the final build); every run's
  border line "switch 50-50 bytes past the sync point, 0 late". The
  allcheck run before the last change saw one late switch in s09 (116
  bytes: a BLiTTER burst): the handler tested `atari_blitter`, which the
  raster bands clear, while astamp decides by its own `ast_blit_min` - it
  now halts whenever the chip is fitted (`hw_blt_hw`, from XBIOS
  Blitmode). dbench state hashes unchanged (14 e5a1c0da, 14 d3f27555,
  14 d56ac72e), 36.3 fps. Costs: orbit entry ~+1 s and Sol's
  view changes ~+1.6 s of machine time in s01 (big one-off draws now by
  the CPU); DoScan 8.5 -> 6.9 ms a frame (fewer rows drawn).

## Details: Stage 20 (Steem findings: music hash, held keys, border vs BLiTTER, on-display blits, subtitle overlay)
- **Sound pack hash** (asnd_dma.c `pack_find` / `pack_search`): FNV-1a of
  the lower-case path first, then djb2 (h * 33 ^ c from 5381) - the hash
  mkmusic.py wrote from stage 9 to 19. mkmusic.py has its own `fnv()`
  (FNV-1a, lower case); sndcheck.py accepts both. mkspeech.py always had
  its own FNV (speech was never affected). **Lesson: tools that share a
  helper by name must not import it from a file whose format changes** -
  mkpack's `fnv` is UQM.PAK's hash, nothing else.
- **LoadMusicFile** (asound.c): a tune handle by content path, as
  GetMusicFileData, without the autoplay hook (the PC's LoadMusicFile has
  none: sessions unchanged). "sound: no tune X in the sound pack" if absent.
- **Held keys after a reset** (ainput.c): TFB_ResetControls copies
  kbd_state into `kign[]` (and joy_state into `jign[]`), clears the
  latches; K() / JS() treat ignored bits as up; TFB_ProcessEvents frees a
  key when it is up or its latch shows a new make code. Autoplay drives
  the virtual controls directly: sessions unchanged.
- **Border vs BLiTTER** (hw.s timer_b_border): `bclr #7,$ff8a3c` at entry
  (only if `atari_blitter` and not `hw_bh_off`), `bset` before the rte if
  it was running. After the 50 Hz write the counter is read again:
  `hw_tb_pmin` / `hw_tb_pmax` (bytes past the sync point), `hw_tb_pslow`
  (24+ bytes later than the least), `hw_tb_bhalt`. The raster band splits
  (`cb_split`) do not halt it: the BLiTTER is off while bands show (stage
  12) - with the same halt the bands could keep it on (not tried). The
  halt is keyed to `hw_blt_hw` (the chip is fitted), not to
  `atari_blitter` (stage 20's first version: one late switch in s09).
  autoplay.c logs "border: switch late at frame N (DoX, VBL N ...)".
- **On-display blits** (agfx.c `ON_DISPLAY`): blit() and atari_stamp's
  BLiTTER cases (masked copy, StampFill) take the CPU when the
  destination lies in the shown buffer (`hw_shown`) and the arena is not
  running (`dbuf_on`). VISBLT.TST: stage 19's way.
- **Scan steps** (pl_stuff.c DrawPlanet): `ste_last_tint` = the tinted
  rows already on the screen; a call for the same tint and map with a
  higher tintY draws rows last+1..tintY of the tint frame only; anything
  else (a new tint, an aborted scan's jump, the plain map) the full way -
  the plain map now only below the tinted rows. NOSCANIN.TST: the whole
  map each step. PLANLOG.TST also logs "planet: scan map N ms for 200
  draws" and the sphere's.
- **Subtitle overlay** (agfx.c `ovl_compose`, comm.c): comm.c brackets
  its stamp of TextCacheFrame with `atari_overlay_capture (1/0)` - agfx
  records the image and its screen place; UpdateAnimations turns
  `atari_overlay_use` on around ProcessCommAnimations when a subtitle is
  up. A stamp onto the main screen that meets the cache's box: its
  groups copied into a 320 x 112 scratch (35 KB, made at first use if 96
  KB stay free, freed at comm end), the frame and the text blitted in,
  the groups copied back (two long moves a group), marked as blit() does.
  The text is put back over the frames' boxes afterwards as before (same
  pixels). NOSUBCMP.TST: off. Not covered: a full redraw of the alien
  without bands (colormap steps on a race without a fit) and a new page's
  erase-then-draw (one frame without text between pages, as the PC).
- **Real-time shots** (tools/autoplay/rtburst.sh, rt_probe.txt,
  rt_orbit.txt): an autoplay script without `vtime` (the game on the real
  clock), `dump KEY` marks where to look; the tool fast-forwards to it,
  then takes Hatari screenshots at real speed through the command fifo
  (whole frames with bands and the border, 832 x 552). Under `vtime`
  these effects do not show: the virtual clock moves only when the game
  sleeps, and autoplay's NAME.SHT shots are taken between frames.
- **Harness facts**: Hatari's `hatari-event keydown 1` is the key "1",
  not scancode 1 - hplay.sh now sends `01` (Esc reaches the game: the IP
  menu, cancel); key presses in fast-forward land unpredictably (use
  `ff off` before a menu sequence); Hatari resolves breakpoint symbols
  case-insensitively - `DoScan` hit libcmini's `doscan` (use the address:
  nm + text base); two breakpoints on one address only count one.
- Test hooks (stage 20): NOBHALT.TST, VISBLT.TST, NOSCANIN.TST,
  NOSUBCMP.TST.
