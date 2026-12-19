# Stage 73

## Status entry

- **Stage 73 (20 Dec 2026): module playback - measured, and a setup
  choice.** David's question after DharkStar's report: why stream so much,
  and are the comm animations whole frames? They are not: UQM's comm
  screens are a background picture plus small cels pasted by an animation
  table (the Commander: 95 cels, together 0.57 of one picture; Ur-Quan 43,
  1.27), and the port reads each race's pre-converted cels once at the
  conversation's start (_cbpl: Commander 34 KB, Ur-Quan 56 KB). What
  streams in a conversation is the music (MUSIC.PAK, pre-rendered: the
  Commander's 67 KB module is 2.2 MB at 12517 Hz) and the speech. All 63
  tunes are 4-channel ProTracker modules, 2.5 MB together. David: try
  playing them on the STE (Iron Seed did), a setup choice, and measure.

  **The replay:** Iron Seed's kernel/mod.s (IronSeed-M68K) taken as it is
  (amod.s), with a new mono mixer: voice-major, 16.16 steps by add/addx,
  an unrolled Duff's device, first voice written, the rest added - into
  the port's music headroom (|m| <= 58 for the effects' long adds). Each
  song has its own gain (MODULES.PAK, tools/mkmods.py: its peak brought to
  54) - levels near MUSIC.PAK's (Commander rms 9.4 v 12.4, peaks inside).

  **Cost, the mixer alone** (tools/modtest: 30 s of each tune mixed flat
  out on an 8 MHz STE in Hatari, TOS's own 3.2 % taken off):
  - 12517 Hz: 12.1-32.0 % of the CPU, median 22.7 % (Syreen 12.1,
    Commander 20.2, Ur-Quan 32.0);
  - 6258 Hz written twice into the 12517 ring: 10.0-20.6 %, median 15.7 %.
  - Iron Seed's own kernel on the same tunes (6258 Hz stereo): 13.7-22.7 %.

  **Cost in the game** (st_cmd, Hatari, MODS.TST / MODS6.TST): 45 % (30 %
  at 6 kHz) of the time while a module plays, measured round the mixing:
  the conversation's interrupts (band splits ~25 %) slow it too. The
  conversations had only ~10 % to spare (profile with MUSIC.PAK: band
  splits 31 %, drawing 22 %, the frame-wait loop ~10 %), so their frame
  rate falls: the Ur-Quan's 2 450 frames became 346 (12517 Hz); DoTalkSegue
  42 ms -> 132 ms a frame (99 ms at 6 kHz). Interplanetary flight kept its
  33.4 ms. Bands: 0 late either way; sound: 3-5 starved fills.

  **So:** modules remove the music's disk reads entirely (DharkStar's
  flicker during reads), cost 10-32 % of the CPU, and in conversations
  that is more than they have - they slow down. A choice for the player;
  Pack stays the default.

### The setup choice
- Audio menu, **Music**: Pack (MUSIC.PAK streamed; default) / Modules
  (MODULES.PAK at the ring's rate) / Mod 6 kHz (6258 Hz, each sample
  twice). config.atari_musmode 0/1/2; from the next tune that loads (the
  tune handles are made at load). Tunes MODULES.PAK lacks (the 3DO
  addon's .ogg) still stream. MODULES.PAK alone (no MUSIC.PAK) works:
  the ring is made at 12517 Hz mono.

### How it works
- tools/mkmods.py CONTENT.zip -> MODULES.PAK ("UQMM", entries hash /
  offset / size / first pass in samples at 12517 Hz / gain 8.8; FNV-1a 32
  of the path, as MUSIC.PAK's). Uses tools/modref.py (Iron Seed's reference
  replay, copied) for the first pass (until a row comes again) and the
  peak mono sum of s * v.
- amod.s: amod_region, amod_init, amod_rate (12517/6258), amod_gain
  (volume table floor (s * v * 7 * g / 2^20), a running sum, ~60 ms),
  amod_mix, amod_mixh (half rate, each sample twice), amod_stop; tables
  amod_tab.i (tools/modtest/gen_amodtab.py). Chunks of 512 samples
  (MOD_PAD 2600 bytes a sample's padding).
- asnd_dma.c: MODULES.PAK opened after the packs (MUSIC.LOC's folder
  too); asnd_tune_find gives a TUNE_MOD handle when atari_musmode;
  asnd_music_play -> mod_start (the file read whole, a region for the
  padded samples, gain, rate, init, ~0.5 s primed); the poll calls st_mix
  (at least 1 KB a call, 4 KB when the ring is under half) in place of
  st_read_g; play-once tunes end after their first pass (st_end); mod_free
  on the next tune or a stop. UQM.LOG: "sound: modules played N ..., X s
  of sound mixed in T ms: P % of the CPU while one plays".
- Memory: the module + its padded samples (+ 31 x 2.6 KB), freed when the
  tune changes. Code +7 KB, tables +10 KB, the volume table 16.6 KB.

### Test hooks and tools
- MODS.TST / MODS6.TST: Music = Modules / Mod 6 kHz.
- tools/modtest/run.sh MOD RATE HALF [SECS] (GAIN=): the mixer's CPU in
  Hatari and /tmp/modtest/OUT.wav. eval/stage73_*.wav: 20 s of the
  Commander (modules 12517 Hz, 6 kHz; MUSIC.PAK's render) and the Ur-Quan.
- strun.sh links MODULES.PAK.

## Checks
- Pack (default), 8 MHz st_cmd: 232 488 splits, 0 late, margin 146,
  DoTalkSegue 42.6 ms a frame, 0 starved - as stage 72.
- s03_starbase: DUMPS and the 11 shots identical to stage 71's.
- MODS.TST st_cmd: 5 modules, 0 failed, 0 late; MODS6.TST the same.
- MODS.TST t_intro: the intro's two modules, the play-once tune ended,
  the script finished (frame 14 713); 0 late.
- The Commander's module (12517 Hz) against MUSIC.PAK's render: the
  loudness envelope correlates 0.999 (the waveforms differ: no
  interpolation here).

## Next
- David listens (eval/stage73_*.wav) and decides where modules are worth
  it. Ideas: modules outside conversations only; a lighter mixer
  (2 voices a pass; 6 kHz by default); fewer band splits' cycles in
  conversations (they take ~25-31 %).
- Speech clips read whole at their start, a tune held whole when it fits
  (stage 72's answer to DharkStar: not done yet).
- DharkStar's stage 72 results.
