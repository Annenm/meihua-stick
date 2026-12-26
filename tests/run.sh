#!/bin/sh
# 电脑端测试：sh run.sh（需要 gcc、node、python + ephem/lunardate）
cd "$(dirname "$0")" || exit 1
GCC=${GCC:-gcc}; PY=${PY:-python}; T=${T:-./build}; mkdir -p "$T"
"$GCC" -O1 -Wall -Wextra -Wno-unused-parameter -finput-charset=UTF-8 -o "$T/test_core.exe" test_core.c ../core/*.c -lm || exit 1
"$PY" -W ignore -X utf8 gen_lunar.py "$T/days.txt" && "$T/test_core.exe" lunar "$T/days.txt" && "$T/test_core.exe" unit &&
"$T/test_core.exe" dump > "$T/dump.txt" && node compare.js < "$T/dump.txt" && node web.js "$T/days.txt" < "$T/dump.txt"
[ $? = 0 ] || exit 1
"$GCC" -O1 -Wall -Wno-unused-parameter -finput-charset=UTF-8 -Imock -I../app/src -Dmain=app_main -c -o "$T/app_main.o" ../app/src/main.c &&
"$GCC" -O1 -Wall -Wno-misleading-indentation -finput-charset=UTF-8 -Imock -I../app/src -o "$T/test_app.exe" test_app.c "$T/app_main.o" ../app/src/led.c ../app/src/acc.c ../app/src/nfc.c ../app/src/store.c ../core/*.c -lm || exit 1
"$GCC" -O1 -w -finput-charset=UTF-8 -Imock -I../app/src -o "$T/test_usb.exe" test_usb.c && "$T/test_usb.exe" || exit 1
"$GCC" -O1 -w -finput-charset=UTF-8 -Imock -I../app/src -o "$T/test_sleep.exe" test_sleep.c && "$T/test_sleep.exe" || exit 1
"$GCC" -O1 -w -finput-charset=UTF-8 -Imock -o "$T/test_iap.exe" test_iap.c && "$T/test_iap.exe" || exit 1
"$GCC" -O1 -w -finput-charset=UTF-8 -Imock -I../app/src -o "$T/test_i2c.exe" test_i2c.c && "$T/test_i2c.exe" || exit 1
node webserial.js || exit 1
rm -f "$T/state.bin"; r=0; # 1–10 前后相接（闪存内容延续）；11 以后各自独立，从同一份状态出发并行跑
for i in 1 2 3 4 5 6 7 8 9 10; do "$T/test_app.exe" $i "$T/state.bin" || r=1; done
for i in 11 12 13 14 15 16 17 18 19 20 21 22 23 24; do cp "$T/state.bin" "$T/s$i.bin"; { "$T/test_app.exe" $i "$T/s$i.bin" > "$T/o$i.txt" && echo ok >> "$T/o$i.txt"; } & done; wait
for i in 11 12 13 14 15 16 17 18 19 20 21 22 23 24; do cat "$T/o$i.txt"; [ "$(tail -n 1 "$T/o$i.txt")" = ok ] || { echo "第 $i 项没有通过"; r=1; }; done
exit $r
