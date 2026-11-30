# Stage 33

(Split out of HANDOFF.md in stage 38: the Status entry, the "Next" list written after it, and the details section, unchanged.)

## Status entry

- **Stage 33 (24 Nov 2026): shorter waits at conversations, orbits and
  system entries; the shipyard's and the outfit screen's teal; two new
  sessions.** (UQM.PAK changed: AANP alien bundles, the orbit panel's PLN1.)
  1. **Conversation start** (t_comm, Hayes): 1845 -> ~1465 ms; the probe
     1640 -> ~1375 ms. The alien's frames come from "AANP" bundles (mkpack:
     base/comm's .ani, the 768-byte palette only where it changes, read
     frame by frame - no lookup, file buffer or palette compare: ~25k
     cycles a frame of 50-170); cb_pens by word reads, cb_scan without a
     divide a row.
  2. **Orbit entry**: the part before the planet is made 1.5 -> 0.75 s
     (the "entering orbit" panel's planar version in the pack; the SIS
     window's pictures through a new opaque shifted path of ablit_mask; the
     lander's graphics and sounds, ~0.6 s, now loaded at the first landing
     of a system, not at its first orbit); the planet map at the bottom
     0.95 -> 0.56 s (adither_c2p: the ordered dither inside the c2p; the
     128 pairs searched once per palette with one pair table). The making
     of the planet itself (~3.2-3.4 s with SURF.PAK) is unchanged: all
     asm already, spread over a dozen steps of 0.1-0.5 s.
  3. **System entry** (a star background's 280 stamps straight into
     their frame, atari_stamp_into): ~15k -> ~8k cycles a star.
  4. **afill** (every big fill: the SIS frame, ClearDrawable): middle
     groups by a jump into predecrement movems (20 cycles a group, was
     ~35); its self-test. malloc's best-fit walk in asm (same choices;
     small gain - the free list is long, a size index would be needed).
  5. **The shipyard and the outfit screen**: their own palettes (the
     default one, one pen made the PC's teal: the hangar's bays and the
     ship's hull were black / grey). `eval/stage33_yardpal.png`.
  6. **Sessions** `t_teamedit` (Super Melee's team name editor: typed
     characters, delete/end/backspace, accept, an entry cancelled, saved
     under the new name, loaded into the other team; autoplay `type`) and
     `t_spin` (the shipyard's ship spin: the content has no spin
     presentations, so DoShipSpin is the fade out/in around it).
  7. Tried and dropped: hyperspace's stars already take the pre-shifted
     path (~3 stamps a frame do not); a fuller pre-shift pool / eviction
     gave ~1%. Reverted.
  8. Checks: see "Stage 33".

## Next (written after this stage)

- **Next (after stage 33).** David to check in Steem (copy the new
  UQM.PAK with UQM.PRG): a conversation, an orbit, the shipyard and the
  outfit screen (teal), a landing (the lander's graphics now load there,
  ~0.6 s). Then: the planet's making (~3.3 s: decode 0.6, shade 0.5,
  sphere set-up 0.5, palette fit/LUT 0.5 s); the SIS frame (~0.3 s at each
  conversation / orbit / system entry: the flagship-status picture is
  converted again each time (63x137, colormap 58) - a planar version or
  keeping its pens would save ~0.15 s); the last battle (~13.7 fps);
  stage 32's item 4 (the orbit menu while the surface is made).

## Details: Stage 33 (conversation start, orbit entry, system entry, the shipyard's palette, two sessions)

Measured under autoplay's virtual clock (pure 8 MHz work).

- **AANP bundles** (tools/mkpack.py, gfxload.c, agfx.c
  atari_canvas_from_aanp): base/comm/*.ani as one pack file each:
  "AANP" u16 count, then per frame u32 length (bit 31: the palette left
  out, it is the previous frame's) + the AIMG (plain only). Read always
  frame by frame: 16 bytes (length + header), any palette into a static
  buffer that keeps the last one, the indices straight into the canvas
  through aimg_stream_at. 25 of the 27 aliens. NOAANP=1 (mkpack) leaves
  them out.
- **cb_pens** by word reads (the bands are even; CBPENSC.TST: the C one
  with rd16), cb_scan's band by a counter.
- **ablit_mask opaque shifted** (ablit.s .osh): each plane a long (this
  group : next) in d0-d3, one shift (left + swap for sh <= 8, right by 16 -
  sh else); ~170 cycles a middle group (was ~410). NOOSH.TST: the old loop.
  Self-test in dev runs ("opaque shifted blit self-test: 0 bad").
- **orbitenter PLN1** (mkpack planar_wanted; NOORBPLN=1 leaves it out).
- **LoadLanderData lazy** (lander.c): the orbit's music at the orbit, the
  rest at PlanetSide; FreeLanderData frees the music alone too.
  NOLAZY.TST: all at the orbit, as the PC.
- **Dithered maps** (agfx.c planar_of dither branch): pairs remembered per
  (palette version, colours); ap_pair_n (aplanet.c) with one pair table;
  astamp.s adither_c2p (16 tables of 256: row phase x column phase, pen *
  4). NODITHASM.TST / NODITHMEMO.TST: the old ways. Shots identical.
- **afill** (ablit.s): middles by `jmp` into 10 `movem.l a3-a6,-(a0)` (+ an
  odd group); self-test "fill self-test: 0 bad".
- **malloc** (tc/cmini/sources/malloc.c): the walks in inline asm, the
  head a sentinel; best fit's second phase skips blocks no better than
  the best (size - n unsigned >= best - n). Same blocks (heap lines equal).
- **_GetCelData**: the line count by memchr over the text; the file name
  not copied when a bundle supplies the frame (copied again on a fallback).
- **atari_stamp_into** (agfx.c) / atari_draw_stamp_off (frame.c), used by
  CreateStarBackGround: stamp_canvas + clip + ablit_mask, the target's mask
  ORed as blit_core's loop does. NOSTAMPINTO.TST: DrawStamp. t_ip shots
  identical.
- **Shipyard / outfit palettes** (agfx.c atari_set_shipyard_palette: pen 11
  -> 0x046 teal, pen 15 -> 0x006 navy; atari_set_outfit_palette: pen 13 ->
  0x046); the default back at ExitShipyard / ExitOutfit (the starbase
  screen is drawn whole after). NOYARDPAL.TST: none.
- **autoplay `type WORD...`** ('_' = space): characters into the input
  layer's queue (TFB_AutoplayChars: SDL input.c, ainput.c), one frame.
  `editcancel` cancels a text entry (plain cancel does not).
- Profiles (cycles): Hayes' start after: DrawSISFrame ~2.4M (afill, the
  gradient name font, the status picture's c2p), cb_scan+cb_pens ~1.1M,
  malloc ~0.93M (816 calls: the free list is long), _GetFontData 0.8M.
  System entry (t_ip): LoadIPData 4.5M, DrawSISFrame 4.1M (the
  flagship-status picture 1.27M: c2p again), DrawSystem 4.1M.
