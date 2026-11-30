# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# gen_races2.py (stage 26): races2.json -> t_races2.txt (per race: name,
# x, y, the way in - ENC = encounter, ORB = orbit -, the way out)
import sys, json, os
D = os.path.dirname(os.path.abspath(__file__))
hdr='''# t_races2 (stage 26): as t_races for more homeworlds - Utwig, Orz,
# Yehat, Thraddash, Mycon, VUX (`cheat win` before each; hostile ships
# met again on the way out: `cheat nonpc` in their talk, no fight).
# SAVES = s03's save.
until DoRestart
seed 2627
vtime
trace
press down
press select
until DoPickGame
press select
until DoIpFlight
cheat fuel 30000
'''
ENC='ipgo 0\nipgo -1\nuntil DoSelectAction\npress select\n'
ORB='ipgo 0\nipgo -1\n'
races=json.loads(open(os.path.join(D, 'races2.json')).read())
s=hdr
for n,x,y,go,leave in races:
    go=go.replace('ENC',ENC).replace('ORB',ORB)
    s+=('ipgo out\nipgo out\n' if s==hdr else '')+'until DoBattle\ncheat pos %d %d\nwait 5\nhsgo %d %d\ncheat win\n%suntil DoCommunication\nwait 60\nshot %s\ntalk 60 last\ndump %s\n%s'%(x-7,y-7,x,y,go,n,n,leave)
s+='quit\n'
open(os.path.join(D, 't_races2.txt'),'w').write(s)
