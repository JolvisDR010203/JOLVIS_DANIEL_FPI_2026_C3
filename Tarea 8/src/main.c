#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_acciones.h"
#include "consola.h"
#include "entrada.h"
#include "error.h"
#include "persistencia.h"
#include "prestamo.h"
#include "tui.h"
#include "util.h"

/* Punto de entrada. El bucle TUI y el despacho de acciones viven en
 * src/app.c (F7). */

typedef struct {
    const char *ruta_datos;
    int dias_prestamo;
    int ascii;
    int sin_color;
    int check;
    int force_overwrite;
} Opciones;

static void imprimir_ayuda(void)
{
    printf("%s v%s\n\n", BIB_NOMBRE, BIB_VERSION);
    printf("Uso:\n");
    printf("  biblioteca [opciones]\n\n");
    printf("Opciones:\n");
    printf("  --data <ruta>          Ruta del archivo JSON (def. %s)\n",
           BIB_RUTA_DATOS_DEFECTO);
    printf("  --dias-prestamo <N>    Dias por defecto del plazo, %d..%d (def. %d)\n",
           BIB_DIAS_PRESTAMO_MIN, BIB_DIAS_PRESTAMO_MAX,
           BIB_DIAS_PRESTAMO_DEFECTO);
    printf("  --ascii                Sustituye caracteres de caja por ASCII\n");
    printf("  --no-color             Desactiva secuencias ANSI\n");
    printf("  --check                Valida el archivo de datos y sale (sin TUI)\n");
    printf("  --force-overwrite      Permite iniciar vacio sobre un archivo corrupto\n");
    printf("  --version              Muestra la version y sale\n");
    printf("  --help                 Muestra esta ayuda y sale\n");
}

/* Reconoce "--nombre" y "--nombre=valor". Devuelve 1 si coincide. */
static int opcion_con_valor(const char *arg, const char *nombre,
                            const char **valor)
{
    size_t n = strlen(nombre);

    if (strncmp(arg, nombre, n) != 0) {
        return 0;
    }
    if (arg[n] == '\0') {
        *valor = NULL;
        return 1;
    }
    if (arg[n] == '=') {
        *valor = arg + n + 1;
        return 1;
    }
    return 0;
}

static int parsear_dias(const char *texto, int *salida)
{
    char *fin = NULL;
    long valor;

    if (texto == NULL || *texto == '\0') {
        return 0;
    }

    valor = strtol(texto, &fin, 10);
    if (fin == texto || fin == NULL || *fin != '\0') {
        return 0;
    }
    if (valor < BIB_DIAS_PRESTAMO_MIN || valor > BIB_DIAS_PRESTAMO_MAX) {
        return 0;
    }

    *salida = (int)valor;
    return 1;
}

static int error_uso(const char *mensaje)
{
    fprintf(stderr, "Error: %s (ERR_VALIDACION)\n", mensaje);
    fprintf(stderr, "Use --help para ver las opciones.\n");
    return 1;
}

static int codigo_salida(int resultado)
{
    switch (resultado) {
    case OK:          return 0;
    case ERR_JSON:    return 2;
    case ERR_IO:      return 3;
    case ERR_MEMORIA: return 4;
    default:          return 1;
    }
}

static int ejecutar_check(const Opciones *op)
{
    App app;
    Error e;
    int r;
    int codigo;

    if (app_init(&app) != OK) {
        fprintf(stderr, "Error: sin memoria al iniciar (ERR_MEMORIA)\n");
        return 4;
    }
    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(op->ruta_datos);
    if (app.ruta_datos == NULL) {
        app_free(&app);
        fprintf(stderr, "Error: sin memoria al copiar la ruta (ERR_MEMORIA)\n");
        return 4;
    }

    error_limpiar(&e);
    r = persistencia_cargar(&app, &e);

    if (r == OK) {
        printf("OK: %s (%lu libros, %lu estudiantes, %lu empleados, "
               "%lu prestamos)\n",
               op->ruta_datos,
               (unsigned long)app.libros.len,
               (unsigned long)app.estudiantes.len,
               (unsigned long)app.empleados.len,
               (unsigned long)app.prestamos.len);
    } else {
        fprintf(stderr, "Error: %s", e.mensaje);
        if (e.linea > 0) {
            fprintf(stderr, " linea %d col %d", e.linea, e.columna);
        }
        fprintf(stderr, " (%s)\n", error_codigo_nombre(e.codigo));
    }

    codigo = codigo_salida(r);
    app_free(&app);
    return codigo;
}

int main(int argc, char **argv)
{
    Opciones op;
    ConsolaOpciones cop;
    App app;
    Error e;
    int i;
    int r;
    int codigo;

    op.ruta_datos = BIB_RUTA_DATOS_DEFECTO;
    op.dias_prestamo = BIB_DIAS_PRESTAMO_DEFECTO;
    op.ascii = 0;
    op.sin_color = 0;
    op.check = 0;
    op.force_overwrite = 0;

    for (i = 1; i < argc; i++) {
        const char *arg = argv[i];
        const char *valor = NULL;

        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            imprimir_ayuda();
            return 0;
        }
        if (strcmp(arg, "--version") == 0 || strcmp(arg, "-V") == 0) {
            printf("%s v%s\n", BIB_NOMBRE, BIB_VERSION);
            return 0;
        }
        if (strcmp(arg, "--ascii") == 0) {
            op.ascii = 1;
            continue;
        }
        if (strcmp(arg, "--no-color") == 0) {
            op.sin_color = 1;
            continue;
        }
        if (strcmp(arg, "--check") == 0) {
            op.check = 1;
            continue;
        }
        if (strcmp(arg, "--force-overwrite") == 0) {
            op.force_overwrite = 1;
            continue;
        }

        if (opcion_con_valor(arg, "--data", &valor)) {
            if (valor == NULL) {
                if (++i >= argc) {
                    return error_uso("--data requiere un valor");
                }
                valor = argv[i];
            }
            if (*valor == '\0') {
                return error_uso("--data no puede estar vacio");
            }
            op.ruta_datos = valor;
            continue;
        }

        if (opcion_con_valor(arg, "--dias-prestamo", &valor)) {
            if (valor == NULL) {
                if (++i >= argc) {
                    return error_uso("--dias-prestamo requiere un valor");
                }
                valor = argv[i];
            }
            if (!parsear_dias(valor, &op.dias_prestamo)) {
                fprintf(stderr,
                        "Error: valor invalido para --dias-prestamo: '%s' "
                        "(rango %d..%d) (ERR_VALIDACION)\n",
                        valor, BIB_DIAS_PRESTAMO_MIN, BIB_DIAS_PRESTAMO_MAX);
                return 1;
            }
            continue;
        }

        fprintf(stderr, "Error: opcion desconocida '%s' (ERR_VALIDACION)\n", arg);
        fprintf(stderr, "Use --help para ver las opciones.\n");
        return 1;
    }

    cop.ascii = op.ascii;
    cop.sin_color = op.sin_color;
    consola_iniciar(&cop);

    if (op.check) {
        codigo = ejecutar_check(&op);
        consola_restaurar();
        return codigo;
    }

    if (app_init(&app) != OK) {
        fprintf(stderr, "Error: sin memoria al iniciar (ERR_MEMORIA)\n");
        consola_restaurar();
        return 4;
    }

    free(app.ruta_datos);
    app.ruta_datos = bib_strdup(op.ruta_datos);
    if (app.ruta_datos == NULL) {
        fprintf(stderr, "Error: sin memoria al copiar la ruta (ERR_MEMORIA)\n");
        app_free(&app);
        consola_restaurar();
        return 4;
    }
    app.dias_prestamo = op.dias_prestamo;

    error_limpiar(&e);
    r = persistencia_cargar(&app, &e);

    if (r == ERR_MEMORIA) {
        fprintf(stderr, "Error: %s (ERR_MEMORIA)\n", e.mensaje);
        app_free(&app);
        consola_restaurar();
        return 4;
    }

    if (r != OK) {
        if (op.force_overwrite) {
            char respuesta[16];

            printf("No se pudo cargar '%s': %s\n", op.ruta_datos, e.mensaje);
            printf("Iniciar un estado vacio y sobrescribir al guardar? [s/N]: ");
            fflush(stdout);

            if (fgets(respuesta, sizeof respuesta, stdin) != NULL &&
                (respuesta[0] == 's' || respuesta[0] == 'S')) {
                app.solo_lectura = 0;
                app.hay_cambios = 1;
                app_mensaje(&app, "Iniciando vacio (--force-overwrite)");
            }
        }
    } else if (app.mensaje[0] == '\0') {
        app_mensaje(&app, "Activo");
    }

    tui_iniciar();
    entrada_iniciar();
    codigo = app_ejecutar(&app);
    entrada_restaurar();
    tui_restaurar();

    app_free(&app);
    consola_restaurar();
    return codigo;
}
