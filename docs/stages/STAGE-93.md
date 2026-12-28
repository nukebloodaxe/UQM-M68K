# Stage 93

## Status entry

- **Stage 93 (28 Dec 2026): a battle won by the Vindicator ended again with
  Modules.** David in Steem, stage 92, Modules: "the first battle does not
  finish after taking out the Ilwrath ship". **UQM.PRG only** (UQM.PAK and
  MODULES.PAK are stage 92's).

  A battle waits for the winner's victory tune (tactrans.c new_ship,
  readyForBattleEnd). st_mix mixes whole longs; a tune whose last piece was
  2 bytes never came to st_eof, asnd_music_playing () said 1 for good.
  flagship.mod: byte 40548 of 40550. His log: 5081 starved fills.
  - **Since stage 73**, 15 modules played live: the tunes of the Vindicator,
    X-Form, Terminator, Guardian, Avatar, Mauler, Skiff, Marauder, Stinger,
    Torch, Scout, Dreadnought, Intruder, Broodhome, Nemesis. Stage 92's tiles
    all end; his battle had too little memory for them and played live. Never
    with Music Pack.
  - Fix: fewer than 16 bytes left is the end (st_mix). And a net: a tune
    played once is over after 1.25 times its length + 3 s, whatever the sound
    does (mlast; a pause is not counted), with a line in the log.
  - UQM.LOG: "a tune played once (3.2 s, live) over after 3.5 s", 30 at most.

  **Why no test saw it.** The scripted sessions run on a virtual clock
  (vtime), where autoplay_music_playing takes a tune's length from VLEN.TXT
  and never asks the sound code. New:
  - autoplay's "tunes" + tunes.sh: every module and pack tune of up to 25 s
    played once to its real end;
  - rt_battle.txt: to the starbase on the real clock, the Ilwrath battle won
    by the Vindicator;
  - **fullsuite.sh NEW.PRG [OLD.PRG]**: both, and every vtime session with
    Modules against Pack. One command, about an hour, "FAILED" or not. For
    every release.

## Checked
- fullsuite.sh, 80 tests, all pass: every tune (Pack,
  Modules, 6 kHz, the last two also mixed live: 29 tunes each, 0 bad);
  rt_battle with Pack, Modules, 6 kHz and Modules mixed live; 71 vtime
  sessions with Modules, their dumps identical to Pack's with stage 92.
- tunes.sh also with the 6258 Hz mono and stereo packs: 0 bad.
- The same build without the fix: the tune at byte 40548 of 40550 and the
  battle waiting, until the script pressed the key to warp out. With it, over
  after 3.5 s.
- t_sell had stopped with "too many responses" since stage 52 in every build;
  prgcmp.sh called that IDENTICAL. The script is right now, and the suite
  asks for "== quit 0" as well.
- The model of DharkStar's STE, st_dhark: late colours 44-124,
  borders lost 16-27, a talk's frame 37-38 ms; stage 92 on the same timings
  60-122, 19-22.
- **David, Steem SSE, Modules (28 Dec, 16 minutes):** the battle ends: the
  Ilwrath's tune over after 4.5 s (4.4, tiles), the Vindicator's after 3.2 s
  (3.2, live). Then the starbase, shipyard, outfit and a sale. 887,717 splits,
  0 late; no border lost; mixing 2 % of the CPU (19 % in his stage 92 log); 5
  starved fills.
- Not on a real STE.

## Mistakes to keep in mind
- "All sessions identical" says nothing about what the test clock replaces.
  What vtime answers for: PLRPlaying, SoundPlaying, ChannelPlaying, alarms,
  sleeps.
- The first reproduction passed: the session had more memory than David's and
  took the tiles. NOTILES.TST is part of the suite now.

## Next
- UQM.LOG's first line says "compiled Dec 22" in every build since then: only
  uqm.c's date. The stage's number belongs there.
- 5 starved fills in David's log (~0.2 s of silence), place unknown:
  STARVLOG.TST says where.
- The heap's largest block falls from 593 to 184 KB by the end of the first
  talk and stays there (733-939 KB free in all).
- As STAGE-92 "Next".
