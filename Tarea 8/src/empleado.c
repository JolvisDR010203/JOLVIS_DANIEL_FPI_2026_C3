#include "empleado.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"
#include "validacion.h"

/* --- Coleccion ----------------------------------------------------------- */

int empleados_init(Empleados *c)
{
    if (c == NULL) {
        return ERR_VALIDACION;
    }

    c->items = NULL;
    c->len = 0;
    c->cap = 0;

    if (bib_crecer((void **)&c->items, &c->cap, 1, sizeof *c->items) != OK) {
        return ERR_MEMORIA;
    }
    return OK;
}

void empleado_free(Empleado *e)
{
    if (e == NULL) {
        return;
    }
    free(e->nombre);
    free(e->rol);
    e->nombre = NULL;
    e->rol = NULL;
}

int empleados_push(Empleados *c, const Empleado *v)
{
    char *nombre;
    char *rol;

    if (c == NULL || v == NULL || v->nombre == NULL || v->rol == NULL) {
        return ERR_VALIDACION;
    }

    nombre = bib_strdup(v->nombre);
    if (nombre == NULL) {
        return ERR_MEMORIA;
    }
    rol = bib_strdup(v->rol);
    if (rol == NULL) {
        free(nombre);
        return ERR_MEMORIA;
    }

    if (bib_crecer((void **)&c->items, &c->cap, c->len + 1,
                   sizeof *c->items) != OK) {
        free(nombre);
        free(rol);
        return ERR_MEMORIA;
    }

    c->items[c->len].id = v->id;
    c->items[c->len].nombre = nombre;
    c->items[c->len].rol = rol;
    c->items[c->len].activo = (v->activo != 0) ? 1 : 0;
    c->len++;
    return OK;
}

Empleado *empleados_at(Empleados *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

const Empleado *empleados_at_const(const Empleados *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

ptrdiff_t empleados_find_id(const Empleados *c, int id)
{
    size_t i;

    if (c == NULL) {
        return -1;
    }
    for (i = 0; i < c->len; i++) {
        if (c->items[i].id == id) {
            return (ptrdiff_t)i;
        }
    }
    return -1;
}

int empleados_remove_at(Empleados *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return ERR_VALIDACION;
    }

    empleado_free(&c->items[i]);
    if (i + 1 < c->len) {
        memmove(&c->items[i], &c->items[i + 1],
                (c->len - i - 1) * sizeof *c->items);
    }
    c->len--;
    return OK;
}

void empleados_free(Empleados *c)
{
    size_t i;

    if (c == NULL) {
        return;
    }
    for (i = 0; i < c->len; i++) {
        empleado_free(&c->items[i]);
    }
    free(c->items);
    c->items = NULL;
    c->len = 0;
    c->cap = 0;
}

int empleados_next_id(const Empleados *c)
{
    size_t i;
    int maximo = 0;

    if (c == NULL) {
        return 1;
    }
    for (i = 0; i < c->len; i++) {
        if (c->items[i].id > maximo) {
            maximo = c->items[i].id;
        }
    }
    return (maximo < INT_MAX) ? maximo + 1 : INT_MAX;
}

/* --- Reglas -------------------------------------------------------------- */

int empleado_validar(const Empleado *em, Error *err)
{
    if (em == NULL) {
        error_set(err, ERR_VALIDACION, "el empleado no puede ser nulo");
        return ERR_VALIDACION;
    }
    if (em->id <= 0) {
        error_set(err, ERR_VALIDACION,
                  "el id del empleado debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (validacion_texto(em->nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(em->rol, "rol", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (em->activo != 0 && em->activo != 1) {
        error_set(err, ERR_VALIDACION, "el campo activo debe ser 0 o 1");
        return ERR_VALIDACION;
    }
    return OK;
}

int empleado_crear(Empleados *c, const char *nombre, const char *rol, int id,
                   Error *err)
{
    Empleado nuevo;
    int r;

    if (c == NULL) {
        error_set(err, ERR_VALIDACION, "la coleccion de empleados es nula");
        return ERR_VALIDACION;
    }
    if (id <= 0) {
        error_set(err, ERR_VALIDACION,
                  "el id del empleado debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (validacion_texto(nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(rol, "rol", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (empleados_find_id(c, id) >= 0) {
        error_set(err, ERR_DUPLICADO,
                  "ya existe un empleado con el id %d", id);
        return ERR_DUPLICADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = id;
    nuevo.nombre = (char *)nombre;
    nuevo.rol = (char *)rol;
    nuevo.activo = 1;

    r = empleados_push(c, &nuevo);
    if (r != OK) {
        error_set(err, ERR_MEMORIA, "sin memoria para agregar el empleado");
        return ERR_MEMORIA;
    }

    error_limpiar(err);
    return OK;
}

int empleado_editar(Empleados *c, const Prestamos *p, ptrdiff_t idx,
                    const Empleado *nuevo, Error *err)
{
    Empleado *actual;
    char *nombre;
    char *rol;

    if (c == NULL || nuevo == NULL || idx < 0 ||
        (size_t)idx >= c->len) {
        error_set(err, ERR_NO_ENCONTRADO, "empleado no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    actual = &c->items[idx];

    if (validacion_texto(nuevo->nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(nuevo->rol, "rol", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (nuevo->activo != 0 && nuevo->activo != 1) {
        error_set(err, ERR_VALIDACION, "el campo activo debe ser 0 o 1");
        return ERR_VALIDACION;
    }
    if (actual->activo == 1 && nuevo->activo == 0 &&
        empleado_tiene_prestamos_activos(p, actual->id)) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "no se puede desactivar un empleado con prestamos activos");
        return ERR_REGLA_NEGOCIO;
    }

    nombre = bib_strdup(nuevo->nombre);
    if (nombre == NULL) {
        error_set(err, ERR_MEMORIA, "sin memoria para editar el empleado");
        return ERR_MEMORIA;
    }
    rol = bib_strdup(nuevo->rol);
    if (rol == NULL) {
        free(nombre);
        error_set(err, ERR_MEMORIA, "sin memoria para editar el empleado");
        return ERR_MEMORIA;
    }

    free(actual->nombre);
    free(actual->rol);
    actual->nombre = nombre;
    actual->rol = rol;
    actual->activo = nuevo->activo;
    /* El id nunca cambia al editar (RN-01). */

    error_limpiar(err);
    return OK;
}

int empleado_eliminar(Empleados *c, const Prestamos *p, ptrdiff_t idx,
                      Error *err)
{
    size_t i;

    if (c == NULL || idx < 0 || (size_t)idx >= c->len) {
        error_set(err, ERR_NO_ENCONTRADO, "empleado no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    if (p != NULL) {
        for (i = 0; i < p->len; i++) {
            if (p->items[i].empleado_id == c->items[idx].id) {
                error_set(err, ERR_REGLA_NEGOCIO,
                          "el empleado tiene prestamos registrados; "
                          "considere desactivarlo");
                return ERR_REGLA_NEGOCIO;
            }
        }
    }

    return empleados_remove_at(c, (size_t)idx);
}

int empleado_tiene_prestamos_activos(const Prestamos *p, int empleado_id)
{
    size_t i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < p->len; i++) {
        if (p->items[i].empleado_id == empleado_id &&
            p->items[i].estado == PRESTAMO_ACTIVO) {
            return 1;
        }
    }
    return 0;
}
