# UQM -> Atari STE: stage 87 note (22 Dec 2026)

**Copy UQM.PRG** from the tar's `game/` folder. UQM.PAK is stage 83's.

This stage is for **Music = Modules** and **Modules 6 kHz**. With Music =
Pack nothing changes.

- **After a conversation** the solar system appears ~0.4 s sooner: it is
  drawn first and its tune starts then, not the other way round.
- **At a conversation's start** the tune's file is read while the panel is
  drawn: ~0.15 s less waiting for it.
- **No more tiny gaps in the music** in a system's first second.

(Figures from a model of DharkStar's STE.)

## What to look for
1. Leaving a conversation, and entering a system, with Modules: the
   picture first, the tune a moment later. Does that feel right?
2. The first second of the tune: no gap or click.
3. The UQM.LOG, please: "bands: N frames with lean splits" decides whether
   the title, menu and intro get the same treatment.

To turn a part off, an empty file next to UQM.PRG: NOMODLATE.TST (the
picture first), NOMODAHEAD.TST (reading ahead).
