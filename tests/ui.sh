#!/usr/bin/env bash
# All input targets an isolated X display. Never type into a running desktop.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d -p "$PWD/build")
cleanup(){
    rm -r -- "$work"
}
trap cleanup EXIT
export TMP_FIXTURE="$work"
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache"
export MESA_SHADER_CACHE_DISABLE=true QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 QT_STYLE_OVERRIDE=Fusion LC_ALL=C.UTF-8
unset WAYLAND_DISPLAY
mkdir -p "$work/sample" "$work/config/Bloodfile" "$work/drop/Alpha" "$work/drop/Beta"
printf 'nested\n' >"$work/drop/Beta/child"
printf 'payload\n' >"$work/drop/a file.txt"
touch "$work/sample/zeta.txt"
sleep .05
touch "$work/sample/alpha.txt"
xvfb-run -a -s '-screen 0 1280x1024x24 -dpi 96' bash -euo pipefail <<'CHECK'
work="$TMP_FIXTURE"
"${PORTIKO_TEST_BIN:-build/bloodfile}" "$work/sample" >build/ui-test.log 2>&1 &
pid=$!
trap 'kill "$pid" 2>/dev/null || true' EXIT
window() {
    timeout 25 xdotool search --all --onlyvisible --pid "$pid" --sync --name "$1" | sed -n 1p
}
main=$(window 'sample — Portiko')
test -n "$main"
focus(){ xdotool windowfocus "$main"; }
focus; sleep .4
xdotool key ctrl+shift+e
extensions=$(window '^Extensions( — Portiko)?$')
xdotool windowfocus "$extensions" key Escape
sleep .2
focus
xdotool key ctrl+comma
settings=$(window '^Configure Portiko( — Portiko)?$')
xdotool windowfocus "$settings" key Escape
sleep .2
focus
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
preview() {
    local dialog
    xdotool key ctrl+shift+r
    dialog=$(window '^Batch Rename')
    xdotool windowfocus "$dialog" key alt+b Down alt+p
}
preview
review=$(window 'Review changes')
xdotool windowfocus "$review" key Escape
sleep .2
test -f "$work/sample/zeta.txt"
focus
preview
confirm() {
    local dialog
    dialog=$(window 'Review changes')
    xdotool windowfocus "$dialog" key "$1"
    sleep .5
}
confirm alt+a
test -f "$work/sample/zeta_1.txt" && test -f "$work/sample/alpha_2.txt" || exit 1
focus
xdotool key ctrl+z
confirm alt+r
test -f "$work/sample/zeta.txt"
test -f "$work/sample/alpha.txt"
# Exercise the native X drag, including Qt's selection, MIME data and hit testing.
# With Fusion at 96 dpi the default details rows are 30 px and grid cells 132 px.
focus
xdotool key ctrl+l
xdotool type --delay 1 "$work/drop"
xdotool key Return
sleep .4
drag() {
    xdotool mousemove --window "$main" "$1" "$2" mousedown 1 sleep .1 \
        mousemove --window "$main" "$(($1+20))" "$2" sleep .15
    if [[ -n ${5:-} ]]; then xdotool keydown "$5"; fi
    xdotool mousemove --window "$main" "$(($3+6))" "$(($4+4))" sleep .1 \
        mousemove --window "$main" "$3" "$4" sleep .15 mouseup 1
    if [[ -n ${5:-} ]]; then xdotool keyup "$5"; fi
    sleep .25
}

# A folder dropped on itself or on a file must not start a transfer.
drag 250 107 250 107 ctrl
drag 250 107 250 137 ctrl
test ! -e "$work/drop/Beta/Beta"

# Cancel a drop in Details, then move the file via the menu.
drag 250 137 250 77
xdotool key Escape
sleep .15
test -f "$work/drop/a file.txt"
test ! -e "$work/drop/Alpha/a file.txt"
drag 250 137 250 77 shift
move=$(window '^Move files')
xdotool windowfocus "$move" key Escape
sleep .15
test -f "$work/drop/a file.txt"
test ! -e "$work/drop/Alpha/a file.txt"
focus
drag 250 137 250 77
xdotool key m
sleep .5
test ! -e "$work/drop/a file.txt"
grep -qx payload "$work/drop/Alpha/a file.txt"

# Ctrl-drop a whole folder in Grid, keeping the original intact.
focus
xdotool key ctrl+2
sleep .3
drag 400 100 267 100 ctrl
grep -qx nested "$work/drop/Beta/child"
grep -qx nested "$work/drop/Alpha/Beta/child"
focus
xdotool key ctrl+w
wait "$pid"
echo 'Desktop navigation, tabs, batch rename, undo and file and folder drops passed'
CHECK
