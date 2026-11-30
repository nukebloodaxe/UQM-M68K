# Stage 24

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 24 (17 Nov 2026, evening): the game can be played to its end -
  the last battle fought and won, the ending, outtakes and credits, all on
  the STE and identical to the original.** Stage 23's list, items 1, 2, 5
  and part of 3 and 4, plus what the new sessions and screens showed:
  1. **Memory: the last battle (and everything else in the adventure) has
     room now.** `MEMMAP.TST` now also logs what every resource takes from
     the heap ("res: N bytes for PATH"); that showed what the PC keeps
     loaded for the whole game once seen:
     * the **lander's graphics and sounds** (~200 KB: lander.snd alone
       102 KB) - now loaded at the first orbit (planets.c LoadPlanet), freed
       when the solar system is left;
     * `base/nav/orbview.ani` (**101 KB, never drawn by UQM 0.8.0** -
       LanderFrame[7] has no user): not loaded;
     * the **solar system's graphics** (~100 KB): freed when the system is
       left (also for an encounter or a battle), loaded again on return;
     * the **hyperspace graphics** (~110 KB): freed while a solar system is
       up;
     * `base/ui/playmenu.ani`: its first 39 frames are the 3DO menu's
       pictures (150 KB) - 1 x 1 stubs under the PC's text menus, loaded
       for real when Setup switches to the 3DO menus.
     Free heap, stage 23 -> 24 (free / largest block, KB): Sol's flight 479
     -> 906; the Sa-Matra's system 254/214 -> 827/737; a conversation's end
     there 259/51 -> 831/591; **the last battle's start: out of memory ->
     393-408 free**; Luna's orbit 411/393 -> 581/580; s03's last
     conversation 441/179 -> 991/332; a Kohr-Ah battle with six escorts
     427 free. Cost: +0.23 s on a return to a system (its graphics again),
     +0.6 s at a system's first orbit; a system's entry is 1.1 s *shorter*
     (5.26 -> 4.19 s: no lander data, no orbview). `NOLAZY.TST` = the PC's
     way, `PLAYFULL.TST` = all menu pictures.
  2. **The last battle** (s11_samatra) runs: IDENTICAL to the oracle. New
     `cheat god 1` + a Sa-Matra mode in `fight` (shoot the nearest shield
     generator, then fly into the gate): **s16_lastbattle - 20 123 battle
     frames, the eight generators destroyed, the bomb delivered, the ending
     starts: IDENTICAL on the STE and the oracle.** It is slow, though:
     ~75 ms a frame in real play (~13 fps; see Next, item 1).
  3. **s12_victory on the STE** (79 233 frames: last battle won by cheat,
     the three ending sequences, 15 outtakes, the credits, back to the main
     menu): **IDENTICAL**, no memory warning. The ending's **final slides
     seen in real time** (tools/autoplay/rt_victory.txt + rtburst.sh): in
     their own colours, subtitles fading (eval/stage24_ending_slides_rt.png).
  4. **Bug fixed: the outtakes had a blue block under the alien and no
     credits text** (credits.c, stage 9's own code): the screen copy is
     drawn in four parts around the outtakes window, and a clip
     rectangle's corner is the drawing origin - each part was drawn that
     much down / right. Now at its place: the credits scroll around the
     window as on the PC.
  5. **Bug fixed: the selected item of every in-game text menu was
     invisible** (Scan / Dispatch, Cargo / Devices / Roster, the Devices
     list, Outfit, Shipyard: a blank highlight bar) - the PC's selection
     text (light cyan) and selection bar (light blue) fall on pens too near
     each other, and stage 23's rule only acted on the very same pen. The
     rule now (agfx.c `atari_text_begin_on`): the background is the pen
     under 3/4 of 12 sampled points; text whose pen is that pen or nearer
     than 40000 (3/4/2-weighted squared distance) to it takes the pen
     nearest the **colour asked for** (font.c passes the context's colour:
     the backing only has its pen) among the pens far enough and on the
     same side of the background's brightness. The selected item is light
     grey on the blue bar, the status panel's date and the RU line bright
     green on dark green, "CAPTAIN" light blue (all as on the PC).
     `TXTCON23.TST` = stage 23's rule. The melee menu and the setup pages
     are pixel-identical to before.
  6. **Starmap** (pstarmap.c): the PC's grid (dark blue) and the **fuel
     range** (near-black disc) both fell on the black pen - no grid, and no
     way to see how far the fuel goes. Now the grid in the dark grey pen
     and the range as a dark red disc (`STARPC.TST` = the PC's colours).
     The grid's vertical lines are drawn once (the PC draws all of them
     again for each horizontal line: 121 window-high fills).
  7. **QuasiSpace's title bar** kept the last planet's name ("Earth") where
     the coordinates belong (stage 17's 4-a-second coordinates remembered
     the last ones drawn): LoadHyperspace forgets them.
  8. **The ending's flagship** (victory1, turning and shrinking): 2.2 -> 1.2
     s for its largest frames (`atari_rotozoom`: per row the run of pixels
     that lie inside the source - four divides - then no tests and no
     multiplies; 13 frames over 1 s -> 7). Same pixels (t_victory's shots,
     two new ones mid-turn). What stage 23 called the explosion's slow
     frames were these.
  9. **Fades of a banded screen** (comm, title, slides): each step
     converted 27 x 16 colours with three `__mulsi3` + `__divsi3` each
     (0.2 s a step) - 16-bit products and n / 255 by shifts now (exact).
     The "18 s before the first outtake" seen under autoplay was 61 such
     steps in the virtual clock's transition loop; in real play ~4-5 s
     (a conversation's start).
  10. **Conversations start 0.25-0.35 s sooner**: the player's font stays
     loaded from start-up (it was read and decoded for every conversation).
  11. **Hyperspace encounter screen**: the big planet picture (hyperspace's
     purple sphere: a grey ring and a blue blob in 16 pens) is ordered-
     dithered like the orbit maps (the dither now handles a transparent
     index). `NOENCDIT.TST` = off. Still greys and blues - there is no
     purple pen (known issue 2).
  12. **Setup**: Melee Zoom, Cutscenes and Slave Shields are hidden and
     forced (smooth zoom = scaled sprites, no 3DO movies, the shield throb
     is off since stage 11). The other 3DO choices work: s01 with the 3DO
     menus, pictogram scan, flat fonts and smooth scroll is IDENTICAL to the
     oracle with the same options (CFG= v OPTS=, see "Stage 24").
  13. **New sessions, all IDENTICAL on the STE and the oracle:**
     s13_allies (nine allies by cheat: five kinds of ship bought at the
     shipyard, the outfit screen's modules), s14_trade (the Melnorme: sell
     biological data, buy fuel, two technologies, information),
     s15_urquan (six escorts, a Kohr-Ah battle group met in hyperspace, a
     Chmmr Avatar fights), s16_lastbattle; t_menus / t_menus2 (melee menu,
     pickers, starmap, manifest, cargo, roster, game menu, settings: shots
     to look at next to the oracle's), rt_victory (real time).
  14. Start-up 0.6 s shorter (the aligned-blit self-test ran 56 cases:
     0.85 s; 14 now, SELFTEST.TST = 280).
  15. **A Real Time lander** (lander.c DoPlanetSide / ScrollPlanetSide):
     the lander's world is frame-driven at 35 Hz and a frame costs ~57 ms
     on 8 MHz, so it ran at half the PC's speed. With Setup's **Battle
     Speed = Real Time** the lander now keeps a 35 Hz schedule and a frame
     that is behind is logic only (at most 2 running: objects move,
     collisions and pick-ups happen, nothing of the surface view is drawn).
     Luna, real clock (tools/autoplay/rt_lander.txt): 203 frames drawn, 366
     logic only - the PC's speed at ~12 pictures a second; Smooth stays as
     it was (every frame drawn, ~17 a second, half speed). Not under
     autoplay's virtual clock (sessions unchanged). `NOLANDRT.TST` = off.
     **David: which should be the default?** (The battle's Real Time costs
     nothing when the STE keeps up, so "Real Time" as the shipped default
     would give the lander its true speed.)
  **Checks (final build):** see the end of "Stage 24" below.

## Next (written after this stage)

- **Next (after stage 24).** David to check in Steem: the in-game menus
  (the selected item readable everywhere), the starmap (grid, the red fuel
  range), a hyperspace encounter's screen, the status panel (date, RU at
  the starbase), entering / leaving solar systems and a first orbit (the
  loads moved there), **the lander with Battle Speed = Real Time**
  (Setup -> PC/3DO Compatibility Options), and the ending by `t_victory.txt` as AUTOPLAY.TXT
  without its `vtime` line (flagship approach, explosion, slides,
  outtakes with the credits around the window). Then, in order:
  1. **The last battle's speed**: ~600k cycles a frame in real play
     (~13 fps; 336k is 24 fps), profile of 290 frames mid-battle (39
     elements): collisions 272k (acoll_skip 183k - the pair scan is n^2 and
     the Sa-Matra's 8 generators, gate, turret, sentinels and comets are all
     tested against each other; apre1 123k), sprites 194k (29 stamps a frame
     at 6.6k: the Sa-Matra's big frames through the BLiTTER), erase 36k, the
     crew text 27k when hit. Ideas: skip pairs of the same owner that cannot
     collide before the box test (IGNORE_SIMILAR / the Sa-Matra's own
     parts), a per-frame sorted x list for the scan, the static Sa-Matra
     body drawn into the background. Real Time battle mode cannot hold 24 Hz
     there either (logic alone ~350k).
  2. **malloc is slow**: ~2300 cycles a call (best fit walks the whole free
     list), 2700 calls at a conversation's start = 0.77 s; a ship load,
     a system's entry the same way. An assembler walk, or size-class
     hints that pick the same block (the heap layout must not change:
     stage 16's figures depend on it).
  3. **More cheat sessions** (each ~10-20 lines; develop on the oracle, see
     "Stage 24" for the recipes): the story planets (Syreen, Chmmr, Mycon,
     Utwig / Supox, Pkunk, Slylandro gas giant), Devices in orbit (Sun
     Device, Ultron...), the Sa-Matra with the Ur-Quan *not* messed up
     (guard fleets), the game-over by date (`forwardToNextEvent` in
     uqmdebug.c), Super Melee's team editor + save / load of a team, the
     save list with several slots (t_menus2 stops before it: the Game
     menu's cursor path from the IP menu was not worked out), the
     shipyard's ship spin (special on a ship).
  4. Speed: the lander's frame itself (Real Time mode is at its 2-skip
     limit: ~420k cycles a drawn frame, logic ~120k), the take-off (~5 s), star-system entry ~4.2 s now, view
     changes ~1 s, orbit entry ~16 s, conversation start ~2.5-4 s
     (conversation text 1.8 s for the long ones, the alien's font, the
     alien's frames).
  5. The ending: the flagship's turning frames are still ~1.2 s (c2p of the
     whole turned box 0.55 s + the pass 0.5 s: an assembler pass straight
     to planar, or trimming the box's empty rows); the presentation's start
     4.5 s (victory1.ani + the flagship picture); victory2's .ani is 239
     single files (2.1 s: a bundle for base/cutscene/ending would do).
  6. (Not needed any more: the intro's heap was measured - t_intro with
     MEMMAP.TST: 704 KB free, largest block 608 KB with all its slides
     loaded. Known issue 3's "64 KB from failing" is from stage 12.)
  7. Known issues 8 (halo blit), real hardware, the palette items of known
     issue 2 (orbit view - Luna is pale green on the PC, grey here;
     shipyard, the encounter's purple sphere).

## Details: Stage 24 (memory by resource, the last battle won, menus' selected item, outtakes)
- **Who holds the heap, by resource**: `FLAGS=MEMMAP.TST` -> UQM.LOG "res:
  N bytes for PATH" at every resource load (getres.c loadResourceDesc;
  `atari_memlog`), next to the heap lines and the per-caller maps
  (tools/memmap.sh). `grep "res: " UQM.LOG | sort -k2 -n -r`. Largest in a
  game: playmenu.ani 250 KB (now ~100), newgame.ani 139 and title.ani 127
  (main menu, freed), uqm.ct 104 (colormaps), lander.snd 102, orbview.ani
  101 (gone), a comm's .ani 70-80, hyperstars.ani 63, segue.ani 55.
- **Lazy / freed data** (solarsys.c `ste_nolazy`, InitSolarSys,
  UninitSolarSys; planets.c LoadPlanet; lander.c LoadLanderData;
  globdata.c `atari_load_playframe`; gfxload.c `atari_cel_stub_n`):
  UninitSolarSys frees the lander and IP data but **keeps SysGenRNG**
  (names are generated after it and outside systems). FreeLanderData /
  FreeIPData / FreeHyperData zero their pointers and the loaders test
  them, so anything may free them when it is not in that screen.
  `atari_cel_stub_n = n` before a LoadGraphic makes the .ani's first n
  frames 1 x 1 stubs (no file read; a bundle's entries are stepped over).
  setupmenu.c reloads PlayFrame when the menu style changes with a game
  loaded.
- **Text contrast** (agfx.c): `atari_text_want` (font.c: the context's
  foreground colour), `TXT_FAR` 40000, `PEN_D` (3/4/2 weights), `PEN_L`.
  Pen distances worth knowing (default palette): cyan / light blue 37570
  (too near), green / dark green 41616, grey / dark grey 41616, red / dark
  grey 83232. Not applied in comm bands, over picture palettes, to traced
  text, or when no pen covers 3/4 of the sampled points (text over a
  picture).
- **Credits around the outtakes** (credits.c): `s.origin = -part.corner`
  for each of the four clip rectangles. General rule: **a context's clip
  rectangle moves the drawing origin to its corner.**
- **atari_rotozoom**: sx / sy start per row by adding bx / by (no
  multiplies); the inside run [lo, hi] from the four bounds of sx + ax x
  in [0, w << 16) and sy + ay x in [0, h << 16) (floor / ceil with the
  signs spelt out); `rp[]` row pointers (malloc'd per call).
- **fade_word**: `DIV255(n)` = (n + 1 + (n >> 8)) >> 8, exact for n <=
  65025 (checked for all n on the host). push_palette's own 16 colours
  still divide (16 a step).
- **Dither with transparency** (planar_of): `c->dither && !cmap`; pixels of
  the transparent index get pen 0 and a clear mask bit. encount.c turns
  dither on for `planet[0]` at the encounter screen (the battle after it
  draws the same frame dithered).
- **Autoplay** (autoplay.c, both builds; oracle branch commit 598a675):
  `cheat god 1` (fight_steer keeps player 1's crew at 40+), `fight` in
  IN_LAST_BATTLE: target = the nearest element of player 2 with mass
  MAX_SHIP_MASS * 10 (a shield generator; 15 hits each), thrust beyond 120
  px, fire when aligned; no generator left: thrust into the Sa-Matra (the
  gate wins when BOMB_CARRIER is set: `cheat gs UTWIG_BOMB_ON_SHIP 1` +
  CHMMR_BOMB_STATE 3 as in s11). s11's oracle run changed with it (9806
  frames now). After changing autoplay.c: copy it to the oracle tree
  (/home/claude/oracle/tree/src/uqm/), `./build.sh uqm` there, commit on
  `oracle`, and **delete the cached oracle runs it affects**
  (/tmp/ap_o/<session>).
- **Session recipes learnt**: the starbase menu from a save: down = Outfit,
  2 downs = Shipyard; shipyard: down (escort slot 0), then per ship `right`
  (next slot), select (the ships for sale), right x n, select (buy: crew
  mode), up x k (hire), select (leave crew mode); cancel leaves the slots;
  from DoShipyard down down select = exit, then up + select = Outfit;
  Outfit: down + select = modules, select = the list, down = next type.
  Melnorme: `cheat pos` must come *after* hyperspace is reached; the ship
  can be at another planet than last time (AP_TRACE=1 on the oracle logs
  "ipgroup race 12 ... sys_loc N": `ipgo N-1`); menus: 10 x first response
  reaches "I have some data on alien lifeforms" (0 sells), then purchases
  (0): fuel (0) -> 1 / 5 / 10 / 25 units / fill / done (5); technology (1)
  -> buy (0) / no more (1); information (2). To see a conversation's menus:
  select by hand + `until DoTalkSegue` + `until DoCommunication` + `shot`
  per step. The starmap's cancel returns to DoIpFlight, not the menu.
  A hyperspace encounter's picker: left of the flagship = the first
  escort. `OPTS="--menu=3do --cscan=3do --font=3do --scroll=3do"` for
  oracle.sh = `CFG=` a UQM.CFG with `textmenu = BOOLEAN:false`,
  `iconicscan = BOOLEAN:true`, `smoothscroll = BOOLEAN:true`,
  `textgradients = BOOLEAN:false` for strun.sh.
- **Tools**: tools/profap.sh needs `$PRG.elf0` next to the PRG (use
  port/dist/UQM.PRG). The container here ran Hatari ~5x faster than the
  earlier notes say (s03 in 100 s, s12 in 4 min, gcc in 8 min).
  allcheck.sh's oracle cache is /tmp/ap_o/<session name>.
- **The intro's heap** (stage 12's worry, hard-won fact "~64 KB from
  failing"): measured now - `t_intro.txt` (New Game with the whole
  slideshow; the other sessions cancel it) is IDENTICAL to the oracle, and
  with MEMMAP.TST intro.c logs the heap after each presentation's pictures:
  title.ani 1020 KB free / largest 920, intro.ani 704 / 608. MEMMAP's
  "res:" lines carry "(free N KB, largest N KB)" too.
- **t_orbits** (Jupiter, a moon of it, Saturn, a moon, Neptune: gas giants
  and two more surface types): IDENTICAL to the oracle, orbit entry 12.3-
  12.9 s (gas giants) / 18.5 s (moons). eval/stage24_orbits.png (oracle
  above): the gas giants read well; the two **dark green moons come out
  ragged** - map colours darker than about (.., 45, ..) take the black pen
  alone (ap_pair's dither-noise penalty beats a sparse black / dark green
  mix), so the dark regions of the sphere and the map are holes. Lowering
  the penalty when both pens are dark would give a dotted disc instead;
  not done without a look at it (known issue 2, the orbit view's palette).
- `tools/profkids.py HATARI.LOG SYMFILE FUNC`: a function's callees from a
  CALLERS=1 profile (its cycle column did not add up to profcalls.py's
  inclusive figure for the parent - calls are right, cycles to be checked).
- **Real Time lander**: `ste_lander_sched` (+= PLANET_SIDE_RATE a frame,
  restarted when 8 frames off), `ste_lander_skip` (set by DoPlanetSide
  only: landing, take-off and idle frames always draw), `STE_DRAWN (X)`
  around the lander's own draws; BuildObjectList, CheckObjectCollision and
  the counters (damage_index, NumFrames) run every frame; the scan map
  (RedrawSurfaceScan) is not redrawn on a skipped frame; the cargo ticks
  and crew dots drawn by the logic go to the screen as any draw outside an
  arena frame. UQM.LOG: "lander: real time, N frames drawn, N logic only".
  It sits at the 2-skip limit on Luna (draw ~55 ms + 2 x ~15 ms): cheaper
  logic frames or a cheaper draw would lift the picture rate.
  `rt_lander.txt` + `rtburst.sh ... landing 12 0.25 2 back 1 0.1 1` (the
  second key keeps Hatari alive until the log line is written; CFG= a
  UQM.CFG with `atari_realtime = BOOLEAN:true`).
- Test hooks (stage 24): NOLANDRT.TST, NOLAZY.TST, PLAYFULL.TST, TXTCON23.TST,
  STARPC.TST, NOENCDIT.TST; MEMMAP.TST also logs resources.
- **Checks (final build; the Real Time lander was added after the 17-
  session run: s01-s08 + s16 run again on it, see the last line):**
  **s01-s16 and t_victory (17 sessions)
  IDENTICAL on the STE and the oracle** (tools/autoplay/allcheck.sh with
  EXTRA="s09_salvage s10_quasi s11_samatra s12_victory s13_allies
  s14_trade s15_urquan s16_lastbattle t_victory"; t_intro and t_orbits
  too; s03's save
  byte-identical; every run: border switch 50-50, 0 late; no "out of
  memory" line in any log; one oracle run - s05, after a load - died in the
  oracle's known sound race and was re-run). t_comm's 9 shots and
  t_victory's 9 pixel-identical to the builds before the font / rotozoom
  changes; t_menus, t_menus2 same dumps as the oracle. dbench state
  hashes unchanged (14 e5a1c0da, 14 d3f27555, 14 d56ac72e), 36.3 fps;
  melee menu at 14.1 s (stage 23: 15.2), 990 KB free there; a real-time
  melee shot and a real-time Sol -> Luna orbit -> scan run clean. Shots:
  eval/stage24_text_menus.png (stage 23 above, 24 below: the selected
  menu items, the date, QuasiSpace's title), stage24_menus.png (oracle
  above, STE below: starmap, cargo, roster, settings),
  stage24_ending_slides_rt.png (real time), stage24_encounter.png,
  stage24_lastbattle.png, stage24_shipyard_before.png (stage 23's
  shipyard: the RU line and "CREW(3)" as they were).
  Final build (with the Real Time lander): s01-s08 and s16 IDENTICAL
  again, s01's shots pixel-identical, dbench the same hashes and 36.3 fps;
  the lander in real time in both modes (rt_lander: border switch 50-50, 0
  late).
  Environment notes: as stage 23's (gcc build, the uqm-ste symlink, the
  ROM, `git -C port worktree prune`); the oracle tree's autoplay.c must be
  this stage's (branch `oracle` has it).
