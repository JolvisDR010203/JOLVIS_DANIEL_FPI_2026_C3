#include "estudiante.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"
#include "validacion.h"

/* --- Coleccion ----------------------------------------------------------- */

int estudiantes_init(Estudiantes *c)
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

void estudiante_free(Estudiante *e)
{
    if (e == NULL) {
        return;
    }
    free(e->nombre);
    free(e->carrera);
    e->nombre = NULL;
    e->carrera = NULL;
}

int estudiantes_push(Estudiantes *c, const Estudiante *v)
{
    char *nombre;
    char *carrera;

    if (c == NULL || v == NULL || v->nombre == NULL || v->carrera == NULL) {
        return ERR_VALIDACION;
    }

    nombre = bib_strdup(v->nombre);
    if (nombre == NULL) {
        return ERR_MEMORIA;
    }
    carrera = bib_strdup(v->carrera);
    if (carrera == NULL) {
        free(nombre);
        return ERR_MEMORIA;
    }

    if (bib_crecer((void **)&c->items, &c->cap, c->len + 1,
                   sizeof *c->items) != OK) {
        free(nombre);
        free(carrera);
        return ERR_MEMORIA;
    }

    c->items[c->len].id = v->id;
    c->items[c->len].nombre = nombre;
    c->items[c->len].carrera = carrera;
    c->items[c->len].activo = (v->activo != 0) ? 1 : 0;
    c->len++;
    return OK;
}

Estudiante *estudiantes_at(Estudiantes *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

const Estudiante *estudiantes_at_const(const Estudiantes *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

ptrdiff_t estudiantes_find_id(const Estudiantes *c, int id)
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

int estudiantes_remove_at(Estudiantes *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return ERR_VALIDACION;
    }

    estudiante_free(&c->items[i]);
    if (i + 1 < c->len) {
        memmove(&c->items[i], &c->items[i + 1],
                (c->len - i - 1) * sizeof *c->items);
    }
    c->len--;
    return OK;
}

void estudiantes_free(Estudiantes *c)
{
    size_t i;

    if (c == NULL) {
        return;
    }
    for (i = 0; i < c->len; i++) {
        estudiante_free(&c->items[i]);
    }
    free(c->items);
    c->items = NULL;
    c->len = 0;
    c->cap = 0;
}

int estudiantes_next_id(const Estudiantes *c)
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

int estudiante_validar(const Estudiante *es, Error *err)
{
    if (es == NULL) {
        error_set(err, ERR_VALIDACION, "el estudiante no puede ser nulo");
        return ERR_VALIDACION;
    }
    if (es->id <= 0) {
        error_set(err, ERR_VALIDACION,
                  "el id del estudiante debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (validacion_texto(es->nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(es->carrera, "carrera", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (es->activo != 0 && es->activo != 1) {
        error_set(err, ERR_VALIDACION, "el campo activo debe ser 0 o 1");
        return ERR_VALIDACION;
    }
    return OK;
}

int estudiante_crear(Estudiantes *c, const char *nombre, const char *carrera,
                     int id, Error *err)
{
    Estudiante nuevo;
    int r;

    if (c == NULL) {
        error_set(err, ERR_VALIDACION, "la coleccion de estudiantes es nula");
        return ERR_VALIDACION;
    }
    if (id <= 0) {
        error_set(err, ERR_VALIDACION,
                  "el id del estudiante debe ser mayor que cero");
        return ERR_VALIDACION;
    }
    if (validacion_texto(nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(carrera, "carrera", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (estudiantes_find_id(c, id) >= 0) {
        error_set(err, ERR_DUPLICADO,
                  "ya existe un estudiante con el id %d", id);
        return ERR_DUPLICADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = id;
    nuevo.nombre = (char *)nombre;
    nuevo.carrera = (char *)carrera;
    nuevo.activo = 1;

    r = estudiantes_push(c, &nuevo);
    if (r != OK) {
        error_set(err, ERR_MEMORIA, "sin memoria para agregar el estudiante");
        return ERR_MEMORIA;
    }

    error_limpiar(err);
    return OK;
}

int estudiante_editar(Estudiantes *c, const Prestamos *p, ptrdiff_t idx,
                      const Estudiante *nuevo, Error *err)
{
    Estudiante *actual;
    char *nombre;
    char *carrera;

    if (c == NULL || nuevo == NULL || idx < 0 ||
        (size_t)idx >= c->len) {
        error_set(err, ERR_NO_ENCONTRADO, "estudiante no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    actual = &c->items[idx];

    if (validacion_texto(nuevo->nombre, "nombre", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (validacion_texto(nuevo->carrera, "carrera", BIB_TEXTO_MAX, err) != OK) {
        return ERR_VALIDACION;
    }
    if (nuevo->activo != 0 && nuevo->activo != 1) {
        error_set(err, ERR_VALIDACION, "el campo activo debe ser 0 o 1");
        return ERR_VALIDACION;
    }
    if (actual->activo == 1 && nuevo->activo == 0 &&
        estudiante_tiene_prestamos_activos(p, actual->id)) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "no se puede desactivar un estudiante con prestamos activos");
        return ERR_REGLA_NEGOCIO;
    }

    nombre = bib_strdup(nuevo->nombre);
    if (nombre == NULL) {
        error_set(err, ERR_MEMORIA, "sin memoria para editar el estudiante");
        return ERR_MEMORIA;
    }
    carrera = bib_strdup(nuevo->carrera);
    if (carrera == NULL) {
        free(nombre);
        error_set(err, ERR_MEMORIA, "sin memoria para editar el estudiante");
        return ERR_MEMORIA;
    }

    free(actual->nombre);
    free(actual->carrera);
    actual->nombre = nombre;
    actual->carrera = carrera;
    actual->activo = nuevo->activo;
    /* El id nunca cambia al editar (RN-01). */

    error_limpiar(err);
    return OK;
}

int estudiante_eliminar(Estudiantes *c, const Prestamos *p, ptrdiff_t idx,
                        Error *err)
{
    size_t i;

    if (c == NULL || idx < 0 || (size_t)idx >= c->len) {
        error_set(err, ERR_NO_ENCONTRADO, "estudiante no encontrado");
        return ERR_NO_ENCONTRADO;
    }

    if (p != NULL) {
        for (i = 0; i < p->len; i++) {
            if (p->items[i].estudiante_id == c->items[idx].id) {
                error_set(err, ERR_REGLA_NEGOCIO,
                          "el estudiante tiene prestamos registrados; "
                          "considere desactivarlo");
                return ERR_REGLA_NEGOCIO;
            }
        }
    }

    return estudiantes_remove_at(c, (size_t)idx);
}

int estudiante_tiene_prestamos_activos(const Prestamos *p, int estudiante_id)
{
    size_t i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < p->len; i++) {
        if (p->items[i].estudiante_id == estudiante_id &&
            p->items[i].estado == PRESTAMO_ACTIVO) {
            return 1;
        }
    }
    return 0;
}
