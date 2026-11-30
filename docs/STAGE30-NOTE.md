# UQM -> Atari STE: stage 30 note (18 Nov 2026, late night)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage30.tgz` ("Stage 30" in Status and its own section).

## Done
1. **The publishing sigil.** At start-up, before UQM's own splash, your spinning sigil turns above "Nuke Bloodaxe M68K Ports", written in UQM's subtitle font (slides.fon, the font of the intro slideshow's subtitles). The text fades in the way those subtitles do, from black to blue to white.
   - The logo uses a ramp of 14 gold shades. It turns once every 1.2 s, with a new frame every VBL. After about 4.6 s it fades out.
   - It plays while the kernel loads, so start-up is only about 1.5 s longer: the kernel is loaded at 6.1 s instead of 4.8 s, and the sigil is gone at about 6.2 s.
   - It runs once. Its data (388 KB, in UQM.PAK) is freed afterwards, and memory after it is exactly as it would be without it: Super Melee's menu has the same 917 KB free either way.
   - It is skipped when a test file (`*.TST`) or `AUTOPLAY.TXT` is next to UQM.PRG. `NOSIGIL.TST` turns it off for normal runs too.
   - Hatari screenshots of it: `eval/stage30_sigil.png`.
2. **Four new test sessions, all matching the PC original exactly:**
   - `t_relics`: the Androsynth ruins (lander and discovery report), then the Orz meet you on the way out: their conversation, a battle won by cheat, and a second Orz group.
   - `t_burv`: the Burvixese world's report.
   - `t_shofixti`: Tanaka's conversation and battle.
   - `t_devices`: every device on board by cheat, the Devices list paged through, and the Rosy Sphere used on the broken Ultron. The PC and STE device panels are side by side in `eval/stage30_devices.png`.
3. **Small speed-ups:**
   - Solar-system view changes now take under 1 s; they were 1.0-1.2 s. The orbit ellipses are drawn several points per call instead of one.
   - The return from a conversation to IP flight is a little shorter.
   - The comm screen's band scan now only looks at the columns outside the alien's window.

## Checks
- On the final build, all 31 sessions (the 27 earlier ones and the 4 new ones) match the PC original exactly. There are no out-of-memory lines, and no frame lost its bottom border.
- Super Melee is unchanged: 36.4 fps, the same state hashes.

## For David
1. **Copy the new UQM.PAK along with UQM.PRG.** It holds the sigil. An older UQM.PAK still works, but it starts without the sigil.
2. In Steem, check:
   - the sigil at start-up: a smooth spin, no tearing, the text going from blue to white, then UQM's splash;
   - a conversation and an orbit, as before.

## Open, in order
1. Hyperspace runs at about 17 fps (the game still keeps its true speed). I tried the battle's faster star layers there: the pictures were identical, but there was no gain, because nearly every hyperspace star is in view. What is left is mostly the BLiTTER drawing the star sprites.
2. Orbit entry (about 3.0-3.5 s) and conversation start (about 1.65-1.85 s): what is left is spread over many small costs.
3. Last battle (about 13.7 fps).
4. More sessions: the Ultron story with the Utwig and Supox, the Talking Pet at the Umgah, the Syreen vault.
