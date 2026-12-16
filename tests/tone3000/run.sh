#!/bin/sh
# Tests the TONE3000 link on Linux, without the internet (needs curl and Python with Pillow):  sh tests/tone3000/run.sh
set -e
cd "$(dirname "$0")"
PORT=${PORT:-8791}
OUT=../../build/tone3000-test; rm -rf "$OUT"; mkdir -p "$OUT/data" "$OUT/home"
${CXX:-c++} -std=c++17 -O1 -g -Wall $TEST_FLAGS -DT3K_TESTING "-DT3K_SITE=\"http://127.0.0.1:$PORT\"" link-test.cpp ../../plugins/bass-prism/T3KLink.cpp -o "$OUT/link-test" -pthread
python3 fake-tone3000.py "$PORT" & SERVER=$!
trap 'kill $SERVER' EXIT
sleep 1
OUT="$(cd "$OUT" && pwd)"
HOME="$OUT/home" XDG_DATA_HOME="$OUT/data" NO_PROXY=127.0.0.1 no_proxy=127.0.0.1 PATH="$(pwd)/fake-browser:$PATH" "$OUT/link-test"
