#include "formulario.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_acciones.h"
#include "consola.h"
#include "entrada.h"
#include "tui.h"
#include "util.h"
#include "validacion.h"

/* --- Utilidades UTF-8 ---------------------------------------------------- */

static size_t largo_cp(const char *s)
{
    unsigned char c = (unsigned char)s[0];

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

/* Cantidad de puntos de codigo en los primeros `bytes` bytes. */
static int cps_hasta(const char *s, size_t bytes)
{
    size_t i = 0;
    int n = 0;

    while (i < bytes && s[i] != '\0') {
        size_t len = largo_cp(s + i);

        i += len;
        n++;
    }
    return n;
}

/* Byte donde empieza el punto de codigo `cp`. */
static size_t byte_de_cp(const char *s, int cp)
{
    size_t i = 0;

    while (s[i] != '\0' && cp > 0) {
        i += largo_cp(s + i);
        cp--;
    }
    return i;
}

/* --- Buffers de campo ---------------------------------------------------- */

static int campo_reservar(CampoForm *c, size_t necesidad)
{
    size_t nueva;
    char *p;

    if (necesidad <= c->cap) {
        return 1;
    }

    nueva = (c->cap > 0) ? c->cap : 32;
    while (nueva < necesidad) {
        if (nueva > (size_t)-1 / 2) {
            return 0;
        }
        nueva *= 2;
    }

    p = realloc(c->valor, nueva);
    if (p == NULL) {
        return 0;
    }
    c->valor = p;
    c->cap = nueva;
    return 1;
}

static int campo_insertar(CampoForm *c, int byte)
{
    if (c->len >= BIB_TEXTO_MAX) {
        return 0;
    }
    if (!campo_reservar(c, c->len + 2)) {
        return 0;
    }

    memmove(c->valor + c->cursor + 1, c->valor + c->cursor,
            c->len - c->cursor + 1);
    c->valor[c->cursor] = (char)byte;
    c->cursor++;
    c->len++;
    return 1;
}

static void campo_borrar_antes(CampoForm *c)
{
    if (c->cursor == 0) {
        return;
    }

    {
        size_t desde = c->cursor - 1;

        while (desde > 0 && ((unsigned char)c->valor[desde] & 0xC0) == 0x80) {
            desde--;
        }
        memmove(c->valor + desde, c->valor + c->cursor,
                c->len - c->cursor + 1);
        c->len -= c->cursor - desde;
        c->cursor = desde;
    }
}

static void campo_borrar_en(CampoForm *c)
{
    size_t largo;

    if (c->cursor >= c->len) {
        return;
    }
    largo = largo_cp(c->valor + c->cursor);
    if (c->cursor + largo > c->len) {
        largo = c->len - c->cursor;
    }
    memmove(c->valor + c->cursor, c->valor + c->cursor + largo,
            c->len - c->cursor - largo + 1);
    c->len -= largo;
}

static void campo_izquierda(CampoForm *c)
{
    if (c->cursor == 0) {
        return;
    }
    c->cursor--;
    while (c->cursor > 0 && ((unsigned char)c->valor[c->cursor] & 0xC0) == 0x80) {
        c->cursor--;
    }
}

static void campo_derecha(CampoForm *c)
{
    if (c->cursor >= c->len) {
        return;
    }
    c->cursor += largo_cp(c->valor + c->cursor);
}

/* --- API del formulario -------------------------------------------------- */

void formulario_init(Formulario *f, const char *titulo)
{
    if (f == NULL) {
        return;
    }
    memset(f, 0, sizeof *f);
    f->titulo = titulo;
    f->foco = 0;
}

int formulario_agregar(Formulario *f, const char *etiqueta,
                       const char *valor, int numerico, int solo_lectura)
{
    CampoForm *c;

    if (f == NULL) {
        return ERR_VALIDACION;
    }
    if (f->n >= FORM_MAX_CAMPOS) {
        return ERR_VALIDACION;
    }

    c = &f->campos[f->n];
    memset(c, 0, sizeof *c);
    c->etiqueta = etiqueta;
    c->numerico = numerico;
    c->solo_lectura = solo_lectura;

    if (!campo_reservar(c, 32)) {
        return ERR_MEMORIA;
    }
    c->valor[0] = '\0';
    c->len = 0;
    c->cursor = 0;

    if (valor != NULL) {
        size_t n = strlen(valor);

        if (n > BIB_TEXTO_MAX) {
            n = BIB_TEXTO_MAX;
        }
        if (!campo_reservar(c, n + 1)) {
            free(c->valor);
            memset(c, 0, sizeof *c);
            return ERR_MEMORIA;
        }
        memcpy(c->valor, valor, n);
        c->valor[n] = '\0';
        c->len = n;
        c->cursor = n;
    }

    f->n++;
    return OK;
}

void formulario_liberar(Formulario *f)
{
    int i;

    if (f == NULL) {
        return;
    }
    for (i = 0; i < f->n; i++) {
        free(f->campos[i].valor);
        f->campos[i].valor = NULL;
        f->campos[i].len = 0;
        f->campos[i].cap = 0;
        f->campos[i].cursor = 0;
    }
    f->n = 0;
    f->foco = 0;
    f->error[0] = '\0';
    f->contexto = NULL;
}

const char *formulario_valor(const Formulario *f, int i)
{
    if (f == NULL || i < 0 || i >= f->n || f->campos[i].valor == NULL) {
        return "";
    }
    return f->campos[i].valor;
}

/* --- Dibujo de cajas ----------------------------------------------------- */

typedef struct {
    int fila, col, ancho, alto;
    int campo_fila0;
    int col_etiqueta;
    int col_valor;
    int ancho_valor;
} FormGeo;

static void caja_chars(const char **tl, const char **tr, const char **bl,
                       const char **br, const char **hz, const char **vt)
{
    if (consola_es_ascii()) {
        *tl = "+"; *tr = "+"; *bl = "+"; *br = "+";
        *hz = "-"; *vt = "|";
    } else {
        *tl = "\xE2\x94\x8C"; /* ┌ */
        *tr = "\xE2\x94\x90"; /* ┐ */
        *bl = "\xE2\x94\x94"; /* └ */
        *br = "\xE2\x94\x98"; /* ┘ */
        *hz = "\xE2\x94\x80"; /* ─ */
        *vt = "\xE2\x94\x82"; /* │ */
    }
}

static void dibujar_caja(int fila, int col, int alto, int ancho,
                         const char *titulo)
{
    const char *tl, *tr, *bl, *br, *hz, *vt;
    int r;

    if (alto < 3 || ancho < 4) {
        return;
    }
    caja_chars(&tl, &tr, &bl, &br, &hz, &vt);

    for (r = fila + 1; r < fila + alto - 1; r++) {
        consola_mover(r, col);
        consola_escribir(vt);
        tui_repetir(r, col + 1, ancho - 2, " ");
        consola_mover(r, col + ancho - 1);
        consola_escribir(vt);
    }

    consola_mover(fila, col);
    consola_escribir(tl);
    tui_repetir(fila, col + 1, ancho - 2, hz);
    consola_escribir(tr);

    consola_mover(fila + alto - 1, col);
    consola_escribir(bl);
    tui_repetir(fila + alto - 1, col + 1, ancho - 2, hz);
    consola_escribir(br);

    if (titulo != NULL && titulo[0] != '\0') {
        char recortado[128];
        char con_espacios[132];
        int w;

        tui_recortar(titulo, ancho - 6, recortado, sizeof recortado);
        snprintf(con_espacios, sizeof con_espacios, " %s ", recortado);
        w = tui_utf8_len(con_espacios);
        if (w > ancho - 2) {
            w = ancho - 2;
        }
        consola_mover(fila, col + (ancho - w) / 2);
        consola_estilo(CONSOLA_NEGRITA);
        consola_escribir(con_espacios);
        consola_estilo_reset();
    }
}

/* --- Dibujo del formulario ---------------------------------------------- */

static void geometria_form(const App *app, const Formulario *f, FormGeo *g)
{
    int err = (f->error[0] != '\0') ? 1 : 0;

    g->ancho = app->terminal_ancho - 8;
    if (g->ancho > 64) {
        g->ancho = 64;
    }
    if (g->ancho < 44) {
        g->ancho = app->terminal_ancho - 4;
    }
    if (g->ancho > app->terminal_ancho - 2) {
        g->ancho = app->terminal_ancho - 2;
    }

    g->alto = f->n + 5 + err;
    g->fila = (app->terminal_alto - g->alto) / 2 + 1;
    if (g->fila < 1) {
        g->fila = 1;
    }
    g->col = (app->terminal_ancho - g->ancho) / 2 + 1;
    if (g->col < 1) {
        g->col = 1;
    }

    g->campo_fila0 = g->fila + 2;
    g->col_etiqueta = g->col + 2;
    g->col_valor = g->col + 21;
    g->ancho_valor = g->ancho - 23;
    if (g->ancho_valor < 8) {
        g->ancho_valor = 8;
    }
}

static int dibujar_valor(const CampoForm *c, int fila, int col, int ancho,
                         ConsolaEstilo estilo, size_t *local)
{
    int total;
    int cursor_cp;
    int desde;
    size_t byte;
    const char *p;
    int escritos = 0;

    total = tui_utf8_len(c->valor);
    cursor_cp = cps_hasta(c->valor, c->cursor);
    desde = 0;
    if (cursor_cp >= ancho) {
        desde = cursor_cp - ancho + 1;
    }
    *local = (size_t)(cursor_cp - desde);

    byte = byte_de_cp(c->valor, desde);
    p = c->valor + byte;

    consola_mover(fila, col);
    consola_estilo(estilo);
    while (*p != '\0' && escritos < ancho) {
        size_t len = largo_cp(p);

        if (len > strlen(p)) {
            len = strlen(p);
        }
        consola_escribir_bytes(p, len);
        p += len;
        escritos++;
    }
    consola_estilo_reset();

    if (escritos < ancho) {
        tui_repetir(fila, col + escritos, ancho - escritos, " ");
    }

    (void)total;
    return escritos;
}

static void dibujar_formulario(const App *app, const Formulario *f)
{
    FormGeo g;
    int i;
    size_t local = 0;
    int err = (f->error[0] != '\0') ? 1 : 0;

    geometria_form(app, f, &g);
    dibujar_caja(g.fila, g.col, g.alto - 1, g.ancho, f->titulo);

    for (i = 0; i < f->n; i++) {
        const CampoForm *c = &f->campos[i];
        int fila = g.campo_fila0 + i;
        int enfocado = (i == f->foco);
        tui_texto(fila, g.col_etiqueta, c->etiqueta, 18, TUI_IZQ,
                  enfocado ? CONSOLA_NEGRITA : CONSOLA_NORMAL);
        (void)dibujar_valor(c, fila, g.col_valor, g.ancho_valor,
                            c->solo_lectura ? CONSOLA_GRIS : CONSOLA_NORMAL,
                            &local);
    }

    if (err) {
        tui_texto(g.fila + f->n + 2, g.col + 2, f->error, g.ancho - 4,
                  TUI_IZQ, CONSOLA_ROJO);
    }

    tui_texto(g.fila + g.alto - 2, g.col + 2,
              "Tab/flechas: campo   Enter: confirmar   Esc: cancelar",
              g.ancho - 4, TUI_IZQ, CONSOLA_GRIS);

    if (f->foco >= 0 && f->foco < f->n &&
        !f->campos[f->foco].solo_lectura) {
        const CampoForm *c = &f->campos[f->foco];

        (void)dibujar_valor(c, g.campo_fila0 + f->foco, g.col_valor,
                            g.ancho_valor, CONSOLA_NORMAL, &local);
        consola_cursor(1);
        consola_mover(g.campo_fila0 + f->foco, g.col_valor + (int)local);
    }
}

static int siguiente_editable(const Formulario *f, int desde, int dir)
{
    int i = desde;
    int k;

    for (k = 0; k < f->n; k++) {
        i = (i + dir + f->n) % f->n;
        if (!f->campos[i].solo_lectura) {
            return i;
        }
    }
    return desde;
}

int formulario_ejecutar(App *app, Formulario *f, FormularioAccion accion)
{
    if (app == NULL || f == NULL || accion == NULL || f->n <= 0) {
        return 0;
    }

    if (f->foco < 0 || f->foco >= f->n ||
        f->campos[f->foco].solo_lectura) {
        f->foco = siguiente_editable(f, -1, 1);
    }

    for (;;) {
        Tecla t;

        tui_dibujar(app);
        dibujar_formulario(app, f);
        consola_presentar();

        t = entrada_leer();

        switch (t.tipo) {
        case TECLA_CTRL_C:
            consola_cursor(0);
            return -1;
        case TECLA_ESC:
            consola_cursor(0);
            return 0;
        case TECLA_ENTER: {
            int campo_error = -1;
            Error e;
            int r;

            error_limpiar(&e);
            r = accion(app, f, &campo_error, &e);
            if (r == OK) {
                consola_cursor(0);
                return 1;
            }
            bib_strlcpy(f->error,
                        (e.mensaje[0] != '\0') ? e.mensaje : "error",
                        sizeof f->error);
            if (campo_error >= 0 && campo_error < f->n &&
                !f->campos[campo_error].solo_lectura) {
                f->foco = campo_error;
            }
            break;
        }
        case TECLA_TAB:
        case TECLA_ABAJO:
            f->foco = siguiente_editable(f, f->foco, 1);
            break;
        case TECLA_ARRIBA:
            f->foco = siguiente_editable(f, f->foco, -1);
            break;
        case TECLA_IZQUIERDA:
            campo_izquierda(&f->campos[f->foco]);
            break;
        case TECLA_DERECHA:
            campo_derecha(&f->campos[f->foco]);
            break;
        case TECLA_INICIO:
            f->campos[f->foco].cursor = 0;
            break;
        case TECLA_FIN:
            f->campos[f->foco].cursor = f->campos[f->foco].len;
            break;
        case TECLA_BACKSPACE:
            campo_borrar_antes(&f->campos[f->foco]);
            f->error[0] = '\0';
            break;
        case TECLA_SUPR:
            campo_borrar_en(&f->campos[f->foco]);
            f->error[0] = '\0';
            break;
        case TECLA_CARACTER: {
            CampoForm *c = &f->campos[f->foco];
            int byte = t.caracter;

            if (c->numerico && (byte < '0' || byte > '9')) {
                break;
            }
            if (byte >= 32) {
                if (campo_insertar(c, byte)) {
                    f->error[0] = '\0';
                }
            }
            break;
        }
        default:
            break;
        }
    }
}

/* --- Dialogos ------------------------------------------------------------ */

static void centrar_caja(const App *app, int ancho, int alto, int *fila,
                         int *col)
{
    if (ancho > app->terminal_ancho - 2) {
        ancho = app->terminal_ancho - 2;
    }
    if (ancho < 20) {
        ancho = 20;
    }
    *fila = (app->terminal_alto - alto) / 2 + 1;
    if (*fila < 1) {
        *fila = 1;
    }
    *col = (app->terminal_ancho - ancho) / 2 + 1;
    if (*col < 1) {
        *col = 1;
    }
}

int dialogo_confirmar(App *app, const char *pregunta)
{
    char linea[256];
    int ancho;
    int fila = 1;
    int col = 1;

    if (app == NULL) {
        return 0;
    }

    snprintf(linea, sizeof linea, "%s", (pregunta != NULL) ? pregunta : "");
    ancho = tui_utf8_len(linea) + 6;
    if (ancho < 44) {
        ancho = 44;
    }
    if (ancho > app->terminal_ancho - 2) {
        ancho = app->terminal_ancho - 2;
    }
    centrar_caja(app, ancho, 5, &fila, &col);

    for (;;) {
        Tecla t;

        tui_dibujar(app);
        dibujar_caja(fila, col, 5, ancho, "CONFIRMAR");
        tui_texto(fila + 1, col + 2, linea, ancho - 4, TUI_IZQ,
                  CONSOLA_NORMAL);
        tui_texto(fila + 2, col + 2, "[S]i / [N]o", ancho - 4, TUI_IZQ,
                  CONSOLA_AMARILLO);
        consola_presentar();

        t = entrada_leer();
        if (t.tipo == TECLA_CTRL_C) {
            return -1;
        }
        if (t.tipo == TECLA_ESC || t.tipo == TECLA_ENTER) {
            return 0;
        }
        if (t.tipo == TECLA_CARACTER) {
            if (t.caracter == 's' || t.caracter == 'S') {
                return 1;
            }
            if (t.caracter == 'n' || t.caracter == 'N') {
                return 0;
            }
        }
    }
}

int dialogo_error(App *app, const Error *e)
{
    int ancho;
    int fila = 1;
    int col = 1;
    char codigo[64];

    if (app == NULL || e == NULL) {
        return 0;
    }

    snprintf(codigo, sizeof codigo, "Error (%s)",
             error_codigo_nombre(e->codigo));
    ancho = 60;
    centrar_caja(app, ancho, 6, &fila, &col);

    for (;;) {
        Tecla t;

        tui_dibujar(app);
        dibujar_caja(fila, col, 6, ancho, codigo);
        tui_texto(fila + 1, col + 2, e->mensaje, ancho - 4, TUI_IZQ,
                  CONSOLA_ROJO);
        if (e->linea > 0) {
            char ubicacion[64];

            snprintf(ubicacion, sizeof ubicacion, "linea %d col %d",
                     e->linea, e->columna);
            tui_texto(fila + 2, col + 2, ubicacion, ancho - 4, TUI_IZQ,
                      CONSOLA_GRIS);
        }
        tui_texto(fila + 3, col + 2, "[Enter] para continuar", ancho - 4,
                  TUI_IZQ, CONSOLA_AMARILLO);
        consola_presentar();

        t = entrada_leer();
        if (t.tipo == TECLA_CTRL_C) {
            return -1;
        }
        if (t.tipo == TECLA_ENTER || t.tipo == TECLA_ESC) {
            return 0;
        }
    }
}

int dialogo_salida(App *app)
{
    const int ancho = 58;
    int fila = 1;
    int col = 1;

    if (app == NULL) {
        return 3;
    }
    centrar_caja(app, ancho, 7, &fila, &col);

    for (;;) {
        Tecla t;

        tui_dibujar(app);
        dibujar_caja(fila, col, 7, ancho, "SALIR");
        tui_texto(fila + 1, col + 2, "Hay cambios sin guardar.",
                  ancho - 4, TUI_IZQ, CONSOLA_AMARILLO);
        tui_texto(fila + 2, col + 2, "Que desea hacer?", ancho - 4, TUI_IZQ,
                  CONSOLA_NORMAL);
        tui_texto(fila + 4, col + 2, "[S] Guardar y salir   [D] Descartar",
                  ancho - 4, TUI_IZQ, CONSOLA_NORMAL);
        tui_texto(fila + 5, col + 2, "[Esc] Cancelar", ancho - 4, TUI_IZQ,
                  CONSOLA_GRIS);
        consola_presentar();

        t = entrada_leer();
        if (t.tipo == TECLA_CTRL_C) {
            return -1;
        }
        if (t.tipo == TECLA_ESC) {
            return 3;
        }
        if (t.tipo == TECLA_CARACTER) {
            if (t.caracter == 's' || t.caracter == 'S') {
                return 1;
            }
            if (t.caracter == 'd' || t.caracter == 'D') {
                return 2;
            }
        }
    }
}

int pantalla_ayuda(App *app)
{
    static const char *lineas[] = {
        "ATAJOS DE TECLADO",
        "1-6 menu | flechas mover | Tab/<- -> panel",
        "Enter confirmar | N nuevo | E editar | B baja",
        "P prestamo | D devolucion | / buscar | S guardar",
        "H/F1 ayuda | Esc volver o salir | Ctrl+C salir",
        "",
        "REGLAS DE NEGOCIO",
        "RN-06: total >= prestamos activos del libro",
        "RN-08/RN-12: bajas bloqueadas con prestamos",
        "RN-11: no desactivar personas con prestamos activos",
        "RN-20: un prestamo activo por libro y estudiante",
        "Plazo por defecto: 23 dias (--dias-prestamo N)",
        "Libros referenciados: se ofrece total = 0"
    };
    int nlineas = (int)(sizeof lineas / sizeof lineas[0]);
    int ancho = 76;
    int alto;
    int fila = 1;
    int col = 1;
    int i;

    if (app == NULL) {
        return 0;
    }

    alto = nlineas + 4 + (app->solo_lectura ? 2 : 0);
    centrar_caja(app, ancho, alto, &fila, &col);

    for (;;) {
        Tecla t;

        tui_dibujar(app);
        dibujar_caja(fila, col, alto, ancho, "AYUDA");
        for (i = 0; i < nlineas; i++) {
            ConsolaEstilo estilo = CONSOLA_NORMAL;

            if (lineas[i][0] == '\0') {
                continue;
            }
            if (strncmp(lineas[i], "ATAJOS", 6) == 0 ||
                strncmp(lineas[i], "REGLAS", 6) == 0) {
                estilo = CONSOLA_CIAN;
            }
            tui_texto(fila + 1 + i, col + 2, lineas[i], ancho - 4, TUI_IZQ,
                      estilo);
        }
        if (app->solo_lectura) {
            tui_texto(fila + 1 + nlineas, col + 2,
                      "SOLO LECTURA - no se permite guardar",
                      ancho - 4, TUI_IZQ, CONSOLA_AMARILLO);
            tui_texto(fila + 2 + nlineas, col + 2,
                      (app->detalle_carga[0] != '\0') ? app->detalle_carga
                                                      : app->mensaje,
                      ancho - 4, TUI_IZQ, CONSOLA_ROJO);
        }
        tui_texto(fila + alto - 2, col + 2,
                  "Presione cualquier tecla para volver", ancho - 4,
                  TUI_IZQ, CONSOLA_GRIS);
        consola_presentar();

        t = entrada_leer();
        if (t.tipo == TECLA_CTRL_C) {
            return -1;
        }
        return 0;
    }
}

int formulario_buscar(App *app)
{
    char anterior[BIB_FILTRO_MAX];
    char prompt[192];
    TuiLayout l;

    if (app == NULL) {
        return 0;
    }

    bib_strlcpy(anterior, app->filtro, sizeof anterior);

    for (;;) {
        Tecla t;
        int col_cursor;

        tui_dibujar(app);
        tui_layout_calcular(app->terminal_ancho, app->terminal_alto, &l);

        snprintf(prompt, sizeof prompt, "Buscar: %s_", app->filtro);
        tui_texto(l.cuerpo_fin, l.area_col, prompt, l.area_ancho, TUI_IZQ,
                  CONSOLA_INVERSO);
        col_cursor = l.area_col + 8 + tui_utf8_len(app->filtro);
        if (col_cursor > l.area_col + l.area_ancho - 1) {
            col_cursor = l.area_col + l.area_ancho - 1;
        }
        consola_cursor(1);
        consola_mover(l.cuerpo_fin, col_cursor);
        consola_presentar();

        t = entrada_leer();

        if (t.tipo == TECLA_CTRL_C) {
            consola_cursor(0);
            return -1;
        }
        if (t.tipo == TECLA_ESC) {
            bib_strlcpy(app->filtro, anterior, sizeof app->filtro);
            app->fila_tabla = 0;
            app->offset_tabla = 0;
            consola_cursor(0);
            return 0;
        }
        if (t.tipo == TECLA_ENTER) {
            consola_cursor(0);
            if (app->filtro[0] != '\0') {
                char aviso[BIB_MENSAJE_MAX];

                snprintf(aviso, sizeof aviso, "Filtro: %s (%lu registros)",
                         app->filtro,
                         (unsigned long)app_total_visible(
                             app, app->vista_actual));
                app_mensaje(app, aviso);
            } else {
                app_mensaje(app, "Filtro borrado");
            }
            return 1;
        }
        if (t.tipo == TECLA_BACKSPACE) {
            size_t n = strlen(app->filtro);

            while (n > 0 &&
                   ((unsigned char)app->filtro[n - 1] & 0xC0) == 0x80) {
                n--;
            }
            if (n > 0) {
                n--;
            }
            app->filtro[n] = '\0';
        } else if (t.tipo == TECLA_CARACTER && t.caracter >= 32) {
            size_t n = strlen(app->filtro);

            if (n + 1 < sizeof app->filtro) {
                app->filtro[n] = (char)t.caracter;
                app->filtro[n + 1] = '\0';
            }
        }
        app->fila_tabla = 0;
        app->offset_tabla = 0;
    }
}
