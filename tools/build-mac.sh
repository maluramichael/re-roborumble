#!/bin/sh
# Builds the engine natively on macOS with clang and SDL2 (docs/macos.md): brew install cmake sdl2
#   sh tools/build-mac.sh               builds into .local/build-mac, the programs land in .local/bin-mac
#   sh tools/build-mac.sh -t [name]     then runs the tests, hidden and silent: those with `name` in their name, or all,
#                                       several at a time (what each printed: .local/build-mac/tests/<case>.log)
# Game data: ROBORUMBLE_GAME_DIR, else .local/game of the main work tree, else ~/Games/roborumble (the folder that holds
# PAK and PAK2). Without it the cases that need it are skipped.
# ANVIL_DIR=<path> takes a local checkout of anvil instead of the tag in CMakeLists.txt.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
bin="$root/.local/bin-mac"
cmake -S "$root" -B "$root/.local/build-mac" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$bin" \
  ${ANVIL_DIR:+"-DFETCHCONTENT_SOURCE_DIR_ANVIL=$ANVIL_DIR"}
nice -n 10 cmake --build "$root/.local/build-mac" --parallel 6
[ "${1:-}" = "-t" ] || exit 0
game=${ROBORUMBLE_GAME_DIR:-}
if [ -z "$game" ]; then
  game="$(dirname "$(git -C "$root" rev-parse --path-format=absolute --git-common-dir)")/.local/game"
  [ -f "$game/PAK/BKG.PAK" ] || game="$HOME/Games/roborumble"
fi
cd "$root"
export ROBORUMBLE_BACKGROUND=1 ROBORUMBLE_TEST_TIMEOUT_S="${ROBORUMBLE_TEST_TIMEOUT_S:-900}"
export TEST="$bin/roborumble_test" GAME="$game" LOGS="$root/.local/build-mac/tests"
if [ -n "${2:-}" ]; then exec nice -n 10 "$TEST" "$GAME" "$2" < /dev/null; fi
mkdir -p "$LOGS"
rm -f "$LOGS"/*.log
[ -f "$GAME/PAK/BKG.PAK" ] || echo "no game data: the cases that need it are skipped"
# A process per case, so the cases must not share files. The ones only Windows has are not in the program.
cases=$(grep -hE '^RE_TEST(_DATA|_NEEDS)?\(' tests/*.cpp | sed 's/^[A-Z_]*(\([a-z0-9_]*\).*/\1/' | grep -vxE "gfx_renderers_match|app_internal_menu_teleports|display_alt_enter_switches_and_stays_out_of_the_game")
if printf '%s\n' "$cases" | nice -n 10 xargs -P 8 -n 1 sh -c 'log="$LOGS/$0.log"
    "$TEST" "$GAME" "$0" > "$log" 2>&1 < /dev/null && exit 0
    echo "FAILED $0"; grep -E "^FAIL" "$log" || tail -n 5 "$log"; exit 1'; then
  echo "all tests passed: $(printf '%s\n' "$cases" | wc -l | tr -d ' ') cases, $(cat "$LOGS"/*.log | grep -c '^== .*)$' || true) skipped"
else
  exit 1
fi
