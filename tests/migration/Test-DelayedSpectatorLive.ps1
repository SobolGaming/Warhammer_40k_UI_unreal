#Requires -Version 7.0
# Test-only coordinator for two disposable sessions. No values are sent on
# command lines. Isolate the role used for each catalog probe and for Unreal.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Prepare', 'Verify', 'Native')][string]$Mode,
    [Parameter(Mandatory)][string]$ReceiptPath,
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if ((Get-Location).Path -ne $root -or ![IO.Path]::IsPathFullyQualified($ReceiptPath) -or
    [IO.Path]::GetDirectoryName($ReceiptPath) -ne (Join-Path $root '.local') -or
    [IO.Path]::GetFileName($ReceiptPath) -cnotmatch '^p7watch-[0-9a-f]{32}\.json$') { throw 'Use an absolute disposable receipt in .local from the repository root.' }
$names = @('WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN','WH_LIVE_CORE_TEST_URL',
           'WH_CORE_SPECTATOR_TOKEN','WH_CORE_BASE_URL','WH_P7WATCH_DISPOSABLE_SESSION','WH_P7WATCH_CREATED_SESSION')
$before = @{}
foreach ($name in $names) { $before[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
$probe = @{ Mode='Attach'; CoreVersion='49.3.0'; Endpoint='http://127.0.0.1:19159/' }
try {
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
    $null = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe -DelayedSpectator
    if ($Mode -ne 'Native') {
        # Only this disposable verifier needs separate setup, player and observer reads.
        $null = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe
        $operation = '--' + $Mode.ToLowerInvariant()
        & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p7_watch.py $operation $ReceiptPath
        if ($LASTEXITCODE -ne 0) { throw 'Delayed spectator verification failed. Preserve this attempt.' }
        return
    }
    $receipt = Get-Content -LiteralPath $ReceiptPath -Raw | ConvertFrom-Json
    if ($receipt.session_id -cnotmatch '^session-p7watch-[0-9a-f]{32}$' -or
        $receipt.created_session_id -cnotmatch '^session-p7watch-[0-9a-f]{32}$' -or
        $receipt.created_session_id -ceq $receipt.session_id) { throw 'Expected two distinct games.' }
    $env:WH_P7WATCH_DISPOSABLE_SESSION = $receipt.session_id
    $env:WH_P7WATCH_CREATED_SESSION = $receipt.created_session_id
    $report = Join-Path $root ('.local/watch-' + [guid]::NewGuid().ToString('N'))
    $test = 'Warhammer.LiveCore.Session.DelayedWatchSession'
    & (Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe') (Join-Path $root 'WarhammerClient.uproject') '-HttpNoProxy=127.0.0.1' -NullRHI -RenderOffScreen -unattended -nosplash -nosound -NoCrashDialog -NoLiveCoding "-ReportExportPath=$report" "-ExecCmds=Automation RunTests $test" '-TestExit=Automation Test Queue Empty'
    if ($LASTEXITCODE -ne 0) { throw 'Delayed spectator test process failed.' }
    $result = Get-Content -LiteralPath (Join-Path $report 'index.json') -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or
        $result.tests[0].fullTestPath -cne $test -or $result.tests[0].state -cne 'Success' -or
        $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0) { throw 'Check the delayed spectator report.' }
} finally {
    foreach ($name in $names) {
        if ($null -eq $before[$name]) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
        else { [Environment]::SetEnvironmentVariable($name, $before[$name], 'Process') }
    }
}
