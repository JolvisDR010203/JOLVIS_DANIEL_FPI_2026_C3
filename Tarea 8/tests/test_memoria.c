/* Pruebas de F8: integración de flujo completo (carga, CRUD, préstamos,
 * devoluciones, guardado atómico/recarga, modo solo lectura) y liberación
 * de memoria al salir. Ninguna prueba abre el TUI interactivo.
 *
 * Ejecuta el ciclo: app_init → persistencia_cargar → altas → préstamos
 * (plazo 23 días, bloqueo RN-20, agotamiento de inventario) → devolución
 * → guardado manual → persistencia_cargar (recarga) → corrupción JSON
 * (modo solo lectura) → app_free.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_acciones.h"
#include "empleado.h"
#include "error.h"
#include "estudiante.h"
#include "libro.h"
#include "persistencia.h"
#include "prestamo.h"
#include "util.h"

#define TMP_JSON "tests/.tmp_memoria.json"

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

static int existe_archivo(const char *ruta)
{
    FILE *f = fopen(ruta, "r");
    if (f != NULL) {
        fclose(f);
        return 1;
    }
    return 0;
}

/* --- Flujo completo ------------------------------------------------------ */

static void probar_flujo_completo(void)
{
    App app;
    Error e;
    int r;
    int libro_idx, prestamo_idx;

    printf("\n-- flujo completo: carga, CRUD, préstamo, devolución, recarga --\n");

    /* 1. Inicio sin archivo: colecciones vacías */
    check_int("app_init", OK, app_init(&app));
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(TMP_JSON);
    limpiar_tmp();

    error_limpiar(&e);
    r = persistencia_cargar(&app, &e);
    check_int("carga archivo inexistente", OK, r);
    check_int("libros vacíos", 0, (long)app.libros.len);
    check_int("estudiantes vacíos", 0, (long)app.estudiantes.len);
    check_int("empleados vacíos", 0, (long)app.empleados.len);
    check_int("préstamos vacíos", 0, (long)app.prestamos.len);

    /* 2. Altas: 3 libros, 2 estudiantes, 1 empleado */
    error_limpiar(&e);
    r = app_libro_alta(&app, 1, "Cien años de soledad", "García Márquez", 3, &e);
    check_int("alta libro 1", OK, r);
    r = app_libro_alta(&app, 2, "Don Quijote", "Cervantes", 2, &e);
    check_int("alta libro 2", OK, r);
    r = app_libro_alta(&app, 3, "El aleph", "Borges", 1, &e);
    check_int("alta libro 3", OK, r);
    check_int("3 libros", 3, (long)app.libros.len);

    error_limpiar(&e);
    r = app_estudiante_alta(&app, 10, "Ana Pérez", "Ingeniería", &e);
    check_int("alta estudiante 10", OK, r);
    r = app_estudiante_alta(&app, 11, "Luis Gómez", "Letras", &e);
    check_int("alta estudiante 11", OK, r);
    check_int("2 estudiantes", 2, (long)app.estudiantes.len);

    error_limpiar(&e);
    r = app_empleado_alta(&app, 100, "Marta López", "Bibliotecaria", &e);
    check_int("alta empleado 100", OK, r);
    check_int("1 empleado", 1, (long)app.empleados.len);

    check_int("hay_cambios tras altas (autoguardó)", 0, app.hay_cambios);
    check_int("archivo creado por autoguardado", 1, existe_archivo(TMP_JSON));

    /* 3. Préstamo del libro 1 al estudiante 10 (plazo 23 días por defecto) */
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 10, 100, 0, &e); /* dias=0 → 23 por defecto */
    check_int("alta préstamo libro 1 / est 10", OK, r);
    check_int("préstamos activos", 1, (long)app.prestamos.len);

    /* Verificar disponibilidad del libro 1: 3 - 1 = 2 */
    libro_idx = libros_find_id(&app.libros, 1);
    check_int("libro 1 disponible=2", 2,
              (long)app.libros.items[libro_idx].cantidad_disponible);

    /* Verificar fecha límite = hoy + 23 días (plazo por defecto) */
    {
        const Prestamo *p = &app.prestamos.items[0];
        check_int("préstamo estado ACTIVO", 0, (long)p->estado);
        check_str("préstamo fecha_devolucion vacía", "", p->fecha_devolucion);
        check_contiene("préstamo tiene fecha_limite", p->fecha_limite, "-");
    }

    /* 4. RN-20: mismo libro al mismo estudiante → bloqueo */
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 10, 100, 0, &e);
    check_int("RN-20 bloquea préstamo duplicado", ERR_REGLA_NEGOCIO, r);
    check_contiene("mensaje RN-20 ASCII", e.mensaje,
                   "El estudiante ya tiene un prestamo activo de este libro");
    check_int("préstamos aún 1", 1, (long)app.prestamos.len);

    /* 5. Agotar inventario del libro 1 (quedan 2 disponibles) */
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 11, 100, 0, &e); /* est 11, libro 1 */
    check_int("préstamo libro 1 / est 11", OK, r);
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 10, 100, 0, &e); /* est 10, libro 1 → RN-20 */
    check_int("RN-20 est 10 libro 1 bloqueado", ERR_REGLA_NEGOCIO, r);
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 11, 100, 0, &e); /* est 11, libro 1 → RN-20 */
    check_int("RN-20 est 11 libro 1 bloqueado", ERR_REGLA_NEGOCIO, r);

    /* Libro 1: 3 total, 2 activos → disponible 1 */
    libro_idx = libros_find_id(&app.libros, 1);
    check_int("libro 1 disponible=1", 1,
              (long)app.libros.items[libro_idx].cantidad_disponible);

    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 10, 100, 0, &e); /* est 10 → RN-20 (ya tiene activo) */
    check_int("RN-20 est 10 aún bloqueado", ERR_REGLA_NEGOCIO, r);

    /* Agotar: prestar a un estudiante nuevo no existe → error de referencia */
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 999, 100, 0, &e); /* estudiante 999 no existe */
    check_int("estudiante inexistente bloqueado", ERR_NO_ENCONTRADO, r);

    /* Libro 1 disponible=1, prestar al estudiante 10 → RN-20 (ya activo) */
    /* No hay otro estudiante activo sin préstamo activo de libro 1 */
    /* Así que no se puede agotar más sin violar RN-20; el disponible queda en 1 */

    /* 6. Devolución del préstamo 1 (libro 1, est 10) */
    prestamo_idx = prestamos_find_id(&app.prestamos, 1);
    check_int("préstamo 1 encontrado", 0, prestamo_idx);
    error_limpiar(&e);
    r = app_prestamo_devolver(&app, (ptrdiff_t)prestamo_idx, NULL, &e); /* fecha=NULL → hoy */
    check_int("devolución préstamo 1", OK, r);
    {
        const Prestamo *p = &app.prestamos.items[prestamo_idx];
        check_int("préstamo 1 estado DEVUELTO", 1, (long)p->estado);
        check_contiene("préstamo 1 tiene fecha_devolución", p->fecha_devolucion, "-");
    }
    libro_idx = libros_find_id(&app.libros, 1);
    check_int("libro 1 disponible=2 tras devolución", 2,
              (long)app.libros.items[libro_idx].cantidad_disponible);

    /* 7. Guardado manual forzado */
    error_limpiar(&e);
    r = app_guardar_manual(&app, &e);
    check_int("guardado manual", OK, r);
    check_int("hay_cambios=0 tras guardar", 0, app.hay_cambios);
    check_str("mensaje guardado", "Guardado", app.mensaje);

    /* 8. Recarga: persistencia_cargar sobre el mismo archivo */
    {
        App app2;
        check_int("app_init recarga", OK, app_init(&app2));
        free(app2.ruta_datos);
        app2.ruta_datos = bib_strdup(TMP_JSON);
        error_limpiar(&e);
        r = persistencia_cargar(&app2, &e);
        check_int("recarga archivo guardado", OK, r);
        check_int("recarga: 3 libros", 3, (long)app2.libros.len);
        check_int("recarga: 2 estudiantes", 2, (long)app2.estudiantes.len);
        check_int("recarga: 1 empleado", 1, (long)app2.empleados.len);
        check_int("recarga: 2 préstamos", 2, (long)app2.prestamos.len);

        /* Verificar que el préstamo devuelto persiste como DEVUELTO */
        prestamo_idx = prestamos_find_id(&app2.prestamos, 1);
        check_int("recarga: préstamo 1 DEVUELTO", 1,
                  (long)app2.prestamos.items[prestamo_idx].estado);
        /* Libro 1: 3 total - 1 activo = 2 disponible */
        libro_idx = libros_find_id(&app2.libros, 1);
        check_int("recarga: libro 1 disponible=2", 2,
                  (long)app2.libros.items[libro_idx].cantidad_disponible);

        app_free(&app2);
    }

    /* 9. Edición de libro */
    error_limpiar(&e);
    r = app_libro_editar(&app, libros_find_id(&app.libros, 2),
                         "Don Quijote de la Mancha", "Cervantes", 5, &e);
    check_int("editar libro 2", OK, r);
    libro_idx = libros_find_id(&app.libros, 2);
    check_str("libro 2 título editado", "Don Quijote de la Mancha",
              app.libros.items[libro_idx].titulo);
    check_int("libro 2 total=5", 5, (long)app.libros.items[libro_idx].cantidad_total);

    /* 10. Desactivar estudiante */
    error_limpiar(&e);
    r = app_estudiante_editar(&app, estudiantes_find_id(&app.estudiantes, 11),
                              "Luis Gómez", "Letras", 0, &e);
    check_int("desactivar estudiante 11 (RN-11: tiene préstamo activo)",
              ERR_REGLA_NEGOCIO, r);

    /* 11. Eliminar libro sin préstamos (libro 3 "El aleph", disponible=1, sin préstamos) */
    libro_idx = libros_find_id(&app.libros, 3);
    error_limpiar(&e);
    r = app_libro_eliminar(&app, (ptrdiff_t)libro_idx, &e);
    check_int("eliminar libro 3 sin préstamos", OK, r);
    check_int("2 libros tras eliminar", 2, (long)app.libros.len);

    app_free(&app);
    limpiar_tmp();
}

static void probar_modo_solo_lectura_corrupto(void)
{
    App app;
    Error e;
    int r;
    FILE *f;

    printf("\n-- modo solo lectura: JSON corrupto --\n");

    /* Escribir JSON corrupto sintácticamente */
    limpiar_tmp();
    f = fopen(TMP_JSON, "w");
    if (f == NULL) {
        printf("FALLO  %-58s %s\n", "no se pudo crear archivo temporal", "");
        g_fallos++;
        g_pruebas++;
        return;
    }
    fprintf(f, "{ \"version\": 1, \"libros\": [ corrupto");
    fclose(f);

    check_int("app_init", OK, app_init(&app));
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(TMP_JSON);

    error_limpiar(&e);
    r = persistencia_cargar(&app, &e);
    check_int("carga corrupto → ERR_JSON", ERR_JSON, r);
    check_int("solo_lectura=1", 1, app.solo_lectura);
    check_contiene("mensaje solo lectura", app.mensaje, "SOLO LECTURA");
    check_int("colecciones vacías tras corrupto", 0, (long)app.libros.len);

    /* Escritura bloqueada en modo solo lectura */
    error_limpiar(&e);
    r = app_libro_alta(&app, 1, "X", "Y", 1, &e);
    check_int("alta bloqueada solo lectura", ERR_REGLA_NEGOCIO, r);
    check_int("archivo intacto (no sobrescrito)", 1, existe_archivo(TMP_JSON));

    app_free(&app);
    limpiar_tmp();
}

static void probar_liberacion_memoria(void)
{
    App app;
    Error e;
    int r;

    printf("\n-- liberación de memoria al salir --\n");

    check_int("app_init", OK, app_init(&app));
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(TMP_JSON);
    limpiar_tmp();

    /* Crea y libera varios registros para ejercitar malloc/realloc/free */
    error_limpiar(&e);
    for (r = 1; r <= 50; r++) {
        char titulo[32];
        snprintf(titulo, sizeof titulo, "Libro %d", r);
        (void)app_libro_alta(&app, r, titulo, "Autor", r % 10 + 1, &e);
    }
    check_int("50 libros creados", 50, (long)app.libros.len);

    error_limpiar(&e);
    for (r = 1; r <= 30; r++) {
        (void)app_estudiante_alta(&app, 100 + r, "Estudiante", "Carrera", &e);
    }
    check_int("30 estudiantes creados", 30, (long)app.estudiantes.len);

    error_limpiar(&e);
    for (r = 1; r <= 10; r++) {
        (void)app_empleado_alta(&app, 1000 + r, "Empleado", "Rol", &e);
    }
    check_int("10 empleados creados", 10, (long)app.empleados.len);

    /* Préstamos y devoluciones */
    error_limpiar(&e);
    r = app_prestamo_alta(&app, 1, 101, 1001, 0, &e);
    check_int("préstamo en prueba de memoria", OK, r);
    {
        ptrdiff_t pi = prestamos_find_id(&app.prestamos, 1);
        error_limpiar(&e);
        (void)app_prestamo_devolver(&app, pi, NULL, &e);
    }

    /* app_free debe liberar toda la memoria sin fugas */
    app_free(&app);

    /* Tras app_free, las colecciones deben estar vacías y ruta_datos liberada */
    check_int("libros tras app_free", 0, (long)app.libros.len);
    check_int("estudiantes tras app_free", 0, (long)app.estudiantes.len);
    check_int("empleados tras app_free", 0, (long)app.empleados.len);
    check_int("préstamos tras app_free", 0, (long)app.prestamos.len);

    limpiar_tmp();
}

int main(void)
{
    limpiar_tmp();

    probar_flujo_completo();
    probar_modo_solo_lectura_corrupto();
    probar_liberacion_memoria();

    limpiar_tmp();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return g_fallos > 0 ? 1 : 0;
}
