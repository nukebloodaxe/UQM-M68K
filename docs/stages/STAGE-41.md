# Stage 41

## Status entry

- **Stage 41 (1 Dec 2026): the intro's music, "Atari STE Options", the
  60 Hz top border.** David: the setup section "3DO/PC Options" should be
  "Atari STE Options"; the music cut out partway through the intro, on the
  slide about having parts for one ship (at 50 Hz too); could the top
  border be opened at 60 Hz as well, for the missing lines? (UQM.PRG only;
  UQM.PAK, MUSIC.PAK, SURF.PAK unchanged.)
  1. **The intro's music.** intro.c's MUSIC opcode plays its tune once
     (`PlayMusic (ref, FALSE, 1)`), and the STE stopped a tune played once
     at the pack's `once_end`: libopenmpt's first pass, 138.5 s for
     introx.mod, which lands on "We can finish only the skeleton of one
     starship". On the PC the tune never stops: UQM's MikMod decoder is
     opened with `loop = 1` (libs/sound/decoders/modaud.c), so a backward
     position jump (Bxx) is taken even when the tune is not "continuous" -
     and introx.mod's order list ends with a jump from order 15 back to 7.
     `tools/modflow.py` walks every MOD's order list as MikMod does: 12 of
     the 63 end with a jump back, and of the tunes the game plays once
     (the slideshows, the victory ditties, the red alert) only introx.mod
     and victoryf.mod (the ending, `final.txt`) do. asnd_dma.c's
     `self_loop[]` names those two; `asnd_tune_find` sets the handle bit
     `TUNE_SELFLOOP` (0x01000000; the pack number is now `(h >> 16) &
     0xff`) and `asnd_music_play` plays such a tune looped whatever the
     caller asked. The pack's loop point is already the jump's target
     (the second pass starts at order 7: 57.93 s), so no new MUSIC.PAK.
     Nothing waits on the intro's tune (intro.c only stops it), so game
     logic is untouched.
  2. **"Atari STE Options"**: the engine page's subtitle ("3do/PC
     Options") and its button on the main setup menu ("PC/3do
     Compatibility Options") are renamed in setupmenu.c after the strings
     are read (matched by text, `#ifdef __ATARI__`), with a description
     that names what is on it: Battle Speed, Lander Speed, Display and the
     PC/3DO choices. The strings live in UQM.PAK's setupmenu.txt; doing it
     in the program keeps UQM.PAK as it is.
  3. **The top border at 60 Hz: nothing to open.** The GLUE starts the
     display (vertical DE) at line 63 at 50 Hz and at line 34 at 60 Hz
     (and 71 Hz); Hatari 2.4.1 video.c `VDE_On_Line_50/_60/_Hi`, from
     measurements on real machines. Opening the top border is the 50 Hz
     trick of being at 60 Hz when the line-34 check comes: a 50 Hz
     display then starts at line 34, 29 lines early - exactly where a
     60 Hz display already starts. There is no earlier start at any rate,
     so a 60 Hz frame has no top border to remove (the quoted text says
     so itself: native 60 Hz "lacks the extra top border lines"). The
     limits stand as in stage 40: lines 34-257, 224 lines (226 with a
     second switch under the blank, not used).
  4. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 41).** David: copy UQM.PRG (only that). In Steem:
  New Game with the intro - the music should play to the end of the
  slideshow (from the "skeleton" slide on it repeats the tune's second
  half, as on the PC); Setup: "Atari STE Options" on the main setup menu
  and as the page's heading. Still open from stage 40: the 60 Hz picture
  (title, main menu, Hayes, the IP view with a menu open, an orbit, a
  melee) and a 60 Hz-only display. Real STE with a hard disk: UQM.LOG's
  "disk:", "border:", "bands:" lines. Then: hyperspace (~17 fps), the
  lander's frame, conversation starts, a ship's load, the last battle;
  known issue 0d.

## Details: Stage 41

- **Which MODs loop by themselves** (`python3 -I tools/modflow.py
  $(find content -name '*.mod')`, all 63 are "M.K."): ending with a jump
  back - introx (15 -> 7), victoryf (19 -> 9), orbit (12 -> 1) and the comm
  tunes of the Umgah, Slylandro, Shofixti, Melnorme, Pkunk, Supox, Syreen,
  Ur-Quan, Orz; every other MOD falls off its order list. The ones played
  looped anyway (orbit, the comm tunes) are unaffected. A tune that falls
  off the end and is played once (victory1/2.mod, the ditties, redalert)
  stops at `once_end` as before - the PC's MikMod (wrap = 0) ends it too,
  and the battle waits on the ditty's end (tactrans.c).
- **The 3DO soundtrack** (MUSIC3DO.PAK, .ogg): not affected; an .ogg played
  once stops at its end on the PC as on the STE.
- Test hooks (stage 41): CAPLATE.TST (with SNDCAP.TST: the capture starts
  125 s after the first tune, so its ~32 s at 12517 mono cover 125-157 s).
- Sessions: `rt_intro` (New Game, the whole intro on the real clock - for
  SNDCAP.TST CAPLATE.TST; MUSIC.PAK must hold introx.mod: `mkmusic.py
  --only base/cutscene/intro/`), `t_setup2` (the main setup menu and the
  STE page, shots setupmai / setup).
- **Checks** (UQM.PRG md5 5c14b99462444da815877730c9f1ac13):
  * rt_intro with SNDCAP.TST CAPLATE.TST: the capture (125.0-156.6 s of
    the tune) equals introx's pack data byte for byte, through the wrap
    at 138.53 s back to 57.93 s; RMS 11-18 every second (no silence).
    "0 resyncs, 0 starved fills". The intro reaches DoIpFlight at frame
    8301.
  * t_setup2: "ATARI STE OPTIONS" as the button, with the new
    description, and as the page's subtitle (Battle Speed, Lander Speed,
    Display on it as before).
  * prgcmp.sh (stage 40's PRG v this one) s01_luna, t_intro: dumps
    IDENTICAL at 50 Hz and at 60 Hz (60HZ.TST), shots 4 + 4 the same,
    border 50-50 bytes past the sync point, 0 late, oom 0. No other
    session or benchmark was run: no game logic, drawing or kernel change.
  * Hatari 2.4.1's video.c (apt-get source hatari): the top border's
    change is only possible while `HblCounterVideo < nStartHBL - 1` and
    moves the start to `VDE_On_Line_60` = 34 or `VDE_On_Line_50` = 63;
    `VIDEO_START_HBL_71HZ` is 34 too.
