# UQM -> Atari STE: stage 59b note (14 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. Nothing else changed
since stage 59.

## The crash
David turned Positional Sound Effects back on (6258 Hz stereo packs) and
left Setup. The game stopped with an address error in the positional
mixer. The Setup menu's click was still playing, stored for the other
mixer, when the effects switched format, and the positional mixer read
it as pan-table offsets. One of them was odd.

Now every playing effect is stopped before the format changes, and each
effect remembers which format its data is in. An effect that couldn't
be read again is converted, and one in the wrong format is never mixed
(UQM.LOG says so). A test that flips the option every 7th effect during
a battle crashed the old build after 13 effects. Stage 59b ran through
it with no warnings.

With stage 59 on a stereo pack the switch doesn't happen at all (effects
stay left and right alike) unless POSITNL.TST is there. With the test
build you had, it did.
