# Stage 74

## Status entry

- **Stage 74 (20 Dec 2026): conversations' tunes and speech held whole in
  RAM.** David: the per-clip speech loading and short tunes held in RAM -
  less disk access in conversations (DharkStar ties his flicker to it).

  **Held whole:**
  - **A conversation's tune**, if it fits: read at its start (own ACSI
    reads where the pack is mapped - no interrupt hold - else GEMDOS),
    then played from RAM with no disk at all. Only in conversations
    (comm.c brackets them: asnd_hold_tunes after atari_comm_begin, off
    after asnd_spk_close); at the end a held tune goes back to streaming
    where it is.
  - **A speech track's clips** (from the first one played, in order, as
    many as fit): read at the track's start, clips next to each other in
    the pack in one read; the rest streams as before.
  - Limits: a tune 320 KB, a track 256 KB, and 192 KB of the heap's
    largest block left free (atari_heap_free). Longer ones stream (the
    Commander's tune: 2.2 MB at 12517 Hz).

  **Memory:** a hold taken from the bottom of the largest block split it
  for good (557 -> 422 KB after the conversations); hold_alloc puts it at
  the top (a filler below while it is taken) - 558 KB afterwards, as
  without holds.

  **Results** (st_cmd, a test folder with the Ur-Quan's and Commander's
  tunes in MUSIC.PAK at 12517 Hz and their speech at 6258 Hz, as
  DharkStar's): stream reads 817 -> 414 (GEMDOS), 759 -> 396 (own ACSI
  reads, SLOWACSI); the Ur-Quan's tune (414 KB) and 3 of 4 speech tracks
  (445 KB) held; 0 late splits, 0 starved fills, DDCHK 0 differ.

  **Found on the way - memcmp (ablit.s, stage 29):** its 16-byte loop's
  remainder was `and.w #15,d1`, leaving the count's high word: for n >= 64
  KB not a multiple of 16 the byte loop went on past the end (DDCHK's
  160 548-byte compare said "differs" with every byte equal). Now `and.l`.
  The game's own compares are short (s03 identical).

### How it works (asnd_dma.c)
- st_hold (asnd_music_play: hold_tunes, hold_room, hold_alloc, hold_read);
  st_read_g copies from it (the loop and the end as before).
- sp_hold, sp_hoff[seg] (asnd_spk_play); sp_read_g copies a held
  segment's bytes; freed by asnd_spk_stop and the next track.
- hold_read: adisk_read (after ar_settle) or Fseek + rd_fread; DDCHK.TST
  compares an own read with GEMDOS ("disk: DDCHK: N held reads ...").
- NOHOLD.TST: never hold. UQM.LOG: "sound: held whole in RAM (no disk
  while they play): tunes N (KB), streamed M; speech tracks ..., read
  errors E".

## Checks
- st_cmd (8 MHz, the test folder): 0 late, 0 starved; heap's largest
  block after the conversations 558 KB (NOHOLD 557).
- ACSITEST + DDCHK + SLOWACSI: 0 late, 0 starved, DDCHK 3 held + 369
  UQM.PAK + 393 stream reads, 0 differ.
- s03_starbase: DUMPS and the 11 shots identical to stage 71's.

## Next
- DharkStar: stage 72's questions, and whether the conversations flicker
  less with fewer reads (UQM.LOG's "held whole" line).
- Bigger holds where memory allows (the Commander's tune at 6258 Hz is
  1.1 MB: too big); a whole tune of a 6258 Hz MUSIC.PAK fits more often.
- Modules: where they are worth their CPU (stage 73).
