# D Mohamet Préstamos

Sistema local para gestionar el préstamo de vehículos: clientes, préstamos, pagos y reportes con tabla de amortización mes a mes.

Funciona **sin internet** y sin instalar dependencias. Los datos se guardan en un archivo SQLite dentro de la carpeta `data/`.

## Requisitos

- Node.js 22.13 o superior (probado con Node 26).
- Windows, macOS o Linux.

## Cómo iniciar

### Opción 1: doble clic (Windows)

Abre `Iniciar.bat`. Se inicia el servidor y se abre el navegador automáticamente.

### Opción 2: terminal

```bash
cd "C:\D Mohamet Prestamos"
node server.js
```

Luego abre <http://localhost:3000> en el navegador.

Para detenerlo, cierra la ventana de la consola o presiona `Ctrl+C`.

## Funciones

### Clientes
- Crear, modificar y eliminar clientes.
- Ficha con cédula, teléfono, correo, dirección y notas.
- No permite eliminar un cliente que tenga préstamos registrados (primero hay que eliminar sus préstamos).
- Búsqueda por nombre, cédula, teléfono o correo.

### Préstamos
Cada préstamo registra:
- Cliente.
- Vehículo y placa.
- Valor del vehículo.
- Precio de venta.
- Avance (inicial) del cliente.
- Cantidad de meses.
- Porcentaje de interés anual.
- Fecha de inicio.

El sistema calcula automáticamente:
- **Monto financiado** = precio de venta − avance.
- **Cuota mensual fija** con amortización francesa: el interés se aplica sobre el saldo insoluto de cada mes.
- **Total de intereses** y **total a pagar**.
- **Tabla de pagos** con vencimiento, cuota, interés, capital, saldo y estado de cada mes.

Fórmula de la cuota:

```
i = tasa anual / 100 / 12
cuota = monto financiado × i / (1 − (1 + i)^−meses)
```

Si la tasa es 0 %, la cuota es `monto financiado / meses`.

### Pagos
- Registrar el pago de cada cuota con fecha, monto, método y nota.
- El monto debe cubrir al menos la cuota programada (puede ser mayor, por ejemplo con recargos).
- La cuota cambia a **Pagada**.
- Las cuotas con fecha vencida y sin pago se muestran como **Vencidas**.
- Se puede quitar un pago y la cuota vuelve a quedar pendiente.
- Si un préstamo ya tiene pagos, sus condiciones financieras quedan bloqueadas para evitar inconsistencias.

### Reportes
- Resumen general de la cartera: clientes, préstamos activos, capital financiado, saldo por cobrar, cobrado, cuotas vencidas e intereses pendientes.
- Reporte **Préstamos por cliente** con todos los préstamos de cada cliente y la tabla completa de pagos mensuales con sus saldos.
- Filtro por cliente.
- Impresión o guardado en PDF desde el navegador.
- Exportación a CSV (compatible con Excel en español):
  - Clientes.
  - Préstamos.
  - Pagos de un préstamo.

## Estructura del proyecto

```
D Mohamet Prestamos/
├─ server.js            Servidor HTTP y rutas de la API
├─ src/
│  ├─ config.js         Moneda, idioma y puerto
│  ├─ db.js             Conexión y esquema SQLite
│  ├─ loans.js          Cálculo de amortización francesa
│  ├─ repo.js           Consultas y reglas de negocio
│  └─ csv.js            Generación de archivos CSV
├─ public/
│  ├─ index.html        Interfaz
│  ├─ styles.css        Estilos
│  └─ app.js            Lógica de la interfaz
├─ data/prestamos.db    Base de datos (se crea sola)
└─ Iniciar.bat          Arranque rápido en Windows
```

## Configuración

Variables de entorno opcionales:

| Variable   | Valor por defecto        | Descripción                          |
|------------|--------------------------|--------------------------------------|
| `PORT`     | `3000`                   | Puerto del servidor                  |
| `HOST`     | `127.0.0.1`              | Interfaz de red                      |
| `MONEDA`   | `DOP`                    | Código ISO de la moneda              |
| `LOCALE`   | `es-DO`                  | Formato de números y fechas          |
| `NEGOCIO`  | `D Mohamet Prestamos`    | Nombre mostrado en la aplicación     |

Ejemplo en PowerShell:

```powershell
$env:PORT = "8080"
node server.js
```

Para acceder desde otro equipo de la red local:

```powershell
$env:HOST = "0.0.0.0"
node server.js
```

Luego abre `http://IP-DEL-EQUIPO:3000` desde el otro equipo.

> La aplicación no tiene inicio de sesión. Si la expones en la red, hazlo solo en una red de confianza.

## Respaldo de datos

Todos los datos están en `data/`. Para respaldar, copia esa carpeta (con el servidor detenido) a un lugar seguro. Para restaurar, reemplaza la carpeta `data/`.

## Notas de cálculo

- Los montos se redondean a dos decimales.
- La última cuota se ajusta para que el saldo quede exactamente en cero.
- Los vencimientos se generan mes a mes desde la fecha de inicio, ajustando al último día del mes cuando corresponde (por ejemplo, 31 de enero → 28/29 de febrero).
- El "saldo pendiente" del préstamo es el total a pagar menos los pagos registrados.
