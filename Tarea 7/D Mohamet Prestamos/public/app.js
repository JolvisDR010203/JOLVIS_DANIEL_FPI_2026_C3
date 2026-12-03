'use strict';

/* ============================================================
   Estado y utilidades
   ============================================================ */

const estado = {
  config: {
    negocio: 'D Mohamet Prestamos',
    moneda: 'DOP',
    locale: 'es-DO',
  },
  clientes: null,
  prestamos: null,
  filtroClientes: '',
  filtroPrestamos: '',
  filtroReporte: '',
  alCerrarModal: null,
};

const $ = (selector, raiz = document) => raiz.querySelector(selector);
const $$ = (selector, raiz = document) => Array.from(raiz.querySelectorAll(selector));

function esc(valor) {
  return String(valor == null ? '' : valor).replace(/[&<>"']/g, (caracter) => {
    const mapa = { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' };
    return mapa[caracter];
  });
}

function fmtMoneda(valor) {
  return new Intl.NumberFormat(estado.config.locale, {
    style: 'currency',
    currency: estado.config.moneda,
    minimumFractionDigits: 2,
    maximumFractionDigits: 2,
  }).format(Number(valor) || 0);
}

function fmtNumero(valor) {
  return Number(valor || 0).toLocaleString(estado.config.locale);
}

function fmtTasa(valor) {
  return `${Number(valor || 0).toLocaleString(estado.config.locale, { maximumFractionDigits: 2 })}%`;
}

function fmtFecha(fechaISO) {
  if (!fechaISO) return '—';
  const partes = String(fechaISO).slice(0, 10).split('-');
  if (partes.length !== 3) return String(fechaISO);
  return `${partes[2]}/${partes[1]}/${partes[0]}`;
}

function hoyISO() {
  const ahora = new Date();
  const local = new Date(ahora.getTime() - ahora.getTimezoneOffset() * 60000);
  return local.toISOString().slice(0, 10);
}

const ETIQUETAS_ESTADO = {
  activo: 'Activo',
  pagado: 'Pagado',
  cancelado: 'Cancelado',
  vencido: 'Vencido',
  pendiente: 'Pendiente',
};

function badge(estadoValor) {
  return `<span class="badge badge-${esc(estadoValor)}">${esc(ETIQUETAS_ESTADO[estadoValor] || estadoValor)}</span>`;
}

function cifra(etiqueta, valor, clase = '') {
  return `<div class="cifra">
    <span class="cifra-etiqueta">${esc(etiqueta)}</span>
    <span class="cifra-valor ${clase}">${valor}</span>
  </div>`;
}

function tarjeta(etiqueta, valor, pie, tono = '') {
  return `<div class="tarjeta ${tono}">
    <div class="tarjeta-etiqueta">${esc(etiqueta)}</div>
    <div class="tarjeta-valor">${valor}</div>
    <div class="tarjeta-pie">${esc(pie)}</div>
  </div>`;
}

/* ============================================================
   API
   ============================================================ */

async function api(ruta, opciones = {}) {
  const configuracion = { ...opciones, headers: { ...(opciones.headers || {}) } };

  if (configuracion.body && typeof configuracion.body !== 'string') {
    configuracion.headers['Content-Type'] = 'application/json';
    configuracion.body = JSON.stringify(configuracion.body);
  }

  let respuesta;
  try {
    respuesta = await fetch(ruta, configuracion);
  } catch {
    throw new Error('No se pudo conectar con el servidor. Verifica que esté en ejecución.');
  }

  let datos = null;
  try {
    datos = await respuesta.json();
  } catch {
    datos = null;
  }

  if (!respuesta.ok) {
    throw new Error((datos && datos.error) || `Error ${respuesta.status}`);
  }
  return datos;
}

/* ============================================================
   Navegación
   ============================================================ */

function rutaActual() {
  const hash = location.hash.replace(/^#/, '');
  return hash || '/';
}

function marcarNav(ruta) {
  const seccion = ruta === '/' ? 'inicio' : ruta.split('/')[1] || 'inicio';
  $$('.menu a').forEach((enlace) => {
    enlace.classList.toggle('activo', enlace.dataset.nav === seccion);
  });
}

async function enrutar() {
  const ruta = rutaActual();
  marcarNav(ruta);
  const vista = $('#vista');
  vista.innerHTML = '<div class="cargando">Cargando…</div>';

  try {
    if (ruta === '/') await vistaInicio();
    else if (ruta === '/clientes') await vistaClientes();
    else if (/^\/clientes\/\d+$/.test(ruta)) await vistaCliente(Number(ruta.split('/')[2]));
    else if (ruta === '/prestamos') await vistaPrestamos();
    else if (/^\/prestamos\/\d+$/.test(ruta)) await vistaPrestamo(Number(ruta.split('/')[2]));
    else if (ruta === '/reportes') await vistaReportes();
    else {
      vista.innerHTML = `<div class="vacio">
        <h3>Página no encontrada</h3>
        <p>La dirección solicitada no existe.</p>
        <a class="btn btn-primario" href="#/">Ir al inicio</a>
      </div>`;
    }
  } catch (error) {
    vista.innerHTML = `<div class="alerta alerta-error">${esc(error.message)}</div>`;
  }

  window.scrollTo({ top: 0 });
}

/* ============================================================
   Vista: inicio
   ============================================================ */

async function vistaInicio() {
  const datos = await api('/api/dashboard');

  const alertaVencidas = datos.cuotas_vencidas
    ? `<div class="alerta alerta-aviso" style="margin-bottom:22px">
        Hay <strong>${fmtNumero(datos.cuotas_vencidas)} cuota(s) vencida(s)</strong>
        por un monto de <strong>${fmtMoneda(datos.monto_vencido)}</strong>.
        <a href="#/reportes">Revisar la cartera</a>.
      </div>`
    : '';

  const filasProximas = datos.proximas_cuotas.length
    ? datos.proximas_cuotas
        .map(
          (cuota) => `<tr>
            <td>${fmtFecha(cuota.fecha)}</td>
            <td>
              <a href="#/prestamos/${cuota.prestamo_id}">${esc(cuota.cliente)}</a>
              <div class="texto-tenue" style="font-size:11.5px">${esc(cuota.vehiculo)} · cuota #${cuota.numero}</div>
            </td>
            <td class="num">${fmtMoneda(cuota.cuota)}</td>
          </tr>`
        )
        .join('')
    : '<tr class="fila-vacia"><td colspan="3">No hay cuotas pendientes por vencer.</td></tr>';

  const filasRecientes = datos.prestamos_recientes.length
    ? datos.prestamos_recientes
        .map(
          (prestamo) => `<tr>
            <td>
              <a href="#/prestamos/${prestamo.id}">${esc(prestamo.cliente)}</a>
              <div class="texto-tenue" style="font-size:11.5px">${esc(prestamo.vehiculo)}</div>
            </td>
            <td class="num">${fmtMoneda(prestamo.cuota)}</td>
            <td>${badge(prestamo.estado)}</td>
          </tr>`
        )
        .join('')
    : '<tr class="fila-vacia"><td colspan="3">Todavía no hay préstamos registrados.</td></tr>';

  $('#vista').innerHTML = `
    <div class="cabecera-vista">
      <div>
        <h1>Resumen general</h1>
        <p class="subtitulo">Cartera al ${fmtFecha(datos.hoy)} · ${esc(estado.config.negocio)}</p>
      </div>
      <div class="acciones-cabecera no-print">
        <button class="btn btn-secundario" data-accion="nuevo-cliente">+ Cliente</button>
        <button class="btn btn-primario" data-accion="nuevo-prestamo">+ Nuevo préstamo</button>
      </div>
    </div>

    <div class="tarjetas">
      ${tarjeta('Clientes', fmtNumero(datos.total_clientes), 'registrados')}
      ${tarjeta('Préstamos activos', fmtNumero(datos.prestamos_activos), `${fmtNumero(datos.total_prestamos)} en total`, 'info')}
      ${tarjeta('Capital financiado', fmtMoneda(datos.capital_financiado), 'monto prestado')}
      ${tarjeta('Saldo por cobrar', fmtMoneda(datos.por_cobrar), `${fmtMoneda(datos.interes_pendiente)} en intereses`)}
    </div>

    ${alertaVencidas}

    <div class="tarjetas">
      ${tarjeta('Cobrado', fmtMoneda(datos.cobrado), 'pagos recibidos', 'info')}
      ${tarjeta('Cuotas vencidas', fmtNumero(datos.cuotas_vencidas), fmtMoneda(datos.monto_vencido) + ' en atraso', datos.cuotas_vencidas ? 'alerta' : '')}
      ${tarjeta('Préstamos pagados', fmtNumero(datos.prestamos_pagados), 'completados', 'info')}
      ${tarjeta('Intereses por cobrar', fmtMoneda(datos.interes_pendiente), 'sobre cuotas pendientes', 'advertencia')}
    </div>

    <div class="grid-dos">
      <div class="panel">
        <div class="panel-cabecera">
          <h2>Próximas cuotas</h2>
          <a href="#/prestamos">Ver préstamos</a>
        </div>
        <div class="tabla-envoltura">
          <table class="tabla tabla-compacta">
            <thead><tr><th>Vence</th><th>Cliente / vehículo</th><th class="num">Cuota</th></tr></thead>
            <tbody>${filasProximas}</tbody>
          </table>
        </div>
      </div>

      <div class="panel">
        <div class="panel-cabecera">
          <h2>Préstamos recientes</h2>
          <a href="#/prestamos">Ver todos</a>
        </div>
        <div class="tabla-envoltura">
          <table class="tabla tabla-compacta">
            <thead><tr><th>Cliente / vehículo</th><th class="num">Cuota</th><th>Estado</th></tr></thead>
            <tbody>${filasRecientes}</tbody>
          </table>
        </div>
      </div>
    </div>
  `;
}

/* ============================================================
   Vista: clientes
   ============================================================ */

async function vistaClientes() {
  const clientes = await api('/api/clientes');
  estado.clientes = clientes;

  $('#vista').innerHTML = `
    <div class="cabecera-vista">
      <div>
        <h1>Clientes</h1>
        <p class="subtitulo">${fmtNumero(clientes.length)} cliente(s) registrado(s)</p>
      </div>
      <div class="acciones-cabecera no-print">
        <a class="btn btn-secundario" href="/api/export/clientes.csv" download>Exportar CSV</a>
        <button class="btn btn-primario" data-accion="nuevo-cliente">+ Nuevo cliente</button>
      </div>
    </div>

    <div class="panel">
      <div class="barra-herramientas no-print">
        <input id="buscar-clientes" class="buscador" placeholder="Buscar por nombre, cédula, teléfono o correo…" value="${esc(estado.filtroClientes)}">
      </div>
      <div class="tabla-envoltura">
        <table class="tabla">
          <thead>
            <tr><th>Cliente</th><th>Cédula</th><th>Teléfono</th><th class="num">Préstamos</th><th></th></tr>
          </thead>
          <tbody id="cuerpo-clientes"></tbody>
        </table>
      </div>
    </div>
  `;

  pintarClientes();

  const buscador = $('#buscar-clientes');
  buscador.addEventListener('input', () => {
    estado.filtroClientes = buscador.value;
    pintarClientes();
  });
}

function pintarClientes() {
  const cuerpo = $('#cuerpo-clientes');
  if (!cuerpo) return;

  const filtro = estado.filtroClientes.trim().toLowerCase();
  const lista = (estado.clientes || []).filter((cliente) => {
    if (!filtro) return true;
    return [cliente.nombre, cliente.cedula, cliente.telefono, cliente.email]
      .some((valor) => String(valor || '').toLowerCase().includes(filtro));
  });

  if (!lista.length) {
    cuerpo.innerHTML = `<tr class="fila-vacia"><td colspan="5">${
      filtro ? 'No hay clientes que coincidan con la búsqueda.' : 'Todavía no hay clientes registrados. Usa «Nuevo cliente» para comenzar.'
    }</td></tr>`;
    return;
  }

  cuerpo.innerHTML = lista
    .map(
      (cliente) => `<tr>
        <td>
          <div class="celda-principal">
            <strong>${esc(cliente.nombre)}</strong>
            <span>${esc(cliente.email || '')}</span>
          </div>
        </td>
        <td>${esc(cliente.cedula || '—')}</td>
        <td>${esc(cliente.telefono || '—')}</td>
        <td class="num">${fmtNumero(cliente.prestamos_count)}</td>
        <td>
          <div class="acciones-fila">
            <a class="btn btn-sm btn-secundario" href="#/clientes/${cliente.id}">Ver</a>
            <button class="btn btn-sm btn-fantasma" data-accion="editar-cliente" data-id="${cliente.id}">Editar</button>
            <button class="btn btn-sm btn-fantasma" data-accion="eliminar-cliente" data-id="${cliente.id}">Eliminar</button>
          </div>
        </td>
      </tr>`
    )
    .join('');
}

/* ============================================================
   Vista: detalle de cliente
   ============================================================ */

async function vistaCliente(id) {
  const cliente = await api(`/api/clientes/${id}`);
  const prestamos = cliente.prestamos || [];

  const totales = prestamos.reduce(
    (acumulado, prestamo) => {
      acumulado.financiado += prestamo.monto_financiado;
      acumulado.pagado += prestamo.pagado;
      acumulado.saldo += prestamo.saldo;
      return acumulado;
    },
    { financiado: 0, pagado: 0, saldo: 0 }
  );

  const contacto = [cliente.cedula, cliente.telefono, cliente.email]
    .filter(Boolean)
    .map((valor) => esc(valor))
    .join(' · ');

  const filas = prestamos.length
    ? prestamos
        .map(
          (prestamo) => `<tr>
            <td>
              <div class="celda-principal">
                <strong>${esc(prestamo.vehiculo)}</strong>
                <span>${prestamo.placa ? esc(prestamo.placa) + ' · ' : ''}${prestamo.meses} meses · ${fmtTasa(prestamo.tasa_anual)}</span>
              </div>
            </td>
            <td class="num">${fmtMoneda(prestamo.monto_financiado)}</td>
            <td class="num">${fmtMoneda(prestamo.cuota)}</td>
            <td class="num">${fmtMoneda(prestamo.saldo)}</td>
            <td>${badge(prestamo.estado_calculado)}</td>
            <td>
              <div class="acciones-fila">
                <a class="btn btn-sm btn-secundario" href="#/prestamos/${prestamo.id}">Ver</a>
              </div>
            </td>
          </tr>`
        )
        .join('')
    : '<tr class="fila-vacia"><td colspan="6">Este cliente no tiene préstamos registrados.</td></tr>';

  const informacion = cliente.direccion || cliente.notas
    ? `<div class="panel">
        <div class="panel-cabecera"><h2>Información adicional</h2></div>
        <div style="padding:16px 20px; display:grid; gap:8px;">
          ${cliente.direccion ? `<p><strong>Dirección:</strong> ${esc(cliente.direccion)}</p>` : ''}
          ${cliente.notas ? `<p><strong>Notas:</strong> ${esc(cliente.notas)}</p>` : ''}
        </div>
      </div>`
    : '';

  $('#vista').innerHTML = `
    <div class="migas"><a href="#/clientes">Clientes</a> / ${esc(cliente.nombre)}</div>

    <div class="cabecera-vista">
      <div>
        <h1>${esc(cliente.nombre)}</h1>
        <p class="subtitulo">${contacto || 'Sin datos de contacto'}</p>
      </div>
      <div class="acciones-cabecera no-print">
        <button class="btn btn-secundario" data-accion="editar-cliente" data-id="${cliente.id}">Editar cliente</button>
        <button class="btn btn-primario" data-accion="nuevo-prestamo" data-cliente="${cliente.id}">+ Nuevo préstamo</button>
      </div>
    </div>

    <div class="tarjetas">
      ${tarjeta('Préstamos', fmtNumero(prestamos.length), 'registrados')}
      ${tarjeta('Capital financiado', fmtMoneda(totales.financiado), 'en total')}
      ${tarjeta('Pagado', fmtMoneda(totales.pagado), 'recibido', 'info')}
      ${tarjeta('Saldo pendiente', fmtMoneda(totales.saldo), 'por cobrar', totales.saldo > 0 ? 'advertencia' : 'info')}
    </div>

    ${informacion}

    <div class="panel">
      <div class="panel-cabecera">
        <h2>Préstamos del cliente</h2>
        <span class="texto-suave">${fmtNumero(prestamos.length)} registro(s)</span>
      </div>
      <div class="tabla-envoltura">
        <table class="tabla">
          <thead>
            <tr><th>Vehículo</th><th class="num">Financiado</th><th class="num">Cuota</th><th class="num">Saldo</th><th>Estado</th><th></th></tr>
          </thead>
          <tbody>${filas}</tbody>
        </table>
      </div>
    </div>
  `;
}

/* ============================================================
   Vista: préstamos
   ============================================================ */

async function vistaPrestamos() {
  const prestamos = await api('/api/prestamos');
  estado.prestamos = prestamos;

  $('#vista').innerHTML = `
    <div class="cabecera-vista">
      <div>
        <h1>Préstamos</h1>
        <p class="subtitulo">${fmtNumero(prestamos.length)} préstamo(s) registrado(s)</p>
      </div>
      <div class="acciones-cabecera no-print">
        <button class="btn btn-primario" data-accion="nuevo-prestamo">+ Nuevo préstamo</button>
      </div>
    </div>

    <div class="panel">
      <div class="barra-herramientas no-print">
        <input id="buscar-prestamos" class="buscador" placeholder="Buscar por cliente, vehículo o placa…" value="${esc(estado.filtroPrestamos)}">
      </div>
      <div class="tabla-envoltura">
        <table class="tabla">
          <thead>
            <tr>
              <th>Cliente</th><th>Vehículo</th><th class="num">Financiado</th>
              <th class="num">Cuota</th><th class="num">Saldo</th><th>Estado</th><th></th>
            </tr>
          </thead>
          <tbody id="cuerpo-prestamos"></tbody>
        </table>
      </div>
    </div>
  `;

  pintarPrestamos();

  const buscador = $('#buscar-prestamos');
  buscador.addEventListener('input', () => {
    estado.filtroPrestamos = buscador.value;
    pintarPrestamos();
  });
}

function pintarPrestamos() {
  const cuerpo = $('#cuerpo-prestamos');
  if (!cuerpo) return;

  const filtro = estado.filtroPrestamos.trim().toLowerCase();
  const lista = (estado.prestamos || []).filter((prestamo) => {
    if (!filtro) return true;
    return [prestamo.cliente_nombre, prestamo.vehiculo, prestamo.placa]
      .some((valor) => String(valor || '').toLowerCase().includes(filtro));
  });

  if (!lista.length) {
    cuerpo.innerHTML = `<tr class="fila-vacia"><td colspan="7">${
      filtro ? 'No hay préstamos que coincidan con la búsqueda.' : 'Todavía no hay préstamos registrados. Usa «Nuevo préstamo» para comenzar.'
    }</td></tr>`;
    return;
  }

  cuerpo.innerHTML = lista
    .map(
      (prestamo) => `<tr>
        <td>
          <a href="#/clientes/${prestamo.cliente_id}">${esc(prestamo.cliente_nombre)}</a>
          <div class="texto-tenue" style="font-size:11.5px">Préstamo #${prestamo.id}</div>
        </td>
        <td>
          <div class="celda-principal">
            <strong>${esc(prestamo.vehiculo)}</strong>
            <span>${prestamo.meses} meses · ${fmtTasa(prestamo.tasa_anual)}${prestamo.placa ? ' · ' + esc(prestamo.placa) : ''}</span>
          </div>
        </td>
        <td class="num">${fmtMoneda(prestamo.monto_financiado)}</td>
        <td class="num">${fmtMoneda(prestamo.cuota)}</td>
        <td class="num">${fmtMoneda(prestamo.saldo)}</td>
        <td>
          ${badge(prestamo.estado_calculado)}
          ${prestamo.cuotas_vencidas ? `<div class="texto-tenue" style="font-size:11.5px">${prestamo.cuotas_vencidas} vencida(s)</div>` : ''}
        </td>
        <td>
          <div class="acciones-fila">
            <a class="btn btn-sm btn-secundario" href="#/prestamos/${prestamo.id}">Ver</a>
            <button class="btn btn-sm btn-fantasma" data-accion="editar-prestamo" data-id="${prestamo.id}">Editar</button>
            <button class="btn btn-sm btn-fantasma" data-accion="eliminar-prestamo" data-id="${prestamo.id}">Eliminar</button>
          </div>
        </td>
      </tr>`
    )
    .join('');
}

/* ============================================================
   Vista: detalle de préstamo
   ============================================================ */

function filaTablaPago(prestamo, fila) {
  const pago = fila.pago;
  const registro = pago
    ? `${fmtFecha(pago.fecha)} · ${fmtMoneda(pago.monto)}${pago.metodo ? ` · ${esc(pago.metodo)}` : ''}`
    : '<span class="texto-tenue">—</span>';

  const accion = pago
    ? `<button class="btn btn-sm btn-fantasma" data-accion="eliminar-pago" data-id="${pago.id}" data-prestamo="${prestamo.id}">Quitar</button>`
    : `<button class="btn btn-sm btn-secundario" data-accion="registrar-pago" data-prestamo="${prestamo.id}" data-cuota="${fila.numero}">Pagar</button>`;

  return `<tr>
    <td>${fila.numero}</td>
    <td>${fmtFecha(fila.fecha)}</td>
    <td class="num">${fmtMoneda(fila.cuota)}</td>
    <td class="num">${fmtMoneda(fila.interes)}</td>
    <td class="num">${fmtMoneda(fila.capital)}</td>
    <td class="num">${fmtMoneda(fila.saldo)}</td>
    <td>${badge(fila.estado)}</td>
    <td>${registro}</td>
    <td class="no-print"><div class="acciones-fila">${accion}</div></td>
  </tr>`;
}

async function vistaPrestamo(id) {
  const prestamo = await api(`/api/prestamos/${id}`);
  const porcentaje = prestamo.total_pagar > 0
    ? Math.min(100, (prestamo.pagado / prestamo.total_pagar) * 100)
    : 0;

  const accionesPago = prestamo.proxima_cuota
    ? `<button class="btn btn-primario" data-accion="registrar-pago" data-prestamo="${prestamo.id}" data-cuota="${prestamo.proxima_cuota.numero}">Registrar pago</button>`
    : '';

  $('#vista').innerHTML = `
    <div class="migas"><a href="#/prestamos">Préstamos</a> / #${prestamo.id}</div>

    <div class="ficha">
      <div class="encabezado-impresion">
        <div>
          <h1>${esc(estado.config.negocio)}</h1>
          <p>Detalle de préstamo #${prestamo.id} · ${esc(prestamo.cliente_nombre)}</p>
        </div>
        <div><p>Emitido: ${fmtFecha(hoyISO())}</p></div>
      </div>

      <div class="ficha-cabecera">
        <div>
          <div class="ficha-titulo">
            ${esc(prestamo.vehiculo)}
            ${prestamo.placa ? `<span class="texto-tenue" style="font-size:14px; font-weight:400">· ${esc(prestamo.placa)}</span>` : ''}
          </div>
          <div class="ficha-meta">
            <a href="#/clientes/${prestamo.cliente_id}">${esc(prestamo.cliente_nombre)}</a>
            ${prestamo.cliente_cedula ? `<span>· ${esc(prestamo.cliente_cedula)}</span>` : ''}
            ${prestamo.cliente_telefono ? `<span>· ${esc(prestamo.cliente_telefono)}</span>` : ''}
            ${badge(prestamo.estado_calculado)}
          </div>
        </div>
        <div class="acciones-cabecera no-print">
          ${accionesPago}
          <button class="btn btn-secundario" data-accion="editar-prestamo" data-id="${prestamo.id}">Editar</button>
          <button class="btn btn-secundario" data-accion="imprimir">Imprimir</button>
          <a class="btn btn-secundario" href="/api/export/prestamos/${prestamo.id}/pagos.csv" download>CSV</a>
          <button class="btn btn-fantasma" data-accion="eliminar-prestamo" data-id="${prestamo.id}">Eliminar</button>
        </div>
      </div>

      <div class="resumen-cifras">
        ${cifra('Monto financiado', fmtMoneda(prestamo.monto_financiado))}
        ${cifra('Cuota mensual', fmtMoneda(prestamo.cuota))}
        ${cifra('Total a pagar', fmtMoneda(prestamo.total_pagar))}
        ${cifra('Saldo pendiente', fmtMoneda(prestamo.saldo))}
      </div>

      <div style="margin-top:16px">
        <div class="progreso"><div class="progreso-barra" style="width:${porcentaje}%"></div></div>
        <div class="progreso-texto">
          <span>Pagado: <strong>${fmtMoneda(prestamo.pagado)}</strong> (${porcentaje.toFixed(1)}%)</span>
          <span>${prestamo.cuotas_pagadas} de ${prestamo.meses} cuotas · ${prestamo.cuotas_vencidas} vencida(s)</span>
        </div>
      </div>
    </div>

    <div class="detalle-grid">
      <div class="detalle-item"><span>Valor del vehículo</span><strong>${fmtMoneda(prestamo.valor_vehiculo)}</strong></div>
      <div class="detalle-item"><span>Precio de venta</span><strong>${fmtMoneda(prestamo.precio)}</strong></div>
      <div class="detalle-item"><span>Avance del cliente</span><strong>${fmtMoneda(prestamo.avance)}</strong></div>
      <div class="detalle-item"><span>Interés anual</span><strong>${fmtTasa(prestamo.tasa_anual)}</strong></div>
      <div class="detalle-item"><span>Plazo</span><strong>${prestamo.meses} meses</strong></div>
      <div class="detalle-item"><span>Fecha de inicio</span><strong>${fmtFecha(prestamo.fecha_inicio)}</strong></div>
      <div class="detalle-item"><span>Total de intereses</span><strong>${fmtMoneda(prestamo.total_intereses)}</strong></div>
      <div class="detalle-item"><span>Próxima cuota</span><strong>${prestamo.proxima_cuota ? `${fmtFecha(prestamo.proxima_cuota.fecha)} · #${prestamo.proxima_cuota.numero}` : '—'}</strong></div>
      <div class="detalle-item"><span>Pagos registrados</span><strong>${fmtNumero(prestamo.cuotas_pagadas)}</strong></div>
    </div>

    ${prestamo.notas ? `<div class="alerta alerta-info" style="margin-bottom:20px"><strong>Notas:</strong> ${esc(prestamo.notas)}</div>` : ''}

    <div class="panel">
      <div class="panel-cabecera">
        <h2>Tabla de pagos</h2>
        <span class="texto-suave">${prestamo.meses} cuotas · interés sobre saldo insoluto</span>
      </div>
      <div class="tabla-envoltura">
        <table class="tabla tabla-compacta">
          <thead>
            <tr>
              <th>#</th><th>Vencimiento</th><th class="num">Cuota</th><th class="num">Interés</th>
              <th class="num">Capital</th><th class="num">Saldo</th><th>Estado</th>
              <th>Pago registrado</th><th class="no-print"></th>
            </tr>
          </thead>
          <tbody>${prestamo.filas.map((fila) => filaTablaPago(prestamo, fila)).join('')}</tbody>
          <tfoot>
            <tr>
              <td colspan="2"><strong>Totales</strong></td>
              <td class="num"><strong>${fmtMoneda(prestamo.total_pagar)}</strong></td>
              <td class="num"><strong>${fmtMoneda(prestamo.total_intereses)}</strong></td>
              <td class="num"><strong>${fmtMoneda(prestamo.monto_financiado)}</strong></td>
              <td></td>
              <td colspan="3"></td>
            </tr>
          </tfoot>
        </table>
      </div>
    </div>
  `;
}

/* ============================================================
   Vista: reportes
   ============================================================ */

function prestamoReporte(prestamo) {
  const filas = prestamo.filas
    .map(
      (fila) => `<tr>
        <td>${fila.numero}</td>
        <td>${fmtFecha(fila.fecha)}</td>
        <td class="num">${fmtMoneda(fila.cuota)}</td>
        <td class="num">${fmtMoneda(fila.interes)}</td>
        <td class="num">${fmtMoneda(fila.capital)}</td>
        <td class="num">${fmtMoneda(fila.saldo)}</td>
        <td>${badge(fila.estado)}</td>
        <td>${fila.pago ? `${fmtFecha(fila.pago.fecha)} · ${fmtMoneda(fila.pago.monto)}` : '—'}</td>
      </tr>`
    )
    .join('');

  return `<div class="reporte-prestamo">
    <div class="reporte-prestamo-cab">
      <div>
        <div class="titulo">${esc(prestamo.vehiculo)} ${prestamo.placa ? `· ${esc(prestamo.placa)}` : ''}</div>
        <div class="sub">
          Préstamo #${prestamo.id} · ${prestamo.meses} meses · ${fmtTasa(prestamo.tasa_anual)} anual ·
          inicio ${fmtFecha(prestamo.fecha_inicio)} · ${badge(prestamo.estado_calculado)}
        </div>
      </div>
      <div class="reporte-cifras">
        <span>Financiado <b>${fmtMoneda(prestamo.monto_financiado)}</b></span>
        <span>Cuota <b>${fmtMoneda(prestamo.cuota)}</b></span>
        <span>Total <b>${fmtMoneda(prestamo.total_pagar)}</b></span>
        <span>Pagado <b>${fmtMoneda(prestamo.pagado)}</b></span>
        <span>Saldo <b>${fmtMoneda(prestamo.saldo)}</b></span>
      </div>
    </div>
    <div class="tabla-envoltura">
      <table class="tabla tabla-compacta">
        <thead>
          <tr>
            <th>#</th><th>Vencimiento</th><th class="num">Cuota</th><th class="num">Interés</th>
            <th class="num">Capital</th><th class="num">Saldo</th><th>Estado</th><th>Pago</th>
          </tr>
        </thead>
        <tbody>${filas}</tbody>
        <tfoot>
          <tr>
            <td colspan="2"><strong>Totales</strong></td>
            <td class="num"><strong>${fmtMoneda(prestamo.total_pagar)}</strong></td>
            <td class="num"><strong>${fmtMoneda(prestamo.total_intereses)}</strong></td>
            <td class="num"><strong>${fmtMoneda(prestamo.monto_financiado)}</strong></td>
            <td colspan="3"></td>
          </tr>
        </tfoot>
      </table>
    </div>
  </div>`;
}

function grupoReporte(grupo) {
  const cliente = grupo.cliente;
  const contacto = [cliente.cedula, cliente.telefono, cliente.email]
    .filter(Boolean)
    .map((valor) => esc(valor))
    .join(' · ');

  const contenido = grupo.prestamos.length
    ? grupo.prestamos.map(prestamoReporte).join('')
    : '<p class="texto-suave" style="padding:0 4px 8px">Este cliente no tiene préstamos registrados.</p>';

  return `<section class="reporte-grupo">
    <div class="reporte-cliente">
      <div>
        <h2>${esc(cliente.nombre)}</h2>
        <div class="meta">${contacto || 'Sin datos de contacto'}</div>
      </div>
      <div class="reporte-totales">
        <span>Financiado <b>${fmtMoneda(grupo.totales.financiado)}</b></span>
        <span>Intereses <b>${fmtMoneda(grupo.totales.intereses)}</b></span>
        <span>Pagado <b>${fmtMoneda(grupo.totales.pagado)}</b></span>
        <span>Saldo <b>${fmtMoneda(grupo.totales.saldo)}</b></span>
      </div>
    </div>
    ${contenido}
  </section>`;
}

async function vistaReportes() {
  const consulta = estado.filtroReporte ? `?cliente_id=${encodeURIComponent(estado.filtroReporte)}` : '';
  const [clientes, datos] = await Promise.all([
    api('/api/clientes'),
    api(`/api/reportes${consulta}`),
  ]);

  const opciones = [
    '<option value="">Todos los clientes</option>',
    ...clientes.map(
      (cliente) => `<option value="${cliente.id}" ${
        String(cliente.id) === String(estado.filtroReporte) ? 'selected' : ''
      }>${esc(cliente.nombre)}</option>`
    ),
  ].join('');

  const contenido = datos.grupos.length
    ? datos.grupos.map(grupoReporte).join('')
    : `<div class="vacio">
        <h3>Sin préstamos para mostrar</h3>
        <p>Registra clientes y préstamos para generar este reporte.</p>
        <button class="btn btn-primario" data-accion="nuevo-prestamo">+ Nuevo préstamo</button>
      </div>`;

  $('#vista').innerHTML = `
    <div class="cabecera-vista">
      <div>
        <h1>Reportes</h1>
        <p class="subtitulo">Préstamos por cliente con tabla de pagos mensuales y saldos</p>
      </div>
      <div class="acciones-cabecera no-print">
        <button class="btn btn-secundario" data-accion="imprimir">Imprimir / PDF</button>
        <a class="btn btn-secundario" href="/api/export/prestamos.csv" download>Exportar préstamos</a>
      </div>
    </div>

    <div class="filtros-reporte no-print">
      <div class="campo">
        <label>Cliente</label>
        <select id="filtro-reporte">${opciones}</select>
      </div>
    </div>

    <div class="encabezado-impresion">
      <div>
        <h1>${esc(estado.config.negocio)}</h1>
        <p>Reporte de préstamos por cliente · tabla de pagos y saldos</p>
      </div>
      <div><p>Generado: ${fmtFecha(hoyISO())}</p></div>
    </div>

    <div class="totales-reporte">
      ${tarjeta('Clientes', fmtNumero(datos.totales.clientes), 'en el reporte')}
      ${tarjeta('Préstamos', fmtNumero(datos.totales.prestamos), 'registrados', 'info')}
      ${tarjeta('Financiado', fmtMoneda(datos.totales.financiado), 'capital')}
      ${tarjeta('Pagado', fmtMoneda(datos.totales.pagado), 'recibido', 'info')}
      ${tarjeta('Saldo', fmtMoneda(datos.totales.saldo), 'por cobrar', 'advertencia')}
    </div>

    ${contenido}
  `;

  $('#filtro-reporte').addEventListener('change', (evento) => {
    estado.filtroReporte = evento.target.value;
    vistaReportes();
  });
}

/* ============================================================
   Modales
   ============================================================ */

function abrirModal(titulo, html, { ancho = '' } = {}) {
  const raiz = $('#modal-raiz');
  raiz.innerHTML = `
    <div class="modal-fondo">
      <div class="modal ${ancho}" role="dialog" aria-modal="true">
        <header class="modal-cabecera">
          <h2>${esc(titulo)}</h2>
          <button class="btn-icono" type="button" data-cerrar aria-label="Cerrar">✕</button>
        </header>
        <div class="modal-cuerpo">${html}</div>
      </div>
    </div>
  `;
  raiz.classList.add('abierto');

  const fondo = $('.modal-fondo', raiz);
  fondo.addEventListener('mousedown', (evento) => {
    if (evento.target === fondo) cerrarModal();
  });

  $$('[data-cerrar], [data-cerrar-modal]', raiz).forEach((boton) => {
    boton.addEventListener('click', cerrarModal);
  });

  document.addEventListener('keydown', alPresionarEscape);
  setTimeout(() => {
    const primero = raiz.querySelector('input:not([type="hidden"]), select, textarea');
    if (primero) primero.focus();
  }, 40);

  return raiz;
}

function alPresionarEscape(evento) {
  if (evento.key === 'Escape') cerrarModal();
}

function cerrarModal() {
  const raiz = $('#modal-raiz');
  if (!raiz.classList.contains('abierto')) return;
  raiz.classList.remove('abierto');
  raiz.innerHTML = '';
  document.removeEventListener('keydown', alPresionarEscape);

  const alCerrar = estado.alCerrarModal;
  estado.alCerrarModal = null;
  if (alCerrar) alCerrar();
}

function confirmar(mensaje, { titulo = 'Confirmar', boton = 'Sí, continuar', peligro = true } = {}) {
  return new Promise((resolver) => {
    let resuelto = false;
    const terminar = (valor) => {
      if (resuelto) return;
      resuelto = true;
      resolver(valor);
    };

    const raiz = abrirModal(
      titulo,
      `<p class="confirmar-texto">${mensaje}</p>
       <div class="modal-acciones">
         <button class="btn btn-secundario" type="button" data-resp="no">Cancelar</button>
         <button class="btn ${peligro ? 'btn-peligro' : 'btn-primario'}" type="button" data-resp="si">${esc(boton)}</button>
       </div>`,
      { ancho: 'modal-angosto' }
    );

    estado.alCerrarModal = () => terminar(false);

    $$('[data-resp]', raiz).forEach((botonRespuesta) => {
      botonRespuesta.addEventListener('click', () => {
        estado.alCerrarModal = null;
        cerrarModal();
        terminar(botonRespuesta.dataset.resp === 'si');
      });
    });
  });
}

function toast(mensaje, tipo = 'exito') {
  const contenedor = $('#toasts');
  const elemento = document.createElement('div');
  elemento.className = `toast toast-${tipo}`;
  elemento.textContent = mensaje;
  contenedor.appendChild(elemento);

  setTimeout(() => {
    elemento.classList.add('saliendo');
    setTimeout(() => elemento.remove(), 300);
  }, 3400);
}

/* ============================================================
   Modal: cliente
   ============================================================ */

function modalCliente(cliente = null) {
  const datos = cliente || {};
  const raiz = abrirModal(
    cliente ? 'Editar cliente' : 'Nuevo cliente',
    `<form id="form-cliente" class="form-grid" novalidate>
      <div class="campo campo-ancho">
        <label>Nombre completo <span class="req">*</span></label>
        <input name="nombre" maxlength="120" required value="${esc(datos.nombre || '')}" placeholder="Ej. Juan Pérez">
      </div>
      <div class="campo">
        <label>Cédula</label>
        <input name="cedula" value="${esc(datos.cedula || '')}" placeholder="000-0000000-0">
      </div>
      <div class="campo">
        <label>Teléfono</label>
        <input name="telefono" value="${esc(datos.telefono || '')}" placeholder="809-000-0000">
      </div>
      <div class="campo">
        <label>Correo</label>
        <input name="email" type="email" value="${esc(datos.email || '')}" placeholder="cliente@correo.com">
      </div>
      <div class="campo">
        <label>Dirección</label>
        <input name="direccion" value="${esc(datos.direccion || '')}" placeholder="Calle, sector, ciudad">
      </div>
      <div class="campo campo-ancho">
        <label>Notas</label>
        <textarea name="notas" placeholder="Información adicional del cliente">${esc(datos.notas || '')}</textarea>
      </div>
      <div class="form-error" id="error-cliente"></div>
      <div class="modal-acciones campo-ancho">
        <button type="button" class="btn btn-secundario" data-cerrar-modal>Cancelar</button>
        <button type="submit" class="btn btn-primario">${cliente ? 'Guardar cambios' : 'Guardar cliente'}</button>
      </div>
    </form>`
  );

  const formulario = $('#form-cliente', raiz);
  formulario.addEventListener('submit', async (evento) => {
    evento.preventDefault();
    const boton = formulario.querySelector('button[type="submit"]');
    const error = $('#error-cliente', raiz);
    const cuerpo = Object.fromEntries(new FormData(formulario).entries());

    error.classList.remove('visible');
    boton.disabled = true;
    boton.textContent = 'Guardando…';

    try {
      if (cliente) await api(`/api/clientes/${cliente.id}`, { method: 'PUT', body: cuerpo });
      else await api('/api/clientes', { method: 'POST', body: cuerpo });

      cerrarModal();
      toast(cliente ? 'Cliente actualizado correctamente.' : 'Cliente registrado correctamente.');
      estado.clientes = null;
      await enrutar();
    } catch (fallo) {
      error.textContent = fallo.message;
      error.classList.add('visible');
      boton.disabled = false;
      boton.textContent = cliente ? 'Guardar cambios' : 'Guardar cliente';
    }
  });
}

/* ============================================================
   Modal: préstamo
   ============================================================ */

function calcularVista(precio, avance, meses, tasa) {
  const financiado = Math.round((precio - avance) * 100) / 100;
  const interesMensual = tasa / 100 / 12;

  let cuota = interesMensual === 0
    ? financiado / meses
    : (financiado * interesMensual) / (1 - Math.pow(1 + interesMensual, -meses));
  cuota = Math.round(cuota * 100) / 100;

  let saldo = financiado;
  let intereses = 0;

  for (let numero = 1; numero <= meses; numero += 1) {
    const interes = Math.round(saldo * interesMensual * 100) / 100;
    intereses += interes;
    const capital = numero === meses ? saldo : Math.round((cuota - interes) * 100) / 100;
    saldo = Math.round((saldo - capital) * 100) / 100;
  }

  intereses = Math.round(intereses * 100) / 100;
  return {
    financiado,
    cuota,
    intereses,
    total: Math.round((financiado + intereses) * 100) / 100,
  };
}

async function modalPrestamo(prestamo = null, clienteId = null) {
  if (!estado.clientes) estado.clientes = await api('/api/clientes');
  const clientes = estado.clientes;

  if (!clientes.length) {
    const crear = await confirmar(
      'Todavía no hay clientes registrados. Debes crear un cliente antes de registrar un préstamo.',
      { titulo: 'Sin clientes', boton: 'Crear cliente', peligro: false }
    );
    if (crear) modalCliente();
    return;
  }

  const datos = prestamo || {};
  const bloqueado = Boolean(prestamo && prestamo.pagos && prestamo.pagos.length > 0);
  const clienteSeleccionado = datos.cliente_id || clienteId || clientes[0].id;

  const opciones = clientes
    .map(
      (cliente) => `<option value="${cliente.id}" ${
        String(cliente.id) === String(clienteSeleccionado) ? 'selected' : ''
      }>${esc(cliente.nombre)}${cliente.cedula ? ` — ${esc(cliente.cedula)}` : ''}</option>`
    )
    .join('');

  const valores = {
    vehiculo: datos.vehiculo || '',
    placa: datos.placa || '',
    valor_vehiculo: datos.valor_vehiculo != null ? datos.valor_vehiculo : '',
    precio: datos.precio != null ? datos.precio : '',
    avance: datos.avance != null ? datos.avance : 0,
    meses: datos.meses != null ? datos.meses : 60,
    tasa_anual: datos.tasa_anual != null ? datos.tasa_anual : 18,
    fecha_inicio: datos.fecha_inicio || hoyISO(),
    notas: datos.notas || '',
  };

  const raiz = abrirModal(
    prestamo ? `Editar préstamo #${prestamo.id}` : 'Nuevo préstamo',
    `<form id="form-prestamo" class="form-grid" novalidate>
      <div class="campo campo-ancho">
        <label>Cliente <span class="req">*</span></label>
        <select name="cliente_id" ${bloqueado ? 'disabled' : ''}>${opciones}</select>
        ${bloqueado ? `<input type="hidden" name="cliente_id" value="${clienteSeleccionado}">` : ''}
      </div>

      <div class="campo">
        <label>Vehículo <span class="req">*</span></label>
        <input name="vehiculo" required value="${esc(valores.vehiculo)}" placeholder="Ej. Toyota Corolla 2021">
      </div>
      <div class="campo">
        <label>Placa</label>
        <input name="placa" value="${esc(valores.placa)}" placeholder="A123456">
      </div>

      <div class="form-seccion">Condiciones del préstamo</div>
      ${
        bloqueado
          ? '<div class="alerta alerta-aviso campo-ancho">Este préstamo ya tiene pagos registrados. Las condiciones financieras están bloqueadas; solo puedes editar el vehículo y las notas.</div>'
          : ''
      }

      <div class="campo">
        <label>Valor del vehículo <span class="req">*</span></label>
        <input name="valor_vehiculo" type="number" min="0" step="0.01" required value="${valores.valor_vehiculo}" ${bloqueado ? 'readonly' : ''}>
      </div>
      <div class="campo">
        <label>Precio de venta <span class="req">*</span></label>
        <input name="precio" type="number" min="0" step="0.01" required value="${valores.precio}" ${bloqueado ? 'readonly' : ''}>
      </div>
      <div class="campo">
        <label>Avance del cliente</label>
        <input name="avance" type="number" min="0" step="0.01" value="${valores.avance}" ${bloqueado ? 'readonly' : ''}>
        <span class="ayuda">Monto que paga el cliente de inicial.</span>
      </div>
      <div class="campo">
        <label>Meses a pagar <span class="req">*</span></label>
        <input name="meses" type="number" min="1" max="360" step="1" required value="${valores.meses}" ${bloqueado ? 'readonly' : ''}>
      </div>
      <div class="campo">
        <label>Interés anual (%)</label>
        <input name="tasa_anual" type="number" min="0" max="200" step="0.01" value="${valores.tasa_anual}" ${bloqueado ? 'readonly' : ''}>
      </div>
      <div class="campo">
        <label>Fecha de inicio</label>
        <input name="fecha_inicio" type="date" value="${valores.fecha_inicio}" ${bloqueado ? 'readonly' : ''}>
      </div>

      <div class="campo campo-ancho" id="preview-prestamo"></div>

      <div class="campo campo-ancho">
        <label>Notas</label>
        <textarea name="notas" placeholder="Condiciones especiales, referencias, etc.">${esc(valores.notas)}</textarea>
      </div>

      <div class="form-error" id="error-prestamo"></div>
      <div class="modal-acciones campo-ancho">
        <button type="button" class="btn btn-secundario" data-cerrar-modal>Cancelar</button>
        <button type="submit" class="btn btn-primario">${prestamo ? 'Guardar cambios' : 'Crear préstamo'}</button>
      </div>
    </form>`
  );

  const formulario = $('#form-prestamo', raiz);

  const actualizarVistaPrevia = () => {
    const contenedor = $('#preview-prestamo', raiz);
    const cuerpo = new FormData(formulario);
    const precio = Number(cuerpo.get('precio') || 0);
    const avance = Number(cuerpo.get('avance') || 0);
    const meses = Math.trunc(Number(cuerpo.get('meses') || 0));
    const tasa = Number(cuerpo.get('tasa_anual') || 0);

    if (!(precio > 0) || !(meses > 0) || avance < 0 || avance >= precio) {
      contenedor.innerHTML = '<div class="ayuda">Completa precio, avance y meses para ver la cuota estimada.</div>';
      return;
    }

    const calculo = calcularVista(precio, avance, meses, tasa);
    contenedor.innerHTML = `<div class="resumen-cifras">
      ${cifra('Monto financiado', fmtMoneda(calculo.financiado))}
      ${cifra('Cuota mensual', fmtMoneda(calculo.cuota))}
      ${cifra('Total intereses', fmtMoneda(calculo.intereses))}
      ${cifra('Total a pagar', fmtMoneda(calculo.total))}
    </div>`;
  };

  formulario.addEventListener('input', actualizarVistaPrevia);
  actualizarVistaPrevia();

  formulario.addEventListener('submit', async (evento) => {
    evento.preventDefault();
    const boton = formulario.querySelector('button[type="submit"]');
    const error = $('#error-prestamo', raiz);
    const cuerpo = Object.fromEntries(new FormData(formulario).entries());

    error.classList.remove('visible');
    boton.disabled = true;
    boton.textContent = 'Guardando…';

    try {
      let guardado;
      if (prestamo) guardado = await api(`/api/prestamos/${prestamo.id}`, { method: 'PUT', body: cuerpo });
      else guardado = await api('/api/prestamos', { method: 'POST', body: cuerpo });

      cerrarModal();
      toast(prestamo ? 'Préstamo actualizado correctamente.' : 'Préstamo creado correctamente.');
      estado.clientes = null;

      if (prestamo) await enrutar();
      else location.hash = `#/prestamos/${guardado.id}`;
    } catch (fallo) {
      error.textContent = fallo.message;
      error.classList.add('visible');
      boton.disabled = false;
      boton.textContent = prestamo ? 'Guardar cambios' : 'Crear préstamo';
    }
  });
}

/* ============================================================
   Modal: pago
   ============================================================ */

async function modalPago(prestamoId, numeroCuota) {
  const prestamo = await api(`/api/prestamos/${prestamoId}`);
  const fila = prestamo.filas.find((item) => item.numero === Number(numeroCuota));

  if (!fila) {
    toast('No se encontró la cuota seleccionada.', 'error');
    return;
  }
  if (fila.pago) {
    toast('Esa cuota ya tiene un pago registrado.', 'error');
    return;
  }

  const raiz = abrirModal(
    'Registrar pago',
    `<form id="form-pago" class="form-grid" novalidate>
      <div class="resumen-pago campo-ancho">
        <strong>${esc(prestamo.cliente_nombre)}</strong> · ${esc(prestamo.vehiculo)}<br>
        Cuota #${fila.numero} · vence ${fmtFecha(fila.fecha)} · monto programado ${fmtMoneda(fila.cuota)}
      </div>

      <div class="campo">
        <label>Fecha de pago</label>
        <input name="fecha" type="date" value="${hoyISO()}" required>
      </div>
      <div class="campo">
        <label>Monto recibido</label>
        <input name="monto" type="number" min="0.01" step="0.01" value="${fila.cuota}" required>
      </div>
      <div class="campo">
        <label>Método</label>
        <select name="metodo">
          <option>Efectivo</option>
          <option>Transferencia</option>
          <option>Cheque</option>
          <option>Tarjeta</option>
          <option>Otro</option>
        </select>
      </div>
      <div class="campo">
        <label>Nota</label>
        <input name="nota" placeholder="Opcional">
      </div>

      <div class="form-error" id="error-pago"></div>
      <div class="modal-acciones campo-ancho">
        <button type="button" class="btn btn-secundario" data-cerrar-modal>Cancelar</button>
        <button type="submit" class="btn btn-primario">Registrar pago</button>
      </div>
    </form>`
  );

  const formulario = $('#form-pago', raiz);
  formulario.addEventListener('submit', async (evento) => {
    evento.preventDefault();
    const boton = formulario.querySelector('button[type="submit"]');
    const error = $('#error-pago', raiz);
    const cuerpo = Object.fromEntries(new FormData(formulario).entries());
    cuerpo.numero_cuota = fila.numero;

    error.classList.remove('visible');
    boton.disabled = true;
    boton.textContent = 'Registrando…';

    try {
      await api(`/api/prestamos/${prestamo.id}/pagos`, { method: 'POST', body: cuerpo });
      cerrarModal();
      toast('Pago registrado correctamente.');
      await enrutar();
    } catch (fallo) {
      error.textContent = fallo.message;
      error.classList.add('visible');
      boton.disabled = false;
      boton.textContent = 'Registrar pago';
    }
  });
}

/* ============================================================
   Acciones globales
   ============================================================ */

document.addEventListener('click', async (evento) => {
  const objetivo = evento.target.closest('[data-accion]');
  if (!objetivo) return;

  const accion = objetivo.dataset.accion;
  const id = Number(objetivo.dataset.id);

  try {
    if (accion === 'nuevo-cliente') {
      return modalCliente();
    }

    if (accion === 'editar-cliente') {
      const cliente = await api(`/api/clientes/${id}`);
      return modalCliente(cliente);
    }

    if (accion === 'eliminar-cliente') {
      const cliente = await api(`/api/clientes/${id}`);
      const confirmado = await confirmar(
        `¿Eliminar a <strong>${esc(cliente.nombre)}</strong>? Esta acción no se puede deshacer.`,
        { titulo: 'Eliminar cliente', boton: 'Eliminar cliente' }
      );
      if (!confirmado) return;

      await api(`/api/clientes/${id}`, { method: 'DELETE' });
      toast('Cliente eliminado correctamente.');
      estado.clientes = null;

      if (rutaActual().startsWith('/clientes/')) location.hash = '#/clientes';
      else await enrutar();
      return;
    }

    if (accion === 'nuevo-prestamo') {
      const clienteId = objetivo.dataset.cliente ? Number(objetivo.dataset.cliente) : null;
      return modalPrestamo(null, clienteId);
    }

    if (accion === 'editar-prestamo') {
      const prestamo = await api(`/api/prestamos/${id}`);
      return modalPrestamo(prestamo);
    }

    if (accion === 'eliminar-prestamo') {
      const prestamo = await api(`/api/prestamos/${id}`);
      const confirmado = await confirmar(
        `¿Eliminar el préstamo <strong>#${prestamo.id}</strong> de ${esc(prestamo.cliente_nombre)}
         (${esc(prestamo.vehiculo)})? También se eliminarán sus pagos registrados.`,
        { titulo: 'Eliminar préstamo', boton: 'Eliminar préstamo' }
      );
      if (!confirmado) return;

      await api(`/api/prestamos/${id}`, { method: 'DELETE' });
      toast('Préstamo eliminado correctamente.');

      if (rutaActual() === '/prestamos') await enrutar();
      else location.hash = '#/prestamos';
      return;
    }

    if (accion === 'registrar-pago') {
      return modalPago(Number(objetivo.dataset.prestamo), Number(objetivo.dataset.cuota));
    }

    if (accion === 'eliminar-pago') {
      const confirmado = await confirmar(
        '¿Quitar el pago registrado de esta cuota? La cuota volverá a quedar pendiente.',
        { titulo: 'Quitar pago', boton: 'Quitar pago' }
      );
      if (!confirmado) return;

      await api(`/api/pagos/${id}`, { method: 'DELETE' });
      toast('Pago eliminado. La cuota vuelve a estar pendiente.');
      await enrutar();
      return;
    }

    if (accion === 'imprimir') {
      window.print();
    }
  } catch (error) {
    toast(error.message, 'error');
  }
});

/* ============================================================
   Inicio
   ============================================================ */

async function iniciar() {
  try {
    const configuracion = await api('/api/config');
    estado.config = { ...estado.config, ...configuracion };
  } catch {
    // Si el servidor no responde, enrutar() mostrará el error correspondiente.
  }

  document.title = `${estado.config.negocio} · Préstamos de vehículos`;
  window.addEventListener('hashchange', enrutar);
  await enrutar();
}

iniciar();
