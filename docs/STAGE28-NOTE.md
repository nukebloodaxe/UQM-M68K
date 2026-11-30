# UQM -> Atari STE: stage 28 note (18 Nov 2026, evening)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage28.tgz` ("Stage 28" in Status and its own section).

## Done, in the order of the open list
1. **Orbit entry about 40% faster.** Times to the rotating planet (Hatari, 8 MHz):

   | world | stage 27 | stage 28 |
   |---|---|---|
   | gas giants (Jupiter, Saturn, Neptune) | 7.9-8.2 s | 4.5-4.7 s |
   | Jupiter's / Saturn's moon, with SURF.PAK | 6.8 / 7.6 s | 3.7 / 4.2 s |
   | the same moons, without SURF.PAK | 14.2 s | 11.0-11.2 s |

   The pictures are the same as stage 27, pixel for pixel. Most of the gain:
   - **The sphere's set-up.** Which map point each sphere pixel shows depends only on the planet's tilt. That part is now worked out on the PC by the same code, for every tilt the game uses, and stored in UQM.PAK (0.85 MB). Only the lighting is computed on the STE. A check mode runs both ways and compares them: all the same.
   - The orbit colours' lookup table (stage 27's 0.4 s) is now in assembler.
   - The surface pack's decoder is faster.
   - Several loops are in assembler, and some slow library multiplies and divides are gone.
2. **Conversation start about 0.2-0.3 s shorter:** Hayes 2.6 -> 2.3 s, the probe 2.2 -> 2.0 s. Two changes: the alien's animation list is read once, and the font glyphs are built straight from the pack.
3. **New test session `t_chmmr`, using a device in orbit.** It travels to Procyon and orbits the Chmmr world. From Manifest -> Devices it uses the Sun Device: the screen goes white, the Chmmr emerge and talk, then talk again at the next orbit. It matches the PC original exactly. The STE's orbit and Devices screens are in `eval/stage28_chmmr.png`, with the PC's above.

## Checks
- On the final build, all 26 sessions (the 25 earlier ones and t_chmmr) match the PC original exactly. There are no out-of-memory lines, and no frame lost its bottom border.
- A real-time look at Luna's orbit shows the same picture as stage 27.
- Super Melee is unchanged: 36.4 fps, the same state hashes.

## For David
1. **Copy the new UQM.PAK along with UQM.PRG.** It holds the sphere tables. An older UQM.PAK still works, but orbits are about 1 s slower.
2. In Steem, check:
   - a few orbit entries (a moon with and without SURF.PAK, a gas giant);
   - a conversation start.

## Open, in order
1. Orbit entry: what is left is the surface decoder (~1 s), the colour shading search (~0.5-1 s) and the lighting (~0.4 s).
2. Conversation start (~2.0-2.3 s): the alien's frames, the text tables, and the status panel's gauges.
3. Last battle (~13.7 fps).
4. More sessions: the Shofixti, the other devices, the shipyard spin.
