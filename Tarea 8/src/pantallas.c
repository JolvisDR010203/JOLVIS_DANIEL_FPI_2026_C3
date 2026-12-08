#include "pantallas.h"

#include <stdio.h>

#include "consola.h"
#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "libro.h"
#include "prestamo.h"

#define MAX_COLUMNAS 5

typedef struct {
    const char *titulo;
    int ancho_min;
    int prioridad; /* 1 = P1, 2 = P2 */
    int flexible;  /* recibe el espacio sobrante */
    int derecha;   /* alineacion numerica */
} ColDef;

typedef struct {
    int indice;
    int x;
    int ancho;
} ColActiva;

static const ColDef COLS_LIBROS[] = {
    {"ID",     4,  1, 0, 1},
    {"TITULO", 20, 1, 1, 0},
    {"AUTOR",  12, 1, 1, 0},
    {"TOT",    3,  2, 0, 1},
    {"DISP",   4,  1, 0, 1}
};

static const ColDef COLS_ESTUDIANTES[] = {
    {"ID",      4,  1, 0, 1},
    {"NOMBRE",  20, 1, 1, 0},
    {"CARRERA", 18, 2, 1, 0},
    {"ACT",     3,  1, 0, 0}
};

static const ColDef COLS_EMPLEADOS[] = {
    {"ID",     4,  1, 0, 1},
    {"NOMBRE", 22, 1, 1, 0},
    {"ROL",    16, 2, 1, 0},
    {"ACT",    3,  1, 0, 0}
};

static const ColDef COLS_PRESTAMOS[] = {
    {"ID",         4,  1, 0, 1},
    {"LIBRO",      13, 1, 1, 0},
    {"ESTUDIANTE", 12, 1, 1, 0},
    {"LIMITE",     10, 1, 0, 0},
    {"ESTADO",     6,  1, 0, 0}
};

/* --- Geometria de columnas ---------------------------------------------- */

static int columnas_calcular(const ColDef *defs, int n, int disponible,
                             ColActiva *salida)
{
    int visible[MAX_COLUMNAS];
    int ancho[MAX_COLUMNAS];
    int i;
    int nvis = n;
    int suma = 0;
    int extra;

    for (i = 0; i < n; i++) {
        visible[i] = 1;
        ancho[i] = defs[i].ancho_min;
    }

    for (;;) {
        int victima = -1;
        int peor = 0;

        suma = 0;
        for (i = 0; i < n; i++) {
            if (visible[i]) {
                suma += ancho[i];
            }
        }
        suma += nvis - 1;

        if (suma <= disponible || nvis <= 1) {
            break;
        }

        for (i = 0; i < n; i++) {
            if (visible[i] && defs[i].prioridad > peor) {
                peor = defs[i].prioridad;
                victima = i;
            }
        }
        if (victima < 0) {
            for (i = n - 1; i >= 0; i--) {
                if (visible[i]) {
                    victima = i;
                    break;
                }
            }
        }
        if (victima < 0) {
            break;
        }
        visible[victima] = 0;
        nvis--;
    }

    extra = disponible - suma;
    while (extra > 0) {
        int cambio = 0;

        for (i = 0; i < n && extra > 0; i++) {
            if (visible[i] && defs[i].flexible) {
                ancho[i]++;
                extra--;
                cambio = 1;
            }
        }
        if (!cambio) {
            break;
        }
    }

    {
        int k = 0;
        int x = 0;

        for (i = 0; i < n; i++) {
            if (visible[i]) {
                salida[k].indice = i;
                salida[k].x = x;
                salida[k].ancho = ancho[i];
                x += ancho[i] + 1;
                k++;
            }
        }
        return k;
    }
}

/* --- Panel MENU ---------------------------------------------------------- */

static void dibujar_menu(const App *app, const TuiLayout *l)
{
    static const char *items[] = {
        "Libros", "Estudiantes", "Empleados", "Prestamos", "Guardar", "Salir"
    };
    int x = 3;
    int ancho = l->menu_ancho - 2;
    int fila = l->cuerpo_inicio;
    int i;
    int activos = 0;
    char linea[64];

    tui_texto(fila, x, "MENU", ancho, TUI_IZQ, CONSOLA_NEGRITA);

    for (i = 0; i < 6; i++) {
        const char *marca;

        if (i == app->fila_menu) {
            marca = consola_es_ascii() ? "> " : "\xE2\x96\xB6 "; /* ▶ */
        } else {
            marca = "  ";
        }
        snprintf(linea, sizeof linea, "%s[%d] %s", marca, i + 1, items[i]);
        if (i == app->fila_menu) {
            consola_estilo(CONSOLA_NEGRITA);
        }
        tui_texto(fila + 2 + i, x, linea, ancho, TUI_IZQ,
                  (i == app->fila_menu) ? CONSOLA_INVERSO : CONSOLA_NORMAL);
    }

    for (i = 0; i < (int)app->prestamos.len; i++) {
        if (app->prestamos.items[i].estado == PRESTAMO_ACTIVO) {
            activos++;
        }
    }

    snprintf(linea, sizeof linea, "Libros: %lu",
             (unsigned long)app->libros.len);
    tui_texto(fila + 9, x, linea, ancho, TUI_IZQ, CONSOLA_NORMAL);

    snprintf(linea, sizeof linea, "Estudiantes: %lu",
             (unsigned long)app->estudiantes.len);
    tui_texto(fila + 10, x, linea, ancho, TUI_IZQ, CONSOLA_NORMAL);

    snprintf(linea, sizeof linea, "Empleados: %lu",
             (unsigned long)app->empleados.len);
    tui_texto(fila + 11, x, linea, ancho, TUI_IZQ, CONSOLA_NORMAL);

    snprintf(linea, sizeof linea, "Prestamos activos: %d", activos);
    tui_texto(fila + 12, x, linea, ancho, TUI_IZQ, CONSOLA_NORMAL);
}

/* --- Tabla --------------------------------------------------------------- */

static void dibujar_titulo_panel(const TuiLayout *l, const char *titulo,
                                 int total, int offset, int visibles)
{
    char indicador[32] = "";
    char derecha[64];
    int largo_der;
    int ancho_izq;
    int ascii = consola_es_ascii();

    if (total > visibles) {
        int arriba = offset > 0;
        int abajo = offset + visibles < total;
        const char *u = ascii ? "^" : "\xE2\x96\xB2"; /* ▲ */
        const char *d = ascii ? "v" : "\xE2\x96\xBC"; /* ▼ */

        if (arriba && abajo) {
            snprintf(indicador, sizeof indicador, "[%s%s]", u, d);
        } else if (arriba) {
            snprintf(indicador, sizeof indicador, "[%s]", u);
        } else if (abajo) {
            snprintf(indicador, sizeof indicador, "[%s]", d);
        }
    }

    snprintf(derecha, sizeof derecha, " %d/%d%s%s",
             (total > 0) ? offset + 1 : 0, total,
             (indicador[0] != '\0') ? " " : "", indicador);

    largo_der = tui_utf8_len(derecha);
    ancho_izq = l->area_ancho - largo_der;
    if (ancho_izq < 0) {
        ancho_izq = 0;
    }

    if (ancho_izq > 0) {
        tui_texto(l->cuerpo_inicio, l->area_col, titulo, ancho_izq, TUI_IZQ,
                  CONSOLA_CIAN);
    }
    tui_texto(l->cuerpo_inicio, l->area_col + ancho_izq, derecha,
              (largo_der <= l->area_ancho) ? largo_der : l->area_ancho,
              TUI_DER, CONSOLA_AMARILLO);
}

static void dibujar_scrollbar(const TuiLayout *l, int total, int offset,
                              int visibles)
{
    int alto = l->cuerpo_fin - l->cuerpo_inicio + 1;
    int pulgar;
    int maxoff;
    int pos;
    int i;
    int ascii = consola_es_ascii();
    const char *via = ascii ? "|" : "\xE2\x94\x82";  /* │ */
    const char *pul = ascii ? "#" : "\xE2\x96\x88";  /* █ */

    if (total <= visibles || alto <= 0) {
        return;
    }

    pulgar = (int)(((long long)alto * visibles + total - 1) / total);
    if (pulgar < 1) {
        pulgar = 1;
    }
    if (pulgar > alto) {
        pulgar = alto;
    }

    maxoff = total - visibles;
    pos = 0;
    if (maxoff > 0) {
        pos = (int)(((long long)(alto - pulgar) * offset) / maxoff);
    }

    for (i = 0; i < alto; i++) {
        consola_mover(l->cuerpo_inicio + i, l->ancho);
        consola_estilo(CONSOLA_GRIS);
        consola_escribir((i >= pos && i < pos + pulgar) ? pul : via);
        consola_estilo_reset();
    }
}

static void dibujar_fila(const App *app, Vista v, size_t idx,
                         const ColDef *defs, const ColActiva *act, int nact,
                         int fila, const char *hoy)
{
    const char *celdas[MAX_COLUMNAS] = {0};
    char tmp[MAX_COLUMNAS][32];
    ConsolaEstilo estilos[MAX_COLUMNAS];
    int seleccion = ((size_t)app->fila_tabla == idx);
    int k;

    for (k = 0; k < MAX_COLUMNAS; k++) {
        estilos[k] = CONSOLA_NORMAL;
    }

    switch (v) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS: {
        const Libro *lb = &app->libros.items[idx];

        snprintf(tmp[0], sizeof tmp[0], "%d", lb->id);
        celdas[0] = tmp[0];
        celdas[1] = lb->titulo;
        celdas[2] = lb->autor;
        snprintf(tmp[3], sizeof tmp[3], "%d", lb->cantidad_total);
        celdas[3] = tmp[3];
        snprintf(tmp[4], sizeof tmp[4], "%d", lb->cantidad_disponible);
        celdas[4] = tmp[4];
        break;
    }
    case VISTA_ESTUDIANTES: {
        const Estudiante *es = &app->estudiantes.items[idx];

        snprintf(tmp[0], sizeof tmp[0], "%d", es->id);
        celdas[0] = tmp[0];
        celdas[1] = es->nombre;
        celdas[2] = es->carrera;
        celdas[3] = es->activo ? "SI" : "NO";
        if (!es->activo) {
            for (k = 0; k < 4; k++) {
                estilos[k] = CONSOLA_GRIS;
            }
        }
        break;
    }
    case VISTA_EMPLEADOS: {
        const Empleado *em = &app->empleados.items[idx];

        snprintf(tmp[0], sizeof tmp[0], "%d", em->id);
        celdas[0] = tmp[0];
        celdas[1] = em->nombre;
        celdas[2] = em->rol;
        celdas[3] = em->activo ? "SI" : "NO";
        if (!em->activo) {
            for (k = 0; k < 4; k++) {
                estilos[k] = CONSOLA_GRIS;
            }
        }
        break;
    }
    case VISTA_PRESTAMOS: {
        const Prestamo *p = &app->prestamos.items[idx];
        ptrdiff_t li = libros_find_id(&app->libros, p->libro_id);
        ptrdiff_t ei = estudiantes_find_id(&app->estudiantes,
                                           p->estudiante_id);

        snprintf(tmp[0], sizeof tmp[0], "%d", p->id);
        celdas[0] = tmp[0];
        celdas[1] = (li >= 0) ? app->libros.items[li].titulo : "(?)";
        celdas[2] = (ei >= 0) ? app->estudiantes.items[ei].nombre : "(?)";
        celdas[3] = p->fecha_limite;

        if (p->estado == PRESTAMO_DEVUELTO) {
            celdas[4] = "DEVUELTO";
            estilos[4] = CONSOLA_GRIS;
        } else if (prestamo_vencido(p, hoy)) {
            celdas[4] = "VENCIDO";
            estilos[4] = CONSOLA_ROJO;
        } else {
            celdas[4] = "ACTIVO";
            estilos[4] = CONSOLA_VERDE;
        }
        break;
    }
    default:
        return;
    }

    for (k = 0; k < nact; k++) {
        int ci = act[k].indice;

        tui_texto(fila, act[k].x, (celdas[ci] != NULL) ? celdas[ci] : "",
                  act[k].ancho, defs[ci].derecha ? TUI_DER : TUI_IZQ,
                  seleccion ? CONSOLA_INVERSO : estilos[ci]);
    }
}

static void dibujar_tabla(App *app, const TuiLayout *l, Vista v,
                          const char *titulo, const ColDef *defs, int ndefs,
                          size_t total, const char *ayuda)
{
    ColActiva act[MAX_COLUMNAS];
    int nact;
    int visibles = l->filas_tabla;
    int offset = app->offset_tabla;
    int i;
    char hoy[FECHA_BUFFER];

    if (visibles < 1) {
        visibles = 1;
    }

    if (total > 0) {
        if (app->fila_tabla < 0) {
            app->fila_tabla = 0;
        }
        if ((size_t)app->fila_tabla >= total) {
            app->fila_tabla = (int)total - 1;
        }
        if (offset > (int)total - visibles) {
            offset = (int)total - visibles;
        }
        if (offset < 0) {
            offset = 0;
        }
        if (app->fila_tabla < offset) {
            offset = app->fila_tabla;
        }
        if (app->fila_tabla >= offset + visibles) {
            offset = app->fila_tabla - visibles + 1;
        }
    } else {
        app->fila_tabla = 0;
        offset = 0;
    }
    app->offset_tabla = offset;

    nact = columnas_calcular(defs, ndefs, l->area_ancho, act);
    for (i = 0; i < nact; i++) {
        act[i].x += l->area_col;
    }

    dibujar_titulo_panel(l, titulo, (int)total, offset, visibles);

    for (i = 0; i < nact; i++) {
        const ColDef *d = &defs[act[i].indice];

        tui_texto(l->cuerpo_inicio + 1, act[i].x, d->titulo, act[i].ancho,
                  d->derecha ? TUI_DER : TUI_IZQ, CONSOLA_NEGRITA);
        tui_repetir(l->cuerpo_inicio + 2, act[i].x, act[i].ancho,
                    consola_es_ascii() ? "-" : "\xE2\x94\x80"); /* ─ */
    }

    hoy[0] = '\0';
    (void)fecha_hoy(hoy);

    if (total == 0) {
        tui_texto(l->cuerpo_inicio + 3, l->area_col, "(sin registros)",
                  l->area_ancho, TUI_CENTRO, CONSOLA_GRIS);
    } else {
        for (i = 0; i < visibles && (size_t)(offset + i) < total; i++) {
            dibujar_fila(app, v, (size_t)(offset + i), defs, act, nact,
                         l->cuerpo_inicio + 3 + i, hoy);
        }
    }

    tui_texto(l->cuerpo_fin, l->area_col, ayuda, l->area_ancho, TUI_IZQ,
              CONSOLA_GRIS);

    dibujar_scrollbar(l, (int)total, offset, visibles);
}

/* --- Pantallas ----------------------------------------------------------- */

void pantalla_principal(App *app)
{
    TuiLayout l;

    if (app == NULL) {
        return;
    }

    tui_layout_calcular(app->terminal_ancho, app->terminal_alto, &l);
    tui_marco(&l, BIB_NOMBRE " v" BIB_VERSION);
    dibujar_menu(app, &l);
    dibujar_tabla(app, &l, VISTA_PRINCIPAL, "VISTA DE LIBROS Y PRESTAMOS",
                  COLS_LIBROS, 5, app->libros.len,
                  "[1-4] Ver  [Tab] Panel  [S] Guardar");
    tui_barra_estado(app, &l);
    fflush(stdout);
}

void pantalla_lista(App *app, Vista v)
{
    TuiLayout l;

    if (app == NULL) {
        return;
    }
    if (v == VISTA_PRINCIPAL) {
        pantalla_principal(app);
        return;
    }

    tui_layout_calcular(app->terminal_ancho, app->terminal_alto, &l);
    tui_marco(&l, BIB_NOMBRE " v" BIB_VERSION);
    dibujar_menu(app, &l);

    switch (v) {
    case VISTA_LIBROS:
        dibujar_tabla(app, &l, v, "VISTA DE LIBROS", COLS_LIBROS, 5,
                      app->libros.len,
                      "[N]uevo [E]editar [B]orrar");
        break;
    case VISTA_ESTUDIANTES:
        dibujar_tabla(app, &l, v, "VISTA DE ESTUDIANTES", COLS_ESTUDIANTES, 4,
                      app->estudiantes.len,
                      "[N]uevo [E]editar [B]orrar/desactivar");
        break;
    case VISTA_EMPLEADOS:
        dibujar_tabla(app, &l, v, "VISTA DE EMPLEADOS", COLS_EMPLEADOS, 4,
                      app->empleados.len,
                      "[N]uevo [E]editar [B]orrar/desactivar");
        break;
    case VISTA_PRESTAMOS:
        dibujar_tabla(app, &l, v, "VISTA DE PRESTAMOS", COLS_PRESTAMOS, 5,
                      app->prestamos.len,
                      "[N]uevo [D]evolver [P]restar [B]orrar");
        break;
    default:
        break;
    }

    tui_barra_estado(app, &l);
    fflush(stdout);
}

void pantalla_aviso(App *app, int ancho, int alto)
{
    char linea[128];
    int fila;

    (void)app;

    if (ancho < 1) {
        ancho = 1;
    }
    if (alto < 1) {
        alto = 1;
    }

    fila = alto / 2 - 2;
    if (fila < 1) {
        fila = 1;
    }

    tui_texto(fila, 1, "Terminal demasiado pequena", ancho, TUI_CENTRO,
              CONSOLA_AMARILLO);

    snprintf(linea, sizeof linea, "Se requiere al menos %dx%d (actual: %dx%d)",
             TUI_ANCHO_MIN, TUI_ALTO_MIN, ancho, alto);
    tui_texto(fila + 2, 1, linea, ancho, TUI_CENTRO, CONSOLA_NORMAL);

    tui_texto(fila + 4, 1, "Redimensione la ventana o pulse ESC para salir",
              ancho, TUI_CENTRO, CONSOLA_GRIS);

    fflush(stdout);
}
