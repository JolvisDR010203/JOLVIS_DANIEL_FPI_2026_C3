/* Pruebas de F3: colecciones dinamicas, libros, estudiantes, empleados y
 * utilidades de validacion.
 */

#include <stdio.h>
#include <string.h>

#include "empleado.h"
#include "error.h"
#include "estudiante.h"
#include "libro.h"
#include "prestamo.h"
#include "validacion.h"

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
        char detalle[280];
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
        char detalle[320];
        snprintf(detalle, sizeof detalle,
                 "'%s' no contiene '%s'",
                 (texto != NULL) ? texto : "(null)", fragmento);
        fallo(caso, detalle);
    }
}

/* Prestamo sintetico para probar referencias sin pasar por las reglas. */
static Prestamo prestamo_falso(int id, int libro, int estudiante, int empleado,
                               EstadoPrestamo estado)
{
    Prestamo p;

    memset(&p, 0, sizeof p);
    p.id = id;
    p.libro_id = libro;
    p.estudiante_id = estudiante;
    p.empleado_id = empleado;
    strcpy(p.fecha_prestamo, "2026-01-10");
    strcpy(p.fecha_limite, "2026-02-02");
    p.estado = estado;
    if (estado == PRESTAMO_DEVUELTO) {
        strcpy(p.fecha_devolucion, "2026-01-20");
    }
    return p;
}

static int push_falso(Prestamos *p, int id, int libro, int estudiante,
                      int empleado, EstadoPrestamo estado)
{
    Prestamo pr = prestamo_falso(id, libro, estudiante, empleado, estado);

    return prestamos_push(p, &pr);
}

static void pruebas_validacion(void)
{
    Error e;
    char largo[BIB_TEXTO_MAX + 2];
    int valor = 0;

    printf("-- validacion --\n");

    check_int("texto_no_vacio(NULL)", 0, texto_no_vacio(NULL));
    check_int("texto_no_vacio(\"\")", 0, texto_no_vacio(""));
    check_int("texto_no_vacio(espacios)", 0, texto_no_vacio("   \t "));
    check_int("texto_no_vacio(letras)", 1, texto_no_vacio("  hola "));

    check_int("entero_positivo 5", 1, entero_positivo("5", &valor));
    check_int("  out = 5", 5, valor);
    check_int("entero_positivo 007", 1, entero_positivo("007", &valor));
    check_int("  out = 7", 7, valor);
    check_int("entero_positivo 0", 0, entero_positivo("0", &valor));
    check_int("entero_positivo -1", 0, entero_positivo("-1", &valor));
    check_int("entero_positivo 12a", 0, entero_positivo("12a", &valor));
    check_int("entero_positivo vacio", 0, entero_positivo("", &valor));
    check_int("entero_positivo desborde", 0,
              entero_positivo("99999999999", &valor));

    check_int("entero_rango 23", 1, entero_rango("23", 1, 365, &valor));
    check_int("  out = 23", 23, valor);
    check_int("entero_rango 0", 0, entero_rango("0", 1, 365, &valor));
    check_int("entero_rango 366", 0, entero_rango("366", 1, 365, &valor));

    error_limpiar(&e);
    check_int("validacion_texto vacio", ERR_VALIDACION,
              validacion_texto("  ", "titulo", BIB_TEXTO_MAX, &e));
    check_contiene("mensaje nombra el campo", e.mensaje, "titulo");

    memset(largo, 'x', sizeof largo);
    largo[sizeof largo - 1] = '\0';
    error_limpiar(&e);
    check_int("validacion_texto demasiado largo", ERR_VALIDACION,
              validacion_texto(largo, "titulo", BIB_TEXTO_MAX, &e));

    {
        Libros c;

        check_int("libros_init", OK, libros_init(&c));
        check_int("ids_unicos vacia", 1, ids_unicos_libros(&c));

        check_int("crear L1", OK,
                  libro_crear(&c, "A", "B", 1, 1, &e));
        check_int("crear L2", OK,
                  libro_crear(&c, "C", "D", 1, 2, &e));
        check_int("ids_unicos validos", 1, ids_unicos_libros(&c));

        c.items[1].id = 1; /* duplicado forzado */
        check_int("ids_unicos duplicado", 0, ids_unicos_libros(&c));
        c.items[1].id = 0; /* id invalido */
        check_int("ids_unicos id cero", 0, ids_unicos_libros(&c));

        libros_free(&c);
    }
}

static void pruebas_coleccion_libros(void)
{
    Libros c;
    Libro l;
    char titulo[32];
    char autor[32];
    size_t i;

    printf("-- coleccion de libros --\n");

    check_int("libros_init", OK, libros_init(&c));
    check_int("capacidad inicial 8", 8, (long)c.cap);
    check_int("len inicial 0", 0, (long)c.len);
    check_int("items reservado", 1, c.items != NULL);

    strcpy(titulo, "El Quijote");
    strcpy(autor, "Cervantes");
    memset(&l, 0, sizeof l);
    l.id = 1;
    l.titulo = titulo;
    l.autor = autor;
    l.cantidad_total = 2;
    l.cantidad_disponible = 2;

    check_int("push 1", OK, libros_push(&c, &l));
    strcpy(titulo, "MODIFICADO");
    strcpy(autor, "MODIFICADO");
    check_str("copia profunda del titulo", "El Quijote",
              libros_at(&c, 0)->titulo);
    check_str("copia profunda del autor", "Cervantes",
              libros_at(&c, 0)->autor);

    for (i = 2; i <= 9; i++) {
        l.id = (int)i;
        l.titulo = (char *)"T";
        l.autor = (char *)"A";
        check_int("push adicional", OK, libros_push(&c, &l));
    }
    check_int("len tras crecer", 9, (long)c.len);
    check_int("capacidad crecio", 1, c.cap >= 9);

    check_int("libros_at fuera de rango", 1, libros_at(&c, 9) == NULL);
    check_int("find_id existente", 4, (long)libros_find_id(&c, 5));
    check_int("find_id ausente", -1, (long)libros_find_id(&c, 99));
    check_int("next_id", 10, libros_next_id(&c));

    check_int("remove_at intermedio", OK, libros_remove_at(&c, 4));
    check_int("len tras remove", 8, (long)c.len);
    check_int("elemento desplazado", 6, libros_at(&c, 4)->id);
    check_int("find_id tras remove", -1, (long)libros_find_id(&c, 5));

    libros_free(&c);
    check_int("free deja len 0", 0, (long)c.len);
    check_int("free deja cap 0", 0, (long)c.cap);
    check_int("free deja items NULL", 1, c.items == NULL);
    libros_free(&c); /* idempotente */
    check_int("free idempotente", 0, (long)c.len);
}

static void pruebas_libro_reglas(void)
{
    Libros c;
    Prestamos p;
    Error e;
    ptrdiff_t idx;
    Libro editado;

    printf("-- reglas de libros --\n");

    error_limpiar(&e);
    check_int("init libros", OK, libros_init(&c));
    check_int("init prestamos", OK, prestamos_init(&p));

    check_int("crear libro", OK, libro_crear(&c, "Algebra", "Autor", 3, 1, &e));
    check_int("disponible = total", 3, libros_at(&c, 0)->cantidad_disponible);
    check_int("next_id tras crear", 2, libros_next_id(&c));

    check_int("id duplicado", ERR_DUPLICADO,
              libro_crear(&c, "Otro", "Autor", 1, 1, &e));
    check_int("id cero", ERR_VALIDACION,
              libro_crear(&c, "Otro", "Autor", 1, 0, &e));
    check_int("titulo vacio", ERR_VALIDACION,
              libro_crear(&c, "   ", "Autor", 1, 2, &e));
    check_int("total negativo", ERR_VALIDACION,
              libro_crear(&c, "Otro", "Autor", -1, 2, &e));
    check_int("no se agrego nada", 1, (long)c.len);

    check_int("crear total cero", OK, libro_crear(&c, "Raro", "A", 0, 2, &e));
    check_int("disponible cero", 0, libros_at(&c, 1)->cantidad_disponible);

    /* Dos prestamos activos: disponible 3 -> 1. */
    libros_at(&c, 0)->cantidad_disponible = 1;

    idx = libros_find_id(&c, 1);
    memset(&editado, 0, sizeof editado);
    editado.id = 1;
    editado.titulo = (char *)"Algebra Lineal";
    editado.autor = (char *)"Autor";
    editado.cantidad_total = 1;

    check_int("editar total por debajo de prestados", ERR_REGLA_NEGOCIO,
              libro_editar(&c, idx, &editado, &e));

    editado.cantidad_total = 4;
    check_int("editar total suficiente", OK,
              libro_editar(&c, idx, &editado, &e));
    check_str("titulo editado", "Algebra Lineal", libros_at(&c, 0)->titulo);
    check_int("disponible recalculado", 2,
              libros_at(&c, 0)->cantidad_disponible);
    check_int("id conservado", 1, libros_at(&c, 0)->id);

    editado.titulo = (char *)"";
    check_int("editar titulo vacio", ERR_VALIDACION,
              libro_editar(&c, idx, &editado, &e));
    check_str("titulo no cambio", "Algebra Lineal", libros_at(&c, 0)->titulo);

    check_int("editar idx invalido", ERR_NO_ENCONTRADO,
              libro_editar(&c, 99, &editado, &e));

    /* Con un prestamo DEVUELTO el libro sigue referenciado (RN-08). */
    check_int("push prestamo devuelto", OK,
              push_falso(&p, 1, 1, 1, 1, PRESTAMO_DEVUELTO));
    check_int("eliminar referenciado", ERR_REGLA_NEGOCIO,
              libro_eliminar(&c, &p, 0, &e));
    check_contiene("mensaje sugiere total cero", e.mensaje, "cantidad total");

    check_int("eliminar libre", OK, libro_eliminar(&c, &p, 1, &e));
    check_int("len tras eliminar", 1, (long)c.len);
    check_int("eliminar idx invalido", ERR_NO_ENCONTRADO,
              libro_eliminar(&c, NULL, 5, &e));

    prestamos_free(&p);
    libros_free(&c);
}

static void pruebas_estudiantes(void)
{
    Estudiantes c;
    Prestamos p;
    Error e;
    Estudiante editado;
    ptrdiff_t idx;

    printf("-- estudiantes --\n");

    error_limpiar(&e);
    check_int("init estudiantes", OK, estudiantes_init(&c));
    check_int("init prestamos", OK, prestamos_init(&p));

    check_int("crear estudiante", OK,
              estudiante_crear(&c, "Ana", "Sistemas", 1, &e));
    check_int("activo por defecto", 1, estudiantes_at(&c, 0)->activo);
    check_int("next_id", 2, estudiantes_next_id(&c));

    check_int("id duplicado estudiante", ERR_DUPLICADO,
              estudiante_crear(&c, "Otra", "Arte", 1, &e));
    check_int("nombre vacio", ERR_VALIDACION,
              estudiante_crear(&c, "", "Arte", 2, &e));
    check_int("carrera vacia", ERR_VALIDACION,
              estudiante_crear(&c, "Luis", "  ", 2, &e));

    check_int("ids unicos estudiantes", 1, ids_unicos_estudiantes(&c));

    /* Prestamo activo: no se puede desactivar (RN-11). */
    check_int("push prestamo activo", OK,
              push_falso(&p, 1, 7, 1, 9, PRESTAMO_ACTIVO));
    idx = estudiantes_find_id(&c, 1);
    editado = *estudiantes_at(&c, 0);
    editado.activo = 0;
    check_int("desactivar con prestamo activo", ERR_REGLA_NEGOCIO,
              estudiante_editar(&c, &p, idx, &editado, &e));
    check_int("sigue activo", 1, estudiantes_at(&c, 0)->activo);

    check_int("eliminar referenciado", ERR_REGLA_NEGOCIO,
              estudiante_eliminar(&c, &p, idx, &e));

    /* Sin prestamos activos si se puede desactivar. */
    p.items[0].estado = PRESTAMO_DEVUELTO;
    strcpy(p.items[0].fecha_devolucion, "2026-01-20");
    check_int("desactivar sin activos", OK,
              estudiante_editar(&c, &p, idx, &editado, &e));
    check_int("quedo inactivo", 0, estudiantes_at(&c, 0)->activo);

    check_int("crear segundo", OK,
              estudiante_crear(&c, "Beto", "Derecho", 2, &e));
    check_int("eliminar sin referencias", OK,
              estudiante_eliminar(&c, &p, 1, &e));
    check_int("len estudiantes", 1, (long)c.len);

    {
        Estudiante malo;

        malo.id = 50;
        malo.nombre = (char *)"N";
        malo.carrera = (char *)"C";
        malo.activo = 2;
        check_int("validar activo invalido", ERR_VALIDACION,
                  estudiante_validar(&malo, &e));
    }

    prestamos_free(&p);
    estudiantes_free(&c);
}

static void pruebas_empleados(void)
{
    Empleados c;
    Prestamos p;
    Error e;
    Empleado editado;
    ptrdiff_t idx;

    printf("-- empleados --\n");

    error_limpiar(&e);
    check_int("init empleados", OK, empleados_init(&c));
    check_int("init prestamos", OK, prestamos_init(&p));

    check_int("crear empleado", OK,
              empleado_crear(&c, "Carla", "Bibliotecaria", 1, &e));
    check_int("activo por defecto", 1, empleados_at(&c, 0)->activo);
    check_int("rol copiado", 1,
              strcmp(empleados_at(&c, 0)->rol, "Bibliotecaria") == 0);

    check_int("id duplicado empleado", ERR_DUPLICADO,
              empleado_crear(&c, "Otra", "Auxiliar", 1, &e));
    check_int("rol vacio", ERR_VALIDACION,
              empleado_crear(&c, "Otra", " ", 2, &e));

    check_int("push prestamo activo", OK,
              push_falso(&p, 1, 7, 8, 1, PRESTAMO_ACTIVO));
    idx = empleados_find_id(&c, 1);
    editado = *empleados_at(&c, 0);
    editado.activo = 0;
    check_int("desactivar con prestamo activo", ERR_REGLA_NEGOCIO,
              empleado_editar(&c, &p, idx, &editado, &e));
    check_int("eliminar referenciado", ERR_REGLA_NEGOCIO,
              empleado_eliminar(&c, &p, idx, &e));

    p.items[0].estado = PRESTAMO_DEVUELTO;
    strcpy(p.items[0].fecha_devolucion, "2026-01-20");
    check_int("desactivar sin activos", OK,
              empleado_editar(&c, &p, idx, &editado, &e));

    check_int("ids unicos empleados", 1, ids_unicos_empleados(&c));

    prestamos_free(&p);
    empleados_free(&c);
}

static void pruebas_prestamos_coleccion(void)
{
    Prestamos c;
    Prestamo p1;
    Prestamo p2;

    printf("-- coleccion de prestamos --\n");

    check_int("prestamos_init", OK, prestamos_init(&c));
    check_int("capacidad inicial 8", 8, (long)c.cap);

    p1 = prestamo_falso(1, 1, 1, 1, PRESTAMO_ACTIVO);
    p2 = prestamo_falso(2, 1, 2, 1, PRESTAMO_DEVUELTO);
    check_int("push p1", OK, prestamos_push(&c, &p1));
    check_int("push p2", OK, prestamos_push(&c, &p2));
    check_int("len", 2, (long)c.len);
    check_int("find_id", 1, (long)prestamos_find_id(&c, 2));
    check_int("next_id", 3, prestamos_next_id(&c));
    check_int("activo duplicado", 1, prestamo_activo_duplicado(&c, 1, 1));
    check_int("sin duplicado por estado", 0,
              prestamo_activo_duplicado(&c, 1, 2));

    check_int("remove_at", OK, prestamos_remove_at(&c, 0));
    check_int("len tras remove", 1, (long)c.len);
    check_int("quedo p2", 2, prestamos_at(&c, 0)->id);

    prestamos_free(&c);
    check_int("items NULL", 1, c.items == NULL);
    check_int("ids unicos prestamos vacia", 1, ids_unicos_prestamos(&c));
}

int main(void)
{
    printf("== F3: colecciones y entidades ==\n\n");

    pruebas_validacion();
    pruebas_coleccion_libros();
    pruebas_libro_reglas();
    pruebas_estudiantes();
    pruebas_empleados();
    pruebas_prestamos_coleccion();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return (g_fallos == 0) ? 0 : 1;
}
