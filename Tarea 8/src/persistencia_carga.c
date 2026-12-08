#include "persistencia.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "json.h"
#include "libro.h"
#include "prestamo.h"
#include "util.h"
#include "validacion.h"

/* --- Lectura del archivo ------------------------------------------------- */

static int leer_archivo(const char *ruta, char **texto, size_t *largo,
                        int *existe, Error *e)
{
    FILE *f;
    long tam;
    char *datos;
    size_t leido;

    *texto = NULL;
    *largo = 0;
    *existe = 0;

    f = fopen(ruta, "rb");
    if (f == NULL) {
        if (errno == ENOENT) {
            return OK;
        }
        error_set(e, ERR_IO, "no se pudo abrir '%s'", ruta);
        return ERR_IO;
    }
    *existe = 1;

    if (fseek(f, 0, SEEK_END) != 0 || (tam = ftell(f)) < 0 ||
        fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        error_set(e, ERR_IO, "no se pudo medir '%s'", ruta);
        return ERR_IO;
    }
    if ((unsigned long long)tam > (unsigned long long)JSON_MAX_BYTES) {
        fclose(f);
        error_set(e, ERR_IO,
                  "'%s' excede el limite de lectura de 64 MiB", ruta);
        return ERR_IO;
    }

    datos = (char *)malloc((size_t)tam + 1);
    if (datos == NULL) {
        fclose(f);
        error_set(e, ERR_MEMORIA, "sin memoria para leer '%s'", ruta);
        return ERR_MEMORIA;
    }

    leido = fread(datos, 1, (size_t)tam, f);
    if (leido != (size_t)tam || ferror(f)) {
        free(datos);
        fclose(f);
        error_set(e, ERR_IO, "no se pudo leer '%s'", ruta);
        return ERR_IO;
    }
    fclose(f);

    datos[leido] = '\0';
    *texto = datos;
    *largo = leido;
    return OK;
}

/* --- Extraccion de campos JSON ------------------------------------------ */

static int campo_num(const JsonVal *obj, const char *clave, int *out,
                     const char *ctx, Error *e)
{
    const JsonVal *v = json_obj_get(obj, clave);

    if (v == NULL) {
        error_set(e, ERR_JSON, "%s: falta el campo '%s'", ctx, clave);
        return ERR_JSON;
    }
    if (v->tipo != JSON_NUM) {
        error_set(e, ERR_JSON, "%s: '%s' debe ser un entero", ctx, clave);
        return ERR_JSON;
    }
    if (v->u.numero < (long long)INT_MIN ||
        v->u.numero > (long long)INT_MAX) {
        error_set(e, ERR_JSON, "%s: '%s' queda fuera del rango de int",
                  ctx, clave);
        return ERR_JSON;
    }
    *out = (int)v->u.numero;
    return OK;
}

static int campo_str(const JsonVal *obj, const char *clave, char **out,
                     const char *ctx, Error *e)
{
    const JsonVal *v = json_obj_get(obj, clave);

    if (v == NULL) {
        error_set(e, ERR_JSON, "%s: falta el campo '%s'", ctx, clave);
        return ERR_JSON;
    }
    if (v->tipo != JSON_STR) {
        error_set(e, ERR_JSON, "%s: '%s' debe ser una cadena", ctx, clave);
        return ERR_JSON;
    }
    *out = v->u.cadena;
    return OK;
}

static int campo_fecha(const JsonVal *obj, const char *clave, int obligatoria,
                       char out[FECHA_BUFFER], const char *ctx, Error *e)
{
    char *s;
    size_t n;

    if (campo_str(obj, clave, &s, ctx, e) != OK) {
        return ERR_JSON;
    }
    n = strlen(s);
    if (n == 0 && !obligatoria) {
        out[0] = '\0';
        return OK;
    }
    if (n != FECHA_LONGITUD) {
        error_set(e, ERR_JSON, "%s: '%s' debe tener formato AAAA-MM-DD",
                  ctx, clave);
        return ERR_JSON;
    }
    bib_strlcpy(out, s, FECHA_BUFFER);
    return OK;
}

static int campo_array(const JsonVal *raiz, const char *clave,
                       const JsonVal **out, Error *e)
{
    const JsonVal *v = json_obj_get(raiz, clave);

    *out = NULL;
    if (v == NULL) {
        return OK; /* ausente = coleccion vacia */
    }
    if (v->tipo != JSON_ARRAY) {
        error_set(e, ERR_JSON, "'%s' debe ser un arreglo", clave);
        return ERR_JSON;
    }
    *out = v;
    return OK;
}

static int campo_objeto(const JsonVal *arr, size_t i, const char *nombre,
                        const JsonVal **out, Error *e)
{
    const JsonVal *v = json_arr_at(arr, i);

    if (v == NULL || v->tipo != JSON_OBJECT) {
        error_set(e, ERR_JSON, "%s[%lu]: se esperaba un objeto", nombre,
                  (unsigned long)i);
        return ERR_JSON;
    }
    *out = v;
    return OK;
}

/* --- Carga por coleccion ------------------------------------------------- */

static int cargar_libros(const JsonVal *raiz, Libros *c, Error *e)
{
    const JsonVal *arr;
    size_t i;
    int r;

    r = campo_array(raiz, "libros", &arr, e);
    if (r != OK || arr == NULL) {
        return r;
    }

    for (i = 0; i < json_arr_len(arr); i++) {
        const JsonVal *o;
        Libro l;
        char ctx[64];
        Error local;

        snprintf(ctx, sizeof ctx, "libros[%lu]", (unsigned long)i);
        if (campo_objeto(arr, i, "libros", &o, e) != OK) {
            return ERR_JSON;
        }

        memset(&l, 0, sizeof l);
        if (campo_num(o, "id", &l.id, ctx, e) != OK ||
            campo_num(o, "cantidad_total", &l.cantidad_total, ctx, e) != OK ||
            campo_num(o, "cantidad_disponible", &l.cantidad_disponible, ctx,
                      e) != OK ||
            campo_str(o, "titulo", &l.titulo, ctx, e) != OK ||
            campo_str(o, "autor", &l.autor, ctx, e) != OK) {
            return ERR_JSON;
        }

        error_limpiar(&local);
        if (libro_validar(&l, &local) != OK) {
            error_set(e, ERR_JSON, "%s: %s", ctx, local.mensaje);
            return ERR_JSON;
        }
        if (libros_push(c, &l) != OK) {
            error_set(e, ERR_MEMORIA, "sin memoria al cargar %s", ctx);
            return ERR_MEMORIA;
        }
    }
    return OK;
}

static int cargar_estudiantes(const JsonVal *raiz, Estudiantes *c, Error *e)
{
    const JsonVal *arr;
    size_t i;
    int r;

    r = campo_array(raiz, "estudiantes", &arr, e);
    if (r != OK || arr == NULL) {
        return r;
    }

    for (i = 0; i < json_arr_len(arr); i++) {
        const JsonVal *o;
        Estudiante es;
        char ctx[64];
        Error local;

        snprintf(ctx, sizeof ctx, "estudiantes[%lu]", (unsigned long)i);
        if (campo_objeto(arr, i, "estudiantes", &o, e) != OK) {
            return ERR_JSON;
        }

        memset(&es, 0, sizeof es);
        if (campo_num(o, "id", &es.id, ctx, e) != OK ||
            campo_str(o, "nombre", &es.nombre, ctx, e) != OK ||
            campo_str(o, "carrera", &es.carrera, ctx, e) !=
                OK ||
            campo_num(o, "activo", &es.activo, ctx, e) != OK) {
            return ERR_JSON;
        }

        error_limpiar(&local);
        if (estudiante_validar(&es, &local) != OK) {
            error_set(e, ERR_JSON, "%s: %s", ctx, local.mensaje);
            return ERR_JSON;
        }
        if (estudiantes_push(c, &es) != OK) {
            error_set(e, ERR_MEMORIA, "sin memoria al cargar %s", ctx);
            return ERR_MEMORIA;
        }
    }
    return OK;
}

static int cargar_empleados(const JsonVal *raiz, Empleados *c, Error *e)
{
    const JsonVal *arr;
    size_t i;
    int r;

    r = campo_array(raiz, "empleados", &arr, e);
    if (r != OK || arr == NULL) {
        return r;
    }

    for (i = 0; i < json_arr_len(arr); i++) {
        const JsonVal *o;
        Empleado em;
        char ctx[64];
        Error local;

        snprintf(ctx, sizeof ctx, "empleados[%lu]", (unsigned long)i);
        if (campo_objeto(arr, i, "empleados", &o, e) != OK) {
            return ERR_JSON;
        }

        memset(&em, 0, sizeof em);
        if (campo_num(o, "id", &em.id, ctx, e) != OK ||
            campo_str(o, "nombre", &em.nombre, ctx, e) != OK ||
            campo_str(o, "rol", &em.rol, ctx, e) != OK ||
            campo_num(o, "activo", &em.activo, ctx, e) != OK) {
            return ERR_JSON;
        }

        error_limpiar(&local);
        if (empleado_validar(&em, &local) != OK) {
            error_set(e, ERR_JSON, "%s: %s", ctx, local.mensaje);
            return ERR_JSON;
        }
        if (empleados_push(c, &em) != OK) {
            error_set(e, ERR_MEMORIA, "sin memoria al cargar %s", ctx);
            return ERR_MEMORIA;
        }
    }
    return OK;
}

static int cargar_prestamos(const JsonVal *raiz, Prestamos *c, Error *e)
{
    const JsonVal *arr;
    size_t i;
    int r;

    r = campo_array(raiz, "prestamos", &arr, e);
    if (r != OK || arr == NULL) {
        return r;
    }

    for (i = 0; i < json_arr_len(arr); i++) {
        const JsonVal *o;
        char *estado;
        Prestamo p;
        char ctx[64];
        Error local;

        snprintf(ctx, sizeof ctx, "prestamos[%lu]", (unsigned long)i);
        if (campo_objeto(arr, i, "prestamos", &o, e) != OK) {
            return ERR_JSON;
        }

        memset(&p, 0, sizeof p);
        if (campo_num(o, "id", &p.id, ctx, e) != OK ||
            campo_num(o, "libro_id", &p.libro_id, ctx, e) != OK ||
            campo_num(o, "estudiante_id", &p.estudiante_id, ctx, e) != OK ||
            campo_num(o, "empleado_id", &p.empleado_id, ctx, e) != OK ||
            campo_fecha(o, "fecha_prestamo", 1, p.fecha_prestamo, ctx, e) !=
                OK ||
            campo_fecha(o, "fecha_limite", 1, p.fecha_limite, ctx, e) != OK ||
            campo_fecha(o, "fecha_devolucion", 0, p.fecha_devolucion, ctx,
                        e) != OK ||
            campo_str(o, "estado", &estado, ctx, e) != OK) {
            return ERR_JSON;
        }

        if (strcmp(estado, "ACTIVO") == 0) {
            p.estado = PRESTAMO_ACTIVO;
        } else if (strcmp(estado, "DEVUELTO") == 0) {
            p.estado = PRESTAMO_DEVUELTO;
        } else {
            error_set(e, ERR_JSON,
                      "%s: 'estado' debe ser \"ACTIVO\" o \"DEVUELTO\"", ctx);
            return ERR_JSON;
        }

        error_limpiar(&local);
        if (prestamo_validar(&p, &local) != OK) {
            const char *inv = "INV-05/06";

            if (p.estado == PRESTAMO_ACTIVO && p.fecha_devolucion[0] != '\0') {
                inv = "INV-05";
            } else if (fecha_valida(p.fecha_prestamo) &&
                       fecha_valida(p.fecha_limite) &&
                       fecha_comparar(p.fecha_limite, p.fecha_prestamo) < 0) {
                inv = "INV-06";
            }
            error_set(e, ERR_JSON, "%s: %s: %s", ctx, inv, local.mensaje);
            return ERR_JSON;
        }
        if (prestamos_push(c, &p) != OK) {
            error_set(e, ERR_MEMORIA, "sin memoria al cargar %s", ctx);
            return ERR_MEMORIA;
        }
    }
    return OK;
}

/* --- Construccion del estado temporal ------------------------------------ */

static int cargar_en_temp(const JsonVal *raiz, App *temp, Error *e)
{
    const JsonVal *version;
    int r;

    if (raiz->tipo != JSON_OBJECT) {
        error_set(e, ERR_JSON, "la raiz del documento debe ser un objeto");
        return ERR_JSON;
    }
    version = json_obj_get(raiz, "version");
    if (version != NULL) {
        if (version->tipo != JSON_NUM) {
            error_set(e, ERR_JSON, "'version' debe ser un entero");
            return ERR_JSON;
        }
        if (version->u.numero != 1) {
            error_set(e, ERR_JSON, "version %lld no soportada (se esperaba 1)",
                      version->u.numero);
            return ERR_JSON;
        }
    }

    if (libros_init(&temp->libros) != OK ||
        estudiantes_init(&temp->estudiantes) != OK ||
        empleados_init(&temp->empleados) != OK ||
        prestamos_init(&temp->prestamos) != OK) {
        error_set(e, ERR_MEMORIA, "sin memoria al preparar la carga");
        return ERR_MEMORIA;
    }

    r = cargar_libros(raiz, &temp->libros, e);
    if (r != OK) {
        return r;
    }
    r = cargar_estudiantes(raiz, &temp->estudiantes, e);
    if (r != OK) {
        return r;
    }
    r = cargar_empleados(raiz, &temp->empleados, e);
    if (r != OK) {
        return r;
    }
    r = cargar_prestamos(raiz, &temp->prestamos, e);
    if (r != OK) {
        return r;
    }

    return persistencia_verificar(temp, e);
}

/* --- API ----------------------------------------------------------------- */

static void app_vaciar(App *app)
{
    libros_free(&app->libros);
    estudiantes_free(&app->estudiantes);
    empleados_free(&app->empleados);
    prestamos_free(&app->prestamos);
}

static void marcar_solo_lectura(App *app)
{
    app_vaciar(app);
    app->solo_lectura = 1;
    app->hay_cambios = 0;
    bib_strlcpy(app->mensaje, "SOLO LECTURA - archivo corrupto",
                BIB_MENSAJE_MAX);
}

int persistencia_cargar(App *app, Error *e)
{
    char *texto = NULL;
    size_t largo = 0;
    int existe = 0;
    int r;
    JsonVal *raiz = NULL;
    App temp;

    if (app == NULL || app->ruta_datos == NULL) {
        error_set(e, ERR_VALIDACION, "estado o ruta de datos nulos");
        return ERR_VALIDACION;
    }
    error_limpiar(e);

    r = leer_archivo(app->ruta_datos, &texto, &largo, &existe, e);
    if (r != OK) {
        /* No se pudo leer: se evita sobrescribir por precaucion (salvo que
         * sea un fallo de memoria). */
        if (r != ERR_MEMORIA) {
            app->solo_lectura = 1;
        }
        free(texto);
        return r;
    }

    if (!existe) {
        app_vaciar(app);
        app->solo_lectura = 0;
        app->hay_cambios = 0;
        bib_strlcpy(app->mensaje, "Nuevo", BIB_MENSAJE_MAX);
        return OK;
    }

    if (largo == 0) {
        free(texto);
        marcar_solo_lectura(app);
        error_set(e, ERR_JSON, "el archivo de datos esta vacio (0 bytes)");
        error_set_posicion(e, 1, 1);
        return ERR_JSON;
    }

    r = json_parse(texto, &raiz, e);
    free(texto);
    if (r != OK) {
        marcar_solo_lectura(app);
        return r;
    }

    memset(&temp, 0, sizeof temp);
    r = cargar_en_temp(raiz, &temp, e);
    json_free(raiz);

    if (r != OK) {
        app_free(&temp);
        if (r == ERR_MEMORIA) {
            return r;
        }
        marcar_solo_lectura(app);
        return r;
    }

    app_vaciar(app);
    app->libros = temp.libros;
    app->estudiantes = temp.estudiantes;
    app->empleados = temp.empleados;
    app->prestamos = temp.prestamos;
    app->solo_lectura = 0;
    app->hay_cambios = 0;

    snprintf(app->mensaje, sizeof app->mensaje,
             "Cargado (%lu libros, %lu prestamos)",
             (unsigned long)app->libros.len,
             (unsigned long)app->prestamos.len);
    return OK;
}
