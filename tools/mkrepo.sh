#!/bin/bash
# UQM-M68K - The Ur-Quan Masters for the Atari STE
# Copyright (C) 2026 Nuke Bloodaxe
# This program is free software, under the GNU General Public License,
# version 2 or (at your option) any later version; see COPYING.
# mkrepo.sh OUTDIR [UQM_SRC_TGZ] - (stage 31) the GitHub repository
# (nukebloodaxe/UQM-M68K) as a fresh git repo in OUTDIR, laid out as the
# working folder: port/ (UQM's source with the Atari commits - its whole
# history, moved under port/ - and the "oracle" branch likewise), tools/, tc/
# (toolchain glue and libcmini's source, no build output), assets/ (the
# sigil), eval/ (screenshots), docs/ (HANDOFF.md, the stage notes, the
# evaluation), README.md, COPYING (UQM's GPL v2, from the source tgz, default
# /home/claude/uqm-0.8.0-src.tgz). Every commit is Nuke Bloodaxe's (Claude
# as co-author in the message). Packs (UQM.PAK, MUSIC*.PAK, SURF.PAK, speech)
# are content-derived and big: release assets, not in the repo.
# Push: cd OUTDIR; git remote add origin git@github.com:nukebloodaxe/UQM-M68K;
# git push -u origin master oracle
set -e
R=$(cd $(dirname $0)/..; pwd); O=$1; SRC=${2:-/home/claude/uqm-0.8.0-src.tgz}
[ -n "$O" ] || { echo "usage: mkrepo.sh OUTDIR [UQM_SRC_TGZ]"; exit 1; }
N="Nuke Bloodaxe"; E="nuke_bloodaxe@nuke-bloodaxe.org"
rm -rf $O; git clone -q --no-local $R/port $O; cd $O
git branch -q oracle origin/oracle 2>/dev/null || true
git remote remove origin
git config user.name "$N"; git config user.email "$E"; git config commit.gpgsign false
# the history under port/
FILTER_BRANCH_SQUELCH_WARNING=1 git filter-branch -f --index-filter '
  git ls-files -s | sed "s#\t\"*#&port/#" |
    GIT_INDEX_FILE=$GIT_INDEX_FILE.new git update-index --index-info &&
  { [ ! -f "$GIT_INDEX_FILE.new" ] || mv "$GIT_INDEX_FILE.new" "$GIT_INDEX_FILE"; }
' -- master oracle >/dev/null
git for-each-ref --format='%(refname)' refs/original | xargs -r -n1 git update-ref -d
git checkout -q master
# the rest of the working folder
(cd $R && tar cf - --exclude __pycache__ --exclude '*.log' --exclude '*.pyc' \
  --exclude tc/build --exclude tc/lib --exclude '*.o' tools tc assets eval) | tar xf -
mkdir -p docs; cp $R/HANDOFF.md $R/STAGE*-NOTE.md $R/UQM-STE-EVALUATION.md docs/
# (stage 38) the handoff's per-stage records and the tools' page
[ -d $R/docs ] && cp -r $R/docs/stages $R/docs/TOOLS.md docs/
cp $R/README-REPO.md README.md
# (stage 55) the players' README of the game folder
mkdir -p game; cp $R/game/README.TXT game/
t=$(mktemp -d); tar xzf $SRC -C $t uqm-0.8.0/COPYING; cp $t/uqm-0.8.0/COPYING COPYING; rm -rf $t
cat > .gitignore <<'G'
game/*
!game/README.TXT
packs/
port/obj/
tc/build/
tc/lib/
*.o
__pycache__/
G
git add -A
git commit -q -m "Repository layout: tools, toolchain glue, the sigil, screenshots, docs, README, COPYING

The working folder of the Atari STE port as one repository: port/ holds
UQM 0.8.0's source and the port's history; tools/ the pack builders, test
and profiling scripts and the autoplay sessions; tc/ the toolchain glue;
docs/ the handoff, the stage notes and each stage's record (docs/stages).

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_01SLHmeCQusesKFvRYnjxafK"
git gc -q --prune=now
echo "$O: $(git log --oneline | wc -l) commits on master, $(git log --oneline oracle | wc -l) on oracle;" \
  "authors: $(git log --all --format='%an <%ae>' | sort -u | tr '\n' ' ')"
