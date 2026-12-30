# UQM -> Atari STE: stage 96 note (30 Dec 2026)

**Copy UQM.PRG only** (UQM.PAK and MODULES.PAK are stage 92's).

## Fixed (David's reports on stage 95; all in the 200-line modes)
- **The shipyard was slow.** The moving power lines stopped the game ~0.3 s at
  every colour step, since stage 94. They are drawn the quick way again: 58.9 s
  -> 17.8 s for the same shopping trip, as fast as at 240 lines.
- **The modules' second line of text** is cleared before the next name.
- The same line no longer flashes with the picture, for modules and for ships.
- A short black dash under the price stayed on the panel after leaving.
