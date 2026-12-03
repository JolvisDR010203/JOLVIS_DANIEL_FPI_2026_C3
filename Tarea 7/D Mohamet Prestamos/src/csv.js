'use strict';

function celda(valor) {
  const texto = valor == null ? '' : String(valor);
  return `"${texto.replace(/"/g, '""')}"`;
}

/**
 * Genera CSV con BOM y separador ";" para que Excel en español
 * abra las columnas correctamente.
 */
function generarCSV(filas) {
  const contenido = filas.map((fila) => fila.map(celda).join(';')).join('\r\n');
  return `\uFEFF${contenido}\r\n`;
}

module.exports = { generarCSV };
