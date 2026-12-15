# Verification notes

These checks use reproducible data. The example projects, note banks and
distributed audio are synthetic; their vowel and syllable labels identify
workflow slots, not a human performance.

## Embedded editor (1.1 development)

- Linux x86-64, Qt 6.8.2 offscreen, SDK 2.2 candidate: all **14** Release
  tests pass. `packaged_window` opens the actual separately hashed module
  twice and checks window ownership, stale snapshots, parameter gestures,
  instance isolation, relink, delayed close and unload. `bank_transfer`
  checks defensive decoding and byte-exact NRB1 round trips.
- `embedded_capture` injects only synthetic input into the same window and
  stream reader, outside the shipped module. It checks five five-second
  takes, centering, note generation, audition, manual slices, short and
  long atonals, draft persistence and each deck's explicit **Apply**.
- A separate SDK 2.2 Studio development build exercised the real
  `--smoke-bank` entry point for both decks: choose, edit, change Output,
  remove a marker, apply, undo/redo, guard changes, close/reopen, then
  project save and audio recall. A separate pass exercised the Studio
  preset dialog with and without a portable copy of the bank. The
  SDK CLI also recalled two presets sharing one media file after removing
  access to the project and loose bank. All 204,000 stereo frames matched;
  corrupt and missing media were rejected. The screenshot in the README is from
  this run, not the isolated test host. The extra Studio check is not
  automatically run by the NoRef workflow.
- Windows x86-64: MinGW and Qt 6.8.2 cross-built the player and editor.
  This does not verify MSVC, Wine, a real Windows host, the physical
  microphone, speakers or subjective audio quality. The 1.0.0 download
  is still a separate, player-only release.

## Editor and audio engine

Linux x86-64, GCC 14, Qt 6.8.2, offscreen:

- In the earlier standalone build with player, 11 CTest targets passed in Release and under
  AddressSanitizer + UndefinedBehaviorSanitizer (leak detection disabled).
  Without an SDK the 10 editor/core targets passed. Distributable builds do not
  contain Qt Test, fixture capture or the test command line.
- The UI test clicks the actual controls, types values and reopens a project.
  It exercises 870×580 through 1440×900, 5×240,000 input frames, silence
  rejection, interrupted and completed retakes, centering, per-take A/B,
  shuffled notes with 137% sustain, and per-region auditions. It checks
  Escape during dragging, split/delete/undo/redo, a negative nudge, the
  natural second deck, Save As, reopening, the keyboard and export dialogs.
- Capture tests use synthetic, chunked input through the same stream reader.
  Formats cover 22.05, 44.1, 48 and 96 kHz, mono/stereo and integer/float PCM.
  Preview comparisons check the monitor buffer **before** device volume.
  A private PulseAudio loopback could not open a socket in the test
  environment. No physical input/output, permission prompts or latency
  measurements are claimed.
- An independent FFT audit of 30 harmonic measurements found at most 0.031
  cents of error on the synthesized steady-state targets. The separate
  weak-fundamental/vibrato input fixtures stayed within 1.7 cents; silent,
  very short, noisy and unstable fixtures were rejected. A separate clean
  onset test checks the raw lead and the ±3 ms boundary zone at five cues.
  See [voice checks](VOICE.md), including two additional external tests.
- Two exported decks, 8 and 2 regions respectively, were verified as both
  PCM24 and float32 by a separate RIFF reader and libsndfile. Check the
  generated cue offset before expecting a slicer to start at frame zero.
- Project tests cover invalid saves without replacing older files, missing
  data at five truncation lengths, a changed byte and a non-finite waveform.
  The project digest detects accidental changes, not malicious authorship.

## Native instrument

- The Linux x86-64 package was loaded with an explicit pin by the SDK
  reference host. The complete A/B note sets from the editor were triggered
  at velocity 1, Output 0.62, one-shot, 48 kHz. A and B matched the stored
  mono region × gain in both stereo channels for **743,417** and **271,443**
  frames respectively. A's first region starts at frame 119 of 743,536
  after the -73 calibration. B's first flag is unshifted at frame zero.
- The separate 35-note fixture exercises the SDK host's fixed test phrase
  using NoRef → Trim. Saving and reopening the chain in a new process gave
  identical stereo PCM16 audio (204,000 frames at 48 kHz; peak 0.679).
  Separate tests checked sample-accurate muting, missing/corrupt media
  rejection and reload without the original loose bank.
- Instrument tests include channel/note IDs, gate and release, one-shot,
  round robin, page selection, panic, unusual block boundaries, 8–192 kHz,
  corrupt state and failed binds. A test-time C++ allocation counter observes
  process/reset. It is not a hardware performance or hard real-time guarantee.
- The Windows x86-64 player was cross-compiled. Its PE format, binary digest,
  entry point and imports were checked, **not** Windows execution.
  Actual FL Studio import remains untested.

## Run the extra audits

Run the [SDK walkthrough](SDK.md) first. Use a disposable build/output
directory: the test command line writes its proof files there. The WAV audit
requires libsndfile; the FFT audit requires NumPy. Neither is used by NoRef.

```sh
python3 tests/wavecheck.py full/proof
./full/nr_reference full/proof
python3 tests/reference.py full/proof

# Optional package-to-editor contract test (Linux, trusted local builds).
g++ -std=c++20 -O2 -I"$AY" -I"$AY/include/ayaori" \
  tests/contract.cpp "$HOST/libayaori_host.a" "$HOST/libayaori_catalog.a" \
  -ldl -pthread -o full/check
./full/check "$NR" "$NRPIN" "$(mktemp -d)" \
  "$PWD/full/proof/A.nrb" "$PWD/full/proof/B.nrb"
```

The audio comparison uses the exact maps exercised by the UI. Do not
substitute other banks and expect those fixture-specific assertions to pass.
