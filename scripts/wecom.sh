#!/bin/bash
set -eu
cd pnt
mkdir results
run() {
    local name=$1 limit=$2
    shift 2
    rm -f screen.bmp
    : >input
    POCKETNT_INPUT="$PWD/input" timeout -k 5 "$limit" ./pocketnt --root rootfs --log "$PWD/$name.log" -v "$@" </dev/null >"$name.console" 2>&1 &
    pid=$!
    for ((t=5;t<=limit;t+=5)); do
        sleep 5
        echo 'd 0' >>input
        if test -s screen.bmp; then
            if [[ $name == explorer ]]; then
                cp screen.bmp results/explorer.bmp
            elif python3 ../scripts/check-screen.py "$name"; then
                echo "$name $t QR present" >>results/status
            fi
        fi
        kill -0 "$pid" 2>/dev/null || break
    done
    wait "$pid" || echo "exit $?"
    grep -aE '\[tree\]|\[exception\]|\[crash\]|hard error|InstallHelper|WXWork.exe as child|unhandled' "$name.log" | cut -c1-190 | sed -E 's/https?:[^ ]*/[URL]/g' | tail -1200 >"results/$name.txt"
}
run explorer 25 'C:\Windows\explorer.exe' 'C:\Windows'
mv ../wecom.exe rootfs/WeCom_5.0.13.6005.exe
run setup 155 'C:\WeCom_5.0.13.6005.exe' /S
exe=$(find rootfs -iname wxwork.exe -print -quit)
if test -n "$exe"; then
    echo "installed $exe" >>results/status
    path=$(echo "$exe" | sed 's|^rootfs|C:|;s|/|\\|g')
    run login 90 "$path"
fi
cat results/status || true
test -n "$exe" && grep -q 'QR present' results/status || exit 1
