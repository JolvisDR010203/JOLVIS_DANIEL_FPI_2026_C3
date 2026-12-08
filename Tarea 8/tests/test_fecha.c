/* Pruebas de la F1: validacion, comparacion y aritmetica de fechas.
 *
 * Arnés minimo sin dependencias: cuenta aserciones y fallos, imprime el
 * detalle de cada fallo y devuelve 1 si hubo alguno.
 */

#include <stdio.h>
#include <string.h>

#include "error.h"
#include "fecha.h"

static int g_pruebas = 0;
static int g_fallos = 0;

static void fallo(const char *caso, const char *detalle)
{
    g_fallos++;
    printf("FALLO  %-48s %s\n", caso, detalle);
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
        char detalle[240];
        snprintf(detalle, sizeof detalle, "esperado '%s', obtenido '%s'",
                 esperado, (obtenido != NULL) ? obtenido : "(null)");
        fallo(caso, detalle);
    }
}

static void check_valida(const char *texto, int esperado)
{
    char caso[96];
    snprintf(caso, sizeof caso, "fecha_valida(\"%s\")",
             (texto != NULL) ? texto : "(null)");
    check_int(caso, esperado, fecha_valida(texto));
}

static void check_compara(const char *a, const char *b, int esperado)
{
    char caso[128];
    snprintf(caso, sizeof caso, "fecha_comparar(\"%s\", \"%s\")",
             (a != NULL) ? a : "(null)",
             (b != NULL) ? b : "(null)");
    check_int(caso, esperado, fecha_comparar(a, b));
}

static void check_suma(const char *base, int dias, const char *esperado)
{
    char caso[144];
    char out[FECHA_BUFFER];
    int r;

    snprintf(caso, sizeof caso, "fecha_sumar_dias(\"%s\", %d)", base, dias);
    memset(out, 0, sizeof out);
    r = fecha_sumar_dias(base, dias, out);

    g_pruebas++;
    if (r != OK) {
        char detalle[160];
        snprintf(detalle, sizeof detalle,
                 "se esperaba OK, se obtuvo codigo %d", r);
        fallo(caso, detalle);
        return;
    }
    if (strcmp(esperado, out) != 0) {
        char detalle[240];
        snprintf(detalle, sizeof detalle, "esperado '%s', obtenido '%s'",
                 esperado, out);
        fallo(caso, detalle);
    }
}

static void check_suma_invalida(const char *base, int dias)
{
    char caso[144];
    char out[FECHA_BUFFER];
    int r;

    snprintf(caso, sizeof caso, "fecha_sumar_dias(\"%s\", %d) -> error",
             base, dias);
    memset(out, 0, sizeof out);
    r = fecha_sumar_dias(base, dias, out);

    g_pruebas++;
    if (r != ERR_VALIDACION) {
        char detalle[160];
        snprintf(detalle, sizeof detalle,
                 "se esperaba ERR_VALIDACION (%d), se obtuvo %d",
                 (int)ERR_VALIDACION, r);
        fallo(caso, detalle);
    }
}

int main(void)
{
    char hoy[FECHA_BUFFER];
    char ida[FECHA_BUFFER];
    char vuelta[FECHA_BUFFER];
    int r;

    printf("== F1: pruebas de fecha ==\n\n");

    printf("-- formatos validos --\n");
    check_valida("2026-12-07", 1);
    check_valida("1900-01-01", 1);
    check_valida("9999-12-31", 1);
    check_valida("2024-02-29", 1);
    check_valida("2000-02-29", 1);
    check_valida("2026-01-31", 1);
    check_valida(NULL, 0);

    printf("-- formatos invalidos --\n");
    check_valida("", 0);
    check_valida("2026-13-01", 0);
    check_valida("2026-00-01", 0);
    check_valida("2026-01-00", 0);
    check_valida("2026-02-30", 0);
    check_valida("2026-02-29", 0);
    check_valida("1900-02-29", 0);
    check_valida("2026-04-31", 0);
    check_valida("2026-12-32", 0);
    check_valida("26-12-07", 0);
    check_valida("2026-1-07", 0);
    check_valida("2026-01-7", 0);
    check_valida("2026/01/07", 0);
    check_valida("2026-01-07 ", 0);
    check_valida(" 2026-01-07", 0);
    check_valida("2026-01-0a", 0);
    check_valida("abcd-ef-gh", 0);
    check_valida("1000-01-01", 0);
    check_valida("0000-01-01", 0);
    check_valida("2026-01-001", 0);

    printf("-- anio bisiesto --\n");
    check_int("bisiesto(2024)", 1, fecha_es_bisiesto(2024));
    check_int("bisiesto(2028)", 1, fecha_es_bisiesto(2028));
    check_int("bisiesto(2000)", 1, fecha_es_bisiesto(2000));
    check_int("bisiesto(2400)", 1, fecha_es_bisiesto(2400));
    check_int("bisiesto(2023)", 0, fecha_es_bisiesto(2023));
    check_int("bisiesto(2025)", 0, fecha_es_bisiesto(2025));
    check_int("bisiesto(1900)", 0, fecha_es_bisiesto(1900));
    check_int("bisiesto(2100)", 0, fecha_es_bisiesto(2100));

    printf("-- dias del mes --\n");
    check_int("dias(2026,1)", 31, fecha_dias_del_mes(2026, 1));
    check_int("dias(2026,2)", 28, fecha_dias_del_mes(2026, 2));
    check_int("dias(2024,2)", 29, fecha_dias_del_mes(2024, 2));
    check_int("dias(1900,2)", 28, fecha_dias_del_mes(1900, 2));
    check_int("dias(2000,2)", 29, fecha_dias_del_mes(2000, 2));
    check_int("dias(2026,4)", 30, fecha_dias_del_mes(2026, 4));
    check_int("dias(2026,12)", 31, fecha_dias_del_mes(2026, 12));
    check_int("dias(2026,0)", 0, fecha_dias_del_mes(2026, 0));
    check_int("dias(2026,13)", 0, fecha_dias_del_mes(2026, 13));

    printf("-- comparacion --\n");
    check_compara("2026-01-01", "2026-01-01", 0);
    check_compara("2025-12-31", "2026-01-01", -1);
    check_compara("2026-01-31", "2026-02-01", -1);
    check_compara("2026-01-01", "2026-01-02", -1);
    check_compara("2026-01-02", "2026-01-01", 1);
    check_compara("2027-01-01", "2026-12-31", 1);
    check_compara("2024-02-29", "2024-03-01", -1);
    check_compara("2026-01-01", "2026-13-01", -2);
    check_compara("2026-01-01", NULL, -2);

    printf("-- sumar dias --\n");
    check_suma("2026-01-01", 0, "2026-01-01");
    check_suma("2026-01-01", 1, "2026-01-02");
    check_suma("2026-01-31", 1, "2026-02-01");
    check_suma("2024-02-28", 1, "2024-02-29");
    check_suma("2024-02-28", 2, "2024-03-01");
    check_suma("2024-02-29", 1, "2024-03-01");
    check_suma("2023-02-28", 1, "2023-03-01");
    check_suma("2026-12-31", 1, "2027-01-01");
    check_suma("2026-03-01", -1, "2026-02-28");
    check_suma("2027-01-01", -1, "2026-12-31");
    check_suma("2026-12-07", 23, "2026-12-30");
    check_suma("2026-01-01", 364, "2026-12-31");
    check_suma("2024-01-01", 365, "2024-12-31");
    check_suma("2000-02-29", 1, "2000-03-01");

    printf("-- sumar dias fuera de rango o base invalida --\n");
    check_suma_invalida("9999-12-31", 1);
    check_suma_invalida("1900-01-01", -1);
    check_suma_invalida("2026-02-30", 0);
    check_suma_invalida("", 0);
    check_suma_invalida("2026-13-01", 0);

    printf("-- ida y vuelta --\n");
    r = fecha_sumar_dias("2026-12-07", 23, ida);
    check_int("ida devuelve OK", OK, r);
    r = fecha_sumar_dias(ida, -23, vuelta);
    check_int("vuelta devuelve OK", OK, r);
    check_str("ida y vuelta conserva la fecha", "2026-12-07", vuelta);

    printf("-- fecha de hoy --\n");
    memset(hoy, 0, sizeof hoy);
    r = fecha_hoy(hoy);
    check_int("fecha_hoy devuelve OK", OK, r);
    if (r == OK) {
        check_int("hoy tiene 10 caracteres", 10, (long)strlen(hoy));
        check_int("hoy es una fecha valida", 1, fecha_valida(hoy));
        check_int("hoy se compara igual a si misma", 0,
                  fecha_comparar(hoy, hoy));
    }

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return (g_fallos == 0) ? 0 : 1;
}
