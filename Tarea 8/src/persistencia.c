#include "persistencia.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define bib_mkdir(ruta) _mkdir(ruta)
#else
#include <sys/stat.h>
#define bib_mkdir(ruta) mkdir((ruta), 0755)
#endif

#include "empleado.h"
#include "estudiante.h"
#include "fecha.h"
#include "json.h"
#include "libro.h"
#include "prestamo.h"
#include "util.h"
#include "validacion.h"

/* --- Auxiliares de DOM --------------------------------------------------- */

static int obj_pone(JsonVal *objeto, const char *clave, JsonVal *valor)
{
    if (valor == NULL) {
        return ERR_MEMORIA;
    }
    if (json_obj_agregar(objeto, clave, valor) != OK) {
        json_free(valor);
        return ERR_MEMORIA;
    }
    return OK;
}

static int arr_pone(JsonVal *arreglo, JsonVal *valor)
{
    if (valor == NULL) {
        return ERR_MEMORIA;
    }
    if (json_arr_agregar(arreglo, valor) != OK) {
        json_free(valor);
        return ERR_MEMORIA;
    }
    return OK;
}

static JsonVal *libro_json(const Libro *l)
{
    JsonVal *o = json_nuevo_objeto();

    if (o == NULL) {
        return NULL;
    }
    if (obj_pone(o, "id", json_nuevo_num(l->id)) != OK ||
        obj_pone(o, "titulo", json_nuevo_str(l->titulo)) != OK ||
        obj_pone(o, "autor", json_nuevo_str(l->autor)) != OK ||
        obj_pone(o, "cantidad_total", json_nuevo_num(l->cantidad_total)) != OK ||
        obj_pone(o, "cantidad_disponible",
                 json_nuevo_num(l->cantidad_disponible)) != OK) {
        json_free(o);
        return NULL;
    }
    return o;
}

static JsonVal *estudiante_json(const Estudiante *es)
{
    JsonVal *o = json_nuevo_objeto();

    if (o == NULL) {
        return NULL;
    }
    if (obj_pone(o, "id", json_nuevo_num(es->id)) != OK ||
        obj_pone(o, "nombre", json_nuevo_str(es->nombre)) != OK ||
        obj_pone(o, "carrera", json_nuevo_str(es->carrera)) != OK ||
        obj_pone(o, "activo", json_nuevo_num(es->activo)) != OK) {
        json_free(o);
        return NULL;
    }
    return o;
}

static JsonVal *empleado_json(const Empleado *em)
{
    JsonVal *o = json_nuevo_objeto();

    if (o == NULL) {
        return NULL;
    }
    if (obj_pone(o, "id", json_nuevo_num(em->id)) != OK ||
        obj_pone(o, "nombre", json_nuevo_str(em->nombre)) != OK ||
        obj_pone(o, "rol", json_nuevo_str(em->rol)) != OK ||
        obj_pone(o, "activo", json_nuevo_num(em->activo)) != OK) {
        json_free(o);
        return NULL;
    }
    return o;
}

static JsonVal *prestamo_json(const Prestamo *p)
{
    JsonVal *o = json_nuevo_objeto();

    if (o == NULL) {
        return NULL;
    }
    if (obj_pone(o, "id", json_nuevo_num(p->id)) != OK ||
        obj_pone(o, "libro_id", json_nuevo_num(p->libro_id)) != OK ||
        obj_pone(o, "estudiante_id", json_nuevo_num(p->estudiante_id)) != OK ||
        obj_pone(o, "empleado_id", json_nuevo_num(p->empleado_id)) != OK ||
        obj_pone(o, "fecha_prestamo",
                 json_nuevo_str(p->fecha_prestamo)) != OK ||
        obj_pone(o, "fecha_limite", json_nuevo_str(p->fecha_limite)) != OK ||
        obj_pone(o, "fecha_devolucion",
                 json_nuevo_str(p->fecha_devolucion)) != OK ||
        obj_pone(o, "estado", json_nuevo_str(
                     (p->estado == PRESTAMO_ACTIVO) ? "ACTIVO" : "DEVUELTO"))
            != OK) {
        json_free(o);
        return NULL;
    }
    return o;
}

/* Construye el DOM completo en el orden estable del esquema:
 * version, libros, estudiantes, empleados, prestamos. */
static JsonVal *construir_documento(const App *app)
{
    JsonVal *raiz = json_nuevo_objeto();
    JsonVal *arr;
    size_t k;

    if (raiz == NULL) {
        return NULL;
    }
    if (obj_pone(raiz, "version", json_nuevo_num(1)) != OK) {
        goto memoria;
    }

    arr = json_nuevo_arreglo();
    if (arr == NULL) {
        goto memoria;
    }
    for (k = 0; k < app->libros.len; k++) {
        if (arr_pone(arr, libro_json(&app->libros.items[k])) != OK) {
            json_free(arr);
            goto memoria;
        }
    }
    if (json_obj_agregar(raiz, "libros", arr) != OK) {
        json_free(arr);
        goto memoria;
    }

    arr = json_nuevo_arreglo();
    if (arr == NULL) {
        goto memoria;
    }
    for (k = 0; k < app->estudiantes.len; k++) {
        if (arr_pone(arr, estudiante_json(&app->estudiantes.items[k])) != OK) {
            json_free(arr);
            goto memoria;
        }
    }
    if (json_obj_agregar(raiz, "estudiantes", arr) != OK) {
        json_free(arr);
        goto memoria;
    }

    arr = json_nuevo_arreglo();
    if (arr == NULL) {
        goto memoria;
    }
    for (k = 0; k < app->empleados.len; k++) {
        if (arr_pone(arr, empleado_json(&app->empleados.items[k])) != OK) {
            json_free(arr);
            goto memoria;
        }
    }
    if (json_obj_agregar(raiz, "empleados", arr) != OK) {
        json_free(arr);
        goto memoria;
    }

    arr = json_nuevo_arreglo();
    if (arr == NULL) {
        goto memoria;
    }
    for (k = 0; k < app->prestamos.len; k++) {
        if (arr_pone(arr, prestamo_json(&app->prestamos.items[k])) != OK) {
            json_free(arr);
            goto memoria;
        }
    }
    if (json_obj_agregar(raiz, "prestamos", arr) != OK) {
        json_free(arr);
        goto memoria;
    }

    return raiz;

memoria:
    json_free(raiz);
    return NULL;
}

/* --- Escritura atomica --------------------------------------------------- */

static char *ruta_con_sufijo(const char *ruta, const char *sufijo)
{
    size_t n = strlen(ruta);
    size_t m = strlen(sufijo);
    char *p = (char *)malloc(n + m + 1);

    if (p == NULL) {
        return NULL;
    }
    memcpy(p, ruta, n);
    memcpy(p + n, sufijo, m + 1);
    return p;
}

static int existe_archivo(const char *ruta)
{
    FILE *f = fopen(ruta, "rb");

    if (f != NULL) {
        fclose(f);
        return 1;
    }
    return (errno != ENOENT);
}

/* Crea los directorios intermedios de una ruta de archivo. Los fallos no se
 * consideran definitivos: fopen() del temporal informara el error real. */
static void asegurar_directorios(const char *ruta)
{
    char *copia = bib_strdup(ruta);
    size_t i;
    size_t n;

    if (copia == NULL) {
        return;
    }
    n = strlen(copia);

    for (i = 1; i < n; i++) {
        if (copia[i] == '/' || copia[i] == '\\') {
            char separador = copia[i];

            if (separador == '\\' && i == 2 && copia[1] == ':') {
                continue; /* "C:\" */
            }
            copia[i] = '\0';
            (void)bib_mkdir(copia);
            copia[i] = separador;
        }
    }
    free(copia);
}

static int copiar_archivo(const char *origen, const char *destino, Error *e)
{
    FILE *in = fopen(origen, "rb");
    FILE *out = NULL;
    char bloque[65536];
    size_t n;
    int fallo = 0;

    if (in == NULL) {
        error_set(e, ERR_IO, "no se pudo abrir '%s' para la copia de respaldo",
                  origen);
        return ERR_IO;
    }

    out = fopen(destino, "wb");
    if (out == NULL) {
        fclose(in);
        error_set(e, ERR_IO, "no se pudo crear '%s'", destino);
        return ERR_IO;
    }

    while ((n = fread(bloque, 1, sizeof bloque, in)) > 0) {
        if (fwrite(bloque, 1, n, out) != n) {
            fallo = 1;
            break;
        }
    }
    if (ferror(in)) {
        fallo = 1;
    }
    if (fclose(out) != 0) {
        fallo = 1;
    }
    fclose(in);

    if (fallo) {
        remove(destino);
        error_set(e, ERR_IO, "fallo al copiar '%s' a '%s'", origen, destino);
        return ERR_IO;
    }
    return OK;
}

static int escribir_atomico(const char *ruta, const char *datos, size_t largo,
                            Error *e)
{
    char *tmp = ruta_con_sufijo(ruta, ".tmp");
    char *bak = ruta_con_sufijo(ruta, ".bak");
    FILE *f;
    int r = OK;

    if (tmp == NULL || bak == NULL) {
        free(tmp);
        free(bak);
        error_set(e, ERR_MEMORIA, "sin memoria para la ruta temporal");
        return ERR_MEMORIA;
    }

    asegurar_directorios(ruta);

    f = fopen(tmp, "wb");
    if (f == NULL) {
        error_set(e, ERR_IO, "no se pudo crear '%s'", tmp);
        free(tmp);
        free(bak);
        return ERR_IO;
    }
    if (fwrite(datos, 1, largo, f) != largo) {
        fclose(f);
        remove(tmp);
        error_set(e, ERR_IO, "no se pudo escribir '%s'", tmp);
        free(tmp);
        free(bak);
        return ERR_IO;
    }
    if (fflush(f) != 0 || fclose(f) != 0) {
        remove(tmp);
        error_set(e, ERR_IO, "no se pudo cerrar '%s'", tmp);
        free(tmp);
        free(bak);
        return ERR_IO;
    }

    /* Copia de seguridad de la ultima version valida (si existe). */
    if (existe_archivo(ruta) && copiar_archivo(ruta, bak, e) != OK) {
        remove(tmp);
        free(tmp);
        free(bak);
        return ERR_IO;
    }

#ifdef _WIN32
    if (!MoveFileExA(tmp, ruta, MOVEFILE_REPLACE_EXISTING |
                                    MOVEFILE_WRITE_THROUGH)) {
        remove(tmp);
        error_set(e, ERR_IO, "no se pudo reemplazar '%s'", ruta);
        r = ERR_IO;
    }
#else
    if (rename(tmp, ruta) != 0) {
        remove(tmp);
        error_set(e, ERR_IO, "no se pudo reemplazar '%s'", ruta);
        r = ERR_IO;
    }
#endif

    free(tmp);
    free(bak);
    return r;
}

/* --- Textos persistibles ------------------------------------------------- */

static int texto_persistible(const char *s)
{
    size_t i;

    if (s == NULL) {
        return 0;
    }
    for (i = 0; s[i] != '\0'; i++) {
        unsigned char c = (unsigned char)s[i];

        if (c < 0x20 || c == 0x7F) {
            return 0; /* spec 6.2: no se persisten bytes de control */
        }
    }
    return 1;
}

static int app_textos_validos(const App *app, Error *e)
{
    size_t i;

    for (i = 0; i < app->libros.len; i++) {
        if (!texto_persistible(app->libros.items[i].titulo) ||
            !texto_persistible(app->libros.items[i].autor)) {
            error_set(e, ERR_VALIDACION,
                      "el libro %d contiene caracteres de control",
                      app->libros.items[i].id);
            return ERR_VALIDACION;
        }
    }
    for (i = 0; i < app->estudiantes.len; i++) {
        if (!texto_persistible(app->estudiantes.items[i].nombre) ||
            !texto_persistible(app->estudiantes.items[i].carrera)) {
            error_set(e, ERR_VALIDACION,
                      "el estudiante %d contiene caracteres de control",
                      app->estudiantes.items[i].id);
            return ERR_VALIDACION;
        }
    }
    for (i = 0; i < app->empleados.len; i++) {
        if (!texto_persistible(app->empleados.items[i].nombre) ||
            !texto_persistible(app->empleados.items[i].rol)) {
            error_set(e, ERR_VALIDACION,
                      "el empleado %d contiene caracteres de control",
                      app->empleados.items[i].id);
            return ERR_VALIDACION;
        }
    }
    return OK;
}

/* --- Guardado ------------------------------------------------------------ */

int persistencia_guardar(const App *app, Error *e)
{
    JsonVal *raiz;
    Buf buf;
    int r;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo al guardar");
        return ERR_VALIDACION;
    }
    if (app->ruta_datos == NULL) {
        error_set(e, ERR_VALIDACION, "ruta de datos no definida");
        return ERR_VALIDACION;
    }
    if (app->solo_lectura) {
        error_set(e, ERR_REGLA_NEGOCIO, "archivo en solo lectura");
        return ERR_REGLA_NEGOCIO;
    }

    r = persistencia_verificar(app, e);
    if (r != OK) {
        return r;
    }
    r = app_textos_validos(app, e);
    if (r != OK) {
        return r;
    }

    raiz = construir_documento(app);
    if (raiz == NULL) {
        error_set(e, ERR_MEMORIA, "sin memoria para serializar el estado");
        return ERR_MEMORIA;
    }

    buf_init(&buf);
    r = json_serializar(raiz, &buf, 1);
    json_free(raiz);

    if (r != OK) {
        buf_free(&buf);
        error_set(e, (r == ERR_MEMORIA) ? ERR_MEMORIA : ERR_VALIDACION,
                  (r == ERR_MEMORIA)
                      ? "sin memoria al serializar el estado"
                      : "el estado contiene texto no persistible");
        return (r == ERR_MEMORIA) ? ERR_MEMORIA : ERR_VALIDACION;
    }
    if (buf_agregar(&buf, "\n", 1) != OK) {
        buf_free(&buf);
        error_set(e, ERR_MEMORIA, "sin memoria al serializar el estado");
        return ERR_MEMORIA;
    }

    r = escribir_atomico(app->ruta_datos, buf_datos(&buf), buf.len, e);
    buf_free(&buf);
    return r;
}

int persistencia_autoguardar(App *app, Error *e)
{
    int r;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo al autoguardar");
        return ERR_VALIDACION;
    }
    if (!app->hay_cambios) {
        return OK; /* nada que persistir */
    }

    r = persistencia_guardar(app, e);
    if (r == OK) {
        app->hay_cambios = 0;
    }
    return r;
}

int persistencia_guardar_manual(App *app, Error *e)
{
    int r;

    if (app == NULL) {
        error_set(e, ERR_VALIDACION, "estado nulo al guardar");
        return ERR_VALIDACION;
    }

    r = persistencia_guardar(app, e);
    if (r == OK) {
        app->hay_cambios = 0;
    }
    return r;
}
