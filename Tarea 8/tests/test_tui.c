/* Pruebas de F6: geometria del layout, medida de texto UTF-8 y recorte
 * de celdas con puntos suspensivos (spec 8.2 y 8.5).
 */

#include <stdio.h>
#include <string.h>

#include "consola.h"
#include "tui.h"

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
        char detalle[96];

        snprintf(detalle, sizeof detalle, "esperado %ld, obtenido %ld",
                 esperado, obtenido);
        fallo(caso, detalle);
    }
}

static void check_str(const char *caso, const char *esperado,
                      const char *obtenido)
{
    g_pruebas++;
    if (obtenido == NULL || strcmp(esperado, obtenido) != 0) {
        char detalle[192];

        snprintf(detalle, sizeof detalle, "esperado \"%s\", obtenido \"%s\"",
                 esperado, (obtenido != NULL) ? obtenido : "(null)");
        fallo(caso, detalle);
    }
}

static void probar_utf8(void)
{
    printf("\n-- medida UTF-8 --\n");

    check_int("ASCII", 5, tui_utf8_len("Hola!"));
    check_int("cadena vacia", 0, tui_utf8_len(""));
    check_int("NULL", 0, tui_utf8_len(NULL));
    check_int("acentos latinos", 9, tui_utf8_len("Cien años"));
    check_int("simbolo de caja", 1, tui_utf8_len("\xE2\x95\x90"));
    check_int("flecha triangular", 1, tui_utf8_len("\xE2\x96\xB2"));
}

static void probar_recorte_ascii(void)
{
    ConsolaOpciones op;
    char salida[64];

    printf("\n-- recorte en modo ASCII --\n");

    op.ascii = 1;
    op.sin_color = 1;
    consola_iniciar(&op);

    tui_recortar("Hola", 4, salida, sizeof salida);
    check_str("cabe exacto", "Hola", salida);

    tui_recortar("Hola", 10, salida, sizeof salida);
    check_str("cabe con relleno", "Hola", salida);

    tui_recortar("Cien años de soledad", 12, salida, sizeof salida);
    check_str("recorte con ...", "Cien años...", salida);

    tui_recortar("Cien años de soledad", 3, salida, sizeof salida);
    check_str("columnas iguales a ...", "Cie", salida);

    tui_recortar("Cien años de soledad", 1, salida, sizeof salida);
    check_str("una sola columna", "C", salida);

    tui_recortar("", 5, salida, sizeof salida);
    check_str("origen vacio", "", salida);

    tui_recortar(NULL, 5, salida, sizeof salida);
    check_str("origen NULL", "", salida);

    tui_recortar("Hola", 0, salida, sizeof salida);
    check_str("columnas cero", "", salida);

    tui_recortar("Hola", -3, salida, sizeof salida);
    check_str("columnas negativas", "", salida);

    tui_recortar("Hola mundo", 9, salida, 6);
    check_str("capacidad limitada", "Hola ", salida);
}

static void probar_recorte_utf8(void)
{
    ConsolaOpciones op;
    char salida[64];

    printf("\n-- recorte en modo Unicode --\n");

    op.ascii = 0;
    op.sin_color = 1;
    consola_iniciar(&op);

    tui_recortar("Cien años de soledad", 12, salida, sizeof salida);
    check_str("puntos suspensivos U+2026", "Cien años d\xE2\x80\xA6",
              salida);

    tui_recortar("Cien años", 9, salida, sizeof salida);
    check_str("ajuste exacto Unicode", "Cien años", salida);

    tui_recortar("\xE2\x95\x94\xE2\x95\x90\xE2\x95\x97", 2, salida,
                 sizeof salida);
    check_str("recorte de caja UTF-8", "\xE2\x95\x94\xE2\x80\xA6", salida);
}

static void probar_layout(int ancho, int alto, int menu, int divisor,
                          int derecho_col, int derecho_ancho, int area_col,
                          int area_ancho, int filas)
{
    TuiLayout l;

    tui_layout_calcular(ancho, alto, &l);
    check_int("layout ancho", ancho, l.ancho);
    check_int("layout alto", alto, l.alto);
    check_int("layout menu", menu, l.menu_ancho);
    check_int("layout divisor", divisor, l.divisor_col);
    check_int("layout derecho_col", derecho_col, l.derecho_col);
    check_int("layout derecho_ancho", derecho_ancho, l.derecho_ancho);
    check_int("layout area_col", area_col, l.area_col);
    check_int("layout area_ancho", area_ancho, l.area_ancho);
    check_int("layout cuerpo inicio", 4, l.cuerpo_inicio);
    check_int("layout cuerpo fin", alto - 2, l.cuerpo_fin);
    check_int("layout filas tabla", filas, l.filas_tabla);
}

static void probar_geometria(void)
{
    TuiLayout l;

    printf("\n-- geometria del layout --\n");

    probar_layout(80, 24, 26, 28, 29, 51, 30, 49, 15);
    probar_layout(100, 30, 26, 28, 29, 71, 30, 69, 21);
    probar_layout(120, 40, 30, 32, 33, 87, 34, 85, 31);
    probar_layout(200, 50, 30, 32, 33, 167, 34, 165, 41);

    printf("\n-- tamano minimo --\n");

    tui_layout_calcular(80, 24, &l);
    check_int("80x24 valido", 1, tui_tamano_valido(&l));
    tui_layout_calcular(79, 24, &l);
    check_int("79x24 no valido", 0, tui_tamano_valido(&l));
    tui_layout_calcular(80, 23, &l);
    check_int("80x23 no valido", 0, tui_tamano_valido(&l));
    check_int("layout NULL no valido", 0, tui_tamano_valido(NULL));

    tui_layout_calcular(10, 5, &l);
    check_int("layout diminuto conserva filas", 1, l.filas_tabla);
}

int main(void)
{
    printf("== F6: TUI (layout y texto) ==\n");

    probar_utf8();
    probar_recorte_ascii();
    probar_recorte_utf8();
    probar_geometria();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);

    if (g_fallos != 0) {
        printf("FALLARON %d aserciones\n", g_fallos);
        return 1;
    }
    return 0;
}
