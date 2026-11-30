# Stage 14

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 14 (12 Nov 2026): automated play, checked against the original
  game (Iron Seed's oracle method).** David: drive the game unattended for
  logic testing.
  1. **Autoplay** (`uqm/autoplay.c`, shared by both builds): a script
     (AUTOPLAY.TXT next to UQM.PRG) drives the virtual controls; virtual
     time (the clock only moves when the game sleeps); fixed random seed;
     music "playing" by the virtual clock; text state dumps (activity,
     clock, ship, cargo, fleets, events, game-state bits, random seed,
     display-list hash) to DUMPS.TXT; screenshots (NAME.SHT); helpers that
     read the game's own state, so both builds make the same inputs:
     `ipgo N` (IP flight to a planet/moon, momentum-aware, steers round
     other bodies), `talk` (first response until the conversation ends),
     `land minerals|energy|bio` (lander fetches the nearest objects).
  2. **The oracle**: pristine UQM 0.8.0 for Linux + the same autoplay code
     (branch `oracle` in port/, headless SDL2). Same script, same dumps:
     `tools/autoplay/check.sh s01_luna.txt` runs both and compares.
  3. **s01_luna** (New Game -> the Ur-Quan probe -> Hayes -> Luna orbit ->
     autoscan -> lander fills its hold -> orbit): **identical** on the
     oracle and the STE (226 lines, 4 dumps, every frame count). ~100 s of
     wall time in Hatari.
  4. **Bug found by it and fixed: music fades.** The STE's FadeMusic set the
     volume at once and returned "now": every wait for a fade was cut short
     (after a conversation the 3 s replay window was 2 frames; fades to
     black, comm exits). Now the PC's end time and a real volume ramp
     (asound.c `afade_poll`, from atari_pump).
  5. **Bug found and fixed: planet collision masks.** The battle planets
     are true-colour PNGs (tRNS: black) whose .ani gives transparent index
     0 - on the PC that means "pure black is transparent"; mkpack had put
     the transparent entry after the colours and the loader made entry 0
     (some planet colour) transparent: the black corners were solid (5006
     of 5025 pixels collidable instead of 4037), asteroids and ships hit
     the planet early. mkpack now puts black at entry 0 for such images
     (`tools/autoplay/maskcmp.py`: all 294 battle/planet frames now match
     the PC's rule). **Rebuild UQM.PAK** (mkpack). With it, **s02_melee
     (Super Melee, both Weak Cyborg) is identical to the oracle for all
     18000 frames** (780 lines, 37 dumps, every kill and pick).
  6. **Bug found and fixed: a melee crash (UQM's own bug).** MoveGalaxy
     resets the battle display list to the stars but left star 0's succ
     pointing at last frame's first element; a frame that appends no
     element (both builds, s02 frame 15389) drew last frame's chain -
     primitives freed and reused since. The PC survives by luck (valid
     frames); on the STE one held a freed ship's frame: bus error. galaxy.c
     (`#ifdef __ATARI__`) now ends the list at star 0. See "Stage 14" -
     "The melee crash".
  7. Battle: the seeded benchmark's state hashes change (its battle has
     planet collisions: now as on the PC): 14 e5a1c0da, 14 d3f27555,
     14 d56ac72e; 13700 ticks = 36.7 fps (a different battle now). Before
     the mask fix: identical to stage 13 (13520 ticks with the autoplay
     hooks, +0.16%).
  See "Stage 14" for the language, the tools and what to watch.

## Details: Stage 14 (autoplay: scripted play, the Linux oracle)
- **Files**: `src/uqm/autoplay.c/.h` (engine, both builds), hooks: gameinp.c
  (UpdateInputState calls `autoplay_input` first - the STE's quiet-input
  skip is off while a script runs; DoInput reports the input function),
  util.c (SeedRandomNumbers), libs/time/timecommon.c (GetTimeCounter),
  every `X.InputFunc = DoY;` site has `AP_NAME (DoY);` (registers the name;
  costs nothing without a script), solarsys.c `autoplay_ip_steer`,
  lander.c `autoplay_land_steer`. STE only: athread.c (SleepThreadUntil /
  TaskSwitch), asound.c (music hooks), atari/aautoplay.c (shots). Oracle
  only (branch `oracle`): libs/threads/thrcommon.c, libs/sound/music.c +
  resinst.c, trackplayer.c = the STE's atrack.c stub (comm pacing must be
  the same: the PC's real track player runs on its audio thread),
  uqm/autoplay_pc.c (BMP shots).
- **Branches**: port/ `master` = the STE; `oracle` = pristine + the autoplay
  commits. Shared changes: commit on `oracle` (worktree), cherry-pick to
  master. `tools/autoplay/build-oracle.sh uqm-0.8.0-src.tgz` builds it
  (needs libsdl2-dev libvorbis-dev libogg-dev; config: release, no netplay,
  `oracle.config.state`). Content: /home/claude/oracle/content/{version,
  packages/uqm-0.8.0-content.uqm}.
- **Language** (autoplay.c header): seed N, vtime, trace, wait N, press KEYS
  [N] (menu keys, then a release frame), fly / fly2 KEYS N (flight keys of
  player 1 / 2, held), until F [MAX] / untilnot F (input function F has run
  a frame - most initialise on their first call and ignore keys), ipgo N
  [MAX], talk [N], land KIND [N [MAX]], dump NAME, shot NAME, log TEXT,
  quit. A failed until/ipgo/land dumps "fail" and exits 3. A "frame" =
  one UpdateInputState; counted from `vtime` (before it the builds differ:
  the splash).
- **Virtual time**: GetTimeCounter (game thread) = vclock; SleepThreadUntil
  sets it to the wake time and returns; TaskSwitch moves it only after a
  million calls without a sleep (a real busy-wait; on Linux the game thread
  task-switches a real-time number of times while it waits for the
  renderer). Compares are 32-bit (`(SDWORD) (a - b)`): a `long` cast is
  64 bits on Linux and broke them (a sleep "until 14" set the clock back).
  Music: PLRPlaying = looping, or started less than its length ago (length
  from VLEN.TXT `path ms` if present, else 3 s - the same on both).
- **Tools** (`tools/autoplay/`): `oracle.sh SCRIPT OUT [T]` (headless; env
  AP_TRACE=1 logs ipgo steering and track pages to OUT/uqm.log),
  `strun.sh SCRIPT OUT [T]` (Hatari, ends at "== quit"; FLAGS="X.TST" for
  test hooks, SAVES=dir, CFG=file), `apcmp.py A B [-a]` (first difference
  + per dump), `check.sh S...` (both + compare), `shot2png.py`
  (NAME.SHT -> PNG: top palette only, no bands).
- **Scripts**: `s01_luna.txt`, `s02_melee.txt`: both IDENTICAL (check.sh,
  ~2 + ~3 min). `full` dumps skip dying elements (a dead ship's frames may
  be freed). strun.sh: HPARSE=file (Hatari breakpoints), DEBUG="c;..."
  (debugger on CPU exceptions); oracle.sh: SETARCH=1 (no ASLR: map
  "caller" addresses with addr2line, base 0x555555554000). Menu facts learnt: the main menu's first
  call only initialises; New Game's intro is skipped with cancel; after
  autoscan the scan menu's cursor is on Dispatch; autoscan takes ~600
  frames (wait 900); the lander takes off with `fly special 2`.
- **Oracle options**: oracle.sh passes the STE's forced options
  (`--meleezoom=step --menu=pc --font=pc --shield=pc --cscan=pc
  --intro=pc`; the 3DO music pack is not in the oracle's content). Step
  zoom matters: the 3DO zoom collides on scaled frames.
- **Debugging divergences** (how the planet masks were found): `every 1` +
  `full` around the first differing dump (element lists with prim, frame,
  zoom array, rect, collidable pixels), `isect 1` (every DrawablesIntersect
  call with its inputs and result). ST switches (FLAGS="NOISECT.TST ...")
  put the C paths back to rule the asm out. An ASan oracle
  (/home/claude/oracle/asan: build.vars CFLAGS/LDFLAGS -fsanitize=address)
  ran s02 clean.
- **The melee crash** (s02_melee, FIXED - galaxy.c, see the status list;
  how it was found, for the next one): deterministic. Bus error
  at stamp_canvas+0x5c (PC $174f2 in this build) reading a garbage canvas
  through `img = frame->image` with a stale frame; reached from RedrawQueue
  -> DrawBatch, which walks the display list from star 179 down via pred
  links into the element prims; the chain reaches prim 229 whose pred is
  prim 219, the head of the display prim free list (type still STAMP,
  frame from a freed drawable). It happens in the frame where player 0's
  ship finishes exploding (cleanup_dead_ship) and the view zooms from
  small to big frames (VIEW_CHANGE). NOPRE / NOPRECONV made it vanish but
  only by moving the heap; NOAPOST / NOABATCH / NOFSTAMP / NOSTARS do not.
  Answer: the list's tail was star 0 (no element appended that frame) and
  star 0's succ was stale. `autoplay_displist` (before DrawBatch, both
  builds) logs any free primitive in the list ("## displist: ..."); the
  oracle showed the same at 15388. (`autoplay_freeprim`, FreeElement while
  linked, only with `full`: false positives before the first append.) Tools: strun.sh `HPARSE=file` (Hatari
  breakpoint script, e.g. `b pc = $174f0 && a0 > $3fffff :file hit.ini`),
  `DEBUG="c;..."` (debugger on CPU exceptions); DisplayArray =
  nm address + 0x12576, 24-byte prims (links, type, ..., frame at +14).
- Watch: anything that reads the real clock in game logic, or a thread
  other than the game's, would make the oracle nondeterministic - run a
  script twice on the oracle (apcmp should say IDENTICAL) when adding
  hooks. The STE build stays the reference for speed: autoplay costs one
  call per frame and a flag test per AP_NAME when no script is present.
