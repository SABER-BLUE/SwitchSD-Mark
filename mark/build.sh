#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${DEVKITPRO:?Set DEVKITPRO to the devkitPro installation directory}"
export PATH="$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:/opt/switch-tools/bin:$PATH"
mkdir -p build
for lang in zh-CN en; do
  if [[ $lang == zh-CN ]]; then flag=-DSD_ZH; else flag=-DSD_EN; fi
  out="build/$lang"
  mkdir -p "$out"
aarch64-none-elf-gcc "$flag" -std=gnu11 -D__SWITCH__=1 -I"$DEVKITPRO/libnx/include" -specs="$DEVKITPRO/libnx/switch.specs" \
  -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Werror \
  main.c -L"$DEVKITPRO/libnx/lib" -lnx -lm -o "$out"/mark.elf
aarch64-none-elf-size "$out"/mark.elf
nacptool --create "SwitchSD Mark ($lang)" "saber-blue" "1.4.1" "$out"/mark.nacp
elf2nro "$out"/mark.elf "$out"/SwitchSD-Mark.nro --icon=icon.jpg --nacp="$out"/mark.nacp
aarch64-none-elf-gcc "$flag" -std=gnu11 -D__SWITCH__=1 -DLITE -I"$DEVKITPRO/libnx/include" -specs="$DEVKITPRO/libnx/switch.specs" \
  -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -O2 -ffunction-sections -fdata-sections -Wall -Wextra -Werror \
  main.c -L"$DEVKITPRO/libnx/lib" -lnx -lm -o "$out"/lite.elf
nacptool --create "SwitchSD Mark Lite ($lang)" "saber-blue" "1.4.1" "$out"/lite.nacp
elf2nro "$out"/lite.elf "$out"/SwitchSD-Mark-Lite.nro --icon=icon.jpg --nacp="$out"/lite.nacp
done
python3 verify.py
