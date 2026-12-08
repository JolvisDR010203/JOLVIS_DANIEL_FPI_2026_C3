/* Pruebas de F7: capa de acciones (app_acciones), filtro de vistas,
 * formulario de buffers y validacion de solo lectura.
 * Ninguna prueba abre el TUI interactivo.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_acciones.h"
#include "empleado.h"
#include "error.h"
#include "estudiante.h"
#include "formulario.h"
#include "libro.h"
#include "persistencia.h"
#include "prestamo.h"
#include "util.h"

#define TMP_JSON "tests/.tmp_app_test.json"

static int g_pruebas = 0;
static int g_fallos = 0;

static void fallo(const char *caso, const char *detalle)
{
    g_fallos++;
    printf("FALLO  %-58s %s\n", caso, detalle);
}

static void check_int(const char *caso, long esperado, long obtenido)
{
    g_pruebas++;
    if (esperado != obtenido) {
        char detalle[160];
        snprintf(detalle, sizeof detalle, "esperado %ld, obtenido %ld",
                 esperado, obtenido);
        fallo(caso, detalle);
    }
}

static void check_str(const char *caso, const char *esperado,
                      const char *obtenido)
{
    g_pruebas++;
    if (obtenido == NULL || strcmp(esperado, obtenido) != 0) {
        char detalle[300];
        snprintf(detalle, sizeof detalle, "esperado '%s', obtenido '%s'",
                 esperado, (obtenido != NULL) ? obtenido : "(null)");
        fallo(caso, detalle);
    }
}

static void check_contiene(const char *caso, const char *texto,
                           const char *fragmento)
{
    g_pruebas++;
    if (texto == NULL || strstr(texto, fragmento) == NULL) {
        char detalle[340];
        snprintf(detalle, sizeof detalle, "'%s' no contiene '%s'",
                 (texto != NULL) ? texto : "(null)", fragmento);
        fallo(caso, detalle);
    }
}

/* --- Utilidades ---------------------------------------------------------- */

static int limpiar_tmp(void)
{
    remove(TMP_JSON);
    remove(TMP_JSON ".tmp");
    remove(TMP_JSON ".bak");
    return 0;
}

/* --- Mensajes y solo lectura --------------------------------------------- */

static void probar_mensajes(void)
{
    App app;
    Error e;

    printf("\n-- mensajes y estado --\n");

    check_int("app_init", OK, app_init(&app));
    check_str("mensaje vacio", "", app.mensaje);
    check_int("solo_lectura inicial", 0, app.solo_lectura);
    check_int("hay_cambios inicial", 0, app.hay_cambios);

    app_mensaje(&app, "Hola mundo");
    check_str("app_mensaje", "Hola mundo", app.mensaje);

    error_set(&e, ERR_REGLA_NEGOCIO, "prueba de error");
    app_error(&app, &e);
    check_contiene("app_error", app.mensaje, "Error:");
    check_contiene("app_error", app.mensaje, "prueba de error");

    check_int("escribible OK", 1, app_escribible(&app, &e));
    app.solo_lectura = 1;
    check_int("escribible solo lectura", 0, app_escribible(&app, &e));
    check_contiene("mensaje solo lectura", app.mensaje, "Error:");
    check_contiene("mensaje solo lectura", app.mensaje,
                   error_codigo_nombre(ERR_REGLA_NEGOCIO));

    app_free(&app);
    limpiar_tmp();
}

static void probar_solo_lectura_bloquea_escritura(void)
{
    App app;
    Error e;
    int r;

    printf("\n-- solo lectura bloquea escritura --\n");

    check_int("app_init", OK, app_init(&app));
    app.solo_lectura = 1;

    r = app_libro_alta(&app, 1, "Titulo", "Autor", 5, &e);
    check_int("alta bloqueada", ERR_REGLA_NEGOCIO, r);

    r = app_estudiante_alta(&app, 1, "Juan", "Ingenieria", &e);
    check_int("alta estudiante bloqueada", ERR_REGLA_NEGOCIO, r);

    r = app_empleado_alta(&app, 1, "Ana", "Bibliotecaria", &e);
    check_int("alta empleado bloqueada", ERR_REGLA_NEGOCIO, r);

    r = app_prestamo_alta(&app, 1, 1, 1, 23, &e);
    check_int("alta prestamo bloqueada", ERR_REGLA_NEGOCIO, r);

    app_free(&app);
    limpiar_tmp();
}

/* --- Filtro de vistas ---------------------------------------------------- */

static void llenar_ejemplo(App *app)
{
    Error e;

    error_limpiar(&e);
    (void)app_libro_alta(app, 1, "Cien anos de soledad", "Garcia Marquez", 3, &e);
    (void)app_libro_alta(app, 2, "Don Quijote", "Cervantes", 2, &e);
    (void)app_libro_alta(app, 3, "El aleph", "Borges", 1, &e);

    error_limpiar(&e);
    (void)app_estudiante_alta(app, 10, "Juan Perez", "Ingenieria", &e);
    (void)app_estudiante_alta(app, 11, "Maria Garcia", "Letras", &e);

    error_limpiar(&e);
    (void)app_empleado_alta(app, 100, "Ana Lopez", "Bibliotecaria", &e);
    (void)app_empleado_alta(app, 101, "Carlos Ruiz", "Auxiliar", &e);
}

static void probar_filtro(void)
{
    App app;
    size_t total;
    ptrdiff_t idx;

    printf("\n-- filtro de vistas --\n");

    check_int("app_init", OK, app_init(&app));
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(TMP_JSON);
    llenar_ejemplo(&app);

    /* Sin filtro: todo visible */
    app.filtro[0] = '\0';
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros sin filtro", 3, (long)total);

    total = app_total_visible(&app, VISTA_ESTUDIANTES);
    check_int("estudiantes sin filtro", 2, (long)total);

    /* Filtro por id */
    bib_strlcpy(app.filtro, "2", sizeof app.filtro);
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros filtro '2'", 1, (long)total);
    idx = app_indice_visible(&app, VISTA_LIBROS, 0);
    check_int("libro id=2 indice real", 1, (long)idx);

    /* Filtro por texto */
    bib_strlcpy(app.filtro, "quijote", sizeof app.filtro);
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros filtro 'quijote'", 1, (long)total);

    bib_strlcpy(app.filtro, "GARCIA", sizeof app.filtro);
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros filtro 'GARCIA' (case-insensible)", 1, (long)total);

    /* Filtro que no coincide */
    bib_strlcpy(app.filtro, "zzz", sizeof app.filtro);
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros filtro 'zzz'", 0, (long)total);
    idx = app_indice_visible(&app, VISTA_LIBROS, 0);
    check_int("indice sin coincidencias", -1, (long)idx);

    /* Estudiantes por estado */
    bib_strlcpy(app.filtro, "activo", sizeof app.filtro);
    total = app_total_visible(&app, VISTA_ESTUDIANTES);
    check_int("estudiantes 'activo'", 2, (long)total);

    /* Limpiar filtro */
    app_filtro_limpiar(&app);
    check_int("filtro vacio tras limpiar", 0, (long)app.filtro[0]);
    total = app_total_visible(&app, VISTA_LIBROS);
    check_int("libros tras limpiar filtro", 3, (long)total);

    app_free(&app);
    limpiar_tmp();
}

/* --- Ajuste de seleccion ------------------------------------------------- */

static void probar_ajuste_seleccion(void)
{
    App app;
    Error e;
    int i;

    printf("\n-- ajuste de seleccion --\n");

    check_int("app_init", OK, app_init(&app));
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(TMP_JSON);

    /* Vacío: todo a cero */
    app.vista_actual = VISTA_LIBROS;
    app.fila_tabla = 5;
    app.offset_tabla = 5;
    app_ajustar_seleccion(&app);
    check_int("fila vacia", 0, app.fila_tabla);
    check_int("offset vacio", 0, app.offset_tabla);

    /* Con registros y fila fuera de rango: agregar 5 libros reales */
    error_limpiar(&e);
    for (i = 1; i <= 5; i++) {
        char titulo[32];
        snprintf(titulo, sizeof titulo, "Libro %d", i);
        (void)app_libro_alta(&app, i, titulo, "Autor", i, &e);
    }
    app.fila_tabla = 100;
    app.offset_tabla = 100;
    app_ajustar_seleccion(&app);
    check_int("fila tope", 4, app.fila_tabla);
    check_int("offset tope", 4, app.offset_tabla);

    app_free(&app);
    limpiar_tmp();
}

/* --- Formulario de buffers ---------------------------------------------- */

static void probar_formulario(void)
{
    Formulario f;

    printf("\n-- formulario de buffers --\n");

    formulario_init(&f, "PRUEBA");
    check_int("n campos inicial", 0, f.n);
    check_str("titulo", "PRUEBA", f.titulo);
    check_int("foco inicial", 0, f.foco);

    check_int("agregar campo 1", OK,
              formulario_agregar(&f, "ID", "1", 1, 0));
    check_int("agregar campo 2", OK,
              formulario_agregar(&f, "TITULO", "Hola", 0, 0));
    check_int("agregar campo 3", OK,
              formulario_agregar(&f, "AUTOR", "Autor X", 0, 0));
    check_int("n campos tras 3 agregados", 3, f.n);

    check_str("valor campo 0", "1", formulario_valor(&f, 0));
    check_str("valor campo 1", "Hola", formulario_valor(&f, 1));
    check_str("valor campo 2", "Autor X", formulario_valor(&f, 2));
    check_str("valor campo inexistente", "", formulario_valor(&f, 99));
    check_str("valor indice negativo", "", formulario_valor(&f, -1));

    formulario_liberar(&f);
    check_int("n campos tras liberar", 0, f.n);
    check_str("valor tras liberar", "", formulario_valor(&f, 0));
}

int main(void)
{
    limpiar_tmp();

    probar_mensajes();
    probar_solo_lectura_bloquea_escritura();
    probar_filtro();
    probar_ajuste_seleccion();
    probar_formulario();

    limpiar_tmp();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return g_fallos > 0 ? 1 : 0;
}
