#Requires -Version 7.0
# Execute only the role guards, credential resolver and readiness check. The
# production transport, source checkout, host, receipts and client never run.
[CmdletBinding()]
param()

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$tokens = $null; $errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo 'scripts/Start-CoreDevelopmentServer.ps1'), [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw 'The host helper did not parse.' }
foreach ($name in @('Initialize-DelayedSpectatorCredential', 'Test-Catalog')) {
    $definitions = @($ast.FindAll({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -ceq $name
    }, $false))
    if ($definitions.Count -ne 1) { throw 'Missing a required helper function.' }
    . ([scriptblock]::Create($definitions[0].Extent.Text))
}
$roleBranches = @($ast.EndBlock.Statements | Where-Object { $_.Extent.Text.StartsWith('if ($DelayedSpectator)') })
if ($roleBranches.Count -ne 2 -or !$roleBranches[1].Extent.Text.Contains('Initialize-DelayedSpectatorCredential $registry')) {
    throw 'Unexpected helper role dispatch.'
}
$guard = [scriptblock]::Create($roleBranches[0].Extent.Text)
$resolve = [scriptblock]::Create($roleBranches[1].Extent.Text)
$healthCalls = @($ast.FindAll({ param($node)
    $node -is [Management.Automation.Language.CommandAst] -and $node.Extent.Text -ceq 'Test-Catalog $Endpoint 3 -DelayedSpectator:$DelayedSpectator'
}, $true))
if ($healthCalls.Count -ne 1) { throw 'Unexpected Attach readiness dispatch.' }
$readiness = [scriptblock]::Create($healthCalls[0].Extent.Text)

function Assert-True([bool]$Condition, [string]$Message) { if (!$Condition) { throw $Message } }
function Assert-Refused([scriptblock]$Operation, [string]$Expected) {
    $failure = $null
    try { $null = & $Operation } catch { $failure = $_ }
    Assert-True ($failure -and $failure.Exception.Message.Contains($Expected)) 'Expected a particular refusal.'
    Assert-True (!$failure.Exception.Message.Contains('synthetic-')) 'The diagnostic disclosed a supplied value.'
    $script:cases++
}
function New-CatalogClient([double]$TimeoutSeconds) {
    Assert-True ($TimeoutSeconds -eq 3) 'Unexpected Attach readiness timeout.'
    return $fake
}

$fake = [pscustomobject]@{ Sends = 0; Disposals = 0; Status = 200; MediaType = 'application/json'; Expected = 'synthetic-spectator' }
$fake | Add-Member ScriptMethod SendAsync {
    param($Request, $Option)
    $this.Sends++
    if ($Request.Method.Method -cne 'GET' -or $Request.RequestUri.AbsoluteUri -cne 'http://127.0.0.1:19749/rules-catalog' -or
        $Option -ne [Net.Http.HttpCompletionOption]::ResponseHeadersRead -or $Request.Headers.Authorization.Scheme -cne 'Bearer' -or
        $Request.Headers.Authorization.Parameter -cne $this.Expected) {
        throw 'Unexpected readiness method, URL, scope or body handling.'
    }
    $response = [Net.Http.HttpResponseMessage]::new([Net.HttpStatusCode]$this.Status)
    $response.Content = [Net.Http.StringContent]::new('', [Text.Encoding]::UTF8, $this.MediaType)
    return [Threading.Tasks.Task]::FromResult($response)
}
$fake | Add-Member ScriptMethod Dispose { $this.Disposals++ }

$excluded = @('WH_CORE_ADMIN_TOKEN', 'WH_CORE_PLAYER_TOKEN', 'WH_CORE_PLAYER_B_TOKEN', 'WH_LIVE_CORE_TEST_URL')
$saved = @{}
foreach ($name in $excluded + 'WH_CORE_SPECTATOR_TOKEN') { $saved[$name] = [Environment]::GetEnvironmentVariable($name, 'Process') }
$cases = 0
try {
    foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process') }
    $DelayedSpectator = $true
    $Endpoint = [uri]'http://127.0.0.1:19749/'
    foreach ($CoreVersion in @('49.5.0', '49.6.0')) {
        $runtimeProfile = @{ version = $CoreVersion }
        foreach ($Mode in @('Managed', 'Attach')) { Assert-Refused $guard 'requires Attach' }
    }
    $Mode = 'Attach'
    foreach ($CoreVersion in @('44.3.33', '44.5.0', '46.0.0')) {
        $runtimeProfile = @{ version = $CoreVersion }
        Assert-Refused $guard 'requires Attach'
    }
    foreach ($CoreVersion in @('49.3.0', '49.4.0')) {
        $runtimeProfile = @{ version = $CoreVersion }
        $Mode = 'Managed'
        Assert-Refused $guard 'requires Attach'
        $Mode = 'Attach'
        foreach ($name in $excluded) {
            [Environment]::SetEnvironmentVariable($name, 'synthetic-excluded', 'Process')
            Assert-Refused $guard 'isolate'
            [Environment]::SetEnvironmentVariable($name, [NullString]::Value, 'Process')
        }
        & $guard
    }

    $valid = 'DEV_SPECTATOR_TOKEN = "synthetic-spectator"'
    foreach ($registry in @('', 'DEV_ADMIN_TOKEN = "synthetic-admin"', ($valid + [Environment]::NewLine + $valid))) {
        Assert-Refused $resolve 'one pinned'
    }
    foreach ($invalid in @('synthetic-invalid value', ('x' * 257), ('synthetic-' + [char]0xE9))) {
        $registry = $valid.Replace('synthetic-spectator', $invalid)
        Assert-Refused $resolve 'malformed'
    }
    $registry = $valid
    Assert-True ($null -eq $env:WH_CORE_SPECTATOR_TOKEN) 'Failed registry selection modified the environment.'
    Assert-Refused $readiness 'credential is missing'
    foreach ($override in @('synthetic-admin', 'synthetic-player', 'synthetic-Spectator', 'synthetic-invalid value')) {
        $env:WH_CORE_SPECTATOR_TOKEN = $override
        Assert-Refused $resolve 'differs'
        Assert-True ($env:WH_CORE_SPECTATOR_TOKEN -ceq $override) 'A mismatched override was silently replaced.'
    }
    Assert-True ($fake.Sends -eq 0) 'Readiness ran before role validation.'

    [Environment]::SetEnvironmentVariable('WH_CORE_SPECTATOR_TOKEN', [NullString]::Value, 'Process')
    foreach ($attempt in 1..2) {
        $output = @(& $resolve)
        Assert-True ($output.Count -eq 0 -and $env:WH_CORE_SPECTATOR_TOKEN -ceq $fake.Expected) 'Registry selection or matching override failed.'
        foreach ($name in $excluded) { Assert-True ($null -eq [Environment]::GetEnvironmentVariable($name, 'Process')) 'Spectator readiness initialized player data.' }
        $health = & $readiness
        Assert-True ($health.httpStatus -eq 200 -and $health.authenticated -and !($health | ConvertTo-Json).Contains('synthetic-')) 'Invalid or sensitive readiness record.'
        $cases++
    }
    foreach ($status in @(401, 403, 302)) {
        $fake.Status = $status
        Assert-Refused $readiness ('HTTP ' + $status)
    }
    $fake.Status = 200; $fake.MediaType = 'text/html'
    Assert-Refused $readiness 'did not return JSON'
    $DelayedSpectator = $false; $fake.MediaType = 'application/json'
    $fake.Expected = 'synthetic-admin'; $env:WH_CORE_ADMIN_TOKEN = $fake.Expected
    foreach ($CoreVersion in @('49.3.0', '49.4.0', '49.5.0', '49.6.0')) {
        $runtimeProfile = @{ version = $CoreVersion }
        & $guard
        $health = & $readiness
        Assert-True ($health.httpStatus -eq 200 -and $health.authenticated) 'Ordinary Attach readiness failed.'
        $cases++
    }
    Assert-True ($fake.Sends -eq 10 -and $fake.Disposals -eq 10) 'Readiness retried, fell back or missed disposal.'

    # Exercise the child environment filters independently, with a synthetic
    # dictionary. None of these build/package scripts runs at top level.
    foreach ($leaf in @('scripts/Build-ClientPackage.ps1', 'scripts/Test-ClientPackage.ps1', 'tests/migration/Test-OwnedBuildProcess.ps1')) {
        $source = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo $leaf), [ref]$tokens, [ref]$errors)
        $filters = @($source.FindAll({ param($node)
            $node -is [Management.Automation.Language.ForEachStatementAst] -and
            $node.Condition.Extent.Text.Contains("'WH_CORE_SPECTATOR_TOKEN'") -and
            $node.Body.Statements.Count -eq 1 -and $node.Body.Statements[0].Extent.Text -ceq '$null = $info.Environment.Remove($name)'
        }, $true))
        Assert-True ($errors.Count -eq 0 -and $filters.Count -eq 1) ('Unexpected credential filter in ' + $leaf)
        $info = [pscustomobject]@{ Environment = @{ WH_CORE_SPECTATOR_TOKEN = 'synthetic-spectator'; KEEP = 'yes' } }
        & ([scriptblock]::Create($filters[0].Extent.Text))
        Assert-True (!$info.Environment.ContainsKey('WH_CORE_SPECTATOR_TOKEN') -and $info.Environment.KEEP -ceq 'yes') 'Child environment was not filtered.'
        $cases++
    }
    [pscustomobject]@{ status = 'PASS_SYNTHETIC'; cases = $cases; networkRequested = $false; coreOrClientStarted = $false }
} finally {
    foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, ($saved[$name] ?? [NullString]::Value), 'Process') }
}
