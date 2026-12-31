#!/usr/bin/env bash
# All input targets an isolated X display. Never type into a running desktop.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d -p "$PWD/build")
trap 'rm -r -- "$work"' EXIT
export TMP_FIXTURE="$work"
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache"
export QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 LC_ALL=C.UTF-8
unset WAYLAND_DISPLAY
mkdir -p "$work/sample" "$work/config/Bloodfile"
touch "$work/sample/zeta.txt"
sleep .05
touch "$work/sample/alpha.txt"
if [[ -n "${BF_TEST_MODEL:-}" ]]; then
    printf '[General]\nmode=1\nserver=%s\ngguf=%s\n' "$BF_TEST_SERVER" "$BF_TEST_MODEL" > "$work/config/Bloodfile/Bloodfile.conf"
fi
xvfb-run -a -s '-screen 0 1320x890x24 -dpi 96' bash -eu <<'CHECK'
work="$TMP_FIXTURE"
build/bloodfile "$work/sample" >build/ui-test.log 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
window() {
    timeout 25 xdotool search --all --onlyvisible --pid "$pid" --sync --name "$1" | head -1
}
main=$(window 'sample — Bloodfile')
test -n "$main"
focus(){ xdotool windowfocus "$main"; }
focus; sleep .4
xdotool key ctrl+l
xdotool type --delay 1 "$work"
xdotool key Return
sleep .25
xdotool getwindowname "$main" | grep -F "$(basename "$work")"
xdotool key alt+Left
sleep .2
xdotool getwindowname "$main" | grep -F "sample"
xdotool key ctrl+t ctrl+2 ctrl+1 ctrl+w ctrl+h ctrl+h
sleep .4
focus
xdotool key ctrl+k
xdotool type --delay 1 'rename the files in this folder to include an integer suffix numbering them by creation date'
xdotool key Return
review=$(window 'Review changes')
xdotool windowfocus "$review" key Escape
sleep .2
test -f "$work/sample/zeta.txt"
focus
xdotool key ctrl+k Return
confirm() {
    local dialog
    dialog=$(window 'Review changes')
    test -n "$dialog"
    sleep .2
    xdotool windowfocus "$dialog"
    xdotool mousemove --window "$dialog" 655 445 click 1
    sleep .5
}
confirm
test -f "$work/sample/zeta_1.txt" && test -f "$work/sample/alpha_2.txt" || exit 1
focus
xdotool key ctrl+z
confirm
test -f "$work/sample/zeta.txt"
test -f "$work/sample/alpha.txt"
focus
xdotool key ctrl+w
wait "$pid"
echo 'Desktop navigation, tabs, preview, cancel, apply and undo passed'
CHECK
