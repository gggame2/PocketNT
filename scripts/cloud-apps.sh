#!/bin/bash
set -eu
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
    session setup 150 ./pocketnt 'C:\setupwps.exe' /S
    exe=$(find rootfs -iname wps.exe -print -quit)
    if test -n "$exe"; then
        path=$(echo "$exe" | sed 's|^rootfs|C:|;s|/|\\|g')
        session writer 90 ./pocketnt "$path"
        session writer2 60 ./pocketnt "$path"
    fi
fi
if [[ $(stat -c%s ../wecom.exe) == 659236832 ]]; then
    mv ../wecom.exe rootfs/WeCom_5.0.13.6005.exe
    session before 55 ./pocketnt 'C:\WeCom_5.0.13.6005.exe'
    session after 95 ../fixed/pocketnt 'C:\WeCom_5.0.13.6005.exe'
fi
