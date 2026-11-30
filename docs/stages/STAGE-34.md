# Stage 34

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 34 (24 Nov 2026, evening): David's moonbase findings explained;
  SURF.PAK shipped; orbit entry ~0.19 s shorter.**
  1. **David (Steem, after stage 33): "a bug on the moon which froze the
     session when retrieving the moonbase. Plus the text for the moonbase
     discovery is being cut off on the lowest line"** ("I tried to skip,
     but it froze"; the next run did not). His screenshot: Steem's window
     shows ~227 of the 240 lines - the bottom ~13 rows of the opened
     border (the report's "(MORE)" row, the lander icons at the panel's
     foot) are outside it. After a skip the page is drawn at once and
     MakeReport waits for a *new* press at "(MORE)" - invisible there,
     so it looks hung. Not reproduced as a hang in Hatari: t_report /
     rt_moonbase (real clock), and **real key presses** through Hatari's
     fifo after autoplay hands over at the report (new `land ... 0
     release`, `rt_moonkey.txt` + `moonkey.sh`; Return during the
     typing, Return/Space per page; also with the full MUSIC.PAK): all
     pages, the take-off, orbit; sound 0 starved, border 0 late. His
     UQM.LOG ended at the orbit entry (t 162 s) with no lander lines:
     most likely copied from the second run while it was still going.
     Advice given: Steem Options -> Display -> Borders larger.
  2. **SURF.PAK built and shipped** (oracle surfdump + mksurf: 3646
     worlds, 533 gas giants, SRF3, 36394876 bytes, md5
     cbc816c665cc680dcc8073b9a0d216b6): David had none (it needs the
     oracle). A landable world's orbit entry ~6 s shorter. (Stage 35:
     the lander's own surface is still made in the orbit's spare time -
     "does not run" here was wrong.)
  3. **The orbit palette's LUT on demand** (agfx.c `atari_lut_fill`,
     `lutv`, `atari_lut_complete`; aplan.s ap_shade_row's search):
     build_lut_free (the orbit's six free pens, also the shipyard /
     outfit / melee palettes) filled all 4096 entries (alut_free, ~1.75M
     cycles); now 0xff and an entry is made at its first use - ~200 at an
     orbit entry (2k cycles each in C). Readers that do not check
     (apoints via atari_points_prepare, the self-tests) complete it
     first. Jupiter's moon with SURF.PAK (vtime profile,
     GeneratePlanetSurface): 25.51M -> 24.03M cycles (3.19 -> 3.00 s).
     LUTLAZY0.TST: all at once. LUTCHK: 0 bad both ways.
  4. Tried and dropped (measured): a pruned alut_free (U = the fixed
     pens' worst cost over b; free pens above it skipped) - 1.92M v
     1.75M, the planet's pens are near most colours; ap_pair_t in
     assembler (ap_shade_row's loop as a function) - 12.7k v 13.7k a
     colour, exact, reverted as not worth the code; keeping image-pattern
     font backings (FixContextFontEffect) - never hit: the status panel
     switches each context between effect and solid every line.
  5. Profiles: the status panel's ship picture is converted once per
     palette (~0.03 s), not each time (stage 33's 0.15 s guess); the SIS
     frame at Hayes 2.37M (afill 0.68M in 50 fills, DrawFlagshipName
     0.37M - the gradient glyphs ~20k each, FixContextFontEffect 0.2M);
     hyperspace ~570k a frame under autoplay (its own ~52k included):
     astamp_core 84k, abatch 43k, ClearDrawable 84k, arena_erase 63k
     (acopy_rects 41k), MoveGalaxy 67k (star_project 31k), apoints 30k,
     memo replay ~60k.
  6. Checks: see "Stage 34".

## Next (written after this stage)

- **Next (after stage 34).** David: copy UQM.PRG and SURF.PAK, more
  border in Steem, Luna's moonbase again (skip, then Return at each
  "(MORE)"); the shipyard / outfit teal (stage 33). Then: the planet's
  making (~3.0 s with the pack); the SIS frame (~0.3 s: fills, the
  gradient name, the backings - each ~0.025-0.08 s); the last battle;
  hyperspace.

## Details: Stage 34 (the moonbase report in Steem, SURF.PAK, the orbit LUT on demand)
- **Steem's display**: David's Steem window showed ~227 of the 240 lines
  (the bottom border's last ~13 rows off). Anything drawn at y >= ~227 is
  unseen there: the discovery report's "(MORE)" row (MakeReport's last
  cell row), the lander icons, the scan map's foot. A report page then
  looks hung (it waits for a new press). Not a game fault; worth a line
  in the README for players (show the full overscan).
- **autoplay `land KIND N MAX 0 release`** (STE build only; the oracle
  needs none): at the lander's first modal wait the script ends (ap_in
  closed, controls all up once) and the real controls take over.
  `tools/autoplay/rt_moonkey.txt` (s01's first Luna landing straight to
  the moonbase, real clock) + `tools/autoplay/moonkey.sh OUT PLAN`
  (waits for "controls released" in DUMPS.TXT, fast-forward off, then the
  plan: `key SC [hold]`, `wait S`, `shot NAME`, `reg`;
  `moonkey_plan.txt` = Return 1 s into the typing, Return per page,
  shots). GAME= another folder (e.g. with the full MUSIC.PAK).
- **LUT on demand** (agfx.c): `lut_lazy` is set by build_lut_free (the
  default-or-six-free-pens palettes: orbit, shipyard, outfit, melee) after
  `memset (lut, 0xff)`; cleared by the default palette's memcpy,
  build_lut_near_default and build_lut. `lutv (n)` = lut[n] or
  `atari_lut_fill (n)` (alut_free's choice for one colour: the first best
  of 7, 8, 10, 11, 13, 15, then the fixed pen def_lut_fix[n], the lower
  pen on a tie). pen (), disp_nearest, atari_pen_of and the point draw
  use lutv; ap_shade_row's search (aplan.s) tests the byte and calls
  atari_lut_fill (d0-d1/a0-a1 saved); `atari_lut_complete` (alut_free
  over the whole table) before apoints (atari_points_prepare) and in the
  free-pens self-test's even rounds. `atari_lut_fills` counts the
  entries made. LUTLAZY0.TST: stage 28's whole table.
- **SURF.PAK** rebuilt here: `build-oracle.sh` (apt: libsdl2-dev
  libvorbis-dev libogg-dev zlib1g-dev; ~6 min), content zip linked into
  /home/claude/oracle/content/packages, `oracle.sh surfdump.txt` (25 s),
  `mksurf.py` (16 s).
- **Tools**: tools/profx.sh has `D=/home/claude/uqm-ste/tools` - a fresh
  unpack elsewhere needs a symlink (`ln -s <dir>/uqm-ste
  /home/claude/uqm-ste`). profx's START and OFF must be different
  addresses (one breakpoint per address). `/home/claude/pairrun.sh`-style
  checks (a session with two PRGs, dumps diffed, shots by shotcmp.py)
  are the quick test for pixel-only changes; frzcmp's "whole screen
  diff" in the status panel is the captains' random names (hplay timing),
  the arena is the measure.
- **Checks** (final build = commit c769a4d's PRG): **65 sessions
  IDENTICAL to the oracle** (every session but b_lastbat, a benchmark, and
  t_setup - STE-only, its shot equal to stage 33's), border "switch 50-50,
  0 late" and no "out of memory" in every run. Stage 33 PRG v stage 34
  PRG, dumps and shots: 31 sessions (t_orbits, t_worlds, s01-s03, t_lunaret,
  t_smap, t_relics, t_races, t_races2, t_report, t_lander, t_comm, t_ip,
  t_hyper, t_chmmr, t_intro, t_menus, t_menus2, t_land_egg0, t_hw_vux,
  t_shofixti, t_devices, t_ultron, t_vault, t_edge, t_teamedit, t_teams,
  t_saves, t_setup, t_spin) 0 shots differ; t_orbits and t_worlds with
  SURF.PAK too. Melee: dbench 36.4 fps, hashes 14 e5a1c0da, 14 d3f27555,
  14 d56ac72e (SEED2 8 c3f6f7b3 / 14 9bf2146d / 8 2123aa59, SEED3 12
  7e18dc49 / 9 8f901532 / 12 ebb8f105 - both as stage 33's); frzcmp arena
  identical. LUTCHK: near-default, free-pens (on demand and whole), full:
  0 bad.
