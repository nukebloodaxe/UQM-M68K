THE UR-QUAN MASTERS for the ATARI STE
=====================================
Star Control II (1992, Toys for Bob) as The Ur-Quan Masters 0.8.0,
ported to the Atari STE by Nuke Bloodaxe M68K Ports.

WHAT YOU NEED
-------------
- An Atari STE with 4 MB of RAM. A Mega STE should also work: the game
  runs it at 8 MHz with the cache off and puts it back when you quit.
  (Not tried on a real Mega STE yet - reports welcome.) An ST, TT or
  Falcon will not work: the game needs the STE's video, DMA sound and
  timing.
- A colour monitor or TV (low resolution). The game sets low resolution
  itself and puts your desktop's resolution back when you quit.
- A hard disk, SD-card adapter (UltraSatan, GigaFile...) or an
  emulator's GEMDOS drive. The game does not fit on floppies.
- In an emulator (Hatari, Steem SSE): an STE with 4 MB and TOS 1.62.
  In Steem show the whole bottom border (Options -> Display ->
  Borders: large) - the game uses 240 lines.

INSTALLING
----------
Copy this folder to a partition and run UQM.PRG from it. Needed:
  UQM.PRG     the program
  UQM.PAK     the game's graphics, text and effects (the one that came
              with this UQM.PRG)
Optional, next to UQM.PRG (download the one variant you want):
  MUSIC.PAK     music and effects. Four variants: 12517 Hz mono (the
                default), 12517 Hz stereo, 6258 Hz mono, 6258 Hz
                stereo. Without it there are effects but no music.
  MUSIC3DO.PAK  the 3DO soundtrack (same variant as MUSIC.PAK);
                Setup -> 3DO music on, then restart.
  MAINMENU.PAK  a main-menu tune (same variant as MUSIC.PAK). UQM
                0.8.0 has no main-menu music; without it the menu is
                silent, as on the PC.
  MODULES.PAK   the original music as modules (21 MB), for Setup ->
                Music: Modules or Modules 6 kHz. From stage 92 on it
                also holds them compiled for the STE: the music then
                takes 1-3 % of the CPU. Needs stage 92's UQM.PRG for
                that; an older MODULES.PAK plays as before.
  SURF.PAK      every planet's surface precomputed (50 MB): orbit
                entries several seconds quicker. It can live elsewhere:
                put its full path (e.g. D:\UQMDATA\SURF.PAK) in a
                one-line text file SURF.LOC next to UQM.PRG.
  SPEECH\       the 3DO voices, one .SPK file per race (copy only the
                races you want). Or put them anywhere and name the
                folder in a one-line SPEECH.LOC. A speech pack must be
                the sound pack's rate, or half of it.
The sound packs (MUSIC.PAK, MUSIC3DO.PAK, MAINMENU.PAK) may also live
in another folder: put its path (e.g. D:\UQMMUSIC) in a one-line text
file MUSIC.LOC next to UQM.PRG.
With a stereo pack, effects play in both speakers alike, even with
Setup -> Positional Sound Effects on (positional effects were silent
in Steem SSE). UQM.LOG's "sound: effects" lines count the effects
played, at each battle's start and at the end.
Sizes: UQM.PAK is 32 MB, so UQM.PRG's partition needs about 35 MB
free. The whole game's MUSIC.PAK is 60 MB at 12517 Hz mono, 120 MB in
stereo, half that at 6258 Hz: a single file that size needs a partition
larger than it (HDDRIVER and similar drivers make big partitions on TOS
1.x); MUSIC.LOC, SURF.LOC and SPEECH.LOC let the packs sit elsewhere.
The folders SAVE and TEAMS hold your saved games and Super Melee teams;
the game makes them if they are missing.

CONTROLS
--------
Menus: arrow keys or either joystick; Return or Space selects; Esc
backs out. Ctrl+Alt+Undo quits to the desktop at once. If the game ever
hangs, hold these three keys for 4 seconds: it ends, and UQM.LOG says
where it was stuck.
Flying: arrow keys, Ctrl or Return fires, Right Shift is the special;
or a joystick: fire = weapon, pull back = special (and "down" in the
Super Melee ship picker).
Super Melee, two players (set both sides to Human in Super Melee):
  - Keyboard v joystick: the bottom player uses the keys, the top
    player the joystick in the joystick port.
  - Joystick v joystick: unplug the mouse and plug the second joystick
    into the mouse port - it flies the bottom player; the joystick port
    stays the top player's.
  Nothing needs setting up for either. Setup -> Controls Setup chooses
  each player's controls: Keys+sticks (the bottom player's default:
  the keys and any joystick the other human player does not use),
  WASD keys, Arrow keys, Joystick (the joystick port: the top player's
  default), Mouse port, Any stick (either port).
In the adventure the bottom player's controls fly the flagship: with
"Keys+sticks" the keys and both joysticks. A mouse may stay
plugged in (from stage 98 on): the game tells it from a stick. So a stick
in the mouse port counts after its first push and release, or after its
fire button (at once if Setup gives a player "Mouse port").

OPTIONS (Setup -> Atari STE Options)
------------------------------------
Battle Speed: Smooth (default: every frame drawn) or Real Time (true
  game speed, frames skipped when the STE falls behind).
Lander Speed: the same choice for the planet lander.
Display: four choices; the change shows at once, so you can compare.
  50Hz 240  all 240 lines (overscan: the bottom border is opened).
  60Hz 224  224 of the 240 lines at 60 Hz (overscan); each screen keeps
            its important lines.
  50Hz 200  the 320 x 200 layout, no overscan - the plain picture TOS
            itself shows, with every screen made to fit it.
  60Hz 200  the same at 60 Hz.
  Without a saved choice the game starts at your desktop's rate: 50Hz
  240 on a 50 Hz desktop, 60Hz 224 on a 60 Hz one (US machines).
  The overscan picture is made by switching the STE between 50 and 60
  Hz for a moment at the bottom of every frame. Most monitors and TVs
  do not mind; some (and some scalers and LCD TVs) show it unsteady,
  with streaks, a jittery picture or a few seconds of black now and
  then. The 200-line choices never switch: if the picture is not
  steady, pick one of them. Nothing is cut off any more: every screen is
  laid out for the 200 lines. The game itself is the same: a saved game
  works with every choice.
  What is different at 200 lines: in a battle the view zooms out a
  little earlier; a conversation shows six lines of your answers at a
  time (the arrow means there are more); the load and save screens list
  three games a page; the Starmap's cursor moves a little further per
  step up or down.

IF THE PICTURE IS UNSTABLE OR BLACK
-----------------------------------
Hold Alternate while the game starts (from the desktop until the
spinning sigil shows): it then uses the 200-line layout at your
desktop's rate for that run. Go to Setup -> Atari STE Options ->
Display, pick the choice that looks best, and leave Setup: the choice
is saved in UQM.CFG.
SNDTEST.PRG (in this folder) plays fixed sounds without the game: if
the game's sound crackles, it tells whether the machine does it too.
DISPTEST.PRG (in this folder) shows a test pattern with the game's own
display code: F1-F4 switch between the four Display choices at once,
Left / Right move the bottom-border switch a little (for the overscan
choices F1 / F2: try a few steps each way for a steadier picture), S
saves the choice shown - with that shift - in UQM.CFG, and the game
then starts with it ("saved in UQM.CFG for the game"; Setup ->
Display can change it again), Esc quits. The numbers on it are what
the STE measures about the picture: a steady "NOT 0" and "bad 0/0"
mean the STE itself does everything right, and any trouble left is
how the monitor takes the signal.
By hand, the same choice is three lines in UQM.CFG (a text file next to
UQM.PRG), e.g. for 50Hz 200:
  atari_hz60 = BOOLEAN:false
  atari_lines200 = BOOLEAN:true
  atari_border_shift = INT32:0
Colour bands (title, main menu, intro pictures, conversations): their
colour changes come from raster interrupts, and a hard disk read holds
those off on a real STE - the music streams from disk while the menu
shows. The game now places its reads between frames where it can, and
a late change no longer pushes the bands below it down; on a slow
drive some band edges may still flicker for a frame now and then while
music or a screen loads. UQM.LOG's "disk: late band splits" line says
how many, and during which reads.
(Since stage 61) The music and speech on an ACSI hard disk (UltraSatan,
ACSI2STM, GigaFile, an ICD / Link adaptor, the Mega STE's internal
disk) are read by the game itself, without the driver, so the colour
changes run on time while they load; the game checks the file it reads
against GEMDOS first and uses GEMDOS where anything does not match.
UQM.LOG says which ("read without the driver" or why not). To turn it
off, add the line  atari_direct_disk = BOOLEAN:false  to UQM.CFG.
(Since stage 62) UQM.PAK is read that way too (screens load with the
colour changes on time, and faster: through ICD's driver a new game's
first flight came 4 times sooner in a test), and the music and speech
are read in the background: the game starts a read and keeps drawing
while the hard disk's DMA brings the data in, instead of waiting for
each one. Nothing changes on a floppy or an emulator's GEMDOS drive.
If the bands streak a lot (conversations, title, main menu), your
drive or its driver is slow to read, and the music and speech are
read from it all the time. What helps: the 6258 Hz mono sound packs
(half the reading of 12517 Hz, a quarter of 12517 Hz stereo), the
speech only if you want it (no SPEECH folder: subtitles only), and
the sound packs on the fastest drive or partition you have (MUSIC.LOC
says where). UQM.LOG's "disk: ... stream reads" lines say how long
each read took on your machine; please also tell us your hard disk
interface and driver (e.g. UltraSatan with HDDRIVER 11, ACSI2STM,
an ICD adaptor with a SCSI drive).
Testers: when the picture goes wrong, press Alt+Help at that moment.
It writes a mark in UQM.LOG with what the STE measured about the
picture just then (whether the bottom border opened, each frame's
length, late raster interrupts, disk reads running at the time). The
log also gets a "video" line whenever something went wrong since the
last screen change, so it is useful even if you switch off without
quitting. Please send UQM.LOG with a short note of what you saw, on
which screen, and which monitor, TV or scaler you use.

IF SOMETHING GOES WRONG
-----------------------
At start the game checks the machine, the monitor, the memory and
UQM.PAK and says on the screen what is missing. Programs in the AUTO
folder and desk accessories take memory: if the game warns that less
memory is free than it was tested with, try booting without them.
UQM.LOG, written next to UQM.PRG, records each session; the session
before is kept as UQMOLD.LOG (so a log survives one restart). If the
game
stops with an error or crashes, it says so on the screen and UQM.LOG
has the details: please send UQM.LOG with any bug report.

CREDITS AND LICENCE
-------------------
Star Control II (c) 1992 Toys for Bob, Inc. The Ur-Quan Masters: the
UQM team and contributors (https://sc2.sourceforge.net). "Star Control"
is a trademark of its owner; this port is not affiliated with it.
The port: Nuke Bloodaxe M68K Ports, github.com/nukebloodaxe/UQM-M68K,
under the GNU General Public License version 2 or later, as UQM is.
UQM's content (voiceovers, dialogue, graphics, sounds, music) is
copyright (C) 1992, 1993, 2002 Toys for Bob, Inc. or its creators, and
is used under the Creative Commons Attribution-NonCommercial-ShareAlike
2.5 licence; it may also be copied freely as part of a distribution of
The Ur-Quan Masters. The .PAK files are that content converted for the
STE. COPYING (in this folder) has both licences in full.
