# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# (stage 90) logseg.py UQM.LOG... : a tester's or a model's log by parts of
# the game (boot, menus and intro, flight, each talk): frames, bottom
# borders lost + "odd", late splits. A run's totals hide which part got worse.
import re,sys
for fn in sys.argv[1:]:
    s=open(fn,errors='replace').read(); seg='boot'; tot={}; order=[]
    for l in re.split(r'\r?\n',s):
        m=re.search(r'^video at (.*?) \(t (\d+) s, VBL \d+\): (\d+) frames; border opened (\d+), NOT (\d+), odd (\d+).*?band splits (\d+), late (\d+)',l)
        if m:
            if seg not in tot: tot[seg]=[0]*4; order.append(seg)
            a=tot[seg]; a[0]+=int(m[3]);a[1]+=int(m[5]);a[2]+=int(m[6]);a[3]+=int(m[8])
        if 'at kernel loaded' in l and l.startswith('border'): seg='title/menu/intro'
        if "heap at the intro's end" in l: nxt='new game+flight'
        if l.startswith("border at the intro's end") or l.startswith('disk: own ACSI read failed'): seg='new game+flight' if 'intro' in seg else seg
        if l.startswith('comm bands: _comm'): seg='talk '+l.split('/')[1][:9]
        if l.startswith('border at comm end') or (l.startswith('arena') and seg.startswith('talk')): seg='after '+seg
        if l.startswith('main menu: entry') and 'after' in seg: seg='end menu'
    print(fn.split('Log_')[-1],' | '.join(f"{k}: {tot[k][0]}fr lost {tot[k][1]}+{tot[k][2]}odd late {tot[k][3]}" for k in order))
