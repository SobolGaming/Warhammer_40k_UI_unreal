#Requires -Version 7.0
# Use the real UE HTTP transport with a synthetic session and no Core host.
[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8',
    [ValidateSet('49.3.0','49.4.0')][string]$CoreVersion = '49.3.0'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'This transport check targets Windows.' }
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$run = Join-Path $root ('.local/watch-transport-' + [guid]::NewGuid().ToString('N'))
$null = [IO.Directory]::CreateDirectory($run)
$log = Join-Path $run 'native.log'
$report = Join-Path $run 'report'
$test = 'Warhammer.LiveCore.Session.DelayedWatchTransportFailure'
$info = [Diagnostics.ProcessStartInfo]::new((Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'))
$info.WorkingDirectory = $root
$info.UseShellExecute = $false
$info.CreateNoWindow = $true
$info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
foreach ($arg in @((Join-Path $root 'WarhammerClient.uproject'),'-HttpNoProxy=127.0.0.1','-NullRHI','-RenderOffScreen','-unattended',
                   '-nosplash','-nosound','-NoCrashDialog','-NoLiveCoding',"-abslog=$log","-ReportExportPath=$report",
                   "-ExecCmds=Automation RunTests $test",'-TestExit=Automation Test Queue Empty')) {
    $info.ArgumentList.Add($arg)
}
if ($CoreVersion -ceq '49.4.0') { $info.ArgumentList.Add('-WarhammerCoreVersion=49.4.0') }
foreach ($name in @($info.Environment.Keys)) {
    if ($name -match '^(WH_|GH_TOKEN$|GITHUB_TOKEN$|HTTP_PROXY$|HTTPS_PROXY$|ALL_PROXY$)') {
        $null = $info.Environment.Remove($name)
    }
}
$null = $info.Environment.Remove('NO_PROXY')
$info.Environment['WH_CORE_SPECTATOR_TOKEN'] = 'synthetic-watch-transport-credential'
# Reserve the port without listening. Nothing else can accept the connection.
$socket = [Net.Sockets.Socket]::new([Net.Sockets.AddressFamily]::InterNetwork,
    [Net.Sockets.SocketType]::Stream, [Net.Sockets.ProtocolType]::Tcp)
$process = $null
try {
    $socket.ExclusiveAddressUse = $true
    $socket.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback, 0))
    $info.Environment['WH_P7WATCH_TEST_PORT'] = [string]$socket.LocalEndPoint.Port
    $process = [Diagnostics.Process]::Start($info)
    if (!$process.WaitForExit(180000)) { throw 'Transport check timed out.' }
    if ($process.ExitCode -ne 0) { throw 'Editor transport test process failed.' }
} finally {
    try {
        if ($process -and !$process.HasExited) {
            $process.Kill($true)
            $null = $process.WaitForExit(10000)
        }
    } finally {
        if ($process) { $process.Dispose() }
        $socket.Dispose()
    }
}
$index = Join-Path $report 'index.json'
$result = Get-Content -LiteralPath $index -Raw | ConvertFrom-Json
if ($result.succeeded -ne 1 -or $result.tests.Count -ne 1 -or
    $result.tests[0].fullTestPath -cne $test -or $result.tests[0].state -cne 'Success' -or
    $result.tests[0].warnings -ne 0 -or $result.tests[0].errors -ne 0) { throw 'Check the transport test report.' }
$lines = [IO.File]::ReadAllText($log)
if (!$lines.Contains($test)) { throw 'Missing transport log evidence.' }
foreach ($path in @($log, $index)) {
    if ([IO.File]::ReadAllText($path) -match 'synthetic-watch-transport-(check|credential)') {
        throw 'Transport output included a synthetic session identifier or credential.'
    }
}
[pscustomobject]@{ status='PASS'; tests=1; report=$index; log=$log; exitCode=0; checkedAfterExit=$true }
