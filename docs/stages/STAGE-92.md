# Stage 92

## Status entry

- **Stage 92 (28 Dec 2026): the modules compiled on the PC; the start's 176
  small files side by side; a failed read no longer ends in a lost write.**
  DharkStar on stage 91: Pack "extremely poor, exclusively graphical issues";
  Modules "okay, though with the usual occasional flickering in the bottom
  third of the screen"; 6 kHz "very mixed". **UQM.PRG, UQM.PAK and
  MODULES.PAK are all new.**

  **1. Tile sets (David: optimise the modules "in ways no one would ever
  dream of doing").** A module says how to make the sound; the STE spent 12-32
  % of its CPU following that. tools/mktiles.py now does it on the PC. A song
  becomes rows, a row the sum of at most four "tiles" (finished sound at the
  output rate: volume, slides, effects all in). Equal tiles are kept once;
  which voices share a tile is searched for the fewest bytes. The STE adds
  longs, four samples at a time (atile.s).
  - CPU 1.0-2.7 % (tools/tiletest, 19 tunes, both rates, byte for byte equal
    to mktiles.py's own player). In the game (SNDCAP.TST) 162,824 bytes at
    the DMA equal to the reference at both rates.
  - Closer to libopenmpt's render than our live mixer: spectral similarity
    0.929 against 0.867 at 12.5 kHz, 0.921 against 0.905 at 6 kHz (medians).
  - Not smaller: 6 kHz sets are ~2.4 times the .mod files (6.1 MB for all
    63), 12.5 kHz ones ~5 times (12.2 MB). MODULES.PAK 2.4 -> 20.8 MB, still
    a third of MUSIC.PAK. The old modules stay in it.
  - Looped samples are retuned by at most 6 cents so that a loop is a whole
    number of samples; row lengths are rounded to 4 samples.
  - tile_pick: the 12.5 kHz set (Modules only), the 6 kHz set, or the module
    itself, by free memory. The entry's gain field says how many KB must
    stay free: 340 / 230 for a talk's tune, 430 for others; a set no larger
    than what the live mixer takes is always allowed. So with "Modules" some
    tunes play at 6 kHz, and an orbit's is mostly still mixed live.
    NOTILES.TST: always live.
  - Out of memory, the tune gives its memory up as the last thing
    (asnd_tiles_drop) and comes back when there is room (tile_back).

  **2. The late colours: not the music's reads.** His logs had the answer:
  "UQM.PAK reads with bands on display (and their colours in late)" 2645 of
  2754 (Pack), 2726 of 2809 (Modules), 2284 of 2424 (6 kHz). While the title
  picture is up the game loads the 25 ships' icons and names and the battle's
  small graphics: 176 files, 525 KB, from all over 32 MB, through an 8 KB
  window: ~150 reads, a seek each. 8 KB were also a little more than fits in
  a frame's free lines, so nearly every one ended in a second read over the
  picture.
  - tools/mkhot.py + hot_title.txt: copies of those files side by side at
    UQM.PAK's end, the index pointed at them, "UQHT" + offset + size in the
    last 12 bytes. auio_pack_hot reads the stretch in one go before the
    picture comes and holds it till the main menu has its flash frames (or
    memory runs out). NOHOT.TST: not held. An older UQM.PAK works (a line in
    the log). Old PRGs run with the new pack, and gain from it too.
  - The window is 6 KB while bands are on display.

  **3. "status 255".** The model gave it once an end signal came in the middle
  of a read, or before its bytes, for 1.5 ms: GPIP 5 low, the counter short, a
  bus nobody drives. ad_poll0 now takes that for no end and goes on. A read
  that does fail: the DMA stopped, the drive asked (ad_sync; 4 s a byte if
  something was written in the last 6 s), then our own read again; GEMDOS only
  after that. The log line says how far the read came.
  **Not proved on his machine**: the model shows such a glitch gives his
  symptom, not that he has one.

  **4. Smaller things**
  - bw_note: a quick answer among slow ones no longer opens the range (reads
    without room 540-600 -> ~265 on the model). It moved the late colours
    little; point 2 is what counted.
  - asnd_copyhalf: music under speech at half volume by shift and mask, not
    the table: a Pack talk 40.4 -> 38.4 ms a frame.
  - auio_pack_keep's trial malloc may fail without the squeeze: it made
    memory "run out" and dropped the tune read ahead.

  **Results** (the model, st_dhark, two timings each, HATARI_ACSI_ODD=90;
  91 with its own UQM.PAK):
  | | Pack | Modules | 6 kHz |
  |---|---|---|---|
  | late colours | 801, 664 -> 209, 156 | 581, 521 -> 117, 92 | 683, 703 -> 159, 107 |
  | of them before the first talk | 725, 604 -> 15, 10 | 536, 479 -> 8, 6 | 624, 664 -> 0, 15 |
  | borders lost | 42, 35 -> 14, 11 | 33, 24 -> 5, 11 | 34, 32 -> 9, 3 |
  | late splits | 14, 5 -> 2, 1 | 15, 1 -> 0, 0 | 13, 17 -> 1, 0 |
  | a talk's frame, ms | 40.9 -> 38.6 | 69.2 -> 37.1 | 55.9 -> 37.3 |

  (Corrected in stage 93: borders lost were lucky here. Eight more runs of 92
  and 93: 16-27, against 24-42 with 91.)

  Pack with the 6258 Hz mono packs: 223, 157 late colours, 35.6 ms a frame.

  **Two faults of stage 91 with Modules, found on the way** (both memory):
  the ending crashed (t_victory, a bus error), and landings on the Moon
  showed black ground (s01, s03, t_lander). Both right now; the ground still
  differs from a Pack run's in its dither (made in less memory).

## Checked
- prgcmp.sh against stage 91's PRG (both on the new packs): Pack s02, s03,
  t_intro, t_menus, t_comm, t_races, t_victory; Modules s01, s03, t_races,
  t_lander, t_comm, s04; 6 kHz s01, s02, t_victory, t_comm. All dumps
  IDENTICAL; every Pack screenshot the same; Modules differ where stage 91
  drew black ground, and in Io's and the moonbase's dither. t_victory with
  Modules: stage 91 crashes, 92 ends, its 9 screenshots as with Pack. (Before
  the last three small memory fixes also, all IDENTICAL: Pack s01, s04, s06,
  t_setup, t_ip, t_sell; Modules s02, s06, s10, s11, t_orbits, t_worlds,
  t_land_egg0, t_races2.)
- DDCHK.TST with false end signals (GLITCH=15, and 60,15000: reads lost): Pack
  and Modules, every byte equal to GEMDOS's; stage 91 gives its three streams
  up to GEMDOS there.
- A drive busy 1.5 s after every 8th write: no write lost. Every 60th read
  without an end (before the memory fixes): both to the end; Pack 249 starved
  fills, Modules 0.
- An older UQM.PAK, an older MODULES.PAK, NOTILES.TST, 6258 Hz stereo packs:
  play. The tune stopped for memory and the game going on: a build that takes
  too much (s01).
- 60 Hz (before the memory fixes): late colours 9400 -> 6631, lost 156 -> 77.
- ICD's driver 6.5.5: st_cmd with Modules to the end, 0 read errors.
- Steem SSE 4.2.1, st_dhark whole, Modules and 6 kHz: 0 late
  colours, no border lost, 1 and 2 late splits.
- **Not on a real STE.**

## Mistakes to keep in mind
- For several stages the late colours were put down to the music. The log line
  that counts the pack's reads apart had said otherwise since stage 88; it
  was never added up against the total.
- The first tile build passed every talk and crashed at the first landing:
  a memory change needs s01 and t_lander, not only talks.
- A sweep that shows no new line is not "slow": its run had crashed and hung.
- gcc takes malloc for a function that reads no variable: a store to
  __malloc_squeeze around it was removed (volatile).
- The model slowed the CPU for as long as the drive was "busy saving" (2300
  late colours, just his figure): an artefact, fixed in acsi-model-6.patch.
  His logs have one late end signal of 40 ms at most.
- Tried and dropped: waiting 40 ms before a read that goes on (fewer late
  colours, but 33 -> 82 lost borders); the border's first write 3 ticks
  earlier (22 -> 9 lost, but always before cycle 460: HSYNC 4 cycles early,
  a jump a real monitor shows).

## Next
- His log: "pack: the start's files ... held"; the colours in late before the
  first talk; "end signals in the middle of a read"; "N of the modules as
  tiles, N tunes stopped for memory".
- An idea for reads that never disturb: one long READ, stopped and let go by
  the DMA's sector count (count 0: the chip takes no more bytes, the drive
  waits), so that a load's bytes land in each frame's free lines with one
  latency in all. No emulator shows whether a real DMA chip and his drive
  allow it: a small test program first, reads only.
- The other places that load many small files under bands: a list like
  hot_title.txt for each (the start of a talk).
- 12.5 kHz tiles in an orbit: 494 KB, no room; the orbit's tune is live.
