#!/usr/bin/env bash
# Render Claude Ctrl's screens on a desktop (no board), Dark and Light.
# Needs gcc/g++, git. Usage (from the repo root): bash tools/sim/run_claude.sh
# For the PC build's screens: HOST=win bash tools/sim/run_claude.sh (pictures in .../win-dark, win-light).
# Pictures land in tools/sim/.build/claude/dark and .../light as .ppm files.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd); S=$ROOT/tools/sim; W=$S/.build
mkdir -p $W/o $W/claude/dark $W/claude/light
[ -d $W/lvgl ] || git clone -q --depth 1 --branch v9.5.0 https://github.com/lvgl/lvgl $W/lvgl
FL="-O1 -w -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I $S/stub -I $ROOT/include -I $ROOT/src -I $W/lvgl -I $W/lvgl/src"
export FL
find $W/lvgl/src -name '*.c' | xargs -P 4 -n 1 sh -c 'o="'$W'"/o/$(echo "$1" | md5sum | cut -c1-12).o; [ -f "$o" ] || gcc -c $FL "$1" -o "$o"' _
for f in $ROOT/src/assets/*.c; do gcc -c $FL $f -o $W/o/a_$(basename $f .c).o; done
g++ -std=gnu++17 -c $FL $S/stub/ble_kbd_impl.cpp -o $W/o/ble.o
P=; H=; [ "$HOST" = win ] && P=win- && H=-DHOST_WIN
for T in dark light; do
  [ $T = light ] && X=-DTHEME_LIGHT || X=
  X="$X $H"; mkdir -p $W/claude/$P$T
  g++ -std=gnu++17 -c $FL $X -include lvgl.h $S/claude_harness.cpp -o $W/claude_$P$T.o
  g++ $W/claude_$P$T.o $W/o/*.o -o $W/claude_sim_$P$T -lm
  (cd $W/claude/$P$T && ../../claude_sim_$P$T)
done
