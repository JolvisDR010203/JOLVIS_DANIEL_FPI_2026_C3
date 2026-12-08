/* Pruebas de F4: prestamos, disponibilidad, RN-20, devoluciones, plazo por
 * defecto de 23 dias y validacion de fechas.
 */

#include <stdio.h>
#include <string.h>

#include "empleado.h"
#include "error.h"
#include "estudiante.h"
#include "fecha.h"
#include "libro.h"
#include "prestamo.h"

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
        snprintf(detalle, sizeof detalle,
                 "esperado %ld, obtenido %ld", esperado, obtenido);
        fallo(caso, detalle);
    }
}

static void check_str(const char *caso, const char *esperado,
                      const char *obtenido)
{
    g_pruebas++;
    if (obtenido == NULL || strcmp(esperado, obtenido) != 0) {
        char detalle[280];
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
        char detalle[320];
        snprintf(detalle, sizeof detalle, "'%s' no contiene '%s'",
                 (texto != NULL) ? texto : "(null)", fragmento);
        fallo(caso, detalle);
    }
}

typedef struct {
    Libros      libros;
    Estudiantes estudiantes;
    Empleados   empleados;
    Prestamos   prestamos;
} Fixture;

static int fixture_init(Fixture *f)
{
    Error e;

    error_limpiar(&e);

    if (libros_init(&f->libros) != OK ||
        estudiantes_init(&f->estudiantes) != OK ||
        empleados_init(&f->empleados) != OK ||
        prestamos_init(&f->prestamos) != OK) {
        return 0;
    }

    /* Libro 1 con 2 ejemplares y libro 2 con 1. */
    if (libro_crear(&f->libros, "Base de Datos", "Silberschatz", 2, 1,
                    &e) != OK ||
        libro_crear(&f->libros, "Redes", "Tanenbaum", 1, 2, &e) != OK) {
        return 0;
    }
    if (estudiante_crear(&f->estudiantes, "Ana", "Sistemas", 1, &e) != OK ||
        estudiante_crear(&f->estudiantes, "Beto", "Derecho", 2, &e) != OK ||
        estudiante_crear(&f->estudiantes, "Carla", "Arte", 3, &e) != OK) {
        return 0;
    }
    if (empleado_crear(&f->empleados, "Dora", "Bibliotecaria", 1, &e) != OK ||
        empleado_crear(&f->empleados, "Elias", "Auxiliar", 2, &e) != OK) {
        return 0;
    }
    return 1;
}

static void fixture_free(Fixture *f)
{
    prestamos_free(&f->prestamos);
    empleados_free(&f->empleados);
    estudiantes_free(&f->estudiantes);
    libros_free(&f->libros);
}

static int disponible(const Fixture *f, int libro_id)
{
    ptrdiff_t idx = libros_find_id(&f->libros, libro_id);

    if (idx < 0) {
        return -1;
    }
    return f->libros.items[idx].cantidad_disponible;
}

static void pruebas_alta(void)
{
    Fixture f;
    Error e;
    const Prestamo *pr;

    printf("-- alta de prestamos --\n");

    error_limpiar(&e);
    check_int("fixture", 1, fixture_init(&f));

    check_int("prestar libro 1 a Ana", OK,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_int("un prestamo", 1, (long)f.prestamos.len);
    check_int("disponible descontado", 1, disponible(&f, 1));

    pr = prestamos_at_const(&f.prestamos, 0);
    check_int("id asignado", 1, pr->id);
    check_int("estado ACTIVO", PRESTAMO_ACTIVO, pr->estado);
    check_str("devolucion vacia", "", pr->fecha_devolucion);
    check_str("fecha prestamo", "2026-01-10", pr->fecha_prestamo);
    check_str("fecha limite", "2026-02-02", pr->fecha_limite);

    /* RN-20: mismo libro y mismo estudiante. */
    error_limpiar(&e);
    check_int("RN-20 rechaza duplicado", ERR_REGLA_NEGOCIO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-01-11",
                             "2026-02-03", &e));
    check_contiene("mensaje RN-20", e.mensaje, "prestamo activo");
    check_int("sin cambios tras RN-20", 1, disponible(&f, 1));
    check_int("sigue habiendo un prestamo", 1, (long)f.prestamos.len);

    /* Mismo libro, otro estudiante: permitido mientras haya stock. */
    check_int("prestar a Beto", OK,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 2, 2, "2026-01-10",
                             "2026-02-02", &e));
    check_int("disponible cero", 0, disponible(&f, 1));
    check_int("segundo prestamo id 2", 2,
              prestamos_at_const(&f.prestamos, 1)->id);

    /* Sin ejemplares. */
    check_int("sin disponibilidad", ERR_REGLA_NEGOCIO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 3, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_contiene("mensaje sin ejemplares", e.mensaje, "ejemplares");

    fixture_free(&f);
}

static void pruebas_rechazos(void)
{
    Fixture f;
    Error e;

    printf("-- rechazos de prestamo --\n");

    error_limpiar(&e);
    check_int("fixture", 1, fixture_init(&f));

    check_int("libro inexistente", ERR_NO_ENCONTRADO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 99, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_int("estudiante inexistente", ERR_NO_ENCONTRADO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 99, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_int("empleado inexistente", ERR_NO_ENCONTRADO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 99, "2026-01-10",
                             "2026-02-02", &e));
    check_int("libro_id cero", ERR_VALIDACION,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 0, 1, 1, "2026-01-10",
                             "2026-02-02", &e));

    check_int("fecha de prestamo invalida", ERR_VALIDACION,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-13-01",
                             "2026-02-02", &e));
    check_int("fecha limite invalida", ERR_VALIDACION,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-01-10",
                             "2026-02-30", &e));
    check_int("limite anterior al prestamo", ERR_VALIDACION,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-02-02",
                             "2026-01-10", &e));
    check_int("sin cambios", 2, disponible(&f, 1));

    /* Estudiante inactivo (RN-13). */
    f.estudiantes.items[0].activo = 0;
    check_int("estudiante inactivo", ERR_REGLA_NEGOCIO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_contiene("mensaje estudiante inactivo", e.mensaje, "inactivo");
    f.estudiantes.items[0].activo = 1;

    /* Empleado inactivo (RN-13). */
    f.empleados.items[0].activo = 0;
    check_int("empleado inactivo", ERR_REGLA_NEGOCIO,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 1, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_contiene("mensaje empleado inactivo", e.mensaje, "inactivo");
    f.empleados.items[0].activo = 1;

    fixture_free(&f);
}

static void pruebas_devolucion(void)
{
    Fixture f;
    Error e;
    ptrdiff_t idx;

    printf("-- devoluciones --\n");

    error_limpiar(&e);
    check_int("fixture", 1, fixture_init(&f));

    check_int("prestar para devolver", OK,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 2, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    check_int("disponible libro 2", 0, disponible(&f, 2));

    idx = prestamos_find_id(&f.prestamos, 1);
    check_int("fecha de devolucion invalida", ERR_VALIDACION,
              prestamo_devolver(&f.prestamos, &f.libros, idx, "2026-02-30",
                                &e));
    check_int("devolucion anterior al prestamo", ERR_VALIDACION,
              prestamo_devolver(&f.prestamos, &f.libros, idx, "2026-01-09",
                                &e));
    check_int("sigue activo tras errores", PRESTAMO_ACTIVO,
              prestamos_at(&f.prestamos, 0)->estado);
    check_int("disponible intacto", 0, disponible(&f, 2));

    check_int("devolver", OK,
              prestamo_devolver(&f.prestamos, &f.libros, idx, "2026-01-20",
                                &e));
    check_int("estado DEVUELTO", PRESTAMO_DEVUELTO,
              prestamos_at(&f.prestamos, 0)->estado);
    check_str("fecha devolucion", "2026-01-20",
              prestamos_at(&f.prestamos, 0)->fecha_devolucion);
    check_int("disponible restaurado", 1, disponible(&f, 2));

    check_int("devolucion doble", ERR_REGLA_NEGOCIO,
              prestamo_devolver(&f.prestamos, &f.libros, idx, "2026-01-21",
                                &e));
    check_int("prestamo inexistente", ERR_NO_ENCONTRADO,
              prestamo_devolver(&f.prestamos, &f.libros, 9, "2026-01-21",
                                &e));

    /* Tope de inventario: si ya esta completo, no se supera (RN-17). */
    check_int("prestar de nuevo", OK,
              prestamo_crear(&f.prestamos, &f.libros, &f.estudiantes,
                             &f.empleados, 2, 2, 1, "2026-01-11",
                             "2026-02-03", &e));
    check_int("disponible 0", 0, disponible(&f, 2));
    f.libros.items[1].cantidad_disponible = f.libros.items[1].cantidad_total;
    idx = prestamos_find_id(&f.prestamos, 2);
    check_int("devolver en tope", OK,
              prestamo_devolver(&f.prestamos, &f.libros, idx, "2026-01-22",
                                &e));
    check_int("no supera el total", f.libros.items[1].cantidad_total,
              disponible(&f, 2));

    fixture_free(&f);
}

static void pruebas_validar(void)
{
    Prestamo p;

    printf("-- prestamo_validar --\n");

    memset(&p, 0, sizeof p);
    p.id = 1;
    p.libro_id = 1;
    p.estudiante_id = 1;
    p.empleado_id = 1;
    strcpy(p.fecha_prestamo, "2026-01-10");
    strcpy(p.fecha_limite, "2026-02-02");
    p.estado = PRESTAMO_ACTIVO;

    check_int("activo valido", OK, prestamo_validar(&p, NULL));

    p.id = 0;
    check_int("id cero", ERR_VALIDACION, prestamo_validar(&p, NULL));
    p.id = 1;

    p.fecha_limite[0] = 'X';
    check_int("fecha limite invalida", ERR_VALIDACION,
              prestamo_validar(&p, NULL));
    strcpy(p.fecha_limite, "2026-02-02");

    strcpy(p.fecha_limite, "2026-01-09");
    check_int("limite anterior", ERR_VALIDACION, prestamo_validar(&p, NULL));
    strcpy(p.fecha_limite, "2026-02-02");

    strcpy(p.fecha_devolucion, "2026-01-20");
    check_int("activo con devolucion", ERR_VALIDACION,
              prestamo_validar(&p, NULL));

    p.estado = PRESTAMO_DEVUELTO;
    check_int("devuelto valido", OK, prestamo_validar(&p, NULL));

    strcpy(p.fecha_devolucion, "");
    check_int("devuelto sin fecha", ERR_VALIDACION,
              prestamo_validar(&p, NULL));

    strcpy(p.fecha_devolucion, "2026-01-05");
    check_int("devolucion anterior", ERR_VALIDACION,
              prestamo_validar(&p, NULL));

    p.estado = (EstadoPrestamo)7;
    check_int("estado desconocido", ERR_VALIDACION,
              prestamo_validar(&p, NULL));
}

static void pruebas_plazo(void)
{
    char ini[FECHA_BUFFER];
    char lim[FECHA_BUFFER];
    char esperado[FECHA_BUFFER];
    Error e;

    printf("-- plazo por defecto --\n");

    error_limpiar(&e);
    check_int("23 dias desde 2026-01-01", OK,
              prestamo_calcular_limite("2026-01-01", 23, lim, &e));
    check_str("resultado 2026-01-24", "2026-01-24", lim);

    check_int("365 dias", OK,
              prestamo_calcular_limite("2026-01-01", 365, lim, &e));
    check_str("resultado 2027-01-01", "2027-01-01", lim);

    check_int("0 dias", ERR_VALIDACION,
              prestamo_calcular_limite("2026-01-01", 0, lim, &e));
    check_int("366 dias", ERR_VALIDACION,
              prestamo_calcular_limite("2026-01-01", 366, lim, &e));
    check_int("fecha base invalida", ERR_VALIDACION,
              prestamo_calcular_limite("2026-02-30", 23, lim, &e));

    check_int("fechas por defecto", OK,
              prestamo_fechas_por_defecto(PRESTAMO_DIAS_DEFECTO, ini, lim,
                                          &e));
    check_int("fecha de hoy", OK, fecha_hoy(esperado));
    check_str("prestamo = hoy", esperado, ini);
    check_int("limite = hoy + 23", OK,
              fecha_sumar_dias(esperado, 23, esperado));
    check_str("fecha limite + 23", esperado, lim);
}

static void pruebas_vencido(void)
{
    Prestamo p;

    printf("-- prestamos vencidos --\n");

    memset(&p, 0, sizeof p);
    strcpy(p.fecha_prestamo, "2026-01-01");
    strcpy(p.fecha_limite, "2026-01-24");
    p.estado = PRESTAMO_ACTIVO;

    check_int("un dia despues", 1, prestamo_vencido(&p, "2026-01-25"));
    check_int("el mismo dia", 0, prestamo_vencido(&p, "2026-01-24"));
    check_int("antes del limite", 0, prestamo_vencido(&p, "2026-01-10"));
    check_int("hoy invalido", 0, prestamo_vencido(&p, "ayer"));

    p.estado = PRESTAMO_DEVUELTO;
    strcpy(p.fecha_devolucion, "2026-01-20");
    check_int("devuelto no vence", 0, prestamo_vencido(&p, "2026-02-01"));
}

int main(void)
{
    printf("== F4: prestamos ==\n\n");

    pruebas_alta();
    pruebas_rechazos();
    pruebas_devolucion();
    pruebas_validar();
    pruebas_plazo();
    pruebas_vencido();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return (g_fallos == 0) ? 0 : 1;
}
