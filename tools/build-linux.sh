#!/bin/sh
# Build the Qt app on Linux against the Qt 6.8.3 in ~/build/blockparty-tools
# (installed there with aqtinstall, no root needed), and add it to the app menu.
set -eu
cd "$(dirname "$0")/.."
TOOLS="$HOME/build/blockparty-tools"
PATH="$TOOLS/venv/bin:$PATH"
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$TOOLS/Qt/6.8.3/gcc_64"
cmake --build build -j32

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
Comment=Clementine's spectrum analyzer, live from your microphone or system audio
Exec=$PWD/build/blockparty
Icon=blockparty
Categories=AudioVideo;Audio;
DESKTOP
echo "Built $PWD/build/blockparty and added Blockparty to the app menu."
