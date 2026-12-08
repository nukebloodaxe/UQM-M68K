# The Ur-Quan Masters (Star Control II) on the Atari STE — feasibility evaluation

Stage 0 (evaluation), 8 Nov 2026. Inputs: `uqm-0.8.0-src.tgz`, `uqm-0.8.0-content.uqm`,
`uqm-0.8.0-3domusic.uqm`, `uqm-0_8_0-voice.uqm`. Measurements are from the files themselves;
CPU figures for the STE come from the Iron Seed Phase 0/1 benchmarks (`claude/ironseed-ste-port-plan.md` §7).

## 1. Verdict

**Feasible on a 4 MB STE with a hard disk, but not as a pure-assembler rewrite.**
Port the UQM C code with a 68000 cross-compiler and put everything hot (video, sprites, sound,
input, timing) in a vasm kernel, reusing the Iron Seed HAL. The one real unknown is
**Super Melee frame rate on an 8 MHz STE**; that must be proven by a Phase 0 spike before
anything else is built. A 16 MHz Mega STE should be comfortable.

| Area | Rating | Why |
|---|---|---|
| Code size / compilability | Green | All of `src/uqm` except netplay compiles for `-m68000 -Os` unmodified: **~510 KB code + 23 KB data** (+ libs ~50 KB) |
| Memory (4 MB) | Green | Per-scene data is small (all ship sprites for all races ≈ 0.5 MB planar+mask; a melee needs two) |
| Music | Green | All 63 tunes are **4-channel M.K. MODs** (2.4 MB) — the STE's natural format |
| SFX | Green | 8-bit mono WAVs at 2–11 kHz, 0.5 MB total |
| Colour | Amber | 256-colour art → 16 per band. Comm screens survive well with raster bands (see §4); melee works with one shared palette |
| Screen height | Amber | UQM's art and layout are **320×240**, not 320×200 (§5) |
| Threads / SDL | Amber | Two threads + audio tasks; the code already has "once threading is gone" TODOs. Mechanical work |
| Melee speed on 8 MHz | **Red until measured** | C game logic + ~30 sprites + SFX mixing, 25 fps target = 320 000 cycles/frame |
| Planet orbit view | Amber | Per-frame sphere render with `double`; replace with fixed point + pre-rendered rotation frames |
| 3DO speech | Optional | ~11 hours of 11 kHz audio (2 218 clips) ≈ 128 MB as 4-bit ADPCM at 6 258 Hz. A "big CF card" add-on at most |
| 3DO remix music | Drop / optional | Ogg; would be a pre-rendered pack like Iron Seed's MUSIC folder |
| Netplay | Drop | Local 2-player melee via the two joystick ports instead |

## 2. What's in the box (measured)

- **Code**: `src/uqm` 123 600 lines C; `src/libs` ~85 000 (of which mikmod 14 400, uio 14 700,
  graphics 21 200 incl. SDL scalers, network 3 800 — most of the libs get replaced or dropped).
  Floats appear only in `planets/` (sphere/topography), `setupmenu` (gamma), `init`, `gameev`.
- **Game objects compiled for 68000** (`m68k-linux-gnu-gcc 13 -m68000 -Os`, size proxy only):
  comm (27 races' dialogue scripts) 132 KB, planets 104 KB, ships 66 KB, supermelee 19 KB.
  BSS 223 KB, of which planets' map buffers 203 KB. The libs' draw-command queue has a 590 KB BSS
  that shrinks to a few KB without threads.
- **Content**: 9 600 PNGs (≈ 7.0 M pixels ≈ **4.4 MB as 4-plane + mask**), 584 `.ani`, 63 MODs,
  102 WAVs, 30 `.snd`, 13 `.xlt` + 75 `.ct` colour tables (comm colour cycling — free on the
  STE: it's just palette writes), dialogue/strings 0.68 MB.
- **Speech**: 2 218 Ogg clips, mono 11 025 Hz, ≈ 41 000 s total.

## 3. Architecture recommendation

Iron Seed went pure asm because its screens were self-contained and its maths small.
UQM is different: 27 alien dialogue trees, the starmap/encounter/economy logic, 25 ship AIs —
none of it hot, all of it fiddly. Hand-translating 124 k lines would take years and import
bugs. Instead:

```
+-------------------------------------------------------------+
|  UQM game code (C, gcc -m68000 -O2/-Os)  ~510 KB            |
|   - netplay removed, floats -> fixed point in planets/       |
+-------------------------------------------------------------+
|  Thin C shims: gfx driver, sound driver, input, threads=none,|
|  file I/O (GEMDOS, no zip/uio), resource index               |
+-------------------------------------------------------------+
|  vasm kernel (reuse Iron Seed HAL): planar screens + double  |
|  buffer, Timer B band/palette manager, blitter sprite blit   |
|  with masks, fills/lines/text, MOD replay + SFX mixer,       |
|  IKBD/joysticks, 200 Hz timer, VBL queue                    |
+-------------------------------------------------------------+
```

- **Toolchain**: m68k-atari-mint-gcc (Vincent Rivière's or Thorsten Otto's cross build) with
  libcmini for a lean TOS `.PRG`; vasm for the kernel. A small ABI doc like Iron Seed's `ABI.md`.
- **Graphics**: **draw planar directly** — no chunky shadow. Iron Seed measured a full 320×200
  c2p at 475 ms; even dirty-map c2p (71 ms for 10 %) is too slow for melee. UQM's drawing goes
  through one command layer (`libs/graphics`: `tfb_draw`, `dcqueue`, `sdl/canvas.c` 2 176 lines),
  so the replacement point is narrow: frames become pre-converted planar+mask images, colours
  become palette indices per screen. Alpha/additive drawing is used in only 4 game files
  (flash highlight, planet shading) → palette tricks or dithering.
- **Threads**: single-threaded. `SleepThread`/`TaskSwitch` call a pump (input, flush, sound
  housekeeping); mutexes become no-ops; the audio stream task moves into the VBL/Timer A.
- **Assets**: an offline converter (PNG/.ani → planar banks with per-screen palettes; `.ct`/`.xlt`
  → STE palette cycles; MOD as-is; WAV → 8-bit signed). One pack file per scene, loaded on entry.
- **Determinism = free oracle**: UQM battles are deterministic given inputs (netplay depends on
  it), and saves are endian-aware. A Linux build with scripted input can produce reference state
  dumps exactly as the Iron Seed oracle did, and save files could even be cross-loadable.

## 4. Colour evidence

`eval/comm_test.png`, `eval/comm_bands.png`, `eval/melee_shared_palette.png` (2× zoom).

- **Comm screens** (alien window 243×107, 120–200 colours each): a single 16-colour STE palette
  is recognisable but loses accents (Spathi's red eye, Arilou's glowing orb). With Timer B bands
  every 9 lines (12 bands in the alien window) it is close to the original. The comm screen is
  mostly static, so many splits are cheap there. A proper fitter (Iron Seed's bandfit/medoid
  tools, colours shared across bands to avoid seams) will beat these naive per-band results.
- **Melee**: all ships' big sprites together use 136 distinct STE colours, but a **single shared
  15-colour palette** (one slot for black space) keeps every ship readable. That matters because
  ships fly anywhere in the arena, so per-band palettes can't follow them. Captain portraits in
  the status panel are 15 colours each.
- **Hyperspace / starmap / lander**: low colour counts already (lander art 69 STE colours total,
  mostly per-element).
- **Title, menus, cutscenes** (thousands of colours): static pictures → bands like Iron Seed's intro.

## 5. The 240-line problem

UQM's layout is 320×240 (status panel 64 px wide; flagship status art is 137 px tall; the
outfit, shipyard and segue screens are 187–227 px tall). Options:

1. **Open the bottom border** (Timer B event at line 199, 60 Hz/50 Hz flip) for 240 visible
   lines. Keeps every asset and layout untouched. PAL 50 Hz only; one more timed interrupt in the
   band manager, which Iron Seed already proved stable. David's US TOS boots at 60 Hz, so the game
   would force 50 Hz. Needs testing on real STE/Mega STE and the scan converter/monitor in use.
2. **Re-lay out to 200 lines**: melee/hyperspace just show a shorter view (logic untouched), but
   the status panel, menus, outfit/shipyard and ~70 full-screen pictures need editing or scaling.
3. Both: option 1 by default, option 2 as a "60 Hz / safe" mode later.

Recommendation: **option 1**, decided after a one-day spike on real hardware.

## 6. CPU budget for Super Melee (the go/no-go)

UQM melee ticks at 24 fps; the STE target is **25 fps (2 VBLs) on PAL = 320 000 cycles a frame**
at 8 MHz.

| Item | Estimate | Basis |
|---|---|---|
| SFX mixing, 3 voices at 6 258 Hz | 15–20 % | Iron Seed: ~57 cycles/voice/sample + 38 |
| Music | 0 % if pre-rendered stream, ~21 % if live 4-ch MOD at 6 258 Hz | Iron Seed measured |
| Erase + draw 2 ships + ~30 small objects (blitter, masked) | 20–30 % | to measure |
| Game logic in C (≤150 elements, collision, gravity, AI) | 25–40 % | to measure — the real unknown |
| Status panel updates, stars | 5 % | dirty only |

Total lands at 65–95 % with pre-rendered music: plausible but tight on 8 MHz, comfortable on a
16 MHz Mega STE. Fallbacks if it doesn't fit: logic at 25 Hz with rendering at 12.5 Hz on plain
STEs; fewer simultaneous SFX; live MOD replaced by pre-rendered streams (as Iron Seed did).
Music in the non-action screens (comm, starmap, menus) can stay live MOD.

## 7. Memory and disk

- **4 MB target**: code ~0.6 MB, TOS ~0.15 MB, two 240-line screens 77 KB, current MOD ≤ 0.1 MB,
  per-scene graphics ≤ 0.5 MB, planet maps ~0.2 MB, strings 0.7 MB (could be paged per race).
  Fits with room for pre-rendered music buffers. 2 MB might work with paging; 1 MB no.
- **Disk**: ≈ 5–8 MB for the base game (compressed vs raw), +33 MB for a pre-rendered 6 258 Hz
  music pack (≈ 90 min of loops), +128 MB optional speech. Hard disk / CF required; a floppy
  edition is unrealistic.

## 8. Phase plan

| Phase | Goal | Exit criteria |
|---|---|---|
| **0. Spikes (go/no-go)** | The risky numbers | gcc toolchain builds a TOS PRG from UQM objects · bottom-border 240-line screen with bands + DMA sound on real STE · **melee bench**: two ships + 30 objects + collisions at 25 fps on 8 MHz (measured in Hatari, then real HW) · Linux oracle (scripted input, deterministic battle dumps) |
| 1. HAL port | Iron Seed kernel adapted to 240 lines + sprite banks | Planar sprite blitter with masks/clipping, font, band manager, MOD+SFX, joysticks ×2 |
| 2. Data pipeline | Host converter | PNG/.ani → planar banks, palette fitter per screen, `.ct` → cycles, scene packs |
| 3. Super Melee | First playable | Standalone melee, 2 players / vs AI, all 25 ships, zoom levels |
| 4. Shell | Menus, setup, save/load, starbase, outfit/shipyard | Navigate the starbase |
| 5. Exploration | Solar systems, hyperspace, quasispace, orbit (fixed-point planets), lander | Land on a planet |
| 6. Comms | 27 races, banded portraits, colour cycling, subtitles | Talk to everyone |
| 7. Full game + cutscenes | Intro, endings, credits, encounters | Finish the game against the oracle's save checkpoints |
| 8. Polish / distribution | Optional music and speech packs, Mega STE checks | Release |

## 9. Licensing

Code GPL v2; content CC BY-NC-SA 2.5 (or freely copyable as part of a UQM distribution). A free
port must ship its source and keep the content non-commercial. Call it "The Ur-Quan Masters"
rather than "Star Control" (trademark).

## 10. Decisions for David

1. Accept the C-plus-asm-kernel architecture (vs Iron Seed's pure asm)?
2. 240 lines via bottom-border overscan (PAL 50 Hz), or re-layout to 200?
3. Is the 8 MHz STE a must-hit target for melee at 25 fps, or is 12.5 fps there / 25 fps on a
   Mega STE acceptable?
4. Speech pack: in scope as an optional extra, or dropped?

## 11. Release readiness (stage 55, 8 Dec 2026)

Written after stage 55's release sweep, as the answer to "how realistic is
a release for people to try?".

**Realistic now as a public beta, for emulator users and 4 MB STE owners
with a hard disk.** The whole game plays from the intro to the credits; 66
scripted sessions match the PC original's game state exactly, and 73
sessions ran identical to stage 54 after the release fixes. Super Melee
holds 24 fps on 8 MHz (36.4 fps in the uncapped benchmark). The failures a
player's setup can bring - too little memory, the wrong machine, a medium-
resolution desktop, a missing or half-downloaded pack, a crash - now end
with a message instead of a hung machine (stage 55). A 4-hour unattended
melee soak runs with a steady heap and no sound dropouts.

**Not yet 1.0, because nobody has run it on a real STE.** Hatari and Steem
are cycle-exact enough that the risk is small, but three things only real
hardware can show: the bottom-border and raster-band timing (synced on the
video counter, so tolerant, but unproven); a hard-disk driver holding
interrupts during reads (handled in software since stage 38, measured on
Iron Seed's machines, unproven here); and a Mega STE (the 8 MHz switch is
untested). One or two testers with real machines and UQM.LOG's "machine:",
"disk:", "border:" and "bands:" lines would settle it.

**What a player must accept**: a 4 MB STE (most were sold with 512 KB or 1
MB: the audience is enthusiasts with upgrades, and emulator users); a hard
disk or SD adapter with room (UQM.PAK 32 MB, music 30-120 MB - MUSIC.LOC
lets the packs sit on another partition); waits of about 1-2 s at screen
changes (a conversation's start, an orbit entry, a system entry) and
hyperspace at 14-16 frames a second; 16 colours in battle, banded colours
elsewhere.

**Suggested path**: release it labelled "beta" with README.TXT and COPYING
(the content is CC BY-NC-SA 2.5: non-commercial, attributed, share-alike -
fine for a free download); ask testers for UQM.LOG; fix what real hardware
shows; then call a release 1.0.
