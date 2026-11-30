# UQM -> Atari STE: stage 32 note (24 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage32.tgz` ("Stage 32" in Status and its own section).

## Done
1. **The lander's launch now shows.** The lander flying down to the planet (top window), and back up after take-off, was on screen for only 10 ms of the 2.7 s launch: each frame redrew the whole planet on the visible screen between erasing the lander and drawing it again. Now the planet is drawn once and kept aside, and each frame only puts back the lander's last spot and draws the next one.
   - The launch takes 1.4 s (the PC's: 1.3 s), with the lander on screen for 1.2 s of it.
2. **No more wrong colours after an orbit.** While in orbit, six of the 16 colours change to suit the planet. Anything drawn in the status panel during the orbit (the crew after a landing, the cargo, the date) was drawn with those colours, and once the normal colours came back they showed as green, cyan or brown. Leaving Luna's orbit, for example, the date box came back solid green with no text. Now, if the panel changed during the orbit, it is drawn again when the orbit ends.
   - **The Starmap opened from orbit** used the moon's colours too (an olive grid instead of the red one). It now has its usual colours, and the orbit's come back when you return to it.
   - Before and after: `eval/stage32_pens.png`.
3. **Much shorter wait at landing.** The surface the lander drives over takes about 10.5 s to make. Until now it was made only while you picked the landing site, so a quick pick meant about 10 s of waiting after the launch. It depends only on the planet, not on where you land, so it is now made from the moment the orbit menu appears, using the spare time and, while it is unfinished, about a quarter of the machine.
   - With an autoscan and a dispatch about 30 s after arriving, the wait at landing went from 10.4 s to about 2 s. After about 100 s in orbit it is gone.
   - The scans take the same time as before. While the surface is being made, the planet turns at the same speed but a little less smoothly (about 9 frames a second instead of 12), for roughly the first 40 s of the orbit.
4. **Six new test sessions**, all matching the PC original exactly: `t_lunaret` (Luna, then out of orbit), `t_smap` (the Starmap from a moon's orbit, then out of orbit), `t_ultron` (the Ultron's story in one session: shown broken to the Supox, given whole to the Utwig, then the group of Utwig ships met on the way out, with its conversation). Screenshots, PC above and STE below: `eval/stage32_ultron.png`.
   - Three story landings with guards on the way in: the Aqua Helix (Thraddash), the Shofixti maidens (VUX) and the Taalo protector (Orz, on a moon). Each fights the guards (won by cheat), lands and picks up the item.

## Checks
- All 57 sessions match the PC original exactly. There are no out-of-memory lines, and no frame lost its bottom border.
- Super Melee is unchanged: 36.4 fps, the same state hashes.

## For David
1. In Steem: land on a planet or moon and watch the top window. The lander should fly down to it, and back up after take-off. The wait before the surface appears should be much shorter, unless you dispatch straight after arriving. Tell me if the turning planet in the scan menu feels too choppy for those first seconds: an empty file `LSNOSLICE.TST` next to UQM.PRG uses only spare time (smoother, longer wait).
2. Leave a moon's orbit (Luna is a good one). The ship picture and the date box on the right should have their usual colours. Try the Starmap from orbit too.
3. From stage 31, if not done yet: the start-up, and pushing the repository from `UQM-M68K.bundle`.

## Open, in order
1. Orbit entry (about 3.0-3.5 s) and conversation start (about 1.65-1.85 s).
2. Hyperspace (about 17 fps): only fewer or smaller blits would help now.
3. The last battle (about 13.7 fps); more sessions: the shipyard's ship spin, Super Melee's team editor.

(Only UQM.PRG changed this stage; UQM.PAK is the same as stage 30's.)
