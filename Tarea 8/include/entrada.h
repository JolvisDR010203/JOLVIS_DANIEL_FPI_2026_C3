#ifndef BIB_ENTRADA_H
#define BIB_ENTRADA_H

/* Entrada de teclado en modo consola.
 *
 * Windows: _getch() sin eco; las flechas llegan como prefijo 0x00/0xE0.
 * POSIX: termios en modo no canonico y lectura de secuencias ANSI.
 *
 * Las letras imprimibles se devuelven en minuscula para simplificar el
 * despacho de atajos ([N]uevo, [E]ditar, ...).
 */

typedef enum {
    TECLA_NINGUNA = 0,
    TECLA_ARRIBA,
    TECLA_ABAJO,
    TECLA_IZQUIERDA,
    TECLA_DERECHA,
    TECLA_ENTER,
    TECLA_ESC,
    TECLA_TAB,
    TECLA_BACKSPACE,
    TECLA_SUPR,
    TECLA_INICIO,
    TECLA_FIN,
    TECLA_REPAG,
    TECLA_AVPAG,
    TECLA_F1,
    TECLA_CTRL_C,
    TECLA_CARACTER
} TipoTecla;

typedef struct {
    TipoTecla tipo;
    int       caracter; /* solo para TECLA_CARACTER */
} Tecla;

/* Prepara la consola para lectura tecla a tecla. Devuelve 0. */
int entrada_iniciar(void);

/* Restaura el modo original de la consola. Idempotente. */
void entrada_restaurar(void);

/* Espera una tecla y la devuelve. Bloqueante. */
Tecla entrada_leer(void);

#endif /* BIB_ENTRADA_H */
