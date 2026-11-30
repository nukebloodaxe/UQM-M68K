# UQM -> Atari STE: stage 25 note (18 Nov 2026, night)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage25.tgz` ("Stage 25" in Status and its own section).

## What stage 25 did
- **Bug fixed (found by a new session): Super Melee team files.** GEMDOS 8.3 names turned "Balanced Team 1.mle" and "Balanced Team 2.mle" into the same BALANCED.MLE - the second save replaced the first - and the team just saved was not selected in the list. Now each team gets a unique short name (first 4 letters + a 4-digit hash, e.g. BALA43D1.MLE) and the list is sorted by team name as on the PC. Old files still load. `TEAMS24.TST` = old way.
- **Last battle**: 87.0 -> 83.3 ms a frame on the new benchmark (`tools/lbbench.sh`; real play ~73 ms, ~13.7 fps). Non-solid elements skipped faster in the collision scan, Untarget in assembler, the Sa-Matra parts' divides without libgcc, the crew-count redraw at a hit 98k -> 76k cycles. The rest is blitter-bound (the Sa-Matra's body is half the blit work and has no opaque core).
- **malloc** best-fit walk ~2x faster, same blocks chosen (heap figures identical). With memchr in assembler, a faster pack path hash and one-write log lines: **conversation start 2.91 -> 2.62 s** (Hayes), 2.40 -> 2.19 s (probe).
- **Orbit entry 0.5 s shorter** (sphere set-up: each quadrant's light terms once). Lander frame 58.2 -> 57.3 ms.
- **New sessions, all identical to the PC oracle**: t_teams (team save/load), t_saves (game save/load, several slots, named saves; save files byte-identical), t_genocide (the end by time: Kohr-Ah's last words, game over; new `cheat genocide`), b_lastbat (benchmark), rt_genocide (real-time shots).
- **Checks**: 22 sessions IDENTICAL on the STE and the oracle (s01-s16, t_victory, t_teams, t_saves, t_orbits, t_intro, t_comm), plus t_genocide and a re-run of s01-s08 + s16 on the shipped build; melee benchmark hashes unchanged on all five scenarios; shots pixel-identical to stage 24 (t_comm, t_orbits, t_lander).

## For David to check in Steem
Super Melee Save/Load with two similarly named teams; the game's save/load screens; a conversation start; an orbit entry. Still pending from stage 24: the Real Time lander default.

## Open, in order
1. Last battle: what remains is spread (body blit, pair scan, apost, DrawablesIntersect, asnd_vbl's C).
2. Conversation start: gradient-font names in the SIS frame (25k cycles a character), image decoding, string parsing.
3. More cheat sessions (story planets, Devices, Sa-Matra guard fleets, shipyard spin, team-name editing).
4. Orbit entry (light map 4.9 s, topography 2.7 s), lander frame, take-off.
5. Palette: Super Melee's navy boxes come out black; orbit-view moons; real hardware.
