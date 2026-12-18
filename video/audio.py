"""Original score and sound design for the 30-second infinit film.

120 BPM, 15 bars, D major. Everything here is synthesized from sine partials and
filtered noise; no sample library and no third-party recording is used.
"""
from __future__ import annotations

import math
from pathlib import Path

import numpy as np
from scipy import signal
from scipy.io import wavfile

RATE = 48000
SECONDS = 30.0
N = int(RATE * SECONDS)
T = np.arange(N, dtype=np.float64) / RATE
BEAT = 0.5
BAR = 2.0
rng = np.random.default_rng(17)

OUT = Path(__file__).resolve().parent / "build"


def hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def env_ad(n, attack, decay, power=2.0):
    a = max(1, int(attack * RATE))
    d = max(1, n - a)
    return np.concatenate([np.linspace(0, 1, a) ** 0.6, np.exp(-np.arange(d) / (decay * RATE)) ** power])


def place(bus, sig, start, gain=1.0, pan=0.0):
    i = int(round(start * RATE))
    if i >= N or i + len(sig) <= 0:
        return
    if i < 0:
        sig = sig[-i:]
        i = 0
    n = min(len(sig), N - i)
    l = math.sqrt((1 - pan) / 2) * gain
    r = math.sqrt((1 + pan) / 2) * gain
    bus[i:i + n, 0] += sig[:n] * l
    bus[i:i + n, 1] += sig[:n] * r


def lowpass(x, cutoff, order=2):
    sos = signal.butter(order, cutoff / (RATE / 2), "lowpass", output="sos")
    return signal.sosfilt(sos, x, axis=0)


def highpass(x, cutoff, order=2):
    sos = signal.butter(order, cutoff / (RATE / 2), "highpass", output="sos")
    return signal.sosfilt(sos, x, axis=0)


def bandpass(x, lo, hi, order=2):
    sos = signal.butter(order, [lo / (RATE / 2), hi / (RATE / 2)], "bandpass", output="sos")
    return signal.sosfilt(sos, x, axis=0)


def reverb_ir(seconds=1.8, decay=0.5):
    n = int(seconds * RATE)
    t = np.arange(n) / RATE
    ir = np.zeros((n, 2))
    for ch in range(2):
        noise = rng.standard_normal(n)
        ir[:, ch] = noise * np.exp(-t / decay)
        # Early reflections.
        for ms, g in ((17, 0.55), (31, 0.35), (47, 0.22), (73, 0.14)):
            k = int(ms / 1000 * RATE)
            ir[k, ch] += g
    ir = lowpass(ir, 5200)
    ir[:int(0.008 * RATE)] *= np.linspace(0, 1, int(0.008 * RATE))[:, None]
    ir /= np.max(np.abs(ir))
    return ir


IR = reverb_ir()


def reverb(x, wet=0.2):
    if wet <= 0:
        return np.zeros_like(x)
    y = np.stack([signal.fftconvolve(x[:, ch], IR[:, ch])[:len(x)] for ch in range(2)], axis=1)
    peak = np.max(np.abs(y)) or 1.0
    return y / peak * np.max(np.abs(x)) * wet


CHORDS = {
    "Dmaj9": [38, 45, 54, 61, 64, 69],
    "Bm7": [35, 42, 50, 57, 62, 66],
    "Gmaj7": [43, 50, 54, 59, 62, 67],
    "Aadd9": [45, 52, 57, 61, 64, 71],
    "F#m7": [42, 49, 52, 57, 61, 66],
    "D/F#": [42, 50, 57, 62, 66, 69],
}
ROOTS = {
    "Dmaj9": 38, "Bm7": 35, "Gmaj7": 43, "Aadd9": 45, "F#m7": 42, "D/F#": 42,
}
PROG = [
    "Dmaj9", "Bm7", "Gmaj7", "Aadd9",
    "F#m7", "Dmaj9", "Gmaj7", "Aadd9",
    "Bm7", "Gmaj7", "D/F#", "Aadd9",
    "Aadd9", "Dmaj9", "Dmaj9",
]


def pad_note(freq, seconds, detune):
    n = int(seconds * RATE)
    t = np.arange(n) / RATE
    f = freq * (1 + detune)
    sig = (np.sin(2 * math.pi * f * t + rng.uniform(0, 6.28))
           + 0.32 * np.sin(2 * math.pi * 2 * f * t + rng.uniform(0, 6.28))
           + 0.13 * np.sin(2 * math.pi * 3 * f * t + rng.uniform(0, 6.28)))
    return sig


def build_pad():
    pad = np.zeros((N, 2))
    for bar, name in enumerate(PROG):
        start = bar * BAR
        dur = BAR + 0.9
        amp = 0.24 if bar < 2 else 0.21
        if bar >= 13:
            amp = 0.26
        for midi in CHORDS[name]:
            for det, pan in ((-0.0035, -0.55), (0.0035, 0.55)):
                sig = pad_note(hz(midi), dur, det)
                a = int(0.55 * RATE)
                r = int(0.8 * RATE)
                e = np.ones(len(sig))
                e[:a] = np.linspace(0, 1, a) ** 1.5
                e[-r:] *= np.linspace(1, 0, r) ** 1.4
                place(pad, sig * e, start, amp / len(CHORDS[name]), pan)
    pad = lowpass(pad, 2100, 2)
    lfo = 1.0 + 0.08 * np.sin(2 * math.pi * 0.075 * T)
    return pad * lfo[:, None]


def build_bass():
    bass = np.zeros((N, 2))
    for bar, name in enumerate(PROG):
        root = ROOTS[name]
        if bar < 2:
            pattern = [(0.0, root, 0.8, 0.55)]
        elif bar < 12:
            pattern = [(0.0, root, 1.0, 0.72), (1.5, root, 0.8, 0.45),
                       (2.0, root + 7, 0.9, 0.55), (3.5, root + 12, 0.7, 0.38)]
        else:
            pattern = [(0.0, root, 1.4, 0.6), (2.0, root + 7, 1.4, 0.5)]
        for beat, midi, length, amp in pattern:
            n = int(length * BEAT * RATE)
            t = np.arange(n) / RATE
            f = hz(midi)
            sig = (np.sin(2 * math.pi * f * t) + 0.28 * np.sin(2 * math.pi * 2 * f * t)
                   + 0.10 * np.sin(2 * math.pi * 3 * f * t))
            e = np.ones(n)
            a = int(0.012 * RATE)
            e[:a] = np.linspace(0, 1, a)
            e[a:] = np.exp(-(np.arange(n - a) / RATE) / (length * 0.9))
            place(bass, sig * e, bar * BAR + beat * BEAT, amp)
    return lowpass(bass, 320, 2) * 0.9 + bass * 0.1


def pluck(freq, length=0.55, bright=1.0):
    n = int(length * RATE)
    t = np.arange(n) / RATE
    sig = (np.sin(2 * math.pi * freq * t)
           + bright * 0.36 * np.sin(2 * math.pi * 2.0 * freq * t)
           + bright * 0.16 * np.sin(2 * math.pi * 3.01 * freq * t)
           + bright * 0.07 * np.sin(2 * math.pi * 4.97 * freq * t))
    e = np.exp(-t / 0.16) ** 1.35
    a = int(0.003 * RATE)
    e[:a] *= np.linspace(0, 1, a)
    return sig * e


ARP_PATTERN = [0, 2, 1, 3, 2, 1, 3, 4]
ARP_VEL = [0.95, 0.38, 0.68, 0.30, 0.80, 0.34, 0.60, 0.26]


def build_arp():
    arp = np.zeros((N, 2))
    for bar, name in enumerate(PROG):
        if bar == 14:
            continue
        notes = CHORDS[name]
        density = 0.22 if bar == 0 else 0.5 if bar == 1 else 1.0
        if bar >= 13:
            density = 0.8
        for k in range(8):
            if density < 1.0 and rng.random() > density:
                continue
            if bar >= 13 and k >= 6:
                continue
            idx = ARP_PATTERN[k] % len(notes)
            midi = notes[idx] + 12
            if k in (3, 7):
                midi += 12
            vel = ARP_VEL[k] * (0.9 if bar >= 2 else 0.65)
            sig = pluck(hz(midi), 0.7, 1.0 if bar < 10 else 0.85)
            pan = 0.45 if k % 2 == 0 else -0.45
            place(arp, sig, bar * BAR + k * 0.25, 0.115 * vel, pan)
    # Ping-pong dotted-eighth echo.
    d = int(0.375 * RATE)
    out = arp.copy()
    for ch in range(2):
        other = arp[:, 1 - ch]
        b = np.zeros(d + 1); b[0] = 1
        a = np.zeros(d + 1); a[0] = 1; a[d] = -0.30
        out[:, ch] += signal.lfilter(b, a, other) * 0.35
    return lowpass(out, 6200, 1)


def kick(length=0.30, tone=1.0):
    n = int(length * RATE)
    t = np.arange(n) / RATE
    f = 46 + 110 * np.exp(-t / 0.028)
    phase = 2 * math.pi * np.cumsum(f) / RATE
    body = np.sin(phase) * np.exp(-t / 0.12) * tone
    click = bandpass(rng.standard_normal(n), 1200, 6000) * np.exp(-t / 0.004) * 0.18
    return np.tanh((body + click) * 1.25)


def clap(length=0.24):
    n = int(length * RATE)
    t = np.arange(n) / RATE
    noise = bandpass(rng.standard_normal(n), 900, 5200)
    e = np.zeros(n)
    for delay, g in ((0.0, 0.8), (0.011, 0.55), (0.023, 0.35)):
        k = int(delay * RATE)
        e[k:] += g * np.exp(-np.arange(n - k) / (0.045 * RATE))
    return noise * e * 0.55


def hat(length=0.055, tone=1.0):
    n = int(length * RATE)
    t = np.arange(n) / RATE
    noise = highpass(rng.standard_normal(n), 7200, 2)
    return noise * np.exp(-t / 0.012) * 0.5 * tone


def rim(freq=780):
    n = int(0.05 * RATE)
    t = np.arange(n) / RATE
    return (np.sin(2 * math.pi * freq * t) + 0.4 * np.sin(2 * math.pi * freq * 2.7 * t)) * np.exp(-t / 0.012) * 0.25


def build_drums():
    dr = np.zeros((N, 2))
    for bar in range(15):
        start = bar * BAR
        if bar == 14:
            break
        loud = 1.0 if bar >= 3 else 0.55
        kicks = [0.0, 2.0] if bar < 13 else [0.0, 1.0, 2.0, 3.0]
        if 3 <= bar < 13 and bar % 2 == 1:
            kicks.append(3.5)
        for b in kicks:
            place(dr, kick(), start + b * BEAT, 0.55 * loud, 0.0)
        if bar >= 3 and bar < 13:
            for b in (1.0, 3.0):
                place(dr, clap(), start + b * BEAT, 0.30, -0.08)
        if bar == 13:
            for i in range(8):
                place(dr, clap(0.12), start + 2.0 + i * 0.125, 0.10 + 0.025 * i, -0.1 + 0.025 * i)
        if bar >= 2:
            for k in range(8):
                accent = 1.0 if k % 2 else 0.55
                place(dr, hat(0.05, accent), start + k * 0.25, 0.16 * loud, 0.28 if k % 2 else -0.22)
        if bar >= 4:
            for k in range(16):
                if k % 2:
                    place(dr, hat(0.03, 0.3), start + k * 0.125, 0.05, -0.4 if k % 4 else 0.4)
        if 7 <= bar < 13:
            place(dr, rim(), start + 1.5 * BEAT, 0.10, 0.2)
            place(dr, rim(620), start + 3.5 * BEAT, 0.08, -0.2)
    return dr


def build_riser():
    out = np.zeros((N, 2))
    start, end = 24.0, 26.0
    n = int((end - start) * RATE)
    t = np.arange(n) / RATE
    noise = rng.standard_normal((n, 2))
    # Open a high-pass over time by crossfading three bands.
    lo = highpass(noise, 250, 2)
    mid = bandpass(noise, 900, 5000, 2)
    hi = highpass(noise, 5000, 2)
    p = np.linspace(0, 1, n)[:, None]
    sig = lo * (1 - p) + mid * (0.4 + 0.6 * p) + hi * p ** 2
    e = np.linspace(0, 1, n) ** 2.2
    sig *= e[:, None]
    sig *= 0.16
    i = int(start * RATE)
    out[i:i + n] = sig
    # Reverse cymbal swell into the mark.
    m = int(1.1 * RATE)
    tt = np.arange(m) / RATE
    rev = highpass(rng.standard_normal((m, 2)), 3200, 2)
    rev *= (tt / tt[-1])[:, None] ** 3
    out[int((26.0 - 1.1) * RATE):int(26.0 * RATE)] += rev * 0.20
    return out


def build_bell(freq, length=2.2):
    n = int(length * RATE)
    t = np.arange(n) / RATE
    sig = (np.sin(2 * math.pi * freq * t) * np.exp(-t / 0.55)
           + 0.35 * np.sin(2 * math.pi * freq * 2.0 * t) * np.exp(-t / 0.30)
           + 0.14 * np.sin(2 * math.pi * freq * 3.01 * t) * np.exp(-t / 0.18))
    a = int(0.004 * RATE)
    sig[:a] *= np.linspace(0, 1, a)
    return sig


def build_bed():
    pad = build_pad()
    arp = build_arp()
    bass = build_bass()
    drums = build_drums()
    riser = build_riser()
    wet = reverb(pad, 0.22) + reverb(arp, 0.30) + reverb(drums, 0.14)
    bed = pad * 0.85 + arp * 0.75 + bass * 0.95 + drums * 0.9 + wet + riser
    # Final resolve: low D and a high shimmer under the end card.
    for midi, amp, start in ((26, 0.28, 26.0), (38, 0.22, 26.0), (86, 0.06, 28.0)):
        sig = build_bell(hz(midi), 3.6 if midi > 60 else 2.0)
        place(bed, sig, start, amp, 0.0)
    # Keep the very end clean and stationary.
    fade = int(0.55 * RATE)
    bed[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 1.5
    peak = np.max(np.abs(bed)) or 1.0
    bed = bed / peak * 0.88
    return bed


def write(name, data):
    OUT.mkdir(parents=True, exist_ok=True)
    pcm = np.clip(data, -1, 1)
    wavfile.write(OUT / name, RATE, (pcm * 32767).astype("<i2"))
    print(OUT / name)


def sfx():
    # UI tick: a soft, short high transient.
    n = int(0.055 * RATE); t = np.arange(n) / RATE
    tick = (np.sin(2 * math.pi * 2300 * t) * 0.6 + np.sin(2 * math.pi * 1150 * t) * 0.4)
    tick *= np.exp(-t / 0.012)
    write("tick.wav", np.stack([tick, tick * 0.92], axis=1))

    # Step tick: lower, woodier.
    n = int(0.10 * RATE); t = np.arange(n) / RATE
    step = (np.sin(2 * math.pi * 620 * t) + 0.35 * np.sin(2 * math.pi * 1240 * t)) * np.exp(-t / 0.028)
    write("step.wav", np.stack([step, step * 0.9], axis=1))

    # Whoosh for a cut or camera move.
    n = int(0.55 * RATE); t = np.arange(n) / RATE
    noise = bandpass(rng.standard_normal(n), 280, 4200)
    e = np.minimum(1, t / 0.02) * np.exp(-t / 0.22)
    write("whoosh.wav", np.stack([noise * e * 0.5, np.roll(noise * e * 0.5, 37)], axis=1))

    # Softer swish for the settings pan.
    n = int(0.42 * RATE); t = np.arange(n) / RATE
    noise = bandpass(rng.standard_normal(n), 500, 2600)
    e = np.minimum(1, t / 0.03) * np.exp(-t / 0.18)
    write("swish.wav", np.stack([noise * e * 0.32, np.roll(noise * e * 0.32, 23)], axis=1))

    # Warm two-note verification chime.
    a = build_bell(hz(86), 1.4) * 0.5
    b = build_bell(hz(93), 1.6) * 0.42
    n = int(2.1 * RATE)
    ch = np.zeros((n, 2))
    ch[:len(a), 0] += a; ch[:len(a), 1] += a * 0.9
    k = int(0.11 * RATE)
    ch[k:k + len(b), 0] += b * 0.8; ch[k:k + len(b), 1] += b
    ch = ch + reverb(ch, 0.25) * 0.35
    write("chime.wav", ch)

    # Pluck for the accent swatches; pitch is set by Cue speed.
    p = pluck(hz(84), 0.6, 0.9)
    pp = np.stack([p, p * 0.94], axis=1)
    pp = pp + reverb(pp, 0.22) * 0.35
    write("pluck.wav", pp)

    # Brand impact: sub drop plus a bright shimmer tail.
    n = int(1.9 * RATE); t = np.arange(n) / RATE
    f = 34 + 60 * np.exp(-t / 0.10)
    sub = np.sin(2 * math.pi * np.cumsum(f) / RATE) * np.exp(-t / 0.55)
    shimmer = build_bell(hz(98), 1.9) * 0.22 + build_bell(hz(105), 1.9) * 0.12
    imp = np.zeros((n, 2))
    imp[:, 0] = sub * 0.85 + shimmer * 0.8
    imp[:, 1] = sub * 0.85 + shimmer
    imp[:int(0.004 * RATE)] *= np.linspace(0, 1, int(0.004 * RATE))[:, None]
    imp = np.tanh(imp * 1.1)
    write("impact.wav", imp)


if __name__ == "__main__":
    sfx()
    write("music.wav", build_bed())
