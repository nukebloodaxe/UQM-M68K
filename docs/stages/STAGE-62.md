# Stage 62

## Status entry

- **Stage 62 (15 Dec 2026): the game's own disk reads in the background,
  and UQM.PAK through them too.** David: "let the game's own disk reads
  run while it keeps drawing, so the CPU stops waiting for each one".
  Stage 61's own ACSI reads still spun on GPIP 5 until each transfer
  ended. Now a music or speech read is started by one sound poll (the
  command bytes sent, the DMA chip left running with flock held) and
  lands at a later one; nothing else may touch the DMA chip meanwhile -
  every GEMDOS, BIOS and XBIOS call goes through a guard that first waits
  for the read in flight. UQM.PAK, the game's loads, also goes through
  own reads now (64 KB commands, straight into place where it can, the
  sound polled between). First runs under a **real driver**: ICD's
  ICDBOOT 6.5.5 (PRO) from a floppy's AUTO folder, the whole game on an
  Atari-partitioned ACSI disk (tools/icdrun.sh).

- **Stage 62b (15 Dec 2026): the sigil spinning for ever in Steem.**
  David ran stage 62 in Steem SSE (the game on a GEMDOS-level drive, no
  hard disk driver): the log stopped after the BLiTTER's self-test - the
  new UQM.PAK mapping at the sound's start, asking the BIOS (Getbpb,
  Rwabs) about drive C:. TOS's own disk routines fail a drive they have
  no device for through etv_critic, and with the desktop running that is
  a GEM alert behind the game's screen, waiting for a click the game's
  keyboard handler never passes on. (Hatari's GEMDOS drive answers with a
  plain error: no run here showed it. Stage 61 asked the same question
  for MUSIC.PAK, after the mixer's self-test.) Now: no BIOS question when
  hdv_rw ($476) is still TOS's (in ROM: no hard disk driver - "disk: no
  hard disk driver (TOS's own disk routines) - drive C: read through
  GEMDOS"), none about a floppy, etv_critic ($404) replaced around every
  Getbpb / Rwabs the game makes (adisk.s `adisk_critic_on` / `_off`: the
  error at once; also stage 60's rd_unit), and "disk: drive C: asking the
  BIOS for its boot sector" logged before. Not reproduced here: Steem
  SSE's Linux build segfaults at start in this sandbox. Checks: s03
  identical, ICD (333 + 566 reads compared, 0 differ), ACSITEST (577, 0
  differ).

### How it works
- **adisk.s** (`adisk_start`, `adisk_poll`, `adisk_wait`): stage 61's
  sequence split at the last command byte. `adisk_start` returns once the
  transfer runs (`adisk_state` 1, the 200 Hz time noted); `adisk_poll`
  looks once - GPIP 5 still high: running (2 s: -2), low: the DMA status
  ($090), the target's status byte ($08A), $080, flock off, `adisk_state`
  2 with the result in `adisk_res`; `adisk_wait` spins on it. `adisk_cmd`
  (the map's and the proof's synchronous reads) = start + wait.
- **The trap guards** (`adisk_guard`, XBRA "UQMD" on trap #1, #13, #14):
  `cmp.b #1,adisk_state` and on to the old vector; while a read runs,
  `adisk_wait` first (d0-d1/a0 kept). Installed at the first own read;
  `adisk_off` (called first thing in hw_exit, so also by the crash
  handler) waits for a read in flight and puts back each vector still
  pointing at its guard. TOS's floppy VBL keeps off while flock is set.
  (DISPTEST.PRG links hw.s: a stub `adisk_off` in disptest.c.)
- **adisk.c** `adisk_begin` / `adisk_begin_n` (f, off, n, dst[, max
  sectors]): one read at a time; straight into dst when off starts a
  512-byte sector and dst is even (32 sectors for the streams, 128 for
  UQM.PAK), else up to 17 sectors through the bounce buffer, copied by
  `adisk_check` (0 none, 1 running, 2 ended - bytes in place, -1 error,
  logged).
- **asnd_dma.c**: `ar_who` (music / speech), `ar_w` (the ring position),
  `ar_gen` (the stream's generation: a tune's start or stop, a clip's
  play, stop or close bumps it - a read landing after that is dropped;
  `asnd_music_play` / `asnd_spk_play` / `asnd_spk_close` wait for their
  stream's read first, the speech ring is never freed under a DMA).
  `st_aread` / the speech branch of `sp_read_g`: 4-8 KB, ending on a
  512-byte sector of the pack (once in step every read goes straight into
  the ring: 818 of 959 in the ICD run), started by a poll (gated) or
  waited for (a tune's or a clip's first ~1 s / half ring; then one more
  left running). `ar_poll` lands it: `st_commit` / `sp_commit` (the
  ring's write position, the tune's loop / end); an error reads that chunk
  and the stream through GEMDOS. `asnd_poll`: a landed read first, then
  the emptier ring's stream first (one DMA chip). `asnd_exit`: `ar_settle`.
  The read gate (stage 38/58/60) is not used for own reads: no driver, no
  held mask, nothing to place.
- **UQM.PAK** (auio.c `pack_read_raw` -> asnd_dma.c `atari_pk_dread`):
  mapped at the sound's start (`auio_pack_direct`: UQM.CFG is read by
  then), each read in commands of up to 64 KB, a stream read in flight
  landed first, `asnd_poll` every 32 KB; the GEMDOS position is untouched
  (`pack_pos` stays right). An error: logged, GEMDOS from then on.
- **The drive search** (adisk.c `adisk_map` / `map_on`): a path without a
  drive is looked for on Dgetdrv's drive, and - only when that is a floppy
  - on every hard disk drive in `_drvbits`; the byte-for-byte proof
  decides. (A program Pexec'd from the AUTO folder under TOS 1.62 gets A:
  from Dgetdrv even after Dsetdrv (2), while its relative Fopens land on
  C:.) The partition line says how it was found: "by the driver's
  PUN_INFO" or "by the partition tables".
- **autoplay.c** (test harness, all builds): DUMPS.TXT formatted into a 4
  KB buffer (malloc'd only when a script runs) and written at each flush -
  libcmini's stdio wrote it a byte a GEMDOS call (8954 in rt_commend),
  free on Hatari's GEMDOS drive, seconds a frame through ICD (the music's
  ring ran dry: 397-559 starved fills).

### UQM.LOG
- "disk: own reads in the background N, waited for M (a tune's or a
  clip's start), K straight into the ring, R redone through GEMDOS"
- "disk: own reads' CPU time ... ms (... us a read: command ... us at
  most, copies), waits for their end ... ms; in flight ... us a read (...
  ms at most); GEMDOS / BIOS calls that waited for one N"
- "disk: UQM.PAK's own reads N (KB, commands, ms with the sound's polls),
  late band splits during them L"
- "disk: drive C: is ACSI target 0, ... (...; by the driver's PUN_INFO)"
- "disk: (MUSIC.PAK found on C:, the current drive said A:)"
- the stream reads' histogram ("display lines each took") now counts an
  own read's time in flight until the poll that lands it.

### Test hooks
NOBGREAD.TST (each own read waited for: stage 61's way, for A/B),
SLOWACSI.TST (an own read's bytes "arrive" no sooner than Iron Seed's
HWCHECK STE would bring them, 3.5 ms + 0.72 us a byte - Hatari's HDC ends
at once; UQM.PAK's commands wait that long too), NOPKDIRECT.TST (UQM.PAK
through GEMDOS), STARVLOG.TST (a line where the sound ran dry: the gap
since the last poll and its caller), DDCHK.TST now also compares UQM.PAK
reads (each mismatch logged with its offset, first different byte and the
BLiTTER's busy bit).

### Tools
- **tools/mkacsi.py** OUT.img [--size MB --start S --sector B --atari
  --frag DEST] SRC[=DEST]...: stage 61's image recipe as a tool - one FAT16
  partition, a PC table or (--atari) an AHDI root sector ("GEM" / "BGM"
  at $1C6, what ICD / AHDI read), folders copied whole, --frag lays a file
  in two pieces (a deleted 1 MB file's gap).
- **tools/icdrun.sh** IMG OUT [TIMEOUT]: Hatari with a floppy holding
  AUTO\ICDBOOT.PRG (env ICDBOOT, default /tmp/icd/icdp655a/AUTO/) and
  AUTO\ZRUN.PRG (tools/icdrun: Dsetdrv C:, Pexec C:\UQM.PRG - Hatari's
  --auto does not fire on a floppy boot), the image on ACSI 0, its own
  GEMDOS drive an empty folder after the partitions (--gemdos-drive
  skip). Ends at "== quit" in C:\DUMPS.TXT (mtools), copies DUMPS.TXT,
  UQM.LOG, shots. Put LOWMEM.TST on the image: ICD's caches leave 2402 KB
  and the game's start asks for a key below 2500 KB.

## Checks
- **rt_commend, ACSITEST, 12517 Hz MUSIC.PAK + URQUAN.SPK (2 runs), L200**
  (David's 12517 Hz packs, attached this session), with SLOWACSI.TST:
  background 565 reads, the CPU's waits for their end **79 ms** for the
  session; NOBGREAD.TST (stage 61's way) **3461 ms**; 0 starved fills
  either way. Without SLOWACSI (Hatari's instant HDC): 211 ms -> 0 ms.
- DDCHK: 512-byte sectors 575 / 0 differ; 4 KB sectors with the partition
  from sector 2 200 000 (ICD's READ(10)) 576 / 0 differ; late band splits
  0, bottom borders lost 0 in every run.
- **ICD's driver (Hatari 2.4.1, TOS 1.62, 4 MB)**: C: found by the
  driver's PUN_INFO; UQM.PAK, MUSIC.PAK (1 run) and URQUAN.SPK (2 runs)
  read without it; DDCHK **333 UQM.PAK reads and 568 stream reads, 0
  differ**; 0 starved fills; the guards waited 2-6 times (ICD's own
  reads during a stream read). Everything through ICD (NODIRECT.TST) v
  stage 62: New Game to the first IP frame 19.4 -> 4.8 s; the probe's
  talk 531 frames at 113.8 ms -> 1741 at 40.6 ms (24 long frames, 18.5 s
  -> 12, 4.1 s); starved fills 13 -> 0. (Hatari's HDC is instant: the
  time is ICD's own work - reads at 2.5 x HWCHECK's STE in Hatari.)
- What a read costs the CPU now (Hatari): ~0.8 ms - the command bytes'
  path and the interrupts in that window (profile: adisk_start ~1.6K
  cycles, adisk_begin ~1.4K, ar_start ~1K, the comm bands 41 % of the
  window); 4.6K sectors' worth of reads = ~0.46 s in a 3.5-minute session.
- One DDCHK run (ri7, UQM.PAK through own reads, the old memcmp compare)
  logged 1 of 333 different, yet the byte loop right after found all
  104462 bytes equal; four later runs, with the byte loop and the
  BLiTTER's busy bit logged, 0. Kept as a test-hook diagnostic.
- s03_starbase: DUMPS identical to stage 61's (956 lines), 11 shots the
  same. dbench: 35.7 fps, hashes 14 e5a1c0da, 14 d3f27555, 14 d56ac72e.
  Heap at start 2312 KB (stage 61: 2319).
- DISPTEST.PRG builds (unchanged in use; not reshipped).

## Next
- Testers on ACSI drives: UQM.LOG's "own reads in the background" and
  "UQM.PAK's own reads" lines; "late band splits during UQM.PAK reads" -
  for an own read it should be ~0, it was the loads' part of the streaks.
- A real driver that holds the interrupt mask (AHDI, HDDriver on real
  hardware) is where this pays: Hatari's ICD does not hold it (0 late
  splits through it).
- The ACSI scan at a floppy's locate (the AUTO case, or a game on a
  floppy with a hard disk attached) times out on absent targets: ~50 ms
  each, once per drive ("7 errors" in the ICD runs' log).
- Loading could overlap work too (start the next UQM.PAK read before the
  decode of the last) - only where the caller knows its next read.
