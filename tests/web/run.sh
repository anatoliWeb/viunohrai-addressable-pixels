#!/bin/sh
# Собирает gt_host из текущей прошивки во временную папку и запускает оба браузерных теста (Linux или WSL).
set -e
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
g++ -std=c++17 -O1 -pthread tests/host_server.cpp -o "$build/gt_host"
status=0
for test in ui_test ui_cycle03_test; do
  GT_SHOT="${GT_SHOTS:-/tmp/gt-shots}/main.png" node "tests/web/$test.mjs" "$build/gt_host" || status=1
done
exit $status
