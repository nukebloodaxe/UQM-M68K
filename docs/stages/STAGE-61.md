# Stage 61

## Status entry

- **Stage 61 (15 Dec 2026): the streams' own ACSI reads.** David: "can
  you make a better disk handler than TOS?" Stage 60 showed the streaks
  on DharkStar's STE are the hard disk driver holding the interrupt mask
  while it reads (96 % of the late band splits during a disk read), and
  the music and speech are read all the time. Nothing in an ACSI read
  needs the mask: the command bytes are a handshake and the DMA chip
  moves the data by itself. The music and speech packs are now read by
  the game itself when they are on an ACSI drive, with the interrupts
  left alone; everything else (UQM.PAK, saves, the log) still goes
  through GEMDOS. Only reads - nothing here writes a sector.

### How it works
- **adisk.s `adisk_cmd`** (target, LBA, count, buffer): the BIOS's
  dmaread sequence - flock, the DMA address low / mid / high, $098 /
  $198 / $098, the sector count, $088, the command bytes as long writes
  to $FF8604, the end (GPIP 5 low, 2 s), the DMA status ($090) and the
  target's status byte ($08A), $080, flock off. READ(6) under 2^21
  (1 GB), ICD's extended form ($1F, then READ(10)) above. Returns the
  status byte, -1 no answer to a command byte (50 ms), -2 no end, -3 the
  DMA chip's error bit, -4 flock held.
- **adisk.c `adisk_map`** (path, GEMDOS handle, size): nothing assumed -
  - the drive's place: its boot sector through the BIOS (Rwabs, logical
    sector 0) compared with the first sector of the partition the
    driver's PUN_INFO ($516: AHDI's, also HDDriver's) names; else every
    target's partition tables (Atari's GEM / BGM at $1C6 and a PC table
    at $1BE) are tried the same way; a drive without BIOS sectors (a
    GEMDOS-level drive, an emulator's) stays with GEMDOS;
  - the file: the partition's boot sector layout (512 - 16384-byte
    logical sectors, FAT12 / FAT16), the path walked from the root
    (Dgetpath for a relative one), its clusters as up to 48 runs;
  - the proof: 2 KB at the start, the middle and the end read both ways
    (GEMDOS, here) must be equal byte for byte.
  Any failure: GEMDOS as before, with the reason in UQM.LOG.
- **adisk_read** reads whole sectors (17 at most) into a 9 KB bounce
  buffer (also the FAT cache while mapping) and copies the bytes asked
  for. asnd_dma.c `rd_dread`: the music's and speech's reads, timed and
  counted as stage 60's (`rd_note`), no read gate (no driver, no held
  mask); an error turns that stream back to GEMDOS for good; -4 (flock)
  reads that one through GEMDOS.
- **UQM.LOG**: "disk: drive C: is ACSI target n, its partition from
  sector s (... FAT16)" / "not found on the ACSI bus" / "has no BIOS
  sectors"; "disk: \UQM\MUSIC.PAK read without the driver: ACSI target
  0, n runs" or why not; the first 8 failed commands ("ACSI target t,
  sector s x n: no answer -1"); at the end "own ACSI reads N (sectors),
  errors".
- **Switches**: UQM.CFG `atari_direct_disk = BOOLEAN:false`, NODIRECT.TST.
  ACSITEST.TST (development): the packs are looked up on ACSI target 0's
  first partition from its root (Hatari: the game on its GEMDOS drive,
  `--acsi 0=image` beside it). DDCHK.TST: every own read is also read
  through GEMDOS and compared ("disk: DDCHK: N reads compared, M differ").
- strun.sh / spkcap.sh: env HARGS (more Hatari options).

### A finding on the way (adisk.s's header)
A long write to $FF8604 is two word writes, $8604 then $8606: a command
byte goes out with the DMA mode already in the register, and the long
write's low word sets the mode for the next byte. The first version put
$88 (A1 low) in the first byte's long write, as the BIOS listing reads -
so the second byte also went out with A1 low, which a target (and
Hatari) tolerates only at byte 2; ICD's marker byte made the real command
byte the third, and Hatari took it as a new command for target 1. Now
$088 is set before the first byte and every long write carries $8A.

## Checks
- Images: tools in STAGE-61 below (sfdisk + mkfs.fat + mtools): a PC
  partition table, FAT16, the full 12517 Hz MUSIC.PAK (60 MB), \SPEECH\
  with COMMANDE.SPK and URQUAN.SPK in two pieces (a deleted file's gap).
  512-byte and 4096-byte logical sectors; a 1.2 GB sparse image with the
  partition from sector 2 200 000 (ICD's READ(10)).
- rt_commend (the probe on the real clock, URQUAN.SPK, L200) with
  ACSITEST + DDCHK, both images: MUSIC.PAK 1 run, URQUAN.SPK 2 runs,
  498 own reads (3693 sectors), 0 errors, **492 compared with GEMDOS's,
  0 differ**; comm bands: 97363 splits, **late 0**; 0 starved fills.
  Hatari's ACSI reads took 25-100 display lines a 4 KB read.
- Past 1 GB: the map's reads at sector 2 200 000+ through ICD's form,
  0 errors (the A1 fix above).
- Without an ACSI disk (Hatari's GEMDOS drive): "drive C: has no BIOS
  sectors - read through GEMDOS", no own reads, the comm as before.
- s03_starbase: DUMPS identical to stage 59b's (and 60's). Heap at start
  2319 KB (stage 60: 2326; ~6 KB of code, 9 KB bounce buffer allocated
  only when a pack maps).
- dbench: 35.9 fps, hashes 14 e5a1c0da, 14 d3f27555, 14 d56ac72e.
- Not tried: a real drive and driver (Rwabs, PUN_INFO, the partition
  scan) - no TOS with an ACSI driver here (EmuTOS's binaries could not
  be fetched; TOS 1.62 has no driver of its own). The byte-for-byte
  proof at map time is the guard; a tester's UQM.LOG will say.

### Image recipe (Python, as run)
    open(img,'wb').truncate(100<<20)
    sfdisk img  <<< '2048,,6'
    mkfs.fat -F 16 -S 512 (or 4096) -s 8 (or 2) part.img   # 2048 sectors less
    mmd / mcopy (MTOOLS_SKIP_CHECK=1) the packs; part.img written at 2048*512
    hatari ... --acsi 0=img ; touch ACSITEST.TST DDCHK.TST

## Next
- DharkStar / DarkLord: a run with UQM.LOG - "read without the driver"
  or the reason; "late band splits during stream reads" should drop to
  ~0 where it maps.
- If PUN_INFO and the scan both miss on a real setup: its log lines
  (the first 8 failed commands) say where.
- The CPU still waits for each own read (as it did for the driver's):
  an asynchronous read (start between frames, take the data later) would
  free that time - main code must then not call GEMDOS while one runs.
- UQM.PAK's reads (loading) could use the same path.
