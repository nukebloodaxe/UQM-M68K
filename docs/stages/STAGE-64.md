# Stage 64

## Status entry

- **Stage 64 (16 Dec 2026): DharkStar's own reads refused by a status
  bit.** David sent DharkStar's stage 63 UQM.LOG from his 1040STE (TOS
  1.62, booted from an ACSI hard disk, a resident driver at $12C00 -
  "by the driver's PUN_INFO", partition from sector 11 513 258, 8192-byte
  logical sectors, clusters of 2). Results:
  - 3407 of 125 490 band splits late, 3113 of them during a disk read,
    up to 23 lines late;
  - 173 bottom borders not opened, most of them while loading or
    streaming.
  - The new "interrupted" ring put **every late split right after the
    driver's code at $12C0E-$12C1A at IPL 3**: the instructions after
    it lets the interrupts back in, i.e. the driver's held mask (stage
    60's finding). The other 5 were in TOS's ROM ($E04472-$E0A1A2) and
    in timer_c, at IPL 5.

  **Why the game was using the driver at all:** the game's own reads (stages 61-62) were meant to
  take the driver out of the picture, but on his machine they never
  started. Every 2-sector read ended "DMA error -3": the target's status
  byte was 0, but bit 0 of the DMA status register was low. The
  1-sector reads (boot sector, directories) all succeeded. Each pack's
  first FAT read is 2 sectors, so all five packs went through the
  driver. The log then called that "in more than 48 pieces", which was
  wrong.

  **What changed:** a read's end is now judged by where the DMA's
  address counter stopped (buffer + count x 512). The error bit is
  counted, not trusted. TOS's own dmaread and AHDI never look at it, and
  per the Falcon ADMA notes it means over- or underrun. If a multi-sector
  read really does come back short, the log says how many bytes came,
  and the drive gets one-sector commands from then on.

### How it works
- **adisk.s `adisk_start`**: notes `adisk_end` = (buffer + count x 512) &
  $FFFFFF and `ad_cnt`.
- **adisk.s `adisk_poll`** at the target's INT:
  - Reads the address counter ($FF8609 / 0B / 0D), for up to ~300 looks
    until it reaches `adisk_end` (a last 16-byte burst may still be on
    its way; no write to $FF8606 before, since a mode write ends a DMA).
    Result in `adisk_got`.
  - Then the DMA status as before, kept in `adisk_dst`, and the target's
    status byte.
  - Result: the status byte if not 0; else -3 when `adisk_got` !=
    `adisk_end` (bytes missing); else 0. When the error bit was low on a
    complete read, `adisk_dbit` is incremented and the read is taken.
- **adisk.c `aerr`**: the words for a failed command, e.g. "DMA short:
  512 of 1024 bytes (DMA status $03)".
- **`phys`** (the map's and the proof's reads):
  - A short multi-sector read is tried again one sector at a time. If
    all of those come in, `adisk_cap` becomes 1: "ACSI target t brings
    one sector a command but not n: own reads one sector a command from
    now on".
  - With the cap at 1, `phys` splits its reads, and `adisk_begin_n` caps
    its commands (the callers already take fewer bytes than asked).
- **`map_on`**: when `runs` fails because a FAT sector would not read
  (`fat_err`), the log says "its FAT would not read here" instead of "in
  more than 48 pieces".
- **asnd_dma.c**, at the end: "disk: N own reads complete (the DMA's
  address counter at the end) with the DMA status's error bit low - taken
  as read" when N > 0.
- **SHORTDMA.TST** (test hook): every multi-sector own read "brings" one
  sector less (its counter end moved back 512), which exercises the
  fallback in Hatari.

### UQM.LOG
- "disk: ACSI target t, sector s x n: DMA short: g of b bytes (DMA status
  $xx) - trying them one at a time"
- "disk: ACSI target t brings one sector a command but not n: own reads
  one sector a command from now on"
- "disk: \UQM\X.PAK: its FAT would not read here - read through GEMDOS"
- "disk: N own reads complete (...) with the DMA status's error bit low -
  taken as read"

## Checks
- **ACSITEST + DDCHK** on an image shaped like DharkStar's partition
  (tools/mkacsi.py --atari --start 2200000 --sector 8192: READ(10),
  8 KB logical sectors), st_cmd: UQM.PAK, MUSIC.PAK and URQUAN.SPK read
  without the driver, 1183 own reads, 0 errors, DDCHK 360 UQM.PAK + 754
  stream reads, 0 differ, 0 late splits. (Hatari's HDC moves the DMA
  address counter: the new check passes there.)
- **+ SHORTDMA.TST**: the first FAT read "short: 512 of 1024 bytes
  (DMA status $03)", the one-at-a-time retry fine, the cap set; then
  13 299 one-sector reads, DDCHK 369 + 6026 compared, 0 differ, 0 late
  splits. The cost: own reads' CPU time 5.3 s for the session instead of
  0.8 s (a command's overhead per sector), still with no held mask.
- s03_starbase: DUMPS identical to stage 62b / 63, the 11 shots the same.

## Next
- DharkStar: a stage 64 run with UQM.LOG. "read without the driver" on
  the packs, and either nothing about the DMA, "N own reads complete ...
  error bit low" (the bit was spurious: full speed), or "brings one
  sector a command" (his drive or firmware; the reads still go round the
  driver). The late band splits during reads should fall from ~3100 to
  near 0, and the bottom borders not opened (173) with them if the mask
  was their cause too.
- If the counter itself comes back short and one-sector reads fail too:
  "DMA short: g of b" says how many bytes came - then his drive's name
  and firmware.
- MAINMENU.PAK and the other SPEECH packs are found the same way (the
  ACSITEST image here only held three).
