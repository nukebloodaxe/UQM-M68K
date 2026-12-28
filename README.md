UQM-M68K
========
*Star Control II* (1992, Toys for Bob) lives on as **The Ur-Quan Masters**, the open-source version of
its 3DO code. This repository is a port of The Ur-Quan Masters 0.8.0 to the **Atari STE**. UQM's C code
is cross-compiled for the 68000. A kernel written in assembler does the hardware: video with an opened
bottom border (320 x 240), raster bands for more colours, the BLiTTER, DMA sound and the keyboard and
joysticks. The hot loops of combat, drawing, planets and sound are also in assembler.

The whole game runs: the intro, Super Melee, the starbase and Hayes, solar systems, orbits and the
lander, hyperspace and QuasiSpace, conversations with every race (with optional 3DO speech), battles
against every fleet, the devices, the last battle with the Sa-Matra and the ending. Game logic is
checked against a Linux build of UQM 0.8.0, which serves as a reference oracle. The same scripted
sessions (66 of them, from the first steps on Luna through the homeworlds to the victory)
run on both, and every state dump matches.  This is indeed an AI-aided project, using Claude.

By Nuke Bloodaxe M68K Ports.

Running it
==========
You need an **STE with 4 MB of RAM**, a colour monitor (or TV) and a hard disk, SD-card adapter or
emulated GEMDOS drive. A Mega STE should work too: the game switches it to 8 MHz with the cache off
while it runs. It runs in Hatari and Steem SSE. The screen starts at the desktop's rate (50 Hz, 240
lines with the bottom border opened; 60 Hz, 224 lines). Setup -> Atari STE Options -> Display has four
choices: 50Hz 240, 60Hz 224, and 50Hz 200 / 60Hz 200 - a 320 x 200 layout of every screen, no overscan,
for monitors, TVs and scalers that show the overscan picture unsteady or blank (docs/LAYOUT-200.md);
holding Alternate while the game starts gives it for that run. Alt+Help writes a mark in UQM.LOG with what the STE measured about the
picture (the previous run's log is kept as UQMOLD.LOG). At start the game checks the machine, the monitor, the memory and
UQM.PAK, and says on the screen what is missing. In an emulator, show the whole bottom border (in Steem SSE: Options ->
Display -> Borders, large): the game's last rows hold the discovery report's "(MORE)" and the lander icons.

Copy the game folder (`UQM.PRG` and `UQM.PAK`, plus the packs you want) to a partition and run `UQM.PRG`.
- **Sound pack** (`MUSIC.PAK`, next to UQM.PRG): every tune pre-rendered and streamed from disk, plus
  the effects. Choose one variant: 12517 Hz mono (the default, ~60 MB for the whole game), 12517 Hz
  stereo, 6258 Hz mono or 6258 Hz stereo. Without it there are effects but no music.
- **3DO music** (`MUSIC3DO.PAK`, the same variant as MUSIC.PAK): Setup -> 3DO music, then restart.
- **Speech** (optional): the 3DO voice packs, one file per race, in a folder `SPEECH` next to
  UQM.PRG. Or put them anywhere and name the folder in a one-line `SPEECH.LOC`. All races are 515 MB at
  12517 Hz and 258 MB at 6258 Hz; copy only the races you want.
- **Planet surfaces** (`SURF.PAK`, optional, 50 MB): every world's terrain precomputed, so entering
  a world's orbit is several seconds shorter. An older 36 MB SURF.PAK also works, a little slower.
- The sound packs can sit in another folder (a small partition): name it in a one-line `MUSIC.LOC`.
- **Main-menu tune** (`MAINMENU.PAK`, optional, the same variant as MUSIC.PAK): UQM 0.8.0 has no
  main-menu music, so the menu is silent without it. Make it from any WAV or OGG with
  `tools/mkmenumus.py` (it plays whole and loops).

Controls: the bottom player (and the adventure) = arrows + Ctrl or Return (fire) + Right Shift
(special), plus any joystick the other human player does not use; the top player in Super Melee = a
joystick in the joystick port. A stick: fire = weapon, pull back = special. Two-player Super Melee
works with keyboard v joystick, or with two joysticks (the second one in the mouse port) - no set-up;
Setup -> Controls Setup picks other sets. Menus: arrows or either joystick, Return or Space. Esc backs
out. Ctrl+Alt+Undo quits to the desktop at once.

What is different on the STE
============================
- **Colours:** 16 on screen in battle. Conversations, the title, the menus and the intro's slides
  use raster bands of 16 colours each, fitted offline per picture. The orbit view picks its own pens for each world.
- **Speed:** Super Melee runs at the true 24 frames a second on an 8 MHz STE (Smooth mode).
  Setup -> Atari STE Options -> **Battle Speed**: *Smooth* (every frame drawn; the
  default) or *Real Time* (true game speed, frames skipped when behind). **Lander Speed** works the
  same way for the planet lander. Hyperspace keeps the game's speed and draws 14-16 frames a second.
- Everything that decides the game - combat, AI, the universe, planets and their resources - is
  computed exactly as the PC version does, so saves and outcomes are the PC's.
- **At start-up:** the Nuke Bloodaxe M68K Ports sigil turns while the game loads.

Building
========
Prerequisites (Ubuntu 24.04 names): `gcc-m68k-linux-gnu` (binutils), `libgmp-dev libmpfr-dev
libmpc-dev` and the gcc-13 source package (for the m68k-elf compiler, see below), `hatari`,
`libopenmpt0t64`, Python 3 with `pillow pyelftools numpy scipy soundfile`, and
[vasm](http://sun.hasenbraten.de/vasm/) built with `make CPU=m68k SYNTAX=mot`. UQM 0.8.0's content
packages (`uqm-0.8.0-content.uqm`, and optionally `-3domusic.uqm` and `-voice.uqm`) are needed for the
packs. A TOS 1.62 ROM image is needed for testing (not included).

```sh
tc/build-gcc.sh          # gcc 13.3 for m68k-elf into /opt/m68k-elf (~20 min)
tc/build-libs.sh         # libcmini
port/build.sh            # -> port/dist/UQM.PRG
python3 -I tools/mkpack.py game/UQM.PAK uqm-0.8.0-content.uqm uqm-0.8.0-3domusic.uqm uqm-0.8.0-voice.uqm
python3 -I tools/mkmusic.py game/MUSIC.PAK uqm-0.8.0-content.uqm            # RATE=6258 / CH=2: other variants
python3 -I tools/mkmusic.py game/MUSIC3DO.PAK uqm-0.8.0-3domusic.uqm --nosfx
python3 -I tools/mkspeech.py game/SPEECH uqm-0.8.0-voice.uqm
python3 -I tools/mkmenumus.py TUNE.wav game/MAINMENU.PAK                # optional; RATE / CH as mkmusic
```
`docs/HANDOFF.md` ("Build from scratch") has the details, including the optional SURF.PAK.

Testing
=======
- `tools/autoplay/` - scripted sessions (`s01_luna.txt` ... `t_devices.txt`). `check.sh` and
  `batch.sh` run each one on the Linux oracle (UQM 0.8.0 plus the autoplay commits: the `oracle`
  branch, built by `build-oracle.sh`) and on the STE build in Hatari, and compare the state dumps.
- `tools/dbench.sh` / `dball.sh` - the deterministic Super Melee benchmark and its state hashes;
  `frzcmp.sh` compares battle frames pixel for pixel between two builds.
- Test hooks: empty `*.TST` files next to UQM.PRG switch on checks and alternatives (listed in the
  handoff). Don't ship them.
- If the game stops on a CPU exception it puts the machine back, writes the fault (PC, registers) to
  `UQM.LOG` and says so on the screen; `tools/addr2sym.sh` maps the PC to a function.

Repository layout
=================
```
port/     UQM 0.8.0's source with the port's commits (port/src/atari: the platform layer and the
          assembler kernel; UQM's own files changed for the port say so in their first line)
tools/    pack builders, palette and band fitting, the sigil, autoplay sessions, benchmarks, profiling
tc/       toolchain glue: the compiler build, link script, header shims, libcmini (LGPL, its own licence)
assets/   the Nuke Bloodaxe M68K Ports sigil
eval/     screenshots from each stage (often the oracle's above the STE's)
docs/     HANDOFF.md (where the port stands and how each piece fits), the stage notes, the evaluation
```

Credits and licence
===================
Star Control II (c) 1992 Toys for Bob, Inc. The Ur-Quan Masters: the UQM team and contributors
(https://sc2.sourceforge.net). "Star Control" is a trademark of its owner; this project is not affiliated
with it. The port's code is released under the GNU General Public License, version 2 or later, as UQM's
is (`COPYING`). UQM's content (graphics, music, speech, text) is not in this repository; it comes from
the UQM project's content packages: copyright Toys for Bob, Inc. or its creators, under the Creative
Commons Attribution-NonCommercial-ShareAlike 2.5 licence (and free to copy as part of a distribution
of The Ur-Quan Masters) - see `COPYING`. The packs made from it (UQM.PAK, MUSIC.PAK, ...) carry that
licence; the game folder ships `COPYING` and `README.TXT` with them.
