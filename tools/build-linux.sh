#!/bin/sh
# Builds Blockparty on Linux and adds it to the app menu (no root needed).
#
# Needs CMake, Ninja and Qt 6.8 or later with Qt Multimedia: from your
# distribution (e.g. Ubuntu: qt6-base-dev qt6-multimedia-dev), or point
# QT_PREFIX at another Qt, e.g. one from aqtinstall or the Qt installer:
#   QT_PREFIX=~/Qt/6.8.3/gcc_64 tools/build-linux.sh
set -eu
cd "$(dirname "$0")/.."
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release ${QT_PREFIX:+-DCMAKE_PREFIX_PATH="$QT_PREFIX"}
cmake --build build -j"$(nproc)"

for size in 32 256; do
  dir="$HOME/.local/share/icons/hicolor/${size}x${size}/apps"
  mkdir -p "$dir"
  cp "icons/blockparty-$size.png" "$dir/blockparty.png"
done
mkdir -p "$HOME/.local/share/applications"
cat > "$HOME/.local/share/applications/blockparty.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Blockparty
Comment=Clementine's spectrum analyzers, live from your microphone or system audio
Exec=$PWD/build/blockparty
Icon=blockparty
Categories=AudioVideo;Audio;
DESKTOP
echo "Built $PWD/build/blockparty and added Blockparty to the app menu."
