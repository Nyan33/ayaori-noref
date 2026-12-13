# Editor → bank → Ayaori SDK host

NoRef is a standalone creator plus a native instrument. The verified host
is the **reference SDK host**, not the Studio mixer or a VST bridge.
The editor and player can be built from this repository. The command-line
host and Trim are examples from the separate
[Ayaori SDK 2.0.0](https://github.com/Nyan33/ayaori-plugin-sdk/tree/de7101030157652eaa97f754b31d0857cce4505e).

## Build NoRef

From the NoRef source root, first build and install the pinned standalone
SDK into a local prefix. Git, CMake 3.20+ and a C++20 compiler are required.
The downloaded plug-in ZIP contains the exact SDK source in `Source/`.
You can use that source instead of cloning:

```sh
git clone https://github.com/Nyan33/ayaori-plugin-sdk.git ../ayaori-plugin-sdk
git -C ../ayaori-plugin-sdk checkout de7101030157652eaa97f754b31d0857cce4505e
SDK="$PWD/sdk-prefix"
cmake -S ../ayaori-plugin-sdk -B sdk-build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$SDK" -DBUILD_TESTING=OFF -DAY_BUILD_EXAMPLES=OFF
cmake --build sdk-build --config Release --parallel 3
cmake --install sdk-build --config Release
cmake -S . -B full -DCMAKE_BUILD_TYPE=Release -DNOREF_PLUGIN=ON \
  -DAyaoriSDK_DIR="$SDK/lib/cmake/AyaoriSDK" -DBUILD_TESTING=ON
cmake --build full --parallel 3
ctest --test-dir full --output-on-failure
./full/NoRef
```

For the instrument alone, add `-DNOREF_EDITOR=OFF` (no Qt required).
For distribution use `-DBUILD_TESTING=OFF`. The player manifest version follows
the CMake project version (0.1.0); an earlier hard-coded 1.0.0 string did not
represent a stable release. The plug-in ID and ABI 2 contract are unchanged. A single-configuration build
produces `full/plugin/NoRef.ayplug/` and a separate SHA-256 pin. A Visual
Studio Release build puts both in `full/plugin/Release/` instead. Keep the
manifest and module together. Never trust a binary just because it declares
its own hash; use a known build or a pin from a separately trusted channel.

## Render a bank on Linux

In the editor choose **Deck A** or **Deck B** → **Export** → **Ayaori voice
bank**. The prebuilt demo below uses 35 synthetic notes so every MIDI event
in the reference host's fixed test phrase has a corresponding slice. A
shorter scale might not cover any of those notes.

The following example assumes a clean, trusted SDK checkout in **$AY** and
a single-configuration generator. It builds the host and Trim, then runs the
NoRef build above. Run the commands in the same shell from this source root.

```sh
# AY must point to the standalone ayaori-plugin-sdk checkout root.
: "${AY:?Set AY to your local Ayaori source checkout}"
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

### What remains for Studio

The next step is a host-owned bank selector and an explicit **Edit in
NoRef** action that opens the editable project separately, then imports
a newly exported bank on a worker and swaps it at a safe playback boundary.
An embedded record/generate editor would additionally require a supported
UI and audio-input contract. Neither is included in this build.
