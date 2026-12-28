#!/bin/bash
# Compila compare.c en un directorio temporal y enfrenta a las IAs.
#
# Uso: tests/compare.sh [partidas]      (500 por defecto)
# AI_FLAGS agrega opciones de compilación a las IAs, para probar otros parámetros sin editarlas:
#      AI_FLAGS=-DSEARCH_DEPTH=5 tests/compare.sh

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
FLAGS="-O2 -Wall -Wextra -std=gnu99 -I$ROOT/inc"

for ai in Random Greedy Lookahead Astar Territorial; do
    gcc $FLAGS $AI_FLAGS -DchooseMove=choose$ai -c -o "$WORK/$ai.o" "$ROOT/src/ai/${ai,,}.c" || touch "$WORK/failed" &
done
wait
[ -e "$WORK/failed" ] && exit 1

libs=()
for lib in aiCatalog directions searchWindow gameLogic shmCommon shmState shmSync viewRender; do
    libs+=("$ROOT/src/libs/$lib.c")
done
gcc $FLAGS -o "$WORK/compare" "$ROOT/tests/compare.c" "${libs[@]}" "$WORK"/*.o -pthread -lrt || exit 1

"$WORK/compare" "$@"
