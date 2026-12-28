#Requires -Version 7.0
[CmdletBinding()]
param(
    [ValidateSet('Managed', 'Attach')][string]$Mode = 'Managed',
    [ValidateRange(1024, 65535)][int]$Port = 8765,
    [uri]$Endpoint,
    [ValidateSet('49.6.0', '49.5.0', '49.4.0', '49.3.0', '46.0.0', '44.5.0', '44.3.33')][string]$CoreVersion = '49.3.0',
    [string]$CoreRoot,
    [ValidateRange(5, 120)][int]$ReadinessSeconds = 60,
    [switch]$DelayedSpectator
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$hostRoot = Join-Path $repo '.local/development/core-host'
. (Join-Path $PSScriptRoot 'CoreRuntimeProfile.ps1')
$runtimeProfile = Get-CoreRuntimeProfile $CoreVersion
$expectedCommit = $runtimeProfile.commit
$expectedBuild = $runtimeProfile.build
if (!$CoreRoot) { $CoreRoot = $runtimeProfile.sourceRoot }
$utf8 = [Text.UTF8Encoding]::new($false, $true)

function Initialize-DevelopmentCredentials([string]$Registry) {
    # Resolve each development principal independently, then validate all values
    # before changing the caller's environment. No value enters command lines or receipts.
    $credentials = @{}
    foreach ($entry in @(@('WH_CORE_ADMIN_TOKEN', 'DEV_ADMIN_TOKEN'), @('WH_CORE_PLAYER_TOKEN', 'DEV_PLAYER_A_TOKEN'), @('WH_CORE_PLAYER_B_TOKEN', 'DEV_PLAYER_B_TOKEN'))) {
        $value = [Environment]::GetEnvironmentVariable($entry[0], 'Process')
        if ([string]::IsNullOrWhiteSpace($value)) {
            $credentialMatches = [regex]::Matches($Registry, ('(?m)^' + $entry[1] + ' = "([^"\\\r\n]+)"\r?$'))
            if ($credentialMatches.Count -ne 1) { throw 'Pinned development credential declaration was not found in the expected form.' }
            $value = $credentialMatches[0].Groups[1].Value
        }
        if ($value.Length -gt 256 -or $value -cnotmatch '\A[A-Za-z0-9._~+/\-]+=*\z') {
            throw ($entry[0] + ' must contain a valid bearer token of at most 256 ASCII characters; its value is not displayed.')
        }
        $credentials[$entry[0]] = $value
    }
    foreach ($name in $credentials.Keys) { [Environment]::SetEnvironmentVariable($name, $credentials[$name], 'Process') }
}

function Initialize-DelayedSpectatorCredential([string]$Registry) {
    # Every development role can read the catalog. Bind the sole allowed role
    # before making that request, including when the caller supplied a token.
    $declarations = [regex]::Matches($Registry, '(?m)^DEV_SPECTATOR_TOKEN = "([^"\\\r\n]+)"\r?$')
    if ($declarations.Count -ne 1) { throw 'Expected one pinned delayed spectator credential declaration.' }
    $pinned = $declarations[0].Groups[1].Value
    if ($pinned.Length -gt 256 -or $pinned -cnotmatch '\A[A-Za-z0-9._~+/\-]+=*\z') {
        throw 'The pinned delayed spectator credential is malformed.'
    }
    if ($null -ne $env:WH_CORE_SPECTATOR_TOKEN -and
        ![string]::Equals($pinned, $env:WH_CORE_SPECTATOR_TOKEN, [StringComparison]::Ordinal)) {
        throw 'WH_CORE_SPECTATOR_TOKEN differs from the selected development registry.'
    }
    $env:WH_CORE_SPECTATOR_TOKEN = $pinned
}

function Resolve-CoreEndpoint([uri]$Requested, [string]$RequestedMode, [int]$RequestedPort) {
    if (!$Requested) { $Requested = [uri]("http://127.0.0.1:$RequestedPort/") }
    # OriginalString rejects URI normalization of alternative hosts, escaped paths
    # and dot segments. No credential or network access precedes this guard.
    $match = [regex]::Match($Requested.OriginalString, '\Ahttp://127\.0\.0\.1:([0-9]{1,5})/?\z')
    if (!$Requested.IsAbsoluteUri -or !$match.Success) { throw 'Endpoint must be http://127.0.0.1:<1024-65535>/ with no credentials, path, query or fragment.' }
    $endpointPort = [int]$match.Groups[1].Value
    if ($endpointPort -lt 1024 -or $endpointPort -gt 65535) { throw 'Endpoint port must be 1024-65535.' }
    if ($RequestedMode -eq 'Managed' -and $endpointPort -ne $RequestedPort) { throw 'Managed endpoint must match the selected dedicated port.' }
    return [uri]("http://127.0.0.1:$endpointPort/")
}

function Assert-PlainPath([string]$Path) {
    $cursor = [IO.Path]::GetFullPath($Path)
    while ($cursor) {
        if ((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw 'Reparse points are not supported for development host paths.' }
        $parent = [IO.Directory]::GetParent($cursor)
        $cursor = if ($parent) { $parent.FullName } else { $null }
    }
}
function Write-Receipt([string]$Path, $Value) {
    $temporary = $Path + '.' + [guid]::NewGuid().ToString('N') + '.tmp'
    [IO.File]::WriteAllText($temporary, ($Value | ConvertTo-Json -Depth 12) + "`n", $utf8)
    [IO.File]::Move($temporary, $Path, $true)
}
function Read-OwnedExecutable($Process, [string[]]$Allowed, $Clock, [long]$DeadlineMs) {
    # Windows can expose a live process handle before its loader publishes the
    # main module. Refresh only this object. Never reacquire it by PID or name.
    $lastFailure = $null
    for ($attempt = 1; $attempt -le 20; $attempt++) {
        if ($Process.HasExited) { throw 'Owned Core process exited during identity verification.' }
        if ($Clock.ElapsedMilliseconds -ge $DeadlineMs) { break }
        $path = $null
        try {
            # Explicit getter keeps Win32 errors distinct from a missing module.
            $module = $Process.get_MainModule()
            if ($null -ne $module) { $path = $module.FileName }
        } catch {
            $cause = $_.Exception.GetBaseException()
            if ($cause -isnot [ComponentModel.Win32Exception] -or $cause.NativeErrorCode -ne 299) { throw }
            $lastFailure = $_ # ERROR_PARTIAL_COPY while the module list changes
        }
        if ($Process.HasExited) { throw 'Owned Core process exited during identity verification.' }
        if (![string]::IsNullOrWhiteSpace($path)) {
            if ($path -notin $Allowed) { throw 'Owned Core process executable differs.' }
            if ($Clock.ElapsedMilliseconds -ge $DeadlineMs) { break }
            return $path
        }
        $remaining = $DeadlineMs - $Clock.ElapsedMilliseconds
        if ($attempt -eq 20 -or $remaining -le 0) { break }
        if ($Process.WaitForExit([int][Math]::Min([long]25, $remaining))) {
            throw 'Owned Core process exited during identity verification.'
        }
        $Process.Refresh()
    }
    if ($lastFailure) { throw $lastFailure }
    throw 'Owned Core process executable was unavailable within the startup identity budget.'
}
function Get-OwnedIdentity([Diagnostics.Process]$Process, [string[]]$Allowed, [Diagnostics.Stopwatch]$Clock, [int]$Seconds) {
    $null = $Process.SafeHandle
    $ticks = $Process.StartTime.ToUniversalTime().Ticks
    $path = Read-OwnedExecutable $Process $Allowed $Clock ($Seconds * 1000)
    [ordered]@{ pid = $Process.Id; startTimeUtcTicks = $ticks; executable = $path }
}
function Stop-StartedCoreProcesses($Launcher, $VerifiedServer, [string]$ShutdownFile) {
    # These are actual retained objects from this launch, not receipt/PID lookups.
    # Kill(true) is limited to that owned launcher tree or a verified retained server.
    $result = [ordered]@{ attempted = ($null -ne $Launcher); graceSeconds = 5; forcedExitSeconds = 3;
        shutdownRequested = $false; forcedTermination = $false; allExited = $true; errors = @() }
    if (!$Launcher) { return [pscustomobject]$result }
    $processes = @($Launcher)
    if ($VerifiedServer -and $VerifiedServer.Id -ne $Launcher.Id) { $processes += $VerifiedServer }
    try {
        [IO.File]::WriteAllText($ShutdownFile, [DateTime]::UtcNow.ToString('o') + "`n", $utf8)
        $result.shutdownRequested = $true
    } catch { $result.errors += 'SHUTDOWN_MARKER:' + $_.Exception.GetType().FullName }
    $clock = [Diagnostics.Stopwatch]::StartNew()
    if ($result.shutdownRequested) {
        foreach ($process in $processes) {
            try {
                $remaining = [Math]::Max(0, 5000 - [int]$clock.ElapsedMilliseconds)
                if (!$process.HasExited -and $remaining -gt 0) { $null = $process.WaitForExit($remaining) }
            } catch { $result.errors += 'GRACE_WAIT:' + $_.Exception.GetType().FullName }
        }
    }
    foreach ($process in $processes) {
        try { if (!$process.HasExited) { $process.Kill($true); $result.forcedTermination = $true } }
        catch { $result.errors += 'OWNED_STOP:' + $_.Exception.GetType().FullName }
    }
    $exitClock = [Diagnostics.Stopwatch]::StartNew()
    foreach ($process in $processes) {
        try {
            $remaining = [Math]::Max(0, 3000 - [int]$exitClock.ElapsedMilliseconds)
            if (!$process.HasExited -and $remaining -gt 0) { $null = $process.WaitForExit($remaining) }
            if (!$process.HasExited) { $result.allExited = $false; $result.errors += 'OWNED_PROCESS_STILL_RUNNING' }
        } catch { $result.allExited = $false; $result.errors += 'EXIT_CHECK:' + $_.Exception.GetType().FullName }
    }
    return [pscustomobject]$result
}
function Complete-FailedCoreStartup($Launcher, $VerifiedServer, [string]$ShutdownFile, $Receipt, [string]$ReceiptPath, $Failure) {
    try { $cleanup = Stop-StartedCoreProcesses $Launcher $VerifiedServer $ShutdownFile }
    catch { $cleanup = [pscustomobject]@{ attempted = ($null -ne $Launcher); graceSeconds = 5; forcedExitSeconds = 3;
        shutdownRequested = $false; forcedTermination = $false; allExited = $false; errors = @('CLEANUP:' + $_.Exception.GetType().FullName) } }
    # Persistence is deliberately last and best-effort. Even a permanently full
    # receipt volume cannot bypass retained-process cleanup or mask the first error.
    if ($Receipt -and $ReceiptPath) {
        $Receipt.status = if ($cleanup.allExited) { 'START_FAILED_CLEANED' } else { 'START_FAILED_CLEANUP_FAILED' }
        $Receipt['startupFailureType'] = $Failure.Exception.GetType().FullName
        $Receipt['startupCleanup'] = $cleanup
        try { Write-Receipt $ReceiptPath $Receipt }
        catch { $cleanup.errors += 'RECEIPT_UPDATE:' + $_.Exception.GetType().FullName }
    }
    $Failure.Exception.Data['CoreStartupCleanup'] = $cleanup
    return $cleanup
}
function Read-StartupLog([string]$Path) {
    if (!(Test-Path -LiteralPath $Path)) { return '' }
    $stream = [IO.File]::Open($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try {
        $buffer = [byte[]]::new(65537)
        $count = $stream.Read($buffer, 0, $buffer.Length)
        if ($count -gt 65536) { throw 'Core startup stdout exceeded 64 KiB.' }
        $utf8.GetString($buffer, 0, $count)
    } finally { $stream.Dispose() }
}
function New-CatalogClient([double]$TimeoutSeconds) {
    $handler = [Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $false
    $handler.UseProxy = $false
    $client = [Net.Http.HttpClient]::new($handler)
    $client.Timeout = [TimeSpan]::FromSeconds($TimeoutSeconds)
    return $client
}
function Test-Catalog([uri]$Base, [double]$TimeoutSeconds, [switch]$DelayedSpectator) {
    $token = if ($DelayedSpectator) { $env:WH_CORE_SPECTATOR_TOKEN } else { $env:WH_CORE_ADMIN_TOKEN }
    if ([string]::IsNullOrWhiteSpace($token)) { throw 'Core catalog credential is missing.' }
    $client = New-CatalogClient $TimeoutSeconds
    $request = [Net.Http.HttpRequestMessage]::new([Net.Http.HttpMethod]::Get, [uri]::new($Base, 'rules-catalog'))
    $request.Headers.Authorization = [Net.Http.Headers.AuthenticationHeaderValue]::new('Bearer', $token)
    $response = $null
    try {
        $response = $client.SendAsync($request, [Net.Http.HttpCompletionOption]::ResponseHeadersRead).GetAwaiter().GetResult()
        if ([int]$response.StatusCode -ne 200) { throw ('Core catalog health returned HTTP ' + [int]$response.StatusCode + '.') }
        if ($response.Content.Headers.ContentType.MediaType -cne 'application/json') { throw 'Core catalog health did not return JSON.' }
        [ordered]@{ path = '/rules-catalog'; httpStatus = 200; authenticated = $true; observedUtc = [DateTime]::UtcNow.ToString('o') }
    } finally {
        if ($response) { $response.Dispose() }
        $request.Dispose(); $client.Dispose()
    }
}

$Endpoint = Resolve-CoreEndpoint $Endpoint $Mode $Port
if ($DelayedSpectator) {
    if ($Mode -ne 'Attach' -or $CoreVersion -cnotin @('49.3.0', '49.4.0')) { throw 'Delayed spectator requires Attach and Core 49.3.0 or 49.4.0.' }
    foreach ($name in @('WH_CORE_ADMIN_TOKEN', 'WH_CORE_PLAYER_TOKEN', 'WH_CORE_PLAYER_B_TOKEN', 'WH_LIVE_CORE_TEST_URL')) {
        if ($null -ne [Environment]::GetEnvironmentVariable($name, 'Process')) { throw 'Use Start-Client.ps1 -DelayedSpectator to isolate the spectator environment.' }
    }
}
$CoreRoot = [IO.Path]::GetFullPath($CoreRoot)
Assert-PlainPath $CoreRoot
Assert-PlainPath $hostRoot
if ($Mode -eq 'Managed' -and !$IsWindows) { throw 'The prepared managed runtime is Windows-only. Use the documented native Linux recipe or Attach.' }

$git = (Get-Command git -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$gitOptions = @('--no-optional-locks', '-c', 'core.fsmonitor=false', '-c', 'core.untrackedCache=false', '-c', 'core.hooksPath=NUL', '-C', $CoreRoot)
$head = @(& $git @gitOptions rev-parse HEAD 2>&1)
if ($LASTEXITCODE -ne 0 -or $head.Count -ne 1 -or $head[0] -cne $expectedCommit) { throw ('Core checkout must be at selected ' + $CoreVersion + ' commit ' + $expectedCommit + '. Prepare its separate source or pass a matching CoreRoot.') }
$changes = @(& $git @gitOptions status --porcelain=v1 --untracked-files=normal 2>&1)
if ($LASTEXITCODE -ne 0 -or $changes.Count) { throw 'Core checkout must be clean; this helper never resets or changes it.' }

# Resolve only the selected role set. Values never enter a receipt or command line.
$registry = [IO.File]::ReadAllText((Join-Path $CoreRoot 'src/warhammer40k_core/adapters/access_control.py'))
if ($DelayedSpectator) { Initialize-DelayedSpectatorCredential $registry }
else { Initialize-DevelopmentCredentials $registry }
$env:WH_CORE_BASE_URL = $Endpoint.AbsoluteUri.TrimEnd('/')
[IO.Directory]::CreateDirectory($hostRoot) | Out-Null
$controlLock = [IO.File]::Open((Join-Path $hostRoot 'control.lock'), [IO.FileMode]::OpenOrCreate, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
$receiptPath = $null; $receipt = $null; $launcher = $null; $server = $null; $shutdown = $null; $startupFailure = $null
try {
    if ($Mode -eq 'Attach') {
        $health = Test-Catalog $Endpoint 3 -DelayedSpectator:$DelayedSpectator
        $attachRoot = Join-Path $hostRoot ('attach-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ') + '-' + [guid]::NewGuid().ToString('N'))
        [IO.Directory]::CreateDirectory($attachRoot) | Out-Null
        $receiptPath = Join-Path $attachRoot 'receipt.json'
        Write-Receipt $receiptPath ([ordered]@{ recordKind = 'WARHAMMER_CORE_DEVELOPMENT_HOST'; mode = 'Attach'; owned = $false; status = 'ATTACHED_HEALTHY'; endpoint = $Endpoint.AbsoluteUri; health = $health; serviceIdentity = 'NOT_VERIFIED_BY_ATTACHMENT'; createdUtc = [DateTime]::UtcNow.ToString('o') })
        [pscustomobject]@{ mode = 'Attach'; status = 'ATTACHED_HEALTHY'; owned = $false; endpoint = $Endpoint.AbsoluteUri; receiptPath = $receiptPath }
        return
    }
    $current = Join-Path $hostRoot 'current.json'
    if (Test-Path -LiteralPath $current) {
        $previous = Get-Content -LiteralPath $current -Raw | ConvertFrom-Json -AsHashtable
        $old = Get-Content -LiteralPath $previous.receiptPath -Raw | ConvertFrom-Json -AsHashtable
        if ($old.status -cnotin @('STOPPED', 'START_FAILED_CLEANED')) { throw 'A managed receipt is still active or uncertain. Stop it explicitly before starting another server.' }
    }
    $runtime = $runtimeProfile.runtimeRoot
    Assert-PlainPath $runtime
    $python = Join-Path $runtime 'Scripts/python.exe'
    $provenance = Get-Content -LiteralPath (Join-Path $runtime $runtimeProfile.provenanceLeaf) -Raw | ConvertFrom-Json -AsHashtable -Depth 100
    if ($provenance.status -cne 'INSTALLED_RUNTIME_PASS' -or $provenance.coreCommit -cne $expectedCommit -or $provenance.runtimeBuildId -cne $expectedBuild) { throw 'Prepared Core runtime provenance differs.' }
    # Reject JSON arrays, numeric strings and truthy "false" on every opt-in profile.
    if ($CoreVersion -cin @('49.4.0', '49.5.0', '49.6.0') -and (
        $provenance.contractVersion -isnot [string] -or $provenance.contractVersion -cne $CoreVersion -or
        $provenance.coreCommit -isnot [string] -or $provenance.runtimeBuildId -isnot [string] -or
        $provenance.status -isnot [string] -or $provenance.runtimeRoot -isnot [string] -or
        $provenance.referenceUnchanged -isnot [bool] -or
        ($provenance.runtimeResourceCount -isnot [int] -and $provenance.runtimeResourceCount -isnot [long])
    )) { throw 'Prepared Core version or provenance type differs.' }
    $expectedPythonHash = if ($runtimeProfile.legacyProvenance) { '8E0C2B85DAD09707B0DC6A9561F8E7AF0C303A59F9C00A6C0FE6E5829B48018E' } else { $provenance.pythonSha256 }
    if ((Get-FileHash -LiteralPath $python -Algorithm SHA256).Hash -cne $expectedPythonHash) { throw 'Prepared runtime Python identity differs; no runtime is installed automatically.' }
    $config = [IO.File]::ReadAllText((Join-Path $runtime 'pyvenv.cfg'))
    $baseHome = [regex]::Match($config, '(?m)^home = (.+)\r?$')
    if (!$baseHome.Success) { throw 'Prepared runtime base interpreter is not recorded.' }
    $basePython = Join-Path ($baseHome.Groups[1].Value.Trim()) 'python.exe'
    $expectedBaseHash = if ($runtimeProfile.legacyProvenance) { '5556F2048A17B14693FFADEB25DC0ADD537933873CEE2CA623CF981CA65A6168' } else { $provenance.basePythonSha256 }
    if ((Get-FileHash -LiteralPath $basePython -Algorithm SHA256).Hash -cne $expectedBaseHash) { throw 'Prepared runtime base interpreter changed.' }
    if (!$runtimeProfile.legacyProvenance -and ($provenance.runtimeResourceCount -ne $runtimeProfile.resourceCount -or !$provenance.referenceUnchanged -or $provenance.runtimeRoot -ine $runtime)) { throw 'Prepared runtime resource/path provenance differs.' }
    # Availability probe only; Core #589 still limits late Windows co-bind exclusivity.
    $probe = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, $Port)
    try { $probe.Server.ExclusiveAddressUse = $true; $probe.Start() } finally { $probe.Stop() }
    $runRoot = Join-Path $hostRoot ([DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ') + '-' + [guid]::NewGuid().ToString('N'))
    [IO.Directory]::CreateDirectory($runRoot) | Out-Null
    $receiptPath = Join-Path $runRoot 'receipt.json'
    $shutdown = Join-Path $runRoot 'shutdown.requested'
    $stdout = Join-Path $runRoot 'stdout.log'; $stderr = Join-Path $runRoot 'stderr.log'
    $nonce = [guid]::NewGuid().ToString('N')
    $bootstrapPath = Join-Path $runRoot 'bootstrap.py'
    $bootstrap = @'
import json, os, pathlib, runpy, sys
runtime, launcher, build, count, version, port, shutdown, nonce = sys.argv[1:]
print('WH_CORE_HOST_IDENTITY ' + json.dumps({'nonce': nonce, 'pid': os.getpid(), 'parentPid': os.getppid(), 'baseExecutable': sys._base_executable}), flush=True)
if sys.version_info[:2] != (3, 14) or (version == '44.3.33' and sys.version_info[:3] != (3, 14, 5)) or pathlib.Path(sys.prefix).resolve() != pathlib.Path(runtime).resolve():
    raise RuntimeError('Prepared interpreter identity differs')
import warhammer40k_core
if not pathlib.Path(warhammer40k_core.__file__).resolve().is_relative_to(pathlib.Path(runtime).resolve()):
    raise RuntimeError('Core resolved outside prepared runtime')
from warhammer40k_core.build_identity import verified_engine_build_identity
identity = verified_engine_build_identity()
if identity.build_id != build or identity.resource_count != int(count):
    raise RuntimeError('Prepared Core build identity differs')
print('WH_CORE_RUNTIME_VERIFIED ' + build, flush=True)
sys.argv = [launcher, '--host', '127.0.0.1', '--port', port, '--shutdown-file', shutdown]
runpy.run_path(launcher, run_name='__main__')
'@
    [IO.File]::WriteAllText($bootstrapPath, $bootstrap + "`n", $utf8)
    $arguments = @('-I', '-B', '-u', $bootstrapPath, $runtime, (Join-Path $CoreRoot 'scripts/run_phase18m_reference_server.py'), $expectedBuild, [string]$runtimeProfile.resourceCount, $CoreVersion, [string]$Port, $shutdown, $nonce)
    $quoted = @($arguments | ForEach-Object { if ($_.Contains('"') -or $_.EndsWith('\')) { throw 'Unsupported quote/trailing separator in launch argument.' }; '"' + $_ + '"' }) -join ' '
    $launcher = Start-Process -FilePath $python -ArgumentList $quoted -WorkingDirectory $runRoot -WindowStyle Hidden -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru
    $clock = [Diagnostics.Stopwatch]::StartNew()
    $null = $launcher.SafeHandle
    $receipt = [ordered]@{ recordKind = 'WARHAMMER_CORE_DEVELOPMENT_HOST'; mode = 'Managed'; owned = $true; status = 'STARTING'; endpoint = $Endpoint.AbsoluteUri; coreCommit = $expectedCommit; contractVersion = $CoreVersion; runtimeBuildId = $expectedBuild; runtimeResourceCount = $runtimeProfile.resourceCount; runRoot = $runRoot; nonce = $nonce; launcher = (Get-OwnedIdentity $launcher @($python) $clock $ReadinessSeconds); server = $null; expectedServerExecutable = $basePython; shutdownFile = $shutdown; stdout = $stdout; stderr = $stderr; createdUtc = [DateTime]::UtcNow.ToString('o'); portExclusivity = 'Prelaunch availability probe only; Core #589 remains.' }
    Write-Receipt $receiptPath $receipt
    Write-Receipt $current ([ordered]@{ receiptPath = $receiptPath })
    $healthFailure = 'Core readiness marker not observed.'
    while ($clock.Elapsed.TotalSeconds -lt $ReadinessSeconds) {
        if ($launcher.HasExited) { throw 'Core launcher exited before readiness. Inspect the owned logs.' }
        $text = Read-StartupLog $stdout
        $lines = @($text -split '\r?\n')
        if (!$receipt.server) {
            $identityLines = @($lines | Where-Object { $_.StartsWith('WH_CORE_HOST_IDENTITY ', [StringComparison]::Ordinal) })
            if ($identityLines.Count -gt 1) { throw 'Duplicate Core process identity marker.' }
            if ($identityLines.Count -eq 1) {
                $identity = $identityLines[0].Substring(22) | ConvertFrom-Json -AsHashtable
                if ($identity.nonce -cne $nonce -or ($identity.pid -ne $launcher.Id -and $identity.parentPid -ne $launcher.Id) -or $identity.baseExecutable -ine $basePython) { throw 'Owned Core process identity marker differs.' }
                $observedServer = [Diagnostics.Process]::GetProcessById([int]$identity.pid)
                try {
                    $serverIdentity = Get-OwnedIdentity $observedServer @($basePython, $python) $clock $ReadinessSeconds
                    $receipt.server = $serverIdentity
                    $server = $observedServer; $observedServer = $null
                } finally { if ($observedServer) { $observedServer.Dispose() } }
                Write-Receipt $receiptPath $receipt
            }
        }
        if ($receipt.server -and ('WH_CORE_RUNTIME_VERIFIED ' + $expectedBuild) -cin $lines -and ("Serving Phase 18M reference contract at http://127.0.0.1:$Port") -cin $lines) {
            # A cold catalog can take several seconds. Keep the first request
            # and every retry inside the same Managed readiness budget.
            $remainingMs = [Math]::Floor($ReadinessSeconds * 1000 - $clock.Elapsed.TotalMilliseconds)
            if ($remainingMs -le 0) { break }
            try {
                $health = Test-Catalog $Endpoint ([Math]::Min(15.0, $remainingMs / 1000.0))
            } catch { $healthFailure = $_.Exception.Message; $health = $null }
            if ($health) {
                if ($launcher.HasExited) { throw 'Core launcher exited during readiness.' }
                if ($clock.Elapsed.TotalSeconds -ge $ReadinessSeconds) {
                    $healthFailure = 'Catalog response arrived at or after the readiness deadline.'
                    break
                }
                $receipt.status = 'READY'; $receipt['health'] = $health; $receipt['readyUtc'] = [DateTime]::UtcNow.ToString('o')
                Write-Receipt $receiptPath $receipt
                [pscustomobject]@{ mode = 'Managed'; status = 'READY'; owned = $true; endpoint = $Endpoint.AbsoluteUri; pid = $receipt.server.pid; receiptPath = $receiptPath }
                return
            }
        }
        $remainingMs = [Math]::Floor($ReadinessSeconds * 1000 - $clock.Elapsed.TotalMilliseconds)
        if ($remainingMs -le 0) { break }
        Start-Sleep -Milliseconds ([Math]::Min(100.0, $remainingMs))
    }
    throw ('Core readiness exceeded ' + $ReadinessSeconds + ' seconds. ' + $healthFailure)
} catch {
    $startupFailure = $_
    if ($launcher) {
        try { $null = Complete-FailedCoreStartup $launcher $server $shutdown $receipt $receiptPath $startupFailure }
        catch {
            $startupFailure.Exception.Data['CoreStartupCleanupFailure'] = $_.Exception.GetType().FullName
            try { $startupFailure.Exception.Data['CoreStartupCleanup'] = Stop-StartedCoreProcesses $launcher $server $shutdown }
            catch { $startupFailure.Exception.Data['CoreStartupFallbackFailure'] = $_.Exception.GetType().FullName }
        }
    }
    throw $startupFailure
} finally {
    $disposeFailure = $null
    foreach ($resource in @($server, $launcher, $controlLock)) {
        if (!$resource) { continue }
        try { $resource.Dispose() }
        catch {
            if (!$disposeFailure) { $disposeFailure = $_ }
            if ($startupFailure) { $startupFailure.Exception.Data['CoreStartupDisposeFailure'] = $disposeFailure.Exception.GetType().FullName }
        }
    }
    if ($disposeFailure -and !$startupFailure) { throw $disposeFailure }
}
