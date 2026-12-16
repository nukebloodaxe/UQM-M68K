# Stage 66

## Status entry

- **Stage 66 (17 Dec 2026): DharkStar's stage 65 log, and his hardware.**
  - **His hardware:** an **SD4ST+ Mini** (an SD card behind the STE's
    ACSI port) with **Pera Putnik's ACSI driver V1.10m**.
  - **What stage 65 fixed:** late band splits fell from 2299 to 1374.
    The menus are clean: marks 1-13 have 0-38 late where stage 64 had
    hundreds. 29 367 splits fired a line early.
  - **What's left:** the Ur-Quan conversation, with speech streaming,
    still had 1321 late of 27 491, up to 24 lines late. The sound
    starved 1311 times (58 in stage 64). Three music reads never ended:
    "no end", after 8 s this time. Two of them were at sectors that also
    failed in stage 64 (11641993).
  - **What the late splits interrupted** (stage 65 map, text base
    $1B1EC), all at IPL 3 unless noted:
    - adisk_poll;
    - memcpy's copy256 / less256;
    - NativeGetTimeCounter, ProcessCommAnimations,
      UpdateAnimations, UpdateInputState, TFB_ProcessEvents,
      `__divsi3`;
    - `timer_c`+$18 at IPL 5 (right where it lowers to $2500), then
      TOS's ROM ($E0B664, $E0A1C0, $E28C8C, $E04472) at IPL 5;
    - often the same PC many times in a row - a wait loop.

  Nothing held the mask, the code ran with Timer B allowed, and yet the
  splits came up to 24 lines late. The DMA's bus bursts can't do that.
  Another IPL 6 handler that runs long can. The best candidate is a
  driver that takes the drive's INT (MFP GPIP 5, the FDC/HDC channel)
  by interrupt. Its handler would run on every INT, including those of
  the game's own commands (one per command byte, one at the end). If it
  also answers the INT (reads the status), it would explain the reads
  that never end too.

  **Now:**
  - The MFP's FDC/HDC interrupt is switched off for each own command and
    back on at its end. Disabling a channel clears its pending bit, so
    the driver never sees our commands.
  - The read timeout is back to 2 s: no read that missed 2 s ended by
    8 s, and the music starved meanwhile.
  - UQM.LOG lists the MFP's interrupts at the start, so his next log
    says whether the theory holds.

### How it works
- **adisk.s `adisk_start`**, after flock:
  - If IERB bit 7 ($FFFA09: channel 7, FDC/HDC, vector VR+$1C = $11C)
    is set, note it in `ad_ierb`, clear it, and count `adisk_gpoff`.
  - `.end` (a command byte unanswered) and `adisk_poll`'s `.off` (every
    end: success, error, timeout) set it again.
  - The trap guards already keep the driver's own calls out while a
    command runs; with the interrupt off, the driver sees none of the
    INTs.
- **adisk.s**: the end timeout is 400 ticks (2 s) again. Stage 65's DMA
  reset after a timeout and three strikes per stream stay.
- **amain.c `atari_mfp_log`** (at "start", after the cookies), through
  Supexec:
  - "mfp: AER xx VR xx; enabled: NAME vector (ROM / the game / below
    the game / above the game) [masked] ..." for every enabled MFP
    channel. "Below the game" is a resident driver's RAM.
  - "mfp: etv_timer xxxxxx; VBL queue (n slots): ...": the timer and
    VBL hooks, where a driver's periodic code (a media check) would sit.

### UQM.LOG
- the two "mfp:" lines at the start.
- In Hatari (TOS 1.62, no driver): RX/TX and GPIP2 in ROM, Timer B /
  Timer C / ACIA the game's, no GPIP5 - the disable path does nothing
  there.

## Checks
- ACSITEST + DDCHK + SLOWACSI (8 KB-sector READ(10) image), st_cmd: 1189
  own reads, 0 errors, DDCHK 367 + 753, 0 differ, 263 224 splits 0 late,
  border early 0.
- s03_starbase: DUMPS and the 11 shots identical.
- Not testable here: a driver with a GPIP5 handler (Hatari's TOS has
  none; ICD 6.5.5 in stage 62 polled).

## Next
- DharkStar, stage 66: the "mfp:" lines first. Is GPIP5 (FDC/HDC)
  enabled with a vector "below the game"? Is etv_timer or the VBL queue
  pointing below the game?
  - If yes, the late splits in the conversation (1321) and the "no end"
    reads should be gone.
  - If GPIP5 is off, the other enabled channels and hooks in those lines
    are next. Timer D, or the driver's etv_timer (a periodic SD-card
    check touching the DMA chip while our read runs, flock or not)
    would also explain "no end".
- The music's starved fills (1311): the reads that never ended, and
  speech + music reads waiting on each other (one DMA chip). Check again
  with stage 66.
