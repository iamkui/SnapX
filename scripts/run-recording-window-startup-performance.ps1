[CmdletBinding()]
param([Parameter(ValueFromRemainingArguments = $true)][object[]]$Arguments)
$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "../snapx/scripts/run-recording-window-startup-perf.ps1") @Arguments
exit $LASTEXITCODE
