# UQM -> Atari STE: stage 59 note (14 Dec 2026)

**Copy UQM.PRG and README.TXT** from the tar's `game/` folder. Every
pack (UQM.PAK, MUSIC.PAK and the others) is unchanged.

## The fix
With a stereo sound pack, effects now play in both speakers alike, even
when Setup -> Positional Sound Effects is on. Positional effects on a
stereo pack were the silent ones in Steem SSE. The game mixed them in
(UQM.LOG counted them) but they were not heard. With POSITNL.TST next to
UQM.PRG, positional effects come back, for testing. Mono packs never
panned, so nothing changes for them.

## New in UQM.LOG
- "sound: effects at battle start: ... started, ... refused, ... bytes
  with an effect mixed in ..." at each battle start and at the end.
- Warnings the moment something goes wrong with an effect: refused, not
  in the pack, freed while playing, or its data changed in memory.

## Still open
- Why the positional path is silent on David's Steem but not in Hatari
  or in Steem here (his steem.ini would help).
- Why turning Positional Sound Effects off in Setup did not save.
