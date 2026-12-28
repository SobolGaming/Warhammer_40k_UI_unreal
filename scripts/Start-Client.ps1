#Requires -Version 7.0
# Interactive user entry point. Do not invoke during an owner screen HOLD.
[CmdletBinding(DefaultParameterSetName = 'Editor')]
param(
    [ValidateSet('Managed', 'Attach')][string]$CoreMode = 'Managed',
    [ValidateRange(1024, 65535)][int]$Port = 8765,
    [uri]$Endpoint,
    [Parameter(ParameterSetName = 'Editor')][string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8',
    [Parameter(Mandatory, ParameterSetName = 'Packaged')][ValidateNotNullOrEmpty()][string]$ClientExecutable,
    [ValidateSet('49.6.0', '49.5.0', '49.4.0', '49.3.0', '46.0.0', '44.5.0', '44.3.33')][string]$CoreVersion = '49.3.0',
    [string]$CoreRoot,
    [ValidateRange(5, 120)][int]$ReadinessSeconds = 60,
    [switch]$DelayedSpectator
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows) { throw 'This interactive launcher currently targets Windows. Linux is untested.' }
if ($DelayedSpectator -and ($CoreMode -ne 'Attach' -or $CoreVersion -cnotin @('49.3.0', '49.4.0'))) {
    throw 'Delayed spectator requires -CoreMode Attach and Core 49.3.0 or 49.4.0.'
}
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if ($PSCmdlet.ParameterSetName -eq 'Packaged') {
    $clientPath = [IO.Path]::GetFullPath($ClientExecutable)
    if ([IO.Path]::GetExtension($clientPath) -ine '.exe') { throw 'ClientExecutable must be a Windows packaged .exe file.' }
    $workingDirectory = Split-Path $clientPath -Parent
    $clientArguments = @()
    $requiredFiles = @($clientPath)
} else {
    $clientPath = Join-Path ([IO.Path]::GetFullPath($EngineRoot)) 'Engine/Binaries/Win64/UnrealEditor.exe'
    $project = Join-Path $repo 'WarhammerClient.uproject'
    $workingDirectory = $repo
    $clientArguments = @($project, '-game')
    $requiredFiles = @($clientPath, $project)
}
foreach ($path in $requiredFiles) { if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw ('Required client file is missing: ' + $path) } }
$hostArguments = @{ Mode = $CoreMode; Port = $Port; CoreVersion = $CoreVersion; CoreRoot = $CoreRoot; ReadinessSeconds = $ReadinessSeconds }
if ($Endpoint) { $hostArguments.Endpoint = $Endpoint }
$playerEnvironment = @('WH_CORE_ADMIN_TOKEN', 'WH_CORE_PLAYER_TOKEN', 'WH_CORE_PLAYER_B_TOKEN', 'WH_LIVE_CORE_TEST_URL')
$environmentNames = $playerEnvironment + @('WH_CORE_BASE_URL', 'WH_CORE_SPECTATOR_TOKEN')
$savedEnvironment = @{}
foreach ($name in $environmentNames) { $savedEnvironment[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
$hostInfo = $null; $client = $null
try {
    if ($DelayedSpectator) {
        $hostArguments.DelayedSpectator = $true
        foreach ($name in $playerEnvironment + 'WH_CORE_BASE_URL') {
            [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process')
        }
    } else {
        [Environment]::SetEnvironmentVariable('WH_CORE_SPECTATOR_TOKEN', [NullString]::Value, 'Process')
    }
    $hostInfo = & (Join-Path $PSScriptRoot 'Start-CoreDevelopmentServer.ps1') @hostArguments
    $arguments = $clientArguments + @('-windowed', ('-CoreUrl=' + $hostInfo.endpoint))
    if ($DelayedSpectator) {
        $expectedPort = if ($Endpoint) { $Endpoint.Port } else { $Port }
        if ($hostInfo.mode -cne 'Attach' -or $hostInfo.owned -isnot [bool] -or $hostInfo.owned -or
            $hostInfo.status -cne 'ATTACHED_HEALTHY' -or $hostInfo.endpoint -cne "http://127.0.0.1:$expectedPort/" -or
            $env:WH_CORE_BASE_URL -cne "http://127.0.0.1:$expectedPort" -or [string]::IsNullOrWhiteSpace($env:WH_CORE_SPECTATOR_TOKEN)) {
            throw 'Delayed spectator attachment or credential is missing or inconsistent.'
        }
        foreach ($name in $playerEnvironment) {
            if ($null -ne [Environment]::GetEnvironmentVariable($name, 'Process')) { throw 'Delayed spectator requires an isolated environment.' }
        }
        $arguments += @('-DelayedSpectator', '-HttpNoProxy=127.0.0.1')
    } elseif ($null -ne $env:WH_CORE_SPECTATOR_TOKEN) {
        throw 'Player launch received a spectator credential.'
    }
    if ($CoreVersion -cin @('49.4.0', '49.5.0', '49.6.0')) {
        $arguments += "-WarhammerCoreVersion=$CoreVersion"
    }
    $quoted = @($arguments | ForEach-Object { if ($_.Contains('"') -or $_.EndsWith('\')) { throw 'Unsupported quote/trailing separator in client argument.' }; '"' + $_ + '"' }) -join ' '
    Write-Host ('Opening client with ' + $CoreMode + ' Core at ' + $hostInfo.endpoint + '. Close the client window to finish.')
    # This is an explicitly interactive command, not a hidden build/test launch.
    $client = Start-Process -FilePath $clientPath -ArgumentList $quoted -WorkingDirectory $workingDirectory -WindowStyle Normal -PassThru
    $client.WaitForExit()
    if ($client.ExitCode -ne 0) { throw ('Unreal client exited with code ' + $client.ExitCode + '.') }
} finally {
    $cleanupFailure = $null
    try {
        if ($client) { $client.Dispose() }
    } catch { $cleanupFailure = $_ }
    try {
        if (!$DelayedSpectator -and $hostInfo -and $hostInfo.owned -eq $true) {
            & (Join-Path $PSScriptRoot 'Stop-CoreDevelopmentServer.ps1') -ReceiptPath $hostInfo.receiptPath | Out-Null
        }
    } catch { if ($null -eq $cleanupFailure) { $cleanupFailure = $_ } }
    foreach ($name in $environmentNames) {
        # PowerShell can bind a null string argument as an empty environment entry.
        try { [Environment]::SetEnvironmentVariable($name, ($savedEnvironment[$name] ?? [NullString]::Value), 'Process') }
        catch { if ($null -eq $cleanupFailure) { $cleanupFailure = $_ } }
    }
    if ($null -ne $cleanupFailure) { throw $cleanupFailure }
}
