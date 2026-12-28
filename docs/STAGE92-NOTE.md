# UQM -> Atari STE: stage 92 note (28 Dec 2026)

**Copy three files this time: UQM.PRG, UQM.PAK and MODULES.PAK** (the tar's
`game/` folder). MODULES.PAK is now 21 MB.

## The modules
The STE used to work out the music from the module while the game ran: 12 to
32 % of its time. Now the PC does that work beforehand. Each tune is cut into
finished pieces of sound, equal pieces are kept only once, and the STE just
adds up to four of them: **1 to 3 %**. It also sounds closer to the original
than before.

It costs space, not saves it: 2.4 -> 21 MB, still a third of MUSIC.PAK. When
memory is short a tune plays at 6 kHz or the old way; in orbit that is usual.

## The flicker: it was not the music
Nearly all the wrong colours in DharkStar's logs, with all three settings,
came from somewhere else. While the title picture is shown the game loads 176
small files from all over UQM.PAK, about 150 trips across the disk under the
picture. They now lie side by side and are read in one go before the picture
appears.

On the model of his STE, stage 91 -> 92, same session:

| | Pack | Modules | Modules 6 kHz |
|---|---|---|---|
| late colour changes | ~730 -> ~180 | ~550 -> ~105 | ~690 -> ~130 |
| bottom border lost (frames) | ~38 -> ~20 | ~28 -> ~20 | ~33 -> ~20 |
| one picture in a conversation | 41 -> 39 ms | 69 -> 37 ms | 56 -> 37 ms |

(The border line was corrected with stage 93: more runs gave more.)

His own machine had about 2700 late colours where the model had 700, so the
real figures will differ.

## Also fixed
- With Modules, stage 91 crashed in the ending and showed black ground when
  landing on the Moon. Memory; both right now.
- The failed read behind the gaps in his logs: the drive's "finished" signal
  seems to come too early now and then. The game no longer believes it, and
  if a read does fail it asks the drive again before anything is written.
  That fits his logs; only his machine can prove it.

## Half-rate music
You already had it: the 6258 Hz packs. With "Pack" the mono set halves the
music's disk reading and takes a conversation's picture to 36 ms. All packs in
the folder must be of the same kind.

## Not solved
- Some late colours remain in conversations (~50-150 a session).
- A real STE has not run it yet.

## For DharkStar
1. The three runs as before, and Pack once more with the 6258 Hz mono packs.
2. With Modules, a landing on the Moon if he gets that far.
3. The logs, please, leaving the game through its menu.
