# Stage 87

## Status entry

- **Stage 87 (22 Dec 2026): Music = Modules around a talk.** David:
  "please continue with the next items" (stage 86's "Next").

  **What changed.**
  - **A module's file read ahead** (asnd_dma.c asnd_music_ahead, ar_who 5;
    asound.c atari_music_ahead): 64 KB a read, in the background, from
    just before a talk's panel is drawn (comm.c) and from a system's
    graphics on (solarsys.c); mod_start takes what is there and reads the
    rest. Its memory at the top of the largest block, only with 160 KB
    left beside it; given back first when memory runs out.
    NOMODAHEAD.TST: read at its start. (Pieces of 16 KB from LoadMusic's
    time on gained nothing: each needs a sound poll to start, and there is
    none for 0.1 s at a time while a screen is made.)
  - **The solar system shown before its module starts** (solarsys.c
    ste_mus_late): the tune was read and mixed (0.3-0.5 s) before anything
    was drawn. Not at a new game (it fades in with the tune), nor with
    Music = Pack. NOMODLATE.TST: before, as on the PC.
  - **0.8 s of a module mixed at its start outside talks** (was 0.5): a
    system's first frames poll late and the ring ran dry.

  **Results** (DharkStar's STE modelled, Modules, st_cmd; one run each):
  | | before | stage 87 |
  |---|---|---|
  | after a talk, to the picture | 2070 / 2045 ms | 1680 / 1635 ms |
  | after a talk, to control (without COMMTIME.TST) | 2340 / 2345 ms | 2230 / 2210 ms |
  | the tune's part of a talk's start, probe / Commander | 440 / 310 ms | 260 / 165 ms |
  | Commander: its start's three pauses | 1490 + 570 + 365 ms | 1545 + 425 + 350 ms |
  | starved fills (~10 ms gaps) in the run | 5 | 0 |

  "Before": stage 86, in the first row this build with both turned off. The
  probe's start as a whole: 3.6 -> 3.5 s, within a run's spread (~0.1 s).
  Music = Pack: nothing changed.

## Checked
- prgcmp.sh against stage 86's PRG: Pack - s01, s02, s03, s04, t_intro,
  t_menus, t_comm, t_races, t_ip, t_victory; Modules (FLAGS=MODS.TST) -
  s01, s03, s04, s06, t_ip, t_comm, t_races, t_sell: all IDENTICAL, every
  screenshot the same.
- DDCHK.TST with Modules: 266 background, 3 held and 375 pack reads equal
  GEMDOS's.
- Lost reads with Modules and Mod 6 kHz (every 130th, every 41st): 0
  starved fills. The module's own 64 KB read lost (t_ip, every ~271st):
  read again through GEMDOS, no gap.
- Steem SSE 4.2.1, TOS 1.62, both talks: 1 of 234,349 splits late, no
  border lost, 0 starved fills.
- (After these only a word in a log line changed; that build: t_ip and
  st_cmd run once more.)

## Looked at, not done
- **Lean splits (stage 85) for the title, menu and intro pictures**: their
  bands are ~8 lines (18-28 splits a frame); Timer B at /4 reaches 6. It
  needs a second prescaler (/10, 33 cycles a tick) and a hand-over to the
  border's switch. Held back until a real STE has shown the first kind to
  be steady (DharkStar's log: "bands: N frames with lean splits").
- "NOT opened 1 at VBL 276": the very first frame with the border on, as
  the start-up screen appears. In stage 86 too; harmless.
- A lost read of UQM.PAK while a system loads: its 2 s limit leaves the
  music dry for ~0.9 s (93 fills in stage 86, 91 now).

## Next
- DharkStar's logs of stages 84-87.
- The IP graphics' load: ~1.05 s of what is left after a talk with
  Modules, 0.57 s of it waiting for the disk (253 KB in 8 KB windows, many
  one after the other: a second window read while the first is parsed).
- The probe's first animation step: 64 KB of its frames, 0.14 s of disk.
- Then the pictures' lean splits, above.
