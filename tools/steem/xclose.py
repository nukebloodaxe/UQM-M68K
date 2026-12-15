# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# xclose.py NAME - (stage 63, tools/steemrun.sh) send WM_DELETE_WINDOW to
# the first X window whose name contains NAME: Steem SSE then quits and
# writes its steem.ini (there is no window manager on Xvfb). python3-xlib.
import sys
from Xlib import display, X, protocol
d = display.Display()
def walk(w):
    for c in w.query_tree().children:
        n = c.get_wm_name()
        if n and sys.argv[1] in n:
            yield c
        yield from walk(c)
for w in walk(d.screen().root):
    a = d.intern_atom('WM_DELETE_WINDOW'); p = d.intern_atom('WM_PROTOCOLS')
    w.send_event(protocol.event.ClientMessage(window=w, client_type=p,
                 data=(32, [a, X.CurrentTime, 0, 0, 0])))
    d.flush(); print("sent", w.id); break
