#!/bin/bash
# Checks the two sound pages' chip models against Genesis Plus GX's. Run from Git Bash (Node here, gcc in WSL).
cd "$(dirname "$0")/check" && mkdir -p build && node ym.js gen && node pcm.js gen
MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash -c 'grep -v "include \"shared.h\"" ~/src/Genesis-Plus-GX/core/sound/ym2612.c > build/ym.inc; gcc -O2 -w -Ibuild -o build/ymref ymref.c -lm && ./build/ymref < build/ymcmd.txt > build/ymref.txt; gcc -O2 -w -fwrapv -o build/pcmref pcmref.c && ./build/pcmref < build/pcmcmd.txt > build/pcmref.txt'
node ym.js; node pcm.js
