#!/bin/bash
set -eu
if [[ $APP == wecom ]]; then exec bash scripts/wecom.sh; fi
cd pnt
mkdir results
session() {
    local name=$1 limit=$2 kernel=$3
    shift 3
    : >input
    rm -f screen.bmp
    POCKETNT_INPUT="$PWD/input" timeout -k 5 "$limit" "$kernel" --root rootfs --log "$PWD/$name.log" -v "$@" </dev/null >"$name.console" 2>&1 &
    pid=$!
    for ((t=5;t<=limit;t+=5)); do
        sleep 5
        echo 'd 0' >>input
        if [[ -s screen.bmp && ( $t == 15 || $t == 45 || $t == 90 ) ]]; then cp screen.bmp "results/$name-$t.bmp"; fi
        if [[ $name == after && $t == 30 ]]; then
            printf 'm 805 393 1\nm 805 393 0\n' >>input
        fi
        if [[ $name == edit && $t == 35 ]]; then
            printf 'k 17 1\nk 35 1\nk 35 0\nk 17 0\nt CloudEdit667\n' >>input
            sleep 1
            printf 'k 17 1\nk 83 1\nk 83 0\nk 17 0\n' >>input
        fi
        if [[ $name == sheet && $t == 25 ]]; then
            printf 'k 39 1\nk 39 0\nk 39 1\nk 39 0\nt Test667\nk 13 1\nk 13 0\n' >>input
            sleep 1
            printf 'k 17 1\nk 83 1\nk 83 0\nk 17 0\n' >>input
        fi
        if [[ $name == sheet && $t == 40 ]]; then
            printf 'm 834 429 1\nm 834 429 0\n' >>input
        fi
        kill -0 "$pid" 2>/dev/null || break
    done
    wait "$pid" || echo "exit $?"
    if test -s screen.bmp; then cp screen.bmp "results/$name-end.bmp"; fi
    grep -aEi '\[(tree|reserve|extend|exception|crash|hard error)\]|as child|kccsdk|ksomisc|InstallHelper|unhandled' "$name.log" | cut -c1-320 | tail -12000 >"results/$name.txt"
    tail -15 "results/$name.txt"
    find rootfs -iname wps.exe -o -iname wpscloudsvr.exe -o -iname ksomisc.exe -o -iname wpscenter.exe
}
if echo '075d048873855bf2f7dba0cd5741e79e12fde633854c76a1b212a5d2f550b828  ../wps.exe' | sha256sum -c; then
    mv ../wps.exe rootfs/setupwps.exe
    session setup 115 ./pocketnt 'C:\setupwps.exe' /S
    exe=$(find rootfs -iname wps.exe -print -quit)
    if test -n "$exe"; then
        path=$(echo "$exe" | sed 's|^rootfs|C:|;s|/|\\|g')
        session writer 50 ./pocketnt "$path"
        echo '{\rtf1\ansi PocketNT667}' >rootfs/sample.rtf
        session edit 55 ./pocketnt "$path" 'C:\sample.rtf'
        if grep -aq CloudEdit667 rootfs/sample.rtf; then echo saved >results/edit-status; else echo unconfirmed >results/edit-status; fi
        session reopen 35 ./pocketnt "$path" 'C:\sample.rtf'
        et=$(find rootfs -iname et.exe -print -quit)
        if test -n "$et"; then
            echo 'PocketNT,667' >rootfs/sample.csv
            et=$(echo "$et" | sed 's|^rootfs|C:|;s|/|\\|g')
            session sheet 55 ./pocketnt "$et" 'C:\sample.csv'
            if grep -aq Test667 rootfs/sample.csv; then echo saved >results/sheet-status; else echo unconfirmed >results/sheet-status; fi
            session sheetagain 35 ./pocketnt "$et" 'C:\sample.csv'
        fi
    fi
fi
