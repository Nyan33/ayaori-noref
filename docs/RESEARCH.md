# NoRef · research and decisions

A chromatic for FNF is a sequence of individually triggerable vocal snippets
whose **target notes** go up by semitones. Its singer/timbre needn't repeat
in a fixed order. The instrument is not a chart, a transposition of a mixed
song, or a request to distribute somebody else's recordings.

## Workflow, not assets

* [ChromaKit](https://github.com/immalloy/ChromaKit) assigns pitched notes to
  numbered WAVs. [Chromatic Scale Generator Deluxe](https://github.com/immalloy/Chromatic-Scale-Generator-DELUXE)
  permits gaps, order choices, tuning, region markers and individual files.
  NoRef begins *before* selecting files: five named takes, retake only one,
  keep its original, review pitch confidence and audition each decision.
  Randomness is reproducible and changes the source vowel, never the MIDI key.
* [Image-Line: Slicex](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Slicex.htm)
  and its [wave editor](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Slicex%20Editor.htm)
  use interchangeable A/B views and let the user listen to an individual
  region using a secondary click. A marker and the audio it points at are
  different objects. NoRef stores a sample index per generated attack; no
  transient guessing. The optional second bank retains the natural pitch,
  timing and cut points of each recording.
* [Community example: separate atonals and a chromatic](https://gamebanana.com/sounds/86143).
  The term in public packs is often *atonals*. Web searches for “stonals”
  and for reliable X/Twitter recording notes produced no useful primary
  source. For the recording prompts use original short performance cues:
  breath pickup, clipped laugh, click response, two-beat call, held shout,
  lip trill, question, stop, count-in. Conversational turn-taking inspired
  by [Cambridge Grammar](https://dictionary.cambridge.org/uk/grammar/british-grammar/discourse-markers-so-right).
  No post, voice or third-party audio is included.
* [A recording toolkit](https://gamebanana.com/tools/19275) and
  [a community sound pack](https://gamebanana.com/sounds/89470) are useful
  context for short, rhythmic pseudo-speech. Ba, Bi, Bop, Ka and falling or
  rising variants are prompts; the user can type any sound or delivery.
  Atonals can carry pitch. These are deliberately **not** flattened.
* The instrument uses an original, character-free hardware panel with
  pre-rendered control parts and a live waveform. The game's
  [asset terms](https://github.com/FunkinCrew/funkin.assets/blob/main/LICENSE.md)
  and [art terms](https://github.com/FunkinCrew/funkin.art/blob/main/LICENSE.md)
  differ from the engine's terms. No game assets or recordings ship here.

## Sound and interchange

* [YIN](https://pubmed.ncbi.nlm.nih.gov/12002874/) and
  [Praat overlap-add](https://www.fon.hum.uva.nl/praat/manual/overlap-add.html)
  motivate separating stable voiced pitch from noise and attacks. Test
  octave errors with weak fundamentals, drift, breath and silence. Never
  assign a spurious MIDI note to noise.
* [WORLD](https://github.com/mmorise/World) separates the spectral envelope,
  pitch and aperiodicity of one voice. [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)
  and [Rubber Band](https://breakfastquay.com/rubberband/code-doc/classRubberBand_1_1RubberBandStretcher.html)
  are alternatives with formant controls. Compare controlled clean vowels
  and consonants. Render each target **once from the original**, rather than
  tuning a rendered reference a second time. No claim of Melodyne parity.
* Export standard WAVE cue points with region labels, verify in an independent
  [libsndfile reader](https://github.com/libsndfile/libsndfile/blob/master/docs/command.md).
  Cue positions count sample frames; do not assume any host imports labels,
  trigger-note mappings or root keys until tested there.
* Ayaori ABI 2 exposes a separate immutable bank for the instrument.
  Raw takes and editable decisions stay in the editor project. The
  [SDK walkthrough](SDK.md) demonstrates real loading and state recall
  outside Studio. ABI 1 hosts cannot load this instrument.
