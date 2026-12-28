#!/bin/bash
# Compila una copia del proyecto en un directorio temporal y corre los casos de cases.sh en paralelo.
# Cada caso tiene su propio namespace, con /dev/shm y PIDs privados: no se pisan entre sí ni con una
# partida en curso, y lo que quede vivo muere con el caso.
#
# Uso: tests/run.sh [caso ...]      (sin argumentos corre todos)

ROOT=$(cd "$(dirname "$0")/.." && pwd)
ALL=$(sed -n 's/^test_\([a-z_]*\)().*/\1/p' "$ROOT/tests/cases.sh")
CASES=${*:-$ALL}

for c in $CASES; do
    if ! grep -qx "$c" <<<"$ALL"; then
        printf 'Caso desconocido: %s\nCasos disponibles:\n%s\n' "$c" "$ALL" >&2
        exit 2
    fi
done

if ! unshare -rmpf --mount-proc true 2>/dev/null; then
    echo "Error: no se pueden crear namespaces. Correr como root o en un contenedor con --privileged." >&2
    exit 2
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cp -r "$ROOT/src" "$ROOT/inc" "$ROOT/Makefile" "$ROOT/tests/cases.sh" "$ROOT/tests/shim.c" "$ROOT/tests/ai_board.c" "$WORK"
cd "$WORK" || exit 2

# zeroed/: las variables sin inicializar valen 0, para que su uso sea detectable (gcc 12 o posterior).
mkdir zeroed && cp -r src inc Makefile zeroed
ZERO_FLAG=-ftrivial-auto-var-init=zero
if gcc $ZERO_FLAG -E -x c /dev/null >/dev/null 2>&1; then
    make -C zeroed master CFLAGS="-std=gnu99 -Iinc $ZERO_FLAG" >zeroed.log 2>&1 &
fi
gcc -shared -fPIC -o shim.so shim.c -ldl &
if ! make >build.log 2>&1; then
    cat build.log >&2
    exit 1
fi
wait
grep -i 'warning' build.log

for c in $CASES; do
    unshare -rmpf --mount-proc bash cases.sh "$c" >"result.$c" 2>&1 && touch "ok.$c" &
done
wait

passed=0
total=0
for c in $CASES; do
    total=$((total + 1))
    cat "result.$c"
    if [ -e "ok.$c" ]; then
        passed=$((passed + 1))
    fi
done

echo "$passed de $total casos pasaron."
[ "$passed" -eq "$total" ]
