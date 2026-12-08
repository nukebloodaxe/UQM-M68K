# Stage 55

## Status entry

- **Stage 55 (8 Dec 2026): release preparation - David: "tidying and
  making sure nothing evil lurks".** (**UQM.PRG only**; UQM.PAK,
  MUSIC.PAK, SURF.PAK, MAINMENU.PAK unchanged; game/README.TXT and
  game/COPYING new.) Every earlier stage ran on one machine: Hatari's
  STE, 4 MB, TOS 1.62, booted in low resolution, with a complete game
  folder. Stage 55 looked at what a player's machine and folder can
  differ in, and what happens when the game fails.
  1. **What was evil** (each probed on stage 54's PRG with
     tools/hprobe.sh):
     * a **2 MB STE**: two bombs, a black screen, the game's interrupt
       handlers left installed (the machine hung);
     * **no UQM.PAK**: straight back to the desktop, the reason only in
       UQM.LOG;
     * **a medium-resolution desktop** (common on colour monitors): the
       game never set the resolution - 4 planes drawn into a 2-plane
       mode. Hatari always boots low, so no session showed it;
     * **no machine check**: an ST, TT or Falcon would crash; a Mega STE
       at 16 MHz (or with its cache on) would run the cycle-counted
       border and band code at the wrong speed;
     * **any CPU exception** (bus / address error...): TOS's bombs with
       the game's VBL, Timer B, Timer C and ACIA handlers still in place
       - a hang, nothing logged.
     A truncated MUSIC.PAK, a write-protected disk and a missing SAVE
     folder were found harmless or nearly (below).
  2. **The start-up guard** (amain.c `atari_preflight`, called by main
     before atari_startup): monochrome monitor (Getrez () == 2) -
     refused; the _MCH cookie must be 0x00010000 (STE) or 0x00010010
     (Mega STE) - else refused; UQM.PAK must open; free memory (Malloc
     (-1), the program already loaded): under 1 800 000 bytes refused
     ("needs a 4 MB STE", with the figure), under 2 500 000 a warning
     (a 4 MB STE has ~2 715 000 free here; AUTO programs and accessories
     take it) - Esc quits, any other key plays. Each message is on TOS's
     text screen (38 columns, fits low resolution) and waits for a key.
     Then low resolution is set (Setscreen) when the desktop was not in
     it; `restore_display` puts the desktop's back at the very end.
  3. **Mega STE** (hw.s `hw_mste_speed`): the speed / cache register
     $ffff8e21 is read under a temporary bus-error vector - present: the
     old value kept, 0 written (8 MHz, cache off), put back at the quit;
     absent (an STE: the read faults): nothing. It does not rely on
     _MCH, which TOS 1.62 would report as an STE. **Untried**: Hatari
     refuses TOS 1.62 as a Mega STE and no TOS 2.0x image or EmuTOS was
     at hand.
  4. **The crash handler** (hw.s `hw_crash_on` / `hw_crash_off`, `cr_*`;
     amain.c `atari_crash`): vectors 2, 3, 4, 5, 8 (bus error, address
     error, illegal instruction, division by zero, privilege violation;
     line-A and line-F are TOS's). On a fault: IPL 7, the exception
     frame and all registers recorded, a stack of its own (the planet
     pool's end - no BSS: BSS is heap), TOS's exception vectors back
     (a second fault goes to TOS's bombs), DMA sound off, the MFP's
     in-service bits cleared (a fault inside a handler would block
     TOS's Timer C under software end-of-interrupt), hw_exit, IPL 3,
     then C: UQM.LOG gets "crash: <what> at PC <pc> (text + <offset>;
     ref atari_startup = ...), SR, access address" and the registers;
     exit (3) runs the atexit handlers (the log, atari_shutdown), and
     the screen says what stopped the game and asks for UQM.LOG with a
     bug report. `tools/addr2sym.sh OFFSET 0` names the function.
     CRASHT.TST: an address error ~300 pumps in.
  5. **A fatal error's reason on the screen**: `atari_set_fatal` (first
     one wins; a crash replaces it) - UQM.PAK cannot be opened / is not
     this version's / is damaged / is incomplete (auio_pack_open now
     checks the file against its index: bit 31 of a size marks a
     directory listing); UQM's own fatal paths (log_showBox (true,
     true)) give "The game stopped with an error ... UQM.LOG". Shown
     after the machine is restored and back in user mode; test runs
     (atari_dev_run) do not wait for the key.
  6. **Packs and folders**: a sound pack shorter than its index says is
     logged ("an incomplete copy?") - such a pack was already harmless
     (the tunes past its end stop, those effects are silent; a seeded
     battle's state hashes are the same); **MUSIC.LOC** names the sound
     packs' folder (each pack looked for there first, then next to the
     program) - UQM.PAK is 32 MB and a 12517 Hz stereo MUSIC.PAK 120 MB,
     too much for one small partition; SAVE and TEAMS are made when
     missing (archive tools drop empty folders: saves failed silently);
     no stream writes when UQM.LOG cannot be created (a write-protected
     disk - stage 54 survived it too: libcmini ignores a NULL stream).
  7. **For players**: game/README.TXT (CRLF, 72 columns: what is needed,
     installing, the packs and their .LOC files, partition sizes,
     controls, the Atari STE options, what to do when something goes
     wrong, credits and both licences) and game/COPYING (UQM's: the GPL
     for the code, CC BY-NC-SA 2.5 for the content - the packs are that
     content converted). README-REPO.md brought up to date (the setup
     page's name, 66 oracle sessions, 60 Hz, Mega STE, the content's
     licence, MUSIC.LOC, the crash log).
  8. **Known issue 6b closed - it was never a dropout**: a soak (BENCH +
     CPU2, 294 000 frames, ~4.25 h of game time) logged 21 "starved
     fills" (the music ring empty at a VBL). The periodic sound line now
     gives the longest gap between polls and its call sites: 565 ms at
     most, against a ring of 2.6 s - no gap explains them. The cause:
     asnd_music_play set st_on before the first reads filled the ring,
     so a VBL during those reads found it empty and counted the tune's
     opening silence as a starve. Now counted once the ring is primed
     (`st_primed`): the same soak gives 0. The sound itself never changed
     (a capture against the pack: 0 bytes differ).
  9. **Audit, no change needed**: a warnings build (-Wall -Wextra) of the
     port's 107 changed files and the platform layer - 93 warnings, all
     benign (gcc's array-bounds false positives on absolute hardware
     addresses, MEM_TAG's intended [-3], implicit declarations whose
     types match, a pointer / int mix used as a truth value, pristine
     load.c's maybe-uninitialized); no debug key or cheat reachable
     without an autoplay script; the keyboard handler's overrun path;
     the LMC1992 put back to 0 dB at the quit; the rebuilt toolchain
     reproduces stage 54's PRG byte for byte but the compile time (5
     bytes).
  10. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 55).** David: copy **UQM.PRG**, and README.TXT /
  COPYING into the game folder you hand out. Try in Steem: start from a
  medium-resolution desktop (the game in low, the desktop's back at the
  quit); with Steem set to 2 MB (the refusal); with UQM.PAK renamed (the
  message). A release candidate needs, in this order: a real STE with a
  hard disk (UQM.LOG's "machine:", "disk:", "border:", "bands:" lines; a
  save, a load, a conversation, an orbit, a battle; the quit back to the
  desktop); a real Mega STE (or Hatari with a TOS 2.06 image: "machine:"
  should say "was 16 MHz, set 8 MHz"); the 60 Hz picture (stage 40).
  Then as after stage 54: hyperspace's drawn frame, the conversation
  start, the comm bands' splits; known issues 0c, 0d.

## Details: Stage 55

Reference: stage 54's shipped UQM.PRG (md5 124eb3ed8958dba4cce95632e37b0544)
with stage 54's game folder (UQM.PAK md5 528fee53bdbeb91d79c057261d8f319b).

- **The probes** (tools/hprobe.sh, Hatari STE TOS 1.62; the header of
  hprobe.sh lists the commands): 2 MB - "This game needs a 4 MB STE.
  Free memory now: 601 KB."; no UQM.PAK - "UQM.PAK was not found ...";
  UQM.PAK cut to 20 MB - "UQM.PAK is incomplete ..." (UQM.LOG: 20000000
  of 32433092 bytes); a 20-byte "UQMP" file - "UQM.PAK is not this
  version's pack ..."; MUSIC.PAK cut to 2 MB - the game runs, UQM.LOG
  "MUSIC.PAK is 2000000 bytes, its index needs 3527984"; MEDRES.TST (a
  medium-res desktop simulated) - the title in low resolution, "desktop
  resolution 1"; CRASHT.TST - six "crash:" lines, the exit lines after
  them (border, sound, disk), back to the desktop; --protect-hd on - the
  title, no UQM.LOG; SAVE and TEAMS removed - both made again; MUSIC.PAK
  in C:\MUS with MUSIC.LOC - "sound: MUSIC.LOC names C:\MUS\", the pack
  opened there.
- **The heap at start**: 2347 -> 2342 KB (the new code, ~5 KB; the
  crash handler's record is 82 bytes of BSS, its stack the planet pool).
- **Mega STE**: `hatari --machine megaste` with TOS 1.62: "TOS versions
  1.06 and 1.62 are for Atari STE only." The GitHub EmuTOS release was
  not reachable from the build machine.
- Test hooks (stage 55): MEDRES.TST (switch to medium resolution before
  the check: as if started from such a desktop), LOWMEM.TST (no
  low-memory warning), ANYMACH.TST (no monitor / machine refusal),
  CRASHT.TST (an address error ~300 pumps in).
- **Checks**: (UQM.PRG md5 104d67ae882b6db82421de5f49306a4f; UQM.PAK as stage
  53 / 54):
  * **73 sessions IDENTICAL to stage 54's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump; `prgcmp.sh` ALT=-, OLD = stage
    54's PRG, NEW = this stage's before MUSIC.LOC and the crash path's
    MFP clear; SAVES = s03's save made by OLD): 18666 dump lines; 348
    shots pixel-identical, 0 differ; "switch 50-50 bytes past the sync
    point, 0 late" in every run; no "out of memory".
  * Later builds against that one: with MUSIC.LOC and the MFP clear -
    s01_luna, s02_melee, t_comm, t_sell, t_lander, s14_trade IDENTICAL,
    30 shots pixel-identical; the final PRG (6b's count) - s01_luna,
    s02_melee, t_comm, t_intro, t_sell, s16_lastbattle IDENTICAL, 29
    shots pixel-identical.
  * All 764 "heap at" lines 4-5 KB below stage 54's, free and largest
    block alike (the layout otherwise the same); the heap at start 2347
    -> 2342 KB.
  * The seeded melee benchmark: 36.4 fps, state hashes as stage 54's
    (14 e5a1c0da, 14 d3f27555, 14 d56ac72e); with MUSIC.PAK cut to 1 MB
    the same.
  * Start-up: "heap at start" at t 0.35 s, was 0.22 (the pack index
    walked for its size check, the new checks) - of ~9.5 s to the title.
  * The crash probe with the final PRG: "text + 1ec94" ->
    `tools/addr2sym.sh 0x1ec94 0` = atari_main_pump+0x5c (the 68000's
    address-error PC is a few bytes past the faulting instruction).
  * Soaks (tools/soak.sh 900: unattended melees, BENCH + CPU2): ~291 000
    - 294 000 frames each, the heap steady (465-720 KB free, largest
    block 344-403 KB, no downward drift), 0 border misses, no warnings;
    starved fills 21 (before 6b's fix) -> 0; the longest poll gap 565-570
    ms. A sound capture of the seeded battle (SNDCAP.TST NOSFX.TST)
    against base/battle/battle.mod: 31.6 s, 0 bytes differ.
