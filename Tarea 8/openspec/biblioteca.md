# SISTEMA DE GESTION DE BIBLIOTECA v1.0 — Especificación técnica

| Campo | Valor |
|---|---|
| Documento | `openspec/biblioteca.md` |
| Versión del sistema | 1.0 |
| Versión del documento | 1.7 (aprobada — corrección de redibujado TUI) |
| Estado | Aprobada — habilita implementación |
| Lenguaje | C11 (compatible MSVC 2019+ y GCC/Clang) |
| Plataforma objetivo | Windows (consola), portable a POSIX |
| Codificación | UTF-8 sin BOM |
| Autor | Arquitectura de software |

### Historial de cambios

| Versión | Cambio |
|---|---|
| 0.1 | Borrador inicial para revisión |
| 1.0 | Aprobadas las decisiones de §13: plazo por defecto de 23 días (DD-04), bloqueo de dos préstamos activos del mismo libro al mismo estudiante (DD-03), guardado automático más manual (DD-02) y modo solo lectura ante JSON corrupto (DD-07) |
| 1.1 | F2 implementada: módulo JSON dividido en `json.c` (DOM y buffer), `json_escritor.c` y `json_parser.c` para respetar RNF-09; se añade `json_parse_con_limite()` para verificar el límite de tamaño en pruebas |
| 1.2 | F3 y F4 implementadas: colecciones dinámicas con crecimiento ×2, `libro.c`, `estudiante.c`, `empleado.c`, `validacion.c` y `prestamo.c` (plazo de 23 días y reglas RN-04..RN-20); pruebas en `test_libro.c` y `test_prestamo.c` |
| 1.3 | F5 implementada: `app.c`, `persistencia.c` (DOM y escritura atómica `.tmp`/`.bak`, autoguardado y guardado manual), `persistencia_carga.c` (carga tolerante y modo solo lectura) y `persistencia_invariantes.c` (INV-01..07) para respetar RNF-09; fixtures en `tests/fixtures/` y `test_persistencia.c` (133 aserciones) |
| 1.4 | F6 implementada: `entrada.c` (teclado Windows `_getch`/POSIX `termios`), `tui.c` (layout 80×24, marco de borde doble, barra de estado, scrollbar) y `pantallas.c` (panel `MENU`, tablas proporcionales con truncado `…`/`...`, indicador `[▲▼]` y contador `n/total`); bucle TUI provisional en `main.c` y `test_tui.c` (68 aserciones) |
| 1.5 | F7 implementada: `app.c` (bucle principal, despacho de acciones, salida segura con guardar/descartar/cancelar), `app_acciones.c` (capa de aplicación sin TUI: CRUD, préstamos, autoguardado, filtro de vistas), `app_formularios.c` y `formulario.c` (formularios centrados, diálogos de confirmación/error/salida, ayuda, búsqueda incremental `/`), `tests/test_app.c` (47 aserciones) y `tests/test_memoria.c` (70 aserciones, flujo completo de integración) |
| 1.6 | F8 implementada: pruebas de integración de flujo completo (carga → CRUD → préstamos 23 días → bloqueo RN-20 → devoluciones → guardado atómico/recarga → modo solo lectura), análisis estático con `gcc -fanalyzer` (cero hallazgos), revisiones de memoria/recursos, cierre del plan de implementación |
| 1.7 | Corrección de estabilidad visual: pantalla virtual con volcado diferencial (`consola_pantalla_*`, `consola_presentar`) que evita el parpadeo del borrado completo y elimina residuos al cambiar de vista o cerrar modales; el foco inicial de los formularios nuevos pasa al primer dato editable; la salida limpia la pantalla antes de devolver el prompt |

---

## 1. Objetivo y resumen ejecutivo

Construir una aplicación de consola en C que gestione el catálogo de libros, estudiantes, empleados y préstamos de una biblioteca, con:

- **TUI** de texto con encabezado de borde doble, panel izquierdo `MENU`, panel derecho de vistas con tabla, indicador de desplazamiento `[▲▼]` y barra de estado/atajos inferior.
- **Memoria totalmente dinámica** en el heap (`malloc`/`realloc`/`free`), sin arreglos de tamaño fijo reducido, con liberación completa al salir.
- **Persistencia en JSON plano** en `data/biblioteca.json`, con carga al inicio, tolerancia a archivo inexistente, rechazo de archivo corrupto sin sobrescritura y escapado correcto de caracteres especiales.
- **Reglas de negocio** de unicidad de `id`, disponibilidad de ejemplares, vigencia de estudiantes/empleados, validación y coherencia cronológica de fechas, y actualización consistente de inventario en préstamo y devolución.

El resultado es un ejecutable único (`biblioteca`) más una batería de pruebas automatizadas.

---

## 2. Alcance

### 2.1 Incluido

| # | Elemento |
|---|---|
| 1 | CRUD completo (alta, consulta, modificación, baja) de libros, estudiantes y empleados |
| 2 | Registro de préstamos y devoluciones con control de inventario |
| 3 | Búsqueda/filtrado en las vistas por texto e identificador |
| 4 | Persistencia JSON con guardado manual, guardado automático tras cada cambio y guardado al salir |
| 5 | TUI con navegación por número y por flechas, resalte del ítem activo |
| 6 | Pantalla de ayuda contextual y diálogos de confirmación/error |
| 7 | Suite de pruebas unitarias e integración + verificación de fugas de memoria |

### 2.2 Excluido (v1.0)

- Multiusuario, red, base de datos relacional, autenticación.
- Reservas, sanciones/multas, renovaciones, historial de auditoría.
- Localización multi-idioma (solo español; textos fijos en el código).
- Interfaz gráfica, ratón.

---

## 3. Requisitos

### 3.1 Requisitos funcionales

| ID | Requisito | Prioridad |
|---|---|---|
| RF-01 | La app arranca en la vista principal con encabezado `SISTEMA DE GESTION DE BIBLIOTECA v1.0` | Must |
| RF-02 | El panel `MENU` permite seleccionar opciones por número (`1`..`6`) y por flechas ↑/↓ + `Enter` | Must |
| RF-03 | El ítem activo del menú se muestra resaltado (vídeo inverso + marcador `▶`) | Must |
| RF-04 | El panel derecho muestra `VISTA DE LIBROS Y PRESTAMOS` en la pantalla principal | Must |
| RF-05 | Las vistas de gestión muestran tabla con encabezados y desplazamiento vertical | Must |
| RF-06 | Cuando el contenido excede el área visible se muestra el indicador `[▲▼]` y el contador `posición/total` | Must |
| RF-07 | Barra inferior: `Estado: <mensaje> | Presione [H] para Ayuda | Salir [ESC]` | Must |
| RF-08 | Alta, edición y baja de libros con validación de campos | Must |
| RF-09 | Alta, edición y baja (o desactivación) de estudiantes | Must |
| RF-10 | Alta, edición y baja (o desactivación) de empleados | Must |
| RF-11 | Registro de préstamo validando libro, estudiante y empleado | Must |
| RF-12 | Registro de devolución con fecha y actualización de inventario | Must |
| RF-13 | Búsqueda incremental por texto en la vista activa | Should |
| RF-14 | Guardado manual (`S` o opción `Guardar`), guardado automático tras cada cambio confirmado y guardado al salir | Must |
| RF-15 | Carga automática de `data/biblioteca.json` al iniciar | Must |
| RF-16 | Si el archivo no existe, se inicia con colecciones vacías y se informa en la barra de estado | Must |
| RF-17 | Si el archivo está corrupto, se informa el error (con línea/columna) y **no** se sobrescribe | Must |
| RF-18 | Pantalla de ayuda `[H]` con atajos y reglas de negocio resumidas | Should |
| RF-19 | Diálogo de confirmación antes de operaciones destructivas | Must |
| RF-20 | Al salir con cambios pendientes de guardar, se pregunta si guardar, descartar o cancelar | Must |
| RF-21 | Si el guardado automático falla, se notifica en la barra de estado, se conserva `hay_cambios = 1` y se mantiene la sesión activa | Must |

### 3.2 Requisitos no funcionales

| ID | Requisito |
|---|---|
| RNF-01 | C11 estricto, sin dependencias externas obligatorias; compila con `-Wall -Wextra -Werror` (GCC/Clang) y `/W4` (MSVC) |
| RNF-02 | Toda colección crece dinámicamente; capacidad inicial 8, factor de crecimiento ×2; sin topes funcionales |
| RNF-03 | Toda memoria reservada se libera antes de `return` de `main`; cero fugas verificadas |
| RNF-04 | Ninguna operación debe abortar el programa por entrada inválida del usuario |
| RNF-05 | Terminal mínima 80×24; el layout se recalcula al cambiar el tamaño (`SIGWINCH` / consulta en Windows) |
| RNF-06 | Salida UTF-8 con soporte de caja Unicode; modo `--ascii` como respaldo |
| RNF-07 | Escritura de datos atómica (temporal + reemplazo) para evitar archivos truncados |
| RNF-08 | Tiempo de arranque < 100 ms con 10 000 registros por colección |
| RNF-09 | Código modular: ningún archivo `.c` supera ~600 líneas; responsabilidad única por módulo |
| RNF-10 | Sin variables globales mutables salvo el estado de la app encapsulado en `App` |

---

## 4. Arquitectura

### 4.1 Capas

```
┌──────────────────────────────────────────────────────────┐
│  Presentación (TUI)   tui.c · pantallas.c · entrada.c     │
│  consola.c (ANSI/UTF-8, tamaño, cursor)                  │
├──────────────────────────────────────────────────────────┤
│  Aplicación           app.c (bucle principal, estado,    │
│                       despacho de acciones, mensajes)    │
├──────────────────────────────────────────────────────────┤
│  Dominio              libro.c · estudiante.c ·           │
│                       empleado.c · prestamo.c · fecha.c  │
│                       validacion.c                       │
├──────────────────────────────────────────────────────────┤
│  Infraestructura      json.c (DOM) · json_escritor.c ·   │
│                       json_parser.c · persistencia.c ·   │
│                       persistencia_carga.c ·             │
│                       persistencia_invariantes.c ·       │
│                       util.c · error.c                   │
└──────────────────────────────────────────────────────────┘
```

Regla de dependencias: **Presentación → Aplicación → Dominio → Infraestructura**. El dominio no conoce la TUI ni imprime por pantalla; devuelve códigos de error y mensajes en un buffer.

### 4.2 Estructura del repositorio

```
Biblioteca-tui-c/
├── openspec/
│   └── biblioteca.md              # este documento
├── include/
│   ├── app.h
│   ├── consola.h
│   ├── empleado.h
│   ├── entrada.h
│   ├── error.h
│   ├── estudiante.h
│   ├── fecha.h
│   ├── json.h
│   ├── json_interno.h
│   ├── libro.h
│   ├── modelo.h
│   ├── pantallas.h
│   ├── persistencia.h
│   ├── prestamo.h
│   ├── tui.h
│   ├── util.h
│   └── validacion.h
├── src/
│   ├── main.c
│   ├── app.c
│   ├── consola.c
│   ├── empleado.c
│   ├── entrada.c
│   ├── error.c
│   ├── estudiante.c
│   ├── fecha.c
│   ├── json.c
│   ├── json_escritor.c
│   ├── json_parser.c
│   ├── libro.c
│   ├── pantallas.c
│   ├── persistencia.c
│   ├── persistencia_carga.c
│   ├── persistencia_invariantes.c
│   ├── prestamo.c
│   ├── tui.c
│   ├── util.c
│   └── validacion.c
├── data/
│   ├── biblioteca.json            # datos de trabajo
│   └── biblioteca.ejemplo.json    # fixture de ejemplo
├── tests/
│   ├── test_fecha.c
│   ├── test_json.c
│   ├── test_libro.c
│   ├── test_prestamo.c
│   ├── test_persistencia.c
│   ├── test_tui.c
│   ├── test_memoria.c
│   ├── fixtures/
│   │   ├── valido.json
│   │   ├── corrupto_sintaxis.json
│   │   ├── corrupto_semantico.json
│   │   └── vacio.json
│   └── run_tests.ps1
├── Makefile
├── build.ps1
└── README.md
```

---

## 5. Modelo de datos

### 5.1 Tipos base

```c
/* modelo.h */
typedef enum { PRESTAMO_ACTIVO = 0, PRESTAMO_DEVUELTO = 1 } EstadoPrestamo;
typedef enum { OK = 0, ERR_VALIDACION, ERR_DUPLICADO, ERR_NO_ENCONTRADO,
               ERR_REGLA_NEGOCIO, ERR_MEMORIA, ERR_IO, ERR_JSON } CodigoError;
```

### 5.2 Entidades

```c
typedef struct {
    int   id;                 /* > 0, único */
    char *titulo;             /* heap, no NULL, no vacío */
    char *autor;              /* heap, no NULL, no vacío */
    int   cantidad_total;     /* >= 0 */
    int   cantidad_disponible;/* 0 <= x <= cantidad_total */
} Libro;

typedef struct {
    int   id;                 /* > 0, único */
    char *nombre;             /* heap */
    char *carrera;            /* heap */
    int   activo;             /* 1 | 0 */
} Estudiante;

typedef struct {
    int   id;                 /* > 0, único */
    char *nombre;             /* heap */
    char *rol;                /* heap */
    int   activo;             /* 1 | 0 */
} Empleado;

typedef struct {
    int   id;                 /* > 0, único */
    int   libro_id;
    int   estudiante_id;
    int   empleado_id;
    char  fecha_prestamo[11];   /* "AAAA-MM-DD" + '\0' */
    char  fecha_limite[11];
    char  fecha_devolucion[11]; /* "" si ACTIVO */
    EstadoPrestamo estado;
} Prestamo;
```

> Las fechas usan `char[11]` (formato canónico fijo). No se usan `time_t` en la estructura para evitar ambigüedades de zona horaria al serializar.

### 5.3 Colecciones dinámicas

Un tipo por entidad, con la misma forma (sin `void*`, para conservar el tipado):

```c
typedef struct { Libro      *items; size_t len, cap; } Libros;
typedef struct { Estudiante *items; size_t len, cap; } Estudiantes;
typedef struct { Empleado   *items; size_t len, cap; } Empleados;
typedef struct { Prestamo   *items; size_t len, cap; } Prestamos;
```

Operaciones por colección (generadas por macro interna `DEFINE_COLECCION` o escritas a mano):

| Función | Contrato |
|---|---|
| `int  X_init(X *c)` | Reserva capacidad inicial 8. `ERR_MEMORIA` si falla. |
| `int  X_push(X *c, const T *v)` | Copia profunda (`strdup` de strings). Crece ×2 con `realloc`. |
| `T   *X_at(X *c, size_t i)` | Puntero al elemento; `NULL` si `i >= len`. |
| `ptrdiff_t X_find_id(const X *c, int id)` | Índice o `-1`. Búsqueda lineal O(n) (v1.0). |
| `int  X_remove_at(X *c, size_t i)` | Libera strings del elemento y desplaza el resto con `memmove`. |
| `void X_free(X *c)` | Libera strings de cada elemento y luego `items`; deja `len=cap=0`, `items=NULL`. Idempotente. |
| `int  X_next_id(const X *c)` | `max(id)+1`, mínimo 1. |

### 5.4 Invariantes globales

| ID | Invariante | Verificación |
|---|---|---|
| INV-01 | `id > 0` y único dentro de su colección | `validacion_ids_unicos()` |
| INV-02 | `0 <= cantidad_disponible <= cantidad_total` | `libro_validar()` |
| INV-03 | `cantidad_disponible == cantidad_total - (# préstamos ACTIVO del libro)` | `biblioteca_verificar_inventario()` |
| INV-04 | Todo `libro_id`, `estudiante_id`, `empleado_id` de un préstamo referencia una entidad existente | `persistencia_validar_referencias()` |
| INV-05 | `estado == ACTIVO ⇒ fecha_devolucion == ""` y `estado == DEVUELTO ⇒ fecha_devolucion válida` | `prestamo_validar()` |
| INV-06 | `fecha_limite >= fecha_prestamo` y, si devuelto, `fecha_devolucion >= fecha_prestamo` | `prestamo_validar()` |
| INV-07 | No existe más de un préstamo `ACTIVO` para el par `(libro_id, estudiante_id)` | `biblioteca_verificar_inventario()` |

---

## 6. Persistencia JSON

### 6.1 Ubicación y esquema

Ruta por defecto: `data/biblioteca.json` (relativa al directorio de trabajo; sobreescribible con `--data <ruta>`).

```json
{
  "version": 1,
  "libros": [
    {
      "id": 1,
      "titulo": "Cien años de soledad",
      "autor": "Gabriel García Márquez",
      "cantidad_total": 3,
      "cantidad_disponible": 2
    }
  ],
  "estudiantes": [
    { "id": 1, "nombre": "Ana Pérez", "carrera": "Ingeniería en Sistemas", "activo": 1 }
  ],
  "empleados": [
    { "id": 1, "nombre": "Luis Mora", "rol": "Bibliotecario", "activo": 1 }
  ],
  "prestamos": [
    {
      "id": 1,
      "libro_id": 1,
      "estudiante_id": 1,
      "empleado_id": 1,
      "fecha_prestamo": "2026-12-01",
      "fecha_limite": "2026-12-24",
      "fecha_devolucion": "",
      "estado": "ACTIVO"
    }
  ]
}
```

Notas de esquema:

- `version` es un entero de formato; se escribe siempre y se tolera su ausencia al leer (se asume 1).
- Claves desconocidas se **ignoran** al leer (compatibilidad hacia adelante) y se pierden al reescribir.
- `id`, `cantidad_*`, `activo` y `*_id` se serializan como números enteros sin decimales ni ceros a la izquierda.
- `estado` es la cadena `"ACTIVO"` o `"DEVUELTO"` (mayúsculas exactas).
- `fecha_devolucion` es `""` mientras el préstamo esté activo.

### 6.2 Escritura

- Formato: 2 espacios de indentación, saltos de línea `\n`, UTF-8 sin BOM, orden de claves estable (el del esquema), arreglos en orden de inserción.
- Escapado obligatorio de cadenas:

| Carácter | Secuencia |
|---|---|
| `"` | `\"` |
| `\` | `\\` |
| `\n` | `\n` |
| `\r` | `\r` |
| `\t` | `\t` |
| `\b` | `\b` |
| `\f` | `\f` |
| `0x00–0x1F` restantes | `\u00XX` |
| Bytes ≥ 0x80 | se emiten tal cual (UTF-8 válido) |

- Se rechaza (error de validación) cualquier string de entrada con bytes de control o UTF-8 inválido antes de persistirlo.
- **Escritura atómica**: se escribe en `data/biblioteca.json.tmp`, `fflush` + `fclose`, y luego se reemplaza el original (en Windows `MoveFileExA(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`, en POSIX `rename`). Si falla, el original queda intacto y se reporta `ERR_IO`.
- Se conserva una copia `data/biblioteca.json.bak` de la última versión válida.

### 6.3 Política de guardado

| Momento | Acción |
|---|---|
| Cambio confirmado (alta, edición, baja, préstamo, devolución) | Guardado automático inmediato (RF-14, RF-21) |
| `[S]` o menú `Guardar` | Guardado manual forzado |
| Salida (ESC / menú `Salir` / `Ctrl+C`) | Si `hay_cambios`, diálogo guardar/descartar/cancelar |
| Fallo de guardado automático | Se notifica, `hay_cambios = 1`, la sesión continúa; no se pierde el estado en memoria |
| Modo solo lectura | Todo guardado bloqueado; `[S]` responde `Error: archivo en solo lectura (ERR_REGLA_NEGOCIO)` |

- El guardado automático no se dispara si no hubo cambios reales (`hay_cambios == 0`).
- Si el archivo de datos no existía (inicio vacío), el primer cambio confirmado crea el archivo y su directorio si hace falta.

### 6.4 Lectura y tolerancia

| Caso | Comportamiento |
|---|---|
| Archivo no existe | Colecciones vacías; estado `Nuevo`; se permite guardar |
| Archivo vacío (0 bytes) | Se trata como corrupto (ver abajo) |
| JSON sintácticamente inválido | `ERR_JSON` con línea/columna; **modo solo lectura**; no se sobrescribe |
| JSON válido pero esquema inválido (tipo erróneo, campo obligatorio ausente, `id` duplicado, referencia colgante, INV incumplida) | Igual que corrupto: `ERR_JSON` semántico con detalle; modo solo lectura |
| JSON válido y coherente | Carga completa; estado `Cargado (n libros, m préstamos)` |

En **modo solo lectura**: toda operación de escritura se bloquea; la barra de estado muestra `Estado: SOLO LECTURA - archivo corrupto`; se ofrece `[H]` para ver el detalle y `[ESC]` para salir. Solo `--force-overwrite` (CLI) permite iniciar vacío sobre un archivo corrupto, y exige confirmación explícita.

- Límite de seguridad de lectura: 64 MiB; por encima se aborta con `ERR_IO` (protección, no límite funcional).
- El parser es un descenso recursivo sobre un DOM mínimo: `JSON_NULL`, `JSON_BOOL`, `JSON_NUM` (`long long`), `JSON_STR` (UTF-8, escapes resueltos, incluidos `\uXXXX` y pares sustitutos), `JSON_ARRAY`, `JSON_OBJECT`.
- Profundidad máxima de anidamiento: 32 (protección contra desbordamiento de pila).

---

## 7. Reglas de negocio

### 7.1 Identificadores

| ID | Regla |
|---|---|
| RN-01 | `id` entero, `> 0`, único por entidad. Se rechaza duplicado con `ERR_DUPLICADO`. |
| RN-02 | El `id` de un nuevo registro se propone como `max(id)+1` y es editable por el usuario; se revalida al confirmar. |
| RN-03 | Los `id` no se reutilizan automáticamente tras una baja. |

### 7.2 Libros

| ID | Regla |
|---|---|
| RN-04 | `titulo` y `autor` no vacíos tras `trim`; longitud 1..4096 bytes. |
| RN-05 | `cantidad_total >= 0`; `0 <= cantidad_disponible <= cantidad_total`. |
| RN-06 | Al editar `cantidad_total`, debe cumplirse `nuevo_total >= prestados_activos`, donde `prestados_activos = cantidad_total - cantidad_disponible`. Si no, `ERR_REGLA_NEGOCIO`. |
| RN-07 | `cantidad_disponible` no es editable directamente; se deriva del inventario y de los préstamos. |
| RN-08 | Un libro referenciado por cualquier préstamo no puede eliminarse (`ERR_REGLA_NEGOCIO`); se sugiere poner `cantidad_total = 0`. |

### 7.3 Estudiantes y empleados

| ID | Regla |
|---|---|
| RN-09 | `nombre` y `carrera`/`rol` no vacíos tras `trim`. |
| RN-10 | `activo ∈ {0,1}`; por defecto 1 al crear. |
| RN-11 | No se puede desactivar (`activo = 0`) una persona con préstamos `ACTIVO`. |
| RN-12 | No se puede eliminar una persona referenciada por cualquier préstamo; se ofrece desactivar. |

### 7.4 Préstamos

| ID | Regla |
|---|---|
| RN-13 | Solo se presta si: el libro existe, `cantidad_disponible > 0`, el estudiante existe y `activo == 1`, el empleado existe y `activo == 1`. |
| RN-14 | `fecha_prestamo` y `fecha_limite` válidas en `AAAA-MM-DD`; `fecha_limite >= fecha_prestamo`. |
| RN-15 | Por defecto: `fecha_prestamo` = hoy, `fecha_limite` = hoy + **23 días** (configurable con `--dias-prestamo N`, `1..365`). |
| RN-16 | Al confirmar el préstamo: `cantidad_disponible--`, `estado = ACTIVO`, `fecha_devolucion = ""`. |
| RN-17 | Al devolver: se exige préstamo existente y `estado == ACTIVO`; `fecha_devolucion` válida con `fecha_devolucion >= fecha_prestamo` (por defecto hoy); `estado = DEVUELTO`; `cantidad_disponible++` **sin superar** `cantidad_total` (si ya está en el tope, se registra advertencia y se mantiene el tope, corrigiendo la inconsistencia). |
| RN-18 | No se puede devolver dos veces el mismo préstamo (`ERR_REGLA_NEGOCIO`). |
| RN-19 | Un préstamo no se edita una vez `DEVUELTO` (inmutable, salvo borrado administrativo con confirmación). |
| RN-20 | Un estudiante no puede tener dos préstamos `ACTIVO` del mismo libro. Se rechaza con `ERR_REGLA_NEGOCIO` y mensaje `El estudiante ya tiene un prestamo activo de este libro` (los mensajes de código usan ASCII sin tildes). |

### 7.5 Fechas

- Formato estricto `AAAA-MM-DD`, exactamente 10 caracteres, con guiones en posiciones 5 y 8, dígitos ASCII en el resto.
- Año `1900..9999`, mes `1..12`, día `1..dias_del_mes(año, mes)`.
- Bisiesto: `(a % 4 == 0 && a % 100 != 0) || a % 400 == 0`.
- Comparación cronológica por tupla `(año, mes, día)`; no se usa `mktime` (evita DST y desbordes).
- Suma de días con algoritmo de días civiles (Howard Hinnant `days_from_civil` / `civil_from_days`), sin dependencias.
- «Hoy» se obtiene con `time(NULL)` + `localtime` y se formatea con `strftime("%Y-%m-%d")`.
- Se muestra `VENCIDO (n días)` de forma derivada (no persistida) cuando un préstamo `ACTIVO` supera `fecha_limite` respecto de hoy.

---

## 8. Interfaz TUI

### 8.1 Requisitos de terminal

| Aspecto | Decisión |
|---|---|
| Mínimo | 80×24; si es menor, pantalla de aviso y espera de redimensionado |
| Codificación | `SetConsoleOutputCP(CP_UTF8)` + `SetConsoleCP(CP_UTF8)` en Windows; `setlocale(LC_ALL, "")` |
| ANSI | `ENABLE_VIRTUAL_TERMINAL_PROCESSING` en Windows 10+; si falla, `--no-color` automático |
| Entrada | Windows: `_getch()` (detecta prefijo `0xE0`/`0x00` para flechas); POSIX: `termios` en modo no canónico |
| Modo `--ascii` | Sustituye caja Unicode por `+ - |` y `▲▼` por `^ v` |
| Reajuste | Al cambiar tamaño se recalcula layout y se redibuja completo |

- Redibujado sin parpadeo: cada fotograma se compone en un búfer de pantalla y `consola_presentar()` envía solo las celdas modificadas. Al cerrar un modal sus celdas se sustituyen por el contenido subyacente, sin residuos ni encimados.

### 8.2 Layout (80×24 por defecto)

| Región | Filas | Columnas | Contenido |
|---|---|---|---|
| Marco superior | 1 | 1..80 | `╔═...═╗` |
| Encabezado | 2 | 1..80 | Título centrado `SISTEMA DE GESTION DE BIBLIOTECA v1.0` |
| Separador con unión | 3 | 1..80 | `╠═...╦═...╣` |
| Cuerpo | 4..22 | 2..27 / 29..79 | Panel `MENU` (26 col) y panel derecho (51 col) |
| Marco inferior | 23 | 1..80 | `╚═...╩═...╝` |
| Barra de estado | 24 | 1..80 | Estado + atajos |

Reglas de anchura:

- `ancho_menu = 26` (fijo; pasa a 30 si `ancho_terminal >= 120`).
- `ancho_derecho = ancho_terminal - ancho_menu - 3`.
- Las columnas de tabla se calculan proporcionalmente al ancho disponible respetando anchos mínimos; si no caben todas, se ocultan columnas de menor prioridad (P2/P3) y se indica `[+]` en el título para ver el detalle.

### 8.3 Panel `MENU`

```
║ MENU                         ║
║                              ║
║ ▶ [1] Libros                 ║
║   [2] Estudiantes            ║
║   [3] Empleados              ║
║   [4] Prestamos              ║
║   [5] Guardar                ║
║   [6] Salir                  ║
║                              ║
║ Libros: 57                   ║
║ Estudiantes: 23              ║
║ Empleados: 5                 ║
║ Prestamos activos: 12        ║
```

- Ítem activo: vídeo inverso (`\x1b[7m`), marcador `▶` y negrita.
- Los contadores se recalculan en cada redibujado.
- `1`..`6` seleccionan directamente; ↑/↓ mueven; `Enter` confirma; `Tab`/`→` pasan el foco al panel derecho; `←` lo devuelve.

### 8.4 Panel derecho — pantalla principal

```
╔══════════════════════════════════════════════════════════════════════════════╗
║                  SISTEMA DE GESTION DE BIBLIOTECA v1.0                       ║
╠══════════════════════════════╦═══════════════════════════════════════════════╣
║ MENU                         ║ VISTA DE LIBROS Y PRESTAMOS       12/57 [▲▼] ║
║                              ║                                               ║
║ ▶ [1] Libros                 ║ ID   TITULO              AUTOR     TOT DISP  ║
║   [2] Estudiantes            ║ ──── ──────────────────  ────────  ─── ────  ║
║   [3] Empleados              ║ 1    Cien años de sol…   G. Márq…   3    2   ║
║   [4] Prestamos              ║ 2    El Quijote          Cervan…    2    2   ║
║   [5] Guardar                ║ 3    La metamorfosis     Kafka      1    0   ║
║   [6] Salir                  ║ 4    Rayuela             Cortázar   4    4   ║
║                              ║ 5    Ficciones           Borges     2    1   ║
║ Libros: 57                   ║ …                                             ║
║ Estudiantes: 23              ║                                               ║
║ Empleados: 5                 ║                                               ║
║ Prestamos activos: 12        ║                                               ║
╚══════════════════════════════╩═══════════════════════════════════════════════╝
 Estado: Activo | Presione [H] para Ayuda | Salir [ESC]
```

- El título del panel derecho muestra el nombre de la vista y, a la derecha, `posición_primera_fila/total` y `[▲▼]`.
- `[▲▼]` se sustituye por `[▲]` si solo hay contenido arriba, `[▼]` si solo abajo, y se omite si todo cabe.
- Barra de desplazamiento: la columna del borde derecho del panel se dibuja con `│` y un pulgar `█` proporcional.

### 8.5 Vistas de gestión

Cada vista (`Libros`, `Estudiantes`, `Empleados`, `Prestamos`) tiene la misma estructura:

```
║ VISTA DE PRESTAMOS             3/48 [▲▼] ║
║ ID   LIBRO         ESTUDIANTE  LIMITE    ESTADO ║
║ ──── ───────────── ─────────── ───────── ────── ║
║ 12   El Quijote    Ana Pérez   2026-12-24 ACTIVO ║
║ 13   Rayuela       Luis Solís  2026-12-02 VENCIDO║
║ …
║ ────────────────────────────────────────────────║
║ [N]uevo [E]ditar [D]evolver [P]restar [B]orrar  ║
```

Columnas por vista y anchos mínimos (W=80, área 49):

| Vista | Columnas (prioridad) |
|---|---|
| Libros | ID(4,P1) · TITULO(20,P1) · AUTOR(12,P1) · TOT(3,P2) · DISP(4,P1) |
| Estudiantes | ID(4,P1) · NOMBRE(20,P1) · CARRERA(18,P2) · ACTIVO(3,P1) |
| Empleados | ID(4,P1) · NOMBRE(22,P1) · ROL(16,P2) · ACTIVO(3,P1) |
| Prestamos | ID(4,P1) · LIBRO(13,P1) · ESTUDIANTE(12,P1) · LIMITE(10,P1) · ESTADO(6,P1) |

- Truncado de celdas con `…` (o `...` en modo ASCII) conservando 1 columna de separación.
- `ACTIVO` en verde, `DEVUELTO` en gris, `VENCIDO` en rojo/amarillo; `activo = 0` atenuado.
- Fila seleccionada resaltada; el desplazamiento mantiene la selección visible.

### 8.6 Barra de estado y atajos

Texto base obligatorio:

```
Estado: Activo | Presione [H] para Ayuda | Salir [ESC]
```

- `Estado:` muestra el último mensaje contextual (`Guardado`, `Guardado automático`, `3 registros`, `Error: id duplicado (ERR_DUPLICADO)`, `SOLO LECTURA - archivo corrupto`, etc.).
- Si el mensaje excede el ancho, se trunca con `…` conservando siempre `| Presione [H] para Ayuda | Salir [ESC]`.
- Los atajos de la vista activa se muestran en la última fila del panel derecho.

### 8.7 Mapa de teclas

| Tecla | Acción |
|---|---|
| `1`..`6` | Ir a la opción del menú |
| `↑` / `↓` | Mover selección (menú o tabla) |
| `PgUp` / `PgDn` | Desplazamiento rápido de tabla |
| `Home` / `End` | Primera / última fila |
| `←` / `→` / `Tab` | Cambiar de panel |
| `Enter` | Seleccionar / confirmar |
| `N` | Nuevo registro en la vista activa |
| `E` | Editar registro seleccionado |
| `B` | Borrar / desactivar registro seleccionado |
| `P` | Registrar préstamo |
| `D` | Registrar devolución del préstamo seleccionado |
| `/` | Búsqueda incremental (Esc cancela, Enter fija) |
| `S` | Guardar ahora |
| `H` o `F1` | Ayuda contextual |
| `ESC` | Volver / cerrar diálogo / salir desde la vista principal |
| `Ctrl+C` | Salida segura (guarda si hay cambios y el usuario confirma) |

### 8.8 Formularios y diálogos

- Formulario a pantalla centrada con borde simple y título (`NUEVO LIBRO`, `EDITAR ESTUDIANTE`, …).
- Un campo por línea: etiqueta alineada a 18 columnas, valor editable, cursor visible.
- El foco inicial de un formulario nuevo se sitúa en el primer dato editable; el `id` se propone automáticamente (RN-02) y se valida al confirmar.
- `Tab`/`↓` siguiente campo, `Shift+Tab`/`↑` anterior, `Enter` confirmar, `Esc` cancelar.
- Validación al confirmar: el primer error se muestra bajo el formulario en rojo y el foco salta al campo culpable.
- Diálogo de confirmación: `¿Eliminar el libro "X" (id 3)? [S]í / [N]o`.
- Diálogo de error: borde simple, código de error, mensaje y `[Enter] para continuar`.

### 8.9 Colores y modo ASCII

| Elemento | Secuencia |
|---|---|
| Encabezado | negrita + cian |
| Panel/menú activo | vídeo inverso |
| Éxito | verde |
| Advertencia | amarillo |
| Error | rojo |
| Texto atenuado | gris (`\x1b[90m`) |

`--no-color` desactiva todas las secuencias; `--ascii` cambia el juego de caracteres. Ambos se combinan.

---

## 9. Gestión de memoria

### 9.1 Contratos

| Función | Asigna | Libera | Notas |
|---|---|---|---|
| `bib_strdup(const char*)` | Sí | llamador | Copia con `malloc(strlen+1)`; `NULL` si falla |
| `bib_strndup` | Sí | llamador | Para tokens del parser |
| `libro_free(Libro*)` | No | strings | No libera el struct en sí |
| `libros_free(Libros*)` | No | strings + `items` | Idempotente |
| `json_free(JsonVal*)` | No | todo el árbol | Recursivo |
| `json_parse(const char*, JsonVal**, Error*)` | Sí | `json_free` | DOM propietario |
| `json_write_biblioteca(...)` | Sí (buffer) | `bib_buf_free` | Buffer creciente |
| `persistencia_cargar(App*, const char*, Error*)` | Sí | — | Todo queda en `App` |
| `app_free(App*)` | No | todo | Llamada única al salir |
| `bib_leer_linea(char**, size_t*, ...)` | Sí/`realloc` | llamador | Buffer creciente, sin tope |

### 9.2 Reglas

1. Todo `malloc`/`realloc`/`strdup` se comprueba; si falla, se propaga `ERR_MEMORIA` y se deshace la operación (rollback: el registro no se inserta hasta que la copia profunda tuvo éxito).
2. `realloc` siempre a un puntero temporal; nunca `p = realloc(p, ...)`.
3. Crecimiento: `cap = cap ? cap * 2 : 8`; se valida desbordamiento de `size_t` antes de multiplicar.
4. No hay arreglos de tamaño fijo para datos de usuario; solo buffers de presentación acotados por el ancho del terminal.
5. `main` termina con `app_free(&app)` y `consola_restaurar()` en todas las rutas, incluida la de error (patrón `goto cleanup`).
6. Los strings leídos de formularios viven en el buffer de entrada y se copian con `bib_strdup` al confirmar; el buffer se libera al cerrar el formulario.
7. Verificación: `tests/test_memoria.c` ejecuta un ciclo completo (cargar → CRUD → prestar → devolver → guardar → liberar) bajo ASan/UBSan (GCC/Clang) o `_CrtSetDbgFlag(_CRTDBG_LEAK_CHECK_DF)` (MSVC).

### 9.3 Estado de la aplicación

```c
typedef struct {
    Libros      libros;
    Estudiantes estudiantes;
    Empleados   empleados;
    Prestamos   prestamos;
    char       *ruta_datos;
    int         dias_prestamo;   /* 23 por defecto */
    int         solo_lectura;    /* 1 tras error de carga */
    int         hay_cambios;
    Vista       vista_actual;
    int         fila_menu;
    int         fila_tabla;
    int         offset_tabla;
    char        filtro[128];
    char        mensaje[256];
    int         terminal_ancho, terminal_alto;
} App;
```

---

## 10. API de módulos (headers)

```c
/* fecha.h */
int  fecha_valida(const char *s);                       /* 1/0 */
int  fecha_comparar(const char *a, const char *b);      /* -1,0,1 */
int  fecha_sumar_dias(const char *base, int dias, char out[11]);
int  fecha_hoy(char out[11]);

/* validacion.h */
int  texto_no_vacio(const char *s);
int  entero_positivo(const char *s, int *out);
int  entero_rango(const char *s, int min, int max, int *out);
int  ids_unicos_libros(const Libros *c);

/* libro.h */
int  libro_validar(const Libro *l, Error *e);
int  libro_crear(Libros *c, const char *titulo, const char *autor,
                 int total, int id, Error *e);
int  libro_editar(Libros *c, ptrdiff_t idx, const Libro *nuevo, Error *e);
int  libro_eliminar(Libros *c, const Prestamos *p, ptrdiff_t idx, Error *e);
int  libro_prestados_activos(const Prestamos *p, int libro_id);

/* prestamo.h */
int  prestamo_crear(Prestamos *p, Libros *l, const Estudiantes *e,
                    const Empleados *m, int libro_id, int estudiante_id,
                    int empleado_id, const char *f_ini, const char *f_lim,
                    Error *err);
int  prestamo_devolver(Prestamos *p, Libros *l, ptrdiff_t idx,
                       const char *f_dev, Error *err);
int  prestamo_activo_duplicado(const Prestamos *p, int libro_id, int estudiante_id);

/* json.h */
int  json_parse(const char *texto, JsonVal **raiz, Error *e);
void json_free(JsonVal *v);
int  json_escape(const char *in, Buf *out);

/* persistencia.h */
int  persistencia_cargar(App *app, Error *e);
int  persistencia_guardar(const App *app, Error *e);
int  persistencia_autoguardar(App *app, Error *e);        /* DD-02 */
int  persistencia_guardar_manual(App *app, Error *e);     /* [S] */
int  persistencia_verificar(const App *app, Error *e);    /* INV-01..07 */
int  persistencia_validar_referencias(const App *app, Error *e); /* INV-04 */

/* entrada.h */
int   entrada_iniciar(void);
void  entrada_restaurar(void);
Tecla entrada_leer(void);            /* flechas, PgUp/PgDn, Home/End, F1, ... */

/* tui.h */
int  tui_iniciar(void);
void tui_restaurar(void);
void tui_layout_calcular(int ancho, int alto, TuiLayout *l);
int  tui_tamano_valido(const TuiLayout *l);
void tui_dibujar(App *app);
int  tui_leer_tecla(void);
int  tui_utf8_len(const char *texto);
void tui_recortar(const char *texto, int columnas, char *salida,
                  size_t capacidad);
void tui_texto(int fila, int col, const char *texto, int columnas,
               TuiAlineacion alineacion, ConsolaEstilo estilo);
void tui_marco(const TuiLayout *l, const char *titulo);
void tui_barra_estado(const App *app, const TuiLayout *l);

/* pantallas.h */
void pantalla_principal(App *app);
void pantalla_lista(App *app, Vista v);
void pantalla_aviso(App *app, int ancho, int alto);
/* pantalla_formulario() y los diálogos se añaden en F7. */
```

`Error`:

```c
typedef struct { CodigoError codigo; char mensaje[256]; int linea, columna; } Error;
```

Además de las funciones mostradas, cada header de entidad declara las operaciones de su colección (`libros_init`, `libros_push`, `libros_at`, `libros_find_id`, `libros_remove_at`, `libros_free`, `libros_next_id` y sus equivalentes para estudiantes, empleados y préstamos) con los contratos de §5.3. `estudiante.h` y `empleado.h` exponen `X_crear`, `X_validar`, `X_editar` (con la colección de préstamos para RN-11) y `X_eliminar` (RN-12). `prestamo.h` añade `prestamo_validar()`, `prestamo_calcular_limite()`, `prestamo_fechas_por_defecto()` y `prestamo_vencido()` para RN-14/RN-15 y la vista de vencidos.

---

## 11. Errores, CLI y códigos de salida

### 11.1 CLI

```
biblioteca [opciones]
  --data <ruta>          Ruta del archivo JSON (def. data/biblioteca.json)
  --dias-prestamo <N>    Días por defecto del plazo (1..365, def. 23)
  --ascii                Sustituye caracteres de caja por ASCII
  --no-color             Desactiva secuencias ANSI
  --check                Valida el archivo y sale (sin TUI)
  --force-overwrite      Permite iniciar vacío sobre archivo corrupto (con confirmación)
  --version              Muestra versión y sale
  --help                 Muestra ayuda y sale
```

### 11.2 Códigos de salida

| Código | Significado |
|---|---|
| 0 | Salida normal |
| 1 | Error de uso/argumentos |
| 2 | Archivo de datos corrupto (`ERR_JSON`) |
| 3 | Error de E/S (`ERR_IO`) |
| 4 | Error de memoria (`ERR_MEMORIA`) |
| 130 | Interrumpido (`Ctrl+C`) |

### 11.3 Mensajes

Formato uniforme en barra de estado y diálogos: `Error: <descripción> (ERR_<CODIGO>)`, con línea/columna en errores JSON (`ERR_JSON linea 12 col 7: se esperaba '"'`).

---

## 12. Pruebas

### 12.1 Unitarias

| Archivo | Cobertura |
|---|---|
| `test_fecha.c` | Formatos inválidos (`2026-13-01`, `2026-02-30`, `26-01-01`, `""`), bisiestos (2024 sí, 1900 no, 2000 sí), comparación, suma de días con cruce de mes/año |
| `test_json.c` | Escapado de `" \ \n \t` y control, round-trip, `\u00E1` → UTF-8, pares sustitutos, JSON inválido con línea/columna, profundidad > 32 |
| `test_libro.c` | Unicidad de id, límites de cantidad, edición de total con prestados, borrado bloqueado; colecciones dinámicas (copia profunda, crecimiento, borrado); `validacion.h`; estudiantes y empleados (RN-09..RN-12) |
| `test_prestamo.c` | Libro sin disponibilidad, estudiante/empleado inactivo, fechas incoherentes, devolución doble, tope de inventario, **RN-20 (dos préstamos activos del mismo libro al mismo estudiante)** |
| `test_persistencia.c` | Archivo inexistente, vacío, corrupto sintáctico, corrupto semántico, versión ausente/no soportada, round-trip completo con acentos y escapes, escritura atómica sin `.tmp` residual, copia `.bak`, autoguardado y guardado manual, no sobrescritura en modo solo lectura, flujo `--force-overwrite` e invariantes INV-01..07 |
| `test_tui.c` | Medida de texto UTF-8, recorte con `…`/`...`, límites de capacidad, geometría del layout para 80×24, 100×30, 120×40 y 200×50, y validación del tamaño mínimo |
| `test_app.c` | Capa de aplicación: mensajes, solo lectura bloquea escritura, filtro de vistas, ajuste de selección, formulario de buffers (47 aserciones) |
| `test_memoria.c` | Flujo completo de integración: carga → CRUD → préstamos (23 días, RN-20, agotamiento) → devolución → guardado atómico → recarga → modo solo lectura → liberación de memoria (70 aserciones) |

### 12.2 Integración (guion de aceptación)

1. Arrancar sin `data/biblioteca.json` → colecciones vacías, mensaje `Estado: Nuevo`.
2. Crear 3 libros, 2 estudiantes, 1 empleado; el guardado automático crea el archivo; reiniciar → datos presentes.
3. Prestar el libro con `disponible > 0` → `disponible--`, préstamo `ACTIVO`, guardado automático.
4. Intentar prestar el mismo libro al mismo estudiante → error RN-20.
5. Intentar prestar el mismo libro hasta agotar → error de regla de negocio.
6. Devolver → `disponible++`, `DEVUELTO`, fecha registrada.
7. Corromper el JSON a mano → reiniciar → error con línea/columna, modo solo lectura, archivo intacto.
8. Ejecutar bajo ASan → 0 fugas, 0 errores.

### 12.3 Herramientas

- `make test` (GCC/Clang) compila con `-fsanitize=address,undefined -g`.
- `tests/run_tests.ps1` ejecuta cada binario y agrega el resultado.
- `--check` para validación en CI.

---

## 13. Decisiones de diseño (confirmadas)

| ID | Decisión | Estado |
|---|---|---|
| DD-01 | Incluir `"version": 1` en la raíz del JSON | Aceptada (por defecto) |
| DD-02 | Guardado automático tras cada cambio confirmado + guardado manual y al salir | **Confirmada** |
| DD-03 | Un estudiante no puede tener 2 préstamos `ACTIVO` del mismo libro (RN-20) | **Confirmada** |
| DD-04 | Plazo por defecto de **23 días** | **Confirmada** |
| DD-05 | Eliminación bloqueada si hay referencias; se ofrece desactivar | Aceptada (por defecto) |
| DD-06 | Escritura atómica con `.tmp` + `.bak` | Aceptada (por defecto) |
| DD-07 | Modo solo lectura ante archivo corrupto (nunca sobrescribe) | **Confirmada** |
| DD-08 | Ancho de menú fijo de 26 columnas | Aceptada (por defecto) |

> Las decisiones «aceptadas por defecto» no fueron objetadas en la revisión y quedan vigentes para la v1.0; cualquier cambio posterior debe registrarse como nueva versión de este documento.

---

## 14. Criterios de aceptación

| ID | Criterio verificable |
|---|---|
| AC-01 | El encabezado se dibuja con borde doble y el texto exacto `SISTEMA DE GESTION DE BIBLIOTECA v1.0` |
| AC-02 | El panel izquierdo se titula `MENU`, admite `1`..`6` y flechas, y resalta el ítem activo |
| AC-03 | El panel derecho muestra `VISTA DE LIBROS Y PRESTAMOS` al iniciar |
| AC-04 | Las tablas muestran `[▲▼]` y contador `n/total` cuando hay desbordamiento |
| AC-05 | La barra inferior contiene exactamente `Estado: Activo | Presione [H] para Ayuda | Salir [ESC]` |
| AC-06 | Ninguna colección tiene tope fijo; 100 000 registros cargan sin fallo |
| AC-07 | Al salir, el detector de fugas reporta 0 bytes perdidos |
| AC-08 | Con archivo ausente, la app inicia vacía y permite guardar |
| AC-09 | Con archivo corrupto, la app informa línea/columna, entra en solo lectura y no modifica el archivo |
| AC-10 | Los strings con `"`, `\`, saltos y acentos se guardan y recuperan idénticos |
| AC-11 | Se rechazan `id` duplicados y `id <= 0` en las cuatro entidades |
| AC-12 | No se presta sin disponibilidad, con estudiante inactivo o con empleado inactivo |
| AC-13 | Se rechazan fechas mal formadas e incoherentes |
| AC-14 | Prestar descuenta exactamente 1 y deja `ACTIVO` con `fecha_devolucion = ""` |
| AC-15 | Devolver registra fecha, deja `DEVUELTO` y suma 1 sin exceder `cantidad_total` |
| AC-16 | `--check` devuelve 0 con archivo válido y 2 con corrupto |
| AC-17 | El layout se redibuja correctamente al redimensionar a 120×40 |
| AC-18 | `--ascii` y `--no-color` producen salida legible sin caracteres especiales |
| AC-19 | Compila sin advertencias con `-Wall -Wextra -Werror` y `/W4` |
| AC-20 | La suite de pruebas pasa al 100 % |
| AC-21 | Cada cambio confirmado persiste el JSON sin acción manual; `S` y la salida también guardan |
| AC-22 | Un segundo préstamo activo del mismo libro al mismo estudiante se rechaza con `ERR_REGLA_NEGOCIO` |
| AC-23 | El plazo por defecto de un préstamo nuevo es `hoy + 23 días`; `--dias-prestamo` lo altera dentro de `1..365` |

---

## 15. Plan de implementación

| Fase | Entregable |
|---|---|
| F0 | Esqueleto: `Makefile`, `build.ps1`, `main.c`, `util.c`, `error.c`, `consola.c`, `--help`/`--version` |
| F1 | `fecha.c` + `test_fecha.c` |
| F2 | `json.c` (DOM) + `json_escritor.c` + `json_parser.c` + `test_json.c` |
| F3 | Modelo y colecciones dinámicas + `libro.c`, `estudiante.c`, `empleado.c` |
| F4 | `prestamo.c` + `validacion.c` + `test_prestamo.c` |
| F5 | `app.c` (estado), `persistencia.c` + `persistencia_carga.c` + `persistencia_invariantes.c` + `test_persistencia.c` (incluye fixtures) |
| F6 | `tui.c`, `pantallas.c`, `entrada.c` (layout, menú, tablas, scroll) |
| F7 | `app.c` (bucle principal, formularios, guardado automático, ayuda) |
| F8 | Pruebas de integración, ASan, ajuste de aceptación — **completado** (`tests/test_memoria.c`, `tests/fixtures/`, `gcc -fanalyzer`) |

---

## 16. Convenciones de código

- `snake_case` para funciones y variables; `PascalCase` para tipos; `MAYUSCULAS` para macros y enums.
- Prefijo `bib_` en utilidades globales; prefijo de módulo (`libro_`, `json_`, `tui_`) en el resto.
- Un header por módulo, con guardas `#ifndef BIB_<MODULO>_H`.
- Sin `printf` en el dominio; la presentación usa `tui_escribir*`.
- Comentarios de contrato en cada función pública (pre/postcondiciones y propiedad de memoria).
- `const` en todos los parámetros de entrada que no se modifican.

---

## 17. Glosario

| Término | Definición |
|---|---|
| Préstamo activo | Préstamo con `estado = ACTIVO`; consume un ejemplar disponible |
| Disponible | Ejemplares en estantería: `total - préstamos activos` |
| Modo solo lectura | Estado tras fallo de carga; bloquea escrituras para no perder datos |
| Vencido | Préstamo activo cuya `fecha_limite` es anterior a hoy (derivado, no persistido) |
| Escritura atómica | Guardar en temporal y reemplazar el original en una sola operación |
