#Requires -Version 7.0
# Disposable HTTP audit only. Start one dedicated, separately owned Core 49.4.0
# development host on loopback port 19159 before invoking this script.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if ((Get-Location).Path -ne $root) { throw 'Run from the Unreal client repository root.' }
$probe = @{ Mode = 'Attach'; CoreVersion = '49.4.0'; Endpoint = 'http://127.0.0.1:19159/' }
$players = @('WH_CORE_ADMIN_TOKEN', 'WH_CORE_PLAYER_TOKEN', 'WH_CORE_PLAYER_B_TOKEN', 'WH_LIVE_CORE_TEST_URL')
$names = $players + @('WH_CORE_SPECTATOR_TOKEN', 'WH_CORE_BASE_URL')
$before = @{}
foreach ($name in $names) { $before[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
try {
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
    # Validate the spectator's catalog access in an isolated environment first.
    $watch = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe -DelayedSpectator
    if ($watch.mode -cne 'Attach' -or $watch.status -cne 'ATTACHED_HEALTHY' -or $watch.owned -ne $false -or
        $watch.endpoint -cne $probe.Endpoint -or [string]::IsNullOrWhiteSpace($env:WH_CORE_SPECTATOR_TOKEN)) {
        throw 'Missing or inconsistent spectator catalog probe.'
    }
    foreach ($name in $players) {
        if ($null -ne [Environment]::GetEnvironmentVariable($name, 'Process')) { throw 'Unexpected player state in spectator probe.' }
    }
    # Only this single disposable verifier needs simultaneous access to all
    # principals. No Unreal process launches here. Attach never owns the host.
    $spectator = $env:WH_CORE_SPECTATOR_TOKEN
    [Environment]::SetEnvironmentVariable('WH_CORE_SPECTATOR_TOKEN', [NullString]::Value, 'Process')
    $setup = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe
    if ($setup.mode -cne 'Attach' -or $setup.status -cne 'ATTACHED_HEALTHY' -or $setup.owned -ne $false -or
        $setup.endpoint -cne $probe.Endpoint -or $null -ne $env:WH_CORE_SPECTATOR_TOKEN) {
        throw 'Missing or inconsistent setup catalog probe.'
    }
    $env:WH_CORE_SPECTATOR_TOKEN = $spectator
    & ./.local/core-49.4.0/Scripts/python.exe -I -B ./tests/migration/prepare_p7_watch494.py --probe
    if ($LASTEXITCODE -ne 0) { throw 'Delayed secondary audit failed. Preserve this attempt. Never retry a command.' }
} finally {
    foreach ($name in $names) {
        if ($null -eq $before[$name]) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
        else { [Environment]::SetEnvironmentVariable($name, $before[$name], 'Process') }
    }
}
