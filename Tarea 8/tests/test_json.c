/* Pruebas de la F2: escapado, round-trip, unicode, errores posicionados,
 * profundidad, limite de tamano y acceso al DOM.
 */

#include <stdio.h>
#include <string.h>

#include "error.h"
#include "json.h"

static int g_pruebas = 0;
static int g_fallos = 0;

static void fallo(const char *caso, const char *detalle)
{
    g_fallos++;
    printf("FALLO  %-52s %s\n", caso, detalle);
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
        char detalle[260];
        snprintf(detalle, sizeof detalle, "esperado '%s', obtenido '%s'",
                 esperado, (obtenido != NULL) ? obtenido : "(null)");
        fallo(caso, detalle);
    }
}

static void check_escape(const char *caso, const char *entrada,
                         const char *esperado)
{
    Buf b;
    int r;

    buf_init(&b);
    r = json_escape(entrada, &b);
    g_pruebas++;

    if (r != OK) {
        char detalle[160];
        snprintf(detalle, sizeof detalle,
                 "se esperaba OK, se obtuvo codigo %d", r);
        fallo(caso, detalle);
        buf_free(&b);
        return;
    }

    if (strcmp(esperado, buf_datos(&b)) != 0) {
        char detalle[260];
        snprintf(detalle, sizeof detalle, "esperado '%s', obtenido '%s'",
                 esperado, buf_datos(&b));
        fallo(caso, detalle);
    }
    buf_free(&b);
}

static void check_escape_invalido(const char *caso, const char *entrada)
{
    Buf b;
    int r;

    buf_init(&b);
    r = json_escape(entrada, &b);
    g_pruebas++;

    if (r != ERR_VALIDACION) {
        char detalle[160];
        snprintf(detalle, sizeof detalle,
                 "se esperaba ERR_VALIDACION (%d), se obtuvo %d",
                 (int)ERR_VALIDACION, r);
        fallo(caso, detalle);
    }
    buf_free(&b);
}

static JsonVal *parse_ok(const char *caso, const char *texto)
{
    JsonVal *v = NULL;
    Error e;

    error_limpiar(&e);
    g_pruebas++;

    if (json_parse(texto, &v, &e) != OK) {
        char detalle[280];
        snprintf(detalle, sizeof detalle, "fallo en linea %d col %d: %s",
                 e.linea, e.columna, e.mensaje);
        fallo(caso, detalle);
        return NULL;
    }
    return v;
}

static void check_error(const char *caso, const char *texto,
                        CodigoError esperado, int linea, int columna)
{
    JsonVal *v = NULL;
    Error e;
    int r;

    error_limpiar(&e);
    r = json_parse(texto, &v, &e);
    g_pruebas++;

    if (r != (int)esperado) {
        char detalle[512];
        snprintf(detalle, sizeof detalle,
                 "codigo esperado %d, obtenido %d (mensaje: %s)",
                 (int)esperado, r, e.mensaje);
        fallo(caso, detalle);
    }

    if (v != NULL) {
        fallo(caso, "la raiz debe quedar en NULL tras un error");
        json_free(v);
    }

    if (r == (int)esperado && linea > 0 &&
        (e.linea != linea || e.columna != columna)) {
        char detalle[200];
        snprintf(detalle, sizeof detalle,
                 "posicion esperada %d:%d, obtenida %d:%d",
                 linea, columna, e.linea, e.columna);
        fallo(caso, detalle);
    }
}

static void check_mensaje_contiene(const char *caso, const char *texto,
                                   const char *fragmento)
{
    JsonVal *v = NULL;
    Error e;

    error_limpiar(&e);
    g_pruebas++;

    if (json_parse(texto, &v, &e) != ERR_JSON) {
        fallo(caso, "se esperaba ERR_JSON");
        return;
    }
    if (v != NULL) {
        fallo(caso, "la raiz debe quedar en NULL tras un error");
        json_free(v);
        return;
    }
    if (strstr(e.mensaje, fragmento) == NULL) {
        char detalle[512];
        snprintf(detalle, sizeof detalle,
                 "el mensaje '%s' no contiene '%s'", e.mensaje, fragmento);
        fallo(caso, detalle);
    }
}

static const char *DOC_ORIGINAL =
    "{"
    "\"texto\":\"l\\u00EDnea\\nnueva \\\"citada\\\" \\\\ fin\","
    "\"anio\":\"A\\u00F1o 2026\","
    "\"emoji\":\"\\uD83D\\uDE00\","
    "\"numero\":-42,"
    "\"activo\":true,"
    "\"nada\":null,"
    "\"lista\":[1,2,3],"
    "\"objeto\":{\"x\":1}"
    "}";

static void pruebas_escape(void)
{
    printf("-- escapado --\n");

    check_escape("comillas y barra", "a\"b\\c", "a\\\"b\\\\c");
    check_escape("controles cortos", "x\ny\tz\rw\bv\fu",
                 "x\\ny\\tz\\rw\\bv\\fu");
    check_escape("control 0x01", "a\x01" "b", "a\\u0001b");
    check_escape("UTF-8 intacto", "a\xc3\xb1o", "a\xc3\xb1o");
    check_escape("emoji intacto", "\xf0\x9f\x98\x80", "\xf0\x9f\x98\x80");
    check_escape("cadena vacia", "", "");

    check_escape_invalido("UTF-8 truncado", "\xc3");
    check_escape_invalido("UTF-8 invalido", "\xc3\x28");
    check_escape_invalido("sobrecodificado", "\xc0\xaf");
    check_escape_invalido("sustituto UTF-8", "\xed\xa0\x80");
}

static void pruebas_unicode(void)
{
    const JsonVal *v;

    printf("-- unicode y escapes del parser --\n");

    v = parse_ok("escape \\u00E1", "\"\\u00E1\"");
    if (v != NULL) {
        check_int("tipo string", JSON_STR, v->tipo);
        check_str("\\u00E1 -> a-acentuada", "\xc3\xa1", v->u.cadena);
        json_free((JsonVal *)v);
    }

    v = parse_ok("escape \\u00e1 minuscula", "\"\\u00e1\"");
    if (v != NULL) {
        check_str("hex en minusculas", "\xc3\xa1", v->u.cadena);
        json_free((JsonVal *)v);
    }

    v = parse_ok("par sustituto", "\"\\uD83D\\uDE00\"");
    if (v != NULL) {
        check_str("emoji decodificado", "\xf0\x9f\x98\x80", v->u.cadena);
        json_free((JsonVal *)v);
    }

    v = parse_ok("escape ASCII", "\"\\u0041\"");
    if (v != NULL) {
        check_str("\\u0041 -> A", "A", v->u.cadena);
        json_free((JsonVal *)v);
    }

    v = parse_ok("UTF-8 crudo", "\"\xc3\xb1\"");
    if (v != NULL) {
        check_str("UTF-8 crudo intacto", "\xc3\xb1", v->u.cadena);
        json_free((JsonVal *)v);
    }

    check_error("sustituto alto aislado", "\"\\uD800\"", ERR_JSON, 1, 8);
    check_error("sustituto bajo aislado", "\"\\uDC00\"", ERR_JSON, 1, 8);
    check_error("segundo par invalido", "\"\\uD83D\\u0041\"",
                ERR_JSON, 1, 14);
    check_error("hex incompleto", "\"\\u12\"", ERR_JSON, 1, 6);
    check_error("escape desconocido", "\"\\q\"", ERR_JSON, 1, 4);
    check_error("NUL no admitido", "\"\\u0000\"", ERR_JSON, 1, 8);
}

static void pruebas_round_trip(void)
{
    JsonVal *v1;
    JsonVal *v2 = NULL;
    const JsonVal *campo;
    Buf s1;
    Buf s2;
    Error e;

    printf("-- round-trip --\n");

    v1 = (JsonVal *)parse_ok("parse documento", DOC_ORIGINAL);
    if (v1 == NULL) {
        return;
    }

    campo = json_obj_get(v1, "texto");
    check_int("texto es string", 1,
              (campo != NULL && campo->tipo == JSON_STR));
    if (campo != NULL && campo->tipo == JSON_STR) {
        check_str("texto decodificado",
                  "l\xc3\xadnea\nnueva \"citada\" \\ fin", campo->u.cadena);
    }

    campo = json_obj_get(v1, "anio");
    if (campo != NULL && campo->tipo == JSON_STR) {
        check_str("acento decodificado", "A\xc3\xb1o 2026", campo->u.cadena);
    } else {
        fallo("acento decodificado", "campo ausente o tipo incorrecto");
    }

    campo = json_obj_get(v1, "emoji");
    if (campo != NULL && campo->tipo == JSON_STR) {
        check_str("emoji decodificado", "\xf0\x9f\x98\x80", campo->u.cadena);
    } else {
        fallo("emoji decodificado", "campo ausente o tipo incorrecto");
    }

    campo = json_obj_get(v1, "numero");
    check_int("numero es entero", 1,
              (campo != NULL && campo->tipo == JSON_NUM));
    if (campo != NULL && campo->tipo == JSON_NUM) {
        check_int("numero -42", -42, (long)campo->u.numero);
    }

    campo = json_obj_get(v1, "activo");
    check_int("activo booleano verdadero", 1,
              (campo != NULL && campo->tipo == JSON_BOOL &&
               campo->u.booleano == 1));

    campo = json_obj_get(v1, "nada");
    check_int("nada es null", 1,
              (campo != NULL && campo->tipo == JSON_NULL));

    campo = json_obj_get(v1, "lista");
    check_int("lista con 3 elementos", 3, (long)json_arr_len(campo));
    if (json_arr_len(campo) == 3) {
        const JsonVal *item = json_arr_at(campo, 2);
        check_int("lista[2] = 3", 3,
                  (item != NULL && item->tipo == JSON_NUM) ?
                  (long)item->u.numero : -999);
    }

    campo = json_obj_get(v1, "objeto");
    check_int("objeto anidado", 1,
              (campo != NULL && campo->tipo == JSON_OBJECT));
    if (campo != NULL && campo->tipo == JSON_OBJECT) {
        const JsonVal *x = json_obj_get(campo, "x");
        check_int("objeto.x = 1", 1,
                  (x != NULL && x->tipo == JSON_NUM) ?
                  (long)x->u.numero : -999);
    }

    buf_init(&s1);
    check_int("serializar indentado", OK, json_serializar(v1, &s1, 1));

    error_limpiar(&e);
    check_int("reparse del serializado", OK,
              json_parse(buf_datos(&s1), &v2, &e));

    buf_init(&s2);
    if (v2 != NULL) {
        check_int("segunda serializacion", OK,
                  json_serializar(v2, &s2, 1));
        check_str("round-trip estable", buf_datos(&s1), buf_datos(&s2));
        json_free(v2);
    }

    buf_free(&s2);
    buf_free(&s1);
    json_free(v1);
}

static void pruebas_formato(void)
{
    JsonVal *obj = json_nuevo_objeto();
    JsonVal *arr = json_nuevo_arreglo();
    Buf b;

    printf("-- formato del writer --\n");

    if (obj == NULL || arr == NULL) {
        fallo("construccion del DOM", "sin memoria");
        json_free(obj);
        json_free(arr);
        return;
    }

    check_int("agregar a",
              OK, json_obj_agregar(obj, "a", json_nuevo_num(1)));
    check_int("agregar true",
              OK, json_arr_agregar(arr, json_nuevo_bool(1)));
    check_int("agregar null",
              OK, json_arr_agregar(arr, json_nuevo_null()));
    check_int("agregar b",
              OK, json_obj_agregar(obj, "b", arr));

    buf_init(&b);
    check_int("serializar compacto", OK, json_serializar(obj, &b, 0));
    check_str("compacto",
              "{\"a\":1,\"b\":[true,null]}", buf_datos(&b));
    buf_free(&b);

    buf_init(&b);
    check_int("serializar indentado", OK, json_serializar(obj, &b, 1));
    check_str("indentado",
              "{\n"
              "  \"a\": 1,\n"
              "  \"b\": [\n"
              "    true,\n"
              "    null\n"
              "  ]\n"
              "}",
              buf_datos(&b));
    buf_free(&b);

    json_free(obj);

    /* Claves y valores con caracteres especiales. */
    obj = json_nuevo_objeto();
    if (obj != NULL) {
        check_int("agregar clave especial",
                  OK, json_obj_agregar(obj, "k\"q", json_nuevo_str("v\n")));
        buf_init(&b);
        check_int("serializar especial", OK, json_serializar(obj, &b, 0));
        check_str("escapado en writer",
                  "{\"k\\\"q\":\"v\\n\"}", buf_datos(&b));
        buf_free(&b);
        json_free(obj);
    }
}

static void pruebas_acceso(void)
{
    JsonVal *v =
        (JsonVal *)parse_ok("documento de acceso",
                            "{\"a\":[10,20,{\"b\":true}]}");
    const JsonVal *a;
    const JsonVal *item;

    printf("-- acceso al DOM --\n");

    if (v == NULL) {
        return;
    }

    a = json_obj_get(v, "a");
    check_int("a es arreglo", 1,
              (a != NULL && a->tipo == JSON_ARRAY));
    check_int("largo de a", 3, (long)json_arr_len(a));

    item = json_arr_at(a, 0);
    check_int("a[0] = 10", 10,
              (item != NULL && item->tipo == JSON_NUM) ?
              (long)item->u.numero : -999);

    item = json_arr_at(a, 2);
    check_int("a[2] es objeto", 1,
              (item != NULL && item->tipo == JSON_OBJECT));
    if (item != NULL && item->tipo == JSON_OBJECT) {
        const JsonVal *b = json_obj_get(item, "b");
        check_int("a[2].b = true", 1,
                  (b != NULL && b->tipo == JSON_BOOL && b->u.booleano));
    }

    check_int("indice fuera de rango", 1, json_arr_at(a, 9) == NULL);
    check_int("clave ausente", 1, json_obj_get(v, "zzz") == NULL);

    json_free(v);
}

static void pruebas_profundidad(void)
{
    char texto[2 * (JSON_MAX_PROFUNDIDAD + 2) + 2];
    JsonVal *v = NULL;
    Error e;
    int i;
    int n;

    printf("-- profundidad --\n");

    n = JSON_MAX_PROFUNDIDAD;
    for (i = 0; i < n; i++) {
        texto[i] = '[';
        texto[n + i] = ']';
    }
    texto[2 * n] = '\0';

    error_limpiar(&e);
    check_int("32 niveles aceptados", OK, json_parse(texto, &v, &e));
    json_free(v);

    n = JSON_MAX_PROFUNDIDAD + 1;
    for (i = 0; i < n; i++) {
        texto[i] = '[';
        texto[n + i] = ']';
    }
    texto[2 * n] = '\0';

    check_mensaje_contiene("33 niveles rechazados", texto, "profundidad");
}

static void pruebas_errores(void)
{
    JsonVal *v = NULL;
    Error e;

    printf("-- errores sintacticos y posicion --\n");

    check_error("dos puntos faltante",
                "{\n  \"a\": 1,\n  \"b\" 2\n}", ERR_JSON, 3, 7);
    check_error("contenido extra", "{} x", ERR_JSON, 1, 4);
    check_error("documento vacio", "", ERR_JSON, 1, 1);
    check_error("solo espacios", " \n ", ERR_JSON, 2, 2);
    check_error("salto en cadena", "\"a\nb\"", ERR_JSON, 1, 3);
    check_error("UTF-8 invalido", "\"\xc3\x28\"", ERR_JSON, 1, 2);
    check_error("llave sin cerrar", "{\"a\":1", ERR_JSON, 1, 7);
    check_error("coma final", "[1,]", ERR_JSON, 1, 4);
    check_error("literal mal escrito", "tru", ERR_JSON, 1, 4);
    check_error("caracter inesperado", "@", ERR_JSON, 1, 1);
    check_error("numero con cero inicial", "01", ERR_JSON, 1, 2);
    check_error("numero decimal", "1.5", ERR_JSON, 1, 2);
    check_error("numero exponencial", "1e3", ERR_JSON, 1, 2);
    check_error("entero fuera de rango", "9223372036854775808",
                ERR_JSON, 0, 0);
    check_error("menos sin digito", "-", ERR_JSON, 1, 2);

    error_limpiar(&e);
    v = NULL;
    g_pruebas++;
    if (json_parse(NULL, &v, &e) != ERR_VALIDACION) {
        fallo("json_parse(NULL)", "se esperaba ERR_VALIDACION");
    }
    if (e.codigo != ERR_VALIDACION) {
        fallo("json_parse(NULL) codigo", "el Error no refleja el fallo");
    }
}

static void pruebas_limite(void)
{
    JsonVal *v = NULL;
    Error e;

    printf("-- limite de tamano --\n");

    error_limpiar(&e);
    check_int("limite excedido", ERR_IO,
              json_parse_con_limite("[]", 1, &v, &e));
    check_int("codigo de error del limite", ERR_IO, e.codigo);

    error_limpiar(&e);
    check_int("limite exacto", OK,
              json_parse_con_limite("[]", 2, &v, &e));
    json_free(v);
}

static void pruebas_primitivas(void)
{
    const JsonVal *v;

    printf("-- primitivas --\n");

    v = parse_ok("true", "true");
    if (v != NULL) {
        check_int("tipo true", JSON_BOOL, v->tipo);
        check_int("valor true", 1, v->u.booleano);
        json_free((JsonVal *)v);
    }

    v = parse_ok("false", "false");
    if (v != NULL) {
        check_int("valor false", 0, v->u.booleano);
        json_free((JsonVal *)v);
    }

    v = parse_ok("null", "null");
    if (v != NULL) {
        check_int("tipo null", JSON_NULL, v->tipo);
        json_free((JsonVal *)v);
    }

    v = parse_ok("negativo", "-42");
    if (v != NULL) {
        check_int("valor -42", -42, (long)v->u.numero);
        json_free((JsonVal *)v);
    }

    v = parse_ok("cero negativo", "-0");
    if (v != NULL) {
        check_int("valor -0", 0, (long)v->u.numero);
        json_free((JsonVal *)v);
    }

    v = parse_ok("entero maximo", "9223372036854775807");
    if (v != NULL) {
        check_int("valor LLONG_MAX", 1,
                  v->u.numero == 9223372036854775807LL);
        json_free((JsonVal *)v);
    }
}

int main(void)
{
    printf("== F2: pruebas de JSON ==\n\n");

    pruebas_escape();
    pruebas_unicode();
    pruebas_round_trip();
    pruebas_formato();
    pruebas_acceso();
    pruebas_profundidad();
    pruebas_errores();
    pruebas_limite();
    pruebas_primitivas();

    printf("\n%d aserciones, %d fallos\n", g_pruebas, g_fallos);
    return (g_fallos == 0) ? 0 : 1;
}
