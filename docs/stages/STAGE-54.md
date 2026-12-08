# Stage 54

## Status entry

- **Stage 54 (8 Dec 2026): David's three items - a sale's start black with
  "Preparing to offload minerals" while the colours are fitted; the main
  menu's transition all black; MAINMENU.PAK, an optional main-menu tune;
  and the status frame's restore at every big transition ~11 ms
  quicker.** (**UQM.PRG only**; UQM.PAK, MUSIC.PAK, SURF.PAK unchanged;
  MAINMENU.PAK new and optional.)
  1. **A sale's start** (Hayes', the Melnorme's; David: "a rather bad-
     looking pause which shows all the colour banding for Hayes and the
     cargo window just before it corrects"). Stage 52/53's sequence - the
     cargo display drawn (in the alien's band colours on its lines), its
     pens counted and kept, the alien converted and drawn again in pieces,
     the new band colours - now happens behind black: (a) before the cargo
     display is drawn every comm band is pushed black (the window and the
     panel on the window's lines; cargo.c DrawCargoStrings -> comm.c
     ste_comm_sale_black -> agfx.c atari_comm_sale_black); (b) once it is
     drawn, the window is filled black and the message drawn at its centre
     in PlayerFont, in a pen the panel does not use on the message's bands
     (atari_comm_sale_pen counts the pixels outside the window on those
     bands with acb_count; a pen the plain palette draws exactly, not
     black's); the bands then show that pen in a light colour on the
     message's bands and black everywhere else (atari_comm_sale_show): only
     the message is seen while the pens are counted and the alien's frames
     are made; (c) before the alien's redraw the message has stayed at
     least 0.6 s (30 VBLs, not under autoplay) and the bands go black again
     (atari_comm_sale_dark); (d) the alien drawn whole, the subtitle, the
     panel's fix pass, then the band colours at once (atari_comm_sale_end:
     the new ones if the pens grew, else the old ones pushed again - the
     window was black, so it is redrawn either way now). While the sale's
     black shows, cb_push does nothing (a colormap step or fade cannot
     reveal it early). The Melnorme's: "Preparing to transfer life data"
     (melnorm.c sets comm.c ste_sale_msg). NOSALEBK.TST: as stage 53;
     SALESHOT.TST: an autoplay shot at each step (SALnn). The lines below
     the window (the cargo display's last row and the RU line) are outside
     the bands - plain palette, drawn right - and stay visible.
  2. **The main menu's transition** (David: "the selected text remains when
     the rest turns black"): RestartMenu faded the banded picture out and
     cleared the screen (atari_pic_palette_leave), and only then ended the
     flash - Flash_terminate puts the flashing item's own picture back, so
     the selected item stood on the black screen in the plain colours
     through the 0.5 s fade. The flash now ends before the leave (restart.c).
     MENUSHOT.TST: an autoplay shot as the menu leaves (MNULEAVE: all
     black).
  3. **MAINMENU.PAK** (David's UQM-Main-Menu.wav as an optional drop-in):
     UQM 0.8.0 asks for `music.mainmenu`, which no package has (the menu is
     silent on the PC too). tools/mkmenumus.py makes a one-tune sound pack
     (the "UQMS" layout of MUSIC.PAK, content path `ste/mainmenu`,
     converted as the 3DO tracks: resampled, levelled, played whole and
     looped from its start); the sound kernel opens it as its third pack
     (asnd_dma.c pack_name[2]; another variant than MUSIC.PAK's is ignored
     with a log line, as MUSIC3DO.PAK); restart.c plays it where
     LoadMusic (MAINMENU_MUSIC) gives nothing. With the tune the menu waits
     120 s before the credits, as the PC does with a menu tune (20 s
     without). The four variants from the WAV (281 s): 12517 mono 3.5 MB,
     stereo 7.0 MB, 6258 mono 1.8 MB, stereo 3.5 MB (stage tar:
     packs/mainmenu/<variant>/MAINMENU.PAK).
  4. **arows_put by runs** (amisc.s; DrawSISFrame's frame put back at every
     big transition, stage 53): rows with the same source row (the
     window's rows are one row ~200 times) load each 48-byte part once and
     store it down the run - ~490 cycles a row, was ~850 (load and store
     each row): ~0.12M a restore, was ~0.2M, ~11 ms less a conversation's,
     a system's, hyperspace's, an orbit's exit, the starbase's screens.
     FSCHK.TST now also puts the rows back into a spare buffer with
     arows_put and compares them with the drawing.
  5. Checks: see "Checks" below.

## Next (written after this stage)

- **Next (after stage 54).** David: copy **UQM.PRG** (UQM.PAK is stage
  53's). Optional: one MAINMENU.PAK from packs/mainmenu/<variant>/ - the
  variant of your MUSIC.PAK - next to UQM.PRG. In Steem: sell minerals to
  Hayes (black, the message for ~0.6 s, then Hayes and the cargo display
  together); select each item of the main menu (the screen goes black with
  nothing left on it); the main menu with MAINMENU.PAK (it loops; the
  menu now waits 120 s before the credits). Still open: the 60 Hz picture
  (stage 40); a real STE with a hard disk (UQM.LOG's "disk:", "border:",
  "bands:" lines; a save, a load, a conversation's start, an orbit entry, a
  system entry; the clean quit). Then as after stage 53: hyperspace's
  drawn frame (~395k cycles: the stamps ~65k, the stars' C ~30k, the radar
  95k); a frame not shown (~85k); the conversation start (~6.3M: the
  status panel's probe and gauges 0.7M, the frames 1.3M, the string tables
  0.8M, the font 0.56M, cb_pens 0.58M); the orbit entry (SURF.PAK's
  decode); the comm bands' splits; known issues 0c, 0d.

## Details: Stage 54

Measured under autoplay's virtual clock unless the real clock is named.
Reference: stage 53's shipped UQM.PRG (md5 fc288086fe73dba6e0fe415350217338)
with stage 53's UQM.PAK.

- **Seeing the two transitions**: tools/autoplay/rt_menusel.txt and
  rt_sell.txt with rtburst.sh show both on the real clock (stage 53's
  PRG: the "Super Melee!" item lit for ~13 shots, ~1 s, after the rest
  was black; the cargo display in Hayes' band colours for ~2 shots, then
  Hayes redrawn in bands). Under fast-forward the bursts' timing is loose
  (a run may pass its key before the burst begins), so the checks that
  must hold are autoplay shots: t_sell with SALESHOT.TST - SAL00 all
  black, SAL01 black with the message (the panel's last rows below the
  window in the plain palette), SAL02 = the cargo display's first shot
  (CRG00) pixel for pixel; MENUSHOT.TST - MNULEAVE all black.
- **The message's pen**: searched from pen 15 down; the light colour is
  $FFFFB8 (light yellow-white on the STE). With no free pen (all 16 used
  outside the window on those bands) the window just stays black.
- **MAINMENU.PAK**: a capture (SNDCAP.TST) of the main menu with the
  12517 mono pack - sndcheck.py against `ste/mainmenu`: 31.6 s compared,
  0 bytes differ (the tune from its first byte). UQM.LOG: "sound:
  MAINMENU.PAK, 1 entries, 12517 Hz mono".
- **arows_put**: s03 with FSCHK.TST - 13 restores checked (the drawing
  against the copy, and arows_put's result against the drawing), 0 differ.
- Test hooks (stage 54): NOSALEBK.TST, SALESHOT.TST, MENUSHOT.TST.
- **Checks** (UQM.PRG md5 124eb3ed8958dba4cce95632e37b0544; UQM.PAK as
  stage 53, md5 528fee53bdbeb91d79c057261d8f319b):
  * **73 sessions IDENTICAL to stage 53's PRG** (every autoplay session
    but rt_* / b_* / surfdump / orbdump; `prgcmp.sh` ALT=-, OLD = stage
    53's PRG, NEW = this one, SAVES = s03's save made by OLD): 18666 dump
    lines; 348 shots pixel-identical, 0 differ - t_sell's and s14_trade's
    sales included (the window made black and drawn again comes out the
    same); "switch 50-50 bytes past the sync point, 0 late" in every run;
    no "out of memory". The frame put back 315 times (85 taken).
  * FSCHK.TST (the drawing against the copy and against arows_put's
    result): s03 13, t_sbase2 15, t_comm 3, s05_fwiffo 3, t_races 16
    checked, 0 differ; dumps as without it.
  * t_sell with SALESHOT.TST at 50 Hz and with 60HZ.TST: the three steps
    as above (at 60 Hz the 224 lines shown from the window's top).
  * The heap at start 2349 -> 2347 KB (the new code); all 764 "heap at"
    lines 1-2 KB below stage 53's, free and largest block alike (the
    layout otherwise the same).
  * Timings (tprof totals): all 73 sessions 21024.5 -> 21021.5 s (-2.9 s:
    315 frame restores ~9 ms each under autoplay): t_races2 -0.27 s,
    t_sbase2 -0.17 s, t_races -0.14 s; none slower by more than 0.01 s.
    The sale's own work under autoplay is as stage 53's (the hold and the
    VBL waits are real-clock only); on the real clock the message adds its
    0.6 s minimum where the counting is quicker.
