#!/usr/bin/env bash
# Run the Windows desktop checks under Wine, on a private screen and with a private Wine profile.
#
#   cmake --build build-win32 --target all desktop_tests
#   tools/check_desktop.sh [Windows build directory]
#
# Covers the artwork dialog, WinCIM's preferences and offline mail, the Windows builds of the host and
# the command line client, and a WinCIM 2.0.1 desktop that signs on to a server of the check's own and
# exchanges mail with another member. Needs 32-bit Wine and Xvfb. CIS_PICTURES=docs/screenshots takes
# the live pictures there again (needs ImageMagick).
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
build=$(cd "${1:-$here/../build-win32}" && pwd)
for name in cis_server cis_cli wincim test_art_setup test_wincim_preferences test_wincim_mail live_wincim; do
    [[ -f $build/$name.exe ]] || { echo "$name.exe is missing. Build the desktop_tests target first." >&2; exit 2; }
done
[[ -z ${CIS_PICTURES:-} ]] || CIS_PICTURES=$(cd "$CIS_PICTURES" && pwd)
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
# Wine closes its desktop a second after the last window, and a program that starts just then may hang.
in_wine wine live_wincim.exe --hold &
for name in test_art_setup test_wincim_preferences test_wincim_mail; do
    timeout 180 bash -c 'in_wine wine "$0"' "$name.exe"
done

# Two members, and a letter with accents that is still there for a second program
folder=$CIS_CHECK_HOME/host
for member in 70000,1234 70000,1001; do
    echo secret | in_wine wine cis_server.exe --data "$folder" --add-member "$member" $'Ren\xc3\xa9' > /dev/null
done
in_wine wine cis_server.exe --data "$folder" --port 0 > "$CIS_CHECK_HOME/host.txt" &
for _ in {1..100}; do
    port=$(sed -n 's/.*port \([0-9]*\)\..*/\1/p' "$CIS_CHECK_HOME/host.txt")
    [[ -z $port ]] || break
    sleep 0.1
done
[[ -n $port ]] || { echo "cis_server.exe does not listen." >&2; exit 1; }
printf 'send 70000,1234 Gr\xfc\xdfe\nCaf\xe9\n.\nquit\n' |
    timeout 60 bash -c 'in_wine wine cis_cli.exe --port "$0" --user 70000,1001 --pass secret' "$port" > /dev/null
printf 'read 1\nquit\n' |
    timeout 60 bash -c 'in_wine wine cis_cli.exe --port "$0" --user 70000,1234 --pass secret' "$port" > "$CIS_CHECK_HOME/letter.txt"
in_wine wine cis_server.exe --data "$folder" --members > "$CIS_CHECK_HOME/members.txt"
for text in $'From: Ren\xe9 [70000,1001]' $'Subject: Gr\xfc\xdfe' $'Caf\xe9'; do
    LC_ALL=C grep -aqF "$text" "$CIS_CHECK_HOME/letter.txt" || { echo "The letter is not right." >&2; exit 1; }
done
LC_ALL=C grep -aq '70000,1234.*(1 messages)' "$CIS_CHECK_HOME/members.txt" || { echo "The letter was not kept." >&2; exit 1; }
echo "The host and the command line client for Windows work."

if [[ -z ${CIS_PICTURES:-} ]]; then
    timeout 300 bash -c 'in_wine wine live_wincim.exe'
    exit
fi
timeout 300 bash -c 'in_wine wine live_wincim.exe --pictures' | while read -r line; do
    line=${line%$'\r'}
    if [[ $line == shot\ * ]]; then
        import -window root png:- | convert - -trim +repage -background '#246f96' -gravity center -extent 960x640 \
            "$CIS_PICTURES/${line#shot }.png"
    else echo "$line"; fi
done
exit "${PIPESTATUS[0]}"
