#Requires -Version 7.0
# Run one dedicated, disposable, headless Editor test. Diagnostic only.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Opening','DeepFirst')][string]$Route,
    [string]$RuntimeCheckout = (Join-Path $PSScriptRoot '../..'),
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8'
)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$repo=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (!$IsWindows -or (Get-Location).Path -ne $repo -or (git status --porcelain) -or $LASTEXITCODE) {
    throw 'Use a clean, built checkout from its repository root on Windows.'
}
$head=(git rev-parse HEAD).Trim()
if ($LASTEXITCODE -or $head -cnotmatch '^[0-9a-f]{40}$') {throw 'Check source revision.'}
$names='WH_CORE_ADMIN_TOKEN','WH_CORE_PLAYER_TOKEN','WH_CORE_PLAYER_B_TOKEN','WH_CORE_SPECTATOR_TOKEN','WH_CORE_BASE_URL','WH_LIVE_CORE_TEST_URL'
foreach ($name in $names) {
    if ($null -ne [Environment]::GetEnvironmentVariable($name,'Process')) {throw 'Use a clean PowerShell process.'}
}
if (Get-Process UnrealEditor,UnrealEditor-Cmd,WarhammerClient -ErrorAction SilentlyContinue) {throw 'Wait for the other test process to exit.'}
$runtime=(Resolve-Path -LiteralPath (Join-Path $RuntimeCheckout '.local')).Path
$core=Join-Path $runtime 'core-source-49.5.0'
$python=Join-Path $runtime 'core-49.5.0/Scripts/python.exe'
$editor=Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$module=Join-Path $repo 'Binaries/Win64/UnrealEditor-WarhammerClient.dll'
$test=if ($Route -eq 'Opening') {'Warhammer.LiveCore.Integration.RealSessionAction'} else {'Warhammer.LiveCore.Setup.PairReturnHoldDeepFirst495'}
$run=Join-Path $repo ('.local/development/turnaround-'+[guid]::NewGuid().ToString('N'))
$null=New-Item -ItemType Directory -Path $run
$stop=Join-Path $run 'shutdown'
$record=[ordered]@{source=$head; editorModule=(Get-FileHash -LiteralPath $module).Hash; test=$test
    startedUtc=[DateTime]::UtcNow.ToString('o'); gamePassed=$false; hostStopped=$false; status='FAILED'}
Add-Type -Path ./scripts/OwnedBuildProcess.cs
function Start-DiagnosticProcess([string]$Executable,[string[]]$Options,[string]$Label) {
    $info=[Diagnostics.ProcessStartInfo]::new($Executable)
    $info.WorkingDirectory=$repo
    $info.CreateNoWindow=$true
    $info.UseShellExecute=$false
    $info.WindowStyle='Hidden'
    foreach ($arg in $Options) {$info.ArgumentList.Add($arg)}
    foreach ($key in 'GH_TOKEN','GITHUB_TOKEN') {$null=$info.Environment.Remove($key)}
    return [Warhammer.Tools.OwnedBuildProcess]::Start($info,"$run\$Label.out","$run\$Label.err",10000)
}
$server=$null
$client=$null
try {
    $server=Start-DiagnosticProcess $python @('-I','-B','-S',"$PSScriptRoot\profile_core_requests.py",
        '--output',"$run\host.jsonl",'--shutdown-file',$stop) 'server'
    $timer=[Diagnostics.Stopwatch]::StartNew()
    do {
        if ($server.WaitForExit(100) -or $timer.Elapsed.TotalSeconds -gt 120) {throw 'Diagnostic server did not start.'}
    } until ((Get-Content -LiteralPath "$run\server.out" -First 1) -ceq 'READY')
    $record.hostReadySeconds=$timer.Elapsed.TotalSeconds
    $attached=& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -CoreRoot $core -Endpoint 'http://127.0.0.1:19159/'
    if ($attached.owned -or $attached.status -cne 'ATTACHED_HEALTHY' -or $server.HasExited) {throw 'Diagnostic Attach failed.'}
    $env:WH_LIVE_CORE_TEST_URL='http://127.0.0.1:19159'
    $timer.Restart()
    $client=Start-DiagnosticProcess $editor @("$repo\WarhammerClient.uproject",'-NullRHI','-RenderOffScreen',
        '-NoTraceServer','-unattended','-nosplash','-nosound','-NoCrashDialog','-NoLiveCoding',
        '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False',
        '-ini:Engine:[ConsoleVariables]:HomeScreen.EnableHomeScreen=0','-HttpNoProxy=127.0.0.1',
        '-WarhammerCoreVersion=49.5.0','-WarhammerLiveTiming',"-ReportExportPath=$run\report",
        "-abslog=$run\editor.log","-ExecCmds=Automation RunTests $test",'-TestExit=Automation Test Queue Empty') 'editor'
    while (!$client.WaitForExit(500)) {
        if ($timer.Elapsed.TotalSeconds -gt 1500 -or $server.HasExited) {throw 'Diagnostic timed out or lost the host.'}
    }
    if ($client.ExitCode -ne 0 -or !$client.WaitJobEmpty(10000)) {throw 'Check diagnostic Editor exit.'}
    $record.editorSeconds=$timer.Elapsed.TotalSeconds
    $report=Get-Content -LiteralPath "$run\report\index.json" -Raw | ConvertFrom-Json
    if ($report.succeeded -ne 1 -or $report.tests.Count -ne 1 -or $report.tests[0].fullTestPath -cne $test -or
        $report.tests[0].state -cne 'Success' -or $report.tests[0].warnings -or $report.tests[0].errors) {throw 'Diagnostic game failed.'}
    $record.gamePassed=$true
} finally {
    try {
        foreach ($name in $names) {[Environment]::SetEnvironmentVariable($name,[NullString]::Value,'Process')}
        if ($client) {$client.Dispose()}
    } finally {
        try {
            if ($server) {
                $null=New-Item -ItemType File -Path $stop
                $record.hostStopped=$server.WaitForExit(30000) -and !$server.ExitCode -and $server.WaitJobEmpty(10000) -and
                    (Get-Content -LiteralPath "$run\server.out" -Raw).Replace([string][char]13,'').Trim() -ceq "READY`nSTOPPED"
            }
        } finally {
            if ($server) {$server.Dispose()}
            $record.finishedUtc=[DateTime]::UtcNow.ToString('o')
            if ($record.gamePassed -and $record.hostStopped -and (git rev-parse HEAD) -ceq $head -and
                (Get-FileHash -LiteralPath $module).Hash -ceq $record.editorModule -and !(git status --porcelain) -and !$LASTEXITCODE) {
                $record.status='CAPTURED'
            }
            $record | ConvertTo-Json | Set-Content -LiteralPath "$run\capture.json"
        }
    }
}
if ($record.status -cne 'CAPTURED') {throw 'Unclean diagnostic. Preserve the private record.'}
[pscustomobject]@{status=$record.status; test=$test; run=$run; editorSeconds=$record.editorSeconds}
