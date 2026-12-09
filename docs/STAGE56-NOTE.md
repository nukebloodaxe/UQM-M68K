# UQM -> Atari STE: stage 56 note (9 Dec 2026)

Stage 56's full record is `docs/stages/STAGE-56.md` inside `uqm-ste-stage56.tgz`.

**Copy UQM.PRG** and the updated **README.TXT** from the tar's `game/`
folder. UQM.PAK, MUSIC.PAK, SURF.PAK and MAINMENU.PAK are unchanged.

## Two-player Super Melee with joysticks (fixed)
What was wrong, each seen in Hatari with two real joysticks:
- **A second joystick flew nothing.** The bottom player was keyboard
  only, the top player the joystick port. A joystick in the mouse port
  moved the menus but no ship, and could not even pick one.
- **Setup -> Controls Setup showed blank choices.** The PC takes the
  control sets' names from a file the STE never read, so there was no way
  to see what to pick.
- **A joystick could not move down in the ship picker.** Pulling back was
  only the special, and the picker moves down on "down".
- The handoff's controls line had the two sides the wrong way round.

Now:
- **No set-up needed for either kind of two-player melee.** Set both
  sides to Human Control:
  - keys v joystick: the bottom player uses the keys, the top player the
    joystick in the joystick port;
  - joystick v joystick: unplug the mouse and put the second joystick in
    the mouse port. It flies the bottom ship, and the joystick port stays
    the top player's.
- The bottom player's set is now **"Keys+sticks"**: the arrow keys plus
  any joystick the other human player isn't using. Against the computer,
  and in the adventure, either joystick works as well as the keys.
- **Pulling the stick back** is the special in battle (as before) and
  "down" in the ship picker.
- **Setup -> Controls Setup** lists the six sets, with a line under each
  saying what it does: Keys+sticks, WASD keys, Arrow keys, Joystick (the
  joystick port), Mouse port, Any stick. "Edit Controls" is hidden,
  because the sets can't be edited on the STE.
- **README.TXT's CONTROLS section** explains all this. If a mouse is
  plugged in, it is read as a joystick, so leave it still while flying.

## How it was tested
No test had ever sent a joystick signal before: the scripted sessions set
the game's controls directly. Stage 56 adds `tools/joy/`, two fake
joysticks for Hatari driven from a file (`tools/hplay.sh` with `JOY=1`
and `joy` lines). Hatari's keyboard processor then sends the same
joystick packets real sticks do, so the whole path is exercised.
- Both sides human: each cursor moved with its own stick (down included),
  both picked (Spathi v Supox), and each ship thrust and turned with its
  own stick only.
- Stage 55 with the same script: the mouse-port stick never moved its
  cursor, so no ship was picked and the battle never started.
- Bottom human v the computer: both sticks and the keys fly the bottom
  ship.

## Checks
- 73 scripted sessions run identical to stage 55: every game-state dump
  (18,666 lines) and all 348 screenshots, pixel for pixel; the border clean
  in every run, nothing ran out of memory.
- Super Melee benchmark: 36.4 fps, state hashes as stage 55's.

## Worth a look in Steem
- Super Melee with both sides on Human Control: keys against a joystick in
  port 1, then two joysticks (ports 0 and 1). Each ship should answer only
  its own stick, and the picker's cursor should go down when you pull the
  stick back.
- Setup -> Controls Setup: the six names, and a line about each.

## The repository
`UQM-M68K-stage56.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 55's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and
push from GitHub Desktop.
