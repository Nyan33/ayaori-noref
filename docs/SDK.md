# NoRef in Ayaori Studio and the reference host

The 1.1 development build uses the [Ayaori SDK](https://github.com/Nyan33/ayaori-plugin-sdk)
2.2 editor companion and bank service. The standalone recorder shares
its UI and audio code. The ABI 2 processor remains independent of Qt.

## Build the editor and instrument

Use a trusted local SDK 2.2 checkout with `ayaori_add_editor`,
`ay_editor_export.h`, `ay_editor_bank_v1.h`, `aycheck_editor_bank_v1.h`
and `aypreset.hpp`. The SDK bundled with the 1.0.0 release predates these
features. The release workflow deliberately has no public 2.2 revision
until one is approved.

Use CMake 3.20+, a C++20 compiler and Qt 6 (Widgets, Concurrent, Multimedia;
Test for the test suite). Match Studio's architecture, compiler ABI and Qt
build. On Windows this means the same MSVC x64 Qt kit as Studio. Point
`CMAKE_PREFIX_PATH` at that Qt installation if it is not already found.

```sh
# AY must point to the source root of the separate Ayaori SDK.
: "${AY:?Set AY to your local SDK source checkout}"
SDK="$PWD/sdk-prefix"
cmake -S "$AY" -B sdk-build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$SDK" -DBUILD_TESTING=OFF -DAY_BUILD_EXAMPLES=OFF
cmake --build sdk-build --config Release --parallel 3
cmake --install sdk-build --config Release
cmake -S . -B full -DCMAKE_BUILD_TYPE=Release -DNOREF_PLUGIN=ON \
  -DNOREF_EDITOR=ON -DNOREF_EMBEDDED=ON \
  -DAyaoriSDK_DIR="$SDK/lib/cmake/AyaoriSDK" -DBUILD_TESTING=ON
cmake --build full --config Release --parallel 3
ctest --test-dir full -C Release --output-on-failure
```

A single-configuration build produces `full/plugin/NoRef.ayplug/`; Visual
Studio Release puts it under `full/plugin/Release/`. Keep its four files
together: `manifest.json`, the NoRef processor, `editor.json` and the
NoRefWindow editor. The binaries end in `.dll` or `.so`. A separate
`.ayplug.sha256` corresponds to the processor only. The companion descriptor
binds both SHA-256 values. A hash alone is not a trusted signature.

The standalone application can run separately (`./full/NoRef` on Linux).
For a Qt-free player build, start in a fresh directory with
`-DNOREF_PLUGIN=ON -DNOREF_EDITOR=OFF -DNOREF_EMBEDDED=OFF`.
Older 2.x SDKs support that path. An editor-aware host without the optional
bank service can still open the recorder via the base companion contract,
but must use explicit **Export** rather than **Apply**.

## How Studio owns the sound

- The plug-in ID is `org.ayaori.noref`. Studio authorizes the processor and
  Qt companion independently. The editor has no external GLB or other
  loose artwork. Its controls are built in as scoped Qt resources.
- `ayaori_editor_v1` supplies window lifecycle callbacks.
  `ayaori_editor_bank_v1` accepts a host-owned bank interface. The editor
  never receives the processor pointer or resolves a path from bank data.
- **Load .nrb** uses the host picker. **Edit bank** verifies and decodes
  a detached copy. Baked markers stay manual: no second offset is applied.
  **Apply** emits only one rendered NRB1 bank. Reads and commits are checked
  against the original instance, revision, digest and length. A stale
  editor must refresh. A missing bank needs a matching relink.
- Studio owns track playback, undo and the media copy. WAV interchange,
  private takes and `.noref` storage are not a part of that transaction.
  Save `.noref` explicitly. The microphone uses the default Qt audio input
  only after Record, not an ASIO input or Studio's audio callback.
- Studio's common `.aypreset` carries a processor ID, patch and the digest
  of the required `nrb` media. The bank must match before load. Saving
  **with audio** stores the rendered bank separately as
  `NoRef.ayplug.data/org.ayaori.noref/media/<sha256>.bin`. Multiple
  presets can share that one file. When moving a sound, keep both its
  preset and matching media; neither includes the raw editing project.

## Render a bank on Linux

In the editor choose **Deck A** or **Deck B** → **Export** → **Ayaori voice
bank**. The synthetic fixture below uses 35 synthetic notes so every MIDI event
in the reference host's fixed test phrase has a corresponding slice. A
shorter scale might not cover any of those notes.

The following example assumes a clean, trusted SDK checkout in **$AY** and
a single-configuration generator. It builds the host and Trim, then runs the
NoRef build above. Run the commands in the same shell from this source root.

```sh
# AY must point to the standalone ayaori-plugin-sdk checkout root.
: "${AY:?Set AY to your local SDK source checkout}"
HOST="$PWD/host-build"
cmake -S "$AY" -B "$HOST" -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTING=OFF -DAY_BUILD_EXAMPLES=ON
cmake --build "$HOST" --parallel 3
HOSTCLI="$HOST/ayplug"
FX="$HOST/examples/Trim.ayplug"
NR="$PWD/full/plugin/NoRef.ayplug"
WORK="$(mktemp -d)"
BANK="$WORK/scale.nrb"
./full/nr_demo "$BANK"  # or set BANK to your own absolute export path
NRPIN="$(cat "$NR.sha256")"
FXPIN="$(cat "$FX.sha256")"
mkdir -p "$WORK/project"
"$HOSTCLI" probe "$NR" "$NRPIN"
KEY="$("$HOSTCLI" import "$WORK/project" "$BANK")"
"$HOSTCLI" render "$NR" "$NRPIN" "$FX" "$FXPIN" "$WORK/a.wav" \
  --project "$WORK/project" --bank source "$KEY" --save "$WORK/chain.aypair"
"$HOSTCLI" render "$NR" "$NRPIN" "$FX" "$FXPIN" "$WORK/b.wav" \
  --project "$WORK/project" --load "$WORK/chain.aypair"
cmp "$WORK/a.wav" "$WORK/b.wav"
printf 'Rendered files: %s\n' "$WORK"
```

The host copies the selected bank into project media addressed by its
SHA-256. Keep that folder with the saved pair. The small state stores the
digest, not the audio. The player validates a bank before replacing the
previous one. The host must bind the correct media before loading state.
A project is not a trusted plug-in search path.

### Instrument behavior

- 32 voices; Note On/Off by MIDI channel and note ID. No pitch glide.
  CC mappings are not imposed; parameters use stable IDs.
- Deck A: trigger the assigned MIDI note. Manual splits that share a note
  rotate through its regions. Deck B: MIDI 36–99 select 64 consecutive
  regions, starting at page 1. Unassigned keys are silent.
- 7101 Output: linear gain 0–1 (default 0.62). 7102 Trigger: Gate (0) or
  One-shot (1). 7103 Release: 0.5–150 ms (default 8). 7104 Deck B page: 1–128.
- Blocks: 1–256 frames, 8–192 kHz, stereo float. Media binding, hashing
  and state work are not audio-thread operations. An instance holds one
  bank. Use separate instances for A and B at once.
