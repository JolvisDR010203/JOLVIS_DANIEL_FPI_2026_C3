#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_acciones.h"
#include "app_formularios.h"
#include "empleado.h"
#include "estudiante.h"
#include "formulario.h"
#include "libro.h"
#include "prestamo.h"
#include "tui.h"
#include "util.h"

/* --- Ciclo de vida ------------------------------------------------------- */

int app_init(App *app)
{
    if (app == NULL) {
        return ERR_VALIDACION;
    }

    memset(app, 0, sizeof *app);

    if (libros_init(&app->libros) != OK) {
        return ERR_MEMORIA;
    }
    if (estudiantes_init(&app->estudiantes) != OK) {
        libros_free(&app->libros);
        return ERR_MEMORIA;
    }
    if (empleados_init(&app->empleados) != OK) {
        estudiantes_free(&app->estudiantes);
        libros_free(&app->libros);
        return ERR_MEMORIA;
    }
    if (prestamos_init(&app->prestamos) != OK) {
        empleados_free(&app->empleados);
        estudiantes_free(&app->estudiantes);
        libros_free(&app->libros);
        return ERR_MEMORIA;
    }

    app->ruta_datos = bib_strdup(BIB_RUTA_DATOS_DEFECTO);
    if (app->ruta_datos == NULL) {
        prestamos_free(&app->prestamos);
        empleados_free(&app->empleados);
        estudiantes_free(&app->estudiantes);
        libros_free(&app->libros);
        return ERR_MEMORIA;
    }

    app->dias_prestamo = BIB_DIAS_PRESTAMO_DEFECTO;
    app->solo_lectura = 0;
    app->hay_cambios = 0;
    app->vista_actual = VISTA_PRINCIPAL;
    app->fila_menu = 0;
    app->fila_tabla = 0;
    app->offset_tabla = 0;
    app->foco_derecho = 0;
    app->filtro[0] = '\0';
    app->mensaje[0] = '\0';
    app->detalle_carga[0] = '\0';
    app->terminal_ancho = 80;
    app->terminal_alto = 24;
    return OK;
}

void app_free(App *app)
{
    if (app == NULL) {
        return;
    }

    prestamos_free(&app->prestamos);
    empleados_free(&app->empleados);
    estudiantes_free(&app->estudiantes);
    libros_free(&app->libros);

    free(app->ruta_datos);
    app->ruta_datos = NULL;

    app->solo_lectura = 0;
    app->hay_cambios = 0;
    app->mensaje[0] = '\0';
}

/* --- Navegacion ---------------------------------------------------------- */

static Vista vista_de_menu(int opcion)
{
    switch (opcion) {
    case 0:  return VISTA_LIBROS;
    case 1:  return VISTA_ESTUDIANTES;
    case 2:  return VISTA_EMPLEADOS;
    case 3:  return VISTA_PRESTAMOS;
    default: return VISTA_PRINCIPAL;
    }
}

static void aviso_vista(App *app)
{
    char texto[BIB_MENSAJE_MAX];
    size_t total;

    switch (app->vista_actual) {
    case VISTA_LIBROS:
        total = app->libros.len;
        snprintf(texto, sizeof texto, "Libros: %lu registro(s)",
                 (unsigned long)total);
        break;
    case VISTA_ESTUDIANTES:
        total = app->estudiantes.len;
        snprintf(texto, sizeof texto, "Estudiantes: %lu registro(s)",
                 (unsigned long)total);
        break;
    case VISTA_EMPLEADOS:
        total = app->empleados.len;
        snprintf(texto, sizeof texto, "Empleados: %lu registro(s)",
                 (unsigned long)total);
        break;
    case VISTA_PRESTAMOS:
        total = app->prestamos.len;
        snprintf(texto, sizeof texto, "Prestamos: %lu registro(s)",
                 (unsigned long)total);
        break;
    default:
        app_mensaje(app, "Vista principal");
        return;
    }
    app_mensaje(app, texto);
}

static void ir_a_vista(App *app, Vista v)
{
    app->vista_actual = v;
    app_filtro_limpiar(app);
    app->foco_derecho = (v != VISTA_PRINCIPAL) ? 1 : 0;
    aviso_vista(app);
}

static void mover_seleccion(App *app, int delta)
{
    size_t total = app_total_visible(app, app->vista_actual);
    int fila;

    if (total == 0) {
        app->fila_tabla = 0;
        app->offset_tabla = 0;
        return;
    }

    fila = app->fila_tabla + delta;
    if (fila < 0) {
        fila = 0;
    }
    if ((size_t)fila >= total) {
        fila = (int)total - 1;
    }
    app->fila_tabla = fila;
}

/* --- Salida segura ------------------------------------------------------- */

static int intentar_salir(App *app)
{
    int r;

    if (app->hay_cambios == 0) {
        return 1;
    }

    r = dialogo_salida(app);
    if (r < 0) {
        return 1; /* Ctrl+C en el dialogo: salida segura */
    }
    if (r == 2) {
        return 1; /* descartar */
    }
    if (r == 3) {
        return 0; /* cancelar */
    }

    {
        Error e;

        error_limpiar(&e);
        if (app_guardar_manual(app, &e) == OK) {
            return 1;
        }
        (void)dialogo_error(app, &e);
    }
    return 0;
}

/* Devuelve 1 si la opcion del menu pide salir. */
static int ejecutar_opcion(App *app, int opcion)
{
    if (opcion >= 0 && opcion <= 3) {
        ir_a_vista(app, vista_de_menu(opcion));
        return 0;
    }
    if (opcion == 4) {
        Error e;

        error_limpiar(&e);
        (void)app_guardar_manual(app, &e);
        return 0;
    }
    return intentar_salir(app);
}

/* --- Acciones de la vista activa ---------------------------------------- */

static int accion_nueva(App *app)
{
    switch (app->vista_actual) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS:
        return app_form_libro(app, 1);
    case VISTA_ESTUDIANTES:
        return app_form_estudiante(app, 1);
    case VISTA_EMPLEADOS:
        return app_form_empleado(app, 1);
    case VISTA_PRESTAMOS:
        return app_form_prestamo(app);
    default:
        return 0;
    }
}

static int accion_editar(App *app)
{
    switch (app->vista_actual) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS:
        return app_form_libro(app, 0);
    case VISTA_ESTUDIANTES:
        return app_form_estudiante(app, 0);
    case VISTA_EMPLEADOS:
        return app_form_empleado(app, 0);
    case VISTA_PRESTAMOS:
        app_mensaje(app, "Los prestamos no se editan; use [D] devolver");
        return 0;
    default:
        return 0;
    }
}

static int accion_baja(App *app)
{
    switch (app->vista_actual) {
    case VISTA_PRINCIPAL:
    case VISTA_LIBROS:
        return app_baja_libro(app);
    case VISTA_ESTUDIANTES:
        return app_baja_estudiante(app);
    case VISTA_EMPLEADOS:
        return app_baja_empleado(app);
    case VISTA_PRESTAMOS:
        return app_baja_prestamo(app);
    default:
        return 0;
    }
}

/* --- Bucle principal ----------------------------------------------------- */

int app_ejecutar(App *app)
{
    if (app == NULL) {
        return 1;
    }

    for (;;) {
        int tecla;
        int pagina;
        int r = 0;

        tui_dibujar(app);
        tui_presentar();
        tecla = tui_leer_tecla();
        if (tecla == TUI_TECLA_NINGUNA) {
            continue;
        }

        pagina = app->terminal_alto - 9;
        if (pagina < 1) {
            pagina = 1;
        }

        switch (tecla) {
        case TUI_TECLA_CTRL_C:
            if (intentar_salir(app)) {
                return 130;
            }
            break;

        case TUI_TECLA_ESC:
            if (app->vista_actual != VISTA_PRINCIPAL) {
                ir_a_vista(app, VISTA_PRINCIPAL);
            } else if (intentar_salir(app)) {
                return 0;
            }
            break;

        case TUI_TECLA_ARRIBA:
            if (app->foco_derecho) {
                mover_seleccion(app, -1);
            } else {
                app->fila_menu = (app->fila_menu + 5) % 6;
            }
            break;

        case TUI_TECLA_ABAJO:
            if (app->foco_derecho) {
                mover_seleccion(app, 1);
            } else {
                app->fila_menu = (app->fila_menu + 1) % 6;
            }
            break;

        case TUI_TECLA_IZQUIERDA:
            app->foco_derecho = 0;
            break;

        case TUI_TECLA_DERECHA:
        case TUI_TECLA_TAB:
            app->foco_derecho = 1;
            break;

        case TUI_TECLA_INICIO:
            if (app->foco_derecho) {
                app->fila_tabla = 0;
                app->offset_tabla = 0;
            }
            break;

        case TUI_TECLA_FIN:
            if (app->foco_derecho) {
                size_t total = app_total_visible(app, app->vista_actual);

                app->fila_tabla = (total > 0) ? (int)total - 1 : 0;
                app->offset_tabla = app->fila_tabla;
            }
            break;

        case TUI_TECLA_REPAG:
            if (app->foco_derecho) {
                mover_seleccion(app, -pagina);
            }
            break;

        case TUI_TECLA_AVPAG:
            if (app->foco_derecho) {
                mover_seleccion(app, pagina);
            }
            break;

        case TUI_TECLA_ENTER:
            if (!app->foco_derecho) {
                if (ejecutar_opcion(app, app->fila_menu)) {
                    return 0;
                }
            } else if (app->vista_actual == VISTA_PRINCIPAL) {
                ir_a_vista(app, VISTA_LIBROS);
            }
            break;

        case TUI_TECLA_F1:
            if (pantalla_ayuda(app) < 0 && intentar_salir(app)) {
                return 130;
            }
            break;

        default:
            if (tecla >= '1' && tecla <= '6') {
                app->fila_menu = tecla - '1';
                if (ejecutar_opcion(app, app->fila_menu)) {
                    return 0;
                }
            } else if (tecla == 'n') {
                r = accion_nueva(app);
            } else if (tecla == 'e') {
                r = accion_editar(app);
            } else if (tecla == 'b') {
                r = accion_baja(app);
            } else if (tecla == 'p') {
                r = app_form_prestamo(app);
            } else if (tecla == 'd') {
                r = app_devolucion(app);
            } else if (tecla == '/') {
                r = formulario_buscar(app);
                app_ajustar_seleccion(app);
            } else if (tecla == 's') {
                Error e;

                error_limpiar(&e);
                (void)app_guardar_manual(app, &e);
            } else if (tecla == 'h') {
                r = pantalla_ayuda(app);
            }
            if (r < 0 && intentar_salir(app)) {
                return 130;
            }
            break;
        }
    }
}
