# Voice pipeline and reproducible checks

Record one clear sustained pitch per A take. The frame counter starts at the
first captured sample. You can breathe first and leave a quiet release. The
five-second original is kept separately. A short spoken word is **not** a
reliable substitute for a sustained vowel. Use Deck B for speech and gestures.

## Method

* Downsample a copy to 12 kHz through windowed sinc. Measure the first credible
  minimum of the cumulative normalized difference every 10 ms, with a fixed
  comparison length and a fractional-lag check before subharmonic rescue.
  Based on [de Cheveigné & Kawahara, YIN](https://doi.org/10.1121/1.1458024),
  not an implementation of any proprietary correction product.
* Restrict candidates to 58–980 Hz. Gate quiet / aperiodic frames, find the
  dominant stable run within 135 cents of the median, bridge short gaps and
  reject dispersed, brief or unreliable readings. Confidence is a heuristic
  combining periodicity, pitch spread and the amount of voiced material; it
  is **not** the probability that a particular note is correct.
* Select the nearest equal-tempered note to the median fundamental of the
  five takes, with A4 = 440 Hz. Preview all takes against it. Generate final
  notes directly from the original, never by correcting a corrected signal.
* [WORLD](https://github.com/mmorise/World) analyzes the vocal tract envelope
  (CheapTrick) and aperiodic energy (D4C) every 5 ms. Resynthesize with an
  independent pitch clock, and a 100–300% spectral clock for sustain. Retain
  the raw attack and release; join inside the stable section with a raised
  cosine. Match the energy of the voiced part within a bounded gain range and
  leave peak headroom. Deck B does not enter this pipeline.

## Reference check

From a Release build directory:

```
./nr_reference proof
python3 ../tests/reference.py proof
```

NumPy is only needed for this independent audit. The synthetic source is a
harmonic oscillator with vibrato, three resonant peaks, room tone and a short
noise burst before the vowel. No third-party recordings are needed. Compare
**NoRef-A-B-C.wav**: (A) original near 164.81 Hz, (B) F#3, (C) C4 with 150%
sustain. The hiss before each tone is deliberate. The checker compares 30
windowed FFT harmonic estimates across C3, F#3 and C4 at 100% and 150%, and
checks the raw head and tail. The C++ stretch test also checks positions of
the strongest partials around the original resonances on C3 and A3. This is
a controlled test of steady vowels, not a listening panel or a guarantee for
real vocals.

## Limits

Monophonic, steady, voiced recordings only. Pitch is intentionally flattened
for a playable chromatic. Unstable, doubled, reverberant and clipped takes
may need rerecording. The modeled core sounds more regular than the raw
performance; hiss and breath outside it are preserved, not denoised.
Large intervals and strongly extended vowels can sound synthetic. At high
pitches there are too few harmonics to reproduce every formant. Start within
one octave of the reference. No equivalence to Melodyne is claimed.

### Clean onset control

`test_clean` disables the artificial breath and room tone, compares all onset
samples outside the detected core, verifies the silent lead before the sine
source, and examines ±3 ms around each of five generated cues for nonzero
samples or jumps. To audit a specific recorded file, run
`test_clean check.f32 input.f32` with a 5-second float32 mono input at 48 kHz.

Two external checks used only the first two sustained notes, not the entire
multi-note file, from [VocalSet v1](https://doi.org/10.5281/zenodo.1193957)
by Julia Wilkins, Prem Seetharaman, Alison Wahl and Bryan Pardo,
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The
`FULL/female9/long_tones/straight/f9_long_straight_a.wav` recording was
resampled to 48 kHz; segments beginning at 0 and 2.22 seconds were retained
for 2.03 seconds each, delayed 100 ms and padded to five seconds. The
detector read 266.898 Hz and 533.013 Hz; both onset and boundary checks
passed. Neither the recording nor transformations of it ship with NoRef.
