# UQM -> Atari STE: stage 98 note (2 Jan 2027)

**Copy UQM.PRG only** (UQM.PAK and MODULES.PAK are stage 92's).

## Fixed
- **The crackling with Modules and Modules 6 kHz.** Our fault since stage 92:
  a 32 KB piece of each tune was never read from the disk, and the game played
  whatever was in memory there - noise up to five times as loud as the music.
  It was worse at 6 kHz because the piece is a bigger part of a smaller tune.
  The Pack never does this, and it only happens on a real (ACSI) hard disk.
- **The intro with Modules** was still mixed live, roughly. It is streamed from
  MUSIC.PAK now, like any tune too big for memory.
- **The starbase menu's selector running by itself.** A mouse left plugged in
  counts as a second joystick; one nudge could leave a direction "held" for
  ever. The game now tells a mouse from a stick.
- **Keyboard and joystick could go dead** after one lost byte, with the last
  direction still held. They recover by themselves now.

## New
- If the game ever freezes: **hold Ctrl + Alt + Undo for 4 seconds**. It ends, and
  UQM.LOG says where it was stuck.
- A joystick in the *mouse* port counts after its first push and release (or its
  fire button).

## Not certain
- The freeze at 6 kHz did not happen here. A dead keyboard would look like one,
  but that is a guess: a log from Ctrl + Alt + Undo would tell.

## For DharkStar
Modules and 6 kHz again (intro, a talk, flight), and the starbase menu with the
joystick, mouse plugged in. All three logs, please.
