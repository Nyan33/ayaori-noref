# SPDX-License-Identifier: AGPL-3.0-only
"""Run after nr_reference. Python + NumPy; independent of NoRef and WORLD."""
import pathlib
import sys
import wave
import numpy as np

root = pathlib.Path(sys.argv[1])
rate = 48000


def data(name):
    x = np.fromfile(root / (name + ".f32"), "<f4").astype(float)
    assert np.isfinite(x).all() and np.max(np.abs(x)) < 1
    return x


def spectrum(x):
    # Hann window, zero padding, then parabolic interpolation around the
    # fundamental. Independently detect the peaks of the first five harmonics.
    window = x[round(.34*rate):round(.88*rate)]
    fft = 262144
    power = np.abs(np.fft.rfft(window * np.hanning(len(window)), n=fft))**2
    hz = np.arange(len(power)) * rate / fft
    def peak(freq):
        bins = np.flatnonzero(abs(hz-freq) < 15)
        k = bins[np.argmax(power[bins])]
        a, b, c = np.log(1e-18 + power[k-1:k+2])
        return (k + .5 * (a-c)/(a-2*b+c)) * rate/fft
    return peak


def wav(file, audio):
    with wave.open(str(root / file), "wb") as w:
        w.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        w.writeframes(np.rint(audio * 24576).astype("<i2").tobytes())


original = data("raw")
assert len(original) == 5 * rate
max_error = 0
for key in (48, 54, 60):
    hz = 440 * 2 ** ((key - 69) / 12)
    lengths = []
    for ratio in (100, 150):
        sample = data(f"{key}_{ratio}")
        assert np.array_equal(sample[:10560], original[:10560])
        assert np.array_equal(sample[-3*rate:], original[-3*rate:])
        lengths.append(len(sample))
        peak = spectrum(sample)
        f = np.array([peak(i*hz)/i for i in range(1, 6)])
        cents = 1200*np.log2(f/hz)
        assert np.max(abs(cents)) < 1 and np.median(abs(cents)) < .25, cents
        max_error = max(max_error, np.max(abs(cents)))
        print(f"{key} / {ratio}%: {f[0]:.4f} Hz, peak {np.max(abs(sample)):.3f}, {len(sample)} frames")
    assert lengths[0] == len(original) and lengths[1] > lengths[0]
print(f"Worst of 30 harmonic estimates: {max_error:.4f} cents")
# Leave silence between the three comparisons; no EQ, compression or pitch
# processing at the export stage. Only one fixed gain change for headroom.
parts = []
for name in ("raw", "54_100", "60_150"):
    s = data(name)
    parts.extend((s[:round(1.09*rate)+len(s)-len(original)], np.zeros(round(.17*rate))))
wav("NoRef-A-B-C.wav", np.concatenate(parts))
