#include "app_formularios.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "app_acciones.h"
#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "formulario.h"
#include "libro.h"
#include "prestamo.h"
#include "util.h"
#include "validacion.h"

/* --- Utilidades compartidas --------------------------------------------- */

typedef struct {
    int       nuevo;
    ptrdiff_t idx;
} CtxEntidad;

static ptrdiff_t seleccion_actual(App *app)
{
    return app_indice_visible(app, app->vista_actual,
                              (size_t)app->fila_tabla);
}

static int preparar_edicion(App *app)
{
    Error e;

    error_limpiar(&e);
    return app_escribible(app, &e) ? 1 : 0;
}

static int confirmar(App *app, const char *pregunta)
{
    int r = dialogo_confirmar(app, pregunta);

    return (r < 0) ? -1 : r;
}

static int fallo_con_dialogo(App *app, const Error *e)
{
    return (dialogo_error(app, e) < 0) ? -1 : 0;
}

static int parsear_activo(const char *s, int *out)
{
    if (s == NULL) {
        return 0;
    }
    if (strcmp(s, "s") == 0 || strcmp(s, "S") == 0 ||
        strcmp(s, "si") == 0 || strcmp(s, "SI") == 0 ||
        strcmp(s, "1") == 0) {
        *out = 1;
        return 1;
    }
    if (strcmp(s, "n") == 0 || strcmp(s, "N") == 0 ||
        strcmp(s, "no") == 0 || strcmp(s, "NO") == 0 ||
        strcmp(s, "0") == 0) {
        *out = 0;
        return 1;
    }
    return 0;
}

static void texto_id(int id, char *salida, size_t capacidad)
{
    snprintf(salida, capacidad, "%d", id);
}

/* --- Libros -------------------------------------------------------------- */

static int accion_libro(App *app, const Formulario *f, int *campo, Error *e)
{
    CtxEntidad *ctx = (CtxEntidad *)f->contexto;
    const char *sid = formulario_valor(f, 0);
    const char *titulo = formulario_valor(f, 1);
    const char *autor = formulario_valor(f, 2);
    const char *stot = formulario_valor(f, 3);
    int id = 0;
    int total = 0;
    int r;

    if (ctx->nuevo && !entero_positivo(sid, &id)) {
        error_set(e, ERR_VALIDACION, "el id debe ser un entero positivo");
        *campo = 0;
        return ERR_VALIDACION;
    }
    if (validacion_texto(titulo, "titulo", BIB_TEXTO_MAX, e) != OK) {
        *campo = 1;
        return ERR_VALIDACION;
    }
    if (validacion_texto(autor, "autor", BIB_TEXTO_MAX, e) != OK) {
        *campo = 2;
        return ERR_VALIDACION;
    }
    if (!entero_rango(stot, 0, INT_MAX, &total)) {
        error_set(e, ERR_VALIDACION,
                  "la cantidad total debe ser un entero >= 0");
        *campo = 3;
        return ERR_VALIDACION;
    }

    if (ctx->nuevo) {
        r = app_libro_alta(app, id, titulo, autor, total, e);
    } else {
        r = app_libro_editar(app, ctx->idx, titulo, autor, total, e);
    }

    if (r == ERR_DUPLICADO) {
        *campo = 0;
    } else if (r == ERR_REGLA_NEGOCIO) {
        *campo = 3;
    }
    return r;
}

static int abrir_libro(App *app, int nuevo, ptrdiff_t idx)
{
    Formulario f;
    CtxEntidad ctx;
    char idbuf[24];
    int r;

    if (!preparar_edicion(app)) {
        return 0;
    }

    ctx.nuevo = nuevo;
    ctx.idx = idx;

    formulario_init(&f, nuevo ? "NUEVO LIBRO" : "EDITAR LIBRO");
    if (nuevo) {
        texto_id(libros_next_id(&app->libros), idbuf, sizeof idbuf);
        if (formulario_agregar(&f, "ID", idbuf, 1, 0) != OK ||
            formulario_agregar(&f, "TITULO", "", 0, 0) != OK ||
            formulario_agregar(&f, "AUTOR", "", 0, 0) != OK ||
            formulario_agregar(&f, "CANTIDAD_TOTAL", "1", 1, 0) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    } else {
        const Libro *lb = &app->libros.items[idx];
        char total[24];

        texto_id(lb->id, idbuf, sizeof idbuf);
        texto_id(lb->cantidad_total, total, sizeof total);
        if (formulario_agregar(&f, "ID", idbuf, 1, 1) != OK ||
            formulario_agregar(&f, "TITULO", lb->titulo, 0, 0) != OK ||
            formulario_agregar(&f, "AUTOR", lb->autor, 0, 0) != OK ||
            formulario_agregar(&f, "CANTIDAD_TOTAL", total, 1, 0) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    }

    f.contexto = &ctx;
    f.foco = 1; /* el ID ya viene propuesto; empezar en el primer dato */
    r = formulario_ejecutar(app, &f, accion_libro);
    formulario_liberar(&f);
    return (r < 0) ? -1 : 0;
}

int app_form_libro(App *app, int nuevo)
{
    ptrdiff_t idx = -1;

    if (app == NULL) {
        return 0;
    }
    if (!nuevo) {
        idx = seleccion_actual(app);
        if (idx < 0) {
            app_mensaje(app, "No hay libro seleccionado");
            return 0;
        }
    }
    return abrir_libro(app, nuevo, idx);
}

int app_baja_libro(App *app)
{
    ptrdiff_t idx = seleccion_actual(app);
    const Libro *lb;
    char pregunta[256];
    Error e;
    int r;

    if (app == NULL) {
        return 0;
    }
    if (idx < 0) {
        app_mensaje(app, "No hay libro seleccionado");
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    lb = &app->libros.items[idx];
    snprintf(pregunta, sizeof pregunta,
             "Eliminar el libro \"%.60s\" (id %d)? [S]i / [N]o", lb->titulo,
             lb->id);
    r = confirmar(app, pregunta);
    if (r <= 0) {
        return (r < 0) ? -1 : 0;
    }

    error_limpiar(&e);
    r = app_libro_eliminar(app, idx, &e);
    if (r == OK) {
        return 0;
    }
    if (r == ERR_REGLA_NEGOCIO) {
        char oferta[256];

        snprintf(oferta, sizeof oferta,
                 "El libro tiene prestamos. Poner cantidad_total = 0? "
                 "[S]i / [N]o");
        r = confirmar(app, oferta);
        if (r < 0) {
            return -1;
        }
        if (r == 1) {
            Error e2;

            error_limpiar(&e2);
            if (app_libro_desactivar(app, idx, &e2) != OK) {
                return fallo_con_dialogo(app, &e2);
            }
        }
        return 0;
    }

    return fallo_con_dialogo(app, &e);
}

/* --- Estudiantes --------------------------------------------------------- */

static int accion_estudiante(App *app, const Formulario *f, int *campo,
                             Error *e)
{
    CtxEntidad *ctx = (CtxEntidad *)f->contexto;
    const char *sid = formulario_valor(f, 0);
    const char *nombre = formulario_valor(f, 1);
    const char *carrera = formulario_valor(f, 2);
    const char *sact = formulario_valor(f, 3);
    int id = 0;
    int activo = 1;
    int r;

    if (ctx->nuevo && !entero_positivo(sid, &id)) {
        error_set(e, ERR_VALIDACION, "el id debe ser un entero positivo");
        *campo = 0;
        return ERR_VALIDACION;
    }
    if (validacion_texto(nombre, "nombre", BIB_TEXTO_MAX, e) != OK) {
        *campo = 1;
        return ERR_VALIDACION;
    }
    if (validacion_texto(carrera, "carrera", BIB_TEXTO_MAX, e) != OK) {
        *campo = 2;
        return ERR_VALIDACION;
    }
    if (!ctx->nuevo) {
        if (!parsear_activo(sact, &activo)) {
            error_set(e, ERR_VALIDACION, "activo debe ser S o N");
            *campo = 3;
            return ERR_VALIDACION;
        }
    }

    if (ctx->nuevo) {
        r = app_estudiante_alta(app, id, nombre, carrera, e);
    } else {
        r = app_estudiante_editar(app, ctx->idx, nombre, carrera, activo, e);
    }

    if (r == ERR_DUPLICADO) {
        *campo = 0;
    } else if (r == ERR_REGLA_NEGOCIO) {
        *campo = 3;
    }
    return r;
}

static int abrir_estudiante(App *app, int nuevo, ptrdiff_t idx)
{
    Formulario f;
    CtxEntidad ctx;
    char idbuf[24];
    int r;

    if (!preparar_edicion(app)) {
        return 0;
    }

    ctx.nuevo = nuevo;
    ctx.idx = idx;

    formulario_init(&f, nuevo ? "NUEVO ESTUDIANTE" : "EDITAR ESTUDIANTE");
    if (nuevo) {
        texto_id(estudiantes_next_id(&app->estudiantes), idbuf,
                 sizeof idbuf);
        if (formulario_agregar(&f, "ID", idbuf, 1, 0) != OK ||
            formulario_agregar(&f, "NOMBRE", "", 0, 0) != OK ||
            formulario_agregar(&f, "CARRERA", "", 0, 0) != OK ||
            formulario_agregar(&f, "ACTIVO (S/N)", "S", 0, 1) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    } else {
        const Estudiante *es = &app->estudiantes.items[idx];

        texto_id(es->id, idbuf, sizeof idbuf);
        if (formulario_agregar(&f, "ID", idbuf, 1, 1) != OK ||
            formulario_agregar(&f, "NOMBRE", es->nombre, 0, 0) != OK ||
            formulario_agregar(&f, "CARRERA", es->carrera, 0, 0) != OK ||
            formulario_agregar(&f, "ACTIVO (S/N)", es->activo ? "S" : "N",
                               0, 0) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    }

    f.contexto = &ctx;
    f.foco = 1;
    r = formulario_ejecutar(app, &f, accion_estudiante);
    formulario_liberar(&f);
    return (r < 0) ? -1 : 0;
}

int app_form_estudiante(App *app, int nuevo)
{
    ptrdiff_t idx = -1;

    if (app == NULL) {
        return 0;
    }
    if (!nuevo) {
        idx = seleccion_actual(app);
        if (idx < 0) {
            app_mensaje(app, "No hay estudiante seleccionado");
            return 0;
        }
    }
    return abrir_estudiante(app, nuevo, idx);
}

int app_baja_estudiante(App *app)
{
    ptrdiff_t idx = seleccion_actual(app);
    const Estudiante *es;
    char pregunta[256];
    Error e;
    int r;

    if (app == NULL) {
        return 0;
    }
    if (idx < 0) {
        app_mensaje(app, "No hay estudiante seleccionado");
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    es = &app->estudiantes.items[idx];
    snprintf(pregunta, sizeof pregunta,
             "Eliminar el estudiante \"%.60s\" (id %d)? [S]i / [N]o",
             es->nombre, es->id);
    r = confirmar(app, pregunta);
    if (r <= 0) {
        return (r < 0) ? -1 : 0;
    }

    error_limpiar(&e);
    r = app_estudiante_eliminar(app, idx, &e);
    if (r == OK) {
        return 0;
    }
    if (r == ERR_REGLA_NEGOCIO) {
        r = confirmar(app, "El estudiante tiene prestamos. Desactivarlo? "
                           "[S]i / [N]o");
        if (r < 0) {
            return -1;
        }
        if (r == 1) {
            Error e2;

            error_limpiar(&e2);
            if (app_estudiante_desactivar(app, idx, &e2) != OK) {
                return fallo_con_dialogo(app, &e2);
            }
        }
        return 0;
    }

    return fallo_con_dialogo(app, &e);
}

/* --- Empleados ----------------------------------------------------------- */

static int accion_empleado(App *app, const Formulario *f, int *campo,
                           Error *e)
{
    CtxEntidad *ctx = (CtxEntidad *)f->contexto;
    const char *sid = formulario_valor(f, 0);
    const char *nombre = formulario_valor(f, 1);
    const char *rol = formulario_valor(f, 2);
    const char *sact = formulario_valor(f, 3);
    int id = 0;
    int activo = 1;
    int r;

    if (ctx->nuevo && !entero_positivo(sid, &id)) {
        error_set(e, ERR_VALIDACION, "el id debe ser un entero positivo");
        *campo = 0;
        return ERR_VALIDACION;
    }
    if (validacion_texto(nombre, "nombre", BIB_TEXTO_MAX, e) != OK) {
        *campo = 1;
        return ERR_VALIDACION;
    }
    if (validacion_texto(rol, "rol", BIB_TEXTO_MAX, e) != OK) {
        *campo = 2;
        return ERR_VALIDACION;
    }
    if (!ctx->nuevo) {
        if (!parsear_activo(sact, &activo)) {
            error_set(e, ERR_VALIDACION, "activo debe ser S o N");
            *campo = 3;
            return ERR_VALIDACION;
        }
    }

    if (ctx->nuevo) {
        r = app_empleado_alta(app, id, nombre, rol, e);
    } else {
        r = app_empleado_editar(app, ctx->idx, nombre, rol, activo, e);
    }

    if (r == ERR_DUPLICADO) {
        *campo = 0;
    } else if (r == ERR_REGLA_NEGOCIO) {
        *campo = 3;
    }
    return r;
}

static int abrir_empleado(App *app, int nuevo, ptrdiff_t idx)
{
    Formulario f;
    CtxEntidad ctx;
    char idbuf[24];
    int r;

    if (!preparar_edicion(app)) {
        return 0;
    }

    ctx.nuevo = nuevo;
    ctx.idx = idx;

    formulario_init(&f, nuevo ? "NUEVO EMPLEADO" : "EDITAR EMPLEADO");
    if (nuevo) {
        texto_id(empleados_next_id(&app->empleados), idbuf, sizeof idbuf);
        if (formulario_agregar(&f, "ID", idbuf, 1, 0) != OK ||
            formulario_agregar(&f, "NOMBRE", "", 0, 0) != OK ||
            formulario_agregar(&f, "ROL", "", 0, 0) != OK ||
            formulario_agregar(&f, "ACTIVO (S/N)", "S", 0, 1) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    } else {
        const Empleado *em = &app->empleados.items[idx];

        texto_id(em->id, idbuf, sizeof idbuf);
        if (formulario_agregar(&f, "ID", idbuf, 1, 1) != OK ||
            formulario_agregar(&f, "NOMBRE", em->nombre, 0, 0) != OK ||
            formulario_agregar(&f, "ROL", em->rol, 0, 0) != OK ||
            formulario_agregar(&f, "ACTIVO (S/N)", em->activo ? "S" : "N",
                               0, 0) != OK) {
            formulario_liberar(&f);
            app_mensaje(app, "Error: sin memoria para el formulario");
            return 0;
        }
    }

    f.contexto = &ctx;
    f.foco = 1;
    r = formulario_ejecutar(app, &f, accion_empleado);
    formulario_liberar(&f);
    return (r < 0) ? -1 : 0;
}

int app_form_empleado(App *app, int nuevo)
{
    ptrdiff_t idx = -1;

    if (app == NULL) {
        return 0;
    }
    if (!nuevo) {
        idx = seleccion_actual(app);
        if (idx < 0) {
            app_mensaje(app, "No hay empleado seleccionado");
            return 0;
        }
    }
    return abrir_empleado(app, nuevo, idx);
}

int app_baja_empleado(App *app)
{
    ptrdiff_t idx = seleccion_actual(app);
    const Empleado *em;
    char pregunta[256];
    Error e;
    int r;

    if (app == NULL) {
        return 0;
    }
    if (idx < 0) {
        app_mensaje(app, "No hay empleado seleccionado");
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    em = &app->empleados.items[idx];
    snprintf(pregunta, sizeof pregunta,
             "Eliminar el empleado \"%.60s\" (id %d)? [S]i / [N]o",
             em->nombre, em->id);
    r = confirmar(app, pregunta);
    if (r <= 0) {
        return (r < 0) ? -1 : 0;
    }

    error_limpiar(&e);
    r = app_empleado_eliminar(app, idx, &e);
    if (r == OK) {
        return 0;
    }
    if (r == ERR_REGLA_NEGOCIO) {
        r = confirmar(app, "El empleado tiene prestamos. Desactivarlo? "
                           "[S]i / [N]o");
        if (r < 0) {
            return -1;
        }
        if (r == 1) {
            Error e2;

            error_limpiar(&e2);
            if (app_empleado_desactivar(app, idx, &e2) != OK) {
                return fallo_con_dialogo(app, &e2);
            }
        }
        return 0;
    }

    return fallo_con_dialogo(app, &e);
}

/* --- Prestamos ----------------------------------------------------------- */

static int accion_prestamo(App *app, const Formulario *f, int *campo,
                           Error *e)
{
    const char *slibro = formulario_valor(f, 0);
    const char *sest = formulario_valor(f, 1);
    const char *semp = formulario_valor(f, 2);
    const char *sdias = formulario_valor(f, 3);
    int libro_id = 0;
    int estudiante_id = 0;
    int empleado_id = 0;
    int dias = 0;

    if (!entero_positivo(slibro, &libro_id)) {
        error_set(e, ERR_VALIDACION, "el id del libro debe ser positivo");
        *campo = 0;
        return ERR_VALIDACION;
    }
    if (!entero_positivo(sest, &estudiante_id)) {
        error_set(e, ERR_VALIDACION,
                  "el id del estudiante debe ser positivo");
        *campo = 1;
        return ERR_VALIDACION;
    }
    if (!entero_positivo(semp, &empleado_id)) {
        error_set(e, ERR_VALIDACION, "el id del empleado debe ser positivo");
        *campo = 2;
        return ERR_VALIDACION;
    }
    if (!entero_rango(sdias, PRESTAMO_DIAS_MIN, PRESTAMO_DIAS_MAX, &dias)) {
        error_set(e, ERR_VALIDACION,
                  "el plazo debe estar entre %d y %d dias",
                  PRESTAMO_DIAS_MIN, PRESTAMO_DIAS_MAX);
        *campo = 3;
        return ERR_VALIDACION;
    }

    return app_prestamo_alta(app, libro_id, estudiante_id, empleado_id, dias,
                             e);
}

static void libro_seleccionado(const App *app, char *salida, size_t capacidad)
{
    salida[0] = '\0';
    if (app->vista_actual == VISTA_PRINCIPAL ||
        app->vista_actual == VISTA_LIBROS) {
        ptrdiff_t idx = app_indice_visible(app, app->vista_actual,
                                           (size_t)app->fila_tabla);

        if (idx >= 0) {
            texto_id(app->libros.items[idx].id, salida, capacidad);
        }
    }
}

int app_form_prestamo(App *app)
{
    Formulario f;
    char idbuf[24];
    char dias[24];
    int r;

    if (app == NULL) {
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    libro_seleccionado(app, idbuf, sizeof idbuf);
    texto_id(app->dias_prestamo, dias, sizeof dias);

    formulario_init(&f, "NUEVO PRESTAMO (limite = hoy + dias)");
    if (formulario_agregar(&f, "LIBRO (ID)", idbuf, 1, 0) != OK ||
        formulario_agregar(&f, "ESTUDIANTE (ID)", "", 1, 0) != OK ||
        formulario_agregar(&f, "EMPLEADO (ID)", "", 1, 0) != OK ||
        formulario_agregar(&f, "DIAS DE PLAZO", dias, 1, 0) != OK) {
        formulario_liberar(&f);
        app_mensaje(app, "Error: sin memoria para el formulario");
        return 0;
    }

    f.foco = 1; /* el libro ya viene seleccionado; empezar en estudiante */
    r = formulario_ejecutar(app, &f, accion_prestamo);
    formulario_liberar(&f);
    if (r > 0) {
        app_ajustar_seleccion(app);
    }
    return (r < 0) ? -1 : 0;
}

int app_baja_prestamo(App *app)
{
    ptrdiff_t idx;
    const Prestamo *p;
    char pregunta[256];
    Error e;
    int r;

    if (app == NULL) {
        return 0;
    }
    if (app->vista_actual != VISTA_PRESTAMOS) {
        app_mensaje(app, "Seleccione un prestamo en [4] Prestamos");
        return 0;
    }

    idx = seleccion_actual(app);
    if (idx < 0) {
        app_mensaje(app, "No hay prestamo seleccionado");
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    p = &app->prestamos.items[idx];
    snprintf(pregunta, sizeof pregunta,
             "Eliminar el prestamo %d (libro %d, estudiante %d)? "
             "[S]i / [N]o",
             p->id, p->libro_id, p->estudiante_id);
    r = confirmar(app, pregunta);
    if (r <= 0) {
        return (r < 0) ? -1 : 0;
    }

    error_limpiar(&e);
    r = app_prestamo_eliminar(app, idx, &e);
    if (r != OK) {
        return fallo_con_dialogo(app, &e);
    }
    return 0;
}

int app_devolucion(App *app)
{    ptrdiff_t idx;
    const Prestamo *p;
    char hoy[FECHA_BUFFER];
    char pregunta[256];
    Error e;
    int r;

    if (app == NULL) {
        return 0;
    }
    if (app->vista_actual != VISTA_PRESTAMOS) {
        app_mensaje(app, "Seleccione un prestamo en [4] Prestamos");
        return 0;
    }

    idx = seleccion_actual(app);
    if (idx < 0) {
        app_mensaje(app, "No hay prestamo seleccionado");
        return 0;
    }
    if (!preparar_edicion(app)) {
        return 0;
    }

    p = &app->prestamos.items[idx];
    if (p->estado != PRESTAMO_ACTIVO) {
        error_set(&e, ERR_REGLA_NEGOCIO, "el prestamo %d ya fue devuelto",
                  p->id);
        return fallo_con_dialogo(app, &e);
    }

    if (fecha_hoy(hoy) != OK) {
        error_set(&e, ERR_IO, "no se pudo obtener la fecha actual");
        return fallo_con_dialogo(app, &e);
    }

    snprintf(pregunta, sizeof pregunta,
             "Registrar devolucion del prestamo %d con fecha %s? "
             "[S]i / [N]o",
             p->id, hoy);
    r = confirmar(app, pregunta);
    if (r <= 0) {
        return (r < 0) ? -1 : 0;
    }

    error_limpiar(&e);
    if (app_prestamo_devolver(app, idx, hoy, &e) != OK) {
        return fallo_con_dialogo(app, &e);
    }
    return 0;
}
