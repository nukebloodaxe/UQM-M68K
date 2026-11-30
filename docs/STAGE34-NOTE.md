# UQM -> Atari STE: stage 34 note (24 Nov 2026)

The full, current handoff is `HANDOFF.md` inside `uqm-ste-stage34.tgz` ("Stage 34" in Status and its own section).

**Copy UQM.PRG.** UQM.PAK and MUSIC.PAK are unchanged. **New: SURF.PAK**, sent as its own download (36.4 MB). Put it next to UQM.PRG.

## Your Steem findings
1. **The moonbase report's lowest line cut off.** Your screenshot shows Steem displaying about 227 of the game's 240 lines. The bottom ~13 rows of the opened bottom border are outside the window, and so are the lander icons in the right-hand panel. The report's last row, "(MORE)", sits in exactly those rows. To see the whole picture, give Steem more border (Options -> Display -> Borders: "Large" / "Very large"; the menu names may differ a little), or make the window fit your desktop.
2. **The "freeze".** After a skip the whole page is drawn at once, and the report waits for a *fresh* key press at "(MORE)". With "(MORE)" hidden, that looks exactly like a hang, and your next run went through. To check this I added a way to drive the report with real key presses through the emulator (your skip, then Return/Space per page), with the full MUSIC.PAK. Every page and the take-off run through, the sound has no gaps, and the bottom border opens every frame. If it ever stops for good, please send UQM.LOG: copy it before starting UQM again, because a new run overwrites it.

## Done
1. **SURF.PAK for you.** Built here from the original game (3646 worlds with gas giants, format SRF3). With it, every landable world's orbit entry is about 6 s shorter, and the lander's surface is ready at once (no work in the orbit's spare time).
2. **Orbit entry a little shorter.** The colour table for the orbit's own palette is now worked out only for the colours actually used (about 200 of 4096). That saves about 0.19 s at each orbit entry, and the pictures are identical.
3. **Test tools.** A moonbase session on the real clock where the script hands over to real key presses at the report (`rt_moonkey.txt` + `moonkey.sh`).

## Tried and dropped (measured, no gain)
- A pruned version of the full colour table: slower, because the planet's colours sit close to most colours.
- The dithering pair search in assembler: only 7% faster than the C, so it was reverted.
- Keeping gradient-font backings between draws: the status panel switches them on and off for every line, so nothing was kept.
- The status panel's ship picture: since stage 33 it is converted once per palette, about 0.03 s, not the 0.15 s the stage 33 note estimated.

## Checks
- 65 test sessions match the PC original exactly. The 66th, t_setup, has no PC counterpart, and its screenshot equals stage 33's. There are no out-of-memory lines, and the bottom border opened in every frame.
- Stage 33 and stage 34 screenshots are pixel-identical across 31 sessions: orbits (also with SURF.PAK), the lander, conversations, menus, hyperspace and Super Melee.
- Super Melee is unchanged: 36.4 fps, the same state hashes, and identical battle frames.
- The colour table's self-test reports 0 bad, both on demand and built whole.

## For David
1. Copy UQM.PRG and SURF.PAK, and give Steem more bottom border. Then land on Luna's moonbase again, skip the typing, and press Return at each "(MORE)".
2. Still open: the shipyard and the outfit screen's teal (stage 33), and the orbit menu while a surface is being made. With SURF.PAK, Luna's orbit no longer makes one.

## Open, in order
1. The planet's making with SURF.PAK, now about 3.0 s (was 3.2 s). The cost is spread across about a dozen assembler steps, each 0.1-0.3 s.
2. Each status panel redraw takes about 0.3 s: the fills 0.08 s, the flagship's gradient name 0.05 s, and font backings 0.025 s.
3. The last battle (about 13.7 fps) and hyperspace (about 17 fps).
