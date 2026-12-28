# UQM -> Atari STE: stage 94 note (28 Dec 2026)

**Copy UQM.PRG only.** UQM.PAK and MODULES.PAK are stage 92's (all three are
in the tar's `game/` folder).

## The 320 x 200 layout
Setup -> Atari STE Options -> Display -> **50Hz 200** or **60Hz 200** (or hold
Alternate while the game starts). Every screen now fits in 200 lines; until
now those two choices cut 40 lines off each. You can change it at any time
from the main menu, and saved games work both ways.

`docs/LAYOUT-200.md` has the plan, screen by screen: where the spare lines
were and what was done.

What a player notices at 200 lines:
- a battle zooms out a little earlier, so both ships stay in view;
- a conversation shows six lines of answers at a time, then scrolls;
- the save and load screens list three games a page;
- the Starmap's cursor moves a little further per step up or down.

The 240-line choices look exactly as before, and are still the default.

## Worth a look in Steem
A conversation with long answers, the outfit and shipyard, an orbit and a
landing, and a Super Melee with the ships far apart.

## For DharkStar and DarkLord
Try 50Hz 200 / 60Hz 200 first: no rate switching at all, and nothing cut off.
