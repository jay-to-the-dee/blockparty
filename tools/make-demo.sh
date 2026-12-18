#!/bin/bash
# Records docs/demo.webp: a short clip of each analyzer, in different colour
# themes, driven by <music.wav> through the System audio input (Linux with
# PipeWire). Uses the built build/blockparty and its hidden --record option,
# so no screen is needed. Needs ffmpeg with libwebp.
#   tools/make-demo.sh music.wav
set -euo pipefail
cd "$(dirname "$0")/.."
MUSIC=$(realpath "$1")
T=$(mktemp -d)
trap 'kill $PLAYER 2>/dev/null || true; pkill -x pw-loopback || true; rm -rf "$T"' EXIT
(while true; do pw-play "$MUSIC"; done) & PLAYER=$!
n=0; i=0
while read -r type theme scale; do
  i=$((i + 1)); d=$T/clip$i; mkdir -p "$d/cfg/Blockparty"
  printf '[window]\ntheme=%s\nbarHidden=true\nblockScale=%s\n[Analyzer]\ntype=%s\nframerate=50\n' \
    "$theme" "$scale" "$type" > "$d/cfg/Blockparty/Blockparty.conf"
  XDG_CONFIG_HOME=$d/cfg QT_QPA_PLATFORM=offscreen ./build/blockparty --device system \
    --size 800x240 --record "$d" --frames 55 --after 2500
  pkill -x pw-loopback || true
  mkdir -p "$T/all"
  for k in $(seq 10 54); do cp "$d/$(printf %05d "$k").png" "$T/all/$(printf %05d $n).png"; n=$((n + 1)); done
done <<'CLIPS'
BlockAnalyzer classic 1
GLAnalyzer2 classic 1
BarAnalyzer dark 1
TurbineAnalyzer vfd 1
GLAnalyzer classic 1
BlockAnalyzer synthwave 2
GLAnalyzer3 classic 1
WaveRubberAnalyzer ultraviolet 1
Rainbow::NyanCatAnalyzer classic 1
BlockAnalyzer amber 1
CLIPS
mkdir -p docs
ffmpeg -loglevel error -y -framerate 25 -i "$T/all/%05d.png" -c:v libwebp_anim -lossless 0 \
  -quality 70 -compression_level 6 -loop 0 docs/demo.webp
echo "Made docs/demo.webp ($(du -h docs/demo.webp | cut -f1))"
