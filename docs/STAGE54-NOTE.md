# UQM -> Atari STE: stage 54 note (8 Dec 2026)

Stage 54's full record is `docs/stages/STAGE-54.md` inside `uqm-ste-stage54.tgz`.

**Copy UQM.PRG.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged from stage 53.
**Optional:** `MAINMENU.PAK`, the main-menu tune (see below).

## What changed
- **Hayes' mineral sale no longer shows the colour mess first.** When the
  sale starts, the comm window and the cargo window go black at once. The
  comm window then shows "Preparing to offload minerals" while the colours
  are worked out. After that, Hayes and the cargo window appear together,
  already in their right colours. The message stays for at least about
  0.6 s so it can be read. At the Melnorme's, selling life data, it says
  "Preparing to transfer life data". The lowest part of the cargo window
  (the last row and the RU line) sits below the comm window's colour
  bands, so it uses the normal colours and stays visible.
- **The main menu goes fully black when you pick an item.** The selected
  text was being put back on the screen just after it had been cleared,
  so it stayed lit while everything else was black. It now goes black
  with the rest.
- **Main-menu music, as an optional drop-in.** Your UQM-Main-Menu.wav is
  converted into `MAINMENU.PAK`. It is a separate file and is not part of
  UQM.PAK or MUSIC.PAK. Put the variant that matches your MUSIC.PAK next
  to UQM.PRG. The four versions are in the tar under
  `packs/mainmenu/<variant>/`:
  - 12517m: 3.5 MB
  - 12517s: 7.0 MB
  - 6258m: 1.8 MB
  - 6258s: 3.5 MB

  The tune plays whole and loops. Without the file the menu is silent, as
  before (UQM 0.8.0 has no main-menu music). With it, the menu waits
  120 s before running the credits instead of 20 s, which is what the PC
  version does when a menu tune exists. A MAINMENU.PAK of another variant
  is ignored, and UQM.LOG says so. To use another tune:
  `python3 -I tools/mkmenumus.py TUNE.wav MAINMENU.PAK` (any WAV or OGG;
  `RATE=6258` / `CH=2` for the other variants).
- **Every big transition is about 11 ms quicker.** These are starting a
  conversation, entering a system or hyperspace, leaving orbit, and the
  starbase's screens. This comes from copying back the grey frame around
  the screen faster.

## Worth a look in Steem
- Sell minerals to Hayes: black, the message, then Hayes and the cargo
  window together.
- Pick each main-menu item: the screen should go black with nothing left
  on it.
- The main menu with MAINMENU.PAK next to UQM.PRG.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk: the "disk:", "border:" and "bands:"
  lines in UQM.LOG.

## The repository
`UQM-M68K-stage54.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 53's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and
push from GitHub Desktop. If you've committed anything yourself on top of
stage 53, copy everything except `.git` over your clone instead, then
commit and push as usual.
