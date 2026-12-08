#include "tui.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "entrada.h"
#include "pantallas.h"
#include "util.h"

/* --- Texto UTF-8 --------------------------------------------------------- */

int tui_utf8_len(const char *texto)
{
    int n = 0;

    if (texto == NULL) {
        return 0;
    }
    while (*texto != '\0') {
        if (((unsigned char)*texto & 0xC0) != 0x80) {
            n++;
        }
        texto++;
    }
    return n;
}

static size_t longitud_utf8(unsigned char c)
{
    if ((c & 0xE0) == 0xC0) {
        return 2;
    }
    if ((c & 0xF0) == 0xE0) {
        return 3;
    }
    if ((c & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}

static void escribir_cps(const char *texto, int maximo)
{
    const char *p = texto;
    int cps = 0;

    while (*p != '\0' && cps < maximo) {
        size_t len = longitud_utf8((unsigned char)*p);

        if (len > strlen(p)) {
            len = strlen(p);
        }
        consola_escribir_bytes(p, len);
        p += len;
        cps++;
    }
}

static void copiar_cps(const char *texto, int maximo, char *salida,
                       size_t capacidad)
{
    size_t j = 0;
    int cps = 0;

    while (texto[j] != '\0' && cps < maximo) {
        size_t len = longitud_utf8((unsigned char)texto[j]);

        if (len > strlen(texto + j)) {
            len = strlen(texto + j);
        }
        if (j + len + 1 > capacidad) {
            break;
        }
        memcpy(salida + j, texto + j, len);
        j += len;
        cps++;
    }
    salida[j] = '\0';
}

static const char *puntos_suspensivos(int *ancho)
{
    if (consola_es_ascii()) {
        *ancho = 3;
        return "...";
    }
    *ancho = 1;
    return "\xE2\x80\xA6"; /* U+2026 */
}

void tui_recortar(const char *texto, int columnas, char *salida,
                  size_t capacidad)
{
    int largo;
    int ancho_puntos;
    const char *puntos;
    size_t usado;

    if (salida == NULL || capacidad == 0) {
        return;
    }
    salida[0] = '\0';
    if (texto == NULL || columnas <= 0) {
        return;
    }

    largo = tui_utf8_len(texto);
    if (largo <= columnas) {
        bib_strlcpy(salida, texto, capacidad);
        return;
    }

    puntos = puntos_suspensivos(&ancho_puntos);
    if (columnas <= ancho_puntos) {
        copiar_cps(texto, columnas, salida, capacidad);
        return;
    }

    copiar_cps(texto, columnas - ancho_puntos, salida, capacidad);
    usado = strlen(salida);
    if (usado + strlen(puntos) < capacidad) {
        memcpy(salida + usado, puntos, strlen(puntos) + 1);
    }
}

static void escribir_espacios(int n)
{
    const int bloque = 64;

    while (n > 0) {
        int trozo = (n < bloque) ? n : bloque;

        consola_espacios(trozo);
        n -= trozo;
    }
}

void tui_texto(int fila, int col, const char *texto, int columnas,
               TuiAlineacion alineacion, ConsolaEstilo estilo)
{
    int largo;
    int ancho_puntos;
    const char *puntos;

    if (columnas <= 0) {
        return;
    }
    if (texto == NULL) {
        texto = "";
    }

    consola_mover(fila, col);
    consola_estilo(estilo);

    largo = tui_utf8_len(texto);
    if (largo > columnas) {
        puntos = puntos_suspensivos(&ancho_puntos);
        if (columnas > ancho_puntos) {
            escribir_cps(texto, columnas - ancho_puntos);
            consola_escribir(puntos);
        } else {
            escribir_cps(texto, columnas);
        }
    } else {
        int relleno = columnas - largo;
        int izquierda = 0;
        int derecha = 0;

        if (alineacion == TUI_CENTRO) {
            izquierda = relleno / 2;
            derecha = relleno - izquierda;
        } else if (alineacion == TUI_DER) {
            izquierda = relleno;
        } else {
            derecha = relleno;
        }
        escribir_espacios(izquierda);
        consola_escribir(texto);
        escribir_espacios(derecha);
    }

    consola_estilo_reset();
}

void tui_repetir(int fila, int col, int veces, const char *texto)
{
    int i;

    if (texto == NULL || veces <= 0) {
        return;
    }
    consola_mover(fila, col);
    for (i = 0; i < veces; i++) {
        consola_escribir(texto);
    }
}

/* --- Geometria ----------------------------------------------------------- */

void tui_layout_calcular(int ancho, int alto, TuiLayout *l)
{
    if (l == NULL) {
        return;
    }

    l->ancho = ancho;
    l->alto = alto;
    l->menu_ancho = (ancho >= TUI_MENU_UMBRAL) ? TUI_MENU_ANCHO_GRANDE
                                                : TUI_MENU_ANCHO;
    l->divisor_col = 2 + l->menu_ancho;
    l->derecho_col = l->divisor_col + 1;
    l->derecho_ancho = ancho - l->derecho_col;
    l->area_col = l->derecho_col + 1;
    l->area_ancho = l->derecho_ancho - 2;
    l->cuerpo_inicio = 4;
    l->cuerpo_fin = alto - 2;
    l->filas_tabla = l->cuerpo_fin - 7;
    if (l->filas_tabla < 1) {
        l->filas_tabla = 1;
    }
}

int tui_tamano_valido(const TuiLayout *l)
{
    return l != NULL && l->ancho >= TUI_ANCHO_MIN && l->alto >= TUI_ALTO_MIN;
}

/* --- Marco y barra de estado -------------------------------------------- */

static void imprimir_centrado(const char *texto, int ancho)
{
    int largo = tui_utf8_len(texto);

    if (largo > ancho) {
        escribir_cps(texto, ancho);
        return;
    }

    {
        int izquierda = (ancho - largo) / 2;
        int derecha = ancho - largo - izquierda;

        escribir_espacios(izquierda);
        consola_escribir(texto);
        escribir_espacios(derecha);
    }
}

void tui_marco(const TuiLayout *l, const char *titulo)
{
    int ascii;
    const char *hz;
    const char *vt;
    const char *tl;
    const char *tr;
    const char *bl;
    const char *br;
    const char *su;
    const char *un;
    const char *sd;
    const char *bu;
    int r;

    if (l == NULL) {
        return;
    }

    ascii = consola_es_ascii();
    hz = ascii ? "-" : "\xE2\x95\x90"; /* ═ */
    vt = ascii ? "|" : "\xE2\x95\x91"; /* ║ */
    tl = ascii ? "+" : "\xE2\x95\x94"; /* ╔ */
    tr = ascii ? "+" : "\xE2\x95\x97"; /* ╗ */
    bl = ascii ? "+" : "\xE2\x95\x9A"; /* ╚ */
    br = ascii ? "+" : "\xE2\x95\x9D"; /* ╝ */
    su = ascii ? "+" : "\xE2\x95\xA0"; /* ╠ */
    un = ascii ? "+" : "\xE2\x95\xA6"; /* ╦ */
    sd = ascii ? "+" : "\xE2\x95\xA3"; /* ╣ */
    bu = ascii ? "+" : "\xE2\x95\xA9"; /* ╩ */

    /* La composicion parte de un buffer limpio en cada fotograma; el volcado
     * diferencial de consola_presentar() evita parpadeos y residuos. */
    consola_mover(1, 1);
    consola_escribir(tl);
    tui_repetir(1, 2, l->ancho - 2, hz);
    consola_escribir(tr);

    consola_mover(2, 1);
    consola_escribir(vt);
    consola_mover(2, 2);
    consola_estilo(CONSOLA_NEGRITA);
    consola_estilo(CONSOLA_CIAN);
    imprimir_centrado((titulo != NULL) ? titulo : "", l->ancho - 2);
    consola_estilo_reset();
    consola_mover(2, l->ancho);
    consola_escribir(vt);

    consola_mover(3, 1);
    consola_escribir(su);
    tui_repetir(3, 2, l->menu_ancho, hz);
    consola_escribir(un);
    tui_repetir(3, l->divisor_col + 1, l->derecho_ancho, hz);
    consola_escribir(sd);

    for (r = l->cuerpo_inicio; r <= l->cuerpo_fin; r++) {
        consola_mover(r, 1);
        consola_escribir(vt);
        consola_mover(r, l->divisor_col);
        consola_escribir(vt);
        consola_mover(r, l->ancho);
        consola_escribir(vt);
    }

    consola_mover(l->alto - 1, 1);
    consola_escribir(bl);
    tui_repetir(l->alto - 1, 2, l->menu_ancho, hz);
    consola_escribir(bu);
    tui_repetir(l->alto - 1, l->divisor_col + 1, l->derecho_ancho, hz);
    consola_escribir(br);
}

void tui_barra_estado(const App *app, const TuiLayout *l)
{
    static const char sufijo[] =
        " | Presione [H] para Ayuda | Salir [ESC]";
    const char *estado;
    char recortado[BIB_MENSAJE_MAX];
    char linea[512];
    int disponible;
    int prefijo = 9; /* " Estado: " */
    ConsolaEstilo estilo = CONSOLA_NORMAL;

    if (l == NULL) {
        return;
    }

    estado = (app != NULL && app->mensaje[0] != '\0') ? app->mensaje
                                                      : "Activo";
    disponible = l->ancho - prefijo - tui_utf8_len(sufijo);
    if (disponible < 1) {
        disponible = 1;
    }

    tui_recortar(estado, disponible, recortado, sizeof recortado);
    snprintf(linea, sizeof linea, " Estado: %s%s", recortado, sufijo);

    if (strncmp(estado, "Error:", 6) == 0) {
        estilo = CONSOLA_ROJO;
    } else if (app != NULL && app->solo_lectura) {
        estilo = CONSOLA_AMARILLO;
    }

    tui_texto(l->alto, 1, linea, l->ancho, TUI_IZQ, estilo);
}

/* --- Entrada y despacho -------------------------------------------------- */

int tui_leer_tecla(void)
{
    Tecla t = entrada_leer();

    switch (t.tipo) {
    case TECLA_ARRIBA:     return TUI_TECLA_ARRIBA;
    case TECLA_ABAJO:      return TUI_TECLA_ABAJO;
    case TECLA_IZQUIERDA:  return TUI_TECLA_IZQUIERDA;
    case TECLA_DERECHA:    return TUI_TECLA_DERECHA;
    case TECLA_ENTER:      return TUI_TECLA_ENTER;
    case TECLA_ESC:        return TUI_TECLA_ESC;
    case TECLA_TAB:        return TUI_TECLA_TAB;
    case TECLA_BACKSPACE:  return TUI_TECLA_BACKSPACE;
    case TECLA_SUPR:       return TUI_TECLA_SUPR;
    case TECLA_INICIO:     return TUI_TECLA_INICIO;
    case TECLA_FIN:        return TUI_TECLA_FIN;
    case TECLA_REPAG:      return TUI_TECLA_REPAG;
    case TECLA_AVPAG:      return TUI_TECLA_AVPAG;
    case TECLA_F1:         return TUI_TECLA_F1;
    case TECLA_CTRL_C:     return TUI_TECLA_CTRL_C;
    case TECLA_CARACTER:
        if (t.caracter >= 'A' && t.caracter <= 'Z') {
            return tolower(t.caracter);
        }
        return t.caracter;
    default:               return TUI_TECLA_NINGUNA;
    }
}

int tui_iniciar(void)
{
    consola_limpiar();
    consola_cursor(0);
    return 0;
}

void tui_restaurar(void)
{
    consola_limpiar();
    consola_cursor(1);
}

void tui_presentar(void)
{
    consola_presentar();
}

void tui_dibujar(App *app)
{
    TuiLayout l;
    int ancho = 80;
    int alto = 24;

    if (app == NULL) {
        return;
    }

    consola_tamano(&ancho, &alto);
    app->terminal_ancho = ancho;
    app->terminal_alto = alto;
    tui_layout_calcular(ancho, alto, &l);

    consola_pantalla_ajustar(ancho, alto);
    consola_pantalla_limpiar();

    if (!tui_tamano_valido(&l)) {
        pantalla_aviso(app, ancho, alto);
        return;
    }

    if (app->vista_actual == VISTA_PRINCIPAL) {
        pantalla_principal(app);
    } else {
        pantalla_lista(app, app->vista_actual);
    }
}
