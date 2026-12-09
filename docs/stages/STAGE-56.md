# Stage 56

## Status entry

- **Stage 56 (9 Dec 2026): two-player Super Melee with joysticks - David:
  "two-player mode is not mapping the joysticks properly ... not possible
  to play Super Melee properly; critical".** (**UQM.PRG only**; UQM.PAK,
  MUSIC.PAK, SURF.PAK, MAINMENU.PAK unchanged; game/README.TXT updated.)
  1. **What was wrong** (each seen in Hatari with real IKBD joystick
     packets from two sticks - tools/hplay.sh JOY=1, below):
     * **The second joystick drove nothing in battle.** The bottom player
       (PlayerControls[0], also the adventure's flier) used set 0, the
       arrow keys only; the top player set 3, the joystick port. A
       joystick in the mouse port moved the menus (they read both sticks)
       but no ship: joystick v joystick was impossible without the setup
       page - and there:
     * **Setup -> Controls Setup showed blank choices.** The PC reads the
       six sets' names from uqm.key (SDL input.c); the STE never set them,
       so Bottom Player / Top Player offered six empty slots, and its
       "Edit Controls" page edits nothing on the STE (fixed sets).
     * **A stick could not move down in the ship picker**: the sticks'
       "down" was 0 (pull back = special only), and pickmele.c moves the
       cursor down on BATTLE_DOWN - only the wrap from the top row reached
       the second row (and Exit / the random pick through it).
     * HANDOFF's controls line had the sides swapped (keyboard "top",
       joystick "bottom"): it is keyboard bottom, joystick top.
  2. **The control sets** (ainput.c; the setup page's names in brackets):
     0 "Keys+sticks" - the arrows (Ctrl / Return fire, Right Shift
     special) **and every joystick the other human player's set does not
     read** (`auto_sticks`, worked out at each IKBD change from
     PlayerControls[] and PlayerControl[]'s HUMAN bit) - the bottom
     player's default; 1 "WASD keys"; 2 "Arrow keys" (keys only; was ESDF,
     which shares S, D and A with WASD); 3 "Joystick" (the joystick port,
     the top player's default); 4 "Mouse port" (a second stick in place of
     the mouse); 5 "Any stick" (either port; was a second copy of 3). So
     with the defaults: keyboard v joystick - the keys bottom, the
     joystick port top; joystick v joystick - the mouse-port stick
     bottom, the joystick port top; Super Melee against the computer, and
     the whole adventure (restart.c makes player 2 the computer) - the
     keys and either stick. A saved UQM.CFG keeps its choices; set 0 is
     what the old default became, so a config saved with the defaults
     gets the new behaviour.
  3. **A stick's pull-back is "down" as well as the special** (every set
     that reads a stick): the ship picker moves down with it. BATTLE_DOWN
     is read only by the picker; in flight it changes nothing. Fire with
     the stick pulled back stays "special only", as before.
  4. **The setup page**: the six names (input_templates[].name, set in
     TFB_InitInput) and, as each choice's help line, what the set does
     (`atari_templ_help`); "Edit Controls" and its label hidden on the
     STE; InterrogateInputState's names follow the sets.
  5. **For players**: README.TXT's CONTROLS section rewritten (two-player
     melees, the sets, a plugged-in mouse is read as a stick: leave it
     still while flying); README-REPO.md and HANDOFF's controls lines.

## Next (written after this stage)

- **Next (after stage 56).** David: copy **UQM.PRG** and **README.TXT**.
  In Steem: Super Melee, both sides Human Control - (a) keys v a joystick
  in Steem's port 1 (the joystick port), (b) two joysticks, ports 0 and 1
  (port 0 = the mouse port): each ship should answer only its own stick, the picker's
  cursor should go down with the stick pulled back; Setup -> Controls
  Setup lists the six sets. Then, as after stage 55: a real STE with a hard
  disk (UQM.LOG's "machine:", "disk:", "border:", "bands:" lines), a real
  Mega STE or TOS 2.06 in Hatari, the 60 Hz picture; hyperspace's drawn
  frame, the conversation start, the comm bands' splits; known issues 0c,
  0d.

## Details: Stage 56

Reference: stage 55's shipped UQM.PRG (md5 104d67ae882b6db82421de5f49306a4f;
this toolchain, rebuilt from the attached gcc source, makes it again byte
for byte but the build-time stamp - 6 bytes).

- **Real joysticks in Hatari** (new: tools/joy/): `fakejoy.so`, an
  LD_PRELOAD shim that gives Hatari two SDL joysticks whose axes and
  buttons come from an 8-byte file ($FAKEJOY), and `hatari-joy.cfg`
  (both ports "real", stick 0 on port 0 = the mouse port, stick 1 on port
  1). `tools/hplay.sh` with **JOY=1** runs Hatari that way and takes
  `joy <port> <hex>` script lines (bits 1 up, 2 down, 4 left, 8 right, 80
  fire): Hatari's IKBD then sends the game the same $fe / $ff packets as
  real sticks - the whole path (IKBD, hw.s's ACIA handler, ainput.c, the
  sets, UQM's controls) is exercised. Before this no session had ever
  sent a joystick packet (autoplay writes UQM's control arrays).
- **The sessions** (tools/hplay.sh JOY=1, MELEE.TST, HUM2.TST, INPLOG.TST):
  * both sides human: in the ship picker the top cursor went down with
    the joystick port's stick pulled back and up again, left; the bottom
    one down and right (wrapping) with the mouse port's; both fired -
    Spathi v Supox; in battle each ship thrust and turned with its own
    stick only. INPLOG: "free sticks 2" (the bottom set takes the mouse
    port only), every packet to the right player;
  * stage 55's PRG, the same script (no HUM2.TST there: the bottom side
    human, the top the computer): the mouse port's stick never moved the
    bottom player's cursor and never picked a ship - the battle did not
    start (shots b0-b5 all the picker);
  * bottom human v the computer: "free sticks 3" - either stick and the
    arrows fly the bottom ship;
  * the setup page (a shot): Bottom Player / Top Player list the six sets,
    the help line under the page describes the highlighted one.
- Test hooks (stage 56): INPLOG.TST (each change of the sticks or of
  either player's flight controls: "input: sticks MM JJ ...; bottom (set
  n) xx, top (set n) xx; free sticks n" - bits 0-6 up down left right
  weapon special esc), HUM2.TST (Super Melee: both sides human, set
  before SetPlayerInputAll).
- **Checks** (UQM.PRG md5 33d3ff1fd51004dfd47000677a9e03e3; UQM.PAK as stage 53 / 54 / 55):
  * **73 sessions IDENTICAL to stage 55's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump; `prgcmp.sh` ALT=-, OLD = stage
    55's PRG, SAVES = s03's save made by OLD): 18666 dump lines; 348 shots
    pixel-identical, 0 differ; "switch 50-50 bytes past the sync point, 0
    late" in every run; no "out of memory". (moonkey_plan.txt is not a
    session - a list for moonkey.sh - and is left out of the count.)
  * The heap at start 2342 -> 2341 KB (~0.8 KB of code).
  * The seeded melee benchmark: 36.4 fps, state hashes as stage 55's
    (14 e5a1c0da, 14 d3f27555, 14 d56ac72e).
  * The joystick sessions above (tools/hplay.sh JOY=1).
