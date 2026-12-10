#!/usr/bin/env bash
set -eu
cd -- "$(dirname -- "$0")"
mkdir -p bin
extra=()
if [[ "${MINIDB_STATIC:-0}" == 1 ]]; then extra+=(-static); fi
"${CXX:-c++}" "${extra[@]}" -std=c++17 -O2 -Wall -Wextra -Wpedantic src/minidb.cpp src/sql.cpp src/main.cpp -o bin/minidb
printf 'MiniDB built. Try ./bin/minidb demo\n'
