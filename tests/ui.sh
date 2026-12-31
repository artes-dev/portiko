#!/usr/bin/env bash
# All input targets an isolated X display. Never type into a running desktop.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d -p "$PWD/build")
cleanup(){
    if [[ -n "${mock_pid:-}" ]]; then kill "$mock_pid" || true; fi
    rm -r -- "$work"
}
trap cleanup EXIT
export TMP_FIXTURE="$work"
export XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_CACHE_HOME="$work/cache"
export MESA_SHADER_CACHE_DISABLE=true QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 LC_ALL=C.UTF-8
unset WAYLAND_DISPLAY
mkdir -p "$work/sample" "$work/config/Bloodfile"
touch "$work/sample/zeta.txt"
sleep .05
touch "$work/sample/alpha.txt"
if [[ "${BF_TEST_TLS:-}" = 1 ]]; then
    export BLOODFILE_CA_FILE="$work/cert.pem" BLOODFILE_API_KEY=fixture-only
    openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj "/CN=127.0.0.1" -addext 'subjectAltName=IP:127.0.0.1' -keyout "$work/key.pem" -out "$BLOODFILE_CA_FILE" 2>/dev/null
    python3 tests/mock_api.py "$work" &
    mock_pid=$!
    for _ in {1..50}; do test -s "$work/config/Bloodfile/Bloodfile.conf" && break; sleep .1; done
elif [[ -n "${BF_TEST_MODEL:-}" ]]; then
    printf '[General]\nmode=1\nserver=%s\ngguf=%s\n' "$BF_TEST_SERVER" "$BF_TEST_MODEL" > "$work/config/Bloodfile/Bloodfile.conf"
fi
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
xdotool key ctrl+k
xdotool type --delay 1 'rename the files in this folder to include an integer suffix numbering them by creation date'
xdotool key Return
consent(){
    if [[ "${BF_TEST_TLS:-}" = 1 ]]; then
        local dialog
        dialog=$(window "Send prompt")
        test -n "$dialog"
        xdotool windowfocus "$dialog" key Tab Return
    fi
}
consent
review=$(window 'Review changes')
xdotool windowfocus "$review" key Escape
sleep .2
test -f "$work/sample/zeta.txt"
focus
xdotool key ctrl+k Return
consent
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
if [[ "${BF_TEST_TLS:-}" = 1 ]]; then test "$(wc -l < "$work/sent")" -eq 2; fi
echo 'Desktop navigation, tabs, preview, cancel, apply and undo passed'
CHECK
