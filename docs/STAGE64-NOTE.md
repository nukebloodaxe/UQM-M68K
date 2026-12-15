# UQM -> Atari STE: stage 64 note (16 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed.

## What DharkStar's log showed
- 3407 late band splits, 3113 of them during disk reads, some 23 lines
  late. The new "interrupted" line puts every one right after the same
  few instructions at $12C0E-$12C1A in RAM. That's his hard disk driver,
  just as it lets the interrupts back in, so the driver holds the
  interrupt mask while it reads (as stage 60 found).
- 173 bottom borders not opened, mostly during loading and speech
  streaming.

The game's own disk reads (stages 61-62) exist to get round that, but on
his machine they never started:
- Every 2-sector read came back "DMA error -3". The drive's status was
  fine (0), but bit 0 of the DMA chip's status register was low.
- The 1-sector reads (boot sector, folders) all worked.
- The first FAT read for each pack is 2 sectors, so every pack fell back
  to the driver. The log then wrongly called it "in more than 48
  pieces".

## The change
- The game now checks how far the DMA chip's address counter got: if it
  stopped at the end of the buffer, every byte arrived. The error bit is
  only counted. TOS's own boot read and AHDI never look at it.
- If a multi-sector read really does come back short, the log now says
  how many bytes arrived. The game tries the same sectors one at a time,
  and if that works, it reads one sector per command from then on. That
  costs more CPU, but still doesn't go through the driver.

I tested both cases in Hatari on a disk image shaped like his (a
partition beyond 1 GB, 8 KB logical sectors). A simulated drive that
only delivers one sector of two also worked. Every read matched GEMDOS
byte for byte, and there were 0 late splits. The s03 session's results
are identical to stage 63's.

## For DharkStar
A stage 64 run with UQM.LOG. Look for:
- "read without the driver" on the packs.
- One of these:
  - "N own reads complete ... error bit low - taken as read": the bit
    was spurious, and the game reads at full speed.
  - "brings one sector a command": his drive really does stop short;
    the game still goes round the driver.
- The late band splits during reads (3113 this time) should be near 0.

If reads still fail, "DMA short: X of Y bytes" will say how much came,
and his drive's make and firmware would help.
