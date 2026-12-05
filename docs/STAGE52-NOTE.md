# UQM -> Atari STE: stage 52 note (5 Dec 2026)

Stage 52's full record is `docs/stages/STAGE-52.md` inside `uqm-ste-stage52.tgz`.

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK and SURF.PAK are unchanged.

## Your two findings
- **Hayes' mineral sale: the cargo window's colours.** The comm screen
  gets its colours from a palette change every 4 lines, and each band
  keeps only the pens that were in use beside the alien when the screen
  opened. The cargo window appears later, so on those lines its pens
  showed the alien's colours. Now, when the cargo window opens, each band
  also keeps the cargo window's own colours (background, amounts,
  selection), and as many of the icons' pens as still leave the alien at
  least 8 colours. Hayes is redrawn for the new pens, and the few icon
  pixels left over take the nearest colour that is kept. The sale starts
  about 1.4 s later than before (Hayes is redrawn first). A key press
  still ends the sale at once, as on the PC. The Melnorme's sales use the
  same window and get the same fix.
- **Earth's long pause.** On the real clock, from arriving at Earth to
  its first orbit frame went from **18.7 s to 5.9 s**. Earth is unlike
  other worlds: its map is a fixed picture, and it is shielded. Three
  things made it slow:
  - The shield's glow was worked out in floating point, which the 68000
    has no hardware for (about 5 s). It now uses whole-number arithmetic
    and gives exactly the same picture.
  - The glow's picture was then stored a pixel at a time (about 1.4 s).
    It is now stored 16 pixels at a time.
  - Earth's light map and colour choices were never in the offline
    tables, which skipped it because its map is a fixed picture (about
    7 s). They are now made in advance and stored in UQM.PAK. The game
    checks them against Earth's map before using them.

## Also
- Screenshots of comm screens can now show the colour bands as the STE
  does. That is how the Hayes fix was checked: until now our shots
  showed the alien in the plain palette.
- The game keeps 4 KB less memory back from TOS at start (60 KB instead
  of 64) so that the new code didn't cost 8 KB of game memory. TOS still
  keeps over 52 KB free.

## Worth a look in Steem
- Sell minerals to Hayes: the cargo window should be in its own colours,
  with Hayes looking as before beside it.
- Go into Earth's orbit: about 5 s now.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk: the "disk:", "border:" and "bands:"
  lines in UQM.LOG, and how a conversation start, an orbit entry and
  arriving in a system feel.

## The repository
`UQM-M68K-stage52.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 51's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and
push from GitHub Desktop. If you've committed anything yourself on top of
stage 51, copy everything except `.git` over your clone instead, then
commit and push as usual.
