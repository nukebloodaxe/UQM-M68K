# UQM -> Atari STE: stage 27 note (18 Nov 2026, afternoon)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage27.tgz` ("Stage 27" in Status and its own section).

## Your three answers, done
1. **Lander speed: Smooth by default.** Setup's main page now has its own **Lander Speed** option (Smooth / Real Time), next to Battle Speed. It used to follow Battle Speed. Saved in UQM.CFG.
2. **Optional planet-surface pack, `SURF.PAK`** (31 MB). It holds all 3113 worlds whose surface the game generates: every star system's planets and moons. Put it next to UQM.PRG, or write its full path in a one-line `SURF.LOC`. With the pack, a landable world's orbit entry skips the faults, craters and light map:
   - Saturn's moon: 13.1 s -> 6.8 s to the rotating planet (Hatari, 8 MHz).
   - Jupiter's moon: 13.1 s -> 7.6 s.

   The result is bit-exact: a check mode builds each world both ways, and they matched on every pack world visited. Without the pack, the game behaves as before. The pack is built on the PC by `tools/mksurf.py`, from a new dump made by the PC oracle (recipe in the handoff). The pack is not in the tar: it is 31 MB and rebuilds in under a minute.
3. **Moon colours.** In orbit, six pens (green, dark green, light blue, cyan, brown, dark red) now move to the planet's own colours. Black, white, the greys, red, orange, yellow and the top bar's blue and magenta stay as they are. Whatever else uses the six pens takes on the planet's tint while you orbit; for example, the date box turns the planet's colour, which is your "illuminates the view" idea. Leaving orbit brings the normal colours back.

   The night side is also lifted a little. With 16 pens and a dither it had gone black where the PC shows a dim shade. The moons now show their whole disc. Pictures:
   - `eval/stage27_orbit_pens.png`: PC above, STE below; Jupiter, its moon, Saturn, its moon and Neptune.
   - `eval/stage27_moons_zoom.png`: the two moons, enlarged.
   - Compare with stage 26's `eval/stage26_orbit_moons.png`.

   The cost is about 1.2 s more per orbit entry (gas giants 6.8 -> 8.0 s). With the pack, moons and other landable worlds are still about 5 s faster overall.

## Checks
- All 25 sessions match the PC oracle exactly, with no out-of-memory lines.
- The orbit-heavy sessions were run again on the final build in check mode. They match, and every pack world gave "same".
- The Super Melee benchmark is unchanged from stage 26 (36.4 fps, same state hashes).

## For David
1. Check in Steem:
   - a few orbits: moons, gas giants, a red world, and the panel's tint;
   - the lander with Lander Speed set each way;
   - with `SURF.PAK`, an orbit of a moon (Luna, or a Jupiter moon).
2. Neptune's violet still has no pen: it shows blue. A seventh free pen could fix that if you'd like.

## Open, in order
1. The orbit pens' 1.2 s: the fit and colour table in assembler, or stored in SURF.PAK.
2. Last battle (~13.7 fps), conversation starts (~2.2-2.6 s).
3. More sessions: the Shofixti and Chmmr story worlds, Devices in orbit, the shipyard spin.
