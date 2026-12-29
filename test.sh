set -eu
p=r11/port
gcc -std=gnu99 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -I$p -I$p/native/include test_panel.c $p/native/src/plist.c $p/native/src/io.c $p/native/src/rtsp.c -o test_panel
./test_panel
