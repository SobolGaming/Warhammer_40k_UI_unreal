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
$preview = Get-CoreRuntimeProfile '49.6.0'
Assert-True ($preview.version -ceq '49.6.0' -and $preview.commit -ceq '275cd2ffc4c140373a54a3c5062a9801fdf471a0' -and
    $preview.resourceCount -eq 3617 -and $preview.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd') 'Core 49.6 player preview profile changed'
$setup = Get-CoreRuntimeProfile '49.5.0'
Assert-True ($setup.version -ceq '49.5.0' -and $setup.commit -ceq '5429e04139c7378ed6e5e95ee0ec537a90f53a95' -and $setup.resourceCount -eq 3549 -and
    $setup.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326') 'Player setup profile changed'
Assert-True ($current.version -ceq '49.4.0' -and $current.commit -ceq '743670faed17002c2dfbb846c682e4aa34f8c23e' -and $current.resourceCount -eq 3512 -and
    $current.build -ceq 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021') 'Default Core profile changed'
$profiles = @($preview, $setup, $current)
$profileVersions = (Get-Command Get-CoreRuntimeProfile).Parameters['Version'].Attributes |
    Where-Object { $_ -is [Management.Automation.ValidateSetAttribute] }
Assert-True (($profileVersions.ValidValues -join ',') -ceq ($profiles.version -join ',')) 'Unexpected Core profile choices'
$unsupported = @('49.3.0', '46.0.0', '44.5.0', '44.3.33', '49.6', '49.6.1', ('49.4.0' + [char]0), ('49.6.0' + [char]0xAD))
foreach ($version in $unsupported) {
    $rejected = $false
    try { Get-CoreRuntimeProfile $version | Out-Null }
    catch [Management.Automation.ParameterBindingException] { $rejected = $_.Exception.ParameterName -ceq 'Version' }
    Assert-True $rejected "Unsupported CoreVersion $version resolved to a runtime"
}
foreach ($property in @('sourceRoot', 'runtimeRoot', 'build', 'commit')) {
    Assert-True (@($profiles | ForEach-Object { $_.$property } | Sort-Object -Unique).Count -eq $profiles.Count) ('Core profiles must not share ' + $property)
}
foreach ($profile in $profiles) {
    Assert-True ($profile.sourceRoot -ieq (Join-Path $repo ('.local/core-source-' + $profile.version)) -and
        $profile.runtimeRoot -ieq (Join-Path $repo ('.local/core-' + $profile.version)) -and
        $profile.provenanceLeaf -ceq '.development-provenance.json') 'Active profiles must use separate local source/runtime/provenance'
}
$cases = $profiles.Count + $unsupported.Count + 2
# Read fresh production parameter declarations, never run their top-level launch logic.
foreach ($leaf in @('Start-Client.ps1', 'Start-CoreDevelopmentServer.ps1', 'Prepare-CoreDevelopmentRuntime.ps1', 'Test-ClientPackage.ps1')) {
    $parameterTokens = $null; $parameterErrors = $null
    $parameterAst = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo ('scripts/' + $leaf)), [ref]$parameterTokens, [ref]$parameterErrors)
    Assert-True ($parameterErrors.Count -eq 0) ('Profile consumer failed to parse: ' + $leaf)
    $parameters = @($parameterAst.ParamBlock.Parameters | Where-Object { $_.Name.VariablePath.UserPath -ceq 'CoreVersion' })
    Assert-True ($parameters.Count -eq 1 -and $parameters[0].DefaultValue.SafeGetValue() -ceq $current.version) ('Profile consumer must explicitly default to 49.4: ' + $leaf)
    $validation = @($parameters[0].Attributes | Where-Object { $_.TypeName.Name -ceq 'ValidateSet' })
    $allowed = @($validation.PositionalArguments | ForEach-Object { $_.SafeGetValue() })
    $expectedVersions = $profiles.version
    Assert-True ($validation.Count -eq 1 -and ($allowed -join ',') -ceq ($expectedVersions -join ',')) ('Unexpected Core version choices in ' + $leaf)
    $hostScript = $leaf -in @('Prepare-CoreDevelopmentRuntime.ps1', 'Start-CoreDevelopmentServer.ps1')
    $standalone = @($parameterAst.ParamBlock.Parameters | Where-Object { $_.Name.VariablePath.UserPath -ceq 'Standalone496' })
    Assert-True ($standalone.Count -eq 0) "Unexpected standalone host switch in $leaf"
    # The param extent excludes CmdletBinding. Retain it so unknown switches cannot pass as positional arguments.
    $parametersText = $parameterAst.ParamBlock.Attributes[0].Extent.Text + [Environment]::NewLine +
        $parameterAst.ParamBlock.Extent.Text + [Environment]::NewLine
    $bind = [scriptblock]::Create($parametersText + '$CoreVersion')
    $arguments = if ($leaf -ceq 'Test-ClientPackage.ps1') {
        @{ClientExecutable='unused.exe'}
    } elseif ($leaf -ceq 'Prepare-CoreDevelopmentRuntime.ps1') {
        @{PythonExecutable='unused.exe'; ReferenceCoreRoot='unused'}
    } else { @{} }
    Assert-True ((& $bind @arguments) -ceq $current.version) "Unexpected default binding in $leaf"
    foreach ($version in $unsupported) {
        $rejected = $false
        try { & $bind @arguments -CoreVersion $version | Out-Null }
        catch [Management.Automation.ParameterBindingException] { $rejected = $_.Exception.ParameterName -ceq 'CoreVersion' }
        Assert-True $rejected "Unsupported CoreVersion $version accepted by $leaf"
        $cases++
    }
    if ($leaf -ceq 'Test-ClientPackage.ps1') {
        # Load only the watchdog helpers and evaluate the argument list with inert paths.
        foreach ($name in 'Get-PackageTimeoutSeconds', 'Get-PackageStopGraceSeconds', 'Assert-PackageDeadline') {
            $definitions = @($parameterAst.FindAll({ param($node)
                $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -ceq $name
            }, $false))
            Assert-True ($definitions.Count -eq 1) "Expected one package helper named $name"
            . ([scriptblock]::Create($definitions[0].Extent.Text))
        }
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
                Assert-True ($flags.Count -eq 1 -and $flags[0] -ceq "-WarhammerCoreVersion=$CoreVersion") ("Unexpected $Mode package profile for $CoreVersion")
                Assert-True ($arguments -ccontains '-NullRHI' -and $arguments -ccontains '-RenderOffScreen' -and
                    $arguments -ccontains ('-ExecCmds=Automation RunTests ' + $selector)) 'Package automation arguments changed'
                $limit = if ($Mode -eq 'Resources') { 120 } elseif ($CoreVersion -ceq '49.6.0') { 720 } else { 240 }
                if ($Mode -eq 'Core') {
                    $expectedGrace = if ($CoreVersion -ceq '49.6.0') { 15 } else { 5 }
                    Assert-True ((Get-PackageStopGraceSeconds $CoreVersion) -eq $expectedGrace) "Wrong owned host grace for $CoreVersion"
                }
                $record = [ordered]@{
                    timeoutSeconds = Get-PackageTimeoutSeconds $Mode $CoreVersion
                    over240Seconds = $false; nativeWaitSeconds = $null
                }
                Assert-True ($record.timeoutSeconds -is [int] -and $record.timeoutSeconds -eq $limit) "Expected $limit seconds for $Mode $CoreVersion"
                if ($limit -gt 240) {
                    # ReopenSessionAction can still be running as the batch crosses the old deadline.
                    Assert-PackageDeadline $record 240
                    Assert-True (!$record.over240Seconds) 'Marked a Core 49.6 overrun at exactly 240 seconds'
                    Assert-PackageDeadline $record 240.09
                    Assert-True $record.over240Seconds 'Missed the Core 49.6 overrun at 240.09 seconds'
                    Assert-PackageDeadline $record 420.09
                }
                Assert-PackageDeadline $record $limit
                Assert-True ($record.over240Seconds -eq ($limit -gt 240)) "Wrong marker at the $Mode $CoreVersion deadline"
                $failure = $null
                $late = $limit + 0.09
                try { Assert-PackageDeadline $record $late } catch { $failure = $_ }
                Assert-True ($failure -and $failure.Exception.Message -ceq 'Native automation exceeded its time budget.') `
                    "Expected timeout past $limit seconds for $Mode $CoreVersion"
                Assert-True ($record.nativeWaitSeconds -eq $late) "Missing final wait sample for $Mode $CoreVersion"
                Assert-True ($record.over240Seconds -eq ($late -gt 240)) "Wrong marker after the $Mode $CoreVersion deadline"
                $cases++
            }
        }
    }
    if ($hostScript) {
        $bindings = @($parameterAst.FindAll({ param($node) $node -is [Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -ceq '$runtimeProfile' }, $true))
        Assert-True ($bindings.Count -eq 1 -and $bindings[0].Right.Extent.Text -ceq 'Get-CoreRuntimeProfile $CoreVersion') ('Profile consumer must bind the requested profile: ' + $leaf)
        # All consumers after selection must read the resolved profile instead.
        $inputUses = @($parameterAst.FindAll({ param($node)
            $node -is [Management.Automation.Language.VariableExpressionAst] -and $node.VariablePath.UserPath -ieq 'CoreVersion' -and
                $node.Extent.StartOffset -ge $bindings[0].Extent.EndOffset
        }, $true))
        Assert-True ($inputUses.Count -eq 0) "Unexpected reuse of the CoreVersion parameter in $leaf"
        $select = [scriptblock]::Create($parametersText + $bindings[0].Right.Extent.Text)
        foreach ($profile in $profiles) {
            Assert-True ((& $select @arguments -CoreVersion $profile.version).commit -ceq $profile.commit) "Wrong $leaf selection for $($profile.version)"
            $cases++
        }
        foreach ($switchValue in @($true, $false)) {
            $rejected = $false
            try { $null = & $select @arguments -Standalone496:$switchValue }
            catch [Management.Automation.ParameterBindingException] { $rejected = $_.Exception.ParameterName -ceq 'Standalone496' }
            Assert-True $rejected "Retired standalone host option accepted by $leaf"
            $cases++
        }
    }
    $cases++
}
# Exercise the Managed reader directly without launching a host.
$tokens = $null; $errors = $null
$server = [Management.Automation.Language.Parser]::ParseFile((Join-Path $repo 'scripts/Start-CoreDevelopmentServer.ps1'), [ref]$tokens, [ref]$errors)
$readers = @($server.FindAll({ param($node)
    $node -is [Management.Automation.Language.AssignmentStatementAst] -and $node.Left.Extent.Text -ceq '$provenance'
}, $true))
Assert-True ($errors.Count -eq 0 -and $readers.Count -eq 1 -and
    $readers[0].Right.Extent.Text -ceq 'ConvertFrom-CoreRuntimeProvenance $json $runtimeProfile $basePython') 'Expected the Managed runtime provenance reader'
foreach ($runtimeProfile in $profiles) {
    $CoreVersion = $runtimeProfile.version
    $expectedCommit = $runtimeProfile.commit
    $expectedBuild = $runtimeProfile.build
    $runtime = $runtimeProfile.runtimeRoot
    $basePython = Join-Path $repo 'synthetic/python.exe'
    $valid = @{
        status = 'INSTALLED_RUNTIME_PASS'; contractVersion = $CoreVersion; coreCommit = $expectedCommit
        runtimeBuildId = $expectedBuild; runtimeResourceCount = $runtimeProfile.resourceCount
        runtimeRoot = $runtime; referenceUnchanged = $true
        schemaVersion = 1; sourceRoot = $runtimeProfile.sourceRoot
        basePython = $basePython; pythonSha256 = 'A' * 64; basePythonSha256 = 'B' * 64
    }
    foreach ($count in @([int]$runtimeProfile.resourceCount, [long]$runtimeProfile.resourceCount)) {
        $provenance = $valid.Clone()
        $provenance.runtimeResourceCount = $count
        Assert-CoreRuntimeProvenance $provenance $runtimeProfile $basePython
        $cases++
    }
    $json = ConvertTo-Json -InputObject $valid -Compress
    $parsed = ConvertFrom-CoreRuntimeProvenance $json $runtimeProfile $basePython
    Assert-True ($parsed -is [Collections.IDictionary] -and $parsed.sourceRoot -ceq $runtimeProfile.sourceRoot -and
        $parsed.pythonSha256 -ceq $valid.pythonSha256 -and $parsed.basePythonSha256 -ceq $valid.basePythonSha256) "Invalid parsed profile for $CoreVersion"
    $cases++
    foreach ($invalid in @("[$json]", '[]', 'null', '1')) {
        $failure = $null
        try { $null = ConvertFrom-CoreRuntimeProvenance $invalid $runtimeProfile $basePython } catch { $failure = $_ }
        Assert-True ($failure -and $failure.Exception.Message -ceq 'Expected a Core provenance object.') "Expected a JSON object for $CoreVersion"
        $cases++
    }
    $otherVersion = if ($CoreVersion -ceq $preview.version) { $setup.version } else { $preview.version }
    foreach ($key in 'contractVersion', 'ContractVersion', 'contract\u0056ersion') {
        $duplicate = '{"' + $key + '":"' + $otherVersion + '",' + $json.Substring(1)
        $failure = $null
        try { $null = ConvertFrom-CoreRuntimeProvenance $duplicate $runtimeProfile $basePython } catch { $failure = $_ }
        Assert-True ($failure -and $failure.Exception.Message -ceq 'Duplicate Core provenance field.') "Expected rejection of duplicate $key for $CoreVersion"
        $cases++
    }
    foreach ($field in 'basePython','sourceRoot','schemaVersion','pythonSha256','basePythonSha256') {
        $missing = $valid.Clone()
        $missing.Remove($field)
        $failure = $null
        try { $null = ConvertFrom-CoreRuntimeProvenance (ConvertTo-Json -InputObject $missing -Compress) $runtimeProfile $basePython } catch { $failure = $_ }
        Assert-True ($failure -and $failure.Exception.Message -ceq 'Prepared Core version or provenance type differs.') "Missing $field for $CoreVersion"
        $cases++
    }
    $badValues = @(
        @{ basePython = Join-Path $repo 'other/python.exe' }
        @{ basePython = @($basePython) }
        @{ basePython = $basePython + [char]0 }
        @{ schemaVersion = 2; pythonSha256 = 'ABCDE'; basePythonSha256 = 'Z' * 64 }
        @{ schemaVersion = '1'; runtimeResourceCount = [double]$runtimeProfile.resourceCount }
        @{ schemaVersion = @(1); sourceRoot = @($valid.sourceRoot); pythonSha256 = @($valid.pythonSha256); basePythonSha256 = @($valid.basePythonSha256) }
        @{ status = 'PREPARATION_FAILED'; referenceUnchanged = $false }
        # Change each identity independently. A culture-sensitive comparison can ignore U+0000.
        @{
            status = $valid.status + [char]0; contractVersion = $CoreVersion + [char]0
            coreCommit = $expectedCommit + [char]0; runtimeBuildId = $expectedBuild + [char]0
            sourceRoot = $valid.sourceRoot + [char]0; runtimeRoot = $runtime + [char]0
        }
        @{
            status = @($valid.status); contractVersion = @($CoreVersion); coreCommit = @($expectedCommit)
            runtimeBuildId = @($expectedBuild); runtimeResourceCount = [string]$runtimeProfile.resourceCount
            runtimeRoot = @($runtime); referenceUnchanged = 'false'
        }
        # A retired installation must not satisfy any part of an active identity.
        @{
            contractVersion = '49.3.0'; coreCommit = 'c343c5b43614dfe6b2c42a50818c38dbdf8d98d1'
            runtimeBuildId = 'warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f'
            runtimeResourceCount = 3480; runtimeRoot = Join-Path $repo '.local/core-49.3.0'
            sourceRoot = Join-Path $repo '.local/core-source-49.3.0'
        }
        foreach ($other in $profiles) {
            if ($other.version -ceq $CoreVersion) { continue }
            @{
                contractVersion = $other.version; coreCommit = $other.commit; runtimeBuildId = $other.build
                runtimeResourceCount = $other.resourceCount; runtimeRoot = $other.runtimeRoot; sourceRoot = $other.sourceRoot
            }
        }
    )
    foreach ($bad in $badValues) {
        foreach ($field in $bad.Keys) {
            $provenance = $valid.Clone()
            $provenance[$field] = $bad[$field]
            $failure = $null
            try { $null = ConvertFrom-CoreRuntimeProvenance (ConvertTo-Json -InputObject $provenance -Compress) $runtimeProfile $basePython } catch { $failure = $_ }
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
