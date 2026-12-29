#!/bin/bash
# Casos de prueba. Los ejecuta run.sh, cada uno como PID 1 de su propio namespace.
# Para agregar uno alcanza con definir una función test_<nombre>.

NAME=$1
OUT="out.$NAME"
MASTER=./bin/master
VIEW=./bin/vista
PLAYER=./bin/jugador
REASONS=()
SKIPPED=

# Resultado de la semilla 42 en 10x10 con 2 jugadores (depende del rand() de glibc).
RESULT_P1='^  ◆ P1 Greedy +41 mov\. +236  ganador$'
RESULT_P2='^  ◆ P2 Greedy +26 mov\. +177$'

fail(){ REASONS+=("$1"); }

# play <límite en segundos> <comando...>: corre una partida y deja RC y ELAPSED (ms).
play(){
    local limit=$1 start
    shift
    start=$(date +%s%N)
    timeout -k 1 "$limit" "$@" >"$OUT" 2>&1 </dev/null
    RC=$?
    ELAPSED=$((($(date +%s%N) - start) / 1000000))
    [ $RC -ge 124 ] && fail "no terminó en ${limit}s"
}

# wait_exit <pid> <segundos>: espera que termine; falla si sigue vivo.
wait_exit(){
    local i
    for ((i = 0; i < $2 * 10; i++)); do
        if ! kill -0 "$1" 2>/dev/null; then
            wait "$1"
            RC=$?
            return 0
        fi
        sleep 0.1
    done
    fail "el master sigue vivo después de ${2}s"
    return 1
}

# pids_of <nombre>: PIDs de los procesos con ese nombre en este namespace.
pids_of(){
    local f
    for f in /proc/[0-9]*/comm; do
        if [ "$(cat "$f" 2>/dev/null)" = "$1" ]; then
            f=${f#/proc/}
            echo "${f%/comm}"
        fi
    done
}

# screen_text <archivo>: texto dibujado, sin secuencias de escape.
screen_text(){ sed 's/\x1b\[[0-9;?]*[A-Za-z]//g; s/\r//g' "$1"; }

valid_moves(){ screen_text "$OUT" | sed -n "s/^  ◆ P$1 [^ ]*  *\([0-9]*\) mov.*/\1/p"; }

# expect <expresión regular> <motivo> [archivo]
expect(){ screen_text "${3:-$OUT}" | grep -qE -- "$1" || fail "$2"; }

# expect_result [archivo]: resultado final de la semilla 42.
expect_result(){
    expect "$RESULT_P1" "cambió el resultado del jugador 1" "$1"
    expect "$RESULT_P2" "cambió el resultado del jugador 2" "$1"
}

expect_exit(){ expect "^  (◆|◇) $1 +pid [0-9]+ +$2\$" "falta en el resumen: $1, $2"; }

# No tienen que quedar memoria compartida ni procesos del juego.
expect_clean(){
    local p
    sleep 0.2
    ls /dev/shm | grep -q '^game_' && fail "quedó memoria compartida"
    for p in $(cat /proc/[0-9]*/comm 2>/dev/null | grep -E '^(master|vista|menu|hang|jugador.*)$' | sort -u); do
        fail "quedó un proceso huérfano: $p"
    done
}

# --- Partidas normales ---

test_normal(){
    play 10 $MASTER -d 1 -s 42 -p $PLAYER $PLAYER
    expect_result
    expect_exit "P1 Greedy" "estado 0"
    expect_exit "P2 Greedy" "estado 0"
    grep -q $'\x1b' "$OUT" && fail "usa colores aunque la salida no sea una terminal"
    expect_clean
}

test_normal_view(){
    play 10 $MASTER -d 1 -s 42 -v $VIEW -p $PLAYER $PLAYER
    expect_result
    expect_exit "Vista" "estado 0"
    [ "$(screen_text "$OUT" | grep -cE "$RESULT_P1")" -eq 1 ] || fail "los resultados aparecen repetidos"
    expect_clean
}

# Con el delay cerca del timeout, el jugador del turno igual tiene que poder responder.
test_delay_near_timeout(){
    local moves
    $MASTER -d 900 -t 1 -s 42 -v $VIEW -p $PLAYER $PLAYER >"$OUT" 2>&1 &
    sleep 5
    kill -INT $!
    wait_exit $! 3
    moves=$(screen_text "$OUT" | grep -o '[0-9]* mov' | tail -2 | awk '{n += $1} END {print n + 0}')
    [ "$moves" -ge 5 ] || fail "terminó antes de tiempo: $moves movimientos"
    expect_clean
}

test_sigint(){
    $MASTER -d 100 -t 60 -v $VIEW -p $PLAYER $PLAYER >"$OUT" 2>&1 &
    sleep 1
    kill -INT $!
    wait_exit $! 3 && [ $RC -ne 0 ] && fail "salió con código $RC"
    expect_clean
}

# --- Vista ---

# record_view: la vista escribe en screen.$NAME en lugar de mezclarse con la salida del master.
record_view(){
    printf '#!/bin/bash\nexec ./bin/vista "$@" >screen.%s\n' "$NAME" >"view.$NAME"
    chmod +x "view.$NAME"
}

# Pantalla final: tablero completo, gráfico y puntajes de mayor a menor con el ganador marcado.
test_view_final_screen(){
    local text=text.$NAME
    record_view
    play 10 $MASTER -d 1 -s 42 -v "./view.$NAME" -p $PLAYER $PLAYER
    screen_text "screen.$NAME" | tail -25 >"$text"
    [ "$(head -10 "$text" | grep -cE '^ ( ([1-9]|•|◆) ){10}$')" -eq 10 ] || fail "el tablero final no tiene 10 filas de 10 celdas"
    [ "$(head -10 "$text" | grep -o '◆' | wc -l)" -eq 2 ] || fail "no hay una cabeza por jugador"
    [ "$(head -10 "$text" | grep -o '•' | wc -l)" -eq 67 ] || fail "los rastros no coinciden con las celdas capturadas"
    sed -n 23p "$text" | grep -qE '^  ◆ P1 Greedy +41 mov\. +236  ganador$' || fail "el ganador no está primero"
    sed -n 24p "$text" | grep -qE '^  ◆ P2 Greedy +26 mov\. +177$' || fail "falta el segundo jugador"
}

# Gráfico de la partida: 8 filas de 40 columnas, entre el tablero y los puntajes.
test_view_score_chart(){
    local text=text.$NAME esc=$'\x1b'
    record_view
    play 10 $MASTER -d 1 -s 42 -v "./view.$NAME" -p $PLAYER $PLAYER
    screen_text "screen.$NAME" | tail -25 >"$text"
    sed -n 12p "$text" | grep -qE '^  Puntaje por jugada$' || fail "falta el título"
    [ "$(sed -n 13,20p "$text" | grep -cE '^ {2}[ 0-9]{6} ( |▀|▄|█){40}$')" -eq 8 ] || fail "el gráfico no tiene 8 filas de 40 columnas"
    sed -n 13p "$text" | grep -qE '^ +236 .*(▀|█)$' || fail "arriba a la derecha no termina el ganador"
    sed -n 20p "$text" | grep -qE '^ +0 (▄|█)' || fail "no arranca en cero"
    sed -n 21p "$text" | grep -qE '^ +0 +67 jugadas$' || fail "no indica las 67 jugadas"
    # El segundo se bloquea con 177 puntos: su línea termina plana, en la tercera fila.
    tail -25 "screen.$NAME" | sed -n 15p | grep -qF "$esc[38;5;108m" || fail "falta la línea del segundo jugador"
    tail -25 "screen.$NAME" | sed -n 13,14p | grep -qF "$esc[38;5;108m" && fail "la línea del segundo jugador sube de más"
}

# En un tablero sin jugadas suficientes no hay nada para graficar.
test_view_chart_no_moves(){
    record_view
    make_hang
    play 10 $MASTER -d 1 -t 1 -s 42 -v "./view.$NAME" -p "$HANG" $PLAYER
    expect '^  ◆ (Player 1|P2 Greedy) +0 mov' "no muestra los puntajes" "screen.$NAME"
    screen_text "screen.$NAME" | grep -q 'Puntaje por jugada' && fail "dibuja un gráfico vacío"
}

# Durante la partida se marca a los bloqueados y se redibuja sin borrar la pantalla, para no parpadear.
test_view_live_frames(){
    local live=live.$NAME esc=$'\x1b'
    record_view
    play 10 $MASTER -d 1 -s 42 -v "./view.$NAME" -p $PLAYER $PLAYER
    sed "s/$esc\[?1049l.*//;/$esc\[?1049l/q" "screen.$NAME" >"$live"
    screen_text "$live" | grep -qE '◆ P2 Greedy +bloqueado +177' || fail "no marca al jugador bloqueado"
    [ "$(grep -oF "$esc[2J" "$live" | wc -l)" -le 1 ] || fail "borra la pantalla en cada cuadro"
    grep -qF "$esc[?25l" "$live" || fail "no oculta el cursor"
    grep -qF "$esc[?25h" "screen.$NAME" || fail "no restaura el cursor"
}

# pause_view [segundos]: detiene la vista en plena partida; sin argumento no la reanuda.
pause_view(){
    local master view
    $MASTER -d 20 -s 42 -v $VIEW -p $PLAYER $PLAYER >"$OUT" 2>&1 &
    master=$!
    sleep 0.5
    view=$(pids_of vista)
    kill -STOP "$view" || fail "no se pudo pausar la vista"
    if [ -n "$1" ]; then
        sleep "$1"
        kill -CONT "$view"
    fi
    wait_exit $master 9
    expect_result
    expect_clean
}

test_view_slow(){ pause_view 2; }

test_view_hung(){ pause_view; }

test_view_bad_path(){
    play 10 $MASTER -d 1 -s 42 -v ./nope -p $PLAYER $PLAYER
    expect_result
    expect_clean
}

# La salida de la vista se bloquea mientras dibuja, como con Ctrl+S en la terminal.
block_view_output(){
    mkfifo "fifo.$NAME"
    printf '#!/bin/bash\nexec ./bin/vista "$@" >fifo.%s\n' "$NAME" >"view.$NAME"
    chmod +x "view.$NAME"
}

test_view_blocked(){
    block_view_output
    sleep 60 <"fifo.$NAME" &
    play 10 $MASTER -d 5 -s 42 -v "./view.$NAME" -p $PLAYER $PLAYER
    expect_result
    expect_exit "Vista" "señal 9"
    expect_clean
}

test_view_blocked_resume(){
    block_view_output
    (sleep 3; cat >"screen.$NAME") <"fifo.$NAME" &
    play 10 $MASTER -d 5 -s 42 -v "./view.$NAME" -p $PLAYER $PLAYER
    expect_result "screen.$NAME"
    expect_exit "Vista" "estado 0"
    expect_clean
}

# --- Jugadores ---

# Jugador que nunca mueve y además ignora SIGTERM.
make_hang(){
    mkdir -p "hang.$NAME"
    HANG="./hang.$NAME/hang"
    printf '#!/bin/bash\ntrap "" TERM\nwhile :; do sleep 1; done\n' >"$HANG"
    chmod +x "$HANG"
}

test_player_hung(){
    make_hang
    play 8 $MASTER -t 2 -d 1 -s 42 -p $PLAYER "$HANG"
    [ $ELAPSED -ge 1900 ] || fail "terminó antes del timeout (${ELAPSED} ms)"
    expect_clean
}

test_player_hung_sigint(){
    make_hang
    $MASTER -t 0 -d 1 -p $PLAYER "$HANG" >"$OUT" 2>&1 &
    sleep 0.5
    kill -INT $!
    wait_exit $! 3
    expect_clean
}

test_player_dead(){
    play 10 $MASTER -d 1 -s 42 -p $PLAYER /bin/true
    expect "^Player 2: pipe cerrado" "no avisa que el jugador 2 quedó fuera"
    [ "$(valid_moves 1)" -gt 10 ] || fail "el jugador 1 no siguió jugando"
    expect_exit "Player 2" "estado 0"
    expect_clean
}

test_player_bad_path(){
    play 10 $MASTER -d 1 -s 42 -t 0 -p ./nope $PLAYER $PLAYER
    [ "$(valid_moves 3)" -gt 10 ] || fail "el jugador 3 no siguió jugando"
    expect_exit "Player 1" "estado 1"
    expect_clean
}

test_all_players_dead(){
    play 5 $MASTER -d 1 -t 0 -p /bin/true /bin/true
    expect_clean
}

# El padre se demora después de cada fork: el jugador arranca antes de que el master siga.
test_pid_race(){
    play 10 env LD_PRELOAD=./shim.so FORK_SLEEP_MS=60 $MASTER -d 1 -s 42 -p $PLAYER $PLAYER
    expect_result
    expect_clean
}

# --- IAs ---

# ai_games <ia> <nombre>: la IA juega bien las reglas y repite la partida con la misma semilla.
ai_games(){
    local ai=./bin/jugador_$1 first
    play 10 $MASTER -w 14 -h 10 -d 1 -s 7 -p $ai $PLAYER $ai
    first=$(grep ' mov\.' "$OUT")
    expect "^  ◆ P1 $2 +[0-9]+ mov\. " "el jugador 1 no figura como $2"
    expect "^  ◆ P3 $2 +[0-9]+ mov\. " "el jugador 3 no figura como $2"
    grep -q ' inv\.' "$OUT" && fail "hizo movimientos inválidos"
    [ "$(grep -c 'estado 0$' "$OUT")" -eq 3 ] || fail "algún jugador no terminó bien"
    play 10 $MASTER -w 14 -h 10 -d 1 -s 7 -p $ai $PLAYER $ai
    [ "$(grep ' mov\.' "$OUT")" = "$first" ] || fail "con la misma semilla cambió el resultado"
    expect_clean
}

# ai_score <ia> <pasos> <fila...>: puntos que junta la IA en un tablero dibujado. Ver ai_board.c.
ai_score(){
    local ai=$1 board="board.$NAME.$1"
    shift
    if [ ! -x "$board" ]; then
        gcc -std=gnu99 -Iinc -o "$board" ai_board.c "obj/ai/$ai.o" obj/libs/{directions,searchWindow,gameLogic,aiCatalog,shmCommon,shmState,shmSync,viewRender}.o -pthread -lrt >>"$OUT" 2>&1
    fi
    "./$board" "$@"
}

test_ai_random(){
    ai_games random Random
    [ "$(ai_score random 50 11111 11A11 11111)" -gt 3 ] || fail "no juega sobre un tablero libre"
}

# A la izquierda hay un 5 y un callejón; a la derecha, un 4 y después varios 9.
test_ai_lookahead(){
    local board=15A49999
    ai_games lookahead Lookahead
    [ "$(ai_score greedy 8 $board)" -eq 6 ] || fail "el tablero no engaña a Greedy"
    [ "$(ai_score lookahead 8 $board)" -eq 40 ] || fail "no evita el callejón"
}

# La zona valiosa está más lejos de lo que ven Greedy y Lookahead.
test_ai_astar(){
    local board=(22222222A111111111199999 '###################99999' '###################99999')
    ai_games astar 'A\*'
    [ "$(ai_score lookahead 20 "${board[@]}")" -eq 16 ] || fail "el tablero no engaña a Lookahead"
    [ "$(ai_score astar 20 "${board[@]}")" -gt 60 ] || fail "no llega a la zona valiosa"
}

# A la izquierda hay dos 9 sin salida; a la derecha, un campo de 3 que disputa un rival.
test_ai_territorial(){
    local board=('99A3333333333' '##33333333333' '##33333333333' '##3333333333B')
    ai_games territorial Territorial
    [ "$(ai_score greedy 20 "${board[@]}")" -eq 18 ] || fail "el tablero no engaña a Greedy"
    [ "$(ai_score territorial 20 "${board[@]}")" -gt 40 ] || fail "se encierra"
}

test_ai_mixed_view(){
    play 15 $MASTER -w 30 -h 14 -d 1 -s 3 -v $VIEW -p ./bin/jugador{,_random,_lookahead,_astar,_territorial,,_random,_lookahead,_astar}
    [ "$(screen_text "$OUT" | grep -c 'estado 0$')" -eq 10 ] || fail "algún proceso no terminó bien"
    screen_text "$OUT" | grep -q ' inv\.' && fail "hubo movimientos inválidos"
    expect_clean
}

# --- Menú ---

UP=$'\x1b[A' DOWN=$'\x1b[B' RIGHT=$'\x1b[C' LEFT=$'\x1b[D' ENTER=$'\r'

# open_tty <comando>: lo corre en una pseudoterminal. Las teclas se le envían con keys.
open_tty(){
    mkfifo "keys.$NAME"
    script -qefc "$1" "$OUT" <"keys.$NAME" >/dev/null 2>&1 &
    TTY_PID=$!
    exec 3>"keys.$NAME"
}

open_menu(){
    open_tty ./bin/menu
    MENU=$TTY_PID
    wait_screen 1 'q salir'
}

keys(){ printf '%s' "$@" >&3; }

# wait_screen <veces> <expresión regular>: espera a que el texto se haya dibujado esa cantidad de veces.
wait_screen(){
    local i
    for ((i = 0; i < 80; i++)); do
        [ "$(screen_text "$OUT" 2>/dev/null | grep -cE -- "$2")" -ge "$1" ] && return
        sleep 0.1
    done
    fail "no apareció: $2"
}

close_menu(){
    keys q
    wait_exit $MENU 3 && [ $RC -ne 0 ] && fail "el menú salió con código $RC"
    exec 3>&-
    [ "$(grep -oF $'\x1b[?1049h' "$OUT" | wc -l)" -eq "$(grep -oF $'\x1b[?1049l' "$OUT" | wc -l)" ] || fail "no restauró la pantalla"
    expect_clean
}

# Juega con los jugadores iniciales y vuelve al menú con las opciones elegidas.
test_menu_play(){
    open_menu
    keys "$DOWN$DOWN$DOWN$DOWN$DOWN$RIGHT$RIGHT" "$DOWN" 42 "$ENTER"
    wait_screen 1 'Semilla 42   R revancha   Enter volver'
    expect '^  ◆ P1 Greedy +[0-9]+ mov' "falta P1 Greedy"
    expect '^  ◆ P2 A\* +[0-9]+ mov' "falta P2 A*"
    expect '^  ◆ P3 Territorial +[0-9]+ mov' "falta P3 Territorial"
    keys "$ENTER"
    sleep 0.5
    screen_text "$OUT" | tail -14 | grep -qE '^  Velocidad +Instantánea' || fail "no conservó la velocidad"
    screen_text "$OUT" | tail -14 | grep -qE '^  Semilla +‹ 42 ›' || fail "no conservó la semilla"
    close_menu
}

# La revancha repite el tablero aunque la semilla sea al azar, y después el menú sigue igual.
test_menu_rematch(){
    local first
    open_menu
    keys "$DOWN$DOWN$DOWN$DOWN$DOWN$RIGHT$RIGHT" "$ENTER"
    wait_screen 1 'Semilla [0-9]+   R revancha'
    first=$(screen_text "$OUT" | grep -E '^  ◆ .* mov\. .*' | tail -3)
    keys r
    wait_screen 2 'Semilla [0-9]+   R revancha'
    [ "$(screen_text "$OUT" | grep -oE 'Semilla [0-9]+   R' | sort -u | wc -l)" -eq 1 ] || fail "cambió la semilla"
    [ "$(screen_text "$OUT" | grep -E '^  ◆ .* mov\. .*' | tail -3)" = "$first" ] || fail "cambió el resultado"
    keys "$ENTER"
    sleep 0.5
    screen_text "$OUT" | tail -8 | grep -qE '^  Semilla +Al azar' || fail "la revancha fijó la semilla del menú"
    close_menu
}

# Cambia la IA de P1, quita a P2 y agrega otro jugador.
test_menu_players(){
    open_menu
    keys "$RIGHT" "$DOWN" x "$DOWN" "$ENTER" "$DOWN$DOWN$DOWN$RIGHT$RIGHT" "$ENTER"
    wait_screen 1 'Semilla [0-9]+   R revancha   Enter volver'
    expect '^  ◆ P1 Lookahead +pid' "no cambió la IA de P1"
    expect '^  ◆ P2 Territorial +pid' "no quitó a P2"
    expect '^  ◆ P3 Random +pid' "no agregó a P3"
    close_menu
}

# Ctrl+C corta la partida pero no el menú.
test_menu_ctrl_c(){
    open_menu
    keys "$ENTER"
    wait_screen 1 '◆ P1 Greedy +[2-9] mov'
    keys $'\x03'
    wait_screen 1 'Semilla [0-9]+   R revancha   Enter volver'
    keys "$ENTER"
    sleep 0.3
    keys $'\x03'
    wait_exit $MENU 3 && [ $RC -ne 130 ] && fail "Ctrl+C en el menú salió con código $RC"
    exec 3>&-
    expect_clean
}

# Con un humano en la partida, el timeout es más largo.
test_menu_human(){
    open_menu
    keys "$LEFT$LEFT"
    wait_screen 1 'P1 +‹ Humano ›'
    keys "$ENTER"
    wait_screen 1 'Tu turno, P1'
    tr '\0' ' ' <"/proc/$(pids_of master)/cmdline" | grep -q -- ' -t 300 ' || fail "no alarga el timeout"
    keys x
    wait_screen 1 '◆ P1 Humano +1 mov'
    wait_screen 2 'Tu turno, P1'
    keys $'\x03'
    wait_screen 1 'Semilla [0-9]+   R revancha   Enter volver'
    keys "$ENTER"
    sleep 0.5
    close_menu
}

test_menu_without_terminal(){
    play 3 ./bin/menu
    [ $RC -eq 1 ] || fail "salió con código $RC"
    expect 'necesita una terminal' "no explica el error"
}

# --- Jugador humano ---

HUMAN=./bin/jugador_humano

# open_human <opciones de master...>: además guarda el modo de la terminal antes y después.
open_human(){
    open_tty "stty -g >tty.before.$NAME; $MASTER $*; stty -g >tty.after.$NAME"
}

close_human(){
    wait_exit $TTY_PID "$1"
    exec 3>&-
    cmp -s "tty.before.$NAME" "tty.after.$NAME" || fail "no restauró el modo de la terminal"
    expect_clean
}

# P1 arranca en la esquina superior izquierda: solo puede ir a la derecha, abajo o en diagonal.
test_human_play(){
    open_human -d 1 -t 60 -s 42 -v $VIEW -p $HUMAN $PLAYER
    wait_screen 1 'Tu turno, P1'
    [ "$(grep -oF $'\x1b[48;5;237m' "$OUT" | wc -l)" -eq 3 ] || fail "no marca las 3 celdas posibles"
    keys w
    wait_screen 1 'no está libre'
    keys C
    wait_screen 1 '◆ P1 Humano +1 mov'
    wait_screen 1 '◆ P2 Greedy +1 mov'
    wait_screen 2 'Tu turno, P1'
    keys "$DOWN"
    wait_screen 1 '◆ P1 Humano +2 mov'
    screen_text "$OUT" | grep -q ' inv\.' && fail "envió un movimiento inválido"
    keys $'\x03'
    close_human 3
    expect_exit "P1 Humano" "estado 0"
}

# Aunque la persona tarde más que el delay, su jugada se ve sola antes de la respuesta.
test_human_pause(){
    open_human -d 1000 -t 60 -s 42 -v $VIEW -p $HUMAN $PLAYER
    wait_screen 1 'Tu turno, P1'
    sleep 1.2
    keys x
    wait_screen 1 '◆ P1 Humano +1 mov'
    sleep 0.4
    screen_text "$OUT" | grep -qE '◆ P2 Greedy +1 mov' && fail "la IA responde sin pausa"
    wait_screen 1 '◆ P2 Greedy +1 mov'
    keys $'\x03'
    close_human 3
}

# Prueba todas las teclas en cada turno hasta que termina la partida.
test_human_full_game(){
    local i
    open_human -d 1 -t 60 -s 42 -v $VIEW -p $HUMAN $PLAYER
    wait_screen 1 'Tu turno, P1'
    for ((i = 0; i < 200; i++)); do
        [ -e "tty.after.$NAME" ] && break
        keys qweadzxc
        sleep 0.05
    done
    close_human 5
    expect '  (ganador|empate)$' "no muestra al ganador"
    expect_exit "P1 Humano" "estado 0"
    screen_text "$OUT" | grep -q ' inv\.' && fail "envió un movimiento inválido"
}

# Dos personas en la misma terminal, por turnos.
test_human_two(){
    open_human -d 1 -t 60 -s 42 -v $VIEW -p $HUMAN $HUMAN
    wait_screen 1 'Tu turno, P1'
    keys x
    wait_screen 1 'Tu turno, P2'
    keys w
    wait_screen 1 '◆ P2 Humano +1 mov'
    wait_screen 2 'Tu turno, P1'
    keys $'\x03'
    close_human 3
}

# Si no responde, la partida termina y el jugador sale solo, sin que haya que matarlo.
test_human_timeout(){
    open_human -d 1 -t 1 -s 42 -v $VIEW -p $HUMAN $PLAYER
    close_human 6
    expect 'P1 Humano: no respondió' "no avisa que se agotó el tiempo"
    expect_exit "P1 Humano" "estado 0"
}

# Si matan al master, no queda leyendo el teclado.
test_human_master_killed(){
    open_human -d 1 -t 60 -s 42 -p $HUMAN $PLAYER
    wait_screen 1 'Tu turno, P1'
    kill -KILL "$(pids_of master)"
    sleep 0.5
    [ -z "$(pids_of jugador_humano)" ] || fail "el jugador sigue vivo"
    wait_exit $TTY_PID 3
    cmp -s "tty.before.$NAME" "tty.after.$NAME" || fail "no restauró el modo de la terminal"
}

# Sin terminal queda fuera y el resto sigue jugando.
test_human_without_terminal(){
    play 10 setsid -w $MASTER -d 1 -s 42 -p $HUMAN $PLAYER
    expect 'necesita una terminal' "no explica el error"
    expect '^P1 Humano: pipe cerrado' "no queda fuera"
    expect '^  ◆ P2 Greedy +[0-9]+ mov.*ganador$' "no terminó la partida"
    expect_clean
}

# --- Errores al crear procesos ---

test_view_fork_fails(){
    if [ ! -x zeroed/bin/master ]; then
        SKIPPED="requiere gcc 12 o posterior"
        return
    fi
    play 5 env LD_PRELOAD=./shim.so FORK_FAIL_AT=1 ./zeroed/bin/master -v $VIEW -p $PLAYER $PLAYER
    [ $RC -eq 1 ] || fail "salió con código $RC"
    grep -qF 'close(0)' "$OUT" && fail "cleanup usó datos sin inicializar"
    expect_clean
}

test_player_fork_fails(){
    play 8 env LD_PRELOAD=./shim.so FORK_FAIL_AT=3 $MASTER -v $VIEW -p $PLAYER $PLAYER
    [ $RC -eq 1 ] || fail "salió con código $RC"
    expect_clean
}

# --- Makefile ---

# expect_builds <cantidad> <motivo>: corre make y cuenta los archivos que recompila.
expect_builds(){
    local n
    n=$(make 2>&1 | tee -a "../$OUT" | grep -c -- ' -c ')
    [ "$n" -eq "$1" ] || fail "$2: recompiló $n archivos en lugar de $1"
}

test_header_dependencies(){
    mkdir headers && cp -r src inc Makefile headers && cd headers || return
    make >/dev/null 2>&1
    expect_builds 0 "sin cambios"
    touch inc/paramsHandler.h
    expect_builds 2 "al cambiar paramsHandler.h"
    cd ..
}

if ! mount -t tmpfs tmpfs /dev/shm; then
    echo "FAIL  $NAME: no se pudo montar un /dev/shm privado"
    exit 1
fi

"test_$NAME"

if [ -n "$SKIPPED" ]; then
    echo "SKIP  $NAME: $SKIPPED"
elif [ ${#REASONS[@]} -eq 0 ]; then
    echo "PASS  $NAME"
else
    echo "FAIL  $NAME"
    printf '        - %s\n' "${REASONS[@]}"
    echo "        últimas líneas de la salida:"
    tail -n 6 "$OUT" 2>/dev/null | cut -c1-160 | sed 's/^/        | /'
    exit 1
fi
