# Stage 98

## Status entry

- **Stage 98 (2 Jan 2027): DharkStar on 97, 50Hz 200: crackling with Modules,
  worse at 6 kHz, none with the Pack; the starbase menu's selector running by
  itself; a freeze at 6 kHz.** **UQM.PRG only.** Both faults made to happen here
  first, then fixed.

  1. **The crackle: found, ours, since stage 92.** 32 KB of every tile set
     (mktiles.py) read ahead were **never read**: asnd_music_ahead's loop polls
     the sound after each block; the poll (hold_bg) began the next block by
     itself; that read landed inside atari_pk_dread (ar_settle) and moved
     `mp_got` on, and the loop moved it on again - the block after was skipped.
     Its tiles were whatever that memory had held: in flight at 6 kHz an error
     of 46-53 against music of 10 (rms), 1 block in 4-5 of a 6 kHz set, 1 in 6-9
     of a 12.5 kHz one (so worse at 6 kHz); no reads ahead with the Pack.
     Only with own ACSI reads and no bands on display: never on Hatari's GEMDOS
     drive, where every suite runs. Now the read in flight lands before the
     sums. TILECHK.TST (every byte against GEMDOS's): 36,000 of 135,584 wrong
     -> 0, all sets. AHEADOLD.TST: the fault, to hear it.
  2. **The intro was mixed live** in both module settings (its tiles do not
     fit): the STE takes the nearest sample, and the tones that folds back
     stand 11-19 dB under the tune (tiles and the Pack: 30 and more). Now **a
     tune whose tiles do not fit is streamed from MUSIC.PAK**, if it is there
     (tile_pick's STREAM_IT, mod_in_pack); with Modules the 6 kHz tiles come after
     that too. Live mixing only without the pack. A talk's 12.5 kHz set may
     leave 300 KB free (was 340): the Ur-Quan's fits. CPU for music, st_dhark:
     Modules 17 -> 2 %, 6 kHz 14 -> 6 %. TILEOLD.TST: as before.
  3. **The selector: a mouse left in its port.** With the IKBD in joystick mode
     port 0 is reported as a stick - the mouse too: its contacts open and close
     as it turns and one or two may stay closed where it rests. One nudge = a
     direction held for ever, 11 steps a second (rt_sbmenu with HATARI_JOYRAW:
     just what he wrote). Now hw.s joy_port0: opposite contacts at once = a
     mouse, its directions do not count; port 0 is a stick only after a clean
     push (60 ms, back to the middle) or the fire button in the middle, 3 times
     if a mouse was there; at once if Setup gives a player the mouse port.
  4. **The keyboard could die, the stick as it last was.** Two ways: the ACIA
     with an overrun and an empty register was left alone (TOS's handler knows
     that case), so its line stayed low and the MFP never saw another edge; or
     an edge lost for any reason. Hatari is lenient with the first; with the
     second (ACIAEDGE.TST) the old handler's selector runs on after the stick is
     let go, for good - to a player in most other places "frozen". Now the overrun is
     read first; the VBL serves a line that stands low; the byte after an
     overrun is not taken for a key; a stick held half a second without a word
     is asked about ($16).
  5. **The freeze: not reproduced, not explained for certain.** 4 is a
     candidate. Ten sessions at 6 kHz on the model (false and missing end
     signals, a busy drive) all ended. **Control + Alt + Undo held for 4 s** now ends
     a hung game through the crash handler: UQM.LOG says where it was ("crash:
     ended by hand", and the text addresses on the stack, which every crash
     logs now).

## David's question: the CPU, the bus?
Tried first, as he asked: 97 at 6 kHz and with Modules on a 4 MHz CPU with the
DMA's bursts on the bus all the time (HATARI_CPU_DIV=2 HATARI_CPU_BURST=83,79,
~2 MHz left): the sound runs dry (6,600-9,900 starved fills) and every gap is
counted; his logs have 0. So not the CPU, and not the reads' traffic: what was
mixed was wrong. Seen once the DAC's own bytes were compared (HATARI_DMARAW)
with the pack, and the tile sets in memory with the file.

## For his log
"sound: tune N: K KB of tiles at R Hz, sum XXXXXXXX": tools/tilesum.py
MODULES.PAK UQM.LOG says if a set came whole off his disk. "no room for its
tiles - from the sound pack". "input: the ACIAs' line found low ... the mouse port:
N times two opposite contacts (a mouse)".

## Tools
- tools/autoplay/**tilechk.sh** PRG, **joytest.sh** PRG (rt_sbmenu.txt, mkjoy.py);
  autoplay: "real SECS" (the real controls and clock, each step of the
  starbase's selector noted), "hang".
- hatari-slow: joyraw.patch (HATARI_JOYRAW=file: both ports' contacts, two bytes
  a frame), dmaraw.patch (HATARI_DMARAW=file: every byte the DAC gets).
- tools/tilesum.py.
- Hooks: TILECHK, TILEOLD, AHEADOLD, NOSTKASK, ACIAOVR, ACIAEDGE.TST.

## Checks
- fullsuite.sh (against 97): **91 ok, 0 failed** - every session with Modules the
  same game state as 97 with the Pack, rt_battle in four settings, 29 tunes to
  their end in five. (Then one constant changed: the low-memory warning comes
  under 2.42 MB, was 2.5: a plain STE with a disk driver has 2.52.) On that final PRG:
- l200.sh: every session at 200 lines the same as at 240, but s08_autopilot, as
  always (STAGE-94).
- tilechk.sh, joytest.sh (new), quitchk.sh: ok.
- paths.sh, 97 / 98 at 240 lines: a talk's frame 39.9 / 39.7 ms (Pack), 38.2 / 38.4
  (Modules), 41.8 / 42.1 (6 kHz); late splits 2, 20, 13 / 1, 0, 0; borders lost 30, 22, 22 /
  30, 26, 28. The longest frame with Modules 625 -> 960 ms: the Ur-Quan's talk loads
  its 12.5 kHz set now.
- 4 MHz CPU and the drive's model, 6 kHz: starved fills 7154 -> 371, tile sets whole.
- Steem SSE 4.2.1, TOS 1.62, 50Hz 200, st_cmd at 6 kHz: 0 late of 235,310 (before the
  constant).
- Not run: a real STE; allships.sh (battles untouched).
- eval/stage98_crackle.wav: the same 14 s of flight at 6 kHz, 97 then 98, the DAC's
  bytes.

## Mistakes to keep in mind
- **A counter moved by a loop and by what the loop calls.** Let whatever is in
  flight land before reading it.
- **The suites' disk is not the tester's.** No session checked what own reads
  bring; stage 92 compared the DAC's bytes only where nothing was read ahead,
  stage 95 looked for gaps and clicks, not for wrong music.
- "With Modules, not with the Pack; worse at 6 kHz; no gaps in the log" had been
  enough to look at the data first.
- README.TXT told players since stage 56 to leave the mouse still: a known
  fault written down in place of a fix.

## Next
- DharkStar: Modules and 6 kHz again (the intro, a talk, flight); the starbase
  with the stick, the mouse in its port. If it freezes: Control + Alt + Undo held,
  UQM.LOG.
- STAGE-95 "Next" (SNDTEST) is settled: his machine plays cleanly.
