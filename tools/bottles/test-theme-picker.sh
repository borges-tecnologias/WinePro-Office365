#!/bin/bash
# Checks that the theme button is glued to the program window: the window is
# moved and resized on a private X server and, with the picker frozen, the
# button must stay in the same corner.
# Usage: test-theme-picker.sh WINE PICKER.exe [SCREENSHOT_DIR]
set -u
WINE="$1" PICKER="$2" SHOTS="${3:-}"
T="$(mktemp -d "${TMPDIR:-/tmp}/picker-test.XXXXXX")"
export WINEPREFIX="$T/pfx" WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml="
unset WAYLAND_DISPLAY
exec 3>"$T/display"
Xvfb -displayfd 3 -screen 0 1280x900x24 >/dev/null 2>&1 & XV=$!
until [ -s "$T/display" ]; do sleep 0.1; done
DISPLAY=":$(cat "$T/display")"; export DISPLAY
PID=
cleanup() {
    [ -n "$PID" ] && kill -CONT "$PID" 2>/dev/null
    "$(dirname "$WINE")/wineserver" -k 2>/dev/null || "$(dirname "$WINE")/server/wineserver" -k 2>/dev/null
    kill "$XV"; rm -rf "$T"
}
trap cleanup EXIT

shot() { [ -z "$SHOTS" ] || scrot -o "$SHOTS/$1.png"; }
# Distance from the button to the top right corner of the program
geometry() {
    xwininfo -id "$1" | awk '/Absolute upper-left X/ {x=$NF} /Absolute upper-left Y/ {y=$NF}
                             /Width:/ {w=$NF} END {print x + w, y}'
}
gap() {
    local bx by ax ay
    read -r bx by < <(geometry "$BTN"); read -r ax ay < <(geometry "$APP")
    echo "$((ax - bx)),$((by - ay))"
}
fail=0
check() { if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "FAIL: $1 (got $2, expected $3)"; fail=1; fi; }

"$WINE" wineboot -i >/dev/null 2>&1
"$WINE" notepad >/dev/null 2>&1 &
APP="$(timeout 60 xdotool search --sync --onlyvisible --class notepad | head -n1)"
"$WINE" "$PICKER" >"$T/out" 2>/dev/null &
for _ in $(seq 100); do
    BTN="$(xdotool search --name '^WineThemeButton$' 2>/dev/null | head -n1)"
    [ -n "$BTN" ] && break; sleep 0.2
done
[ -n "$BTN" ] || { echo "FAIL: no button"; exit 1; }
sleep 2; shot 1-start
START="$(gap)"
PID="$(pgrep -n -f "$(basename "$PICKER")")"
kill -STOP "$PID"
xdotool windowmove "$APP" 200 150; sleep 0.3
check "follows a move" "$(gap)" "$START"
xdotool windowsize "$APP" 700 500; sleep 0.5
check "follows a resize" "$(gap)" "$START"
kill -CONT "$PID"; sleep 1; shot 2-moved
exit $fail
