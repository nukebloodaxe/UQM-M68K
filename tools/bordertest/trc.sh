#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# trc.sh DIR PRG SECS : sync switch cycle histogram
SDL_VIDEODRIVER=dummy timeout -s KILL $3 hatari --machine ste --memsize 4096 --tos /home/claude/rom/tos162us.img --harddrive $1 --gemdos-drive c --auto "C:\\$2" --fast-forward on --sound off --confirm-quit false --trace video_sync,video_border_v --trace-file /tmp/trc.txt > /dev/null 2>&1 < <(sleep $(($3+3)))
echo "60Hz at:"; grep "sync=0x00" /tmp/trc.txt | awk '{print $3, $5}' | sort | uniq -c | sort -rn | head -4
echo "50Hz at:"; grep "sync=0x02" /tmp/trc.txt | awk '{print $3, $5}' | sort | uniq -c | sort -rn | head -4
