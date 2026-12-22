#!/usr/bin/env bash
# Run the Windows desktop checks under Wine, on a private screen and with a private Wine profile.
#
#   cmake --build build-win32 --target all desktop_tests
#   tools/check_desktop.sh [Windows build directory]
#
# Covers the artwork dialog, WinCIM's preferences and offline mail, and a WinCIM 2.0.1 desktop that
# signs on to a server of the check's own and exchanges mail with another member. Needs 32-bit Wine
# and Xvfb. With CIS_PICTURES=DIRECTORY it also saves pictures (needs ImageMagick).
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
build=$(cd "${1:-$here/../build-win32}" && pwd)
for name in wincim test_art_setup test_wincim_preferences test_wincim_mail live_wincim; do
    [[ -f $build/$name.exe ]] || { echo "$name.exe is missing. Build the desktop_tests target first." >&2; exit 2; }
done
if [[ -z ${CIS_CHECK_SCREEN:-} ]]; then
    CIS_CHECK_SCREEN=1 exec xvfb-run -a -s "-screen 0 1024x768x24" "$0" "$build"
fi

CIS_CHECK_HOME=$(mktemp -d)
export CIS_CHECK_HOME
# Wine 9 cannot start with very long environment variables, which some build machines have.
in_wine() {
    env -i PATH="$PATH:/usr/lib/wine" HOME="$CIS_CHECK_HOME" USER=tester LANG=C.UTF-8 DISPLAY="$DISPLAY" \
        XAUTHORITY="${XAUTHORITY:-}" WINEPREFIX="$CIS_CHECK_HOME/wine" WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml=' \
        CIS_PRIVATE_PROFILE=1 "$@"
}
export -f in_wine
finish() {
    status=$?
    in_wine wineserver -k 2>/dev/null || true
    rm -rf "$CIS_CHECK_HOME"
    exit "$status"
}
trap finish EXIT

# No window manager runs here. Without this setting Wine waits two seconds for one at every dialog.
in_wine wine reg add 'HKCU\Software\Wine\X11 Driver' /v Managed /d N /f > /dev/null
cd "$build"
for name in test_art_setup test_wincim_preferences test_wincim_mail; do
    timeout 180 bash -c 'in_wine wine "$0"' "$name.exe"
done
if [[ -z ${CIS_PICTURES:-} ]]; then
    timeout 300 bash -c 'in_wine wine live_wincim.exe'
    exit
fi
timeout 300 bash -c 'in_wine wine live_wincim.exe --pictures' | while read -r line; do
    line=${line%$'\r'}
    if [[ $line == shot\ * ]]; then import -window root "$CIS_PICTURES/${line#shot }.png"; else echo "$line"; fi
done
exit "${PIPESTATUS[0]}"
