# Stage 59 (14 Dec 2026): effects silent with the stereo sound packs

## David's report
With the 6258 Hz stereo packs (MUSIC.PAK, MUSIC3DO.PAK, MAINMENU.PAK) the
sound effects never played in Steem SSE 4.2.1. The music was fine. Putting
back the 12517 Hz mono MUSIC.PAK fixed it, because the mono pack makes the
DMA mono and the other packs are then ignored.

## What was checked
- **Steem SSE 4.2.1 here** (Linux build, STE, TOS 1.62, 4 MB, GEMDOS C:),
  a seeded melee. SNDCAP shows the kernel wrote the effects into the
  DMA ring: 9 bursts in 31.6 s, as in Hatari. With music volume 0 in
  UQM.CFG, Steem's own WAV recording had the same effect bursts and
  levels with the 6258 stereo set (L = R, and positional) as with
  12517 mono. No channel was inverted.
- **Hatari, the full game:** s03_starbase (Hayes, the moonbase, the
  Ilwrath battle) with speech. 106 effects started and 0 refused with
  either pack, with the same bytes mixed in.
- **David's logs** (counter build): 610 and 74 effects started, 0
  refused, all mixed in, in **positional** mode. Turning Positional
  Sound Effects off in Setup did not reach the game (the log still said
  positional). Editing UQM.CFG by hand to positionalsfx = false brought
  the effects back.

The silence is therefore the positional path on a stereo DMA: effect
bytes x 2 as offsets into the pan tables (asnd_smix1/2). It works in
Hatari and in Steem here, yet on David's Steem it is silent. Why is not
known yet.

## What changed
- **asnd_fx_mode:** on a stereo DMA the Positional Sound Effects option
  is ignored and effects are L = R, unless POSITNL.TST is present. UQM.LOG
  says so once. Mono packs are unaffected (they never panned).
- **UQM.LOG:**
  - "sound: effects at battle start: N started, N refused, N bytes with an
    effect mixed in, N cut (data freed); <mode> effects" at each battle
    start, the same line at exit, and in positional mode the bytes per
    pan position.
  - Warnings as they happen (first 20 of each): an effect refused (with the
    reason), an effect missing from the sound pack (read from UQM.PAK), an
    effect that could not be read again after a volume or mode change, an
    effect stopped because its data was freed while it played, and an
    effect whose data changed in memory since it was loaded (a sum taken
    at load and checked at each play: fx_sum).

## Checks
- Positional on with the 6258 stereo set and the 3DO battle tune
  (Hatari SNDCAP): the log line about positional being ignored, "stereo
  L = R effects", 9 effect bursts.
- s03_starbase with the 6258 stereo set and with 12517 mono: 106
  started, 0 refused, no warnings.
- dbench: 36.0 fps (stage 58: 36.1; the effect sum at each play), the
  hashes 14 e5a1c0da, 14 d3f27555, 14 d56ac72e as before.
- The full 73-session sweep was not rerun. Only the sound kernel's
  effect paths changed, and the sweeps play the 12517 mono default.

## Next
- Why positional effects are silent on David's Steem: his steem.ini
  (sound settings), and a capture there with POSITNL.TST.
- Why turning off Positional Sound Effects in Setup did not stick
  (config.positionalsfx is written by SetGlobalOptions; check the
  Setup -> Sound path on the STE).
