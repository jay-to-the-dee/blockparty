# Blockparty

Clementine's **block analyzer** (the blue spectrum display from Amarok 1.4 /
Clementine) and its companions, driven by a live microphone or by system audio
instead of the music player. (It was called Mic Analyzer until it outgrew the
mic; it carries over Mic Analyzer's settings on first launch.)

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
  audio** in the Input list. (The Qt app does this itself.) (Chrome hides PipeWire's "Monitor of …" inputs;
  the script turns the output monitor into an ordinary input.)
- **Mac:** the Qt app's *System audio* input does this itself (macOS 14.2+).
  In the web version, *Tab / system audio…* captures a Chrome tab reliably; whole-system
  audio depends on the Chrome and macOS versions. For everything, install the
  free [BlackHole](https://existential.audio/blackhole/) driver, make a
  Multi-Output Device (speakers + BlackHole) in Audio MIDI Setup, and pick
  BlackHole as the input.

## Qt app

The native app. `src/analyzers/` holds Clementine's analyzer sources
**verbatim** from
[clementine-player/Clementine](https://github.com/clementine-player/Clementine)
commit `8faaadb8264c75daddcb4bd88372f5da2c99b5bd`, and `data/` holds the two
Rainbow analyzer images. Local changes, each marked "Blockparty":
`analyzercontainer.cpp` gains three includes and three `AddAnalyzerType`
lines to add the Amarok OpenGL analyzers below to the menu; to save CPU,
`analyzerbase` lets an analyzer skip the background fill when it covers its
whole widget, and `blockanalyzer.cpp` uses that and copies each block row's
repeated scanlines instead of drawing them again. Small headers in `src/shim/`
stand in for the parts of Clementine they include, and `src/micengine.cpp`
replaces the GStreamer engine: it captures from a live input in whatever
sample format the device delivers, converts to the interleaved stereo int16
that `scope()` has always returned, and keeps the newest frames in a ring
buffer.

All of Clementine's analyzers are there: right-click (or single-click) the
analyzer for Block, Bar, Boom, Sonogram, Turbine, Nyanalyzer Cat and Rainbow
Dash, the framerate and the colour theme. Double-click toggles full screen.

### Amarok 1.4's OpenGL analyzers

Amarok 1.4 also had three OpenGL analyzers (in builds with OpenGL support)
that Clementine never took over. They are back, in the same menu:

- **3D Bars (Amarok)**: Adam Pigg's `GLAnalyzer`. Bars with red peak blocks on
  a floor, in a slowly tumbling scene that leaves fading trails.
- **Swirls (Amarok)**: Enrico Ros's `GLAnalyzer2`. Two counter-rotating
  swirls and three glowing dots that swell with the music.
- **Bouncing Balls (Amarok)**: Enrico Ros's `GLAnalyzer3`. Balls bounce
  between two paddles the music kicks; the camera rolls on the beat and a grid
  flashes past when the energy drops.

They are ported line by line from Amarok 1.4.10 (`src/analyzers/glanalyzer*.cpp`
at commit `8384c48`), with the textures from its `src/data/` in
`data/amarok/`, but they draw with QPainter instead of OpenGL:
`src/amarok/glport.cpp` stands in for the bits of fixed-function OpenGL they
used (matrices, perspective with near-plane clipping, shaded and textured
quads, additive blending). That keeps them ordinary analyzers, so they also
work at 2x/3x and on the Touch Bar, and avoids macOS's deprecated OpenGL.
Local differences: 3D Bars sorts faces instead of using a depth buffer and is
stepped at the original 15 ms; the soft ones draw into a smaller canvas that
is scaled up. Unlike the originals they are antialiased: it roughly doubles
3D Bars' small CPU cost and adds a little to the others.

Two additions that Amarok 1.4 didn't have:

- **Drag to turn 3D Bars.** Hold the left button on it and move the mouse:
  left/right turns the scene about its vertical axis, up/down tilts it.
  Let go and the usual slow tumble carries on from where you left it. A plain
  click still opens the menu and a double-click still goes full screen. (The
  Touch Bar copy keeps its own tumble.)
- **Sharper swirls.** Swirls can draw three versions of its textures,
  chosen under View → Swirls Textures (macOS) or with `swirls=` in the
  `[Analyzer]` settings:
  - **Redrawn** (the default): `wirl1-redrawn.png`/`wirl2-redrawn.png`,
    repainted from scratch at 1024 px by `tools/make-swirls.py` the way the
    originals look to have been made: streaks painted out from the middle,
    then whirled into spiral arms. Only the palette and the alpha falloff come
    from the originals.
  - **Upscaled**: `wirl1-hd.png`/`wirl2-hd.png`, Amarok's 128 px textures
    upscaled 4× to 512 px with the `4x_foolhardy_Remacri` ESRGAN model (RGB
    through the model, alpha with Lanczos).
  - **Amarok Original**: the 128 px textures as they were.
- **Sharper balls and grid.** `tools/make-amarok-textures.py` redraws
  Amarok's other small textures from the shapes measured in them: the ball
  (32 → 128 px), Bouncing Balls' grid (64 → 256 px) and Swirls' glowing dot
  (32 → 128 px). Shrunk back down they match the originals; at full size the
  edges stay sharp. The grid is also drawn in true perspective now, so its
  lines stay straight.

Also from Strawberry (Clementine's Qt 6 fork): **WaveRubber (Strawberry)**,
Gustavo L Conte's waveform analyzer (`src/strawberry/`), the raw waveform
tinted by amplitude. Its drawing is unchanged; only the base-class names
differ.

| Control | |
|---|---|
| Input | any audio input, plus **System audio (what's playing)**: on Linux it runs a PipeWire `pw-loopback` for you, on macOS 14.2+ it uses a Core Audio process tap |
| Gain | −12 to +36 dB (default 0 dB) |
| Level meter | stereo peak meter after gain, −60 to 0 dB: blue, amber from −9 dB, red from −3 dB, a 1.5 s peak hold and a clip light; hover for the dB figures |
| Colours | colour themes, also in the right-click menu: **Classic** (Qt Fusion, as in Clementine), **Dark**, **Psychedelic** (Clementine's frequency-driven colours on Classic's background; it replaces Clementine's *Use Psychedelic Colors* menu item), then Hi-Fi Display, Amber Terminal, Green Phosphor, Synthwave, Ultraviolet, Deep Sea, Sunset, Forest, Monochrome, Paper & Ink and Rose (`src/themes.cpp`). The Touch Bar keeps its black background and takes the theme's colour |
| Size | 1×, 2× or 3× blocks, at once: magnifies only the analyzer, crisply (the window and controls stay as they are) |
| On top | keeps the window above other apps, e.g. beside Spotify while you use it; also T, the right-click menu and the Mac *View* menu; remembered |
| Keys | Space pause · T always on top · F full screen · H hide the control bar · Esc leave full screen |

### Touch Bar (MacBook Pro)

On a Mac with a Touch Bar, the analyzer you've chosen is mirrored on it as
well, 10 rows of blocks on black:

- **While Blockparty is the active app**, its Touch Bar is the analyzer.
  This uses the public NSTouchBar API, as
  [touchbar_nyancat](https://github.com/avatsaev/touchbar_nyancat) does.
- **While another app is in front** (Spotify, say), tap the little analyzer
  button in the Control Strip to bring the analyzer up over that app's
  Touch Bar; tap it again, or the ✕, to put the app's own controls back. This
  needs private macOS calls (the ones Pock and MTMR use); if a macOS release
  drops them, the button just doesn't appear.

The analyzer is drawn at the width of the part of the Touch Bar that is
visible. Nyanalyzer Cat, Rainbow Dash and the Sonogram, which draw their
newest content at the right, sit at the right-hand end.

*View → Analyzer on Touch Bar* turns both off. `src/touchbaranalyzer.cpp`
runs a second, never-shown copy of the analyzer and steps it one frame per
image; `src/mactouchbar.mm` puts the images on the Touch Bar.

With H to hide the bar and On top ticked, it's a small floating analyzer.
On the Mac the same commands are in the *View* menu, and *Blockparty →
About* credits where the analyzers came from.

Test options: `--list-devices`, `--device <text>` (or `--device system`),
`--format s16|s32|f32|u8`, `--gain <dB>`, `--grab <png> --after <ms>`
(add `--grab-touchbar <png>` to save a Touch Bar frame too).

### Mac

Download **Blockparty-macOS.dmg** from the **Releases** page: a universal
(Apple Silicon + Intel) build for macOS 12 or later. GitHub Actions builds it
on every push; each build of `main` replaces the **Latest build** pre-release,
and tagging `v*` makes a versioned release.

The app is signed ad hoc, not notarized, so after copying it to Applications
clear the download flags once, in Terminal:

```
xattr -cr "/Applications/Blockparty.app"
```

(*Privacy & Security → Open Anyway* is not enough: on an Intel MacBook Pro
running macOS 26 it left the app bouncing in the Dock forever, stuck before
it started, until `xattr -cr` removed the leftover quarantine and provenance
flags.) macOS then asks for microphone access. A new build needs the same
step and may ask for the microphone again.

**System audio (what's playing)** is in the Input list on macOS 14.2 or later.
It taps every app's output with Core Audio (no BlackHole needed). The first
time, macOS asks to allow system audio recording. If the meter stays empty,
turn Blockparty on under *Privacy & Security → Screen & System Audio
Recording* (in its *System Audio Recording Only* section).

### Linux

`tools/build-linux.sh` builds it with CMake and Ninja against Qt 6.8 or later
(with Qt Multimedia) and adds **Blockparty** to your app menu. It uses your
distribution's Qt (on Ubuntu: `qt6-base-dev qt6-multimedia-dev`), or set
`QT_PREFIX` to another one, for example a Qt installed with aqtinstall:
`QT_PREFIX=~/Qt/6.8.3/gcc_64 tools/build-linux.sh`.

## Icon

`tools/make-icon.py` (Pillow) draws the icon, an original picture of the block
analyzer, into `icons/`: the macOS `.iconset` (CMake runs `iconutil` on it)
and the PNGs used for the Linux window, app menu and web page.

## Credits and licence

The analyzers began in **Amarok 1.4**, the KDE music player, by Max Howell,
Mark Kretschmann and Stanislav Karchebny, with Melchior Franz's fast Hartley
transform. **Clementine** grew out of Amarok 1.4 and carried them forward;
its analyzer code is by David Sansome, John Maguire, Mark Furneaux, Krzysztof
Sobiecki, Andrew Reading and other Clementine contributors. The three OpenGL
analyzers are Amarok 1.4's, by Adam Pigg (3D Bars) and Enrico Ros (Swirls,
Bouncing Balls), GPL-2.0-or-later. WaveRubber is Gustavo L Conte's, from
**Strawberry**. The app's About box says the same.

GPL-3.0-or-later, inherited from Clementine.
