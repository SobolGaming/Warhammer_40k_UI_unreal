#Requires -Version 7.0
# Fail before reading an old receipt or contacting a host. Historical sessions cannot be upgraded.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Prepare', 'Verify', 'Native')][string]$Mode,
    [Parameter(Mandatory)][string]$ReceiptPath,
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8'
)
throw 'The Core 49.3.0 delayed spectator check is retired. Use Test-DelayedSpectatorLive494.ps1 with a fresh 49.4.0 receipt.'
