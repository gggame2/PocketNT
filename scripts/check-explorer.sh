#!/bin/bash
set -eu
cd pnt
mkdir results
for mode in desktop direct; do
    rm -f screen.bmp
    : >input
    if [[ $mode == desktop ]]; then set -- pntshell.exe; else set -- 'C:\Windows\explorer.exe' 'C:\Windows'; fi
    POCKETNT_INPUT="$PWD/input" timeout -k 5 100 ./pocketnt --root rootfs --log "$PWD/$mode.log" -v "$@" </dev/null >"results/$mode.console" 2>&1 &
    pid=$!
    for ((t=5;t<=90;t+=5)); do
        sleep 5
        if [[ $mode == desktop && $t == 20 ]]; then printf 'k 91 1\nk 69 1\nk 69 0\nk 91 0\n' >>input; fi
        if [[ $mode == desktop && $t == 50 ]]; then printf 'r\texplorer.exe\tC:\\Windows\n' >>input; fi
        if [[ $mode == desktop && $t == 70 ]]; then printf 'r\tpntshell.exe\tshow\tC:\\Windows\\System32\\notepad.exe\n' >>input; fi
        echo 'd 0' >>input
        if [[ -s screen.bmp && $t == @(5|15|40|65|90) ]]; then cp screen.bmp "results/$mode-$t.bmp"; fi
        kill -0 "$pid" 2>/dev/null || break
    done
    wait "$pid" || echo "exit $?"
    grep -aiE 'CabinetWClass|DirectUIHWND|explorer.exe|exception|crash|hard error|SHELLDLL_DefView|UIRibbonWorkPane' "$mode.log" | tail -1200 >"results/$mode.txt"
    tail -150 "$mode.log" >"results/$mode-tail.txt"
done
grep -q CabinetWClass results/desktop.txt && grep -q DirectUIHWND results/desktop.txt || exit 1
