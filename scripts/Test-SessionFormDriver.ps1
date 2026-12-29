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
$expectedInfo = @(
    'SessionFormDriverProof obstruction owns the Slate hit path and Driver rejects interaction'
    'SessionFormDriverProof stale handle rejected and both IDs reacquired uniquely'
    'SessionFormDriverProof routed focus and text verified with zero request attempts'
)
$expectedError = 'SessionFormDriverProof injected failure after routed text entry'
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
            $drained = $drained -and $job.CleanupConfirmed
        }
    }
    $timer.Stop()
    if (!$drained -or $timer.Elapsed.TotalSeconds -gt 600 -or (Get-TestRevision) -cne $source -or
        (Get-FileHash $module).Hash -cne $hash) { throw 'Check termination and build identity.' }
    # With -TestExit, UE 5.8 on Windows exits with status 0 even for a failed test.
    # The first argument of RequestExitWithStatus is the force flag, not the exit code.
    $completion = if ($InjectFailure) {
        'Error: Test Completed. Result={Fail}'
    } else {
        'Display: Test Completed. Result={Success}'
    }
    $expectedLog = @(
        'LogTemp: Display: SessionFormDriverProof cleanup complete'
        "LogAutomationController: $completion Name={Driver} Path={$selector}"
        'LogAutomationCommandLine: Display: ...Automation Test Queue Empty 1 tests performed.'
        'LogExit: Display: **** TestExit: Automation Test Queue Empty ****'
        'LogWindows: FPlatformMisc::RequestExitWithStatus(1, 0, FEngineLoop::Tick.GScopedTestExit)'
    )
    $markers = @(Select-String -LiteralPath $native -SimpleMatch -CaseSensitive -Pattern @(
        'LogTemp: Display: SessionFormDriverProof cleanup'
        'LogAutomationController: Display: Test Completed.'
        'LogAutomationController: Error: Test Completed.'
        'LogAutomationCommandLine: Display: ...Automation Test Queue Empty'
        'LogExit: Display: **** TestExit:'
        'LogWindows: FPlatformMisc::RequestExitWithStatus('
    ))
    if ($record.exitCode -ne 0 -or $markers.Count -ne $expectedLog.Count) {
        throw 'Expected a single restored test and a zero-status automation queue exit.'
    }
    for ($i = 0; $i -lt $expectedLog.Count; $i++) {
        if (!$markers[$i].Line.EndsWith(']' + $expectedLog[$i], [StringComparison]::Ordinal)) {
            throw "Expected ordered Editor log marker: $($expectedLog[$i])"
        }
    }
    $record.cleanExit = $true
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
    # UE also exports the trailing LogTemp cleanup event when the test fails.
    $expectedCount = if ($InjectFailure) { $expectedInfo.Count + 2 } else { $expectedInfo.Count }
    if ($case.entries.Count -ne $expectedCount) {
        throw 'Unexpected number of session form observations.'
    }
    for ($i = 0; $i -lt $expectedInfo.Count; $i++) {
        $observation = $case.entries[$i].event
        if ($observation.type -cne 'Info' -or $observation.message -cne $expectedInfo[$i]) {
            throw "Expected ordered input observation: $($expectedInfo[$i])"
        }
    }
    if ($InjectFailure) {
        $failure = $case.entries[$expectedInfo.Count].event
        $cleanup = $case.entries[-1].event
        if ($case.state -cne 'Fail' -or $result.failed -ne 1 -or $result.succeeded -or
            $case.errors -ne 1 -or $failure.type -cne 'Error' -or $failure.message -cne $expectedError -or
            $cleanup.type -cne 'Info' -or $cleanup.message -cne 'LogTemp: SessionFormDriverProof cleanup complete') {
            throw 'Expected only the deliberate post-input failure.'
        }
        $record.status = 'EXPECTED_FAILURE_CLEANED_UP'
    } else {
        if ($case.state -cne 'Success' -or $result.failed -or $result.succeeded -ne 1 -or $case.errors) {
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
