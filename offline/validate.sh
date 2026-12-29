#!/bin/sh
# Run from offline/ in the unpacked source with ffmpeg on PATH.
set -eu
d=$(mktemp -d)
port=$(cd ../r11/port && pwd)
av=$port/libavc
gcc -Os -fsanitize=address,alignment -fno-sanitize-recover=all -fno-pie -no-pie -I"$av/common" -I"$av/common/riscv" -I"$av/decoder" -I"$port" -I"$port/native/include" "$av"/common/*.c "$av"/decoder/*.c "$av"/decoder/riscv/ih264d_function_selector.c "$port/native/src/h264.c" runhost.c -lpthread -lm -o "$d/decoder"
"$d/decoder"
python3 stress.py "$d/decoder"

