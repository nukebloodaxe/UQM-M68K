# UQM -> Atari STE: stage 82 note (21 Dec 2026)

**Copy UQM.PRG** (and DISPTEST.PRG if you use it) from the tar's `game/`
folder. Nothing else changed.

## The bottom edge flickering in the menus and while loading
DharkStar's two stage-77 logs show where it comes from. The streaks are
nearly gone (0.03 % of band splits late). The flicker at the bottom is
the bottom border failing to open: for one frame the last 40 lines go
black. It happened on 6-11 % of the frames at the title, the main menu
and during loads, almost never in IP or hyperspace, and never in a
conversation. Those are exactly the places where the game reads from the
hard disk while the picture is shown. (Conversations keep their music
and speech in memory, so they read nothing.)

Opening the bottom border needs a switch at a precise moment. Until now
that moment was timed by counting CPU cycles. While the hard disk's DMA
moves data, his STE's CPU runs at about half speed (his log measured
48 %), so the count came out too late and the border stayed shut.

Now, while a disk read may be running (and for a few seconds after any
lost border), the switch is timed by one of the MFP chip's clocks, which
the DMA does not slow down. In Hatari, with the CPU made to lose half
its bus time the way a DMA does, the bottom edge went wrong in 215 of
about 350 frames the old way, and in 14 the new way (60 Hz: 253 -> 16). Without a disk read the switch works exactly as
before.

Also: a few of his drive's reads never finish (the same few sectors in
both runs; each was then read fine through TOS). After the third such
read, the game used to give up its own disk reads for the rest of that
tune and leave the music to the hard disk driver, which causes more
streaks. Now it only gives up after three failures close together.

## Setup pages: quicker key presses
The setup pages were never drawn every frame: only after a key press,
and only the lines that changed. Now the screen rows of each line are
also kept the first time a line is drawn in a given look (highlighted or
not, and which value it shows). When the line looks that way again, the
rows are copied back instead of the letters being drawn. Moving up and
down a page took 65-115 ms a key in Hatari; once each line has been seen
it takes about 15 ms (sub pages 100-185 ms -> about 40 ms). The pictures
are byte for byte the same. The kept rows (at most 48 KB) are freed when
you leave Setup.

## What to look for
1. The bottom edge at the title, the main menu and during loading:
   steady now?
2. UQM.LOG has a new line at the end: "border: N switches timed by Timer
   D ...". Alt+Help at the menu still writes the "NOT" counts. These
   should now be near 0.
3. If the picture or the bottom edge looks worse: an empty file
   NOBTIMED.TST next to UQM.PRG puts back the old switch. Say whether it
   changed anything.
4. If a setup page ever shows a wrong line: an empty file NOMBC.TST
   draws every line as before.
5. DharkStar's second Mod 6 kHz run ("serious graphical issues") did not
   come with its log. If it happens again, please send UQM.LOG, or
   UQMOLD.LOG if the game was started again after it.
