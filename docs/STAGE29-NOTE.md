# UQM -> Atari STE: stage 29 note (18 Nov 2026, night)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage29.tgz` ("Stage 29" in Status and its own section).

## Done, in the order of the open list
1. **Orbit entry faster again.** Times to the rotating planet (Hatari, 8 MHz, with SURF.PAK):

   | world | stage 28 | stage 29 |
   |---|---|---|
   | gas giants (Jupiter, Saturn, Neptune) | 4.5-4.7 s | 3.3-3.5 s |
   | Jupiter's / Saturn's moon | 3.7 / 4.2 s | 3.2 / 3.5 s |
   | new session's 4 gas giants | 4.6-4.8 s | 3.5-3.6 s |
   | new session's 4 solid worlds | 3.6-4.0 s | 3.0-3.5 s |

   The pictures are the same as stage 28, pixel for pixel. What did it:
   - **A new SURF.PAK format (SRF3).** It decodes 2-4 map points per table lookup instead of one, so a world's two maps decode in about half the time.
   - **Gas giants are now in SURF.PAK too.** Their bands come from the pack, and only the dither is computed on the STE. That saves about 1 s per gas giant.
   - The colour shading, the sphere's lighting and the map dither are now in assembler. The dither also speeds up worlds without the pack.
2. **Conversations start sooner:** Hayes 2.3 -> 1.85 s, the probe 2.0 -> 1.65 s. The conversation text is now stored pre-parsed in UQM.PAK, and the alien's frames load with one lookup each instead of two.
3. **Coming back from a conversation to the solar system is quicker: 2.6 -> 1.95 s.** The system's starfield is kept from the last visit instead of being drawn again from 280 small stamps. The planet graphics also now load as one bundle.
4. **New test session `t_worlds`.** It orbits 8 generated worlds in two star systems (4 gas giants and 4 solid worlds), with a picture and a game-state dump at each. The PC (above) and STE (below) pictures are in `eval/stage29_worlds.png`.

## Checks
- On the final build, all 27 sessions (the 26 earlier ones and t_worlds) match the PC original exactly. There are no out-of-memory lines, and no frame lost its bottom border.
- Check modes compared each new routine with the old one: the surface pack (terrain, random state, light map, and the gas giants), the decode tables, the shading tables, the sphere tables and the star cache. All the same.
- Super Melee is unchanged: 36.4 fps, the same state hashes.

## For David
1. **Copy the new UQM.PAK along with UQM.PRG.** It holds the parsed conversations and the planet bundle. An older UQM.PAK still works, just slower.
2. **SURF.PAK: rebuild it for the gas giants (36.4 MB).** The steps are in the handoff: rebuild the oracle, run `surfdump`, then `mksurf.py`. Your old SURF.PAK still works; gas giants are then generated as before.
3. In Steem, check:
   - a gas giant and a moon orbit;
   - a conversation, and the return to the solar system after it.

## Open, in order
1. Orbit entry (~3.0-3.5 s): what is left is the shading search (~0.5-0.75 s), the palette fit (~0.3-0.4 s), the dither's random numbers (~0.3 s) and some smaller loops (~0.2 s each).
2. Conversation start (~1.65-1.85 s) and the return to the solar system (~1.95 s): the status panel, memory allocation, the band scan and the orbit ellipses.
3. Last battle (~13.7 fps).
4. More sessions: the Shofixti and the other devices.
