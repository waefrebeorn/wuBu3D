#!/usr/bin/env python3
"""bed_synth — the six-layer tension bed from docs/research/BED_MUSIC.md, written to a wav.

The first bed was a 55/82.5/110 Hz drone with a one-pole noise floor. It fixed the measured defect it was written for
(zero true silence, and the loudness range collapsed) but it is one sustained chord: nothing in it moves, and a story
that runs forty seconds under one unchanging pad has no shape. This is the six layers the research specifies, each with
its own band, level and window:

  L1 sub     30-120 Hz    E1 pair + E2 at -9 dB             -27.3 dBFS RMS   0.0-40.0, 3.0 s in / 3.5 s out
  L2 drone   60-500 Hz    E2/G2/B2 saws + F2 friction       -23.6 dBFS RMS   0.5-39.0
  L3 pulse   35-130 Hz    60 bpm lub-dub, 96->44 Hz sweep   -35.3 dBFS RMS   8.0-31.0, again 32.0-36.0 (+1.5 dB)
  L4 tick    0.85-3.2 kHz four inharmonic partials          -48.8 dBFS RMS   12.0-31.0, every 2.0 s
  L5 riser   250 Hz-8 kHz noise sweep 250->6000 over 8 s    -29.1 dBFS RMS   23.0-31.0, peaks on the cut
  L6 air     70-1500 Hz   decorrelated pink, 0.02 Hz AM     -42.1 dBFS RMS   0.0-40.0

Everything is seeded and deterministic: the same film must produce the same bed on every machine.

usage: bed_synth.py <seconds> <out.wav> [--seed 7]
"""
import struct
import sys
import wave

import numpy as np

SR = 24000
LAYERS = {           # dBFS RMS at the generator reference, from the research doc
    "sub": -27.3, "drone": -23.6, "pulse": -35.3, "tick": -48.8, "riser": -29.1, "air": -42.1,
}


def db(x):
    return 10.0 ** (x / 20.0)


def norm(x, target_db):
    rms = np.sqrt(np.mean(x ** 2)) + 1e-12
    return x * (db(target_db) / rms)


def env(n, t0, t1, fin, fout):
    """a window over the whole length: silence outside [t0,t1), with linear fades"""
    e = np.zeros(n)
    a, b = int(t0 * SR), min(n, int(t1 * SR))
    if b > a:
        e[a:b] = 1.0
        i = int(fin * SR)
        if i > 1:
            e[a:min(b, a + i)] = np.linspace(0, 1, min(i, b - a))
        o = int(fout * SR)
        if o > 1:
            seg = np.linspace(1, 0, min(o, b - a))
            e[max(a, b - len(seg)):b] = seg
    return e


def saw(f, t, cents=0.0):
    """a band-limited-ish saw: eight harmonics, rolled off 1/h^1.4, detuned in cents"""
    f = f * (2.0 ** (cents / 1200.0))
    out = np.zeros_like(t)
    for h in range(1, 9):
        if f * h > SR * 0.45:
            break
        out += np.sin(2 * np.pi * f * h * t) / (h ** 1.4)
    return out


def lowpass(x, fc, order=2):
    """one-pole cascade: cheap, and the absence of resonance is right for a bed"""
    a = np.exp(-2 * np.pi * fc / SR)
    y = x
    for _ in range(order):
        y = np.convolve(y, [(1 - a)], mode="same")
        y = _onepole(y, a)
    return y


def _onepole(x, a):
    y = np.empty_like(x)
    acc = 0.0
    for i in range(len(x)):
        acc = a * acc + (1 - a) * x[i]
        y[i] = acc
    return y


def lowpass_fast(x, fc, order=2):
    """same filter, in the frequency domain: a 24 kHz bed is short enough that an FFT is cheaper than a sample loop"""
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    H = 1.0 / (1.0 + (f / fc) ** 2) ** (order / 2.0)
    return np.fft.irfft(X * H, n=len(x))


def highpass_fast(x, fc, order=2):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1.0 / SR)
    H = 1.0 - 1.0 / (1.0 + (f / fc) ** 2) ** (order / 2.0)
    return np.fft.irfft(X * H, n=len(x))


def bandpass_fast(x, lo, hi):
    return highpass_fast(lowpass_fast(x, hi, 2), lo, 2)


def build(seconds, seed=7):
    n = int(seconds * SR)
    t = np.arange(n) / SR
    rng = np.random.default_rng(seed)
    out = np.zeros(n)

    # L1 sub: E1 41.20 Hz, a pair four cents apart, plus E2 an octave up at -9 dB. Two detuned sines beat slowly
    # (0.10 Hz at 4 cents), which is what makes a sub feel alive instead of like a test tone.
    sub = np.sin(2 * np.pi * 41.20 * t) + np.sin(2 * np.pi * 41.20 * 2 ** (4 / 1200) * t)
    sub += 0.355 * np.sin(2 * np.pi * 82.40 * t)
    out += norm(sub * env(n, 0.0, seconds, 3.0, 3.5), LAYERS["sub"])

    # L2 drone: E2/G2/B2 saws, each side detuned seven cents, plus a friction tone on F2 at -10.5 dB, all through a
    # 620 Hz lowpass whose cutoff sweeps +-180 Hz at 0.045 Hz.
    dr = np.zeros(n)
    for f in (82.41, 98.00, 123.47):
        dr += saw(f, t, -7.0) + saw(f, t, +7.0)
    dr += db(-10.5) * np.sin(2 * np.pi * 87.31 * t) * (0.6 + 0.4 * np.sin(2 * np.pi * 0.07 * t))
    sweep = 620.0 + 180.0 * np.sin(2 * np.pi * 0.045 * t)
    # a time-varying lowpass, done in 0.25 s blocks so the cutoff moves without a per-sample loop
    dr_f = np.zeros(n)
    blk = int(0.25 * SR)
    for i in range(0, n, blk):
        c = float(sweep[min(i, n - 1)])
        dr_f[i:i + blk] = lowpass_fast(dr[i:i + blk], c, 2)
    out += norm(dr_f * env(n, 0.5, min(seconds, 39.0), 3.0, 2.0), LAYERS["drone"])

    # L3 pulse: 60 bpm lub-dub. Each beat is a 96 -> 44 Hz exponential sweep; the dub lands 180 ms later at 70%.
    pulse = np.zeros(n)
    beat = 60.0 / 60.0
    k = 0
    while k * beat < seconds:
        for off, amp in ((0.0, 1.0), (0.18, 0.7)):
            t0 = k * beat + off
            i0 = int(t0 * SR)
            ln = int(0.42 * SR)
            if i0 + ln >= n:
                break
            tt = np.arange(ln) / SR
            f = 44.0 + 52.0 * np.exp(-tt / 0.055)
            ph = 2 * np.pi * np.cumsum(f) / SR
            pulse[i0:i0 + ln] += amp * np.sin(ph) * np.exp(-tt / 0.11)
        k += 1
    out += norm(pulse * env(n, 8.0, min(seconds, 36.0), 0.3, 0.6), LAYERS["pulse"])

    # L4 tick: four inharmonic partials, 32-120 ms decays, one every two seconds.
    tick = np.zeros(n)
    parts = (880.0, 1523.0, 2127.0, 2790.0)
    for start in np.arange(12.0, min(seconds, 31.0), 2.0):
        i0 = int(start * SR)
        ln = int(0.30 * SR)
        if i0 + ln >= n:
            break
        tt = np.arange(ln) / SR
        s = np.zeros(ln)
        for j, f in enumerate(parts):
            s += (0.55 ** j) * np.sin(2 * np.pi * f * tt) * np.exp(-tt / (0.032 + 0.022 * j))
        tick[i0:i0 + ln] += s
    out += norm(tick * env(n, 12.0, min(seconds, 31.0), 0.05, 0.05), LAYERS["tick"])

    # L5 riser: a noise band swept 250 -> 6000 Hz over eight seconds, u^2.2, plus a Shepard stack rising an octave.
    r0, r1 = 23.0, min(seconds, 31.0)
    ri = np.zeros(n)
    i0, i1 = int(r0 * SR), int(r1 * SR)
    if i1 > i0:
        m = i1 - i0
        u = np.linspace(0, 1, m)
        noise = rng.standard_normal(m)
        # divide the sweep into 0.2 s blocks and band-pass each at its own centre: a moving filter without a per-sample loop
        blk = int(0.2 * SR)
        for i in range(0, m, blk):
            c = float(250.0 * (6000.0 / 250.0) ** u[min(i, m - 1)])
            ri[i0 + i:i0 + i + blk] = bandpass_fast(noise[i:i + blk], max(60.0, c / 1.6), min(SR * 0.45, c * 1.6))
        ri[i0:i1] *= (u ** 2.2)
        shep = np.zeros(m)
        for j in range(4):
            f = 220.0 * (2 ** (j + 12.0 * u / 12.0))
            shep += np.sin(2 * np.pi * np.cumsum(f) / SR) * (0.5 ** j)
        ri[i0:i1] += 0.18 * shep * (u ** 2.2)
    out += norm(ri * env(n, r0, r1, 0.2, 0.1), LAYERS["riser"])

    # L6 air: decorrelated pink noise, lowpassed at 1.5 kHz and highpassed at 70, amplitude-modulated at 0.02 Hz.
    white = rng.standard_normal(n)
    X = np.fft.rfft(white)
    f = np.fft.rfftfreq(n, 1.0 / SR)
    pink = np.fft.irfft(X / np.sqrt(np.maximum(f, 1.0)), n=n)
    air = bandpass_fast(pink, 70.0, 1500.0)
    air *= (1.0 + 0.25 * np.sin(2 * np.pi * 0.02 * t))
    out += norm(air * env(n, 0.0, seconds, 0.5, 0.3), LAYERS["air"])

    # a soft ceiling: the layers add up, and the mix must not clip before the master sees it
    peak = np.max(np.abs(out)) + 1e-9
    if peak > 0.7:
        out *= 0.7 / peak
    return out


def main():
    seconds = float(sys.argv[1])
    out_path = sys.argv[2]
    seed = 7
    if "--seed" in sys.argv:
        seed = int(sys.argv[sys.argv.index("--seed") + 1])
    x = build(seconds, seed)
    pcm = np.clip(x, -1.0, 1.0)
    pcm = (pcm * 32767.0).astype("<i2")
    with wave.open(out_path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    rms = 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-12)
    print(f"bed_synth: {out_path} {seconds:.2f} s  rms {rms:.1f} dBFS  peak {20*np.log10(np.max(np.abs(x))+1e-12):.1f} dBFS")


if __name__ == "__main__":
    main()
