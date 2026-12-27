#!/bin/bash
# Build disc/ into build/megarally.iso + .cue, in WSL.
# The repo path contains a space, which make can't handle, so the disc sources are mirrored
# into ~/megarally-build and built there. Always builds clean (make doesn't track #include).
# From Windows: run.bat. From Git Bash: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/build.sh [REGION=US VIDEO=NTSC]
set -euo pipefail
MEGADEV_COMMIT=7a7246c
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="$HOME/megarally-build"
if [ ! -d "$HOME/src/megadev" ]; then
  git clone -q https://github.com/drojaazu/megadev "$HOME/src/megadev"
  git -C "$HOME/src/megadev" checkout -q "$MEGADEV_COMMIT"
fi
rm -rf "$WORK"; mkdir -p "$WORK"
cp -r "$ROOT/disc/." "$WORK/"
cd "$WORK"
make "$@" all
mkdir -p "$ROOT/build"
cp megarally.iso "$ROOT/build/"
printf 'FILE "megarally.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n' > "$ROOT/build/megarally.cue"
echo "built build/megarally.iso and build/megarally.cue"
