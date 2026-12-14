# UQM -> Atari STE: stage 62 note (15 Dec 2026)

**Copy UQM.PRG and README.TXT** from the tar's `game/` folder. Nothing
else changed (UQM.PAK and the sound packs are as before).

## Stage 62b: the hang at the sigil in Steem
On a drive with no hard disk driver behind it (Steem's GEMDOS folders),
the game's question to the BIOS about drive C: went to TOS's critical
error handler - a GEM alert box hidden behind the game's screen, waiting
for a click that could never arrive. The game now doesn't ask at all
when no hard disk driver is installed (UQM.LOG: "disk: no hard disk
driver ... read through GEMDOS"), never asks about a floppy, and puts its
own error handler in place whenever it does ask. Stage 61 had the same
question (for MUSIC.PAK), so it would have hung in Steem too.

## Background reads
On an ACSI drive the music and speech reads now run in the background:
the game sends the READ command and goes straight back to drawing while
the DMA chip brings the sectors in; the next sound poll picks them up.
Once in step, the sectors go straight into the sound's ring buffer (no
copy). While a read is running, every GEMDOS / BIOS / XBIOS call waits
for it first, so the hard disk driver and the floppy never meet it on
the DMA chip.

With a model of a real STE drive (Iron Seed's HWCHECK timing) the CPU's
waiting for stream reads in the probe's conversation went from 3.5 s to
0.08 s over the session.

## UQM.PAK too
Loading now goes through the game's own reads as well (64 KB at a time,
straight into place, the music topped up between), so screens load with
the interrupts left on - the loads' share of the streaks should go.

## Tested under a real driver
ICD's driver (the PRO 6.5.5 you attached) booted from a floppy's AUTO
folder in Hatari, the whole game on an Atari-partitioned ACSI disk. The
game found C: through the driver's PUN_INFO table and read UQM.PAK, the
music and the speech itself; every read was also read through ICD and
compared: 333 UQM.PAK reads and 568 stream reads, none different. Against
everything through ICD: New Game to the first flight 19.4 s -> 4.8 s, the
probe's talk animating at 40 ms a frame instead of 114 ms, no sound
dropouts (13 before).

One fix on the way: the test harness wrote its dump a byte per GEMDOS
call, which starved the music through a real driver; that was the
harness, not the game.

## For the testers
UQM.LOG: "own reads in the background", "UQM.PAK's own reads ... late
band splits during them 0". `atari_direct_disk = BOOLEAN:false` in
UQM.CFG still turns all of it off.
