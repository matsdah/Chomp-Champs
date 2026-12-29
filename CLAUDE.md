# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

ChompChamps is a multi-process board game in C (gnu99), an Operating Systems assignment (TP1, ITBA). Processes coordinate through POSIX shared memory, unnamed semaphores and pipes. Code comments, error messages and docs are in Spanish; identifiers are in English.

## Build and run

Linux only (`sys/mman.h`, `semaphore.h`, `/dev/shm`): it does not build natively on Windows. The reference environment is the course's Docker image; WSL also works.

```bash
docker run -v "${PWD}:/root" --privileged -ti agodio/itba-so-multiarch:3.1   # then: cd /root
make clean && make      # builds master, vista, menu, jugador, jugador_<ai> and jugador_humano into bin/
make master             # or vista / menu / jugador / jugador_astar...: a single binary

# Interactive menu (needs a terminal)
./bin/menu

# With view
./bin/master -w 15 -h 10 -v ./bin/vista -p ./bin/jugador ./bin/jugador

# Fast, reproducible and headless: best for checking a change
./bin/master -d 1 -s 42 -p ./bin/jugador ./bin/jugador
```

- Each binary has its own source list in the Makefile, so a new `src/libs/*.c` must be added to every binary that uses it.
- `master` creates its shared memory with `O_EXCL`. If a previous run died without cleanup, it fails with "File exists" until you run `rm -f /dev/shm/game_state /dev/shm/game_sync`. For the same reason, only one game can run at a time.

### Tests

```bash
make test                                 # whole suite, ~10 s
make compare                              # tournament between the AIs, in memory
bash tests/run.sh view_hung player_dead   # only these cases
```

There is no linter. `tests/run.sh` builds a copy in a temp dir and runs every case in parallel, each in its own namespace with a private `/dev/shm` and PIDs. That is why cases can run at once despite the fixed shared memory names. It needs root, `--privileged` or unprivileged user namespaces.

- A case is a `test_<name>` function in `tests/cases.sh`; `run.sh` finds it by name.
- Several cases compare against the exact scores of seed 42 (`RESULT_P1`/`RESULT_P2`). A deliberate change to the AI, the board generation or the turn order means updating them.
- The `view_*` cases and `delay_near_timeout` parse the text that the view draws, so changing its layout means updating them.
- `ai_*` cases use `tests/ai_board.c` to run one AI on a hand-drawn board. `menu_*` and `human_*` cases send keys through a pseudoterminal (`script`).
- `tests/compare.c` plays with the real rules from `gameLogic.c` but without processes. `AI_FLAGS=-DSEARCH_DEPTH=5 tests/compare.sh 200` tries other AI parameters without editing them.
- `tests/shim.c` is an `LD_PRELOAD` library that forces `fork` failures and the PID race.

`test_sigint.sh` is an older manual script that the `sigint` case supersedes; it expects the binaries in `/tmp/SO_TP1_bin`.

## Architecture

`master` creates both shared memory segments, then forks and execs `vista` (optional) and the 1 to 9 `jugador` processes, passing each `<width> <height>` as argv. `bin/menu` is a separate front end that execs `master` with ordinary arguments; `master` doesn't know about it. The children need the dimensions to compute the mapping size, because `GameState` ends in a flexible array.

| Segment | Struct | Access |
|---|---|---|
| `/game_state` | `GameState` | `master` read/write; children map it read-only |
| `/game_sync` | `SyncData` | everyone read/write |

Both structs live in `inc/structures.h` and are effectively the ABI between the three binaries.

### Turn cycle (`runMasterLoop` in `gameLogic.c`, `runLoop` in `playerAI.c`)

1. `master` posts `playerSem[i]` for the player whose turn it is (round-robin, skipping players that can't move).
2. The player takes the read lock, copies the state, releases the lock, picks a move on the copy and writes one byte (direction 0-7) to stdout, which is the pipe to `master`.
3. `master` validates and applies the move under the write lock, then calls `notifyView`: posts `printNeeded` and waits for `renderDone`, for at most 1 s. If that times out, the view gets no more renders during the loop, only the final `printNeeded` that tells it to exit.
4. `master` checks for game over, then sleeps for whatever remains of `-d`, counted from the arrival of the move, so there is a pause even after a human who took long.

Since a player's stdout is its move channel, debug output in `jugador` must go to stderr: any byte on stdout is read as a move.

### AIs

Each file in `src/ai/` implements `chooseMove(state, myIndex)` and is linked with the shared player code (`jugador.c`, `playerAI.c`) into its own binary. `greedy.c` is `bin/jugador`; the others are `bin/jugador_<ai>`.

- To add one: the file in `src/ai/`, its name in `AIS` (Makefile), an entry in `AI_CATALOG` (raising `AI_COUNT`), and in `tests/compare.c` (`STRATEGIES`, same order) and `compare.sh`.
- `AI_CATALOG` gives the menu its list and `master` the scoreboard names: `P1 Greedy` when the file name is in it, `Player 1` otherwise. Labels must be ASCII (`printf` pads by bytes) and fit in `NAME_DIM` with the `P1 ` prefix.
- A move has to take well under a second, since `master` may wait only 1 s for it. Boards can be huge, so searches are limited to a window around the player (`searchWindow.h`).
- `AI_COUNT` covers only the AIs; the human is the last entry of `AI_CATALOG` (`HUMAN_INDEX`, `CATALOG_COUNT`).
- AIs must be deterministic for a given board, so that `-s` reproduces a game.

### Human player

`humano.c` is another `chooseMove`, linked as `bin/jugador_humano`. `master` treats it like any player and nothing in shared memory says whose turn it is.

- It reads and draws through `/dev/tty`, because its stdout is the move pipe. Drawing there (`renderTurn`) doesn't clash with `vista`, which has finished its frame before the turn is granted and draws again only after the move.
- The terminal is in raw mode only during its turn, since several humans can share it, and must be restored on every way out. So it ignores SIGINT and, while waiting for a key, polls `isGameOver()` and the pipe; `NO_MOVE` makes `runLoop` exit.
- It never sends an invalid move. `menu` passes `-t 300` when a human plays.

### Locking

Readers-writer lock with writer priority. `masterMutex` is the turnstile that keeps new readers from starving `master`, `stateMutex` protects the state, and `readersCount` is guarded by `readCountMutex`. Readers use `acquireReadLock`/`releaseReadLock` (`shmSync.c`); `master` uses `lockStateForWrite`/`unlockStateForWrite` (`gameLogic.c`), always taking `masterMutex` before `stateMutex`.

### View rendering

`renderFrame` (`viewRender.c`) draws over the previous frame instead of clearing the screen, which would flicker. Every line must therefore end with `END_LINE`, which erases leftovers. `vista` fully buffers stdout, so a frame only reaches the terminal at the `fflush` that ends `renderFrame`; it must happen before `renderDone` is posted.

At the end `vista` prints the board, the score chart and the results on the normal screen. The chart (`scoreChart.c`) comes from samples that `vista` takes on every frame, since shared memory keeps no history; skipped frames are interpolated.

`master` links the same file to print the closing summary: exit statuses always, and the scores only when `vista` didn't exit with 0 (that exit code means it already showed them). It turns colours off when stdout isn't a terminal.

Colours and symbols shared with the menu are in `theme.h`. Stick to single-width characters: emoji widths vary between terminals and misalign the board.

### Board encoding

Cells 1 to 9 are free rewards. A captured cell holds `-(player index)`, so **0 means captured by player 0, not empty**. The free-cell test is `cell > 0`. Access cells with `BOARD_AT(board, width, row, col)`, i.e. y before x.

The direction tables `DX`/`DY` (0 = north, clockwise) live in `directions.c`.

### Termination

- The game ends when no player has a valid move, or when `-t` seconds pass without a *valid* move (`-t 0` disables this).
- A player with no valid moves (`isValid == false`) is skipped in the rotation. Captured cells are never freed, so this is permanent; its process stays blocked on `playerSem` until shutdown.
- `master` waits for a move for the time left of `-t` (at least 1 s, so the current player can always answer). If none arrives, the game ends.
- A player whose pipe closes (crash, bad path) is out: its `pipeFd` becomes -1, it is skipped in the rotation and counts as having no moves. The others keep playing.
- Children that don't exit at shutdown get SIGKILL after a grace period (`waitChildOrKill`). Don't replace it with a blocking `waitpid`.
- Known limitation: the semaphores aren't robust. A child that dies or freezes while holding the read lock blocks `master` in `lockStateForWrite`, where `-t` doesn't apply. Keep that section short: `vista` and the players copy the state, release the lock and only then draw or think, so a blocked terminal or a slow AI can't stall the game.
- On SIGINT, `master` only sets a flag. Blocking calls in the loop therefore have to handle `EINTR` and check `interrupted`, as `semWaitWithInterrupt` does.
- Shutdown sets `gameOver` and posts every `playerSem` so that blocked players wake up, see it and exit; `master` then reaps them and unlinks the shared memory.
