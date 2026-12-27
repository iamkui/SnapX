[CmdletBinding()]
param([Parameter(ValueFromRemainingArguments = $true)][object[]]$Arguments)
$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "../snapx/scripts/run-toolbar-perf.ps1") @Arguments
exit $LASTEXITCODE
