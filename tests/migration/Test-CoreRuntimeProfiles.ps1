#Requires -Version 7.0
# Offline exact-profile and destination controls. No clone, install or host launch.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
. (Join-Path $repo 'scripts/CoreRuntimeProfile.ps1')
function Assert-True([bool]$Condition, [string]$Message) { if (!$Condition) { throw $Message } }
$current = Get-CoreRuntimeProfile
$setup = Get-CoreRuntimeProfile '49.5.0'
Assert-True ($setup.version -ceq '49.5.0' -and $setup.commit -ceq '5429e04139c7378ed6e5e95ee0ec537a90f53a95' -and $setup.resourceCount -eq 3549 -and
    $setup.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326') 'Player setup profile changed'
$candidate = Get-CoreRuntimeProfile '49.4.0'
Assert-True ($candidate.version -ceq '49.4.0' -and $candidate.commit -ceq '743670faed17002c2dfbb846c682e4aa34f8c23e' -and $candidate.resourceCount -eq 3512 -and
    $candidate.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021') 'Opt-in Core profile changed'
Assert-True ($current.version -ceq '49.3.0' -and $current.commit -ceq 'c343c5b43614dfe6b2c42a50818c38dbdf8d98d1' -and $current.resourceCount -eq 3480 -and
    $current.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f') 'Selected adoption profile changed without updating its contract controls'
$profiles = @($setup, $candidate, $current)
$profileVersions = (Get-Command Get-CoreRuntimeProfile).Parameters['Version'].Attributes |
    Where-Object { $_ -is [Management.Automation.ValidateSetAttribute] }
Assert-True (($profileVersions.ValidValues -join ',') -ceq ($profiles.version -join ',')) 'Unexpected Core profile choices'
$retired = @('46.0.0', '44.5.0', '44.3.33')
foreach ($version in $retired) {
    $rejected = $false
    try { Get-CoreRuntimeProfile $version | Out-Null }
    catch [Management.Automation.ParameterBindingException] { $rejected = $_.Exception.ParameterName -ceq 'Version' }
    Assert-True $rejected "Retired version $version resolved to a runtime"
}
foreach ($property in @('sourceRoot', 'runtimeRoot', 'build', 'commit')) {
    Assert-True (@($profiles | ForEach-Object { $_.$property } | Sort-Object -Unique).Count -eq $profiles.Count) ('Core profiles must not share ' + $property)
}
foreach ($profile in $profiles) {
    Assert-True ($profile.sourceRoot -ieq (Join-Path $repo ('.local/core-source-' + $profile.version)) -and
        $profile.runtimeRoot -ieq (Join-Path $repo ('.local/core-' + $profile.version)) -and
        $profile.provenanceLeaf -ceq '.development-provenance.json') 'Active profiles must use separate local source/runtime/provenance'
}
$cases = $profiles.Count + $retired.Count + 2
# Read fresh production parameter declarations, never run their top-level launch logic.
foreach ($leaf in @('Start-Client.ps1', 'Start-CoreDevelopmentServer.ps1', 'Prepare-CoreDevelopmentRuntime.ps1', 'Test-ClientPackage.ps1')) {
    $parameterTokens = $null; $parameterErrors = $null
    $parameterAst = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo ('scripts/' + $leaf)), [ref]$parameterTokens, [ref]$parameterErrors)
    Assert-True ($parameterErrors.Count -eq 0) ('Profile consumer failed to parse: ' + $leaf)
    $parameters = @($parameterAst.ParamBlock.Parameters | Where-Object { $_.Name.VariablePath.UserPath -ceq 'CoreVersion' })
    Assert-True ($parameters.Count -eq 1 -and $parameters[0].DefaultValue.SafeGetValue() -ceq '49.3.0') ('Profile consumer must explicitly default to 49.3: ' + $leaf)
    $validation = @($parameters[0].Attributes | Where-Object { $_.TypeName.Name -ceq 'ValidateSet' })
    $allowed = @($validation.PositionalArguments | ForEach-Object { $_.SafeGetValue() })
    $expectedVersions = @('49.5.0', '49.4.0', '49.3.0')
    Assert-True ($validation.Count -eq 1 -and ($allowed -join ',') -ceq ($expectedVersions -join ',')) ('Unexpected Core version choices in ' + $leaf)
    if ($leaf -in @('Prepare-CoreDevelopmentRuntime.ps1', 'Test-ClientPackage.ps1')) {
        # Exercise actual parameter binding without running an installer or executable.
        $bind = [scriptblock]::Create($parameterAst.ParamBlock.Extent.Text + [Environment]::NewLine + '$CoreVersion')
        $arguments = if ($leaf -ceq 'Test-ClientPackage.ps1') {
            @{ClientExecutable='unused.exe'}
        } else { @{PythonExecutable='unused.exe'; ReferenceCoreRoot='unused'} }
        Assert-True ((& $bind @arguments) -ceq $current.version) "Unexpected default binding in $leaf"
        foreach ($version in $retired) {
            $rejected = $false
            try { & $bind @arguments -CoreVersion $version | Out-Null }
            catch [Management.Automation.ParameterBindingException] { $rejected = $_.Exception.ParameterName -ceq 'CoreVersion' }
            Assert-True $rejected "Retired version $version accepted by $leaf"
            $cases++
        }
    }
    if ($leaf -ceq 'Test-ClientPackage.ps1') {
        # Evaluate only the package runner's argument list, with inert log and report paths.
        $bindings = @($parameterAst.FindAll({ param($node)
            $node -is [Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -ceq '$arguments'
        }, $true))
        Assert-True ($bindings.Count -eq 1) 'Expected one package automation argument list'
        $packageArguments = [scriptblock]::Create($bindings[0].Right.Extent.Text)
        $run = $repo; $nativeLog = 'synthetic.log'; $reportRoot = 'synthetic-report'
        foreach ($Mode in @('Core', 'Resources')) {
            $selector = if ($Mode -eq 'Core') { 'Warhammer.LiveCore.Integration' } else { 'Warhammer.RuntimeData' }
            foreach ($CoreVersion in $expectedVersions) {
                $arguments = @(& $packageArguments)
                $flags = @($arguments | Where-Object { $_ -like '-WarhammerCoreVersion*' })
                $expectedFlag = switch ($CoreVersion) {
                    '49.5.0' { '-WarhammerCoreVersion=49.5.0' }
                    '49.4.0' { '-WarhammerCoreVersion=49.4.0' }
                    default { '' }
                }
                Assert-True (($flags -join ',') -ceq $expectedFlag) ("Unexpected $Mode package profile for $CoreVersion")
                Assert-True ($arguments -ccontains '-NullRHI' -and $arguments -ccontains '-RenderOffScreen' -and
                    $arguments -ccontains ('-ExecCmds=Automation RunTests ' + $selector)) 'Package automation arguments changed'
                $cases++
            }
        }
    }
    if ($leaf -in @('Prepare-CoreDevelopmentRuntime.ps1', 'Start-CoreDevelopmentServer.ps1')) {
        $bindings = @($parameterAst.FindAll({ param($node) $node -is [Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -ceq '$runtimeProfile' }, $true))
        Assert-True ($bindings.Count -eq 1 -and $bindings[0].Right.Extent.Text -ceq 'Get-CoreRuntimeProfile $CoreVersion') ('Profile consumer must bind the requested profile: ' + $leaf)
    }
    $cases++
}
# Run only the Managed provenance checks, with one field changed at a time.
$tokens = $null; $errors = $null
$server = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo 'scripts/Start-CoreDevelopmentServer.ps1'), [ref]$tokens, [ref]$errors)
$guards = @($server.FindAll({ param($node)
    $node -is [Management.Automation.Language.IfStatementAst] -and
        $node.Clauses[0].Item1.Extent.Text.Contains('$provenance.')
}, $true))
Assert-True ($errors.Count -eq 0 -and $guards.Count -eq 3) 'Expected the Managed runtime provenance guards'
$checkProvenance = [scriptblock]::Create(($guards.Extent.Text -join [Environment]::NewLine))
foreach ($runtimeProfile in @($candidate, $setup)) {
    $CoreVersion = $runtimeProfile.version
    $expectedCommit = $runtimeProfile.commit
    $expectedBuild = $runtimeProfile.build
    $runtime = $runtimeProfile.runtimeRoot
    $valid = @{
        status = 'INSTALLED_RUNTIME_PASS'; contractVersion = $CoreVersion; coreCommit = $expectedCommit
        runtimeBuildId = $expectedBuild; runtimeResourceCount = $runtimeProfile.resourceCount
        runtimeRoot = $runtime; referenceUnchanged = $true
    }
    foreach ($count in @([int]$runtimeProfile.resourceCount, [long]$runtimeProfile.resourceCount)) {
        $provenance = $valid.Clone()
        $provenance.runtimeResourceCount = $count
        & $checkProvenance
        $cases++
    }
    $badValues = @(
        @{ status = 'PREPARATION_FAILED'; referenceUnchanged = $false }
        @{
            status = @($valid.status); contractVersion = @($CoreVersion); coreCommit = @($expectedCommit)
            runtimeBuildId = @($expectedBuild); runtimeResourceCount = [string]$runtimeProfile.resourceCount
            runtimeRoot = @($runtime); referenceUnchanged = 'false'
        }
        foreach ($other in @($current, $candidate, $setup)) {
            if ($other.version -ceq $CoreVersion) { continue }
            @{
                contractVersion = $other.version; coreCommit = $other.commit; runtimeBuildId = $other.build
                runtimeResourceCount = $other.resourceCount; runtimeRoot = $other.runtimeRoot
            }
        }
    )
    foreach ($bad in $badValues) {
        foreach ($field in $bad.Keys) {
            $provenance = $valid.Clone()
            $provenance[$field] = $bad[$field]
            $failure = $null
            try { & $checkProvenance } catch { $failure = $_ }
            Assert-True ($failure -and $failure.Exception.Message -cin @(
                'Prepared Core runtime provenance differs.', 'Prepared Core version or provenance type differs.',
                'Prepared runtime resource/path provenance differs.'
            )) ("Expected a Managed provenance rejection for $CoreVersion field $field")
            $cases++
        }
    }
}
$tokens = $null; $errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo 'scripts/Prepare-CoreDevelopmentRuntime.ps1'), [ref]$tokens, [ref]$errors)
Assert-True ($errors.Count -eq 0) 'Preparation script failed to parse'
foreach ($name in @('Assert-PlainPath', 'Assert-FreshPreparationDestination')) {
    $matches = @($ast.FindAll({ param($node) $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -ceq $name }, $false))
    Assert-True ($matches.Count -eq 1) 'Missing production destination guard'
    . ([scriptblock]::Create($matches[0].Extent.Text))
}
foreach ($destination in @($repo, (Join-Path $repo '../Warhammer_40k_AI'), (Join-Path $repo '.local/../Source'), (Join-Path $repo '.local'))) {
    $failure = $null
    try { Assert-FreshPreparationDestination $destination $repo } catch { $failure = $_ }
    Assert-True ($null -ne $failure) 'Preparation accepted an existing/outside destination'
    $cases++
}
$fresh = Join-Path $repo ('.local/tests/profile-fresh-' + [guid]::NewGuid().ToString('N'))
Assert-FreshPreparationDestination $fresh $repo
Assert-True (!(Test-Path -LiteralPath $fresh)) 'Validation created a destination'
$cases++
[pscustomobject]@{ status = 'PASS_OFFLINE'; cases = $cases; runtimePrepared = $false; nativeProcessesLaunched = 0; coreProcessesLaunched = 0; networkRequested = $false }
