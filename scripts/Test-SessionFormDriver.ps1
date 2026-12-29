#Requires -Version 7.0
# One visible Development Editor game. Never start a packaged client or a Core host here.
[CmdletBinding()]
param([switch]$InjectFailure)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or [IntPtr]::Size -ne 8) { throw 'Requires native Windows x64.' }
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$project = Join-Path $root 'WarhammerClient.uproject'
$module = Join-Path $root 'Binaries/Win64/UnrealEditor-WarhammerClient.dll'
$selector = 'Warhammer.Rendered.SessionForm.Driver'
$expected = 'SessionFormDriverProof injected failure after routed text entry'
function Get-TestRevision {
    $rev = git -C $root rev-parse HEAD
    if ($LASTEXITCODE -or $rev -cnotmatch '^[a-f0-9]{40}$') { throw 'No candidate revision.' }
    $changes = git -C $root status --porcelain
    if ($LASTEXITCODE -or $changes) { throw 'Use a clean checkout.' }
    return $rev
}
$source = Get-TestRevision
$hash = (Get-FileHash $module).Hash
if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd, WarhammerClient -ErrorAction SilentlyContinue) {
    throw 'Close other game and Editor processes first.'
}
$run = Join-Path $root ('.local/development/session-form-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $run
$native = Join-Path $run 'editor.log'
$report = Join-Path $run 'report'
$info = [Diagnostics.ProcessStartInfo]::new($editor)
$info.UseShellExecute = $false
$info.WorkingDirectory = $root
foreach ($key in @($info.Environment.Keys)) {
    if ($key -match '^(WH_CORE_|WH_LIVE_CORE_|GH_TOKEN$|GITHUB_TOKEN$)') { $null = $info.Environment.Remove($key) }
}
foreach ($value in @($project, '-game', '-windowed', '-ResX=1280', '-ResY=720', '-unattended',
    '-nosplash', '-nosound', '-NoCrashDialog', '-NoTraceServer', '-NoLiveCoding', '-stdout',
    '-ini:EditorSettings:[/Script/UnrealEd.AnalyticsPrivacySettings]:bSendUsageData=False',
    '-SessionFormDriverProof', '-SessionFormDriverProofOwnedProcess', "-abslog=$native",
    "-ReportExportPath=$report", "-ExecCmds=Automation RunTests $selector", '-TestExit=Automation Test Queue Empty')) {
    $info.ArgumentList.Add($value)
}
if ($InjectFailure) { $info.ArgumentList.Add('-SessionFormDriverProofInjectFailure') }
if (!('Warhammer.Tools.OwnedBuildProcess' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'OwnedBuildProcess.cs') }
$record = [ordered]@{
    source = $source; dllSha256 = $hash; selector = $selector; startedUtc = [datetime]::UtcNow.ToString('o')
    injection = [bool]$InjectFailure; run = $run; status = 'FAIL'; exitCode = $null; cleanExit = $false
}
$job = $null
$drained = $false
$timer = [Diagnostics.Stopwatch]::StartNew()
try {
    try {
        $job = [Warhammer.Tools.OwnedBuildProcess]::StartUnrealEditor($info, "$run/stdout.log", "$run/stderr.log")
        if (!$job.WaitForExit(590000)) { throw 'Owned Editor exceeded the input test time budget.' }
        $record.exitCode = $job.ExitCode
        if (!$job.WaitJobEmpty(10000)) { throw 'An owned child process outlived the test.' }
        # Dispose always calls TerminateJobObject, even after the job reaches zero children.
        $drained = !$job.TerminationRequested
    } finally {
        if ($job) {
            $job.Dispose()
            $record.cleanExit = $drained -and $job.CleanupConfirmed
        }
    }
    $timer.Stop()
    if (!$record.cleanExit -or $timer.Elapsed.TotalSeconds -gt 600 -or (Get-TestRevision) -cne $source -or
        (Get-FileHash $module).Hash -cne $hash) { throw 'Check termination and build identity.' }
    $path = Join-Path $report 'index.json'
    $result = Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
    $record.reportSha256 = (Get-FileHash $path).Hash
    if ($result.tests.Count -ne 1 -or $result.tests[0].fullTestPath -cne $selector -or
        $result.notRun -or $result.succeededWithWarnings -or $result.inProcess -or $result.tests[0].warnings) {
        throw 'Expected one complete session form case with no warnings.'
    }
    $case = $result.tests[0]
    $record.state = $case.state
    $record.testSeconds = $case.duration
    $cleanup = @(Select-String -Path $native -Pattern 'LogTemp: Display: SessionFormDriverProof cleanup complete\s*$' -CaseSensitive)
    if ($cleanup.Count -ne 1) { throw 'Missing unique restoration confirmation.' }
    if ($InjectFailure) {
        $errors = @($case.entries | Where-Object { $_.event.type -ceq 'Error' })
        if ($record.exitCode -notin @(0,1) -or $case.state -cne 'Fail' -or $result.failed -ne 1 -or
            $result.succeeded -or $case.errors -ne 1 -or $errors.Count -ne 1 -or $errors[0].event.message -cne $expected) {
            throw 'Expected only the deliberate post-input failure.'
        }
        $record.status = 'EXPECTED_FAILURE_CLEANED_UP'
    } else {
        if ($record.exitCode -or $case.state -cne 'Success' -or $result.failed -or $result.succeeded -ne 1 -or $case.errors) {
            throw 'The routed input test failed.'
        }
        $record.status = 'PASS'
    }
} finally {
    $record.elapsedSeconds = $timer.Elapsed.TotalSeconds
    $record.finishedUtc = [datetime]::UtcNow.ToString('o')
    $record | ConvertTo-Json | Set-Content -LiteralPath "$run/result.json" -Encoding utf8NoBOM
    Write-Verbose "Retained logs at $run"
}
[pscustomobject]$record
