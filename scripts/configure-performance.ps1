[CmdletBinding()]
param([Parameter(ValueFromRemainingArguments = $true)][object[]]$Arguments)
$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "../snapx/scripts/configure-msvc-perf.ps1") @Arguments
exit $LASTEXITCODE
