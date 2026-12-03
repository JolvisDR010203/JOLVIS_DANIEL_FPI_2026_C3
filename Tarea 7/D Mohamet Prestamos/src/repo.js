'use strict';

const db = require('./db');
const { calcularPrestamo, redondear, fechaValida } = require('./loans');

class ErrorApp extends Error {
  constructor(mensaje, status = 400) {
    super(mensaje);
    this.status = status;
  }
}

function hoyISO() {
  const ahora = new Date();
  const local = new Date(ahora.getTime() - ahora.getTimezoneOffset() * 60000);
  return local.toISOString().slice(0, 10);
}

function texto(valor) {
  return valor == null ? '' : String(valor).trim();
}

function ahoraISO() {
  return new Date().toISOString();
}

function pagosPorPrestamo() {
  const mapa = new Map();
  for (const pago of db.prepare('SELECT * FROM pagos ORDER BY numero_cuota').all()) {
    if (!mapa.has(pago.prestamo_id)) mapa.set(pago.prestamo_id, []);
    mapa.get(pago.prestamo_id).push(pago);
  }
  return mapa;
}

/**
 * Combina la proyección del préstamo con los pagos registrados
 * y devuelve totales, estados por cuota y próxima cuota.
 */
function resumir(prestamo, pagos = []) {
  const calculo = calcularPrestamo(prestamo);
  const hoy = hoyISO();
  const porNumero = new Map(pagos.map((pago) => [pago.numero_cuota, pago]));

  const filas = calculo.tabla.map((fila) => {
    const pago = porNumero.get(fila.numero) || null;
    let estado = 'pendiente';
    if (pago) estado = 'pagado';
    else if (fila.fecha < hoy) estado = 'vencido';
    return { ...fila, pago, estado };
  });

  const pagado = redondear(pagos.reduce((suma, pago) => suma + Number(pago.monto), 0));
  const saldo = Math.max(0, redondear(calculo.total_pagar - pagado));
  const vencidas = filas.filter((fila) => fila.estado === 'vencido');
  const proxima = filas.find((fila) => !fila.pago) || null;

  let estadoCalculado = 'activo';
  if (prestamo.estado === 'cancelado') estadoCalculado = 'cancelado';
  else if (saldo <= 0.009) estadoCalculado = 'pagado';

  return {
    ...prestamo,
    ...calculo,
    filas,
    pagos,
    pagado,
    saldo,
    cuotas_pagadas: pagos.length,
    cuotas_vencidas: vencidas.length,
    monto_vencido: redondear(vencidas.reduce((suma, fila) => suma + fila.cuota, 0)),
    proxima_cuota: proxima,
    estado_calculado: estadoCalculado,
  };
}

// ---------------------------------------------------------------- clientes

function listarClientes() {
  return db
    .prepare(
      `SELECT c.*,
              (SELECT COUNT(*) FROM prestamos p WHERE p.cliente_id = c.id) AS prestamos_count
         FROM clientes c
        ORDER BY c.nombre COLLATE NOCASE`
    )
    .all();
}

function obtenerCliente(id) {
  const cliente = db.prepare('SELECT * FROM clientes WHERE id = ?').get(Number(id));
  if (!cliente) throw new ErrorApp('Cliente no encontrado.', 404);
  const prestamos = listarPrestamos({ cliente_id: cliente.id });
  return { ...cliente, prestamos };
}

function validarCliente(datos) {
  const nombre = texto(datos.nombre);
  if (!nombre) throw new ErrorApp('El nombre del cliente es obligatorio.');
  if (nombre.length > 120) throw new ErrorApp('El nombre es demasiado largo.');
  return {
    nombre,
    cedula: texto(datos.cedula) || null,
    telefono: texto(datos.telefono) || null,
    email: texto(datos.email) || null,
    direccion: texto(datos.direccion) || null,
    notas: texto(datos.notas) || null,
  };
}

function crearCliente(datos) {
  const limpio = validarCliente(datos);
  const resultado = db
    .prepare(
      `INSERT INTO clientes (nombre, cedula, telefono, email, direccion, notas, creado_en)
       VALUES (?, ?, ?, ?, ?, ?, ?)`
    )
    .run(
      limpio.nombre,
      limpio.cedula,
      limpio.telefono,
      limpio.email,
      limpio.direccion,
      limpio.notas,
      ahoraISO()
    );
  return obtenerCliente(resultado.lastInsertRowid);
}

function actualizarCliente(id, datos) {
  const cliente = db.prepare('SELECT * FROM clientes WHERE id = ?').get(Number(id));
  if (!cliente) throw new ErrorApp('Cliente no encontrado.', 404);
  const limpio = validarCliente(datos);
  db.prepare(
    `UPDATE clientes
        SET nombre = ?, cedula = ?, telefono = ?, email = ?, direccion = ?, notas = ?
      WHERE id = ?`
  ).run(
    limpio.nombre,
    limpio.cedula,
    limpio.telefono,
    limpio.email,
    limpio.direccion,
    limpio.notas,
    cliente.id
  );
  return obtenerCliente(cliente.id);
}

function eliminarCliente(id) {
  const cliente = db.prepare('SELECT * FROM clientes WHERE id = ?').get(Number(id));
  if (!cliente) throw new ErrorApp('Cliente no encontrado.', 404);
  const { total } = db
    .prepare('SELECT COUNT(*) AS total FROM prestamos WHERE cliente_id = ?')
    .get(cliente.id);
  if (total > 0) {
    throw new ErrorApp(
      'No se puede eliminar el cliente porque tiene préstamos registrados. Elimina primero sus préstamos.',
      409
    );
  }
  db.prepare('DELETE FROM clientes WHERE id = ?').run(cliente.id);
  return { eliminado: true };
}

// ---------------------------------------------------------------- préstamos

function listarPrestamos({ cliente_id, busqueda } = {}) {
  const condiciones = [];
  const parametros = [];

  if (cliente_id != null && cliente_id !== '') {
    condiciones.push('p.cliente_id = ?');
    parametros.push(Number(cliente_id));
  }
  if (texto(busqueda)) {
    const patron = `%${texto(busqueda)}%`;
    condiciones.push('(c.nombre LIKE ? OR p.vehiculo LIKE ? OR IFNULL(p.placa, \'\') LIKE ?)');
    parametros.push(patron, patron, patron);
  }

  const where = condiciones.length ? `WHERE ${condiciones.join(' AND ')}` : '';
  const filas = db
    .prepare(
      `SELECT p.*, c.nombre AS cliente_nombre, c.cedula AS cliente_cedula,
              c.telefono AS cliente_telefono
         FROM prestamos p
         JOIN clientes c ON c.id = p.cliente_id
         ${where}
        ORDER BY p.id DESC`
    )
    .all(...parametros);

  const pagos = pagosPorPrestamo();
  return filas.map((fila) => resumir(fila, pagos.get(fila.id) || []));
}

function obtenerPrestamo(id) {
  const fila = db
    .prepare(
      `SELECT p.*, c.nombre AS cliente_nombre, c.cedula AS cliente_cedula,
              c.telefono AS cliente_telefono, c.email AS cliente_email,
              c.direccion AS cliente_direccion
         FROM prestamos p
         JOIN clientes c ON c.id = p.cliente_id
        WHERE p.id = ?`
    )
    .get(Number(id));
  if (!fila) throw new ErrorApp('Préstamo no encontrado.', 404);

  const pagos = db
    .prepare('SELECT * FROM pagos WHERE prestamo_id = ? ORDER BY numero_cuota')
    .all(fila.id);

  return { ...fila, ...resumir(fila, pagos) };
}

function validarPrestamo(datos) {
  const clienteId = Number(datos.cliente_id);
  const cliente = db.prepare('SELECT id FROM clientes WHERE id = ?').get(clienteId);
  if (!cliente) throw new ErrorApp('Selecciona un cliente válido.');

  const vehiculo = texto(datos.vehiculo);
  if (!vehiculo) throw new ErrorApp('La descripción del vehículo es obligatoria.');

  const valorVehiculo = Number(datos.valor_vehiculo);
  if (!Number.isFinite(valorVehiculo) || valorVehiculo <= 0) {
    throw new ErrorApp('El valor del vehículo debe ser mayor que cero.');
  }

  const precio = Number(datos.precio);
  if (!Number.isFinite(precio) || precio <= 0) {
    throw new ErrorApp('El precio de venta debe ser mayor que cero.');
  }

  const avance = Number(datos.avance || 0);
  if (!Number.isFinite(avance) || avance < 0) {
    throw new ErrorApp('El avance del cliente no es válido.');
  }
  if (avance >= precio) {
    throw new ErrorApp('El avance debe ser menor que el precio de venta.');
  }

  const meses = Math.trunc(Number(datos.meses));
  if (!Number.isInteger(meses) || meses < 1 || meses > 360) {
    throw new ErrorApp('La cantidad de meses debe estar entre 1 y 360.');
  }

  const tasaAnual = Number(datos.tasa_anual || 0);
  if (!Number.isFinite(tasaAnual) || tasaAnual < 0 || tasaAnual > 200) {
    throw new ErrorApp('El interés anual debe estar entre 0% y 200%.');
  }

  if (!fechaValida(datos.fecha_inicio)) {
    throw new ErrorApp('La fecha de inicio no es válida.');
  }

  return {
    cliente_id: clienteId,
    vehiculo,
    placa: texto(datos.placa) || null,
    valor_vehiculo: redondear(valorVehiculo),
    precio: redondear(precio),
    avance: redondear(avance),
    meses,
    tasa_anual: Number(tasaAnual),
    fecha_inicio: datos.fecha_inicio,
    notas: texto(datos.notas) || null,
  };
}

function crearPrestamo(datos) {
  const limpio = validarPrestamo(datos);
  const resultado = db
    .prepare(
      `INSERT INTO prestamos
         (cliente_id, vehiculo, placa, valor_vehiculo, precio, avance, meses,
          tasa_anual, fecha_inicio, estado, notas, creado_en)
       VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 'activo', ?, ?)`
    )
    .run(
      limpio.cliente_id,
      limpio.vehiculo,
      limpio.placa,
      limpio.valor_vehiculo,
      limpio.precio,
      limpio.avance,
      limpio.meses,
      limpio.tasa_anual,
      limpio.fecha_inicio,
      limpio.notas,
      ahoraISO()
    );
  return obtenerPrestamo(resultado.lastInsertRowid);
}

function actualizarPrestamo(id, datos) {
  const actual = db.prepare('SELECT * FROM prestamos WHERE id = ?').get(Number(id));
  if (!actual) throw new ErrorApp('Préstamo no encontrado.', 404);

  const limpio = validarPrestamo(datos);
  const { total } = db
    .prepare('SELECT COUNT(*) AS total FROM pagos WHERE prestamo_id = ?')
    .get(actual.id);

  const cambiaronTerminos =
    limpio.precio !== actual.precio ||
    limpio.avance !== actual.avance ||
    limpio.meses !== actual.meses ||
    Number(limpio.tasa_anual) !== Number(actual.tasa_anual) ||
    limpio.fecha_inicio !== actual.fecha_inicio ||
    limpio.valor_vehiculo !== actual.valor_vehiculo;

  if (total > 0 && cambiaronTerminos) {
    throw new ErrorApp(
      'Este préstamo ya tiene pagos registrados; no se pueden cambiar sus condiciones financieras. Solo puedes editar los datos del vehículo y las notas.',
      409
    );
  }

  db.prepare(
    `UPDATE prestamos
        SET cliente_id = ?, vehiculo = ?, placa = ?, valor_vehiculo = ?, precio = ?,
            avance = ?, meses = ?, tasa_anual = ?, fecha_inicio = ?, notas = ?
      WHERE id = ?`
  ).run(
    limpio.cliente_id,
    limpio.vehiculo,
    limpio.placa,
    limpio.valor_vehiculo,
    limpio.precio,
    limpio.avance,
    limpio.meses,
    limpio.tasa_anual,
    limpio.fecha_inicio,
    limpio.notas,
    actual.id
  );

  return obtenerPrestamo(actual.id);
}

function eliminarPrestamo(id) {
  const prestamo = db.prepare('SELECT id FROM prestamos WHERE id = ?').get(Number(id));
  if (!prestamo) throw new ErrorApp('Préstamo no encontrado.', 404);
  db.prepare('DELETE FROM prestamos WHERE id = ?').run(prestamo.id);
  return { eliminado: true };
}

// ------------------------------------------------------------------- pagos

function registrarPago(prestamoId, datos) {
  const prestamo = obtenerPrestamo(prestamoId);

  const numero = Math.trunc(Number(datos.numero_cuota));
  if (!Number.isInteger(numero) || numero < 1 || numero > prestamo.meses) {
    throw new ErrorApp('El número de cuota no es válido.');
  }

  const existente = db
    .prepare('SELECT id FROM pagos WHERE prestamo_id = ? AND numero_cuota = ?')
    .get(prestamo.id, numero);
  if (existente) throw new ErrorApp('Esa cuota ya tiene un pago registrado.', 409);

  const fila = prestamo.filas.find((item) => item.numero === numero);
  if (!fila) throw new ErrorApp('La cuota no pertenece a este préstamo.', 400);

  const monto = Number(datos.monto);
  if (!Number.isFinite(monto) || monto <= 0) {
    throw new ErrorApp('El monto del pago debe ser mayor que cero.');
  }
  if (monto + 0.005 < fila.cuota) {
    throw new ErrorApp(
      `El monto debe cubrir al menos la cuota programada (${fila.cuota.toFixed(2)}).`,
      400
    );
  }

  const fecha = texto(datos.fecha) || hoyISO();
  if (!fechaValida(fecha)) throw new ErrorApp('La fecha del pago no es válida.');

  const resultado = db
    .prepare(
      `INSERT INTO pagos (prestamo_id, numero_cuota, fecha, monto, metodo, nota, creado_en)
       VALUES (?, ?, ?, ?, ?, ?, ?)`
    )
    .run(
      prestamo.id,
      numero,
      fecha,
      redondear(monto),
      texto(datos.metodo) || null,
      texto(datos.nota) || null,
      ahoraISO()
    );

  return {
    pago: db.prepare('SELECT * FROM pagos WHERE id = ?').get(resultado.lastInsertRowid),
    prestamo: obtenerPrestamo(prestamo.id),
  };
}

function eliminarPago(id) {
  const pago = db.prepare('SELECT * FROM pagos WHERE id = ?').get(Number(id));
  if (!pago) throw new ErrorApp('Pago no encontrado.', 404);
  db.prepare('DELETE FROM pagos WHERE id = ?').run(pago.id);
  return { eliminado: true, prestamo_id: pago.prestamo_id };
}

// ------------------------------------------------------------- tablero / reportes

function tablero() {
  const totalClientes = db.prepare('SELECT COUNT(*) AS total FROM clientes').get().total;
  const prestamos = listarPrestamos();

  let capital = 0;
  let porCobrar = 0;
  let cobrado = 0;
  let interesPendiente = 0;
  let vencidas = 0;
  let montoVencido = 0;
  const proximas = [];

  for (const prestamo of prestamos) {
    cobrado += prestamo.pagado;
    if (prestamo.estado_calculado === 'cancelado') continue;

    capital += prestamo.monto_financiado;
    porCobrar += prestamo.saldo;
    vencidas += prestamo.cuotas_vencidas;
    montoVencido += prestamo.monto_vencido;

    for (const fila of prestamo.filas) {
      if (fila.pago) continue;
      interesPendiente += fila.interes;
      if (fila.fecha >= hoyISO()) {
        proximas.push({
          prestamo_id: prestamo.id,
          cliente_id: prestamo.cliente_id,
          cliente: prestamo.cliente_nombre,
          vehiculo: prestamo.vehiculo,
          numero: fila.numero,
          fecha: fila.fecha,
          cuota: fila.cuota,
        });
      }
    }
  }

  proximas.sort((a, b) => (a.fecha < b.fecha ? -1 : a.fecha > b.fecha ? 1 : 0));

  const recientes = prestamos.slice(0, 5).map((p) => ({
    id: p.id,
    cliente: p.cliente_nombre,
    vehiculo: p.vehiculo,
    monto_financiado: p.monto_financiado,
    cuota: p.cuota,
    saldo: p.saldo,
    estado: p.estado_calculado,
  }));

  return {
    total_clientes: totalClientes,
    total_prestamos: prestamos.length,
    prestamos_activos: prestamos.filter((p) => p.estado_calculado === 'activo').length,
    prestamos_pagados: prestamos.filter((p) => p.estado_calculado === 'pagado').length,
    capital_financiado: redondear(capital),
    por_cobrar: redondear(porCobrar),
    cobrado: redondear(cobrado),
    interes_pendiente: redondear(interesPendiente),
    cuotas_vencidas: vencidas,
    monto_vencido: redondear(montoVencido),
    proximas_cuotas: proximas.slice(0, 8),
    prestamos_recientes: recientes,
    hoy: hoyISO(),
  };
}

function reporte({ cliente_id } = {}) {
  const clientes = cliente_id
    ? [obtenerCliente(cliente_id)].filter((c) => c.id === Number(cliente_id))
    : listarClientes().map((c) => obtenerCliente(c.id));

  const grupos = clientes.map((cliente) => {
    const prestamos = cliente.prestamos;
    const totales = prestamos.reduce(
      (acc, p) => {
        acc.financiado += p.monto_financiado;
        acc.intereses += p.total_intereses;
        acc.total += p.total_pagar;
        acc.pagado += p.pagado;
        acc.saldo += p.saldo;
        return acc;
      },
      { financiado: 0, intereses: 0, total: 0, pagado: 0, saldo: 0 }
    );
    return {
      cliente: {
        id: cliente.id,
        nombre: cliente.nombre,
        cedula: cliente.cedula,
        telefono: cliente.telefono,
        email: cliente.email,
        direccion: cliente.direccion,
      },
      prestamos,
      totales: {
        financiado: redondear(totales.financiado),
        intereses: redondear(totales.intereses),
        total: redondear(totales.total),
        pagado: redondear(totales.pagado),
        saldo: redondear(totales.saldo),
      },
    };
  });

  const totales = grupos.reduce(
    (acc, grupo) => {
      acc.financiado += grupo.totales.financiado;
      acc.intereses += grupo.totales.intereses;
      acc.total += grupo.totales.total;
      acc.pagado += grupo.totales.pagado;
      acc.saldo += grupo.totales.saldo;
      acc.prestamos += grupo.prestamos.length;
      return acc;
    },
    { financiado: 0, intereses: 0, total: 0, pagado: 0, saldo: 0, prestamos: 0 }
  );

  return {
    generado: new Date().toISOString(),
    hoy: hoyISO(),
    grupos,
    totales: {
      financiado: redondear(totales.financiado),
      intereses: redondear(totales.intereses),
      total: redondear(totales.total),
      pagado: redondear(totales.pagado),
      saldo: redondear(totales.saldo),
      prestamos: totales.prestamos,
      clientes: grupos.length,
    },
  };
}

module.exports = {
  ErrorApp,
  hoyISO,
  listarClientes,
  obtenerCliente,
  crearCliente,
  actualizarCliente,
  eliminarCliente,
  listarPrestamos,
  obtenerPrestamo,
  crearPrestamo,
  actualizarPrestamo,
  eliminarPrestamo,
  registrarPago,
  eliminarPago,
  tablero,
  reporte,
};
