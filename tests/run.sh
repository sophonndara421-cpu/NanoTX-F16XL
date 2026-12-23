#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
base=$PWD
if [ -e ESP32C3-TX/flight.h ]; then cd ESP32C3-TX; fi
app=$(mktemp)
trap 'rm -f "$app"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie -I. -I"$base/tests/host" "$base/tests/verification.cpp" crsf.cpp config.cpp params.cpp elrs.cpp -o "$app"
"$app" "$base/Assets/ELRS Parameters Query Response.txt"
