# Stage 32

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 32 (24 Nov 2026): David's two Steem findings fixed; the landing
  wait mostly gone.**
  1. **The lander's launch** (the top window, the lander flying down to
     the planet and back up): it was on screen 10 ms of the 2.66 s launch
     (each frame drew the whole sphere on the screen on display between
     putting back the lander's box and stamping it). Now the sphere is
     drawn once and kept in the transition screen; a frame puts back only
     the lander's last box and stamps the next: **1.42 s (PC 1.27 s), the
     lander on screen 1.2 s of it.**
  2. **Wrong colours after an orbit** (the status panel's ship edge, the
     date box): what was drawn in the status panel while an orbit's own
     pens were on kept pens from their LUT, which are green / cyan / brown
     again in the default palette (Luna: the date box came back solid
     green without its text). The panel is now drawn again when the orbit
     ends, if it changed during it. **The Starmap opened from orbit** was
     drawn in the moon's pens too (an olive grid): it now has the default
     pens and the orbit's come back after it.
  3. **The lander's surface is made in the orbit's spare time** (it
     depends on the planet's map only, not on the site): before, only
     while the site was picked, so a quick pick waited ~10.4 s at
     landing. Now it is made from the orbit menu on - in every sleep's
     spare time, and in the menus' input loops (which spin, they do not
     sleep) with a quarter of the time while it is unfinished: the sphere
     turns at the same speed, ~9 frames a second instead of ~12 until the
     surface is done (~40 s of orbit menu). Someone who autoscans and
     dispatches after ~30 s: **waited 10.4 s -> ~2 s at landing**; after
     ~100 s: 5 ms. The scans themselves take the same time (2.7 / 1.9 /
     2.4 s).
  4. **The Ultron's story in one session** (open item 1): `t_ultron` -
     the broken Ultron shown to the Supox, then (cheated whole) given to
     the Utwig, and the group of Utwig ships that meets the flagship on
     the way out of their system: Converse, their talk. IDENTICAL (394
     lines); `eval/stage32_ultron.png` (PC above, STE below).
  5. **Three more story landings** (open item 4's list): `t_land_helix`
     (the Aqua Helix: Thraddash patrols fought on the way in, the pick-up),
     `t_land_maidens` (the Shofixti maidens: VUX patrols, the pick-up),
     `t_land_taalo` (the Taalo protector on a moon: the Orz guards, after
     which the game goes straight into orbit). All IDENTICAL. Autoplay:
     `cheat gs HELIX_UNPROTECTED`, `ZEX_IS_DEAD` (oracle branch, cherry-
     picked; the oracle rebuilt).
  6. Checks: **all 53 sessions IDENTICAL** to the oracle (stage 31's 51 +
     t_lunaret, t_smap; t_ultron and the three landings the same on the
     final build, with t_pet, s01, t_smap, t_land_egg2 again), border 50-50 / 0 late everywhere, no "out of
     memory"; dbench 36.4 fps, hashes 14 e5a1c0da, 14 d3f27555, 14
     d56ac72e (unchanged). Details in "Stage 32"; picture
     `eval/stage32_pens.png`.

## Next (written after this stage)

- **Next (after stage 32).** David to check in Steem: a landing (the
  lander flying down to the planet in the top window, and back up after
  take-off), leaving a moon's orbit (the status panel's ship and date box
  in their usual colours), the Starmap from orbit (its red grid); from
  stage 31: the start-up (the sigil from ~0.3 s) and the repository
  (`UQM-M68K.bundle` -> GitHub). Then:
  1. (Done in stage 32: t_ultron.)
  2. Orbit entry (~3.0-3.5 s) and conversation start (~1.65-1.85 s), as
     stage 30's list; hyperspace is bound by the BLiTTER's bus time for
     its ~24 star stamps a frame (stage 31): only fewer or smaller blits
     would help (e.g. stars of 1-3 pixels plotted, or the erase skipped
     where the window is black).
  3. The last battle (~13.7 fps); more sessions (the shipyard's ship
     spin, Super Melee's team editor; done in stage 31-32: the egg cases,
     the homeworlds, the Aqua Helix, the maidens, the Taalo protector).
  4. (Stage 32) David's view of the orbit menu while the lander's surface
     is made (the sphere at ~9 frames a second for ~40 s): if too choppy,
     a smaller share (plangen.c ls_bg_job_: `owed = (now - last) / 3`) or
     LSNOSLICE.TST's way as the default; perhaps a setup option.

## Details: Stage 32 (the lander's launch, the orbit's pens and the status panel, the Starmap from orbit, the surface in the orbit's spare time)
- **David's two Steem findings** (after stage 31, 24 Nov 2026): "the
  animation of the lander going to the planet/moon (top window) is dropping
  so many frames I almost don't see the lander going to it"; "when
  returning from some moons to the navigation map, the Main ship sometimes
  has the wrong colours on the ship edge (green etc)".
- **The launch** (lander.c AnimateLaunch, LanderFrame[5] going down,
  LanderFrame[6] coming back; 28 / 20 frames at 22 a second on the PC):
  * Cause: every frame the PC copies the lander's last box back from the
    extra screen, draws the whole sphere and then the lander, in one batch.
    Here these draws go to the screen on display (stage 20: CPU blits
    there), and the sphere's blit took most of the frame: the lander was
    on screen only between its stamp and the next frame's repair.
    Measured on the real clock (rt_launch, below; 200 Hz counter): **2655
    ms for the 28 frames, the lander on screen 10 ms of it.**
  * Now (`#ifdef __ATARI__`, before the PC loop): the sphere drawn once,
    the planet window (stars + sphere) copied into the **transition
    screen** (free here: ScreenTransition is synchronous, nothing is
    pending across the launch), then per frame only the last box back
    from it (`ste_launch_repair`, clipped to the window) and the next
    stamp. The sphere does not turn during the launch (no SPIN_ON_LAUNCH)
    so the picture is the PC's. **1420 ms (PC 1270), the lander on screen
    1195 ms**; drawing 185 ms in all (~6.6 ms a frame).
  * UQM.LOG: "lander launch: N frames in N ms (drawing N ms), lander on
    screen N ms"; NOLAUNCHFIX.TST = the PC's way, logged as "lander launch
    (PC way): ...".
  * Real-time Hatari bursts could not catch the launch reliably (the
    screenshots come late against the 1.4 s); the counter is the measure.
    The launch comes right after the site pick; the ~10 s surface wait
    ("lander surface: waited N ms at landing") comes after it.
- **The orbit's pens** (stage 27: six free pens 7, 8, 10, 11, 13, 15 move
  to the planet's colours at orbit entry):
  * Cause: whatever is *drawn* while they are on gets pens from their LUT.
    The status panel is drawn again in orbit (the lander's crew and cargo,
    a device, the date, the roster / manifest), and a grey that went to a
    free pen there is green / cyan / brown once the default palette is
    back. Seen in s01's Luna (t_lunaret): the date box came back a solid
    green with its text gone; the ship picture's edge the same way.
    Also: **the Starmap opened from orbit was drawn in the moon's pens**
    (Jupiter's moon: an olive grid instead of the red one), and after it
    the date box came back red (t_smap; eval/stage32_pens.png).
  * Now (planets.c): `ste_orbit_palette_on (pal)` (plangen.c, at the fit;
    keeps the pens and a sum of the status panel's screen area above the
    menu: agfx.c `atari_screen_sum`, groups 16-19, rows 0..RADAR_Y-1) and
    `ste_orbit_palette_off ()` (default palette; if the sum changed, the
    panel is drawn again: DeltaSISGauges (UNDEFINED_DELTA x3) +
    DrawStatusMessage (NULL); UQM.LOG "orbit pens off: status panel drawn
    again"). Off at the end of PlanetOrbitMenu (before the IP menu is
    drawn below it) and in FreePlanet; around StarMap () off, and on again
    (the same pens: the same palette version, the caches stay good) if the
    orbit view comes back. NOSTATFIX.TST: no panel redraw.
  * The orbit view itself is unchanged (pens, LUT, shades), so all
    sessions stay identical.
- **The lander's surface in the orbit's spare time** (plangen.c
  `ls_bg_job`, `ste_surf_bg`, `ste_surf_landable`; athread.c
  `atari_sleep_job`; planets.c PlanetOrbitMenu):
  * Stage 13 made it only in the site picker (`ste_surf_idle`); a quick
    pick waited ~10.4 s at landing ("lander surface: waited N ms").
    Stage 31 noted the scan menu has almost no spare time: true - the
    orbit and scan menus do not even sleep, DoInput spins (TaskSwitch ->
    input -> the rotation callback when due; a sphere frame is ~70 of its
    ~83 ms). Sleeps alone gave 1.1 s of the 10.5 s in 112 s of orbit.
  * Now `atari_sleep_job` (a hook) is called at every SleepThreadUntil
    (the spare time to 4 ticks before the wake time, 8 cells a slice,
    atari_pump between; a 12 ms slice at most every ~70 ms when there is
    none) and at every TaskSwitch (one slice, plus slices for 1/4 of the
    time since the last call while the loop is busy - 200 Hz ticks).
    On (`ste_surf_bg (1)`) while PlanetOrbitMenu's DoInput runs, for a
    landable world (not a gas giant, no shield, a TopoFrame); never in
    the Starmap (`ste_orbit_view_pens`: the surface's pm comes from the
    orbit's LUT), never while the lander has the surface (`ls_taken`, from
    ste_lander_surface to ste_surf_keep). ls_begin failing (memory) stops
    it for the orbit (`ls_bg = -1`); `ste_surf_squeeze` drops an
    unfinished background surface first (not inside ls_begin's own
    allocations: `ls_in_begin`). The picker's exit no longer drops the job
    (a later landing uses it). Freed with the planet (ste_lander_free).
  * Virtual clock (autoplay vtime): 32 cells at each sleep, none at
    TaskSwitch (machine time only: the surface is visual and frandom is
    used by nothing else, so the sessions stay identical).
  * UQM.LOG: "lander surface ready in the orbit's spare time (N ms of
    work, N ms since started)", "lander surface: waited N ms at landing
    (N ms made in the orbit's spare time)", "scan N: N ms (84 lines)"
    (each scan's own time). LSCHK.TST with it: "75 rows, 0 differ".
  * Measured (real clock, Luna, rt_launch / a variant with `wait 700` in
    the scan menu = ~30 s): waited at landing 10425 -> 1950-2110 ms
    (~9.3 s of the 10.5 s made before), the pause before the surface view
    16.8 -> 9.3 s; with ~100 s in the scan menu: waited 5 ms (15.7 -> 7.0
    s). Scans 2635 / 1880 / 2475 ms without, 2695 / 1870 / 2395 with.
    Autoplay's `wait N` counts input-loop frames: N frames take longer
    while the surface is made (not a game-time change).
  * NOLSBG.TST: stage 31's way (the picker only); LSNOSLICE.TST: spare
    time and one slice per TaskSwitch only (no quarter share).
- **t_ultron** (SAVES = s03's save): ULTRON_CONDITION 1, the Supox
  (7414,9124: talk 80 last), out to hyperspace, ULTRON_CONDITION 4, `cheat
  pos` near Beta Aquarii, the Utwig (encounter menu: Converse, talk 80),
  then `fly left 24` + `ipgo out`: the encounter menu ("Encounter at Beta
  Aquarii Planet I") with three Utwig ships - Converse, talk 80, back in
  IP. `cheat win` before each talk (a fight that would follow). Shots
  ult_sup, ult_utw, ult_utw2, ult_grp, ult_grp2. Oracle and STE
  IDENTICAL, 394 lines.
- **Story landings** (mkland.sh, then edited): Aqua Helix 2776,8673 planet
  0 (genthrad.c; `cheat gs HELIX_UNPROTECTED 1` stops the orbit's
  INFINITE_FLEET of Thraddash, the IP patrols are still met: `fight`);
  Shofixti maidens 4221,1986 planet 0 (genvux.c; `cheat gs ZEX_IS_DEAD 1`,
  else Zex's conversation follows the VUX fight; `fight`); Taalo
  protector 3721,2619 planet 1 moon 2 (genorz.c; `fight` - after the Orz
  guards the game enters the orbit itself: the script waits for
  DoPlanetOrbit instead of mkland's DoIpFlight + ipgo). Without the
  cheats / edits both sides failed the same way (scripts, not the port).
- **New sessions**: `t_lunaret` (s01 + out of Luna's orbit: IP shots),
  `t_smap` (New Game, Jupiter's moon, the Starmap from orbit and back,
  out of orbit; shots sm_orb1, sm_map, sm_orb2, sm_ip). Both start from
  New Game. `rt_launch.txt` (rt_lander up to the descent, `dump pick`
  before the site is picked; no vtime) for the launch's timing line.
- **Checks**: see the Status entry.
