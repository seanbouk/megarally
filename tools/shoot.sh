#!/bin/bash
# Boot build/megarally.iso headless in Genesis Plus GX and save private/shots/last.png.
# Usage (Git Bash): MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/shoot.sh [frames] [extra retro_run args]
# retro_run.py also takes --shot FRAME:file.png and --press FRAME:button[:frames].
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FRAMES="${1:-1500}"; shift || true
SYS="$HOME/ascent-emu/system"; mkdir -p "$SYS" "$ROOT/private/shots"
[ -f "$SYS/bios_CD_E.bin" ] || cp "$ROOT/bios/bios_CD_E.bin" "$SYS/bios_CD_E.bin"
python3 "$ROOT/tools/emu/retro_run.py" --core "$HOME/src/Genesis-Plus-GX/genesis_plus_gx_libretro.so" \
  --system "$SYS" --content "${ISO:-$ROOT/build/megarally.iso}" --frames "$FRAMES" \
  --shot "$FRAMES:$ROOT/private/shots/${LAST:-last}.png" --quiet "$@"
