#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds battlevest-1.0.1.rfm1 (see README.md): remotefm1/build.sh [WORKDIR]   (default ~/battlevest-rfm1-work)
# Needs git, python3, cmake 3.22+, a C compiler, and Emscripten 6.0.13 on the path (source emsdk_env.sh first).
set -eo pipefail
H="$(cd "$(dirname "$0")" && pwd)"; W="${1:-$HOME/battlevest-rfm1-work}"
FM1VST=e50e77ec41dedd8d8c041186a7d01978c80570e2       # Quixotic7/FM1VST: the .rfm1 toolchain
FIRMWARE=32968d3b2cba7745bd82be3c593884e9360fc6d0     # this repository: the firmware source the file is built from
command -v emcc >/dev/null || { echo "build.sh: no emcc (source emsdk_env.sh)"; exit 1; }
mkdir -p "$W"; cd "$W"
[ -d fm1vst ] || git clone -q https://github.com/Quixotic7/FM1VST fm1vst
cd fm1vst; git checkout -q $FM1VST
[ -d cores/BattleVest ] || git clone -q https://github.com/mhellar/numetal-battle-vest-fm1 cores/BattleVest
git -C cores/BattleVest checkout -q $FIRMWARE
cp "$H"/glue/* core-glue/dinghy/
# dinghy_glue.h: an optional hook, no change for a core that does not define it
G=core-glue/dinghy/dinghy_glue.h
grep -q FM1CORE_DG_FB_DRAWN $G || python3 - $G <<'P'
import sys
p = sys.argv[1]; s = open(p, encoding="utf8").read()
a = "    if (memcmp(fm1core_dg_fb_seen, fb, sizeof fm1core_dg_fb_seen)) {"
assert s.count(a) == 1
s = s.replace(a, "    if (FM1CORE_DG_FB_DRAWN() && memcmp(fm1core_dg_fb_seen, fb, sizeof fm1core_dg_fb_seen)) {")
s = s.replace("#pragma once\n", "#pragma once\n\n#ifndef FM1CORE_DG_FB_DRAWN\n#define FM1CORE_DG_FB_DRAWN() 1   /* (a shim that knows: 0 while nothing was drawn since the last call) */\n#endif\n", 1)
open(p, "w", encoding="utf8", newline="\n").write(s)
P
cmake -S . -B build-rfm1 -DFM1_RFM1_ONLY=ON -DFM1_PUBLIC_BUILD=ON -DFM1_ONLY_CORES=battlevest >/dev/null
cmake --build build-rfm1 --target rfm1_battlevest rfm1_run -j4
ctest --test-dir build-rfm1 -R '^rfm1_battlevest$' --output-on-failure
python3 tools/rfm1_check.py build-rfm1/rfm1/battlevest-*.rfm1
sha256sum "$PWD"/build-rfm1/rfm1/battlevest-*.rfm1
