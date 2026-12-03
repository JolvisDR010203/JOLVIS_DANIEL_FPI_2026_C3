'use strict';

const { DatabaseSync } = require('node:sqlite');
const fs = require('node:fs');
const path = require('node:path');

const dirDatos = path.join(__dirname, '..', 'data');
fs.mkdirSync(dirDatos, { recursive: true });

const db = new DatabaseSync(path.join(dirDatos, 'prestamos.db'));

db.exec('PRAGMA journal_mode = WAL;');
db.exec('PRAGMA foreign_keys = ON;');

db.exec(`
  CREATE TABLE IF NOT EXISTS clientes (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    nombre      TEXT NOT NULL,
    cedula      TEXT,
    telefono    TEXT,
    email       TEXT,
    direccion   TEXT,
    notas       TEXT,
    creado_en   TEXT NOT NULL
  );

  CREATE TABLE IF NOT EXISTS prestamos (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    cliente_id      INTEGER NOT NULL REFERENCES clientes(id),
    vehiculo        TEXT NOT NULL,
    placa           TEXT,
    valor_vehiculo  REAL NOT NULL,
    precio          REAL NOT NULL,
    avance          REAL NOT NULL DEFAULT 0,
    meses           INTEGER NOT NULL,
    tasa_anual      REAL NOT NULL DEFAULT 0,
    fecha_inicio    TEXT NOT NULL,
    estado          TEXT NOT NULL DEFAULT 'activo',
    notas           TEXT,
    creado_en       TEXT NOT NULL
  );

  CREATE TABLE IF NOT EXISTS pagos (
    id             INTEGER PRIMARY KEY AUTOINCREMENT,
    prestamo_id    INTEGER NOT NULL REFERENCES prestamos(id) ON DELETE CASCADE,
    numero_cuota   INTEGER NOT NULL,
    fecha          TEXT NOT NULL,
    monto          REAL NOT NULL,
    metodo         TEXT,
    nota           TEXT,
    creado_en      TEXT NOT NULL,
    UNIQUE (prestamo_id, numero_cuota)
  );

  CREATE INDEX IF NOT EXISTS idx_prestamos_cliente ON prestamos(cliente_id);
  CREATE INDEX IF NOT EXISTS idx_pagos_prestamo ON pagos(prestamo_id);
`);

module.exports = db;
