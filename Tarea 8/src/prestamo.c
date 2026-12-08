#include "prestamo.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "libro.h"
#include "util.h"

/* --- Coleccion ----------------------------------------------------------- */

int prestamos_init(Prestamos *c)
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

void prestamo_free(Prestamo *p)
{
    (void)p; /* el prestamo no posee memoria dinamica */
}

int prestamos_push(Prestamos *c, const Prestamo *v)
{
    if (c == NULL || v == NULL) {
        return ERR_VALIDACION;
    }

    if (bib_crecer((void **)&c->items, &c->cap, c->len + 1,
                   sizeof *c->items) != OK) {
        return ERR_MEMORIA;
    }

    c->items[c->len] = *v;
    c->len++;
    return OK;
}

Prestamo *prestamos_at(Prestamos *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

const Prestamo *prestamos_at_const(const Prestamos *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return NULL;
    }
    return &c->items[i];
}

ptrdiff_t prestamos_find_id(const Prestamos *c, int id)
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

int prestamos_remove_at(Prestamos *c, size_t i)
{
    if (c == NULL || i >= c->len) {
        return ERR_VALIDACION;
    }

    if (i + 1 < c->len) {
        memmove(&c->items[i], &c->items[i + 1],
                (c->len - i - 1) * sizeof *c->items);
    }
    c->len--;
    return OK;
}

void prestamos_free(Prestamos *c)
{
    if (c == NULL) {
        return;
    }
    free(c->items);
    c->items = NULL;
    c->len = 0;
    c->cap = 0;
}

int prestamos_next_id(const Prestamos *c)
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

int prestamo_validar(const Prestamo *p, Error *e)
{
    if (p == NULL) {
        error_set(e, ERR_VALIDACION, "el prestamo no puede ser nulo");
        return ERR_VALIDACION;
    }
    if (p->id <= 0 || p->libro_id <= 0 || p->estudiante_id <= 0 ||
        p->empleado_id <= 0) {
        error_set(e, ERR_VALIDACION,
                  "los identificadores del prestamo deben ser mayores que cero");
        return ERR_VALIDACION;
    }
    if (!fecha_valida(p->fecha_prestamo)) {
        error_set(e, ERR_VALIDACION,
                  "la fecha de prestamo no es valida");
        return ERR_VALIDACION;
    }
    if (!fecha_valida(p->fecha_limite)) {
        error_set(e, ERR_VALIDACION,
                  "la fecha limite no es valida");
        return ERR_VALIDACION;
    }
    if (fecha_comparar(p->fecha_limite, p->fecha_prestamo) < 0) {
        error_set(e, ERR_VALIDACION,
                  "la fecha limite es anterior a la fecha de prestamo");
        return ERR_VALIDACION;
    }

    if (p->estado == PRESTAMO_ACTIVO) {
        if (p->fecha_devolucion[0] != '\0') {
            error_set(e, ERR_VALIDACION,
                      "un prestamo activo no puede tener fecha de devolucion");
            return ERR_VALIDACION;
        }
    } else if (p->estado == PRESTAMO_DEVUELTO) {
        if (!fecha_valida(p->fecha_devolucion)) {
            error_set(e, ERR_VALIDACION,
                      "la fecha de devolucion no es valida");
            return ERR_VALIDACION;
        }
        if (fecha_comparar(p->fecha_devolucion, p->fecha_prestamo) < 0) {
            error_set(e, ERR_VALIDACION,
                      "la devolucion es anterior al prestamo");
            return ERR_VALIDACION;
        }
    } else {
        error_set(e, ERR_VALIDACION, "estado de prestamo desconocido");
        return ERR_VALIDACION;
    }

    return OK;
}

int prestamo_activo_duplicado(const Prestamos *p, int libro_id,
                              int estudiante_id)
{
    size_t i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < p->len; i++) {
        if (p->items[i].estado == PRESTAMO_ACTIVO &&
            p->items[i].libro_id == libro_id &&
            p->items[i].estudiante_id == estudiante_id) {
            return 1;
        }
    }
    return 0;
}

int prestamo_crear(Prestamos *p, Libros *l, const Estudiantes *e,
                   const Empleados *m, int libro_id, int estudiante_id,
                   int empleado_id, const char *f_ini, const char *f_lim,
                   Error *err)
{
    ptrdiff_t il;
    ptrdiff_t ie;
    ptrdiff_t im;
    Libro *libro;
    const Estudiante *est;
    const Empleado *emp;
    Prestamo nuevo;
    int r;

    if (p == NULL || l == NULL || e == NULL || m == NULL) {
        error_set(err, ERR_VALIDACION, "colecciones nulas al prestar");
        return ERR_VALIDACION;
    }
    if (libro_id <= 0 || estudiante_id <= 0 || empleado_id <= 0) {
        error_set(err, ERR_VALIDACION,
                  "los identificadores deben ser mayores que cero");
        return ERR_VALIDACION;
    }
    if (f_ini == NULL || f_lim == NULL) {
        error_set(err, ERR_VALIDACION, "faltan las fechas del prestamo");
        return ERR_VALIDACION;
    }

    il = libros_find_id(l, libro_id);
    if (il < 0) {
        error_set(err, ERR_NO_ENCONTRADO, "el libro %d no existe", libro_id);
        return ERR_NO_ENCONTRADO;
    }
    ie = estudiantes_find_id(e, estudiante_id);
    if (ie < 0) {
        error_set(err, ERR_NO_ENCONTRADO, "el estudiante %d no existe",
                  estudiante_id);
        return ERR_NO_ENCONTRADO;
    }
    im = empleados_find_id(m, empleado_id);
    if (im < 0) {
        error_set(err, ERR_NO_ENCONTRADO, "el empleado %d no existe",
                  empleado_id);
        return ERR_NO_ENCONTRADO;
    }

    libro = libros_at(l, (size_t)il);
    est = estudiantes_at_const(e, (size_t)ie);
    emp = empleados_at_const(m, (size_t)im);

    if (libro->cantidad_disponible <= 0) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "no hay ejemplares disponibles del libro %d", libro_id);
        return ERR_REGLA_NEGOCIO;
    }
    if (est->activo != 1) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "el estudiante %d esta inactivo", estudiante_id);
        return ERR_REGLA_NEGOCIO;
    }
    if (emp->activo != 1) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "el empleado %d esta inactivo", empleado_id);
        return ERR_REGLA_NEGOCIO;
    }

    if (!fecha_valida(f_ini) || !fecha_valida(f_lim)) {
        error_set(err, ERR_VALIDACION, "las fechas del prestamo no son validas");
        return ERR_VALIDACION;
    }
    if (fecha_comparar(f_lim, f_ini) < 0) {
        error_set(err, ERR_VALIDACION,
                  "la fecha limite es anterior a la fecha de prestamo");
        return ERR_VALIDACION;
    }

    if (prestamo_activo_duplicado(p, libro_id, estudiante_id)) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "El estudiante ya tiene un prestamo activo de este libro");
        return ERR_REGLA_NEGOCIO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = prestamos_next_id(p);
    nuevo.libro_id = libro_id;
    nuevo.estudiante_id = estudiante_id;
    nuevo.empleado_id = empleado_id;
    bib_strlcpy(nuevo.fecha_prestamo, f_ini, FECHA_BUFFER);
    bib_strlcpy(nuevo.fecha_limite, f_lim, FECHA_BUFFER);
    nuevo.fecha_devolucion[0] = '\0';
    nuevo.estado = PRESTAMO_ACTIVO;

    r = prestamos_push(p, &nuevo);
    if (r != OK) {
        error_set(err, ERR_MEMORIA, "sin memoria para registrar el prestamo");
        return ERR_MEMORIA;
    }

    /* Solo se descuenta cuando el alta tuvo exito (rollback implicito). */
    libro->cantidad_disponible--;
    error_limpiar(err);
    return OK;
}

int prestamo_devolver(Prestamos *p, Libros *l, ptrdiff_t idx,
                      const char *f_dev, Error *err)
{
    Prestamo *pr;
    ptrdiff_t il;
    Libro *libro;

    if (p == NULL || idx < 0 || (size_t)idx >= p->len) {
        error_set(err, ERR_NO_ENCONTRADO, "prestamo no encontrado");
        return ERR_NO_ENCONTRADO;
    }
    if (l == NULL) {
        error_set(err, ERR_VALIDACION, "la coleccion de libros es nula");
        return ERR_VALIDACION;
    }

    pr = &p->items[idx];

    if (pr->estado != PRESTAMO_ACTIVO) {
        error_set(err, ERR_REGLA_NEGOCIO,
                  "el prestamo %d ya fue devuelto", pr->id);
        return ERR_REGLA_NEGOCIO;
    }
    if (!fecha_valida(f_dev)) {
        error_set(err, ERR_VALIDACION,
                  "la fecha de devolucion no es valida");
        return ERR_VALIDACION;
    }
    if (fecha_comparar(f_dev, pr->fecha_prestamo) < 0) {
        error_set(err, ERR_VALIDACION,
                  "la devolucion es anterior al prestamo");
        return ERR_VALIDACION;
    }

    il = libros_find_id(l, pr->libro_id);
    if (il < 0) {
        error_set(err, ERR_NO_ENCONTRADO,
                  "el libro %d del prestamo no existe", pr->libro_id);
        return ERR_NO_ENCONTRADO;
    }

    pr->estado = PRESTAMO_DEVUELTO;
    bib_strlcpy(pr->fecha_devolucion, f_dev, FECHA_BUFFER);

    libro = libros_at(l, (size_t)il);
    if (libro->cantidad_disponible < libro->cantidad_total) {
        libro->cantidad_disponible++;
    }
    /* Si ya estaba en el tope se mantiene, corrigiendo la inconsistencia
     * (RN-17). */

    error_limpiar(err);
    return OK;
}

int prestamo_calcular_limite(const char *fecha_prestamo, int dias,
                             char out[FECHA_BUFFER], Error *e)
{
    if (dias < PRESTAMO_DIAS_MIN || dias > PRESTAMO_DIAS_MAX) {
        error_set(e, ERR_VALIDACION,
                  "el plazo debe estar entre %d y %d dias",
                  PRESTAMO_DIAS_MIN, PRESTAMO_DIAS_MAX);
        return ERR_VALIDACION;
    }
    if (fecha_sumar_dias(fecha_prestamo, dias, out) != OK) {
        error_set(e, ERR_VALIDACION,
                  "no se pudo calcular la fecha limite del prestamo");
        return ERR_VALIDACION;
    }
    return OK;
}

int prestamo_fechas_por_defecto(int dias, char f_ini[FECHA_BUFFER],
                                char f_lim[FECHA_BUFFER], Error *e)
{
    if (fecha_hoy(f_ini) != OK) {
        error_set(e, ERR_IO, "no se pudo obtener la fecha actual");
        return ERR_IO;
    }
    return prestamo_calcular_limite(f_ini, dias, f_lim, e);
}

int prestamo_vencido(const Prestamo *p, const char *hoy)
{
    if (p == NULL || hoy == NULL || p->estado != PRESTAMO_ACTIVO) {
        return 0;
    }
    if (!fecha_valida(hoy)) {
        return 0;
    }
    return fecha_comparar(p->fecha_limite, hoy) < 0;
}
