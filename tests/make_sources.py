"""Synthesises test material for the Detec audio demos (120 BPM, 4 bars + 2 s tail, 44.1 kHz stereo)."""
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, lfilter
import sys, os

SR = 44100
BPM = 120
BEAT = 60 / BPM
BARS = 4
LEN = int(SR * (BARS * 4 * BEAT + 2.0))
rng = np.random.default_rng(7)
out_dir = sys.argv[1] if len(sys.argv) > 1 else "."


def env(n, a, d):
    t = np.arange(n) / SR
    return np.minimum(1, t / max(a, 1e-4)) * np.exp(-t / d)


def place(buf, sig, t):
    i = int(t * SR)
    n = min(len(sig), len(buf) - i)
    if n > 0:
        buf[i:i + n] += sig[:n]


def lp(x, f, order=2):
    b, a = butter(order, f / (SR / 2), "low")
    return lfilter(b, a, x)


def hp(x, f, order=2):
    b, a = butter(order, f / (SR / 2), "high")
    return lfilter(b, a, x)


def kick():
    n = int(SR * 0.45)
    t = np.arange(n) / SR
    f = 45 + 110 * np.exp(-t * 30)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * env(n, 0.001, 0.18) * 0.95


def snare():
    n = int(SR * 0.3)
    t = np.arange(n) / SR
    body = np.sin(2 * np.pi * 190 * t) * env(n, 0.001, 0.05) * 0.5
    noise = hp(rng.standard_normal(n), 1500) * env(n, 0.001, 0.09) * 0.35
    return body + noise


def hat(open_=False):
    n = int(SR * (0.25 if open_ else 0.06))
    return hp(rng.standard_normal(n), 7000, 4) * env(n, 0.0005, 0.08 if open_ else 0.018) * 0.22


def saw(freq, n, detune=0.0):
    t = np.arange(n) / SR
    ph = (freq * (1 + detune)) * t
    return 2 * (ph - np.floor(ph + 0.5))


def note(m):
    return 440 * 2 ** ((m - 69) / 12)


def drums():
    L = np.zeros(LEN)
    for bar in range(BARS):
        for b in range(4):
            t0 = (bar * 4 + b) * BEAT
            place(L, kick(), t0)
            if b in (1, 3):
                place(L, snare(), t0)
            for e in range(4):
                place(L, hat(open_=(e == 2 and b == 3)), t0 + e * BEAT / 4)
    return np.stack([L, L])


def bass():
    L = np.zeros(LEN)
    seq = [45, 45, 57, 45, 41, 41, 53, 41, 48, 48, 60, 48, 43, 43, 55, 47]
    for i in range(BARS * 8):
        m = seq[i % 16]
        n = int(SR * BEAT / 2 * 0.9)
        s = lp(saw(note(m), n), 900) * env(n, 0.003, 0.25) * 0.5
        place(L, s, i * BEAT / 2)
    return np.stack([L, L])


def pad():
    chords = [[57, 60, 64, 69], [53, 57, 60, 65], [48, 52, 55, 60], [55, 59, 62, 67]]
    L = np.zeros(LEN); R = np.zeros(LEN)
    n = int(SR * 4 * BEAT)
    for bar in range(BARS):
        for k, m in enumerate(chords[bar % 4]):
            a = env(n, 0.08, 3.0) * 0.09
            place(L, lp(saw(note(m), n, -0.004 * (k + 1)), 2500) * a, bar * 4 * BEAT)
            place(R, lp(saw(note(m), n, 0.004 * (k + 1)), 2500) * a, bar * 4 * BEAT)
    return np.stack([L, R])


def pluck():
    L = np.zeros(LEN)
    mel = [69, 72, 76, 74, 72, 69, 67, 64]
    for i in range(BARS * 2):
        m = mel[i % 8]
        n = int(SR * 0.5)
        s = lp(saw(note(m), n), 3500) * env(n, 0.002, 0.09) * 0.45
        place(L, s, i * BEAT * 2)
    return np.stack([L, L])


def voice():
    """A sung line: glottal pulses with vibrato through vowel formants, plus 's' sounds (for Alter and DeEss)."""
    from scipy.signal import lfilter as lf
    vowels = {"a": [(800, 80), (1150, 90), (2900, 120)], "o": [(450, 70), (800, 80), (2830, 100)],
              "e": [(400, 60), (2000, 100), (2550, 120)], "u": [(325, 50), (700, 60), (2530, 100)]}
    line = [(57, "a"), (60, "o"), (62, "e"), (64, "a"), (62, "o"), (60, "u"), (57, "a"), (55, "e")]
    out = np.zeros(LEN)
    for i, (m, v) in enumerate(line):
        t0 = int(i * BEAT * 2 * SR); n = int(BEAT * 1.8 * SR)
        t = np.arange(n) / SR
        f = 440 * 2 ** ((m - 69) / 12) * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * t) * np.minimum(1, t / 0.3))
        ph = np.cumsum(f / SR)
        src = (np.diff(np.floor(ph), prepend=0) > 0).astype(float)          # one pulse per period
        src = lf([1.0], [1, -0.97], src)                                      # glottal tilt
        y = np.zeros(n)
        for fc, bw in vowels[v]:
            r = np.exp(-np.pi * bw / SR); th = 2 * np.pi * fc / SR
            y += lf([1 - r], [1, -2 * r * np.cos(th), r * r], src)
        y *= env(n, 0.04, 2.0) * np.minimum(1, (n - np.arange(n)) / (0.08 * SR))
        if i % 2 == 0:   # an 's' before every other note
            ns = int(0.12 * SR)
            sib = hp(rng.standard_normal(ns), 5500, 4) * env(ns, 0.01, 0.05) * 0.6
            place(out, sib, max(0, (t0 - ns) / SR))
        place(out, y / max(1e-9, np.max(np.abs(y))) * 0.8, t0 / SR)
    return np.stack([out, out])


def save(name, x):
    x = x / max(1e-9, np.max(np.abs(x))) * 0.7
    wavfile.write(os.path.join(out_dir, name), SR, (x.T * 32767).astype(np.int16))


os.makedirs(out_dir, exist_ok=True)
d, b, p, k = drums(), bass(), pad(), pluck()
save("drums_bass.wav", d + b)
save("pad.wav", p)
save("pluck.wav", k + 0.25 * d)
save("mix.wav", d * 0.8 + b * 0.8 + p + k)
save("voice.wav", voice())
print("ok")
