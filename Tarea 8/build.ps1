#requires -Version 5.1
<#
.SYNOPSIS
    Compila SISTEMA DE GESTION DE BIBLIOTECA v1.0 y, opcionalmente, sus pruebas.

.EXAMPLE
    .\build.ps1
    .\build.ps1 -Test
    .\build.ps1 -Test -Sanitize
    .\build.ps1 -Clean
#>
[CmdletBinding()]
param(
    [ValidateSet('auto', 'gcc', 'clang', 'cl')]
    [string]$Compiler = 'auto',

    [switch]$Test,
    [switch]$Sanitize,
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot

# --------------------------------------------------------------------------
# Utilidades
# --------------------------------------------------------------------------

function Find-Tool {
    param([string[]]$Nombres)

    foreach ($nombre in $Nombres) {
        $cmd = Get-Command $nombre -CommandType Application -ErrorAction SilentlyContinue |
               Select-Object -First 1
        if ($null -ne $cmd) {
            return $cmd.Source
        }
    }
    return $null
}

$fallbacksGcc = @(
    (Join-Path $env:ProgramFiles 'LLVM\bin\gcc.exe'),
    'C:\Program Files (x86)\CodeBlocks\MinGW\bin\gcc.exe',
    'C:\msys64\mingw64\bin\gcc.exe',
    'C:\msys64\ucrt64\bin\gcc.exe',
    'C:\mingw64\bin\gcc.exe'
)

$cc = $null
$kind = $null

switch ($Compiler) {
    'gcc'   { $cc = Find-Tool @('gcc');   $kind = 'gcc' }
    'clang' { $cc = Find-Tool @('clang'); $kind = 'clang' }
    'cl'    { $cc = Find-Tool @('cl');    $kind = 'cl' }
    default {
        $cc = Find-Tool @('gcc')
        if ($cc) {
            $kind = 'gcc'
        } else {
            $cc = Find-Tool @('clang')
            if ($cc) {
                $kind = 'clang'
            } else {
                $cc = Find-Tool @('cl')
                if ($cc) { $kind = 'cl' }
            }
        }
    }
}

if (-not $cc) {
    foreach ($candidato in $fallbacksGcc) {
        if (Test-Path -LiteralPath $candidato) {
            $cc = $candidato
            $kind = 'gcc'
            break
        }
    }
}

if (-not $cc) {
    throw @'
No se encontro un compilador de C.
Instala GCC (MinGW-w64), Clang o Visual Studio Build Tools, o ejecuta:
    .\build.ps1 -Compiler gcc
con el compilador en PATH. Tambien puedes definir la variable CC con la ruta.
'@
}

if (-not $kind) {
    $nombre = [System.IO.Path]::GetFileNameWithoutExtension($cc)
    if ($nombre -match '^cl$') {
        $kind = 'cl'
    } elseif ($nombre -match 'clang') {
        $kind = 'clang'
    } else {
        $kind = 'gcc'
    }
}

$binDir  = Join-Path $PSScriptRoot 'build'
$objDir  = Join-Path $binDir 'obj'
$testDir = Join-Path $binDir 'tests'

if ($Clean) {
    if (Test-Path -LiteralPath $binDir) {
        Remove-Item -LiteralPath $binDir -Recurse -Force
        Write-Host "Limpiado: $binDir"
    }
}

New-Item -ItemType Directory -Force -Path $objDir, $testDir | Out-Null

Write-Host "Compilador: $kind -> $cc" -ForegroundColor Cyan

# --------------------------------------------------------------------------
# Compilacion
# --------------------------------------------------------------------------

function Invoke-Compile {
    param(
        [Parameter(Mandatory = $true)][string]$ExePath,
        [Parameter(Mandatory = $true)][string[]]$Sources,
        [string[]]$Extra = @()
    )

    if ($kind -eq 'cl') {
        $clArgs = @(
            '/nologo', '/std:c11', '/W4', '/D_CRT_SECURE_NO_WARNINGS', '/utf-8',
            '/Iinclude', ('/Fo' + $objDir + '\'), ('/Fe' + $ExePath)
        ) + $Sources + $Extra
    } else {
        $clArgs = @(
            '-std=c11', '-Wall', '-Wextra', '-Wpedantic', '-O2', '-g', '-Iinclude'
        ) + $Extra + @('-o', $ExePath) + $Sources
    }

    Write-Host ("> " + $cc + " " + ($clArgs -join ' ')) -ForegroundColor DarkGray
    & $cc @clArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Fallo la compilacion de $ExePath"
    }
}

$gccFlags = @()
if ($Sanitize -and $kind -ne 'cl') {
    $gccFlags += @('-fsanitize=address,undefined', '-fno-omit-frame-pointer')
}

$appSources = @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'src') -Filter '*.c' -File |
               Sort-Object Name |
               ForEach-Object { Join-Path 'src' $_.Name })

$appExe = Join-Path $binDir 'biblioteca.exe'
Invoke-Compile -ExePath $appExe -Sources $appSources -Extra $gccFlags
Write-Host "OK: $appExe" -ForegroundColor Green

# --------------------------------------------------------------------------
# Pruebas
# --------------------------------------------------------------------------

if ($Test) {
    $testsDir = Join-Path $PSScriptRoot 'tests'
    $archivos = @(Get-ChildItem -LiteralPath $testsDir -Filter 'test_*.c' -File |
                  Sort-Object Name)

    if ($archivos.Count -eq 0) {
        throw "No se encontraron pruebas en $testsDir"
    }

    $testLibs = @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'src') -Filter '*.c' -File |
                  Where-Object { $_.Name -ne 'main.c' } |
                  Sort-Object Name |
                  ForEach-Object { Join-Path 'src' $_.Name })

    $fallos = 0

    foreach ($archivo in $archivos) {
        $exe = Join-Path $testDir ($archivo.BaseName + '.exe')
        Write-Host ""
        Write-Host "=== Prueba: $($archivo.Name) ===" -ForegroundColor Cyan

        try {
            Invoke-Compile -ExePath $exe `
                -Sources (@(('tests\' + $archivo.Name)) + $testLibs) `
                -Extra $gccFlags
        } catch {
            Write-Host $_.Exception.Message -ForegroundColor Red
            $fallos++
            continue
        }

        & $exe
        if ($LASTEXITCODE -ne 0) {
            Write-Host "FALLO: $($archivo.Name) devolvio $LASTEXITCODE" -ForegroundColor Red
            $fallos++
        } else {
            Write-Host "OK: $($archivo.Name)" -ForegroundColor Green
        }
    }

    if ($fallos -gt 0) {
        throw "$fallos conjunto(s) de pruebas fallaron"
    }

    Write-Host ""
    Write-Host "Todas las pruebas pasaron." -ForegroundColor Green
}

Write-Host "Compilacion completada." -ForegroundColor Green
exit 0
