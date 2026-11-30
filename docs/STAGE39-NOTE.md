# UQM -> Atari STE: stage 39 note (26 Nov 2026)

Stage 39's full record is `docs/stages/STAGE-39.md` inside `uqm-ste-stage39.tgz`.

**Copy UQM.PRG only.** UQM.PAK, MUSIC.PAK and SURF.PAK are unchanged from stage 36.

## "Communications terminated"
Your observation was right. When a conversation ended, the colour bands switched off while the alien's picture was still on the screen. The picture then sat there in the wrong colours, with its colour cycling stopped, until the next screen had loaded and drawn over it.

Now, while the bands are still showing:
1. the alien window goes black,
2. "Communications terminated" appears in red at its centre for about half a second,
3. and only then do the bands switch off.

The next screen loads behind the message. In a real-time test of the probe's conversation, the sequence was: the talk, one black frame, the words for about 0.75 s, then the interplanetary view.

The same thing, without the words, now happens in two other places:
- when the conversation summary opens (cancel in the response menu), the window goes black before the summary's text is drawn;
- at the end of the final conversation before the ending, the window goes black with no message.

I checked the other banded screens too: the title, the main menu, and the intro and ending slides. They already fade out before they're left, and they only switch colours once the next picture is on the screen. A conversation's start already shows a black window while the alien's picture is being prepared. So nothing else needed the change.

If you'd prefer the old behaviour for comparison, an empty file `NOCOMMEND.TST` next to UQM.PRG turns it off.

## Small speed-ups
- **Hyperspace:** the coordinates in the title bar used to be redrawn whole four times a second, which took about a third of a frame each time. Now only the characters that changed are redrawn. That makes hyperspace about 1.5 % faster. It looks exactly the same: the screenshots are pixel-identical to stage 38's.
- **Memory allocation late in a game:** once memory gets fragmented, the allocator used to check every free block for each larger request. It now keeps the free blocks sorted by size while there are many of them. It picks exactly the same block as before; a check mode compared the two methods on over 10,000 requests and they always agreed. The outfit screen now opens about 0.2 s faster (2.28 s down to 2.08 s). Super Melee's ship loads are unchanged within 2 %.

## Checked
- All 66 scripted sessions were run again against the PC original and still match it exactly.
- The Super Melee benchmark is unchanged: 36.4 fps, with the same state hashes on all five scenarios.
- Screenshots from t_comm, t_ip, t_menus2 and t_hyper are pixel-identical to stage 38's.

## Worth a look in Steem
- End a few conversations: the probe, Hayes, and an encounter in hyperspace.
- Open the conversation summary once.
