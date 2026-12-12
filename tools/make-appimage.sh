#!/bin/sh
# Packs an already built build/blockparty into Blockparty-Linux-x86_64.AppImage
# with Qt bundled, using linuxdeploy and its Qt plugin (downloaded into
# build/appimage-tools). Needs the Qt it was built against: QT_PREFIX, or
# qmake on the PATH.
#   QT_PREFIX=~/Qt/6.8.3/gcc_64 tools/make-appimage.sh
set -eu
cd "$(dirname "$0")/.."
T=build/appimage-tools
mkdir -p "$T"
for tool in linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage \
            linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage \
            linuxdeploy-plugin-appimage/releases/download/continuous/linuxdeploy-plugin-appimage-x86_64.AppImage; do
  f="$T/$(basename "$tool")"
  [ -x "$f" ] || { curl -fsSL -o "$f" "https://github.com/linuxdeploy/$tool"; chmod +x "$f"; }
done

[ -n "${QT_PREFIX:-}" ] && export QMAKE="$QT_PREFIX/bin/qmake" LD_LIBRARY_PATH="$QT_PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export APPIMAGE_EXTRACT_AND_RUN=1           # the tools run without FUSE
export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so;libqoffscreen.so"
export LDAI_OUTPUT=Blockparty-Linux-x86_64.AppImage
export LDAI_NO_APPSTREAM=1

rm -rf build/AppDir
install -Dm755 build/blockparty build/AppDir/usr/bin/blockparty
install -Dm644 icons/blockparty-256.png build/AppDir/usr/share/icons/hicolor/256x256/apps/blockparty.png
install -Dm644 icons/blockparty-32.png build/AppDir/usr/share/icons/hicolor/32x32/apps/blockparty.png
"$T/linuxdeploy-x86_64.AppImage" --appdir build/AppDir \
  --desktop-file linux/blockparty.desktop \
  --icon-file build/AppDir/usr/share/icons/hicolor/256x256/apps/blockparty.png \
  --plugin qt --output appimage
echo "Made $PWD/$LDAI_OUTPUT"
