#include "entrada.h"

#if defined(_WIN32)
#  include <conio.h>
#  include <windows.h>
#else
#  include <sys/select.h>
#  include <termios.h>
#  include <unistd.h>
#endif

#if defined(_WIN32)
static HANDLE s_entrada = INVALID_HANDLE_VALUE;
static DWORD  s_modo_original = 0;
static int    s_modo_guardado = 0;
#else
static struct termios s_original;
static int            s_activa = 0;

/* 1 si hay un byte disponible en stdin dentro de `ms` milisegundos. */
static int hay_byte(int ms)
{
    fd_set conjunto;
    struct timeval espera;

    FD_ZERO(&conjunto);
    FD_SET(STDIN_FILENO, &conjunto);
    espera.tv_sec = 0;
    espera.tv_usec = ms * 1000;
    return select(STDIN_FILENO + 1, &conjunto, NULL, NULL, &espera) > 0;
}

static int leer_byte(unsigned char *c)
{
    return read(STDIN_FILENO, c, 1) == 1;
}
#endif

static void tecla_limpia(Tecla *t)
{
    t->tipo = TECLA_NINGUNA;
    t->caracter = 0;
}

static void mapear_ascii(int c, Tecla *t)
{
    tecla_limpia(t);

    switch (c) {
    case 3:   t->tipo = TECLA_CTRL_C;    return;
    case 8:
    case 127: t->tipo = TECLA_BACKSPACE; return;
    case 9:   t->tipo = TECLA_TAB;       return;
    case 10:
    case 13:  t->tipo = TECLA_ENTER;     return;
    case 27:  t->tipo = TECLA_ESC;       return;
    default:
        break;
    }

    if (c >= 32 && c < 127) {
        t->tipo = TECLA_CARACTER;
        t->caracter = c;
    } else if (c >= 128) {
        t->tipo = TECLA_CARACTER;
        t->caracter = c;
    }
}

#if defined(_WIN32)
static void mapear_scan(int codigo, Tecla *t)
{
    tecla_limpia(t);

    switch (codigo) {
    case 59: t->tipo = TECLA_F1;        break;
    case 71: t->tipo = TECLA_INICIO;    break;
    case 72: t->tipo = TECLA_ARRIBA;    break;
    case 73: t->tipo = TECLA_REPAG;     break;
    case 75: t->tipo = TECLA_IZQUIERDA; break;
    case 77: t->tipo = TECLA_DERECHA;   break;
    case 79: t->tipo = TECLA_FIN;       break;
    case 80: t->tipo = TECLA_ABAJO;     break;
    case 81: t->tipo = TECLA_AVPAG;     break;
    case 83: t->tipo = TECLA_SUPR;      break;
    default: break;
    }
}
#endif

int entrada_iniciar(void)
{
#if defined(_WIN32)
    s_entrada = GetStdHandle(STD_INPUT_HANDLE);
    s_modo_guardado = 0;

    if (s_entrada != INVALID_HANDLE_VALUE) {
        DWORD modo = 0;

        if (GetConsoleMode(s_entrada, &modo)) {
            s_modo_original = modo;
            s_modo_guardado = 1;
            /* Ctrl+C como tecla 3 y sin eco ni modo linea: la lectura la
             * hace _getch(). */
            modo &= ~(DWORD)(ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT |
                             ENABLE_ECHO_INPUT);
            SetConsoleMode(s_entrada, modo);
        }
    }
#else
    if (tcgetattr(STDIN_FILENO, &s_original) == 0) {
        struct termios crudo = s_original;

        crudo.c_lflag &= ~(tcflag_t)(ICANON | ECHO | ISIG);
        crudo.c_cc[VMIN] = 1;
        crudo.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &crudo) == 0) {
            s_activa = 1;
        }
    }
#endif
    return 0;
}

void entrada_restaurar(void)
{
#if defined(_WIN32)
    if (s_modo_guardado && s_entrada != INVALID_HANDLE_VALUE) {
        SetConsoleMode(s_entrada, s_modo_original);
    }
    s_modo_guardado = 0;
    s_entrada = INVALID_HANDLE_VALUE;
#else
    if (s_activa) {
        tcsetattr(STDIN_FILENO, TCSANOW, &s_original);
    }
    s_activa = 0;
#endif
}

Tecla entrada_leer(void)
{
    Tecla t;

    tecla_limpia(&t);

#if defined(_WIN32)
    {
        int c = _getch();

        if (c < 0) {
            t.tipo = TECLA_CTRL_C; /* fin de entrada (stdin cerrado) */
        } else if (c == 0 || c == 0xE0) {
            int c2 = _getch();

            mapear_scan(c2, &t);
        } else {
            mapear_ascii(c, &t);
        }
    }
#else
    {
        unsigned char c;

        if (!leer_byte(&c)) {
            t.tipo = TECLA_CTRL_C; /* EOF */
            return t;
        }

        if (c == 0x1B) {
            if (!hay_byte(40)) {
                t.tipo = TECLA_ESC;
                return t;
            }

            {
                unsigned char a;

                if (!leer_byte(&a)) {
                    t.tipo = TECLA_ESC;
                    return t;
                }

                if (a == '[' || a == 'O') {
                    unsigned char b;

                    if (leer_byte(&b)) {
                        switch (b) {
                        case 'A': t.tipo = TECLA_ARRIBA;    break;
                        case 'B': t.tipo = TECLA_ABAJO;     break;
                        case 'C': t.tipo = TECLA_DERECHA;   break;
                        case 'D': t.tipo = TECLA_IZQUIERDA; break;
                        case 'H': t.tipo = TECLA_INICIO;    break;
                        case 'F': t.tipo = TECLA_FIN;       break;
                        case 'P': t.tipo = TECLA_F1;        break;
                        case '3':
                        case '5':
                        case '6': {
                            unsigned char tilde;

                            if (leer_byte(&tilde) && tilde == '~') {
                                if (b == '3') {
                                    t.tipo = TECLA_SUPR;
                                } else if (b == '5') {
                                    t.tipo = TECLA_REPAG;
                                } else {
                                    t.tipo = TECLA_AVPAG;
                                }
                            }
                            break;
                        }
                        default:
                            break;
                        }
                    }
                }
            }
        } else {
            mapear_ascii(c, &t);
        }
    }
#endif

    return t;
}
