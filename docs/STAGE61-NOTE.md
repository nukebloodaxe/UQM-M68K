# UQM -> Atari STE: stage 61 note (15 Dec 2026)

**Copy UQM.PRG and README.TXT** from the tar's `game/` folder. Nothing
else changed.

## The game's own disk reads
The music and speech packs are now read by the game itself when they are
on an ACSI drive (UltraSatan, ACSI2STM, GigaFile, an ICD / Link adaptor,
the Mega STE's internal disk). The hard disk driver held the STE's
interrupts off while it read, which is what made the colour bands streak.
The game's reader sends the READ command and lets the DMA chip copy the
data, with the interrupts left alone.

It assumes nothing. It finds the drive by comparing its boot sector with
each partition on the ACSI bus, walks the FAT to the file, then reads
blocks at the file's start, middle and end both ways (through GEMDOS and
by itself) and uses its own reads only if they match byte for byte.
Anything else (a drive that isn't ACSI, a check that fails, a file in
more than 48 pieces) keeps the old GEMDOS reads. It only reads: it never
writes a sector. UQM.CFG `atari_direct_disk = BOOLEAN:false` turns it off.

In Hatari with ACSI disk images (512-byte and 4 KB sectors, a partition
past 1 GB, a speech file in two pieces), every read was also compared
with GEMDOS's: 492 reads, none different, and the conversation's colour
bands had no late changes at all. Hatari's own GEMDOS drive keeps the old
reads, as it should. A real driver's setup (HDDriver, ICD) couldn't be
tried here.

## For the testers
UQM.LOG says "disk: \UQM\MUSIC.PAK read without the driver: ACSI target
0, 1 run", or the reason it didn't. The "late band splits during stream
reads" count should be near 0 where it does.
