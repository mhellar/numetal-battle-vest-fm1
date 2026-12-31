# BATTLE VEST on iPhone, iPad and Mac (RemoteFM1)

[RemoteFM1](https://apps.apple.com/app/remotefm1/id6827935496) is a free app by Quixotic7 that runs FM-1 firmware, with
or without an FM-1. This folder is the port; the firmware itself is unchanged. It installs nothing on your FM-1.

1. Install RemoteFM1.
2. Download [battlevest-1.0.1.rfm1](https://github.com/mhellar/numetal-battle-vest-fm1/releases/download/v1.0.1/battlevest-1.0.1.rfm1)
   on the iPhone or iPad, open it in Files and choose RemoteFM1.
3. Hold **EDIT** and press **REC**: the demo beat. Press **PLAY**: GRAB. Turn **SELECT**: scratch.

**Your own sound:** turn on the audio input in RemoteFM1. It is the microphone or a USB audio interface; it cannot take
the sound of other apps. The input also plays through the output, so use headphones with the microphone, or it can
feed back.

The rest is in the [manual](../README.md#manual). The FM-1's USB sound card, screen mirror and MIDI jack are not in this version.

**Status:** tested on a computer in wasm3, the kind of engine the app uses. Not yet tested on an iPhone or iPad.

## Build it

With Emscripten 6.0.13 on the path (Linux or macOS): `remotefm1/build.sh`. It fetches
[FM1VST](https://github.com/Quixotic7/FM1VST)'s toolchain and this firmware at fixed commits and adds the files in `glue/`.

Licence: GPL-3.0-only, like the firmware ([LICENSING.md](../LICENSING.md)). The glue follows FM1VST's Dinghy ports, GPL-3.0-only.
