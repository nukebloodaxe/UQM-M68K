#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# mkhw.sh RACE SEED X Y PLANET [MOON|-] [sel] - (stage 31) writes
# t_hw_RACE.txt: a homeworld visit from s03's save (cheat pos + hsgo to
# X,Y; ipgo PLANET; ipgo -1, or the moon with "direct"; "sel": the
# encounter menu's Converse first), their conversation with the last
# response each time (goodbye), a dump when it ends, quit (a fight that
# may follow is not played). Then: ONLY=o check.sh / batch.sh.
D=$(cd $(dirname $0); pwd)
R=$1; S=$2; X=$3; Y=$4; P=$5; M=${6:--}; SEL=$7
N=t_hw_$R; F=$D/$N.txt; H=${R:0:6}	# (shot names: 8.3 on the STE)
if [ "$M" = "-" ]; then TGT="ipgo -1"; WHERE="planet $P"; else
  TGT="ipgo $M 6000 direct"; WHERE="planet $P, moon $M"; fi
{
echo "# $N (stage 31, tools/autoplay/mkhw.sh): the $R homeworld ($X,$Y,"
echo "# $WHERE) from s03's save (SAVES), by cheat pos + hsgo: orbit entry ->"
[ -n "$SEL" ] && echo "# the encounter menu's Converse ->"
echo "# their conversation (the last response each time: goodbye), dumped"
echo "# when it ends (a fight that may follow is not played)."
cat <<EOF
until DoRestart
seed $S
vtime
trace
press down
press select
until DoPickGame
press select
until DoIpFlight
cheat fuel 30000
ipgo out
ipgo out
until DoBattle
cheat pos $((X - 7)) $((Y - 7))
wait 5
hsgo $X $Y
ipgo $P
$TGT
EOF
if [ -n "$SEL" ]; then
  echo "until DoSelectAction 6000"; echo "shot ${H}_e"; echo "press select"; fi
cat <<EOF
until DoTalkSegue 6000
wait 300
shot $H
cheat win
talk 80 last
dump $R
wait 2
shot ${H}_x
quit
EOF
} > $F
echo $F
