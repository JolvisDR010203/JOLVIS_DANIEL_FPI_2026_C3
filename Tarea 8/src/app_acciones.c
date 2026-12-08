#include "app_acciones.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "libro.h"
#include "persistencia.h"
#include "prestamo.h"
#include "util.h"
#include "validacion.h"

/* --- Mensajes ------------------------------------------------------------ */

void app_mensaje(App *app, const char *texto)
{
    if (app == NULL) {
        return;
    }
    bib_strlcpy(app->mensaje, (texto != NULL) ? texto : "", BIB_MENSAJE_MAX);
}

void app_error(App *app, const Error *e)
{
    if (app == NULL || e == NULL) {
        return;
    }

    if (e->linea > 0) {
        snprintf(app->mensaje, sizeof app->mensaje,
                 "Error: %.150s (%.30s linea %d col %d)", e->mensaje,
                 error_codigo_nombre(e->codigo), e->linea, e->columna);
    } else {
        snprintf(app->mensaje, sizeof app->mensaje, "Error: %.180s (%.40s)",
                 e->mensaje, error_codigo_nombre(e->codigo));
    }
}

/* --- Politica de escritura ---------------------------------------------- */

int app_escribible(App *app, Error *e)
{
    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo");
        return 0;
    }
    if (app->solo_lectura) {
        error_set(e, ERR_REGLA_NEGOCIO, "archivo en solo lectura");
        app_error(app, e);
        return 0;
    }
    return 1;
}

int app_guardar_manual(App *app, Error *e)
{
    int r;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo");
        return ERR_VALIDACION;
    }

    r = persistencia_guardar_manual(app, e);
    if (r == OK) {
        app_mensaje(app, "Guardado");
    } else {
        app_error(app, e);
    }
    return r;
}

int app_confirmar_cambio(App *app, Error *e)
{
    int r;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo");
        return ERR_VALIDACION;
    }

    app->hay_cambios = 1;
    r = persistencia_autoguardar(app, e);
    if (r == OK) {
        app_mensaje(app, "Guardado automatico");
    } else {
        app_error(app, e);
    }
    return r;
}

void app_ajustar_seleccion(App *app)
{
    size_t total;
    int maximo;

    if (app == NULL) {
        return;
    }

    total = app_total_visible(app, app->vista_actual);
    if (total == 0) {
        app->fila_tabla = 0;
        app->offset_tabla = 0;
        return;
    }

    maximo = (int)total - 1;
    if (app->fila_tabla < 0) {
        app->fila_tabla = 0;
    }
    if (app->fila_tabla > maximo) {
        app->fila_tabla = maximo;
    }
    if (app->offset_tabla < 0) {
        app->offset_tabla = 0;
    }
    if (app->offset_tabla > app->fila_tabla) {
        app->offset_tabla = app->fila_tabla;
    }
}

/* --- Libros -------------------------------------------------------------- */

int app_libro_alta(App *app, int id, const char *titulo, const char *autor,
                   int total, Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = libro_crear(&app->libros, titulo, autor, total, id, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_libro_editar(App *app, ptrdiff_t idx, const char *titulo,
                     const char *autor, int total, Error *e)
{
    Libro nuevo;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }
    if (idx < 0 || (size_t)idx >= app->libros.len) {
        error_set(e, ERR_NO_ENCONTRADO, "libro no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = app->libros.items[idx].id;
    nuevo.titulo = (char *)titulo;
    nuevo.autor = (char *)autor;
    nuevo.cantidad_total = total;

    r = libro_editar(&app->libros, idx, &nuevo, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_libro_eliminar(App *app, ptrdiff_t idx, Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = libro_eliminar(&app->libros, &app->prestamos, idx, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    app_ajustar_seleccion(app);
    return OK;
}

int app_libro_desactivar(App *app, ptrdiff_t idx, Error *e)
{
    const Libro *actual;

    if (idx < 0 || (size_t)idx >= app->libros.len) {
        error_set(e, ERR_NO_ENCONTRADO, "libro no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    actual = &app->libros.items[idx];
    return app_libro_editar(app, idx, actual->titulo, actual->autor, 0, e);
}

/* --- Estudiantes --------------------------------------------------------- */

int app_estudiante_alta(App *app, int id, const char *nombre,
                        const char *carrera, Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = estudiante_crear(&app->estudiantes, nombre, carrera, id, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_estudiante_editar(App *app, ptrdiff_t idx, const char *nombre,
                          const char *carrera, int activo, Error *e)
{
    Estudiante nuevo;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }
    if (idx < 0 || (size_t)idx >= app->estudiantes.len) {
        error_set(e, ERR_NO_ENCONTRADO, "estudiante no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = app->estudiantes.items[idx].id;
    nuevo.nombre = (char *)nombre;
    nuevo.carrera = (char *)carrera;
    nuevo.activo = activo;

    r = estudiante_editar(&app->estudiantes, &app->prestamos, idx, &nuevo, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_estudiante_eliminar(App *app, ptrdiff_t idx, Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = estudiante_eliminar(&app->estudiantes, &app->prestamos, idx, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    app_ajustar_seleccion(app);
    return OK;
}

int app_estudiante_desactivar(App *app, ptrdiff_t idx, Error *e)
{
    const Estudiante *actual;

    if (idx < 0 || (size_t)idx >= app->estudiantes.len) {
        error_set(e, ERR_NO_ENCONTRADO, "estudiante no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    actual = &app->estudiantes.items[idx];
    return app_estudiante_editar(app, idx, actual->nombre, actual->carrera, 0,
                                 e);
}

/* --- Empleados ----------------------------------------------------------- */

int app_empleado_alta(App *app, int id, const char *nombre, const char *rol,
                      Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = empleado_crear(&app->empleados, nombre, rol, id, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_empleado_editar(App *app, ptrdiff_t idx, const char *nombre,
                        const char *rol, int activo, Error *e)
{
    Empleado nuevo;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }
    if (idx < 0 || (size_t)idx >= app->empleados.len) {
        error_set(e, ERR_NO_ENCONTRADO, "empleado no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    memset(&nuevo, 0, sizeof nuevo);
    nuevo.id = app->empleados.items[idx].id;
    nuevo.nombre = (char *)nombre;
    nuevo.rol = (char *)rol;
    nuevo.activo = activo;

    r = empleado_editar(&app->empleados, &app->prestamos, idx, &nuevo, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_empleado_eliminar(App *app, ptrdiff_t idx, Error *e)
{
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    r = empleado_eliminar(&app->empleados, &app->prestamos, idx, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    app_ajustar_seleccion(app);
    return OK;
}

int app_empleado_desactivar(App *app, ptrdiff_t idx, Error *e)
{
    const Empleado *actual;

    if (idx < 0 || (size_t)idx >= app->empleados.len) {
        error_set(e, ERR_NO_ENCONTRADO, "empleado no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    actual = &app->empleados.items[idx];
    return app_empleado_editar(app, idx, actual->nombre, actual->rol, 0, e);
}

/* --- Prestamos ----------------------------------------------------------- */

int app_prestamo_alta(App *app, int libro_id, int estudiante_id,
                      int empleado_id, int dias, Error *e)
{
    char f_ini[FECHA_BUFFER];
    char f_lim[FECHA_BUFFER];
    int plazo;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    plazo = (dias > 0) ? dias : app->dias_prestamo;
    r = prestamo_fechas_por_defecto(plazo, f_ini, f_lim, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    r = prestamo_crear(&app->prestamos, &app->libros, &app->estudiantes,
                       &app->empleados, libro_id, estudiante_id, empleado_id,
                       f_ini, f_lim, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_prestamo_devolver(App *app, ptrdiff_t idx, const char *fecha,
                          Error *e)
{
    char hoy[FECHA_BUFFER];
    const char *f_dev = fecha;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }

    if (f_dev == NULL) {
        r = fecha_hoy(hoy);
        if (r != OK) {
            error_set(e, ERR_IO, "no se pudo obtener la fecha actual");
            app_error(app, e);
            return ERR_IO;
        }
        f_dev = hoy;
    }

    r = prestamo_devolver(&app->prestamos, &app->libros, idx, f_dev, e);
    if (r != OK) {
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    return OK;
}

int app_prestamo_eliminar(App *app, ptrdiff_t idx, Error *e)
{
    const Prestamo *p;
    int r;

    if (!app_escribible(app, e)) {
        return ERR_REGLA_NEGOCIO;
    }
    if (idx < 0 || (size_t)idx >= app->prestamos.len) {
        error_set(e, ERR_NO_ENCONTRADO, "prestamo no encontrado");
        app_error(app, e);
        return ERR_NO_ENCONTRADO;
    }

    p = &app->prestamos.items[idx];
    if (p->estado == PRESTAMO_ACTIVO) {
        ptrdiff_t il = libros_find_id(&app->libros, p->libro_id);

        if (il >= 0) {
            Libro *lb = &app->libros.items[il];

            if (lb->cantidad_disponible < lb->cantidad_total) {
                lb->cantidad_disponible++;
            }
        }
    }

    r = prestamos_remove_at(&app->prestamos, (size_t)idx);
    if (r != OK) {
        error_set(e, ERR_NO_ENCONTRADO, "prestamo no encontrado");
        app_error(app, e);
        return r;
    }

    (void)app_confirmar_cambio(app, e);
    app_ajustar_seleccion(app);
    return OK;
}

/* --- Filtrado ------------------------------------------------------------ */

static int contiene_ci(const char *texto, const char *aguja)
{
    size_t n;

    if (aguja == NULL || aguja[0] == '\0') {
        return 1;
    }
    if (texto == NULL) {
        return 0;
    }

    n = strlen(aguja);
    for (; *texto != '\0'; texto++) {
        size_t i = 0;

        while (i < n && texto[i] != '\0' &&
               tolower((unsigned char)texto[i]) ==
                   tolower((unsigned char)aguja[i])) {
            i++;
        }
        if (i == n) {
            return 1;
        }
    }
    return 0;
}

static int coincide_id(const char *aguja, int id)
{
    char buffer[24];

    snprintf(buffer, sizeof buffer, "%d", id);
    return contiene_ci(buffer, aguja);
}

static int coincide_par(const char *aguja, const char *a, const char *b)
{
    return contiene_ci(a, aguja) || contiene_ci(b, aguja);
}

static void nombre_libro(const App *app, int id, char *salida,
                         size_t capacidad)
{
    ptrdiff_t i = libros_find_id(&app->libros, id);

    if (i >= 0) {
        bib_strlcpy(salida, app->libros.items[i].titulo, capacidad);
    } else {
        bib_strlcpy(salida, "", capacidad);
    }
}

static void nombre_estudiante(const App *app, int id, char *salida,
                              size_t capacidad)
{
    ptrdiff_t i = estudiantes_find_id(&app->estudiantes, id);

    if (i >= 0) {
        bib_strlcpy(salida, app->estudiantes.items[i].nombre, capacidad);
    } else {
        bib_strlcpy(salida, "", capacidad);
    }
}

int app_filtro_coincide(const App *app, Vista v, size_t idx)
{
    const char *aguja;

    if (app == NULL) {
        return 0;
    }
    aguja = app->filtro;

    if (aguja[0] == '\0') {
        return 1;
    }

    switch (v) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS: {
        const Libro *lb;

        if (idx >= app->libros.len) {
            return 0;
        }
        lb = &app->libros.items[idx];
        return coincide_id(aguja, lb->id) ||
               coincide_par(aguja, lb->titulo, lb->autor);
    }
    case VISTA_ESTUDIANTES: {
        const Estudiante *es;

        if (idx >= app->estudiantes.len) {
            return 0;
        }
        es = &app->estudiantes.items[idx];
        return coincide_id(aguja, es->id) ||
               coincide_par(aguja, es->nombre, es->carrera) ||
               contiene_ci(es->activo ? "activo" : "inactivo", aguja);
    }
    case VISTA_EMPLEADOS: {
        const Empleado *em;

        if (idx >= app->empleados.len) {
            return 0;
        }
        em = &app->empleados.items[idx];
        return coincide_id(aguja, em->id) ||
               coincide_par(aguja, em->nombre, em->rol) ||
               contiene_ci(em->activo ? "activo" : "inactivo", aguja);
    }
    case VISTA_PRESTAMOS: {
        const Prestamo *p;
        const char *estado;
        char libro[256];
        char estudiante[256];

        if (idx >= app->prestamos.len) {
            return 0;
        }
        p = &app->prestamos.items[idx];
        estado = (p->estado == PRESTAMO_ACTIVO) ? "ACTIVO" : "DEVUELTO";
        nombre_libro(app, p->libro_id, libro, sizeof libro);
        nombre_estudiante(app, p->estudiante_id, estudiante,
                          sizeof estudiante);

        return coincide_id(aguja, p->id) ||
               coincide_par(aguja, libro, estudiante) ||
               contiene_ci(estado, aguja) ||
               contiene_ci(p->fecha_limite, aguja) ||
               contiene_ci(p->fecha_prestamo, aguja) ||
               contiene_ci(p->fecha_devolucion, aguja);
    }
    default:
        return 0;
    }
}

static size_t total_coleccion(const App *app, Vista v)
{
    switch (v) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS:      return app->libros.len;
    case VISTA_ESTUDIANTES: return app->estudiantes.len;
    case VISTA_EMPLEADOS:   return app->empleados.len;
    case VISTA_PRESTAMOS:   return app->prestamos.len;
    default:                return 0;
    }
}

size_t app_total_visible(const App *app, Vista v)
{
    size_t total;
    size_t i;
    size_t visibles = 0;

    if (app == NULL) {
        return 0;
    }

    total = total_coleccion(app, v);
    for (i = 0; i < total; i++) {
        if (app_filtro_coincide(app, v, i)) {
            visibles++;
        }
    }
    return visibles;
}

ptrdiff_t app_indice_visible(const App *app, Vista v, size_t fila)
{
    size_t total;
    size_t i;
    size_t visto = 0;

    if (app == NULL) {
        return -1;
    }

    total = total_coleccion(app, v);
    for (i = 0; i < total; i++) {
        if (app_filtro_coincide(app, v, i)) {
            if (visto == fila) {
                return (ptrdiff_t)i;
            }
            visto++;
        }
    }
    return -1;
}

void app_filtro_limpiar(App *app)
{
    if (app == NULL) {
        return;
    }
    app->filtro[0] = '\0';
    app->fila_tabla = 0;
    app->offset_tabla = 0;
}
