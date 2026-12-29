#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""NU//METAL SKRATCHMASTER: TOUGH GUY VEST EDITION's checks on the host build: is the GRAB what came in, is it on the grid, does it stay there, does
anything break. night.py OUTDIR [case ...]; the cases run at the same time."""
import math, os, random, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
O = Path(sys.argv[1]); FS = 44100
OCTD, OCTU, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)

def wav_write(p, x):
    import wave
    w = wave.open(str(p), "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(FS)
    w.writeframes(np.repeat(np.clip(x, -32767, 32767).astype("<i2"), 2).tobytes()); w.close()
def wav_read(p):
    return np.frombuffer(open(p, "rb").read()[44:], "<i2").reshape(-1, 2).astype(float)
def music(bpm, secs, seed=1):
    """drums, a bass, bright noise hats; every beat different, so a wrong lag cannot match"""
    r = np.random.default_rng(seed); n = int(FS * secs); x = np.zeros(n + FS); b = 60 / bpm
    for k in range(int(secs / b)):
        at = round(k * b * FS); t = np.arange(int(.3 * FS)) / FS
        x[at:at + len(t)] += .5 * np.sin(2 * np.pi * (50 * t + 4 * (1 - np.exp(-t * 30)))) * np.exp(-t * 9)
        f = r.uniform(80, 700); x[at:at + len(t)] += .2 * np.sin(2 * np.pi * f * t) * np.exp(-t * 4)
        for h in range(4):
            ah = round((k + h / 4) * b * FS); th = np.arange(int(.05 * FS)) / FS
            x[ah:ah + len(th)] += r.uniform(.05, .25) * r.uniform(-1, 1, len(th)) * np.exp(-th * 70)
    return x[:n] * 28000
def clock(bpm, t0, t1):
    ev = [(t0, "midi 0xFA 0 0")]; k = 0
    while (t := t0 + k * 60000 / bpm / 24) < t1:
        ev.append((t, "midi 0xF8 0 0")); k += 1
    return ev
def script(name, ev, end):
    p = O / f"{name}.txt"
    p.write_text("".join(f"{int(t)} {s}\n" for t, s in sorted(ev, key=lambda e: int(e[0]))) + f"{end} end\n")
    return p
def run(name, ev, end, src=None, at=500, exe="night"):
    script(name, ev, end)
    env = dict(os.environ, HOST_USB_AT=str(at), ASAN_OPTIONS="detect_leaks=0", UBSAN_OPTIONS="halt_on_error=1")
    if src is not None:
        wav_write(O / f"{name}_in.wav", src); env["HOST_USB_IN"] = str(O / f"{name}_in.wav")
    r = subprocess.run([str(O / exe), str(O / name), str(O / f"{name}.txt")], env=env, capture_output=True, text=True, timeout=55)
    if r.returncode: raise SystemExit(f"{name}: CRASH {r.returncode}\n{r.stdout[-500:]}\n{r.stderr[-2500:]}")
    return wav_read(O / f"{name}.wav"), r.stdout
def lag(a, b, most):
    """how much later b is than a, frames, and their correlation there"""
    n = 1 << math.ceil(math.log2(len(a) * 2)); c = np.fft.irfft(np.fft.rfft(b, n) * np.conj(np.fft.rfft(a, n)), n)
    c = np.concatenate([c[-most:], c[:most + 1]]); i = int(np.argmax(c))
    return i - most, c[i] / math.sqrt((a @ a) * (b @ b) + 1e-9)
DRY = [(950, f"hold {1 << HOME}"), (1000, "enc 2 -15"), (1050, "hold 0"), (1100, "enc 5 -15")]   # IN 0, VERB 0: the record alone

def grab():
    """GRAB on a 120 BPM clock: the loop is the last whole 2 bars, in place, clean"""
    s = music(120, 9); y, _ = run("grab", clock(120, 500, 16000) + DRY + [(1200, f"hold {1 << HOME}"), (1250, "enc 3 -8"), (1300, "hold 0"),   # TAPE down: under the bus comp and the limiter
                (6700, f"btn {PLAY}")], 16000, s)
    y = y.mean(1); bars = 4 * FS                         # after the source is gone: loop passes, against the source's bars
    base = int(.5 * FS); a = s[int(2 * FS):int(6 * FS)]; b = y[base + int(10 * FS):base + int(14 * FS)]
    w = np.exp(-2j * np.pi * np.fft.rfftfreq(len(a)))        # the source as the master passes it: its 27 Hz high-pass
    a = np.fft.irfft(np.fft.rfft(a) * (1 - 1 / 256) * (1 - w) / (1 - (1 - 1 / 256) * w))
    l, _ = lag(a, b, 3000); b = np.roll(b, -l); c = a @ b / math.sqrt((a @ a) * (b @ b))   # (a loop: round its seam)
    g = np.dot(a, b) / np.dot(a, a); f = np.fft.rfftfreq(len(a), 1 / FS); A, B = abs(np.fft.rfft(a)), abs(np.fft.rfft(b))
    band = lambda lo, hi: 20 * math.log10(np.sqrt((B[(f > lo) & (f < hi)] ** 2).sum() / (A[(f > lo) & (f < hi)] ** 2).sum()) / g)
    return abs(l) < 700 and c > .99, f"lag {l} fr ({l / 44.1:.1f} ms), corr {c:.4f}, gain {g:.2f}, 6-10 kHz {band(6e3, 1e4):+.1f} dB, 12-16 kHz {band(12e3, 16e3):+.1f} dB"
def drift():
    """a loop held for 50 s to a 97.3 BPM clock whose ticks land on whole ms: how far off the grid it gets"""
    bpm = 97.3; s = music(bpm, 9); y, _ = run("drift", clock(bpm, 500, 60000) + DRY + [(8200, f"btn {PLAY}")], 60000, s)
    y = y.mean(1); two = 8 * 60 / bpm * FS; out = []
    ref = None
    for k in range(3, 11):
        i = int(.5 * FS + k * two); seg = y[i:i + int(two)]
        if len(seg) < int(two): break
        if ref is None: ref = seg
        else: out.append(lag(ref, seg, 3000)[0])
    return len(out) >= 5 and max(map(abs, out)) < 450, "off by " + " ".join(f"{v / 44.1:+.1f}" for v in out) + " ms, pass by pass"
def resync():
    """the clock speeds up by 0.3 % under a held loop (13 ms a pass): it is put back at the seam, to within a pass"""
    s = music(120, 9); c = clock(120, 500, 10500); t = c[-1][0]
    c += [(t + (k + 1) * 60000 / 120.36 / 24, "midi 0xF8 0 0") for k in range(int(48 * 45))]
    y, _ = run("resync", c + DRY + [(6700, f"btn {PLAY}")], 54000, s); y = y.mean(1); out = []
    g = s[2 * FS:4 * FS]; bar = 4 * 60 / 120.36 * FS                  # the loop's first bar, looked for where the clock has it
    for k in range(4, 21, 2):
        i = int((t + 1000 / 48) / 1000 * FS + k * bar); out.append(lag(g, y[i:i + len(g)], 3000)[0] / 44.1)
    return max(map(abs, out)) < 25, "off by " + " ".join(f"{v:+.0f}" for v in out) + " ms (free running it would be " + f"{20 * 2000 * .003:.0f})"
def rec():
    """REC on the clock: waits for the one, closes itself after 1 bar; without a clock, the hand closes it"""
    s = music(120, 9); _, o = run("rec", clock(120, 500, 9000) + DRY + [(1200, "enc 6 -1"), (3000, f"btn {REC}")], 12000, s)
    y = wav_read(O / "rec.wav").mean(1); i = int(8.5 * FS); a = y[i:i + 2 * FS]; b = y[i + 2 * FS:i + 4 * FS] if len(y) > i + 4 * FS else y[i - 2 * FS:i]
    l, c = lag(a[:FS], y[i + 2 * FS:i + 3 * FS], 500)
    return abs(l) <= 2 and c > .98 and np.abs(a).max() > 3000, f"1 bar repeats: lag {l}, corr {c:.4f}, peak {np.abs(a).max():.0f}"
def slices():
    """the loop stopped: a key plays its slice and only that"""
    s = music(120, 6); ev = clock(120, 500, 6400) + DRY + [(4700, f"btn {PLAY}"), (8000, f"hold {1 << GLO}"), (8060, "hold 0")]
    for i, k in enumerate((0, 5, 11, 15)): ev += [(9000 + i * 1000, f"keys {1 << k}"), (9080 + i * 1000, "keys 0")]
    y, _ = run("slices", ev, 13500, s); y = np.abs(y.mean(1)); r = []
    for i in range(4):
        t = int((9 + i) * FS); r.append((y[t:t + int(.2 * FS)].max(), y[t + int(.75 * FS):t + int(.97 * FS)].max()))
    return all(a > 1500 and b < 60 for a, b in r), "peak in the slice / after it: " + ", ".join(f"{a:.0f}/{b:.0f}" for a, b in r)
def wobble(name, unit, old=False):
    """a 1 kHz tone on the record, dragged steadily at 3 hand speeds: how much the pitch wavers (% rms, 5 ms steps)"""
    t = np.arange(8 * FS) / FS; s = 12000 * np.sin(2 * np.pi * 1000 * t); ev = DRY + [(6000, f"btn {PLAY}")]; spans = []; at = 9500
    for tps in (40, 80, 160):                            # transitions a second (80 = a turn a second)
        n = tps * 3 // 2
        ev += [(at + k * 1000 / tps * unit, f"enc {8 if unit == 1 else 0} 1") for k in range(n // unit)]
        spans.append((at + 500, at + 1400)); at += 3000
    y, _ = run(name, ev, at, s, exe="night_01" if old else "night"); y = y.mean(1); out = []
    for a, b in spans:
        x = y[int(a * FS / 1000):int(b * FS / 1000)]; X = np.fft.fft(x); X[len(x) // 2:] = 0; X[0] = 0
        ph = np.unwrap(np.angle(np.fft.ifft(X))); f = np.diff(ph[::220]) * FS / 220 / 2 / np.pi
        f = f[4:-4]; out.append((np.median(f), 100 * f.std() / max(abs(f.mean()), 1)))
    return out
def jog():
    """the jog by transitions: steady, and pitch in proportion to the hand"""
    r = wobble("jog", 1); m = [a for a, _ in r]
    return all(w < 12 for _, w in r) and 1.6 < m[1] / m[0] < 2.4 and 1.6 < m[2] / m[1] < 2.4, " ".join(f"{a:.0f}Hz +-{w:.1f}%" for a, w in r)
def level():
    """AUTO LEVEL: a source 16 dB quieter comes out as loud, and the loop as loud as the source; loud after quiet does not blast"""
    r = []; rms = lambda v: 20 * math.log10(np.sqrt((v * v).mean()) + 1)
    for i, g in enumerate((1.0, .35, .15)):
        y, _ = run(f"level{i}", clock(120, 500, 16000) + [(1100, "enc 5 -15")] + [(8700, f"btn {PLAY}")], 16000, music(120, 9.4) * g); y = y.mean(1)
        r.append((rms(y[int(6.5 * FS):int(8.5 * FS)]), rms(y[int(12.5 * FS):int(14.5 * FS)])))
    src = [a for a, _ in r]
    j = music(120, 12); j[:6 * FS] *= .1; y, _ = run("jump", [(1100, "enc 5 -15")], 13000, j); y = y.mean(1)
    blast = rms(y[int(6.5 * FS):int(7 * FS)]) - rms(y[int(11 * FS):int(12 * FS)])
    return max(src) - min(src) < 3 and all(abs(a - b) < 1.5 for a, b in r) and blast < 4, f"quiet to loud: first half second {blast:+.1f} dB; source/loop dB: " + ", ".join(f"{a:.1f}/{b:.1f}" for a, b in r)
def tempo():
    """no clock: the beat is heard; a sloppy press still cuts a whole number of beats, on the beat"""
    def one(q):
        bpm, off = q; n = f"tempo{bpm}"; s = music(bpm, 13, int(bpm)); b = 60000 / bpm
        press = 500 + round(11000 / b) * b + off
        y, _ = run(n, DRY + [(press, f"btn {PLAY}")], 24000, s); y = y.mean(1)[int(14.5 * FS):]
        n8 = 8 * b / 1000 * FS; c = [(lag(y[:int(3 * FS)], y[int(n8 * m):int(n8 * m) + int(3 * FS)], 1500), m) for m in (.5, 1, 2) if n8 * m + 3 * FS < len(y)]
        (l, k), m = max(c, key=lambda v: v[0][1] + (v[1] == 1) * .02)
        return bpm, m, l / 44.1, k
    with ThreadPoolExecutor(3) as ex: r = list(ex.map(one, ((87, 70), (102.4, -60), (120, 90), (128, -50), (140, 60))))
    return all(m == 1 and abs(l) < 12 and k > .9 for _, m, l, k in r), "; ".join(f"{b}: x{m} {l:+.1f} ms corr {k:.2f}" for b, m, l, k in r)
def note(t0, t1, k): return [(t0, f"midi 0x90 {80 + k} 100"), (t1, f"midi 0x80 {80 + k} 0")]
def idle():
    """nothing punched: bit for bit what 0.2 played, with and without the knobs"""
    if not (O / "night_02").exists(): return True, "SKIPPED: needs a host build of 0.2 as OUTDIR/night_02"
    ev = clock(120, 500, 12000) + [(4000, "enc 3 6"), (6700, f"btn {PLAY}"), (8000, "enc 5 6"), (9000, "keys 8"), (9100, "keys 0")]; s = music(120, 9)
    a, _ = run("idle2", ev, 12000, s, exe="night_02"); b, _ = run("idle3", ev, 12000, s); n = min(len(a), len(b))
    return np.array_equal(a[:n], b[:n]), f"largest difference {np.abs(a[:n] - b[:n]).max():.0f}"
def punch():
    """each of the 16 on live sound: is it there, does it let go"""
    s = music(120, 38); ev = clock(120, 500, 38000) + [(1100, "enc 5 -15")]; at = {}
    for k in range(16): at[k] = 3000 + 2000 * k; ev += note(at[k], at[k] + 1000, k)
    ev += [(at[4] + 200 + i * 20, f"enc 8 {1 if i // 8 % 2 else -1}") for i in range(38)]
    a, _ = run("dry", clock(120, 500, 38000) + [(1100, "enc 5 -15")], 37000, s); y, _ = run("punch", ev, 37000, s); a = a.mean(1); y = y.mean(1); r = []; bad = []
    for k in range(16):
        i = int((at[k] + 60) * FS / 1000); j = int((at[k] + 990) * FS / 1000); e = np.sqrt(((y[i:j] - a[i:j]) ** 2).mean()) / np.sqrt((a[i:j] ** 2).mean())
        i2 = int((at[k] + 1500) * FS / 1000); j2 = i2 + FS // 3; rel = np.sqrt(((y[i2:j2] - a[i2:j2]) ** 2).mean()) / np.sqrt((a[i2:j2] ** 2).mean())
        lev = np.sqrt((y[i:j] ** 2).mean() / (a[i:j] ** 2).mean()); r.append(f"{k + 1}:{e:.2f}/{rel:.2f}/{20 * math.log10(lev + 1e-6):+.0f}dB")
        if e < .15 or (k < 14 and rel > .35): bad.append(k + 1)
    L = 5512.5; i = int(3.2 * FS); st = [lag(y[i:i + 5000], y[i + round(L * m):i + round(L * m) + 5000], 40) for m in (1, 2, 3)]
    i = int(7.01 * FS); q = y[i + 500:i + 6500][::-1]; h = a[i - 12000:i + 2000]; c = np.correlate(h, q, 'valid')
    rv = (0, (c / np.sqrt(np.convolve(h * h, np.ones(len(q)), 'valid') * (q @ q))).max())
    return not bad and min(c for _, c in st) > .95 and rv[1] > .9, f"change held/after/level " + " ".join(r) + f"; stutter repeats {[(int(l), round(c, 2)) for l, c in st]}; reverse corr {rv[1]:.2f}" + (f"; BAD {bad}" if bad else "")
def clicks():
    """a smooth tone through every time effect, in and out: no jump in it. The roughest 1.5 ms, against the tone's own"""
    t = np.arange(16 * FS) / FS; s = 9000 * np.sin(2 * np.pi * 220 * t); ev = clock(120, 500, 16000) + [(1100, "enc 5 -15")]; r = []
    for k in range(6): ev += note(3000 + 2000 * k, 4037 + 2000 * k, k)
    ev += [(11200 + i * 20, f"enc 8 {1 if i // 8 % 2 else -1}") for i in range(38)]
    y, _ = run("clicks", ev, 16000, s); y = y.mean(1); d = np.abs(np.diff(y, 2)); own = d[int(2.5 * FS):int(2.9 * FS)].max()
    for k in range(6): r.append(d[int((2.98 + 2 * k) * FS):int((4.1 + 2 * k) * FS)].max() / own)
    return max(r) < 20, "x the tone's own: " + " ".join(f"{PN[k]}:{v:.1f}" for k, v in enumerate(r)) + f" (a hard cut would be ~{2 * np.abs(y).max() / own:.0f})"
PN = ("STUT", "BUILD", "REV", "STOP", "SCR", "PITCH")
def motion():
    """MOTION: a GATE written into the loop plays by itself on every pass, and CLEAR takes it out; EDIT latches; a loop's worth compared"""
    tone = lambda n: music(120, n) * .4 + 7000 * np.sin(2 * np.pi * 500 * np.arange(int(n * FS)) / FS)
    s = tone(7); two = 4 * FS
    ev = clock(120, 500, 26000) + [(1100, "enc 5 -15"), (6700, f"btn {PLAY}"), (9000, f"btn {FX}"), (9300, f"btn {REC}"), (10000, "keys 64"), (11000, "keys 0"),
        (12500, f"btn {REC}"), (21200, f"hold {1 << REC}"), (22300, "hold 0")]
    y, o = run("motion", ev, 26000, s); y = y.mean(1); q = lambda t: y[int(t * FS):int(t * FS) + FS]
    base, p1, p2, clr = q(8.6 + .0), q(14.0), q(18.0), q(24.0 + .0)
    g = lambda v: np.sort(np.abs(v[:len(v) // 441 * 441]).reshape(-1, 441).max(1))[:20].mean()
    same = lag(p1[2000:40000], p2[2000:40000], 600)
    ev = clock(120, 500, 9000) + [(1100, "enc 5 -15"), (2000, f"btn {FX}"), (3000, "keys 64"), (3300, f"hold {1 << EDIT}"), (3400, "hold 0"), (3500, "keys 0"), (7000, "keys 64"), (7080, "keys 0")]
    z, _ = run("latch", ev, 9000, tone(9)); z = z.mean(1); qz = lambda t: g(z[int(t * FS):int(t * FS) + FS])
    return same[1] > .97 and g(p1) < g(clr) * .5 and qz(4.5) < qz(7.6) * .5, f"two passes alike {same[1]:.3f}; quietest 200 ms: gated {g(p1):.0f}, cleared {g(clr):.0f}; latched {qz(4.5):.0f}, let go {qz(7.6):.0f}"
def mixscr():
    """SCRATCH on the live mix, no GRAB: silent while the hand is still, the pitch follows the hand"""
    t = np.arange(9 * FS) / FS; s = 9000 * np.sin(2 * np.pi * 1000 * t); ev = [(1100, "enc 5 -15")] + note(4000, 7000, 4)
    ev += [(5000 + k * 12.5, "enc 8 -1") for k in range(32)]
    y, _ = run("mixscr", ev, 9000, s); y = y.mean(1); st = np.abs(y[int(4.5 * FS):int(4.95 * FS)]).max(); x = y[int(5.1 * FS):int(5.36 * FS)]
    f = np.argmax(np.abs(np.fft.rfft(x * np.hanning(len(x)), 1 << 17))) * FS / (1 << 17); want = 80 * 794 / FS * 1000
    return st < 60 and abs(f / want - 1) < .12, f"still {st:.0f}, dragged {f:.0f} Hz (the hand's speed: {want:.0f})"
def screens():
    """a film of the screen, for looking at (build/host/night/screens-*.ppm)"""
    s = music(120, 6); ev = clock(120, 500, 14000) + [(4700, f"btn {PLAY}"), (7000, "keys 0x20"), (7100, "keys 0"), (8000, "keys 0x1000000"), (8900, "keys 0"),
        (9500, f"hold {1 << EDIT}"), (10500, "hold 0"), (11000, f"hold {1 << HOME}"), (12000, "hold 0"), (12600, f"btn {FX}"), (12700, "keys 0x101"), (13100, "enc 0 3")]
    subprocess.run([str(O / "night"), str(O / "screens"), str(script("screens", ev, 14000)), "2"], check=True, capture_output=True, timeout=55,
                   env=dict(os.environ, HOST_USB_AT="500", HOST_USB_IN=str(wav_write(O / "screens_in.wav", s) or O / "screens_in.wav"), ASAN_OPTIONS="detect_leaks=0"))
    return True, "written"
def moves():
    """a tour of everything the hands can do, on a grabbed loop: sound out of each, no clipping, no DC"""
    s = music(120, 6); ev = DRY + [(4700, f"btn {PLAY}")]; t = 7000; names = []
    def at(n, *e):
        nonlocal t; names.append((n, t)); ev.extend((t + d, x) for d, x in e); t += 1500
    for k in range(16, 27): at(f"key{k + 1}", (0, f"keys {1 << k}"), (900, "keys 0"))
    at("hold slice", (0, "keys 8"), (900, "keys 0"))
    at("jog", *[(i * 25, f"enc 0 {1 if i // 8 % 2 else -1}") for i in range(36)])
    at("backspin", (0, f"btn {ARP}")); at("brake", (0, f"btn {SEQ}"), (900, f"btn {SEQ}"))
    at("cloud", (0, f"btn {ENV}"), (300, "enc 0 6"), (900, f"btn {ENV}"))
    at("cut", (0, f"hold {1 << LFO}"), (900, "hold 0")); at("ratchet", (0, f"hold {1 << SEL}"), (900, "hold 0"))
    at("fx", (0, "enc 2 -5"), (0, "enc 3 12"), (0, "enc 4 9"), (0, "enc 5 9"))
    y, _ = run("moves", ev, t + 500, s); m = y.mean(1); q = []
    for n, a in names:
        v = m[int(a / 1000 * FS):int((a + 850) / 1000 * FS)]; q.append((n, np.sqrt((v * v).mean())))
    pk = np.abs(y).max(); bad = [n for n, v in q if v < 200]
    return not bad and pk <= 30500 and abs(m[7 * FS:].mean()) < 60, f"peak {pk:.0f}; rms " + " ".join(f"{n}:{v:.0f}" for n, v in q) + (f"; SILENT {bad}" if bad else "")
def fuzz(seed):
    r = random.Random(seed); ev = clock(r.choice([87, 120, 174]), 700, 14000) if seed % 2 else []
    if seed % 3 == 0: ev += [(300, f"hold {1 << EDIT}"), (330, f"btn {REC}"), (360, "hold 0")]
    for t in range(800, 25000, 23):
        c = r.random()
        if c < .06: ev.append((t, f"midi {r.choice(['0x90', '0x90', '0x80'])} {80 + r.randrange(16)} 100"))
        elif c < .08: ev.append((t, f"btn {FX}"))
        elif c < .35: ev.append((t, f"enc {r.choice([0, 0, 0, 0, 1, 2, 3, 4, 5, 6])} {r.choice([-9, -2, -1, 1, 2, 9])}"))
        elif c < .6: ev.append((t, f"keys {r.choice([0, 0, 1 << r.randrange(27), r.getrandbits(27)])}"))
        elif c < .85: ev.append((t, f"btn {r.choice([PLAY, PLAY, REC, ARP, SEQ, ENV, OCTD, OCTU, SAVE])}"))
        else: ev.append((t, f"hold {r.choice([0, 0, 1 << GLO, 1 << LFO, 1 << SEL, 1 << EDIT, 1 << HOME, 1 << EDIT | 1 << r.randrange(14), 1 << FX])}"))
    ev = sorted(ev, key=lambda e: int(e[0]))[:4000]
    y, _ = run(f"fuzz{seed}", ev, 25500, music(120, 24, seed))
    return np.abs(y).max() <= 32767, f"no fault, peak {np.abs(y).max():.0f}"
CASES = {f.__name__: f for f in (grab, drift, resync, rec, slices, moves, idle, punch, clicks, motion, mixscr, jog, level, tempo, screens)} | {f"fuzz{i}": (lambda i=i: fuzz(i)) for i in range(6)}
want = sys.argv[2:] or list(CASES); bad = 0
with ThreadPoolExecutor(10) as ex:
    fs = {n: ex.submit(CASES[n]) for n in want}
    for n, f in fs.items():
        try: ok, msg = f.result()
        except SystemExit as e: ok, msg = False, str(e)
        except Exception as e: ok, msg = False, repr(e)
        bad += not ok; print(f"{'ok  ' if ok else 'FAIL'} {n:7} {msg}")
sys.exit(bad != 0)
