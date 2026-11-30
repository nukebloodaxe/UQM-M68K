#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# build-oracle.sh SRC_TGZ [DIR] - build the Linux oracle: pristine UQM 0.8.0 +
# the autoplay commits = the "oracle" branch of port/ (git worktree in DIR,
# default /home/claude/oracle/tree). SRC_TGZ = uqm-0.8.0-src.tgz (for the
# build system files outside src/). Needs: apt install libsdl2-dev
# libvorbis-dev libogg-dev zlib1g-dev. Then CONTENT: a folder with "version"
# and packages/uqm-0.8.0-content.uqm (oracle.sh's default
# /home/claude/oracle/content).
# Keep the branch in step: shared autoplay changes are committed on "oracle"
# and cherry-picked to master; oracle-only ones stay there.
set -e
D=$(cd $(dirname $0); pwd); P=$(cd $D/../../port; pwd)
T=${2:-/home/claude/oracle/tree}
[ -d $T ] || git -C $P worktree add -f $T oracle
tmp=$(mktemp -d); tar xzf $1 -C $tmp
for f in $tmp/uqm-0.8.0/*; do b=$(basename $f); [ "$b" = src ] || [ "$b" = content ] || cp -a $f $T/; done
rm -rf $tmp
cp $D/oracle.config.state $T/config.state
cd $T && ./build.sh uqm reprocess_config > /dev/null && rm -f obj/release/make.depend
MAKEFLAGS=-j$(nproc) ./build.sh uqm
mkdir -p /home/claude/oracle/content/packages
[ -f /home/claude/oracle/content/version ] || echo 0.8.0 > /home/claude/oracle/content/version
echo "oracle: $T/uqm"
