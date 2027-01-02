# Tools and folder layout

(Moved out of HANDOFF.md in stage 38. Test hooks per stage: `grep -n "Test hooks" docs/stages/*.md`; the stage-3 list in docs/stages/STAGE-03.md "Battle drawing" names the battle ones.)

## Layout
```
tc/            toolchain glue: m68k-elf-gcc 13.3 (tc/build-gcc.sh builds it into
               /opt/m68k-elf from Ubuntu's gcc-13 source package, ~25 min on 2 cores)
               + the distro's m68k-linux-gnu binutils
  env.sh         source me: $CC68 (flags, include paths)
  link.sh        link objs + libcmini + 68000 libgcc -> TOS .PRG
  tos.ld         linker script (text/data/bss contiguous)
  build-libs.sh  builds tc/lib/{libcmini.a,crt0.o} (libgcc comes from m68k-elf-gcc)
  build-gcc.sh   builds the compiler
  cmini/         libcmini sources (github freemint/libcmini)
  src/           (stage-1 leftovers: lb1sf68.S, fpconv.c - not used any more)
  include/       header shims (stdint, inttypes, sys/stat, assert, math...)
tools/
  mkmods.py      (stage 73) MODULES.PAK from the content zip(s): the .mod files,
                 their first pass and gain (modref.py: Iron Seed's reference replay)
  mktiles.py     (stage 92) OUT.PAK MODULES.PAK CONTENT.zip...: every module
                 compiled to tile sets at 6258 and 12517 Hz, added to
                 MODULES.PAK (mkmods.py's first); its docstring has the
                 format. --only a,b, --wav DIR
  tiletest/      (stage 92) run.sh MODULES.PAK [name...]: atile.s in Hatari
                 against mktiles.py's play(), byte for byte, and its CPU
  mkhot.py       (stage 92) IN.PAK hot_title.txt OUT.PAK: the files read under
                 the title picture side by side at UQM.PAK's end - after
                 every mkpack.py
  research92/    (28 Dec) RESEARCH-92's tests: toscache.c (when TOS writes),
                 m.s / b.c (mixing loops timed)
  modtest/       (stage 73) run.sh MOD RATE HALF [SECS]: amod.s's CPU in Hatari
                 (modtest.s), OUT.wav; gen_amodtab.py: amod_tab.i. (stage 76)
                 env AMODDIR: another folder with amod.s + amod_tab.i (the
                 last stage's) - cmp the two OUT.wav
                 (stage 77) env NOPRE=1: the mixer without its scaled copies
                 (am_nopre); GAIN= a song's gain (MODULES.PAK's)
  dprof.sh       (stage 78) [N [SKIP]]: profile of N frames (300 after 100)
                 of dbench's seeded battle - unpaced, no idle (prof.sh's
                 paced melee is ~15 % idle polls) -> /tmp/prof.txt
  profloops.py   (stage 78) PROF NFRAMES [SYMS]: C functions by cycles a
                 frame, the part in their loops beside it (SYMS: the nm
                 list the profile was taken with; profx.sh: OUT/uqm.sym)
  profcomm.sh    (stage 76) OUT [SKIP [N]]: N conversation frames (DoTalkSegue)
                 after SKIP of SCRIPT (default autoplay/st_cmd.txt) profiled in
                 Hatari -> OUT/prof.sum; CALLERS=1 + profcalls.py
                 OUT/run/hatari.log N 60 /tmp/uqm.sym for the tree; a span:
                 BPON=f (its SKIP-th call) BPOFF=g NOFF=n (g's n-th call after
                 it), e.g. a conversation's start BPON=InitCommunication
                 BPOFF=DoTalkSegue NOFF=3 (SCRIPT=autoplay/t_comm.txt, SKIP 2).
                 Note: the callers table's "exclusive" counts the interrupts
                 that came inside a function - use the flat profile for that
  divtest/       (stage 76) run.sh [N]: port/src/atari/alibgcc.s against
                 libgcc's own __mulsi3 / __udivsi3 / __umodsi3 / __divsi3 /
                 __modsi3 on the STE in Hatari (edge pairs + N random)
  blittest/      (stage 76) run.sh [N]: ablit.s - ablit_mask's aligned loops
                 against stage 75's (ablit_noal), acopy_grp, ablit_maskx and
                 afill_cvm against C references, N random cases
  hatari-slow/   (stage 71) build.sh + cpu-div.patch: /usr/local/bin/hatari-slow,
                 Hatari 2.4.1 whose CPU cycles count double with env
                 HATARI_CPU_DIV=2 (a 4 MHz 68000 on the STE's 8 MHz bus,
                 video and MFP; DMA's and the BLiTTER's own cycles not
                 scaled). autoplay/strun.sh: env HATARI = the binary
                 (stage 82) HATARI_CPU_BURST=83,40: half speed for 40 of
                 every 83 cycles. (stage 85) acsi-model.patch: HATARI_ACSI=
                 us,ns a byte[,n]: an ACSI read takes real time, the burst
                 only while bytes move, every nth read never ends
                 (stage 89) acsi-model-2.patch: HATARI_ACSI=6800,650,0,2500
                 (answer us, ns a byte, lose every nth, + 0..us at random),
                 the read's INT at its end; HATARI_CPU_BURST=83,79 = ~52 %.
                 Stage 85-88's figures were wrong (STAGE-89)
                 (stage 90) acsi-model-3.patch: HATARI_ACSI_SEQ=1200,2600 (a
                 read that goes on from the last), HATARI_ACSI_SWALLOW=1
                 (stage 91) acsi-model-4.patch: HATARI_ACSI_MIX=40,20 (how
                 many reads that go on are quick / middling),
                 HATARI_ACSI_BUSY=n,us: after every nth write the drive is
                 busy saving, a command then loses it ("a write lost");
                 HATARI_ACSI_WRLOG=1
                 (stage 92) acsi-model-6.patch: HATARI_ACSI_ODD=90 (loads that
                 go on a little later are quick too), HATARI_ACSI_GLITCH=n
                 [,us] (an end signal in every nth read that is none:
                 "status 255"); the CPU no longer slowed while the drive is
                 only busy saving
  autoplay/st_dhark.txt  (stage 91) a session as DharkStar plays it: menus,
                 the whole intro, two talks. paths.sh's script now
  autoplay/fullsuite.sh  (stage 93) NEW.PRG [OLD.PRG]: **what a release has to
                 pass**: tunes.sh, rt_battle (real clock), every vtime
                 session with Modules against Pack; ~1 h
  autoplay/l200.sh  (stage 94) PRG [NAME...]: every vtime session at 240 lines
                 and in the 320 x 200 layout - the same game state (the
                 battle's zoom left out; s08_autopilot differs: its Starmap
                 cursor steps are pixels). Shots in R/NAME.200. ~20 min
  autoplay/t_l200melee, t_l200base, t_l200switch  (stage 94) pictures of the
                 menus, a battle, the starbase; Setup from 240 to 200 lines
                 and back while the game runs
  autoplay/tilechk.sh  (stage 98) PRG: with Modules and 6 kHz on DharkStar's
                 model, every tile set in memory against the file. 1 min
  autoplay/joytest.sh  (stage 98) PRG: the starbase's menu under IKBD packets
                 from both ports (mkjoy.py, rt_sbmenu.txt): steps, a mouse,
                 lost bytes, a lost interrupt. 3 min
  tilesum.py     (stage 98) MODULES.PAK UQM.LOG...: did a tester's tile sets
                 come whole off his disk?
  hatari-slow    (stage 98) HATARI_JOYRAW=file (both ports' contacts, two bytes
                 a frame), HATARI_DMARAW=file (every byte the DAC gets)
  autoplay/allships.sh  (stage 97) PRG OUTDIR [SHIP...]: each of the 25 ship
                 types by keys v the computer, with the PC original (OPP=n:
                 v another type); allships.py: its shots side by side. 12 min
  autoplay/t_pick.txt, t_load.txt  (stage 97) Super Melee's team editor, its
                 list of teams; MELEECFG= (strun.sh, oracle.sh): both teams
  autoplay/tprofcmp.py  (stage 96) DIR: after l200.sh, how long each screen
                 took at 240 and at 200 lines (UQM.LOG's tprof lines); the
                 dumps do not see time
  autoplay/t_modules.txt  (stage 96) shots of the outfit's list of modules and
                 of the shipyard (SAVES=an s03 save)
  autoplay/quitchk.sh  (stage 95) PRG [GAME]: the main menu's Quit to the
                 desktop - must end with Pterm (0). 1 min
  autoplay/st_dhark2.txt  (stage 95) with dharkstar.sh: the menus as DharkStar
                 uses them (Setup twice, a game left for the menu);
                 LOADLOG.TST lists each load's late colours
  autoplay/t_setup.txt  (stage 95) every Setup page and the menu after it
  recsnd.sh      (stage 95) SCRIPT OUT [FLAGS]: a session with Hatari's own
                 recording of the DMA sound (OUT/h/hatari.wav);
                 sndclick.py REC.wav: its level, clipping, clicks, holes
  sndtest/       (stage 95) SNDTEST.PRG: fixed sounds by the DMA chip alone
  autoplay/talkchk.sh  (stage 94b) OUTDIR [CRC]: every subtitle page of all 27
                 scripts at 240 and 200 lines, the same pixels, none cut
                 (talkcmp.py); CRC: the real talks' windows and lists of
                 answers too. Its own test build. ~25 + 40 min
  autoplay/introcmp.py  (stage 94b) DIR240 DIR200: t_introshots' / t_endshots'
                 pictures (BANDS=1), row by row
  autoplay/t_talk_ilwrath, _druuge, _yehat, _vux  (stage 94b) a talk looked at
  autoplay/tunes.sh  (stage 93) PRG: every tune played once to its real end
  autoplay/paths.sh  (stage 90) PRG [SCRIPT]: that model with Pack, Modules
                 and 6 kHz, each one's costs. Old and new PRG before every
                 release
  logseg.py      (stage 90) UQM.LOG...: borders lost and late splits by
                 parts of the game
  autoplay/dharkstar.sh  (stage 85) PRG OUT SCRIPT [FLAGS]: strun.sh on that
                 model of DharkStar's STE (env IMG = an ACSI image, GAME)
  autoplay/rt_seek.txt  (stage 86) the probe's talk rewound and wound on
                 (COMMTIME.TST: "ct:" lines, a talk's start and end by step;
                 modtest/run.sh PRESTEP=n: the scaled copies made as it plays)
  elf2prg.py     ELF -> PRG; relocations found by diffing two links
  mkpack.py      content zips -> UQM.PAK (PNG -> AIMG, WAV -> ASFX at the
                 DMA rate, dir listings; .mod left out). env RATE=12517|6258
                 (stage 36: PLN1 also for the starbase's and the save
                 screen's pictures - NOSBPLN=1: not; "PLNP" for the outfit's
                 and shipyard's - NOPLNP=1: not; stage 50: PLN1 also for
                 the flagship's hyperspace frames and the Umgah's / VUX's
                 weapons, and every base/ships .ani bundle up to 256 KB
                 streamed - NOHSPLN=1: neither, the pack is stage 49's;
                 ANIBLOG=1 lists the .ani files left out of bundles)
  cbplan.py      (stage 48) the aliens' frames converted through the comm
                 bands (_cbpl/<race>; mkpack calls it, NOCBPL=1: without):
                 for the kept pens the sessions show (CBCONV.TST's
                 "cbconv window" line; env CBPL_RESV, CBPL_TPENS,
                 CBPL_WX, CBPL_WY to make it for others)
                 (stage 53: build_sale - _cbps/<race>, the commander's and
                 the Melnorme's frames for the pens kept once a sale's
                 cargo display shows: cbplan.SALE, from CBCONV.TST's "the
                 panel's pens (grew), resv ..." in t_sell / s14_trade;
                 mkpack NOCBPS=1: without)
  mkorbit.py     (stage 49) every world's orbit palette, shade searches and
                 map dither pairs (_orbt/all; mkpack calls it, NOORBT=1:
                 without) by aplanet.c's own code on the host
                 (hostcheck/orbgen.c) from tools/orbraw.gz (the oracle's
                 orbdump, autoplay/orbdump.txt; ORBRAW=file: another);
                 alone: `python3 -I tools/mkorbit.py [ORB.RAW] OUT`
  deforb.gz      (stage 52) Earth's (a defined world's) orbit map colours
                 and counts as an orbdump record, type 254 - the STE's
                 DEFDUMP.TST at Earth (DEFORB.RAW, t_earth.txt); mkorbit.py
                 adds it to orbgen's input (NODEFORB=1: not)
  deflmap.gz     (stage 52) Earth's elevations and their light map (the
                 STE's DEFDUMP.TST: DEFLMAP.RAW); mkorbit.py makes UQM.PAK's
                 _orbt/defd from it (NODEFLM=1: not)
  orbraw.gz      (stage 49) the oracle's orbdump: each generated world's
                 orbit map colours and counts (seed, type, shielded, the
                 temperature's colour map), mkorbit.py's input
  mkmusic.py     content zips -> sound pack: MUSIC.PAK (every .mod rendered
                 + every .wav effect) or MUSIC3DO.PAK (3domusic zip,
                 --nosfx). env RATE=12517|6258, CH=1|2, SEP (MOD stereo
                 separation %, 80); --only a,b = only tunes whose paths
                 contain these, --wav DIR = WAVs to listen to
  mkmenumus.py   (stage 54) IN.wav|.ogg OUT.PAK: the optional main-menu
                 tune, MAINMENU.PAK - one tune "ste/mainmenu" in the sound
                 packs' layout, converted as the 3DO tracks (played whole,
                 looped from its start); env RATE, CH as mkmusic.py (the
                 variant of MUSIC.PAK). The stage tar's packs/mainmenu/
                 <variant>/ hold it made from David's UQM-Main-Menu.wav
  sndconv.py     the conversions (levels, filters, loop points)
  sndcap.sh      OUTDIR [flags]: seeded battle with SNDCAP.TST -> the first
                 ~400 KB of what went to the DMA ring (SNDCAP.RAW: 32 s
                 at 12517 mono, 16 s stereo)
  modflow.py     (stage 41) FILE.mod...: how each MOD ends - off its order
                 list, or with a jump back (then MikMod never ends it, even
                 played once: asnd_dma.c self_loop[] for those played once)
  (stage 50: SNDCAP.TST + CAPEND.TST = the last ~400 KB before the exit,
   a ring: rt_intro's end, the tune still playing at the last slide)
  (stage 41: SNDCAP.TST + CAPLATE.TST = the capture from 125 s after the
   first tune; autoplay/rt_intro.txt runs the whole intro for it)
  sndcheck.py    SNDCAP.RAW PACK path [out.wav]: the capture against the
                 tune (with NOSFX.TST: must be "0 differ"); stereo aware
  (GAME=dir: dbench, dball, sndcap, soak, rtshot, bench, frzcmp run with
   another game folder, e.g. one with another sound-pack variant)
  mksphere.py    (stage 28) the orbit sphere's set-up tables for UQM.PAK
                 (_sphere/geom, _sphere/tNNN), made by aplanet.c compiled for
                 the host (hostcheck/sphgen.c; needs `cc`); mkpack calls it
                 (NOSPHERE=1: without). Alone: the host check.
  gplhdr.py      (stage 31) the GPL notices: ROOT [--check] (see "Stage 31")
  mkrepo.sh      (stage 31) OUTDIR: the GitHub repository (UQM-M68K) as a
                 fresh git repo; README-REPO.md is its README
  repoadd.sh     (stage 42) PREV OUTDIR SINCE "MESSAGE": the repository
                 carried forward - PREV (last stage's repo or .bundle) +
                 port/'s commits after SINCE replayed under port/ + one
                 commit with tools/ tc/ docs/ ...; origin = GitHub. Shipped
                 as UQM-M68K-stageNN.tar.gz (with .git), not a bundle
  mksigil.py     (stage 30) the start-up sigil for UQM.PAK (_sigil/anim;
                 mkpack calls it, NOSIGIL=1: without) from
                 assets/SIGIL_SPIN.gif + slides.fon; alone: a preview sheet
  mksurf.py      (stage 27) SURF.RAW (oracle's surfdump, autoplay/surfdump.txt)
                 -> SURF.PAK, the optional planet-surface pack (stage 36:
                 the final terrain, 50 MB; FINAL=0: stage 35's, 36 MB)
  mkspeech.py    (stage 16) voice zip -> OUTDIR/<RACE>.SPK (env RATE,
                 --only races, --wav DIR)
  spkcap.sh      OUTDIR SPKDIR [flags]: New Game -> Hayes with SNDCAP.TST
                 and SPKDIR's packs -> SNDCAP.RAW (COMM=nn: another race)
  spkcheck.py    SNDCAP.RAW PACK.SPK [out.wav]: the pack's clips in the
                 capture, byte for byte (REP=2/4: stereo / half-rate pack)
  mkacsi.py      (stage 62) OUT.img [--size MB --start S --sector B --atari
                 --frag DEST] SRC[=DEST]...: an ACSI disk image for Hatari's
                 --acsi - one FAT16 partition (PC table, or --atari: an AHDI
                 root sector as ICD / AHDI read), folders copied whole,
                 --frag: a file in two pieces (needs mkfs.fat, mtools,
                 sfdisk)
  icdrun.sh      (stage 62) IMG OUT [TIMEOUT]: the game under ICD's driver -
                 a floppy with AUTO\ICDBOOT.PRG (env ICDBOOT) and
                 AUTO\ZRUN.PRG (icdrun/: runs C:\UQM.PRG), IMG on ACSI 0;
                 IMG holds the game folder (AUTOPLAY.TXT, test hooks,
                 LOWMEM.TST); OUT gets DUMPS.TXT, UQM.LOG, shots (mtools)
  steemtwice.sh  (stage 84) OUT [SECS2]: two runs of the game in one Steem
                 session, filmed; steem/lost.py FILM.mkv: the frames
                 without their bottom 40 lines (the start-up sigil's
                 ~230 count too: it is black there)
  soak.sh        SECONDS [flags]: unattended melees (BENCH + CPU2), last
                 heap / sound lines
  textbase.sh    where TOS loads the program's text -> /tmp/uqm.base, read
                 by the profiling/crash tools (0x12576 here)
  hrun.sh        Hatari headless run + screenshot at VBL n (logs hrun.log)
  hprobe.sh      (stage 55) NAME SECS VBL [hatari args]: a start-up probe in a
                 fresh folder (/tmp/pr/NAME) - env FILES (test hooks), PREP
                 (shell run in the folder: rm UQM.PAK, truncate a pack...),
                 PRG; the shot at VBL n and UQM.LOG's start lines. Its
                 header lists stage 55's checks (2 MB, no / incomplete
                 UQM.PAK, incomplete MUSIC.PAK, no SAVE, medium res, crash,
                 write-protected disk)
  (stage 50: autoplay/strun.sh HTRACE=gemdos = Hatari's trace classes into
   hatari.log - every GEMDOS call of a session, to count a path's disk
   calls; prgcmp.sh GAMEOLD=dir = OLD's game folder, so an old UQM.PAK
   can be compared with a new one)
  (stage 51: autoplay/rt_hyper.txt = t_hyper on the real clock (no
   vtime; SAVES= s03's save): with FPSLOG.TST UQM.LOG's "battle:" lines
   give hyperspace's frames run and drawn every 5 s - Real Time pacing
   skips drawing when behind, which the virtual clock never shows;
   LOGIC.TST under profx.sh profiles a frame not shown)
  (stage 52: autoplay/t_earth.txt = New Game -> Earth's orbit (PLANLOG.TST
   for its phases; DEFDUMP.TST writes tools/deforb.gz's and deflmap.gz's
   inputs), rt_earth.txt = the same on the real clock; t_sell.txt (SAVES=
   s03's save) = Hayes' mineral sale - CARGOSHT.TST shots CRGnn / CRGEND,
   SLOWSALE.TST a unit at a time though autoplay holds a key, CBCONV.TST
   the kept pens; shot2png.py with env BANDS=1 applies a shot's raster
   bands' table (stage 52 shots carry it): comm screens as the STE shows
   them - strun.sh passes BANDS through)
  (stage 54: autoplay/rt_menusel.txt = the main menu on the real clock,
   Super Melee selected - rtburst.sh key menu; rt_sell.txt (SAVES= s03's
   save) = t_sell on the real clock - key sale. The bursts' timing is
   loose under fast-forward (a run can pass the key before the burst
   starts, and a burst left running after the run blocks on the fifo:
   pkill it): for a check that must hold use autoplay shots -
   SALESHOT.TST (SALnn: the sale's black / message / reveal steps, shot2png
   BANDS=1) and MENUSHOT.TST (MNULEAVE: the screen as the menu leaves it);
   strun.sh links MAINMENU.PAK too when GAME has one)
  (stage 58: autoplay/rt_menu.txt = the title and the main menu on the
   real clock, ~60 s at the menu; with a MAINMENU.PAK in GAME and
   SLOWHD.TST / SLOWSTR.TST (L200.TST: 200 lines) UQM.LOG's "disk: late
   band splits during ..." and "video total: band splits" lines show the
   bands under disk reads; without a slow hook "late 0" is the baseline)
  (stage 83: autoplay/rt_menuwalk.txt = the main menu, 4 moves down and 4
   up, then Super Melee: UQM.LOG's "main menu:" lines; rt_setupwalk.txt =
   Setup and back twice (tprof's frames before DoSetupMenu, MENUTIME.TST);
   t_setupshots.txt = Setup's pages as shots. No vtime in them: the menu's
   idle time-out under autoplay's virtual clock went to the credits after
   one frame)
  (stage 20: autoplay/rtburst.sh + rt_probe.txt / rt_orbit.txt = real-time
   screenshot bursts, see "Stage 20")
  hplay.sh       scripted Hatari session via --cmd-fifo: wait/key/ff/shot/send
                 (play_melee.txt; profiling recipe in "Speed plan");
                 (stage 56) JOY=1: two real joysticks - `joy PORT HEX`
                 lines (port 0 = mouse port, 1 = joystick port; bits 1 up
                 2 down 4 left 8 right 80 fire) through Hatari's IKBD
  disptest/      (stage 57) disptest.c + build.sh: game/DISPTEST.PRG, the
                 game's hw.s with a test pattern - F1-F4 the four Display
                 choices, Left/Right the border switch's shift (hw_bsh),
                 the "video" counters live (for testers' real machines);
                 (stage 58) S saves the choice shown in UQM.CFG
  joy/           (stage 56) fakejoy.c (LD_PRELOAD for Hatari: two SDL
                 joysticks read from the 8-byte file $FAKEJOY; hplay.sh
                 builds fakejoy.so with cc), hatari-joy.cfg (both ports
                 "real": stick 0 -> port 0, stick 1 -> port 1). With
                 game-folder hooks MELEE.TST HUM2.TST INPLOG.TST: a
                 two-player melee driven by the sticks, UQM.LOG's "input:"
                 lines
  dbench.sh      deterministic battle benchmark [test flags...] (~50 s,
                 ends when the result is logged); PRG=other.prg for another
                 build
  dball.sh       dbench on the five scenarios, one line each (~4.5 min):
                 fps, slowest second, flip waits, state hashes
  memmap.sh      UQM.LOG -> who holds the heap (run with MEMMAP.TST)
  lbbench.sh     (stage 25) PRG OUT: the last battle benchmark (ms a frame)
  bench.sh       75 s real-time melee, 5 s fps log [test flags...]
  (dbench: KEEPLOG=file keeps the run's UQM.LOG; frzcmp: REFGAME=dir =
   the reference's game folder, e.g. with an older UQM.PAK)
  frzcmp.sh      REF.PRG NEW.PRG [flags]: freeze the seeded battle at frame
                 250 (or FRZ=1 FW=45 ... FRZ450.TST / FW=60 FRZ650.TST) and
                 compare the arena pixel for pixel. REFFLAGS="NOABATCH.TST"
                 = flags for the REF run only (old path vs new, same PRG).
                 Never run two Hatari scripts at once: the key presses
                 are timed and get lost under load.
  profx.sh       (stage 26) PRG OUT SCRIPT START N OFF: profile of an autoplay
                 session between two functions, text base found first
                 (stage 43: OFF may carry a hit count, "DoBattle :40" =
                 40 frames on from START; Hatari refuses ":1"; N may be ""
                 for the first call)
  prof.sh        Hatari CPU profile of N battle frames -> per-function %;
                 BP=func (start), BPOFF=func (stop, e.g. atari_prof_mark),
                 NOMELEE=1, FLAGS="X.TST Y.TST"
  profsum.py / profaddr.py   aggregate per function / per instruction
  profincl.py    (stage 36) DIR [N] [CALLERS]: inclusive cycles per function
                 of a profx.sh run, and the call edges out of CALLERS
                 (stage 43: DIR N NAMES in = the edges into NAMES - who
                 calls __divsi3 ("L2" is libgcc's __divsi3), memcpy, ...)
  hcrash.sh      on a CPU exception: registers + stack, mapped to symbols
  addr2sym.sh    Hatari PC -> function (text base 0x12576 under TOS 1.62)
  hdebug.sh      Hatari run that reports CPU exceptions (hdebug.log)
  rtshot.sh      PRG OUT.png [flags]: real-time melee (random ships, normal
                 pacing), screenshot ~20 s into the battle + its UQM.LOG
  hcrashplay.sh  GAMEDIR PRG SCRIPT: hplay-style session that stops in the
                 debugger on an address/illegal exception, dumps regs + stack
                 (3 bombs on screen = address error; map PC with addr2sym)
  align1.py      DWARF scan: byte-only structs (see "ABI trap")
  bitfields.py   DWARF scan: structs with bit-fields
  mklsurf.py     (stage 13) writes port/src/atari/alsurf.s (the lander
                 surface's cells, randoms, wrap copy): edit it, not the .s
  commfit.py     (stage 12) comm band fits: `_comm/<race>` for mkpack;
                 `python3 -I commfit.py CONTENT.uqm RACE OUT.png [H]` =
                 preview (original, 6/9/11 free pens). env COMMBAND (4)
  commshot.sh    NN OUT [flags]: New Game -> conversation NN (COMMnn.TST)
                 -> Return -> shots OUT-1/2/3.png + OUT.log (GAME=folder)
  mkmflash.py    (stage 83) the main menu's flash frames (5 items x 9, the
                 picture under each with its text added at -3/16..+3/16)
                 for mkpack: _mflash/all (NOMFLASH=1: none); `python3 -I
                 mkmflash.py content.uqm` prints its size
  scrpal.py      full-screen pictures with their own palettes (SCREEN_PICS;
                 used by mkpack; `python3 -I scrpal.py IN.png OUT.png [H]` =
                 preview, H = banded (stage 12); env NOSCRPAL=1 = none,
                 PICBAND=8 band height, PICBAND=0 = stage 8's one palette)
  (eval tools from stage 0: colours.py stequant.py bandquant.py meleepal.py)
port/          git repo: pristine UQM 0.8.0 src + Atari commits
  build.sh       incremental build -> port/dist/UQM.PRG (stage 53: a list
                 of cold files built -Os, NOOS=1: all -O2; a changed
                 #included .c is not seen - FORCE=1)
  src/atari/     the platform layer (see below)
eval/          stage-0 colour test sheets, stage screenshots
tools/autoplay/  (stage 14) scripted play: oracle.sh, strun.sh, check.sh,
               apcmp.py, build-oracle.sh, shot2png.py, sNN_*.txt sessions
               (s01_luna, s02_melee, s03_starbase, s04_hyper, s05_fwiffo,
               s06_encounter, s07_gameover, s08_autopilot, s09_salvage;
               s10_quasi, s11_samatra, s12_victory, t_victory = stage
               23's (cheats; SAVES= s03's save); s13_allies, s14_trade,
               s15_urquan, s16_lastbattle, t_menus, t_menus2 = stage 24's
               (SAVES= s03's save, t_menus none); t_intro (the whole
               intro), t_orbits (gas giants, moons), rt_lander; stage 25's:
               t_teams, t_saves, t_genocide (SAVES= s03's save), rt_genocide,
               b_lastbat (the last battle benchmark, tools/lbbench.sh);
               stage 27's: surfdump (oracle only: SURF.RAW for mksurf.py),
               t_setup (the setup page with Lander Speed, a shot);
               stage 28's: t_chmmr (SAVES= s03's save: the Sun Device in
               orbit of Procyon II, the Chmmr's two talks);
               stage 49's: orbdump.txt (oracle only: ORB.RAW for
               mkorbit.py and SURF.RAW, every star system's worlds - autoplay
               command `orbdump ORBPATH SURFPATH`);
               stage 46's: t_sbase2 (s03 with a second visit of the outfit
               and of the shipyard: no oracle run needed, compare two PRGs
               with prgcmp.sh; TPROF200.TST shows every 200 ms+ frame);
               stage 29's: t_worlds (SAVES= s03's save: 8 generated worlds
               in two systems, 4 gas giants);
               stage 30's: t_relics, t_burv, t_shofixti, t_devices (SAVES=
               s03's save: story worlds' reports, the Orz, Tanaka, the
               Devices list and the Ultron);
               stage 32's: t_ultron (SAVES= s03's save: Supox, Utwig and
               the Utwig group in one), t_land_helix / t_land_maidens /
               t_land_taalo (story landings with guards), t_lunaret, t_smap (New Game: out of Luna's
               orbit; the Starmap from a moon's orbit), rt_launch (real
               clock: the launch's timing line in UQM.LOG; rt_launch2: ~30 s
               in the scan menu, the wait at landing);
               stage 31's: t_vault, t_utwig, t_supox, t_pet (SAVES= s03's
               save: the Syreen vault, the Ultron at the Utwig / Supox, the
               Talking Pet), t_hw_<race> x 12 (mkhw.sh RACE SEED X Y PLANET
               [MOON|-] [sel]: a homeworld visit), t_land_egg0/1/2 (mkland.sh
               NAME SEED X Y PLANET [MOON|-] [KIND] [fight]: a landing);
               batch.sh PRG NAME... = sessions one line each (the oracle side
               cached in /tmp/ap/NAME/o, s03's save given to all but s01-s03
               / t_menus / t_intro); otry.sh NAME... = the oracle side only
               (rerun when the oracle dies part-way);
               stage 26's: t_races, t_races2 (SAVES= s03's save), rt_races /
               rt_races2 (real-time shots, rtburst.sh keys c_<race>); rt_victory = for rtburst.sh;
               stage 35's: blackcheck.py ROOT [MIN] [OUTDIR] (things the STE leaves
               black next to the oracle's shots, see "Stage 35");
               stage 38's: t_guards, t_guards2 (SAVES= s03's save: the Sa-Matra's
               guard fleets), t_ships (Super Melee: the five ship types the
               default teams leave out), abrun.sh PRG SCRIPT OUT "FLAGS"... (one session per set
               of test hooks: border / bands / disk lines side by side);
               stage 39's: rt_commend (rtburst.sh keys pre / talk /
               replay: the probe's conversation on the real clock, its
               start and its end - "Communications terminated");
               stage 40's: prgcmp.sh OLD.PRG NEW.PRG NAME... (no oracle:
               OLD v NEW at 50 Hz side by side, NEW again with ALT flags,
               default 60HZ.TST - dumps, shots, border lines; run
               s03_starbase first for the later sessions' save);
               stage 41's: rt_intro (New Game, the whole intro on the
               real clock: SNDCAP.TST CAPLATE.TST; a MUSIC.PAK with
               introx.mod), t_setup2 (the main setup menu and the STE page);
               stage 42's: prgcmp.sh ALT=- (OLD v NEW only, no third
               run), SAVES=dir (an s03 save made elsewhere);
               stage 43's: prgcmp.sh R=dir (the output folder, default
               /tmp/prgcmp: a second comparison beside a sweep);
               stage 34's: rt_moonkey (+ moonkey.sh, moonkey_plan.txt: real keys at the moonbase report), rt_moonbase (t_report on the real clock), rt_moon1 (the first landing to the moonbase, a key 60 frames in);
               t_report / t_lander / t_edge / t_hyper = stage 22's
               tests (t_hyper needs SAVES= s03's save); strun.sh
               SPEECH=1 links game/SPEECH in - real-time runs only)
assets/        (stage 30) SIGIL_SPIN.gif (David's publishing sigil)
README-REPO.md (stage 31) the repository's README (tools/mkrepo.sh)
game/          ready run folder: UQM.PRG, UQM.PAK, SAVE\ TEAMS\ (rebuild the pack with mkpack.py)
```

## Steem SSE (stage 63)
- **tools/steemrun.sh** SCRIPT OUTDIR [TIMEOUT]: an autoplay script in
  Steem SSE 4.2.1's Linux build on Xvfb - the game folder as Steem's
  GEMDOS C: with AUTO\ZRUN.PRG (tools/icdrun), booted from C:, Run clicked
  by xdotool, closed by tools/steem/xclose.py after "== quit"; DUMPS.TXT,
  UQM.LOG, TRACE.txt, last.png in OUTDIR. Real time. Env STEEM (default
  /home/claude/ctools/steem/Steem.SSE.4.2.1.Linux64 - from David's
  Compilers-TOS-Emulators-Disk-Tools tar), GAME, PRG, TOS (default
  Steem's tos.img: 2.06), FLAGS, SPEECH=1, DISP. Set-up: STAGE-63 "Tools".
  (stage 75) DUMPS.TXT reaches the host only when the game closes it, so a
  key cannot be waited for during the run: to watch it, grab Steem's
  window from the start - `DISPLAY=:99 ffmpeg -f x11grab -framerate 50
  -video_size 842x570 -i :99.0+200,220 -t SECS -c:v ffv1 cap.mkv` - and
  look for the conversation (probe talk ~45-90 s in). A script that ends
  in `quit` mid-game does not write "== quit": stop Steem by timeout.
  SUBCHK.TST (stage 75): the subtitle's text pixels checked after every
  comm animation step ("SUBCHK:" lines) - the way to catch frames drawn
  over the text; slow, a test only.
- **tools/steem/steem.ini**: the template (@STEEM@, @GAME@, @TOS@).
- tools/autoplay/st_cmd.txt (New Game -> the probe -> the Commander's
  first talk), st_melee.txt (main menu -> Super Melee's menu).

