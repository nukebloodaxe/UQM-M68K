#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# repoadd.sh PREV OUTDIR SINCE "MESSAGE" (stage 42) - the GitHub repository
# (UQM-M68K) carried forward instead of made again: PREV is the last
# stage's repository (a folder or a .bundle), OUTDIR gets a copy of it
# with port/'s commits after SINCE (a port/ commit, e.g. the last stage's
# tip) replayed under port/ (author, date and message kept), then one
# commit with the rest of the working folder as mkrepo.sh lays it out
# (tools/, tc/, assets/, eval/, docs/, README.md) and MESSAGE (whole: the
# co-author lines included). master then
# goes forward from PREV's master (a push needs no force); origin is set
# to github.com/nukebloodaxe/UQM-M68K. mkrepo.sh still makes one from
# scratch (its last commit differs every time).
set -e
R=$(cd $(dirname $0)/..; pwd); P=$1; O=$2; S=$3; M=$4
[ -n "$M" ] || { echo "usage: repoadd.sh PREV OUTDIR SINCE MESSAGE"; exit 1; }
N="Nuke Bloodaxe"; E="nuke_bloodaxe@nuke-bloodaxe.org"
rm -rf $O; git clone -q $P $O; cd $O
git branch -q oracle origin/oracle 2>/dev/null || true
git remote set-url origin https://github.com/nukebloodaxe/UQM-M68K.git
git config user.name "$N"; git config user.email "$E"; git config commit.gpgsign false
was=$(git log --oneline | wc -l)
# port/'s new commits, under port/
if [ -n "$(git -C $R/port rev-list $S..master)" ]; then
  git -C $R/port format-patch -q --binary --stdout $S..master > /tmp/repoadd.$$.mbox
  git am -q --committer-date-is-author-date --directory=port /tmp/repoadd.$$.mbox
  rm -f /tmp/repoadd.$$.mbox
fi
# the rest of the working folder, as mkrepo.sh lays it out
rm -rf tools tc assets eval docs
(cd $R && tar cf - --exclude __pycache__ --exclude '*.log' --exclude '*.pyc' \
  --exclude tc/build --exclude tc/lib --exclude '*.o' tools tc assets eval) | tar xf -
mkdir -p docs; cp $R/HANDOFF.md $R/STAGE*-NOTE.md $R/UQM-STE-EVALUATION.md docs/
[ -d $R/docs ] && cp -r $R/docs/stages $R/docs/TOOLS.md $R/docs/RESEARCH*.md $R/docs/LAYOUT*.md docs/
cp $R/README-REPO.md README.md
# (stage 55) the players' README of the game folder
mkdir -p game; cp $R/game/README.TXT game/
grep -qx 'game/\*' .gitignore || sed -i 's|^game/$|game/*\n!game/README.TXT|' .gitignore
git add -A
git diff --cached --quiet || git commit -q -m "$M"
git gc -q --prune=now
echo "$O: $(git log --oneline | wc -l) commits on master (was $was), $(git log --oneline oracle | wc -l) on oracle;" \
  "authors: $(git log --all --format='%an <%ae>' | sort -u | tr '\n' ' ')"
