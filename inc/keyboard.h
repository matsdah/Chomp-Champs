#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <termios.h>

/* Teclas especiales. Las demás se representan con su carácter. */
enum {
    KEY_NONE = 256,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_ENTER,
    KEY_BACKSPACE,
    KEY_EOF
};

/* Hace que la terminal fd entregue las teclas de a una y sin eco. En original guarda cómo estaba. */
int enableRawKeys(int fd, struct termios *original);

/* Espera una tecla. Devuelve KEY_NONE si no la reconoce o si la interrumpe una señal. */
int readKey(int fd);

#endif
