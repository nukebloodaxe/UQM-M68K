# Stage 7

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 7 (11 Nov 2026): sound packs, 3DO music, volumes, speed.**
  1. **Four sound-pack variants** (`tools/mkmusic.py`, env RATE=12517|6258,
     CH=1|2): the kernel plays whatever MUSIC.PAK is there. Stereo: music
     interleaved L R; effects stored L = R (mono cost), or - with UQM's
     **Positional Sound Effects** option on - placed left/right through
     pan tables (dearer).
     Effects now live in the sound pack at its rate (UQM.PAK's 12517 Hz
     mono ones are only the fallback without a pack).
  2. **3DO music**: `MUSIC3DO.PAK` (the 13 .ogg tracks rendered the same
     way) + the addon's index in UQM.PAK; Setup's 3DO music option works
     (at the next start, as on the PC).
  3. **Volume options work**: LMC1992 master volume = the louder of music
     and effects; the quieter one in software (music: volume table;
     effects: scaled at load, re-read when the option changes).
  4. Music read-ahead: the ring is filled at a tune's start and polled in
     pack reads and sprite conversion (battle start does not poll for
     ~0.65 s: stereo 12517 starved there).
  5. **Speed:** seeded base **37.5 fps with sound** (stage 6: 36.1; = stage
     5 without sound), and **every explosion second now >= 24 fps** on
     12517 mono (SEED2 24.4, SEED3 24.0; were 23.6 / 23.4). Star points
     through a lean asm loop (astars_fplot), TFB_Random without 32-bit
     divides, SINE/COSINE/PlotIntercept with muls.w, ARCTAN with divu.w -
     all bit-exact (state hashes identical, arena frames pixel-equal).
  Variants, seeded base / slowest explosion second: 12517 mono 37.5 /
  24.0; 12517 stereo 36.9 / 23.6; 12517 stereo + Positional SFX 35.9 /
  21.3 (pan tables); 6258: cheaper than 12517 (stage-7a figures: mono
  +0.3 fps, stereo -0.2 against 12517 mono). Every variant's capture is
  byte-exact against its pack (NOSFX). Details in "Stage 7".

## Details: Stage 7 (sound packs, 3DO music, volumes)
- **Pack format** (mkmusic.py docstring): "UQMS", rate, count, channels
  (0/1 mono, 2 stereo); entries {hash, off, total, loop, once} in bytes;
  an effect entry has loop = 0xffffffff (mono s + 34 at the pack's rate,
  whatever the channels). The kernel opens MUSIC.PAK and MUSIC3DO.PAK; a
  pack whose rate/channels differ from the first one is ignored. Tune
  handle = pack << 16 | index + 1. Effects come from the first pack that
  has the path (`asnd_fx_load_raw`), else UQM.PAK; they reset the music
  stream's file position (shared handle).
- **Stereo effects, two formats** (`asnd_fx_mode`, from UQM's Positional
  Sound Effects option; changing it re-reads the loaded effects):
  * not positional (default): each effect byte stored twice (L = R) at
    load, and the *mono* mixers do it: same cost a byte as mono, twice the
    bytes and twice the effect memory (~140 KB more in a battle; heap
    500-710 KB free in a stereo soak);
  * positional: an effect byte is pre-doubled at load (2 * (s + 34) = an
    even table offset); its pan table (5 positions, gains 256/166/77 a
    side; centre = the mono level) gives the (L, R) word, two of them a
    long, then the same long adds (asnd_smix1/2, asnd_saddsat). Bounds
    unchanged (|s'| <= 34 a byte). Cost a byte: + one effect 26, + two 40,
    third saturating 49 (mono 15.5 / 19 / 34): explosions lose ~2.5 fps.
    Self-test covers these loops (60 cases).
  Was the table path always at first: one effect cost 27k cycles a frame
  in SEED2's explosion second (21 fps); stored L = R it is the mono cost.
- **Positional effects** (UQM option): PlayChannel/UpdateSoundPosition give
  x in pixels from the battle screen's middle -> pan (|x| <= 24 centre,
  <= 80 half, else side). Mono packs ignore it.
- **Rendering** (sndconv.py): MODs in stereo with libopenmpt's stereo
  separation SEP % (80; 100 = hard Amiga panning); the loop search runs on
  a mono render (same timing). 3DO .ogg: soundfile decode, Kaiser
  resample, soft_norm, dither; loop = whole track.
- **Addons** (aoptions.inc `loadAddon`): the addon's .rmp from UQM.PAK
  `addons/<name>/` (mkpack mounts an addon zip there) - only when its
  sound pack is open (`asnd_addon_ok`): 3domusic -> MUSIC3DO.PAK. 3dovoice
  says no (no speech player yet), so `usingSpeech` stays off.
- **Volumes** (asound.c `levels`, called by SetMusicVolume and effect
  loads): master = max(music, effects) option in 2 dB steps (at or above
  it), software gains for the rest (>= 250/256 counts as full). Effects
  registry: each loaded effect keeps its path, pack/UQM.PAK origin and the
  gain applied; on a change they are read again and scaled
  (`VOLCHK.TST`: 50 % and back gives every effect back byte for byte).
  LMC1992 written through the Microwire ($ffff8922/4, waits for the
  previous word); set back to 0 dB at exit. Not heard yet: Hatari's
  LMC1992 emulation vs a real STE.
- Test flags: `VOLCHK.TST`, `NOFPLOT.TST` (stars through astars_layer
  only). GAME= for the tools (above; prof.sh too).
- **Stars** (frame.c star_fast, ablit.s `astars_fplot`): for a plotted
  layer whose visible rows are one interval (yinv = 0), r <= 6, and an
  erase list with room for the whole layer: screen x = (u + kx) >> r,
  y = (d + cy) >> r with offx, the run's wrap (-W), dx and the origin
  folded into kx and vylo, dy and the origin into cy (16 bits suffice:
  only visible stars are computed); x -> (group offset << 16 | bit) and
  y -> row address tables (one per display buffer, 4 cached); one loop
  per pen (16, macro). ~250 instead of ~450 cycles a plotted star:
  astars 20.6k -> 13.8k cycles a frame. frzcmp with REFFLAGS=NOFPLOT.TST:
  arena identical at 250/450/650 and on SEED2/SEED3/HEAVY2/HEAVY3.
- **libgcc calls in game logic** (Hatari `profile callers`, see
  /tmp/poff2.ini in prof.sh with CALLERS=1): TFB_Random was ~1500
  cycles (Schrage's method through __umodsi3/__udivsi3/__mulsi3), 4-9
  calls a frame in explosions; now q = seed / 127773 estimated from the
  high word (mulu.w, at most one correction), every product mulu.w -
  checked equal to the original for all 2^32 seeds on the host
  (/tmp/rng/t.c style). SINE/COSINE (SIZE x COUNT) and PlotIntercept's
  velocity x turns: `atari_sinmul` (units.h) = muls.w + a correction when
  m >= 32768 - in inline asm, because gcc folds the C form back into
  __mulsi3. ARCTAN: the quotient is <= 32, so divu.w. Left: ~2 __mulsi3
  and ~5 __udivsi3 a frame (NativeGetTimeCounter t * 21 / 5, blit, the
  benchmark's own bframe % 24).
- Pack sizes, all tunes + effects: 12517 m 60 MB / s 120 MB, 6258 m 30 /
  s 60 MB; MUSIC3DO 17 / 34 / 9 / 17 MB. The 3DO speech would be 514 MB
  at 12517 (11.4 h at 11025 Hz source; 257 MB at 6258): one pack per race
  when it comes (partition size limits).
