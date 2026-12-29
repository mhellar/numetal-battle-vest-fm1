# NU//METAL SKRATCHMASTER: TOUGH GUY VEST EDITION

**Grab it. Scratch it. Wreck it.** A sampler and scratch deck firmware for the M-VAVE FM-1. Play anything on your
computer, press PLAY, and the last bars of it are a record under your hand.

### [Install it from your browser](https://mhellar.github.io/numetal-tough-guy-vest-fm1/) (Chrome or Edge)

![The FM-1 with the Biohazard jog wheel](docs/img/hero.jpg)

| | | |
| --- | --- | --- |
| ![boot screen](docs/img/boot.png) | ![a two bar loop on the deck](docs/img/loop.png) | ![the 16 punch effects](docs/img/punch.png) |

This is the sampler fork of [SKRATCHMASTER PRO](https://github.com/mhellar/numetal-skratchmaster-pro-fm1), and it does
not replace it. PRO has the robot voice, the endless records and the practice beat. Tough Guy Vest has none of those:
its record is whatever you feed it. The FM-1 holds one firmware at a time, and you can go back to PRO from its own page.

# Manual

[Install](#install) · [Your first scratch](#your-first-scratch) · [Get sound in](#get-sound-in) · [GRAB and REC](#grab-and-rec) ·
[Keys](#the-keys) · [Knobs](#the-knobs) · [Buttons](#the-buttons) · [PUNCH](#punch-16-effects) · [Settings](#settings) ·
[MIDI](#midi) · [If something is wrong](#if-something-is-wrong) · [Build it](#build-it)

## Install

1. Charge the FM-1, plug it in with a USB **data** cable and switch it on.
2. Close anything else that may be using it: your DAW, the FM-1 editor, a screen mirror.
3. Open the [installer](https://mhellar.github.io/numetal-tough-guy-vest-fm1/) in Chrome or Edge on a computer, press **INSTALL** and allow MIDI.
4. Leave the cable alone until the FM-1 restarts on its own.

It replaces the firmware that is on the FM-1 now. **If an install gets cut off**, hold **OCT-** while switching the
FM-1 on: that starts only the updater. Then press INSTALL again. Installing is at your own risk.

FM-1s sold since autumn 2026 have a different flash chip. This version includes the same support for it as PRO 4.0.2,
but has itself been installed only on an older FM-1 so far.

## Your first scratch

No computer audio needed:

1. Hold **EDIT** and press **REC**: the demo beat plays.
2. Press **PLAY**: that is GRAB. The last two bars are now a loop, drawn on the screen.
3. Hold **EDIT** and press **REC** again to stop the demo beat. Your loop keeps going.
4. Turn **SELECT**, the jog. You are scratching. Let go and the loop comes back on the beat.
5. Hold one of the first 16 keys to scratch from that spot, or one of the top six for a ready-made technique.
6. Tap **FX**, then hold keys 1 to 16: the punch effects. Tap **FX** again to leave.

## Get sound in

Over USB the FM-1 is also a sound card. Pick it as your computer's audio output (Windows calls it
**Speakers (Felucca)**) and play a song, a video or your DAW. You hear it from the FM-1. The PLAY light is on while
sound comes in.

The computer sees an audio input too: that is the FM-1's output, so you can record what you do.

## GRAB and REC

The FM-1 is always listening, so you press **after** you hear something good.

- **PLAY = GRAB.** Takes the last bars you heard. **PRESETS** sets how much: 1 beat, 2 beats, 1 bar, 2 bars or 4 bars.
- With a MIDI clock, GRAB takes whole bars. Without one it listens for the beat (the screen shows the tempo it HEARD)
  and cuts on the beat nearest your press.
- A GRAB reaches back about 6.5 seconds. If what you asked for is longer than that, you get the next shorter length.
- **REC** records the normal way, up to 10 seconds: press to start, press to close the loop, press again to overdub,
  and again to go back to playing. With a clock it waits for the bar and stops by itself after the GRAB length.
- **GLO** stops and starts the loop. Hold it for 2 seconds to clear it.
- A loop longer than about 6.5 seconds uses the whole tape. Clear it before the next GRAB.
- The loop lives in memory only: **it is gone when you switch off.**

If loops start a little off, hold **EDIT** and turn **KNOB2** (CUT). First hit clipped: turn it down. A bit of the beat
before at the start: turn it up.

## The keys

Count every key from the left, black ones too.

| Keys | Tap | Hold |
| --- | --- | --- |
| 1 to 16 | play that slice of the loop | scratch it there, with the technique you picked |
| 17 to 21 | | FREEZE, REVERSE, HALF, CHOP, RISER |
| 22 to 27 | | CHIRP, TRANSFORM, FLARE, ORBIT, CRAB, SCRIBBLE, where the needle is |

The loop is cut into slices at its hits: 16, or 8 when it is short. Stop the loop with GLO and the slices play on
their own, like pads.

## The knobs

| Knob | Turn | HOME held (settings) | EDIT held |
| --- | --- | --- | --- |
| SELECT | the jog: your hand on the record | BPM | |
| ALGORITHM | the technique: 17, and COMBO | REACH | |
| KNOB1 | FILTER: low-pass, open, high-pass | IN | technique |
| KNOB2 | ECHO | TAPE | CUT, in ms |
| KNOB3 | CRUSH | HAND | GRAB length |
| KNOB4 | VERB | JOG | IN |
| PRESETS | GRAB length | TORQUE | |

The EDIT column is there for big wheels that cover the knobs beside SELECT.

**Techniques:** BABY, DRAG, STAB, FORWARD, BACKWARD, CHIRP, TRANSFORM, TEAR, FLARE, 2-CLICK, ORBIT, CRAB, TWIDDLE, TAZER,
SCRIBBLE, HYDROPLANE, LASER. COMBO chains them into routines.

![ORBIT drawn as a score](docs/img/technique.png)

## The buttons

| Button | Press or hold | EDIT held + |
| --- | --- | --- |
| PLAY | GRAB | AUTO LEVEL: evens out quiet and loud sources |
| REC | record, close, overdub | DEMO BEAT on / off |
| GLO | loop stop / play; hold 2 s: clear | DROP: GRID (back on the beat) or FREE (on from where your hand left it) |
| ARP | BACKSPIN | |
| SEQ | BRAKE; again: power back on | |
| ENV | CLOUD on / off; the jog walks through it | WEAR: the tape wears as it plays |
| LFO | hold: CUT, the fader on 32nds | EVOLVE: slices drift about |
| SEL | hold: RATCHET, 1/16 then 1/32 | HAMSTER: the fader flipped |
| FX | tap or hold: PUNCH | hold: DRY, knob effects off |
| OCT- / OCT+ | the deck's pitch, a semitone at a time | GRAB length |
| HOME | hold: settings; tap: pitch back to 0 | |
| SAVE | save your settings now | SYNC: follow a MIDI clock, or not |

Hold EDIT and the screen shows this map.

![the EDIT map](docs/img/map.png)

## PUNCH: 16 effects

Tap **FX** to switch the first 16 keys to effects (tap again to leave), or hold FX while you play them. Each one is on
while its key is down and works on the whole mix, the computer's sound included. The **wheel** sets the depth of the one
you pressed last.

| | | | |
| --- | --- | --- | --- |
| 1 STUTTER | 2 BUILD | 3 REVERSE | 4 STOP |
| 5 SCRATCH | 6 PITCH | 7 GATE | 8 PUMP |
| 9 LOWPASS | 10 HIPASS | 11 COMB | 12 RING |
| 13 CRUSH | 14 FOLD | 15 ECHO | 16 SPACE |

- 1 to 6 bend time: one at a time, the newest wins. All the others stack.
- **SCRATCH** puts the wheel on the live mix. No GRAB needed.
- **Latch:** press EDIT while you hold an effect and it stays on. Tap its key to let it go.
- **MOTION:** in PUNCH, press REC and play. Your punches are written into the loop. Press REC again to play them back;
  hold REC to wipe them.

## Settings

Hold **HOME** and turn:

| Knob | Setting | |
| --- | --- | --- |
| SELECT | BPM | the tempo when there is no clock and no loop |
| ALGORITHM | REACH | how far a technique throws the record |
| KNOB1 | IN | the computer's level in the mix |
| KNOB2 | TAPE | the loop's level |
| KNOB3 | HAND | how far a scratch sits above the loop |
| KNOB4 | JOG | how far the record moves per turn: 100 % is a real 33 1/3 |
| PRESETS | TORQUE | how hard the motor pulls |

![the settings page](docs/img/settings.png)

## MIDI

Clock comes in over USB or the TRS jack and sets the tempo; Start sets the bar. The top bar then says **EXT**.

| In | |
| --- | --- |
| Notes 48 to 74 | the 27 keys |
| Notes 80 to 95 | the 16 PUNCH effects |
| CC 118 | GRAB |
| CC 119 | asks for the processor load; the answer is CC 119 |

| Out | |
| --- | --- |
| Notes 48 to 74, 80 to 95 | the keys and punches you play |
| CC 20, 21, 22 | hand on the record, fader, platter position: for visuals |

[FM-1 Mirror](https://github.com/pfkellogg/fm1-mirror) can show the FM-1's screen on your computer.

## If something is wrong

| | |
| --- | --- |
| **No FM-1 found** in the installer | Use a data cable, close your DAW, replug, try again. |
| **NO SOUND IN** | The computer is playing somewhere else. Pick the FM-1 as its audio output. |
| **WAIT: TAPE FILLING** | It needs a moment to listen first. If a long loop is on the tape, clear it: hold GLO. |
| Loops drift against your DAW | Send MIDI clock to the FM-1, and check SYNC is on FOLLOW (EDIT + SAVE). |
| It will not start | Hold **OCT-** while switching on, then install again. |
| You want PRO back | Install it from [its page](https://mhellar.github.io/numetal-skratchmaster-pro-fm1/). |

Found a bug? [Open an issue](https://github.com/mhellar/numetal-tough-guy-vest-fm1/issues).

## Build it

You need Linux on x86-64 (or macOS with Docker, or Windows with WSL), Python 3 with Pillow and numpy, the JieLi toolchain
and the JieLi AC79 SDK:

```sh
pip3 install Pillow numpy mido python-rtmidi
tools/get_toolchain.sh                      # JieLi's clang for the chip, to ~/.jieli/toolchain
git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
    https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK

tests/run_night.sh                          # the checks, on your computer
./build.sh --release 1.0                    # -> build/numetal-tough-guy-vest-1.0.fwsc
python3 tools/fm1_install.py build/numetal-tough-guy-vest-1.0.fwsc
```

The app is [firmware/src/dinghy.c](firmware/src/dinghy.c), the effects are [punch.h](firmware/src/punch.h), the tape and
the deck are in [firmware/src/pd/](firmware/src/pd). [docs/API.md](docs/API.md) and [docs/RULES.md](docs/RULES.md) describe the
platform. The package identity is `FM-1_995`.

## Credits and licence

By Mark Hellar / Hellar Studios, with Claude. GPL-3.0-only: see [LICENSE](LICENSE) and [LICENSING.md](LICENSING.md).

Built on [Dinghy](https://github.com/zvenson/dinghy) (zvenson), [Felucca](https://github.com/hugelton/Felucca) and
[Pendel](https://github.com/hugelton/pendel) (Leo Kuroshita, Hügelton Instruments) and
[SLOOP](https://github.com/isod89/sloop-fm1) (isod89). M-VAVE and FM-1 belong to their owners; this firmware is not made
or endorsed by them.
