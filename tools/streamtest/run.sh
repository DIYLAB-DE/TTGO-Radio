#!/bin/sh
# Builds the PC test if it is missing or out of date and runs it: run.sh URL [seconds] [volume] [wav]
cd "$(dirname "$0")" || exit 1
H=../../managed_components/chmorgan__esp-libhelix-mp3/libhelix-mp3
if [ ! -d "$H" ]; then
  echo "Der MP3-Dekoder fehlt. Er wird beim ersten Bauen der Firmware geladen: tools/idf.sh build" >&2
  exit 1
fi
mkdir -p out
if [ ! -x out/streamtest ] || [ ../../main/stream.c -nt out/streamtest ] || [ ../../main/decoder.c -nt out/streamtest ] || [ ../../main/board.h -nt out/streamtest ] || [ streamtest.c -nt out/streamtest ]; then
  gcc -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize=shift -I../../main -I$H/pub -I$H/real \
      -D_ASSEMBLY_H -include host_assembly.h -Wno-unused-but-set-variable -Wno-unused-parameter \
      -Wno-sign-compare -Wno-implicit-fallthrough -Wno-missing-field-initializers \
      -o out/streamtest streamtest.c ../../main/stream.c ../../main/decoder.c $H/*.c $H/real/*.c -lm || exit 1
fi
exec ./out/streamtest "$@"
