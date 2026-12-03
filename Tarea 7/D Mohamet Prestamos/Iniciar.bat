@echo off
title D Mohamet Prestamos
cd /d "%~dp0"

where node >nul 2>nul
if errorlevel 1 (
  echo.
  echo No se encontro Node.js en este equipo.
  echo Instala Node.js 22.5 o superior desde https://nodejs.org
  echo.
  pause
  exit /b 1
)

start "Servidor D Mohamet Prestamos" cmd /k node server.js
timeout /t 2 >nul
start "" http://localhost:3000
