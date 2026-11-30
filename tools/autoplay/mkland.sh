#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# mkland.sh NAME SEED X Y PLANET [MOON|-] [KIND] [fight] - (stage 31) writes
# t_land_NAME.txt: from s03's save, cheat pos + hsgo to X,Y, orbit planet
# PLANET (or its moon MOON, steered "direct"), the scan menu, autoscan,
# dispatch, the lander to the nearest KIND node (energy by default: the
# story item - its report, its pick-up), take-off, dumps. "fight": guards
# meet the ship on its way to the orbit - Attack, won by cheat, then on to
# the orbit. Then otry.sh / batch.sh.
D=$(cd $(dirname $0); pwd)
R=$1; S=$2; X=$3; Y=$4; P=$5; M=${6:--}; K=${7:-energy}; FIGHT=$8
N=t_land_$R; F=$D/$N.txt; H=${R:0:6}
if [ "$M" = "-" ]; then TGT="ipgo -1"; WHERE="planet $P"; else
  TGT="ipgo $M 6000 direct"; WHERE="planet $P, moon $M"; fi
{
echo "# $N (stage 31, tools/autoplay/mkland.sh): $R - $X,$Y, $WHERE, from"
echo "# s03's save (SAVES): orbit, autoscan, the lander to the nearest $K"
echo "# node (its report / pick-up), take-off, dumps."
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
cheat landers 6
ipgo out
ipgo out
until DoBattle
cheat pos $((X - 7)) $((Y - 7))
wait 5
hsgo $X $Y
ipgo $P
$TGT
EOF
if [ -n "$FIGHT" ]; then cat <<EOF
until DoSelectAction 6000
shot ${H}_g
cheat win
press down
press select
until DoIpFlight 9000
dump ${R}_won
$TGT
EOF
fi
cat <<EOF
until DoPlanetOrbit 6000
wait 40
shot ${H}_o
dump ${R}_orbit
press select
until DoScan
press select
wait 900
press select
until DoPickPlanetSide
press select
until DoPlanetSide
land $K 1 8000 200 ${H}_r
dump ${R}_land
wait 200
fly special 2
until DoScan 3000
shot ${H}_b
dump ${R}_back
quit
EOF
} > $F
echo $F
