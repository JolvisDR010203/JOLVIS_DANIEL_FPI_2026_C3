#requires -Version 5.1
<#
.SYNOPSIS
    Compila y ejecuta toda la suite de pruebas de la biblioteca.
#>
[CmdletBinding()]
param(
    [switch]$Sanitize
)

$ErrorActionPreference = 'Stop'
$build = Join-Path (Split-Path -Parent $PSScriptRoot) 'build.ps1'

& $build -Test -Sanitize:$Sanitize
exit $LASTEXITCODE
