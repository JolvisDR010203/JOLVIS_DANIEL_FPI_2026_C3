/* Pruebas de F5: carga tolerante, modo solo lectura, escritura atomica,
 * copia .bak, autoguardado y verificacion de INV-01..07.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define bib_mkdir_test(ruta) _mkdir(ruta)
#define bib_rmdir_test(ruta) _rmdir(ruta)
#else
#include <sys/stat.h>
#include <unistd.h>
#define bib_mkdir_test(ruta) mkdir((ruta), 0755)
#define bib_rmdir_test(ruta) rmdir(ruta)
#endif

#include "app.h"
#include "empleado.h"
#include "error.h"
#include "estudiante.h"
#include "libro.h"
#include "persistencia.h"
#include "prestamo.h"
#include "util.h"

#define TMP_DIR "tests/.tmp_persistencia"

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

/* --- Utilidades de archivos --------------------------------------------- */

static int existe_archivo(const char *ruta)
{
    FILE *f = fopen(ruta, "rb");

    if (f != NULL) {
        fclose(f);
        return 1;
    }
    return 0;
}

static char *leer_todo(const char *ruta)
{
    FILE *f = fopen(ruta, "rb");
    long n;
    char *b;

    if (f == NULL) {
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    b = (char *)malloc((size_t)n + 1);
    if (b != NULL) {
        size_t leido = fread(b, 1, (size_t)n, f);
        b[leido] = '\0';
    }
    fclose(f);
    return b;
}

static int escribir_texto(const char *ruta, const char *texto)
{
    FILE *f = fopen(ruta, "wb");

    if (f == NULL) {
        return 0;
    }
    if (texto != NULL && texto[0] != '\0') {
        if (fwrite(texto, 1, strlen(texto), f) != strlen(texto)) {
            fclose(f);
            return 0;
        }
    }
    return fclose(f) == 0;
}

static const char *ruta_fixture(const char *nombre, char *buf, size_t cap)
{
    snprintf(buf, cap, "tests/fixtures/%s", nombre);
    if (!existe_archivo(buf)) {
        snprintf(buf, cap, "../tests/fixtures/%s", nombre);
    }
    return buf;
}

static int app_con_ruta(App *app, const char *ruta)
{
    if (app_init(app) != OK) {
        return 0;
    }
    free(app->ruta_datos);
    app->ruta_datos = bib_strdup(ruta);
    return app->ruta_datos != NULL;
}

static int cargar_fixture(App *app, const char *nombre, Error *e)
{
    char buf[512];

    if (!app_con_ruta(app, ruta_fixture(nombre, buf, sizeof buf))) {
        return ERR_MEMORIA;
    }
    return persistencia_cargar(app, e);
}

/* Escribe `texto` en el archivo temporal indicado y lo carga en app. */
static int cargar_texto(App *app, const char *ruta, const char *texto,
                        Error *e)
{
    if (!escribir_texto(ruta, texto)) {
        return ERR_IO;
    }
    if (!app_con_ruta(app, ruta)) {
        return ERR_MEMORIA;
    }
    return persistencia_cargar(app, e);
}

/* --- Pruebas ------------------------------------------------------------- */

static void preparar_tmp(void)
{
    bib_mkdir_test(TMP_DIR);
    remove(TMP_DIR "/no_existe.json");
    remove(TMP_DIR "/caso.json");
    remove(TMP_DIR "/guardado.json");
    remove(TMP_DIR "/guardado.json.tmp");
    remove(TMP_DIR "/guardado.json.bak");
    remove(TMP_DIR "/auto.json");
    remove(TMP_DIR "/auto.json.tmp");
    remove(TMP_DIR "/manual.json");
    remove(TMP_DIR "/solo.json");
    remove(TMP_DIR "/forzar.json");
    remove(TMP_DIR "/forzar.json.bak");
}

static void limpiar_tmp(void)
{
    remove(TMP_DIR "/no_existe.json");
    remove(TMP_DIR "/caso.json");
    remove(TMP_DIR "/guardado.json");
    remove(TMP_DIR "/guardado.json.tmp");
    remove(TMP_DIR "/guardado.json.bak");
    remove(TMP_DIR "/auto.json");
    remove(TMP_DIR "/auto.json.tmp");
    remove(TMP_DIR "/manual.json");
    remove(TMP_DIR "/solo.json");
    remove(TMP_DIR "/forzar.json");
    remove(TMP_DIR "/forzar.json.tmp");
    remove(TMP_DIR "/forzar.json.bak");
    bib_rmdir_test(TMP_DIR);
}

static void pruebas_fixture_valido(void)
{
    App app;
    Error e;

    printf("-- fixture valido --\n");

    error_limpiar(&e);
    check_int("cargar valido.json", OK, cargar_fixture(&app, "valido.json", &e));
    check_int("2 libros", 2, (long)app.libros.len);
    check_int("1 estudiante", 1, (long)app.estudiantes.len);
    check_int("1 empleado", 1, (long)app.empleados.len);
    check_int("1 prestamo", 1, (long)app.prestamos.len);
    check_int("solo_lectura desactivado", 0, app.solo_lectura);
    check_int("hay_cambios desactivado", 0, app.hay_cambios);
    check_int("disponible libro 1", 2, app.libros.items[0].cantidad_disponible);
    check_str("titulo con acentos", "Cien años de soledad",
              app.libros.items[0].titulo);
    check_str("nombre con acentos", "Ana Pérez",
              app.estudiantes.items[0].nombre);
    check_int("estado ACTIVO", PRESTAMO_ACTIVO, app.prestamos.items[0].estado);
    check_contiene("mensaje Cargado", app.mensaje, "Cargado");
    check_contiene("conteo en mensaje", app.mensaje, "2 libros");

    check_int("verificar invariantes", OK, persistencia_verificar(&app, &e));

    app_free(&app);
}

static void pruebas_archivo_inexistente(void)
{
    App app;
    Error e;

    printf("-- archivo inexistente --\n");

    error_limpiar(&e);
    check_int("cargar inexistente", OK,
              app_con_ruta(&app, TMP_DIR "/no_existe.json") ?
                  persistencia_cargar(&app, &e) : ERR_MEMORIA);
    check_int("colecciones vacias", 0, (long)app.libros.len);
    check_int("sin solo lectura", 0, app.solo_lectura);
    check_contiene("mensaje Nuevo", app.mensaje, "Nuevo");
    check_int("se permite guardar", OK,
              persistencia_guardar_manual(&app, &e));
    check_int("archivo creado", 1,
              existe_archivo(TMP_DIR "/no_existe.json"));

    app_free(&app);
}

static void pruebas_corruptos(void)
{
    App app;
    Error e;
    char *antes;
    char *despues;
    char buf[512];

    printf("-- archivos corruptos y modo solo lectura --\n");

    /* Vacio (0 bytes). */
    error_limpiar(&e);
    check_int("cargar vacio.json", ERR_JSON,
              cargar_fixture(&app, "vacio.json", &e));
    check_int("vacio entra en solo lectura", 1, app.solo_lectura);
    check_int("vacio sin datos", 0, (long)app.libros.len);
    check_int("vacio informa posicion", 1, e.linea);
    check_contiene("mensaje solo lectura", app.mensaje, "SOLO LECTURA");
    app_free(&app);

    /* Sintaxis invalida. */
    error_limpiar(&e);
    check_int("cargar corrupto_sintaxis.json", ERR_JSON,
              cargar_fixture(&app, "corrupto_sintaxis.json", &e));
    check_int("sintaxis entra en solo lectura", 1, app.solo_lectura);
    check_int("sintaxis informa linea", 1, e.linea > 0);
    check_int("sintaxis informa columna", 1, e.columna > 0);

    ruta_fixture("corrupto_sintaxis.json", buf, sizeof buf);
    antes = leer_todo(buf);
    check_int("guardar bloqueado", ERR_REGLA_NEGOCIO,
              persistencia_guardar(&app, &e));
    check_contiene("mensaje de solo lectura", e.mensaje, "solo lectura");
    app.hay_cambios = 1;
    check_int("autoguardado bloqueado", ERR_REGLA_NEGOCIO,
              persistencia_autoguardar(&app, &e));
    app.hay_cambios = 0;
    despues = leer_todo(buf);
    check_int("archivo intacto", 1,
              antes != NULL && despues != NULL && strcmp(antes, despues) == 0);
    free(antes);
    free(despues);
    app_free(&app);

    /* Semantica invalida: referencia colgante. */
    error_limpiar(&e);
    check_int("cargar corrupto_semantico.json", ERR_JSON,
              cargar_fixture(&app, "corrupto_semantico.json", &e));
    check_int("semantico entra en solo lectura", 1, app.solo_lectura);
    check_contiene("detalle INV-04", e.mensaje, "INV-04");
    check_int("semantico sin datos", 0, (long)app.prestamos.len);
    app_free(&app);
}

static void pruebas_documentos_vacios_y_version(void)
{
    App app;
    Error e;

    printf("-- documentos vacios y version --\n");

    error_limpiar(&e);
    check_int("cargar {}", OK,
              cargar_texto(&app, TMP_DIR "/caso.json", "{}", &e));
    check_int("{} sin libros", 0, (long)app.libros.len);
    check_int("{} no es solo lectura", 0, app.solo_lectura);
    check_contiene("{} mensaje Cargado", app.mensaje, "Cargado (0 libros");
    app_free(&app);

    error_limpiar(&e);
    check_int("sin version", OK,
              cargar_texto(&app, TMP_DIR "/caso.json",
                           "{\"libros\":[{\"id\":1,\"titulo\":\"A\","
                           "\"autor\":\"B\",\"cantidad_total\":1,"
                           "\"cantidad_disponible\":1}]}",
                           &e));
    check_int("libro sin version", 1, (long)app.libros.len);
    app_free(&app);

    error_limpiar(&e);
    check_int("version 2 rechazada", ERR_JSON,
              cargar_texto(&app, TMP_DIR "/caso.json", "{\"version\":2}",
                           &e));
    check_int("version 2 solo lectura", 1, app.solo_lectura);
    app_free(&app);

    error_limpiar(&e);
    check_int("version string rechazada", ERR_JSON,
              cargar_texto(&app, TMP_DIR "/caso.json",
                           "{\"version\":\"1\"}", &e));
    app_free(&app);
}

static void pruebas_semantica_generada(void)
{
    App app;
    Error e;
    static const char *casos[] = {
        /* tipo erroneo en id */
        "{\"libros\":[{\"id\":\"1\",\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":1,\"cantidad_disponible\":1}]}",
        /* campo obligatorio ausente */
        "{\"libros\":[{\"id\":1,\"autor\":\"B\",\"cantidad_total\":1,"
        "\"cantidad_disponible\":1}]}",
        /* id duplicado (INV-01) */
        "{\"libros\":[{\"id\":1,\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":1,\"cantidad_disponible\":1},"
        "{\"id\":1,\"titulo\":\"C\",\"autor\":\"D\","
        "\"cantidad_total\":1,\"cantidad_disponible\":1}]}",
        /* inventario inconsistente (INV-03) */
        "{\"libros\":[{\"id\":1,\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":3,\"cantidad_disponible\":1}]}",
        /* ACTIVO con fecha de devolucion (INV-05) */
        "{\"libros\":[{\"id\":1,\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":1,\"cantidad_disponible\":0}],"
        "\"estudiantes\":[{\"id\":1,\"nombre\":\"E\",\"carrera\":\"C\","
        "\"activo\":1}],"
        "\"empleados\":[{\"id\":1,\"nombre\":\"M\",\"rol\":\"R\","
        "\"activo\":1}],"
        "\"prestamos\":[{\"id\":1,\"libro_id\":1,\"estudiante_id\":1,"
        "\"empleado_id\":1,\"fecha_prestamo\":\"2026-01-01\","
        "\"fecha_limite\":\"2026-01-24\",\"fecha_devolucion\":\"2026-01-10\","
        "\"estado\":\"ACTIVO\"}]}",
        /* fecha limite anterior (INV-06) */
        "{\"libros\":[{\"id\":1,\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":1,\"cantidad_disponible\":0}],"
        "\"estudiantes\":[{\"id\":1,\"nombre\":\"E\",\"carrera\":\"C\","
        "\"activo\":1}],"
        "\"empleados\":[{\"id\":1,\"nombre\":\"M\",\"rol\":\"R\","
        "\"activo\":1}],"
        "\"prestamos\":[{\"id\":1,\"libro_id\":1,\"estudiante_id\":1,"
        "\"empleado_id\":1,\"fecha_prestamo\":\"2026-01-24\","
        "\"fecha_limite\":\"2026-01-01\",\"fecha_devolucion\":\"\","
        "\"estado\":\"ACTIVO\"}]}",
        /* dos ACTIVO del mismo par (INV-07) */
        "{\"libros\":[{\"id\":1,\"titulo\":\"A\",\"autor\":\"B\","
        "\"cantidad_total\":3,\"cantidad_disponible\":1}],"
        "\"estudiantes\":[{\"id\":1,\"nombre\":\"E\",\"carrera\":\"C\","
        "\"activo\":1}],"
        "\"empleados\":[{\"id\":1,\"nombre\":\"M\",\"rol\":\"R\","
        "\"activo\":1}],"
        "\"prestamos\":["
        "{\"id\":1,\"libro_id\":1,\"estudiante_id\":1,\"empleado_id\":1,"
        "\"fecha_prestamo\":\"2026-01-01\",\"fecha_limite\":\"2026-01-24\","
        "\"fecha_devolucion\":\"\",\"estado\":\"ACTIVO\"},"
        "{\"id\":2,\"libro_id\":1,\"estudiante_id\":1,\"empleado_id\":1,"
        "\"fecha_prestamo\":\"2026-01-02\",\"fecha_limite\":\"2026-01-25\","
        "\"fecha_devolucion\":\"\",\"estado\":\"ACTIVO\"}]}"
    };
    static const char *detalles[] = {
        "entero", "falta", "INV-01", "INV-03", "INV-05", "INV-06", "INV-07"
    };
    size_t i;

    printf("-- semantica generada --\n");

    for (i = 0; i < sizeof casos / sizeof casos[0]; i++) {
        char caso[64];

        snprintf(caso, sizeof caso, "caso semantico %lu", (unsigned long)i);
        error_limpiar(&e);
        check_int(caso, ERR_JSON,
                  cargar_texto(&app, TMP_DIR "/caso.json", casos[i], &e));
        check_int("  queda en solo lectura", 1, app.solo_lectura);
        snprintf(caso, sizeof caso, "  detalle %lu", (unsigned long)i);
        check_contiene(caso, e.mensaje, detalles[i]);
        app_free(&app);
    }
}

static void pruebas_guardado_redondo(void)
{
    App a;
    App b;
    App c;
    Error e;
    char *antes;

    printf("-- guardado y recarga --\n");

    error_limpiar(&e);
    check_int("app para guardar", 1,
              app_con_ruta(&a, TMP_DIR "/guardado.json"));
    check_int("libro", OK,
              libro_crear(&a.libros, "Titulo \"citado\" \\ fin",
                          "Año Ñandú", 2, 1, &e));
    check_int("estudiante", OK,
              estudiante_crear(&a.estudiantes, "Ana", "Sistemas", 1, &e));
    check_int("empleado", OK,
              empleado_crear(&a.empleados, "Luis", "Bibliotecario", 1, &e));
    check_int("prestamo", OK,
              prestamo_crear(&a.prestamos, &a.libros, &a.estudiantes,
                             &a.empleados, 1, 1, 1, "2026-01-10",
                             "2026-02-02", &e));
    a.hay_cambios = 1;

    check_int("autoguardado", OK, persistencia_autoguardar(&a, &e));
    check_int("flag limpio", 0, a.hay_cambios);
    check_int("archivo creado", 1, existe_archivo(TMP_DIR "/guardado.json"));
    check_int("sin temporal", 0,
              existe_archivo(TMP_DIR "/guardado.json.tmp"));
    check_int("sin bak en primera escritura", 0,
              existe_archivo(TMP_DIR "/guardado.json.bak"));

    antes = leer_todo(TMP_DIR "/guardado.json");
    check_contiene("escapa comillas", antes, "\\\"citado\\\"");
    check_contiene("escapa barra invertida", antes, "\\\\ fin");
    check_contiene("UTF-8 literal", antes, "Ñandú");
    free(antes);

    check_int("recarga", 1, app_con_ruta(&b, TMP_DIR "/guardado.json"));
    check_int("cargar guardado", OK, persistencia_cargar(&b, &e));
    check_int("libros recargados", 1, (long)b.libros.len);
    check_str("titulo identico", "Titulo \"citado\" \\ fin",
              b.libros.items[0].titulo);
    check_str("autor identico", "Año Ñandú", b.libros.items[0].autor);
    check_int("disponible recargado", 1,
              b.libros.items[0].cantidad_disponible);
    check_int("prestamo recargado", 1, (long)b.prestamos.len);
    check_str("fecha limite recargada", "2026-02-02",
              b.prestamos.items[0].fecha_limite);
    check_int("sin solo lectura", 0, b.solo_lectura);
    app_free(&b);

    /* Segunda escritura: se conserva la version anterior en .bak. */
    free(a.libros.items[0].titulo);
    a.libros.items[0].titulo = bib_strdup("Titulo nuevo");
    a.hay_cambios = 1;
    check_int("segundo autoguardado", OK, persistencia_autoguardar(&a, &e));
    check_int("bak creado", 1, existe_archivo(TMP_DIR "/guardado.json.bak"));

    antes = leer_todo(TMP_DIR "/guardado.json.bak");
    check_contiene("bak conserva el titulo previo", antes, "citado");
    free(antes);

    check_int("recarga final", 1, app_con_ruta(&c, TMP_DIR "/guardado.json"));
    check_int("cargar final", OK, persistencia_cargar(&c, &e));
    check_str("titulo actualizado", "Titulo nuevo", c.libros.items[0].titulo);
    app_free(&c);

    app_free(&a);
}

static void pruebas_autoguardado_y_manual(void)
{
    App app;
    Error e;

    printf("-- autoguardado y guardado manual --\n");

    error_limpiar(&e);
    check_int("app", 1, app_con_ruta(&app, TMP_DIR "/auto.json"));

    check_int("autoguardar sin cambios", OK,
              persistencia_autoguardar(&app, &e));
    check_int("no crea archivo", 0, existe_archivo(TMP_DIR "/auto.json"));

    app.hay_cambios = 1;
    check_int("autoguardar con cambios", OK,
              persistencia_autoguardar(&app, &e));
    check_int("crea archivo", 1, existe_archivo(TMP_DIR "/auto.json"));
    check_int("limpia flag", 0, app.hay_cambios);
    app_free(&app);

    check_int("app manual", 1, app_con_ruta(&app, TMP_DIR "/manual.json"));
    check_int("guardado manual sin cambios", OK,
              persistencia_guardar_manual(&app, &e));
    check_int("manual crea archivo", 1,
              existe_archivo(TMP_DIR "/manual.json"));
    check_int("manual limpia flag", 0, app.hay_cambios);
    app_free(&app);
}

static void pruebas_solo_lectura_y_forzar(void)
{
    App app;
    Error e;

    printf("-- solo lectura y --force-overwrite --\n");

    error_limpiar(&e);
    check_int("app", 1, app_con_ruta(&app, TMP_DIR "/solo.json"));
    app.solo_lectura = 1;
    check_int("guardar bloqueado", ERR_REGLA_NEGOCIO,
              persistencia_guardar_manual(&app, &e));
    check_int("no crea archivo", 0, existe_archivo(TMP_DIR "/solo.json"));
    app.hay_cambios = 1;
    check_int("autoguardado bloqueado", ERR_REGLA_NEGOCIO,
              persistencia_autoguardar(&app, &e));
    app_free(&app);

    /* Flujo de --force-overwrite: tras confirmar, se limpia solo_lectura y
     * se escribe un estado vacio valido sobre el archivo corrupto. */
    error_limpiar(&e);
    check_int("cargar corrupto", ERR_JSON,
              cargar_texto(&app, TMP_DIR "/forzar.json", "{ roto", &e));
    check_int("solo lectura", 1, app.solo_lectura);
    app.solo_lectura = 0; /* confirmacion explicita del usuario */
    check_int("guardar forzado", OK, persistencia_guardar_manual(&app, &e));
    check_int("archivo reescrito", 1,
              existe_archivo(TMP_DIR "/forzar.json"));

    {
        App otra;

        check_int("recargar forzado", 1,
                  app_con_ruta(&otra, TMP_DIR "/forzar.json"));
        check_int("forzado es valido", OK, persistencia_cargar(&otra, &e));
        check_int("forzado vacio", 0, (long)otra.libros.len);
        app_free(&otra);
    }
    app_free(&app);
}

static void pruebas_verificar(void)
{
    App app;
    Error e;
    Prestamo p;

    printf("-- verificacion de invariantes --\n");

    error_limpiar(&e);
    check_int("app", 1, app_con_ruta(&app, TMP_DIR "/caso.json"));
    check_int("vacia cumple invariantes", OK,
              persistencia_verificar(&app, &e));

    check_int("libro", OK, libro_crear(&app.libros, "A", "B", 1, 1, &e));
    check_int("libro 2", OK, libro_crear(&app.libros, "C", "D", 1, 2, &e));
    app.libros.items[1].id = 1;
    check_int("INV-01 duplicado", ERR_JSON,
              persistencia_verificar(&app, &e));
    check_contiene("detalle INV-01", e.mensaje, "INV-01");
    app.libros.items[1].id = 2;

    app.libros.items[0].cantidad_disponible = 0;
    check_int("INV-03 inventario", ERR_JSON,
              persistencia_verificar(&app, &e));
    check_contiene("detalle INV-03", e.mensaje, "INV-03");
    app.libros.items[0].cantidad_disponible = 1;

    check_int("estudiante", OK,
              estudiante_crear(&app.estudiantes, "E", "C", 1, &e));
    check_int("empleado", OK,
              empleado_crear(&app.empleados, "M", "R", 1, &e));

    memset(&p, 0, sizeof p);
    p.id = 1;
    p.libro_id = 99;
    p.estudiante_id = 1;
    p.empleado_id = 1;
    strcpy(p.fecha_prestamo, "2026-01-10");
    strcpy(p.fecha_limite, "2026-02-02");
    p.estado = PRESTAMO_ACTIVO;
    check_int("prestamo colgante", OK, prestamos_push(&app.prestamos, &p));
    check_int("INV-04 referencia", ERR_JSON,
              persistencia_verificar(&app, &e));
    check_contiene("detalle INV-04", e.mensaje, "INV-04");

    app.prestamos.items[0].libro_id = 1;
    app.libros.items[0].cantidad_disponible = 0;
    check_int("prestamo valido", OK, persistencia_verificar(&app, &e));

    p.id = 2;
    p.libro_id = 1;
    app.libros.items[0].cantidad_total = 2; /* dos activos caben en total */
    check_int("segundo activo", OK, prestamos_push(&app.prestamos, &p));
    app.libros.items[0].cantidad_disponible = 0;
    check_int("INV-07 par duplicado", ERR_JSON,
              persistencia_verificar(&app, &e));
    check_contiene("detalle INV-07", e.mensaje, "INV-07");

    app_free(&app);
}

int main(void)
{
    printf("== F5: persistencia JSON ==\n\n");

    preparar_tmp();
    pruebas_fixture_valido();
    pruebas_archivo_inexistente();
    pruebas_corruptos();
    pruebas_documentos_vacios_y_version();
    pruebas_semantica_generada();
    pruebas_guardado_redondo();
    pruebas_autoguardado_y_manual();
    pruebas_solo_lectura_y_forzar();
    pruebas_verificar();
    limpiar_tmp();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return (g_fallos == 0) ? 0 : 1;
}
