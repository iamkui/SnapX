[CmdletBinding()]
param([Parameter(ValueFromRemainingArguments = $true)][object[]]$Arguments)
$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "../image_viewer/scripts/run-edit-performance-matrix.ps1") @Arguments
exit $LASTEXITCODE
