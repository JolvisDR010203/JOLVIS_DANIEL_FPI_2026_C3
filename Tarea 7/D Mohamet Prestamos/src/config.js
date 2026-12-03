'use strict';

module.exports = {
  puerto: Number(process.env.PORT) || 3000,
  moneda: process.env.MONEDA || 'DOP',
  locale: process.env.LOCALE || 'es-DO',
  nombreNegocio: process.env.NEGOCIO || 'D Mohamet Prestamos',
};
