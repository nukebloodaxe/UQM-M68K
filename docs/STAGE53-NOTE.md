# UQM -> Atari STE: stage 53 note (6 Dec 2026)

Stage 53's full record is `docs/stages/STAGE-53.md` inside `uqm-ste-stage53.tgz`.

**Copy UQM.PRG and UQM.PAK.** MUSIC.PAK and SURF.PAK are unchanged.

## What changed
- **More memory, and no more memory "cliffs".** The parts of the game
  that only run now and then (the aliens' conversation scripts, menus,
  save and load, the starbase screens' logic, the intro and credits) are
  now compiled for size rather than speed. The program is 116 KB
  smaller, so the game has about 110 KB more free memory at start (2239
  KB before, 2349 KB now). The game also takes its memory from TOS
  to the byte now, so new code costs exactly its own size. Before, a few
  bytes too many could cost 8 KB, and stage 52 was 40 bytes from that.
  TOS keeps 52 KB.
- **Hayes' mineral sale starts about 0.9 s sooner.** The cargo window's
  colour work from stage 52 is faster, and Hayes' and the Melnorme's
  pictures for the sale are now prepared in advance in UQM.PAK. In the
  test session the sale's whole conversation is about 1.8 s shorter.
- **Hyperspace** is about 2 % quicker a frame, mainly from clearing the
  stars and ships between frames.
- **Every frame with keyboard or joystick input** is slightly cheaper.
  In real play, when you hold a key (thrust in a battle or in
  hyperspace), the game no longer recopies its input state while nothing
  has changed. In the test session that is about 1 s less work, most of
  it during conversations.
- **Every big transition is a little quicker** (starting a conversation,
  entering a system or hyperspace, leaving orbit, the starbase's
  screens). The grey frame around the screen used to be redrawn every
  time. It is now copied back from memory when nothing that affects it
  has changed, which saves about 0.05 s each time. A conversation's
  start also skips some floating-point work when it loads its text.

## Worth a look in Steem
- Sell minerals to Hayes: the cargo window as in stage 52, sooner.
- Hold thrust in a battle and in hyperspace: it should feel exactly as
  before. If anything about held keys seems odd, put an empty file
  `NOSTILL.TST` next to UQM.PRG, which turns that change off, and tell me.
- Still open from stage 40: the 60 Hz picture.
- On a real STE with a hard disk: the "disk:", "border:" and "bands:"
  lines in UQM.LOG, and how a conversation start, an orbit entry and
  arriving in a system feel.

## The repository
`UQM-M68K-stage53.tar.gz` is the repository folder, with `.git`. Its
history carries on from stage 52's, and `origin` points at
github.com/nukebloodaxe/UQM-M68K. Overwrite your target folder with it and
push from GitHub Desktop. If you've committed anything yourself on top of
stage 52, copy everything except `.git` over your clone instead, then
commit and push as usual.
