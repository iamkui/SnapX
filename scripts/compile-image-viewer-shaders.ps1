[CmdletBinding()]
param([Parameter(ValueFromRemainingArguments = $true)][object[]]$Arguments)
$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "../image_viewer/scripts/compile-shaders.ps1") @Arguments
exit $LASTEXITCODE
