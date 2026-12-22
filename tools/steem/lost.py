# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# (stage 84) lost.py FILM.mkv : frames whose rows below display line 200 are black while the picture is lit above
import sys, subprocess, numpy as np
f=sys.argv[1]; W,H=842,570
p=subprocess.Popen(['ffmpeg','-loglevel','error','-i',f,'-fps_mode','passthrough','-f','rawvideo','-pix_fmt','gray','-'],stdout=subprocess.PIPE)
n=0; ev=[]; pic=0
while True:
    b=p.stdout.read(W*H)
    if len(b)<W*H: break
    a=np.frombuffer(b,np.uint8).reshape(H,W)
    up=a[400:474,110:730]; lo=a[486:550,110:730]
    if up.max()>60 and up.mean()>4:
        if a[486:550].mean()<60 or 1:
            pic+=1
            if lo.max()<24: ev.append(n)
    n+=1
print('frames',n,'picture frames',pic,'bottom lost',len(ev))
r=[];
for x in ev:
    if r and x-r[-1][1]<=2: r[-1][1]=x
    else: r.append([x,x])
print([(round(a/50,2),b-a+1) for a,b in r][:60])
