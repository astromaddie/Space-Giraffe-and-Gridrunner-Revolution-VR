#!/bin/bash
# Use the full path to this script followed by %command% in Steam.
set -eu
here=$(dirname "$(readlink -f "$0")")
cd "$here"
export SteamAppId=27800 SteamGameId=27800
export WINEDLLOVERRIDES="d3d9=n,b${WINEDLLOVERRIDES:+;$WINEDLLOVERRIDES}"
if command -v pactl >/dev/null && command -v python3 >/dev/null;then
    # Use playback for the game's reactive effects. Leave system defaults alone.
    sink=$(pactl get-default-sink 2>/dev/null || true)
    if [[ -n "$sink" ]];then
        export PULSE_SOURCE="$sink.monitor"
        LD_PRELOAD= python3 "$here/probe-audio.py" "$$" "$PULSE_SOURCE" </dev/null >"$here/audio-probe.log" 2>&1 &
    fi
fi
exec "$@"
