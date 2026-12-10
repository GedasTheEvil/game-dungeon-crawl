# Spoken voice lines for status messages, generated offline with Kokoro TTS

Status: draft 2026-12-10, size L, needs nothing first.

## Idea

The player character speaks some of the fixed status lines ("You are poisoned!", "You are bleeding!", "You break
free") and the inscription lines of the characters who cannot read (`look1..3`, `gate` in
`content/texts/characters.txt`). Each character has its own voice.

The voices are generated offline with Kokoro-82M (Apache-2.0 weights and code) through `kokoro-onnx` (MIT), then
converted to `.ogg` with ffmpeg. The game ships only the `.ogg` files: no TTS engine, no model, nothing GPL (Kokoro's
phonemizer, espeak-ng, runs only on the dev machine).

POC (2026-12-10, `tmp/tts-poc/tts_poc.py`, not committed): 5 lines in 8 voices gave 40 files of ~18 KB each. It made
79 s of audio in 65 s on CPU, so the full set of lines takes minutes. The model is 325 MB (`kokoro-v1.0.onnx`) plus a
28 MB voice pack (`voices-v1.0.bin`), from the kokoro-onnx GitHub release `model-files-v1.0`.

Voices: 54 presets (`af_*`/`am_*`: US female/male, `bf_*`/`bm_*`: UK female/male, plus other languages). A blend is a
weighted sum of preset style vectors (`{"bm_george": 0.6, "am_onyx": 0.4}`), and `speed` changes the pace. So each
character can get its own voice, not only one preset.

## Plan

* **Line table** `content/texts/voices.txt`, in the format of the other text files:
  * `[voice.<character id>]`: `voice:` (a preset or a blend, `name:weight,...`), `speed:`, `lang:` (en-us/en-gb).
  * `[line.<id>]`: `text:` (the spoken words, which may differ from the shown text: "You are poisoned!" shown can be
    spoken as "Poison!"), and `who:` (`all` = each character speaks it, or one character id).
* **Generator** `tools/audio/voice_lines.py` (like the other `tools/audio/*_sounds.py`, which are the source of their
  sounds):
  * On the first run it downloads the model into `tmp/kokoro/` and keeps a uv venv in `tmp/kokoro/venv`. The model
    is never committed.
  * It writes `media/sounds/voices/<character>/<line>.ogg` (libvorbis q4, mono, trimmed silence, normalized to the
    level of the other character sounds, e.g. `media/sounds/characters/archeologist_*.wav`).
  * `--only <line>` / `--who <character>` regenerate a few lines. `--audition <line>` writes that line in every
    preset into `tmp/voices-audition/` for picking a voice.
  * The `.ogg` files are committed (generated once, like the music). The tool is not part of `make`.
* **Mixer**: add `Clip LoadOgg(const char path[]) const` (`stb_vorbis_decode_filename`, then convert to the device
  spec like `LoadWav`). Short clips are decoded whole; music keeps streaming.
* **Playing them**:
  * A status line names its voice line by id, not by matching text. A `Status` call with a voice id puts a
    `VoiceLine` event beside the text; lines with `%s` arguments are not voiced.
  * One voice at a time: a new line cuts the playing one off. The same line stays silent for 10 s after it played.
    A danger line (StatusTone::Danger) beats a calm one.
  * The sim only queues the event; the audio layer plays it (it knows the character).
* **Options**: a "Voice" volume next to the sound and music volumes (0 = off), stored in the options file, not the
  save.
* **Credits**: "Voices generated with Kokoro-82M (Apache-2.0)" in `content/credits`.
* **First set of lines** (the implementer may add more fixed lines from `rg 'Status\("' src`): poisoned, bleeding,
  on fire, break free, bump head, crawl out of the pit, resist the poison, and each character's look and gate lines.
* Old saves: no change to the save format.

Open points (implementer's choice; ask the user only if the voices sound wrong to them):
* Which preset per character. From the POC, `bm_george`/`bm_fable` (UK male) fit the archaeologist and `am_onyx`
  (deep US male) fits the guard. The archaeologist's gender is not fixed in the text: check the model and the select
  screen.
* Second person ("You are poisoned") spoken by the character sounds odd. Suggestion: write the spoken text in the
  first person or as a short shout ("Poison!", "I'm bleeding!").

## Play-test

* `bin/game --level 2` as the guard: walk to an inscription and hear one of the guard's look lines in his voice.
* Get poisoned by a monster: hear the line once, with no repeat while still poisoned.
* Options: Voice volume 0 makes the lines silent, and the status text still shows.
