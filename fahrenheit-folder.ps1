#Requires -Version 7.4
# Bot: Outputs the Fahrenheit folder the scripts and the harness run FFX through: fahrenheit, in the main checkout, so
# worktrees share it.

$ErrorActionPreference = "Stop"

return Join-Path (& (Join-Path $PSScriptRoot "main-checkout.ps1")) "fahrenheit"
