#!/bin/bash
set -eu
cd "$(dirname "$0")"
for lang in zh-CN en; do
    if [[ $lang == zh-CN ]]; then flag=-DSD_ZH; else flag=-DSD_EN; fi
    mkdir -p build/$lang
    cc -std=gnu11 "$flag" -O1 -pthread -Wall -Wextra -Werror -fsanitize=undefined,address -fno-omit-frame-pointer -no-pie main.c -lm -o build/$lang/host
    (cd build/$lang && timeout 120 ./host > test.log && grep -ao "PASS .*" test.log)
    cc -std=gnu11 "$flag" -O1 -pthread -fsanitize=address,undefined -no-pie test_lite.c -o build/$lang/test_lite
    (cd build/$lang && ./test_lite)
    python3 test_png.py build/$lang
done
