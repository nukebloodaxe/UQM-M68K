# Stage 95

## Status entry

- **Stage 95 (30 Dec 2026): DharkStar's stage 94b reports.** 50Hz 200 is "really
  quite good"; left: flicker "mostly at the title, menus and intro", two bombs
  at the desktop after Quit, sound that "often crackles quite badly through the
  speaker". (His logs: LOGS-94b.md.) **UQM.PRG**, and SNDTEST.PRG for him.

  1. **The two bombs: fixed.** Every Quit since stage 91 ended in a bus error:
     the log's exit handler writes the held lines after atari_shutdown has gone
     back to user mode, then read the 200 Hz counter ($4BA, supervisor only).
     No harm done (TOS closes the files), but Pterm (-1). atari_shutdown calls
     log_burst_end first now (uqmlog.c). No session could see it: they stop at
     "== quit". **tools/autoplay/quitchk.sh PRG** quits by the menu and wants
     Pterm (0).
  2. **The menus' flicker: Setup.** His 1100-1200 late colours a run were ~370
     at each first Setup (on the model: 767-798 in st_dhark2, his menus) - it
     read all four pages' backgrounds, 500 KB, over the main menu's bands. Now
     each is read when its page is opened (ste_setup_bg; gfxload.c
     atari_cel_only), and the menu goes to black before the first
     (SetupMenu_ready). **767-798 -> 5-10 late colours, 65 -> 2-4 late
     splits; Setup opens ~2 s sooner.** Pacing the reads instead was tried: 9 s
     to open, 446 late.
     His "out of memory: planar 320x240" was the same 500 KB at a run's second
     Setup (the line comes just before Setup's own).
  3. **The intro's flicker (200 lines).** Stage 91's fix for a chain that keeps
     itself going (a gap over 8 lines ends it, the next arm is a line late,
     "slowed CPU", chained again) was made in cb_split only; the 200-line modes
     have cb_split2. One slide's band a line late for ~12 s after a disk read:
     621-694 late splits -> 5-6 on the model.
  4. **The crackle: not found for certain.** What was looked at: the recorded
     DMA sound (Hatari, the model too) has no gaps, no stale sound, no clipping
     but for a sample or two; his logs 0 resyncs. Found: speech and music at
     6258 Hz were each sample twice, which mirrors the voice as a fizz at 4.5 -
     6 kHz, 17 dB under it - in every talk with his 6258 Hz speech. Now the
     first of the two bytes is the middle to the sample before (asnd.s
     asnd_spk_dbl, asnd_smooth): **8-9 dB less**. 1.6 % of the CPU for speech,
     3 % for 6 kHz music. NOSMOOTH.TST: as before. The YM2149 is silenced at
     the start too (hw_init).
     **SNDTEST.PRG** (tools/sndtest) asks his machine: silence, tones, speech
     old and new, from RAM by the DMA chip alone, with disk reads and with the
     volume 12 dB down.

## Checks
- quitchk.sh: 94b fails, 95 passes.
- t_setup: every Setup page and the menu after, the same pictures as 94b at
  240 and 200 lines.
- 24 sessions at 240 and 200 lines: dumps the same as 94b's, 0 late splits
  (t_l200melee has no 94b dump: 240 against 200 the same).
- Steem SSE, 50Hz 200, the intro: 1 late in 232,934 (94b: 1 in 232,794).
- tunes.sh: 29 tunes to their end in Pack, Modules and 6 kHz; rt_battle ends with
  both; the melee benchmark as 94b's.
- Not run: all of fullsuite.sh / l200.sh; a real STE.

## Test hooks
NOSMOOTH.TST; BWALL.TST (every load paced); LOADLOG.TST (the loads over bands,
each with its late colours, in UQM.LOG at the end).

## Mistakes to keep in mind
- **A fix made in one of two copies of a handler.** cb_split and cb_split2:
  look at the other whenever one changes.
- **24 cycles more in cb_split2's usual path**: 0 -> 19 late in Hatari, 1 -> 73
  in Steem. The first version of 3. did that. Anything new goes where only the
  unusual case passes (.nch, not .nc0).
- **The model played his talks, not his menus**: ~80 % of what he saw was in a
  part no script visited. st_dhark2 does now.
- A program's end is part of the program: nothing had looked past "== quit".

## Next
- DharkStar: SNDTEST's answers; the menus and the whole intro watched.
- If 4 (old speech) crackles and 5 does not: settled. If 3 (loud tone) does or
  V helps: the level into his monitor. If D brings it: the disk's traffic (its
  DMA or its noise on the supply), not the mixer. If none does: the game's
  mixing, ask where and which music setting.
- tools/hatari-slow/build.sh works again from scratch (acsi-model-6.patch's
  hunks already in).
