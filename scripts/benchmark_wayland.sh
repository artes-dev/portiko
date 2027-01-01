#!/usr/bin/env bash
# Run a matched pair of rendering tests on a private 1680 × 1050 KWin output.
set -euo pipefail
if (( ! $# )); then
    echo "Usage: $0 command [arguments...]" >&2
    exit 2
fi
root=$(mktemp -d)
export HOME=$root XDG_CONFIG_HOME=$root/config XDG_RUNTIME_DIR=$root/run
export XDG_DATA_HOME=$root/data XDG_CACHE_HOME=$root/cache XDG_STATE_HOME=$root/state
export QT_QPA_PLATFORM=wayland WAYLAND_DISPLAY=portiko-bench-$$ QT_FORCE_STDERR_LOGGING=1
mkdir -p "$XDG_CONFIG_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
unset DISPLAY SESSION_MANAGER QT_QUICK_CONTROLS_STYLE
ulimit -c 0
kwin_wayland --virtual --no-lockscreen --no-global-shortcuts --width 1680 --height 1050 \
    --socket "$WAYLAND_DISPLAY" >"$root/kwin.log" 2>&1 &
kwin=$!
cleanup() {
    kill -TERM "$kwin" 2>/dev/null || true
    wait "$kwin" 2>/dev/null || true
    rm -r -- "$root"
}
trap cleanup EXIT
for i in {1..170}; do
    if [[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]]; then
        export DBUS_SESSION_BUS_ADDRESS=disabled
        "$@"
        exit 0
    fi
    kill -0 "$kwin" 2>/dev/null || break
    sleep .05
done
cat "$root/kwin.log" >&2
exit 1
