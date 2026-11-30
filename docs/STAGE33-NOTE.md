# UQM -> Atari STE: stage 33 note (24 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage33.tgz` ("Stage 33" in Status and its own section).

**Copy both UQM.PRG and UQM.PAK this time** (the pack has new alien bundles). SURF.PAK is unchanged.

## Done
1. **Conversations start sooner.** Hayes at the starbase took 1.85 s before the first frame, now about 1.47 s. The probe takes 1.38 s, down from 1.64 s. Each alien's 50-170 animation frames now come from one bundle per alien, where the 768-byte palette is stored only when it changes. Each frame is read straight from the pack, with no file lookup, no buffer and no palette compare.
2. **Orbits start sooner.**
   - The part before the planet is made went from 1.5 s to 0.75 s. Three changes: the "entering orbit" panel is stored ready-converted in the pack; pictures in the main window are drawn by a faster routine (the window starts 7 pixels into a 16-pixel group, so they were all going through the slow shifted path); and the lander's graphics and sounds (about 0.6 s) now load at the first landing in a system instead of its first orbit.
   - The planet map at the bottom went from 0.95 s to 0.56 s. The dithering is now done inside the conversion to the ST's screen format, and the colour pairs are worked out only once per palette.
   - Making the planet itself still takes about 3.3 s. That part is all assembler already, spread over a dozen steps.
3. **Entering a solar system:** the star background's 280 small stars are drawn straight into their picture, which halves the cost of each star.
4. **Big rectangle fills are about 40% faster** (the status panel, screen clears). malloc's search is in assembler too and picks exactly the same blocks.
5. **The shipyard and the outfit screen have their teal.** On the PC the hangar bays and the ship's hull are teal; on the STE they were black or grey. Each screen now gets its own palette (the default one with one pen made teal), and the normal palette comes back when you leave. Before and after: `eval/stage33_yardpal.png`.
6. **Two new test sessions:**
   - `t_teamedit` tests Super Melee's team name editor: typing, delete, backspace, accepting, a cancelled edit, then saving under the new name and loading it into the other team.
   - `t_spin` covers the shipyard's ship spin. The game files have no spin animations, so this is just the fade out and back in.
   - To type text, the autoplay scripts have a new `type` command.

## Checks
- The sessions match the PC original exactly: the 41 run on the mid-stage build plus the rest on the final build (details in HANDOFF "Stage 33"). There are no out-of-memory lines, and no frame lost its bottom border.
- The new routines check themselves in dev runs: opaque shifted blit 0 bad, fill 0 bad. Shots are pixel-identical to before, except the shipyard and outfit, which changed on purpose.

## For David
1. In Steem, with the new UQM.PAK: hail someone, enter an orbit, and land. The lander's graphics now load at the landing, which adds about 0.6 s there.
2. Visit the shipyard and the outfit screen and check the teal. Then leave to the starbase menu and check that its colours are normal.
3. Still open from stage 32: the orbit menu while the landing surface is being made.

## Open, in order
1. Making the planet (about 3.3 s). The status panel redraw (about 0.3 s at each conversation, orbit and system entry): its ship picture is converted to screen format again every time, and fixing that would save about 0.15 s.
2. The last battle (about 13.7 fps). Hyperspace (about 17 fps): its stars are already on the fast path.
3. More sessions.
