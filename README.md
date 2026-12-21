# Blockparty

**The spectrum analyzers from Amarok 1.4 and Clementine, back on your desktop**,
driven live by your microphone or by whatever your computer is playing.

![Blockparty cycling through its analyzers and colour themes](docs/demo.webp)

All of Clementine's analyzers, Amarok 1.4's three OpenGL ones (3D Bars, Swirls,
Bouncing Balls) redrawn for today's screens, Strawberry's WaveRubber, 14
colour themes, and the analyzer on a MacBook Pro's Touch Bar.

**[Download](https://github.com/jay-to-the-dee/blockparty/releases/latest)** for
macOS, Windows or Linux, or try **[Blockparty Lite](https://jay-to-the-dee.github.io/blockparty-web/)**
in your browser: just the block analyzer, nothing to install
([source](https://github.com/jay-to-the-dee/blockparty-web)).
Install notes for each system are [below](#mac).

## Qt app

The native app. `src/analyzers/` holds Clementine's analyzer sources
**verbatim** from
[clementine-player/Clementine](https://github.com/clementine-player/Clementine)
commit `8faaadb8264c75daddcb4bd88372f5da2c99b5bd`, and `data/` holds the two
Rainbow analyzer images. Local changes, each marked "Blockparty":
`analyzercontainer.cpp` gains three includes and three `AddAnalyzerType`
lines to add the Amarok OpenGL analyzers below to the menu, plus an
**Amarok (50 fps)** framerate (Amarok 1.4's block analyzer's default, and
Blockparty's), and one per display refresh rate not already listed (e.g.
*Display (120 fps)*, named after each display when there are several; their
frame intervals round to the nearest millisecond, while Clementine's and
Amarok's rates keep their original timers); to save CPU,
`analyzerbase` lets an analyzer skip the background fill when it covers its
whole widget, and `blockanalyzer.cpp` uses that and copies each block row's
repeated scanlines instead of drawing them again; `sonogram.cpp` scrolls its
picture with `QPixmap::scroll()` instead of drawing the pixmap onto itself. Small headers in `src/shim/`
stand in for the parts of Clementine they include, and `src/micengine.cpp`
replaces the GStreamer engine: it captures from a live input in whatever
sample format the device delivers, converts to the interleaved stereo int16
that `scope()` has always returned, at the 44.1 kHz the analyzers assume
(`src/resampler.cpp`, so a device at 48, 96 or 192 kHz looks the same), and
keeps the newest frames in a ring buffer.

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
- **Sharper swirls.** Swirls draws `wirl1-redrawn.png`/`wirl2-redrawn.png`,
  repainted from scratch at 1024 px by `tools/make-swirls.py` the way the
  originals look to have been made: streaks painted out from the middle, then
  whirled into spiral arms. Only the palette and the alpha falloff come from
  Amarok's 128 px originals. To compare, `--swirls-upscaled` draws
  `wirl1-hd.png`/`wirl2-hd.png` instead: the originals upscaled 4× to 512 px
  with the `4x_foolhardy_Remacri` ESRGAN model (RGB through the model, alpha
  with Lanczos). The originals stay in `data/amarok` as the tools' reference;
  the app doesn't ship them.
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
| Window height | at least Amarok 1.4's analyzer height, 56 points (times the Size), which is also where it starts; any taller is fine. Points, not pixels, so it's the same on Retina and scaled displays |
| On top | keeps the window above other apps, e.g. beside Spotify while you use it; also T, the right-click menu and the Mac *View* menu; remembered |
| Keys | Space pause · T always on top · F full screen · H hide the control bar · Esc leave full screen |

### Touch Bar (MacBook Pro)

On a Mac with a Touch Bar, the analyzer is shown on it as well, on black:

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

*View → Touch Bar* (only on Macs that have one) picks what it shows: **Same as Window** (the default), any
other analyzer, or **Off** for both. `src/touchbaranalyzer.cpp` runs a
second, never-shown copy of the analyzer and steps it one frame per image, so
a different analyzer there costs no more than the same one; `src/mactouchbar.mm` puts the images on the Touch Bar.

With H to hide the bar and On top ticked, it's a small floating analyzer.
On the Mac the same commands are in the *View* menu, and *Blockparty →
About* credits where the analyzers came from.

Test options: `--list-devices`, `--device <text>` (or `--device system`),
`--format s16|s32|f32|u8`, `--gain <dB>`, `--grab <png> --after <ms>`
(add `--grab-touchbar <png>` to save a Touch Bar frame too).

### Mac

Download **Blockparty-macOS.dmg** from the **Releases** page: a universal
(Apple Silicon + Intel) build for macOS 12 or later. GitHub Actions builds all
three platforms on every push; each build of `main` replaces the **Latest
build** pre-release, and tagging `v*` makes a versioned release.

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

Downloading with the GitHub CLI skips the flags altogether, since only
browsers add them: `gh release download latest -R jay-to-the-dee/blockparty -p '*.dmg'`.

> **Help wanted: macOS signing.** Signing and notarizing with an Apple
> Developer ID would make the app open with a double-click, with no
> Terminal step, and keep its microphone permission across updates. That
> needs a paid Apple Developer Program membership ($99 a year). If you'd
> sponsor one, or you already have a Developer ID and would sign releases
> (CI builds the DMG; you sign and notarize it), please open an issue.
> Please don't send certificates or keys: a Developer ID belongs to the
> person who holds it.

**System audio (what's playing)** is in the Input list on macOS 14.2 or later.
It taps every app's output with Core Audio (no BlackHole needed). The first
time, macOS asks to allow system audio recording. If the meter stays empty,
turn Blockparty on under *Privacy & Security → Screen & System Audio
Recording* (in its *System Audio Recording Only* section).

### Windows

Download **Blockparty-Windows-Setup.exe** (installer: Start menu entry,
uninstaller, no admin rights needed) or **Blockparty-Windows.zip** (portable:
unzip anywhere and run `Blockparty.exe`) from the **Releases** page. Windows
10 (1809 or later) or 11, 64-bit. It isn't signed yet, so SmartScreen may
say *Windows protected your PC*: click **More info → Run anyway**. (Signing
through the [SignPath Foundation](https://signpath.org), which signs
open-source Windows builds for free, is planned.)

**System audio (what's playing)** captures the default output with WASAPI
loopback (`src/winsystemaudio.cpp`): no extra drivers or permissions, and it
follows the default device when that changes.

### Linux

Download **Blockparty-Linux-x86_64.AppImage** from the **Releases** page,
make it executable and run it:

```
chmod +x Blockparty-Linux-x86_64.AppImage
./Blockparty-Linux-x86_64.AppImage
```

It carries its own Qt (X11 and Wayland) and runs on most distributions from
Ubuntu 22.04 on, without `libfuse2`. *System audio* needs PipeWire's
`pw-loopback` (the `pipewire-bin` package on Debian and Ubuntu).

To build it yourself, `tools/build-linux.sh` builds with CMake and Ninja
against Qt 6.8 or later (with Qt Multimedia) and adds **Blockparty** to your
app menu. It uses your distribution's Qt (on Ubuntu: `qt6-base-dev
qt6-multimedia-dev`), or set `QT_PREFIX` to another one, for example a Qt
installed with aqtinstall: `QT_PREFIX=~/Qt/6.8.3/gcc_64 tools/build-linux.sh`.
Then `tools/make-appimage.sh` (same `QT_PREFIX`) packs it into an AppImage.

## Demo

`tools/make-demo.sh music.wav` remakes `docs/demo.webp` (Linux, PipeWire,
ffmpeg): it plays the file to System audio and records a clip of each analyzer
with the app's hidden `--record` option, no screen needed.
`docs/social-preview.png` is the repository's link preview.

## Icon

`tools/make-icon.py` (Pillow) draws the icon, an original picture of the block
analyzer, into `icons/`: the macOS `.iconset` (CMake runs `iconutil` on it)
and the PNGs used for the Linux window and app menu.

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
