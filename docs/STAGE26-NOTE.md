# UQM -> Atari STE: stage 26 note (18 Nov 2026, morning)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage26.tgz` ("Stage 26" in Status and its own section).

## What stage 26 did
- **Super Melee's navy** (open item 5): the ship boxes, the team list and the frame shades were black. The PC's box colour (0,0,99) is an exact tie between black and the default blue, and the first pen won. Super Melee now has its own palette while the menu shows: the default one with the brown pen made navy (only a few icon pixels used brown). The default comes back before a battle loads, so battles are unchanged. Picture: `eval/stage26_melee_navy.png` (PC left, STE right). `NONAVY.TST` = as before.
- **Found on the way:** each palette change made a new palette version. After the Super Melee menu, the graphics converted at start-up were stale, and battles lost 0.5 fps. A palette seen before now gets its old version back, so the benchmark is at 36.4 fps again.
- **Two new sessions** (open item 3):
  - **t_races**: the Syreen starbase, then the Pkunk, Supox, Druuge and Zoq-Fot-Pik homeworlds (the Kohr-Ah are waiting at the Zoq-Fot-Pik's).
  - **t_races2**: the Utwig, Orz, Yehat, Thraddash, Mycon and VUX homeworlds.

  Both match the PC oracle exactly, with no out-of-memory lines. Real-time shots of all 11 conversations look right: `eval/stage26_races_rt.png` and `eval/stage26_races2_rt.png`.
- **Checks:** 25 sessions match the oracle exactly, and the melee benchmark gives the same state hashes as stage 25.
- **Small speed-ups**: gradient text (the flagship's name, the crew figure) is drawn a run of rows at a time, and the pack's path hash (used on every file open) is in assembler. Conversation start: 2.62 -> 2.60 s.
- **Looked at, not changed**: the orbit view's moons (open item 5). Their dark greens have no pen near them, so the dark half dithers to black (`eval/stage26_orbit_moons.png`, oracle above). Tuning the dither did not help. They need pens of the planet's own, which is a design question. Orbit entry was profiled again: light map 4.4 s, faults 3.2 s. What is left in the assembler is worth about 0.5 s.

## For David
1. Check in Steem: Super Melee's colours (the navy, the ship icons, then a battle's colours).
2. **Question:** should we have an optional pack of precomputed planet surfaces, like the speech packs? It would turn ~8 s of every landable world's orbit entry into a disk read, for tens of MB.
3. **Question:** should the orbit view get its own pens for the moons? Look at the picture first.
4. Still pending from stage 24: the Real Time lander default.

## Open, in order
1. Precomputed planet surfaces (if wanted), then the orbit view's pens.
2. Last battle (~13.7 fps, spread out), conversation starts (~2.2-2.6 s).
3. More sessions: the Shofixti and Chmmr story worlds, Devices in orbit, the shipyard spin.
