# UQM -> Atari STE: stage 65 note (16 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## What DharkStar's stage 64 log showed
**Stage 64 worked:** every pack is now read without his driver. 563 of
567 reads came in complete with the DMA chip's error bit low, so that
bit means nothing on his machine.

**What's left:** 2299 late band splits. None interrupted the driver
while the game's own reads were running. They hit the game's own code
at the normal interrupt level: the wait loop during loads, and anything
at all while music and speech stream. Nothing held interrupts off. What
remains is the DMA chip borrowing the bus for every 16 bytes it brings
in. With his fast drive that slows the CPU, and the band handler with
it. Emulators don't model this, which is why Hatari and Steem show 0.

## The change
- **Earlier splits:** while a disk transfer may be running, each band
  split fires one line earlier and waits that line out. That costs a
  little CPU, but only during disk reads.
- **Bottom border:** found along the way. A split fired early could
  leave a Timer B interrupt pending, and the bottom border then went
  off far too soon. It's cleared before every arm now. DharkStar's logs
  show 37-46 "early, counted again" on his real STE, which may be the
  same thing.
- **Slow drive:** own reads now wait 8 s instead of 2 s. His drive went
  past 2 s twice, perhaps spinning up, and each time the music went
  back to his driver for good. A stream now gives up only after three
  failures.

Tested in Hatari and Steem: 0 late splits, 0 early borders, every read
identical to GEMDOS, and the s03 session identical to before.

## For DharkStar
A stage 65 run with UQM.LOG. Look for:
- "late band splits during UQM.PAK reads" (1162 last time) and late
  splits overall (2299): both should fall.
- "bands: N splits fired a line early": how often the new code applied.
- "early, counted again" (37): should be 0.

Knowing his drive and driver would still help.
