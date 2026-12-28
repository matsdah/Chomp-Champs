/*
** shim.c -> biblioteca para LD_PRELOAD que vuelve deterministas fallas difíciles de provocar.
**   FORK_FAIL_AT=n   falla el n-ésimo fork del proceso.
**   FORK_SLEEP_MS=n  demora al padre n ms después de cada fork.
**   Además avisa por stderr si se cierra el fd 0, señal de que cleanup usó datos sin inicializar.
*/
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>

pid_t fork(void){
    static int calls = 0;
    const char *failAt = getenv("FORK_FAIL_AT");
    const char *sleepMs = getenv("FORK_SLEEP_MS");

    calls++;

    if((failAt != NULL) && (atoi(failAt) == calls)){
        errno = EAGAIN;
        return -1;
    }

    pid_t (*realFork)(void) = dlsym(RTLD_NEXT, "fork");
    pid_t pid = realFork();

    if((pid > 0) && (sleepMs != NULL)){
        usleep((useconds_t)atoi(sleepMs) * 1000);
    }

    return pid;
}

int close(int fd){
    int (*realClose)(int) = dlsym(RTLD_NEXT, "close");

    if(fd == 0){
        (void)!write(STDERR_FILENO, "SHIM: close(0)\n", 15);
    }

    return realClose(fd);
}
