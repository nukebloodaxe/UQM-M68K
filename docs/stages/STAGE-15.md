# Stage 15

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 15 (12 Nov 2026, evening): the adventure on autopilot, checked
  against the original.** Six sessions now run identically on the STE and
  the Linux oracle (pristine UQM 0.8.0):
  1. **s03_starbase** (36324 frames): Luna -> Io's radioactives -> Hayes'
     second visit (full power) -> Luna's moonbase (lander + discovery
     report) -> Hayes -> **the Ilwrath battle** (fought by a new `fight`
     helper with the Earthling cruiser) -> debrief -> **outfit** (fuel,
     storage bay) -> **shipyard** (crew) -> depart -> **save**.
  2. **s04_hyper**: **load** that save -> out of Sol -> **hyperspace** ->
     Alpha Centauri -> the Melnorme's star -> **the Melnorme ship** ->
     a conversation with **chosen responses**. The STE loads the oracle's
     save and the other way round (same play either way); with this
     stage's fix the saves are byte-identical.
  3. s01, s02 identical as before - now down to every sleep of the
     virtual clock (dumps carry `vclock`).
  4. **Bug found and fixed: the STE hung** at the Ilwrath battle's ship
     picker under autoplay (flash highlight alarms on the real clock - see
     "Stage 15"). Three more clock differences made the battle seeds
     differ (vtime's start, ScreenTransition's loop, WaitForSoundEnd on the
     PC's real audio thread): all under autoplay only.
  5. **UQM leaves fleets' dest_loc unset** at New Game and saves it: heap
     leftovers on the STE (zeros on the PC by luck) - zeroed on the STE.
  6. **Every conversation leaked memory (UQM 0.8.0 bugs, found with
     LeakSanitizer on the oracle):** the conversation file was never
     closed and its name pool never freed; FreeStringTable skipped the
     speaker-name strings and their hash table. ~10 KB of STE heap per
     conversation (the PC: ~50 KB, a zip inflate state). Fixed on the STE
     (getstr.c, strings.c, `#ifdef __ATARI__`); the same fix on an ASan
     oracle: s01's leaks 118166 -> 67 bytes, no errors, same play. Free
     heap at the Ilwrath conversation's end 461 -> 497 KB.
  7. **s06_encounter**: refuel to 60 at the starbase, a 160 ly hyperspace
     leg, **a real hyperspace encounter** (four Spathi Eluders) ->
     Converse -> they leave.
  **Final check of the stage (this build): s01-s06 all IDENTICAL on the
  STE and the oracle, s03's saves byte-identical, dbench unchanged.**
  New script commands: ipgo out / ship, hsgo, fight, cyborg, talk K-lists,
  sleeplog; strun.sh FIFO= for hung runs. **s05_fwiffo** (load -> Pluto
  -> the lander finds Fwiffo -> 20 response menus -> the Spathi Eluder
  joins) identical as well. STE shots: eval/stage15_autoplay.png (comm
  shots look striped: shot2png uses the top palette, no raster bands). Game unchanged outside
  autoplay: dbench state hashes as stage 14 (14 e5a1c0da, 14 d3f27555,
  14 d56ac72e), 36.7 fps.

## Details: Stage 15 (autoplay: the adventure past Luna, the clocks made exact)
- **Sessions** (`tools/autoplay/`): `s03_starbase.txt` (s01, then Io's
  radioactives, Hayes 2, Luna's moonbase, Hayes 3 -> the Ilwrath battle
  with the cruiser, the debrief, outfit: fuel + storage bay, shipyard:
  crew, depart, save slot 0); `s04_hyper.txt` (load slot 0, Sol ->
  hyperspace -> Alpha Centauri (1806,1507) -> the Melnorme star (1559,993):
  planet 8's system, the Melnorme ship, a conversation with picked
  responses); `s05_fwiffo.txt` (load slot 0, Pluto, Fwiffo joins);
  `s06_encounter.txt` (load slot 0, refuel, a Spathi fleet in hyperspace,
  converse). s04, s05 and s06 need SAVES=dir with s03's UQMSAVE.00 (either build's: the two are
  byte-identical now). Times on the STE (Hatari fast-forward): s03 ~9
  min, s04 45 s, s05 3.5 min; the oracle ~1 min each.
- **New commands** (autoplay.c header): `ipgo out` (away from the middle:
  inner -> outer system -> hyperspace), `ipgo ship` (the first ship group
  in view: ipdisp.c `autoplay_ip_group_pos`; a group inside a planet's
  system has sys_loc = planet index + 1 - go there first), `hsgo X Y`
  (hyperspace to universe X Y = plandata.c's numbers; steers the velocity
  like ipgo), `fight [MAX]` (player 1's ship kites the enemy ship: faces
  it, fires when aligned, runs + special inside 110 px, closes beyond 260;
  until DoBattle is left), `cyborg [0|1]` (the game's own Cyborg option -
  it loses the Ilwrath fight: the AI cannot touch a cloaking Avenger),
  `talk N K` / `talk N K1,K2,...` / `talk N last` (response K at every
  menu, a list in order with its last entry repeating; "last" = goodbye;
  `talk` without K unchanged), `sleeplog [0|1]` (every sleep that moves
  the virtual clock: frame, clock, wake time). `land` gets no keys and a
  select every other frame in modal waits (a discovery report's pages:
  frames not coming from DoInput - `ap_doinput`, set by autoplay_func).
  Dumps have a `vclock` line now.
- **What made the builds part (all fixed, both builds):**
  1. vtime started the virtual clock at the real clock: Battle () seeds the
     RNG with GetTimeCounter () in every adventure battle - different on
     every run. Now AUTOPLAY_VCLOCK0 = 1000000 (ahead of any real start).
  2. **Hang on the STE** at the battle's ship picker: the flash highlight
     sets alarms in game time, Alarm_process compared them with the real
     clock (STE: atari_ms) - by then ~30 min of emulated time, ahead of the
     virtual clock: the alarm was always due, the flash could not advance
     inside Async_process and re-armed for the same time. Under vtime the
     alarms now run on the virtual clock (alarm.c AlarmTime_nowMs).
  3. The STE skips ScreenTransition's 31/60 s cross-fade; the PC's loop
     moved the virtual clock ~440 ticks at every IP view change. Under
     vtime the STE runs the same sleep loop (no drawing, free).
  4. WaitForSoundEnd polled the PC's real audio thread with virtual sleeps:
     449 polls (22 s) before the Ilwrath battle, a real-time number. Under
     vtime ChannelPlaying / SoundPlaying say "not playing" on both builds.
  With these, s01 is identical down to every sleep (`sleeplog`), and a
  battle segment from a save (load -> Hayes -> Ilwrath fight) too.
- **Debugging a hang on the STE**: strun.sh `FIFO=path` gives Hatari a
  command fifo; `echo "hatari-debug r" > path` a few times = PC samples in
  hatari.log; map with `tools/addr2sym.sh PC BASE` (BASE = "ref
  atari_startup" in UQM.LOG minus nm's atari_startup: 0x12576 here).
  DUMPS.TXT is flushed after every frame that wrote (it was buffered: the
  last line seen was not where the game stopped).
- **Short scripts from a save**: make a save where the interesting part
  starts (Game -> Save Game from the orbit / IP menu, see s03's end) and
  run from it with SAVES=dir on both builds - the Ilwrath battle segment
  takes ~2 min on the STE instead of ~10. The STE loads the oracle's
  saves (and the other way round): same format.
- Facts learnt: the orbit menu is Scan, Starmap, Manifest, Game, Navigate
  (Navigate = 4 downs); Scan's menu opens one above Dispatch after a
  scan; after the moonbase Hayes' visit leads straight into the Ilwrath
  battle (DoPickBattleShip, the cursor on the flagship, the cruiser 3
  lefts); a picker's first frame only initialises (until it first);
  Hayes' debrief loops on its first question (talk ... last); Outfit:
  Fuel(20) / Module / Game / Exit (select enters a mode, up/down change,
  select leaves; Module: select = the list, down = next type, select =
  buy and fit, cancel leaves); Shipyard: Crew(3) / Game / Exit, select =
  ship slots, the cursor on the flagship, select = crew mode (up hire, down
  dismiss), select leaves, cancel leaves the slots; no ships for sale yet
  (needs allies); IP menu: Starmap, Manifest, Game, Navigate (Game =
  2 downs); Save: slot list, select, a text entry with the date, select.
- **Leak hunting**: the ASan oracle (below) with `ASAN_OPTIONS=detect_leaks=1`
  - ap_quit calls `__lsan_do_leak_check` (weak: nothing in normal builds)
  before `_exit`, the report lands in OUT/uqm.log; group it by stack
  (see this stage's leak fix). On the STE: `heap at comm end` lines after
  every conversation, MEMMAP.TST adds the heap map there (80 holders);
  `tools/memmap.sh UQM.LOG` and diff two maps by function. What still
  grows from one conversation to the next after the fix is image caches
  (new_planar, make_pre for graphics first drawn on the trip - kept while
  the images are loaded), not leaks.
- Oracle: one glibc abort ("corrupted size vs. prev_size") while loading
  the lander's sounds right after loading a save in orbit; the ASan
  oracle (/home/claude/oracle/asan, build.vars -O1 -g -fsanitize=address)
  ran it clean and three reruns were fine - a thread race in the PC
  build, not chased.
