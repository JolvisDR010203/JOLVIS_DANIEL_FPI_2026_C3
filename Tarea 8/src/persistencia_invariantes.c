#include "persistencia.h"

#include "empleado.h"
#include "estudiante.h"
#include "libro.h"
#include "prestamo.h"
#include "validacion.h"

/* --- Invariantes --------------------------------------------------------- */

int persistencia_validar_referencias(const App *app, Error *e)
{
    size_t i;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo");
        return ERR_VALIDACION;
    }

    for (i = 0; i < app->prestamos.len; i++) {
        const Prestamo *p = &app->prestamos.items[i];

        if (libros_find_id(&app->libros, p->libro_id) < 0) {
            error_set(e, ERR_JSON,
                      "INV-04: prestamos[%lu].libro_id %d no existe",
                      (unsigned long)i, p->libro_id);
            return ERR_JSON;
        }
        if (estudiantes_find_id(&app->estudiantes, p->estudiante_id) < 0) {
            error_set(e, ERR_JSON,
                      "INV-04: prestamos[%lu].estudiante_id %d no existe",
                      (unsigned long)i, p->estudiante_id);
            return ERR_JSON;
        }
        if (empleados_find_id(&app->empleados, p->empleado_id) < 0) {
            error_set(e, ERR_JSON,
                      "INV-04: prestamos[%lu].empleado_id %d no existe",
                      (unsigned long)i, p->empleado_id);
            return ERR_JSON;
        }
    }
    return OK;
}

int persistencia_verificar(const App *app, Error *e)
{
    Error local;
    size_t i;
    size_t j;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo");
        return ERR_VALIDACION;
    }

    if (!ids_unicos_libros(&app->libros)) {
        error_set(e, ERR_JSON, "INV-01: ids duplicados o invalidos en libros");
        return ERR_JSON;
    }
    if (!ids_unicos_estudiantes(&app->estudiantes)) {
        error_set(e, ERR_JSON,
                  "INV-01: ids duplicados o invalidos en estudiantes");
        return ERR_JSON;
    }
    if (!ids_unicos_empleados(&app->empleados)) {
        error_set(e, ERR_JSON,
                  "INV-01: ids duplicados o invalidos en empleados");
        return ERR_JSON;
    }
    if (!ids_unicos_prestamos(&app->prestamos)) {
        error_set(e, ERR_JSON,
                  "INV-01: ids duplicados o invalidos en prestamos");
        return ERR_JSON;
    }

    for (i = 0; i < app->libros.len; i++) {
        error_limpiar(&local);
        if (libro_validar(&app->libros.items[i], &local) != OK) {
            error_set(e, ERR_JSON, "INV-02: libro %d: %s",
                      app->libros.items[i].id, local.mensaje);
            return ERR_JSON;
        }
    }
    for (i = 0; i < app->estudiantes.len; i++) {
        error_limpiar(&local);
        if (estudiante_validar(&app->estudiantes.items[i], &local) != OK) {
            error_set(e, ERR_JSON, "estudiante %d: %s",
                      app->estudiantes.items[i].id, local.mensaje);
            return ERR_JSON;
        }
    }
    for (i = 0; i < app->empleados.len; i++) {
        error_limpiar(&local);
        if (empleado_validar(&app->empleados.items[i], &local) != OK) {
            error_set(e, ERR_JSON, "empleado %d: %s",
                      app->empleados.items[i].id, local.mensaje);
            return ERR_JSON;
        }
    }
    for (i = 0; i < app->prestamos.len; i++) {
        error_limpiar(&local);
        if (prestamo_validar(&app->prestamos.items[i], &local) != OK) {
            error_set(e, ERR_JSON, "INV-05/06: prestamo %d: %s",
                      app->prestamos.items[i].id, local.mensaje);
            return ERR_JSON;
        }
    }

    if (persistencia_validar_referencias(app, e) != OK) {
        return ERR_JSON;
    }

    for (i = 0; i < app->libros.len; i++) {
        const Libro *l = &app->libros.items[i];
        int activos = libro_prestados_activos(&app->prestamos, l->id);

        if (l->cantidad_disponible != l->cantidad_total - activos) {
            error_set(e, ERR_JSON,
                      "INV-03: inventario inconsistente del libro %d "
                      "(disponible %d, total %d, activos %d)",
                      l->id, l->cantidad_disponible, l->cantidad_total,
                      activos);
            return ERR_JSON;
        }
    }

    for (i = 0; i < app->prestamos.len; i++) {
        const Prestamo *a = &app->prestamos.items[i];

        if (a->estado != PRESTAMO_ACTIVO) {
            continue;
        }
        for (j = i + 1; j < app->prestamos.len; j++) {
            const Prestamo *b = &app->prestamos.items[j];

            if (b->estado == PRESTAMO_ACTIVO &&
                a->libro_id == b->libro_id &&
                a->estudiante_id == b->estudiante_id) {
                error_set(e, ERR_JSON,
                          "INV-07: prestamos %d y %d comparten libro %d y "
                          "estudiante %d",
                          a->id, b->id, a->libro_id, a->estudiante_id);
                return ERR_JSON;
            }
        }
    }

    return OK;
}
