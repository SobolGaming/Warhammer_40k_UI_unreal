#Requires -Version 7.0
# One separately owned Core 49.4.0 development host on loopback port 19159.
# Only Prepare needs player and lifecycle access. Verify and Unreal use the delayed viewer.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Prepare', 'Native', 'Verify')][string]$Mode,
    [Parameter(Mandatory)][string]$ReceiptPath,
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$local = Join-Path $root '.local'
if (!$IsWindows -or (Get-Location).Path -ne $root -or ![IO.Path]::IsPathFullyQualified($ReceiptPath) -or
    [IO.Path]::GetDirectoryName($ReceiptPath) -ne $local -or
    [IO.Path]::GetFileName($ReceiptPath) -cnotmatch '^p7missions494-[0-9a-f]{32}\.json\z' -or
    ((Get-Item -LiteralPath $local).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Run from the Windows repository root with an absolute disposable receipt in .local.'
}
. ./scripts/CoreRuntimeProfile.ps1
$profile494 = Get-CoreRuntimeProfile '49.4.0'
$probe = @{ Mode='Attach'; CoreVersion=$profile494.version; Endpoint='http://127.0.0.1:19159/' }
function Assert-MissionAttachment($Result) {
    if ($Result.mode -cne 'Attach' -or $Result.owned -isnot [bool] -or $Result.owned -or
        $Result.status -cne 'ATTACHED_HEALTHY' -or $Result.endpoint -cne $probe.Endpoint -or
        $env:WH_CORE_BASE_URL -cne 'http://127.0.0.1:19159') { throw 'Unexpected Core attachment.' }
}

$players = @('WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN','WH_LIVE_CORE_TEST_URL')
$names = $players + @('WH_CORE_SPECTATOR_TOKEN','WH_CORE_BASE_URL')
$before = @{}
foreach ($name in $names) { $before[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
try {
    foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
    $watch = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe -DelayedSpectator
    Assert-MissionAttachment $watch
    if ([string]::IsNullOrWhiteSpace($env:WH_CORE_SPECTATOR_TOKEN)) { throw 'Missing spectator access.' }
    foreach ($name in $players) {
        if ($null -ne [Environment]::GetEnvironmentVariable($name, 'Process')) { throw 'Unexpected player state.' }
    }
    if ($Mode -eq 'Prepare') {
        $spectator = $env:WH_CORE_SPECTATOR_TOKEN
        [Environment]::SetEnvironmentVariable('WH_CORE_SPECTATOR_TOKEN', [NullString]::Value, 'Process')
        $setup = & ./scripts/Start-CoreDevelopmentServer.ps1 @probe
        Assert-MissionAttachment $setup
        if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) { throw 'Unexpected spectator state during setup probe.' }
        $env:WH_CORE_SPECTATOR_TOKEN = $spectator
    }
    if ($Mode -ne 'Native') {
        $operation = '--' + $Mode.ToLowerInvariant()
        & (Join-Path $profile494.runtimeRoot 'Scripts/python.exe') -I -B ./tests/migration/prepare_p7_missions494.py $operation $ReceiptPath
        if ($LASTEXITCODE -ne 0) { throw 'Delayed setup check failed. Preserve this attempt.' }
        return
    }

    $file = Get-Item -LiteralPath $ReceiptPath
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        $file.Length -gt 4096) { throw 'Invalid private receipt.' }
    $receipt = Get-Content -LiteralPath $ReceiptPath -Raw | ConvertFrom-Json
    if ($receipt.version -isnot [string] -or $receipt.version -cne $profile494.version -or
        $receipt.build -isnot [string] -or $receipt.build -cne $profile494.build -or
        $receipt.session_id -isnot [string] -or $receipt.hidden_session_id -isnot [string] -or
        $receipt.session_id -cnotmatch '^session-p7watch494-[0-9a-f]{32}\z' -or
        $receipt.hidden_session_id -cnotmatch '^session-p7watch494-[0-9a-f]{32}\z' -or
        $receipt.session_id -ceq $receipt.hidden_session_id) { throw 'Expected two distinct 49.4.0 games.' }
    $revealed = $receipt.baseline.delayed_spectator.revision
    $hidden = $receipt.hidden_baseline.delayed_spectator.revision
    foreach ($revision in @($revealed, $hidden)) {
        if (($revision -isnot [int] -and $revision -isnot [long]) -or $revision -le 0 -or
            $revision -ge 9007199254740992) { throw 'Invalid delayed revision.' }
    }

    $run = Join-Path $local ('p7missions494-native-' + [guid]::NewGuid().ToString('N'))
    $null = [IO.Directory]::CreateDirectory($run)
    $log = Join-Path $run 'native.log'
    $report = Join-Path $run 'report'
    $test = 'Warhammer.LiveCore.Session.DelayedSpectatorMissions494'
    $info = [Diagnostics.ProcessStartInfo]::new((Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'))
    $info.WorkingDirectory = $root
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    foreach ($arg in @((Join-Path $root 'WarhammerClient.uproject'),'-HttpNoProxy=127.0.0.1','-WarhammerCoreVersion=49.4.0',
                       '-NullRHI','-RenderOffScreen','-unattended','-nosplash','-nosound','-NoCrashDialog','-NoLiveCoding',
                       "-abslog=$log","-ReportExportPath=$report","-ExecCmds=Automation RunTests $test",'-TestExit=Automation Test Queue Empty')) {
        $info.ArgumentList.Add($arg)
    }
    foreach ($name in @($info.Environment.Keys)) {
        if ($name -match '^(WH_|GH_TOKEN$|GITHUB_TOKEN$|HTTP_PROXY$|HTTPS_PROXY$|ALL_PROXY$|NO_PROXY$)') {
            $null = $info.Environment.Remove($name)
        }
    }
    $info.Environment['WH_CORE_SPECTATOR_TOKEN'] = $env:WH_CORE_SPECTATOR_TOKEN
    $info.Environment['WH_P7_REVEALED_SESSION'] = $receipt.session_id
    $info.Environment['WH_P7_REVEALED_REVISION'] = [string]$revealed
    $info.Environment['WH_P7_HIDDEN_SESSION'] = $receipt.hidden_session_id
    $info.Environment['WH_P7_HIDDEN_REVISION'] = [string]$hidden
    $process = [Diagnostics.Process]::Start($info)
    try {
        if (!$process.WaitForExit(180000)) { throw 'Delayed mission check timed out.' }
        if ($process.ExitCode -ne 0) { throw 'Delayed mission Editor test process failed.' }
    } finally {
        try {
            if (!$process.HasExited) {
                $process.Kill($true)
                if (!$process.WaitForExit(10000)) { throw 'Editor did not stop after timeout.' }
            }
        } finally { $process.Dispose() }
    }
    $index = Join-Path $report 'index.json'
    foreach ($path in @($log, $index)) {
        $output = [IO.File]::ReadAllText($path)
        if (!$output.Contains($test)) { throw 'Missing delayed mission test evidence.' }
        if ($output.Contains($receipt.session_id.Substring(8)) -or $output.Contains($receipt.hidden_session_id.Substring(8)) -or
            $output.Contains($env:WH_CORE_SPECTATOR_TOKEN)) { throw 'Private data in delayed spectator output.' }
    }
    $result = Get-Content -LiteralPath $index -Raw | ConvertFrom-Json
    if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or
        $result.tests[0].fullTestPath -cne $test -or $result.tests[0].state -cne 'Success' -or
        $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0) { throw 'Check the delayed mission report.' }
    [pscustomobject]@{ status='PASS'; tests=1; test=$test; report=$index; log=$log; exitCode=0; checkedAfterExit=$true }
} finally {
    foreach ($name in $names) {
        if ($null -eq $before[$name]) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
        else { [Environment]::SetEnvironmentVariable($name, $before[$name], 'Process') }
    }
}
