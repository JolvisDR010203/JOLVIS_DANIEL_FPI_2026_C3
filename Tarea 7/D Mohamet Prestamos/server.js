'use strict';

const http = require('node:http');
const fs = require('node:fs');
const path = require('node:path');

const config = require('./src/config');
const repo = require('./src/repo');
const { calcularPrestamo } = require('./src/loans');
const { generarCSV } = require('./src/csv');

const PUBLICO = path.join(__dirname, 'public');
const TIPOS = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'text/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.ico': 'image/x-icon',
  '.woff2': 'font/woff2',
};

function enviarJSON(res, estado, datos) {
  const cuerpo = JSON.stringify(datos);
  res.writeHead(estado, {
    'Content-Type': 'application/json; charset=utf-8',
    'Content-Length': Buffer.byteLength(cuerpo),
    'Cache-Control': 'no-store',
  });
  res.end(cuerpo);
}

function enviarCSV(res, nombre, contenido) {
  res.writeHead(200, {
    'Content-Type': 'text/csv; charset=utf-8',
    'Content-Disposition': `attachment; filename="${nombre}"`,
    'Cache-Control': 'no-store',
  });
  res.end(contenido);
}

function leerCuerpo(req) {
  return new Promise((resolve, reject) => {
    const partes = [];
    let tamano = 0;
    req.on('data', (parte) => {
      tamano += parte.length;
      if (tamano > 1024 * 1024) {
        reject(new repo.ErrorApp('La solicitud es demasiado grande.', 413));
        req.destroy();
        return;
      }
      partes.push(parte);
    });
    req.on('end', () => {
      if (!partes.length) return resolve({});
      try {
        resolve(JSON.parse(Buffer.concat(partes).toString('utf8')));
      } catch {
        reject(new repo.ErrorApp('El cuerpo de la solicitud no es JSON válido.', 400));
      }
    });
    req.on('error', reject);
  });
}

function numeroDeId(valor) {
  const id = Number(valor);
  if (!Number.isInteger(id) || id <= 0) {
    throw new repo.ErrorApp('Identificador no válido.', 400);
  }
  return id;
}

function csvClientes() {
  const filas = [['ID', 'Nombre', 'Cédula', 'Teléfono', 'Correo', 'Dirección', 'Préstamos', 'Registrado']];
  for (const c of repo.listarClientes()) {
    filas.push([c.id, c.nombre, c.cedula, c.telefono, c.email, c.direccion, c.prestamos_count, c.creado_en]);
  }
  return generarCSV(filas);
}

function csvPrestamos() {
  const filas = [
    [
      'ID', 'Cliente', 'Cédula', 'Vehículo', 'Placa', 'Valor vehículo', 'Precio',
      'Avance', 'Financiado', 'Meses', 'Tasa anual %', 'Cuota', 'Total intereses',
      'Total a pagar', 'Pagado', 'Saldo', 'Estado', 'Fecha inicio',
    ],
  ];
  for (const p of repo.listarPrestamos()) {
    filas.push([
      p.id, p.cliente_nombre, p.cliente_cedula, p.vehiculo, p.placa, p.valor_vehiculo,
      p.precio, p.avance, p.monto_financiado, p.meses, p.tasa_anual, p.cuota,
      p.total_intereses, p.total_pagar, p.pagado, p.saldo, p.estado_calculado, p.fecha_inicio,
    ]);
  }
  return generarCSV(filas);
}

function csvPagos(prestamoId) {
  const p = repo.obtenerPrestamo(prestamoId);
  const filas = [
    ['Préstamo', `#${p.id}`],
    ['Cliente', p.cliente_nombre],
    ['Vehículo', p.vehiculo],
    ['Monto financiado', p.monto_financiado],
    ['Cuota', p.cuota],
    ['Total a pagar', p.total_pagar],
    ['Pagado', p.pagado],
    ['Saldo', p.saldo],
    [],
    ['Cuota', 'Vencimiento', 'Cuota programada', 'Interés', 'Capital', 'Saldo', 'Estado', 'Fecha de pago', 'Monto pagado', 'Método', 'Nota'],
  ];
  for (const fila of p.filas) {
    filas.push([
      fila.numero,
      fila.fecha,
      fila.cuota,
      fila.interes,
      fila.capital,
      fila.saldo,
      fila.estado,
      fila.pago ? fila.pago.fecha : '',
      fila.pago ? fila.pago.monto : '',
      fila.pago ? fila.pago.metodo : '',
      fila.pago ? fila.pago.nota : '',
    ]);
  }
  return generarCSV(filas);
}

async function manejarApi(req, res, url) {
  const metodo = req.method;
  const partes = url.pathname.split('/').filter(Boolean);
  const recurso = partes[1];
  const id = recurso === 'export' || !partes[2] ? null : numeroDeId(partes[2]);

  if (recurso === 'config' && metodo === 'GET') {
    return enviarJSON(res, 200, {
      negocio: config.nombreNegocio,
      moneda: config.moneda,
      locale: config.locale,
      hoy: repo.hoyISO(),
    });
  }

  if (recurso === 'dashboard' && metodo === 'GET') {
    return enviarJSON(res, 200, repo.tablero());
  }

  if (recurso === 'calcular' && metodo === 'POST') {
    const datos = await leerCuerpo(req);
    const precio = Number(datos.precio);
    const avance = Number(datos.avance || 0);
    const meses = Math.trunc(Number(datos.meses));
    const tasa = Number(datos.tasa_anual || 0);
    const fecha = datos.fecha_inicio;

    if (!Number.isFinite(precio) || precio <= 0) {
      throw new repo.ErrorApp('El precio debe ser mayor que cero.');
    }
    if (!Number.isFinite(avance) || avance < 0 || avance >= precio) {
      throw new repo.ErrorApp('El avance debe ser mayor o igual a cero y menor que el precio.');
    }
    if (!Number.isInteger(meses) || meses < 1 || meses > 360) {
      throw new repo.ErrorApp('Los meses deben estar entre 1 y 360.');
    }
    if (!Number.isFinite(tasa) || tasa < 0 || tasa > 200) {
      throw new repo.ErrorApp('La tasa anual debe estar entre 0 y 200.');
    }
    if (!/^\d{4}-\d{2}-\d{2}$/.test(String(fecha))) {
      throw new repo.ErrorApp('La fecha de inicio no es válida.');
    }

    const calculo = calcularPrestamo({ precio, avance, meses, tasa_anual: tasa, fecha_inicio: fecha });
    return enviarJSON(res, 200, {
      monto_financiado: calculo.monto_financiado,
      cuota: calculo.cuota,
      total_intereses: calculo.total_intereses,
      total_pagar: calculo.total_pagar,
      ultima_fecha: calculo.tabla[calculo.tabla.length - 1].fecha,
    });
  }

  if (recurso === 'clientes') {
    if (metodo === 'GET' && !id) return enviarJSON(res, 200, repo.listarClientes());
    if (metodo === 'GET' && id) return enviarJSON(res, 200, repo.obtenerCliente(id));
    if (metodo === 'POST' && !id) return enviarJSON(res, 201, repo.crearCliente(await leerCuerpo(req)));
    if (metodo === 'PUT' && id) return enviarJSON(res, 200, repo.actualizarCliente(id, await leerCuerpo(req)));
    if (metodo === 'DELETE' && id) return enviarJSON(res, 200, repo.eliminarCliente(id));
  }

  if (recurso === 'prestamos') {
    if (metodo === 'GET' && !id) {
      return enviarJSON(res, 200, repo.listarPrestamos({
        cliente_id: url.searchParams.get('cliente_id'),
        busqueda: url.searchParams.get('q'),
      }));
    }
    if (metodo === 'GET' && id && !partes[3]) return enviarJSON(res, 200, repo.obtenerPrestamo(id));
    if (metodo === 'POST' && !id) return enviarJSON(res, 201, repo.crearPrestamo(await leerCuerpo(req)));
    if (metodo === 'PUT' && id && !partes[3]) return enviarJSON(res, 200, repo.actualizarPrestamo(id, await leerCuerpo(req)));
    if (metodo === 'DELETE' && id && !partes[3]) return enviarJSON(res, 200, repo.eliminarPrestamo(id));
    if (metodo === 'POST' && id && partes[3] === 'pagos') {
      return enviarJSON(res, 201, repo.registrarPago(id, await leerCuerpo(req)));
    }
  }

  if (recurso === 'pagos' && metodo === 'DELETE' && id) {
    return enviarJSON(res, 200, repo.eliminarPago(id));
  }

  if (recurso === 'reportes' && metodo === 'GET') {
    return enviarJSON(res, 200, repo.reporte({
      cliente_id: url.searchParams.get('cliente_id') || undefined,
    }));
  }

  if (recurso === 'export' && metodo === 'GET') {
    if (partes[2] === 'clientes.csv') return enviarCSV(res, 'clientes.csv', csvClientes());
    if (partes[2] === 'prestamos.csv') return enviarCSV(res, 'prestamos.csv', csvPrestamos());
    if (partes[2] === 'prestamos' && partes[3] && partes[4] === 'pagos.csv') {
      return enviarCSV(res, `prestamo-${partes[3]}-pagos.csv`, csvPagos(numeroDeId(partes[3])));
    }
  }

  throw new repo.ErrorApp('Ruta no encontrada.', 404);
}

function servirEstatico(req, res, url) {
  let ruta = url.pathname === '/' ? '/index.html' : url.pathname;
  try {
    ruta = decodeURIComponent(ruta);
  } catch {
    res.writeHead(400);
    return res.end('Solicitud no válida');
  }

  const relativa = path.normalize(ruta).replace(/^([/\\])+/, '');
  const archivo = path.resolve(PUBLICO, relativa);

  if (archivo !== PUBLICO && !archivo.startsWith(PUBLICO + path.sep)) {
    res.writeHead(403);
    return res.end('Acceso denegado');
  }

  fs.readFile(archivo, (error, contenido) => {
    if (error) {
      res.writeHead(404, { 'Content-Type': 'text/plain; charset=utf-8' });
      return res.end('No encontrado');
    }
    const tipo = TIPOS[path.extname(archivo).toLowerCase()] || 'application/octet-stream';
    res.writeHead(200, {
      'Content-Type': tipo,
      'Content-Length': contenido.length,
      'Cache-Control': 'no-cache',
    });
    res.end(contenido);
  });
}

const servidor = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
    if (url.pathname.startsWith('/api/')) {
      await manejarApi(req, res, url);
    } else {
      servirEstatico(req, res, url);
    }
  } catch (error) {
    if (res.headersSent) return res.end();
    const estado = error instanceof repo.ErrorApp ? error.status : 500;
    if (estado === 500) console.error(error);
    enviarJSON(res, estado, {
      error: estado === 500 ? 'Ocurrió un error inesperado en el servidor.' : error.message,
    });
  }
});

const host = process.env.HOST || '127.0.0.1';

servidor.on('error', (error) => {
  if (error.code === 'EADDRINUSE') {
    console.error('');
    console.error(`  El puerto ${config.puerto} ya está en uso.`);
    console.error('  Cierra la otra instancia o inicia con otro puerto, por ejemplo:');
    console.error(`  PORT=8080 node server.js`);
    console.error('');
    process.exit(1);
  }
  throw error;
});

servidor.listen(config.puerto, host, () => {
  console.log('');
  console.log(`  ${config.nombreNegocio}`);
  console.log(`  Servidor listo en http://localhost:${config.puerto}`);
  console.log('  Presiona Ctrl+C para detenerlo.');
  console.log('');
});
