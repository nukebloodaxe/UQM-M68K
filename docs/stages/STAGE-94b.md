# Stage 94b

## Status entry

- **Stage 94b (28 Dec 2026): every talk's text checked, and the intro's line.**
  David, stage 94 at 50Hz 200 in Steem: the Ilwrath's subtitles cut through
  the middle of a line; "best check all comms screens and subtitles across the
  entire game"; "an odd line in the intro, towards the bottom, for many of the
  screens at 320x200". **UQM.PRG only.** Both layouts gain from it.

  Found and fixed:
  1. **Subtitles cut (200 lines).** Their cache's height came from
     SIS_SCREEN_HEIGHT: 67 rows, not the alien window's 107. All text below
     was lost: Ilwrath, Druuge, Utwig, Yehat, Syreen, Thraddash, any long
     page. Now ALIEN_TEXT_H (comm.c), the window's own height.
  2. **The talk's summary (200 lines)**: the same mistake, 7 lines of 12.
  3. **The intro's line (200 lines).** A band of colours may not begin on
     lines 196-202 (the bottom border's Timer B), so hwb_push moved the
     slides' last band from 196 to 195: line 195 in the wrong colours. There
     is no border at 200 lines: the rule is off there (agfx.c), 196-199 are
     lines like any other. The ending's slides had it too.
  4. **The statement given back** ("In response to your statement") was cut
     after 3 lines at 200 lines; four of the game's have 4. It takes the room
     it needs now; one with long names in it moves up, title first.
  5. **Up in a scrolled list of answers** went to the list's top even when the
     chosen answer is below the area from there: highlighted out of sight.
     The original's too, but the area holds 9 lines there, 6 at 200.
  6. **The Zoq-Fot-Pik's subtitles were see-through (all layouts, since the
     bands: stage 12).** Their text colours are set when one of them speaks;
     atari_comm_begin, before that, kept only black's pen free, and white's
     had a colour of the picture. Set in init_zoqfot_comm now. The pack's
     converted frames were made for both pens: 21 of 28 are used now, 1 before.
  7. **Yehat pages of 6 lines (all layouts, the original too)**: the last
     line's tails were below the window. Such a page moves up (ste_sub_fit).

## How it was checked: tools/autoplay/talkchk.sh
A test build (-DSTE_TALKCHK; the release has none of it) at 240 and at 200:
- **TALKCHK.TST**: at a race's first talk every phrase of its script is made
  into subtitle pages by the game's own code; each page's box and checksum.
  **All 27 scripts, 10,587 pages: the same pixels at 240 and 200, none cut.**
  The Yehat rebels and the Spathi's Safe Ones are met by no session: put in
  the Yehat's / Spathi's place (REBEL.TST, SAFEONE.TST).
- **WINCRC.TST**: in 25 sessions' real talks the alien's window, every 4th
  frame, 55,000 pictures: the same in both layouts (animation, subtitles,
  summary). s08_autopilot is left out (its course is another by design).
  Also every list of answers gone down and up: the highlighted one always whole.
- introcmp.py on t_introshots / t_endshots: 97 pictures of the intro and 40 of
  the ending, each row the same as at 240 lines.
- By eye: one talk of each race with its real colours - which found 6: a
  checksum of 200 against 240 cannot see what is wrong in both.

- l200.sh, 77 sessions: 76 the same state at 200 as at 240 (s08_autopilot by
  design); the 71 of stage 94 at 240 the same dumps as stage 94's.
- t_l200switch: 200 to 240 lines and back while running, 26,106 splits, 0
  late, no border lost. Steem SSE at 50Hz 200, the whole intro: 232,794
  splits, 1 late (just after the start, not one of the slides' last bands).
- Not run again: fullsuite.sh's tunes and rt_battle (nothing of theirs is
  touched). Not on a real STE.

## Mistakes to keep in mind
- **A height for something over the alien's window taken from the screen's
  height.** At 240 lines the answers' area happens to be as high as the window
  (105 / 107), so the original could write one for the other.
- **The 200-line sessions compared the game's state, never its text.** Pixels
  that must be the same in both layouts can be compared as well: do so.
- **A rule for the bottom border applied where no border is opened.**
- Look at BANDS=1 shots: without the bands' colours a see-through text looks
  like any other.

## Next
- As stage 94's.
