#ifndef MOCK_TERMIOS_H
#define MOCK_TERMIOS_H
#include <conio.h>
#define ICANON 0x0002
#define ECHO   0x0008
#define TCSANOW 0
#define STDIN_FILENO 0
typedef unsigned int tcflag_t;
struct termios {
    tcflag_t c_lflag;
};
static inline int tcgetattr(int fd, struct termios *t) {
    (void)fd;
    t->c_lflag = ICANON | ECHO;
    return 0;
}
static inline int tcsetattr(int fd, int optional_actions, const struct termios *t) {
    (void)fd;
    (void)optional_actions;
    (void)t;
    return 0;
}
#endif /*MOCK_TERMIOS_H*/