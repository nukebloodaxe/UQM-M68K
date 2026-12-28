# UQM -> Atari STE: stage 93 note (28 Dec 2026)

**Copy UQM.PRG only.** UQM.PAK and MODULES.PAK are stage 92's (all three are
in the tar's `game/` folder).

## The battle that did not end
After a battle the game waits for the winner's victory tune to finish. With
Music = Modules the Vindicator's tune never did: the player stopped 2 bytes
before the end and waited for them for ever. Fixed, and the game no longer
waits longer than such a tune can last, whatever happens.

It is older than stage 92: 15 ships' victory tunes had it since modules came
in with stage 73. Stage 92's new music does not have it, but in that battle
memory was short and the tune played the old way.

## Why the tests missed it
The test sessions run on an artificial clock that answers "has the tune
ended?" by itself. There are now tests on the real clock: every tune played
to its end, and the Ilwrath battle won with the Vindicator. All tests run from
one command, `tools/autoplay/fullsuite.sh`.

## For DharkStar
Stage 92's three files, with this UQM.PRG in place of stage 92's.
