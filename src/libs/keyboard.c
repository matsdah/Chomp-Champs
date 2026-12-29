#include <keyboard.h>
#include <errno.h>
#include <poll.h>
#include <unistd.h>

/*
** keyboard.c -> lectura del teclado tecla por tecla. Lo usan el menú y el jugador humano.
*/

#define ESCAPE 27
#define DELETE 127

/* Una flecha llega como varios bytes seguidos. Pasado este tiempo, se considera un Escape suelto. */
#define ESCAPE_WAIT_MS 50

int enableRawKeys(int fd, struct termios *original){
    if(tcgetattr(fd, original) == -1){
        return -1;
    }

    struct termios raw = *original;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    raw.c_cc[VSUSP] = _POSIX_VDISABLE;      /* Ctrl+Z dejaría la terminal sin cursor ni eco. */

    return tcsetattr(fd, TCSANOW, &raw);
}

/* Lee el próximo byte de una secuencia de escape, o -1 si no llega enseguida. */
static int readSequenceByte(int fd){
    struct pollfd input = {.fd = fd, .events = POLLIN};
    unsigned char byte;

    if((poll(&input, 1, ESCAPE_WAIT_MS) != 1) || (read(fd, &byte, 1) != 1)){
        return -1;
    }

    return byte;
}

static int readEscapeSequence(int fd){
    int byte = readSequenceByte(fd);

    if((byte != '[') && (byte != 'O')){
        return KEY_NONE;
    }

    /* Saltea los parámetros, por ejemplo los de Ctrl+flecha. */
    do{
        byte = readSequenceByte(fd);
    }while(((byte >= '0') && (byte <= '9')) || (byte == ';'));

    switch(byte){
        case 'A': return KEY_UP;
        case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT;
        case 'D': return KEY_LEFT;
        default: return KEY_NONE;
    }
}

int readKey(int fd){
    unsigned char byte;
    ssize_t result = read(fd, &byte, 1);

    if(result == 0){
        return KEY_EOF;
    }

    if(result == -1){
        return (errno == EINTR) ? KEY_NONE : KEY_EOF;
    }

    switch(byte){
        case ESCAPE: return readEscapeSequence(fd);
        case '\r':
        case '\n': return KEY_ENTER;
        case '\b':
        case DELETE: return KEY_BACKSPACE;
        default: return byte;
    }
}
