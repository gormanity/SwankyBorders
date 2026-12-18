#!/bin/bash
# Build a disposable server on private ports so the suite can run alongside
# an installed copy of borders without configuring the user's windows.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
server=
cleanup() {
  if [[ -n "$server" ]]; then
    kill "$server" 2>/dev/null || true
    wait "$server" 2>/dev/null || true
  fi
  rm -rf "$work"
}
trap cleanup EXIT
cp -R src makefile tests/live.m "$work/"
cd "$work"
sed -i '' "s/git[.]felix[.]/qa.swanky.$$./g" src/mach.h src/misc/yabai.h
grep -Fq "qa.swanky.$$.borders" src/mach.h
grep -Fq "qa.swanky.$$.jbevent" src/misc/yabai.h
make
clang -fobjc-arc live.m -o SwankyQA -framework Cocoa
./bin/borders whitelist=SwankyQA order=above width=5 inactive_color=0xff00ff00 &
server=$!
sleep 0.5
kill -0 "$server"
./SwankyQA "$server"
kill -0 "$server"
