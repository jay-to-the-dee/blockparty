#!/bin/sh
# Build the Qt app on Linux against the Qt 6.8.3 in ~/build/mic-analyzer-tools
# (installed there with aqtinstall, no root needed), and add it to the app menu.
set -eu
cd "$(dirname "$0")/.."
TOOLS="$HOME/build/mic-analyzer-tools"
PATH="$TOOLS/venv/bin:$PATH"
cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$TOOLS/Qt/6.8.3/gcc_64"
cmake --build build -j32

for size in 32 256; do
  dir="$HOME/.local/share/icons/hicolor/${size}x${size}/apps"
  mkdir -p "$dir"
  cp "icons/mic-analyzer-$size.png" "$dir/mic-analyzer.png"
done
mkdir -p "$HOME/.local/share/applications"
cat > "$HOME/.local/share/applications/mic-analyzer.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Mic Analyzer
Comment=Clementine's spectrum analyzer, live from your microphone or system audio
Exec=$PWD/build/mic-analyzer
Icon=mic-analyzer
Categories=AudioVideo;Audio;
DESKTOP
echo "Built $PWD/build/mic-analyzer and added Mic Analyzer to the app menu."
