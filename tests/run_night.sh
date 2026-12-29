#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# NU//METAL SKRATCHMASTER: TOUGH GUY VEST EDITION on this computer, every case at once: tests/run_night.sh [case ...] (tests/night.py) -> build/host/night/
# Built with the address and overflow checks on; needs python3 with numpy.
cd "$(dirname "$0")/.." || exit 1
O=build/host/night
mkdir -p $O
cc -O2 -g -Wall -Wno-unused-function -Wno-unused-variable -fsanitize=address,undefined -fno-sanitize=shift \
   -fno-sanitize-recover=undefined -DDINGHY_HOST -DAPP_VER='"dev"' -Ifirmware/src -Ifirmware/gen -o $O/night \
   firmware/src/dinghy.c firmware/src/pd/pd_core.c firmware/src/pd/pd_looper.c firmware/src/pd/pd_deck.c || exit 1
exec python3 tests/night.py $O "$@"
