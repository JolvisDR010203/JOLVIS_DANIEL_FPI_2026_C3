'use strict';

/** Redondea a dos decimales evitando errores de punto flotante. */
function redondear(valor) {
  return Math.round((Number(valor) + Number.EPSILON) * 100) / 100;
}

/** Fecha ISO (YYYY-MM-DD) sumando meses, ajustando al último día del mes. */
function sumarMeses(fechaISO, meses) {
  const [anio, mes, dia] = fechaISO.split('-').map(Number);
  const totalMeses = anio * 12 + (mes - 1) + meses;
  const nuevoAnio = Math.floor(totalMeses / 12);
  const nuevoMes = totalMeses % 12;
  const ultimoDia = new Date(Date.UTC(nuevoAnio, nuevoMes + 1, 0)).getUTCDate();
  const diaFinal = Math.min(dia, ultimoDia);
  return [
    String(nuevoAnio).padStart(4, '0'),
    String(nuevoMes + 1).padStart(2, '0'),
    String(diaFinal).padStart(2, '0'),
  ].join('-');
}

function fechaValida(fechaISO) {
  if (typeof fechaISO !== 'string' || !/^\d{4}-\d{2}-\d{2}$/.test(fechaISO)) return false;
  const [anio, mes, dia] = fechaISO.split('-').map(Number);
  const d = new Date(Date.UTC(anio, mes - 1, dia));
  return (
    d.getUTCFullYear() === anio &&
    d.getUTCMonth() === mes - 1 &&
    d.getUTCDate() === dia
  );
}

/**
 * Calcula un préstamo con amortización francesa (cuota fija).
 * El interés se aplica sobre el saldo insoluto de cada mes.
 */
function calcularPrestamo({ precio, avance, meses, tasa_anual, fecha_inicio }) {
  const montoFinanciado = redondear(Number(precio) - Number(avance));
  const n = Math.trunc(Number(meses));
  const tasaAnual = Number(tasa_anual);
  const tasaMensual = tasaAnual / 100 / 12;

  let cuota;
  if (tasaMensual === 0) {
    cuota = montoFinanciado / n;
  } else {
    cuota = (montoFinanciado * tasaMensual) / (1 - Math.pow(1 + tasaMensual, -n));
  }
  cuota = redondear(cuota);

  const tabla = [];
  let saldo = montoFinanciado;

  for (let numero = 1; numero <= n; numero += 1) {
    const interes = redondear(saldo * tasaMensual);
    let capital;
    let valorCuota;

    if (numero === n) {
      capital = saldo;
      valorCuota = redondear(capital + interes);
    } else {
      capital = redondear(cuota - interes);
      valorCuota = cuota;
    }

    saldo = redondear(saldo - capital);

    tabla.push({
      numero,
      fecha: sumarMeses(fecha_inicio, numero),
      cuota: valorCuota,
      interes,
      capital,
      saldo,
    });
  }

  const totalIntereses = redondear(tabla.reduce((suma, fila) => suma + fila.interes, 0));
  const totalPagar = redondear(montoFinanciado + totalIntereses);

  return {
    monto_financiado: montoFinanciado,
    tasa_mensual: tasaMensual,
    cuota,
    total_intereses: totalIntereses,
    total_pagar: totalPagar,
    tabla,
  };
}

module.exports = { calcularPrestamo, redondear, sumarMeses, fechaValida };
