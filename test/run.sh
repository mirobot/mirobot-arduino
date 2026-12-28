#!/bin/sh
# Builds the firmware for this computer and runs it against a simulated robot. Needs g++
# chars are unsigned on the ESP8266, so they are here as well
set -e
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
g++ -std=c++17 -O1 -fpermissive -w -funsigned-char -DESP8266 -include test/mocks/prelude.h -Itest/mocks -Isrc \
  test/movement_test.cpp src/Mirobot.cpp src/lib/ShiftStepper.cpp -o "$out/test"
g++ -std=c++17 -O1 -fpermissive -w -funsigned-char -DESP8266 -include test/mocks/prelude.h -Itest/mocks -Isrc \
  test/drawing_store_test.cpp src/lib/DrawingStore.cpp src/lib/WebCache.cpp -o "$out/drawings"
g++ -std=c++17 -O1 -w -DAVR -Itest/avr test/hotstepper_test.cpp src/lib/HotStepper.cpp -o "$out/hotstepper"
"$out/test"
"$out/drawings"
"$out/hotstepper"
