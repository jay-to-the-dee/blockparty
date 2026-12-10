# Mic Analyzer

Clementine's **block analyzer** (the blue spectrum display from Amarok 1.4 /
Clementine), driven by a live microphone or by system audio instead of the
music player.

## Web prototype: `web/index.html`

![Web prototype reacting to a test sine sweep](docs/web-prototype.png)

A single self-contained file, no dependencies. It is a line-for-line
JavaScript translation of Clementine's `fht.cpp`, `analyzerbase.cpp` and
`blockanalyzer.cpp`. It does not use the browser's own FFT, which smooths and
scales differently, so the motion matches the original. (Checked: the JS
Hartley transform matches the C++ to within float rounding on the same input.)

Open it in **Chrome** (on the Mac: drag the file onto Chrome, or *File → Open
File*). Chrome allows microphone access from a local file; Safari does not.
Click **Start microphone** and allow access.

| Control | |
|---|---|
| Input | any audio input; the choice is remembered |
| Tab / system audio… | capture a browser tab's audio (tick *Share tab audio* in the picker) |
| Gain | −12 to +36 dB before the analyzer (default 0 dB, as in Clementine) |
| Framerate | Clementine's 20 / 25 / 30 / 60 fps |
| Block size | 1× is Clementine's 4×2 px blocks; 2× and 3× for big screens |
| Colours | Classic = Qt Fusion palette (`#efefef` / `#308cc6`), as in Clementine; or Dark |
| Psychedelic | Clementine's frequency-driven colours |
| Keys | Space pause · F fullscreen · H hide the control bar |

### System audio as the source

- **Linux (PipeWire):** run `tools/linux-system-audio.sh` and pick **System
  audio** in the Input list. (Chrome hides PipeWire's "Monitor of …" inputs;
  the script turns the output monitor into an ordinary input.)
- **Mac:** *Tab / system audio…* captures a Chrome tab reliably; whole-system
  audio depends on the Chrome and macOS versions. For everything, install the
  free [BlackHole](https://existential.audio/blackhole/) driver, make a
  Multi-Output Device (speakers + BlackHole) in Audio MIDI Setup, and pick
  BlackHole as the input.

## Qt app (next)

`src/analyzers/` holds Clementine's analyzer sources **verbatim** from
[clementine-player/Clementine](https://github.com/clementine-player/Clementine)
commit `8faaadb8264c75daddcb4bd88372f5da2c99b5bd`, and `data/` holds the two
Rainbow analyzer images. The native app (Linux, plus a macOS `.dmg` built by
GitHub Actions) wraps them with a live-input engine.

## Licence

GPL-3.0-or-later, inherited from Clementine. Original analyzer code by Max
Howell, Melchior Franz, David Sansome, John Maguire, Mark Furneaux, Krzysztof
Sobiecki, Andrew Reading and other Clementine contributors.
