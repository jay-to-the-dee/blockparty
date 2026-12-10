#!/bin/sh
# Make "what's playing" selectable as an input on Linux (PipeWire).
#
# Chrome leaves PulseAudio/PipeWire "Monitor of ..." sources out of its input
# list, so this creates an ordinary input called "System audio" that carries
# whatever the default output is playing. Pick it in Mic Analyzer's Input list.
# Runs until you press Ctrl-C (or kill it); nothing is changed permanently.
exec pw-loopback \
  --capture-props='stream.capture.sink=true node.name=system-audio-capture node.description="System audio capture"' \
  --playback-props='media.class=Audio/Source node.name=system-audio node.description="System audio"'
