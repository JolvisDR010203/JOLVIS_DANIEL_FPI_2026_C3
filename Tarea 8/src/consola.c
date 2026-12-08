#include "consola.h"

#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#  include <windows.h>
#else
#  include <sys/ioctl.h>
#  include <unistd.h>
#endif

/* --- Pantalla virtual ---------------------------------------------------- */

/* Cada celda guarda un punto de codigo UTF-8 (hasta 4 bytes + '\0') y su
 * estilo. El dibujo se compone en s_buf y consola_presentar() compara con
 * s_prev para enviar unicamente los cambios. Asi no hace falta borrar la
 * pantalla completa en cada tecla (sin parpadeo) y los modales no dejan
 * residuos al cerrarse. */
#define CELDA_BYTES 5

/* Mascara de estilo por celda: color en los bits bajos y atributos
 * acumulables (negrita/inverso), igual que las secuencias ANSI. */
#define ESTILO_COLOR_MASK 0x07
#define ESTILO_NEGRITA    0x08
#define ESTILO_INVERSO    0x10

typedef struct {
    char          bytes[CELDA_BYTES];
    unsigned char estilo;
} Celda;

static int s_ascii = 0;
static int s_vt = 0;      /* el terminal interpreta secuencias ANSI */
static int s_color = 0;   /* se pueden emitir secuencias de color */
static int s_iniciada = 0;

static Celda *s_buf = NULL;   /* fotograma en composicion */
static Celda *s_prev = NULL;  /* ultimo fotograma presentado */
static int s_buf_ancho = 0;
static int s_buf_alto = 0;
static int s_forzar = 1;      /* repintar todo (arranque o redimension) */

static int s_cur_fila = 1;    /* cursor logico de composicion */
static int s_cur_col = 1;
static unsigned char s_estilo = 0;

static int s_cursor_visible = 1;
static int s_cursor_aplicado = -1;

static int s_sal_fila = 0;    /* cursor fisico del terminal (0 = desconocido) */
static int s_sal_col = 0;
static unsigned char s_sal_estilo = 0;

static void celda_espacio(Celda *c)
{
    c->bytes[0] = ' ';
    c->bytes[1] = '\0';
    c->estilo = (unsigned char)CONSOLA_NORMAL;
}

static void liberar_pantalla(void)
{
    free(s_buf);
    free(s_prev);
    s_buf = NULL;
    s_prev = NULL;
    s_buf_ancho = 0;
    s_buf_alto = 0;
    s_forzar = 1;
    s_cur_fila = 1;
    s_cur_col = 1;
    s_estilo = 0;
    s_sal_fila = 0;
    s_sal_col = 0;
    s_sal_estilo = 0;
}

static size_t largo_utf8(const unsigned char *p)
{
    size_t n;
    size_t i;

    if ((p[0] & 0xE0) == 0xC0) {
        n = 2;
    } else if ((p[0] & 0xF0) == 0xE0) {
        n = 3;
    } else if ((p[0] & 0xF8) == 0xF0) {
        n = 4;
    } else {
        return 1;
    }

    for (i = 1; i < n; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            return 1;
        }
    }
    return n;
}

static void poner_cp(const char *texto, size_t largo)
{
    size_t indice;

    if (s_buf == NULL || s_cur_fila < 1 || s_cur_col < 1 ||
        s_cur_fila > s_buf_alto || s_cur_col > s_buf_ancho) {
        s_cur_col++;
        return;
    }

    if (largo > CELDA_BYTES - 1) {
        largo = CELDA_BYTES - 1;
    }

    indice = (size_t)(s_cur_fila - 1) * (size_t)s_buf_ancho +
             (size_t)(s_cur_col - 1);
    memcpy(s_buf[indice].bytes, texto, largo);
    s_buf[indice].bytes[largo] = '\0';
    s_buf[indice].estilo = s_estilo;
    s_cur_col++;
}

void consola_pantalla_ajustar(int ancho, int alto)
{
    Celda *nuevo;
    Celda *previo;
    size_t total;
    size_t i;

    if (ancho < 1) {
        ancho = 1;
    }
    if (alto < 1) {
        alto = 1;
    }
    if (ancho == s_buf_ancho && alto == s_buf_alto) {
        return;
    }

    total = (size_t)ancho * (size_t)alto;
    nuevo = (Celda *)malloc(total * sizeof *nuevo);
    previo = (Celda *)malloc(total * sizeof *previo);
    if (nuevo == NULL || previo == NULL) {
        free(nuevo);
        free(previo);
        return;
    }

    for (i = 0; i < total; i++) {
        celda_espacio(&nuevo[i]);
        memset(&previo[i], 0, sizeof previo[i]);
    }

    free(s_buf);
    free(s_prev);
    s_buf = nuevo;
    s_prev = previo;
    s_buf_ancho = ancho;
    s_buf_alto = alto;
    s_forzar = 1;
    s_sal_fila = 0;
    s_sal_col = 0;
}

void consola_pantalla_limpiar(void)
{
    size_t total;
    size_t i;

    if (s_buf == NULL) {
        return;
    }

    total = (size_t)s_buf_ancho * (size_t)s_buf_alto;
    for (i = 0; i < total; i++) {
        celda_espacio(&s_buf[i]);
    }
    s_cur_fila = 1;
    s_cur_col = 1;
    s_estilo = 0;
}

void consola_escribir(const char *texto)
{
    const unsigned char *p = (const unsigned char *)texto;

    if (p == NULL) {
        return;
    }
    while (*p != '\0') {
        size_t largo = largo_utf8(p);

        poner_cp((const char *)p, largo);
        p += largo;
    }
}

void consola_escribir_bytes(const char *texto, size_t largo)
{
    const unsigned char *p = (const unsigned char *)texto;
    size_t i = 0;

    if (p == NULL) {
        return;
    }
    while (i < largo && p[i] != '\0') {
        size_t n = largo_utf8(p + i);

        if (i + n > largo) {
            n = 1;
        }
        poner_cp((const char *)(p + i), n);
        i += n;
    }
}

void consola_espacios(int n)
{
    static const char espacio[] = " ";

    while (n > 0) {
        poner_cp(espacio, 1);
        n--;
    }
}

static int celda_igual(const Celda *a, const Celda *b)
{
    return a->estilo == b->estilo && strcmp(a->bytes, b->bytes) == 0;
}

static void emitir_estilo(unsigned char estilo)
{
    if (!s_color) {
        return;
    }
    if (estilo == 0) {
        fputs("\x1b[0m", stdout);
        return;
    }
    if ((estilo & ESTILO_NEGRITA) != 0) {
        fputs("\x1b[1m", stdout);
    }
    if ((estilo & ESTILO_INVERSO) != 0) {
        fputs("\x1b[7m", stdout);
    }
    switch (estilo & ESTILO_COLOR_MASK) {
    case 1:  fputs("\x1b[31m", stdout); break;
    case 2:  fputs("\x1b[32m", stdout); break;
    case 3:  fputs("\x1b[33m", stdout); break;
    case 4:  fputs("\x1b[36m", stdout); break;
    case 5:  fputs("\x1b[90m", stdout); break;
    default: break;
    }
}

static void presentar_plano(void)
{
    int r;
    int c;

    if (s_buf == NULL) {
        fflush(stdout);
        return;
    }

    for (r = 0; r < s_buf_alto; r++) {
        for (c = 0; c < s_buf_ancho; c++) {
            fputs(s_buf[(size_t)r * (size_t)s_buf_ancho + (size_t)c].bytes,
                  stdout);
        }
        fputc('\n', stdout);
    }
    fflush(stdout);
    s_forzar = 0;
}

void consola_presentar(void)
{
    int ancho = 0;
    int alto = 0;
    int r;
    int c;

    if (!s_vt) {
        presentar_plano();
        return;
    }

    consola_tamano(&ancho, &alto);
    consola_pantalla_ajustar(ancho, alto);
    if (s_buf == NULL || s_prev == NULL) {
        fflush(stdout);
        return;
    }

    if (ancho > s_buf_ancho) {
        ancho = s_buf_ancho;
    }
    if (alto > s_buf_alto) {
        alto = s_buf_alto;
    }

    for (r = 0; r < alto; r++) {
        for (c = 0; c < ancho; c++) {
            size_t indice = (size_t)r * (size_t)s_buf_ancho + (size_t)c;
            Celda *actual = &s_buf[indice];
            Celda *previo = &s_prev[indice];

            if (!s_forzar && celda_igual(actual, previo)) {
                continue;
            }

            if (s_sal_fila != r + 1 || s_sal_col != c + 1) {
                printf("\x1b[%d;%dH", r + 1, c + 1);
                s_sal_fila = r + 1;
                s_sal_col = c + 1;
            }
            if (s_sal_estilo != actual->estilo) {
                emitir_estilo(actual->estilo);
                s_sal_estilo = actual->estilo;
            }

            fputs(actual->bytes, stdout);
            *previo = *actual;
            s_sal_col = c + 2;
        }
    }

    s_forzar = 0;

    if (s_cur_fila >= 1 && s_cur_fila <= alto &&
        s_cur_col >= 1 && s_cur_col <= ancho &&
        (s_sal_fila != s_cur_fila || s_sal_col != s_cur_col)) {
        printf("\x1b[%d;%dH", s_cur_fila, s_cur_col);
        s_sal_fila = s_cur_fila;
        s_sal_col = s_cur_col;
    }

    if (s_sal_estilo != 0) {
        fputs("\x1b[0m", stdout);
        s_sal_estilo = 0;
    }
    if (s_cursor_aplicado != s_cursor_visible) {
        fputs(s_cursor_visible ? "\x1b[?25h" : "\x1b[?25l", stdout);
        s_cursor_aplicado = s_cursor_visible;
    }
    fflush(stdout);
}

/* --- Inicializacion y utilidades ---------------------------------------- */

int consola_iniciar(const ConsolaOpciones *op)
{
    int sin_color = (op != NULL) ? op->sin_color : 0;

    liberar_pantalla();
    s_cursor_visible = 1;
    s_cursor_aplicado = -1;

    s_ascii = (op != NULL) ? op->ascii : 0;
    s_vt = 0;
    s_color = 0;

#if defined(_WIN32)
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    if (setlocale(LC_ALL, ".UTF8") == NULL) {
        setlocale(LC_ALL, "");
    }

    {
        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD modo = 0;

        if (salida != INVALID_HANDLE_VALUE && GetConsoleMode(salida, &modo)) {
            if (SetConsoleMode(salida, modo | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
                s_vt = 1;
            }
        }
    }
#else
    setlocale(LC_ALL, "");
    s_vt = 1;
#endif

    s_color = (!sin_color && s_vt) ? 1 : 0;
    s_iniciada = 1;
    return 0;
}

void consola_restaurar(void)
{
    if (!s_iniciada) {
        return;
    }

    if (s_vt) {
        fputs("\x1b[0m\x1b[?25h", stdout);
    }
    fflush(stdout);

    liberar_pantalla();
    s_iniciada = 0;
    s_vt = 0;
    s_color = 0;
}

void consola_tamano(int *ancho, int *alto)
{
    int w = 80;
    int h = 24;

#if defined(_WIN32)
    {
        HANDLE salida = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (salida != INVALID_HANDLE_VALUE &&
            GetConsoleScreenBufferInfo(salida, &info)) {
            w = (int)(info.srWindow.Right - info.srWindow.Left + 1);
            h = (int)(info.srWindow.Bottom - info.srWindow.Top + 1);
        }
    }
#else
    {
        struct winsize ws;

        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
            ws.ws_col > 0 && ws.ws_row > 0) {
            w = (int)ws.ws_col;
            h = (int)ws.ws_row;
        }
    }
#endif

    if (w <= 0) {
        w = 80;
    }
    if (h <= 0) {
        h = 24;
    }

    if (ancho != NULL) {
        *ancho = w;
    }
    if (alto != NULL) {
        *alto = h;
    }
}

void consola_limpiar(void)
{
    if (s_vt) {
        fputs("\x1b[2J\x1b[H", stdout);
    }
    fflush(stdout);

    if (s_prev != NULL) {
        memset(s_prev, 0, (size_t)s_buf_ancho * (size_t)s_buf_alto *
                          sizeof *s_prev);
    }
    s_forzar = 1;
    s_sal_fila = 0;
    s_sal_col = 0;
    s_sal_estilo = 0;
}

void consola_mover(int fila, int col)
{
    if (fila < 1) {
        fila = 1;
    }
    if (col < 1) {
        col = 1;
    }
    s_cur_fila = fila;
    s_cur_col = col;
}

void consola_cursor(int visible)
{
    s_cursor_visible = visible ? 1 : 0;
}

void consola_estilo(ConsolaEstilo estilo)
{
    switch (estilo) {
    case CONSOLA_NORMAL:
        s_estilo = 0;
        break;
    case CONSOLA_NEGRITA:
        s_estilo |= ESTILO_NEGRITA;
        break;
    case CONSOLA_INVERSO:
        s_estilo |= ESTILO_INVERSO;
        break;
    case CONSOLA_ROJO:
        s_estilo = (unsigned char)((s_estilo & ~ESTILO_COLOR_MASK) | 1);
        break;
    case CONSOLA_VERDE:
        s_estilo = (unsigned char)((s_estilo & ~ESTILO_COLOR_MASK) | 2);
        break;
    case CONSOLA_AMARILLO:
        s_estilo = (unsigned char)((s_estilo & ~ESTILO_COLOR_MASK) | 3);
        break;
    case CONSOLA_CIAN:
        s_estilo = (unsigned char)((s_estilo & ~ESTILO_COLOR_MASK) | 4);
        break;
    case CONSOLA_GRIS:
        s_estilo = (unsigned char)((s_estilo & ~ESTILO_COLOR_MASK) | 5);
        break;
    default:
        break;
    }
}

void consola_estilo_reset(void)
{
    s_estilo = 0;
}

int consola_es_ascii(void)
{
    return s_ascii;
}

int consola_hay_color(void)
{
    return s_color;
}
