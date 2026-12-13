# NoRef

Record a voice, build a playable FNF-style chromatic scale, and keep extra
syllables in a second, untuned bank.

**NoRef Editor** records, analyzes, edits and exports in a separate Qt
application. **NoRef.ayplug** is an Ayaori ABI 2 **player** for one exported
bank. It does not record, open the editor inside Studio, or read a project
directly. The editor's optional Keys view uses the same player source,
linked into the application rather than discovering plug-ins on your machine.
This is not a VST.

![NoRef Editor with Deck A chromatic regions and instrument keyboard](docs/images/noref-deck-a.png)

*Running NoRef Editor · Linux x86-64, Qt 6.8.2 offscreen widget capture.
Deck A shows eight generated regions with the optional ABI 2 player keyboard.
Audio shown in these screenshots is a deterministic synthetic test fixture,
not a recorded singer.*

<details>
<summary>Vowel tuning and Deck B screenshots</summary>

![Five vowel takes and the centered Uuu preview](docs/images/noref-vowels.png)

*Vowels view after Center all. Each original remains separately auditionable.*

![Deck B atonal regions and the separate keyboard mapping](docs/images/noref-deck-b.png)

*Deck B retains its source timing and pitch; the selected region is Krr / Falling.*

</details>

## Downloads

Get **NoRef 1.0.0** from [GitHub Releases](https://github.com/Nyan33/ayaori-noref/releases).
Choose `NoRef-1.0.0-windows-x86_64.ayplug.zip` or
`NoRef-1.0.0-linux-x86_64.ayplug.zip`. GitHub accepts files, so the existing
**NoRef.ayplug directory** is distributed inside a ZIP, not replaced by a
new plug-in format. Unzip it and keep the whole directory intact.

Each platform ZIP contains the module, manifest, SHA-256 trust pin,
`BUILD.json`, matching plug-in and pinned SDK source, and license notices.
Use an ABI 2 host; the native player needs an exported .nrb bank.
This is **not VST2/VST3**. No new double-click installer or in-app import is
claimed. Linux builds target Ubuntu 24.04 or compatible newer x86-64 systems.
Checksums detect corruption; they are not independent signatures.

[Build plug-in packages](https://github.com/Nyan33/ayaori-noref/actions/workflows/build.yml)
builds/tests both platforms on main and PRs. A version-tag push publishes
a Release only after both jobs pass: assets are validated, uploaded to a
draft and downloaded again to verify their hashes before publication.
Old version tags are never moved. Ordinary CI artifacts expire after 30 days;
Release assets are the intended downloads.

The download contains the native **player**, not a prebuilt recording editor.
The Linux job also builds and exercises the editor. Build it below to record
and generate banks.

## Make your first bank

1. Choose **Create new** at the top. On **Vowels**, record **Ahh, Ooo, Uuu,
   Eee, You** one at a time. Each take stops after exactly five seconds of
   input frames. Leave a short quiet lead and tail. Hold one steady,
   comfortable note. Avoid music, echoes and clipping. Use headphones.
2. Use the play button next to a take to hear its original. If the detector
   asks for a retake, select that vowel and try again. **Esc** cancels an
   unfinished take. A completed retake replaces only that original, but
   invalidates the common tuning and Deck A. **Save as** before experimenting
   with a finished scale. Deck B is independent.
3. Choose **Center all**. Compare **Centered** against the raw take. The
   reference is the nearest equal-tempered note to the median of the five
   detected fundamentals. Start with a scale near that pitch: large jumps
   can sound synthetic. [How pitch and sustain work](docs/VOICE.md).
4. On **Chromatic**, choose the first note (C1–C7, MIDI 24–96) and note
   count. **Shuffle** and its seed choose vowels, never random pitches.
   **Stretch** extends only the modeled sustain to 100–300%. Click a note
   for a preview, then **Build Deck A**. Rebuilding replaces its old edits.
5. On **Deck A**, right-click a region to hear it. Drag a flag or edit
   **Frame**; double-click to split; wheel to zoom; use Delete or the bin
   to remove a flag. Keep at least one. Click the region name to rename it.
   Undo and redo retain up to 48 marker edits per deck, not old recordings.
   **Nudge** offsets generated cues inside their silent lead-in. Manual
   flags stay put. Its default +24 frames is +0.5 ms; the range is ±3 ms.
6. Optional **+ Deck B**: record short rhythmic sounds or longer ad-libs.
   Type a sound and a delivery, or choose suggestions. Try *Ba*, *Bi*,
   *Bop*, sighs, a click or two versions of the same word. **Stop and keep**
   commits a take; **Esc** cancels it. These regions retain natural timing
   and intonation. No retuning, stretching, cue offset or zero snapping.
7. With **Keys** available, click a lit key or use A W S E D F T G Y H U J K.
   It auditions one region at a time. Selecting a distant region moves the
   keyboard; after edits enable Keys again to rebuild the map. **Play all**
   starts at the first marker. The monitor dial affects listening, not files.
   Drag a dial up or to the right, hold Shift for fine adjustment, or
   double-click to reset. You can also type values into number displays.
8. Save the editable **.noref** project. On the desired deck choose **Export**
   and select **Ayaori voice bank (.nrb)** for the player, or a WAV for a
   sample slicer. [Load a bank in the SDK host](docs/SDK.md).

## What the files contain

| File | Purpose |
| --- | --- |
| .noref | Self-contained project: five raw and centered takes when available, pitch data, settings, both decks, names, edits and a SHA-256 integrity check. Not encrypted. |
| .nrb | Immutable playback bank: one deck, 48 kHz mono float32 samples, cut positions and key map. No raw-take project history. |
| .wav | 48 kHz mono, PCM24 or IEEE float32, one RIFF cue per current flag with region labels and lengths. |
| .json | Companion map with frame positions, exclusive ends, labels, and Deck A notes and vowel choices. Export separately after the last edit. |

Use PCM24 for broad interchange and float32 to preserve stored samples.
The importer must support RIFF cues. libsndfile and an independent RIFF
parser verified the files; FL Studio/Slicex itself was not tested. If your
slicer misses markers, consult the JSON map rather than assuming equal
spacing. User recordings are not uploaded. Share only recordings you have
permission to distribute.

## Build

CMake 3.20+, a C++20 compiler and Qt 6.5+ Widgets, Concurrent and Multimedia
are required for the editor. Qt Test is only needed with tests enabled.
WORLD is included. Linux x86-64 was tested with Qt 6.8.2.

```sh
# Standalone editor with no SDK dependency (no instrument Keys view)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel 3
./build/NoRef
```

For the full editor and .ayplug, use the [SDK instructions](docs/SDK.md).
The [QA notes](docs/QA.md) list tested paths and limitations.

### Storage limits

The editing clock is 48 kHz mono. Originals are stored at this clock following
device conversion, before tuning or editing. Maximum rendered Deck A: 10 min.
Deck B: 30 min total and up to 86.4 million input frames in a single recording
(so a 96 kHz device caps a take at 15 min). Up to 8,192 markers per deck.
Sound is held in memory. Long takes, high output rates and live bank
preparation require additional RAM. Previews larger than 512 MiB after
conversion are rejected; select a smaller region.

[Research](docs/RESEARCH.md) · [Dependencies](docs/THIRD_PARTY.md) ·
[License: GNU AGPL v3 only](LICENSE)
