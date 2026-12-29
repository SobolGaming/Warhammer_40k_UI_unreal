# Exact development snapshots, not a claim of interchangeable sessions.
function Get-CoreRuntimeProfile {
    param([ValidateSet('49.5.0', '49.4.0', '49.3.0')][string]$Version = '49.3.0')
    $repository = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    # Player setup is opt-in. Delayed observers stay on 49.3.0 or 49.4.0.
    if ($Version -eq '49.5.0') {
        return [pscustomobject]@{
            version = $Version
            commit = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326'
            resourceCount = 3549
            sourceRoot = Join-Path $repository '.local/core-source-49.5.0'
            runtimeRoot = Join-Path $repository '.local/core-49.5.0'
            provenanceLeaf = '.development-provenance.json'
        }
    }
    # Opt-in development profile. The default remains 49.3.0.
    if ($Version -eq '49.4.0') {
        return [pscustomobject]@{
            version = $Version
            commit = '743670faed17002c2dfbb846c682e4aa34f8c23e'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021'
            resourceCount = 3512
            sourceRoot = Join-Path $repository '.local/core-source-49.4.0'
            runtimeRoot = Join-Path $repository '.local/core-49.4.0'
            provenanceLeaf = '.development-provenance.json'
        }
    }
    return [pscustomobject]@{
        version = $Version
        commit = 'c343c5b43614dfe6b2c42a50818c38dbdf8d98d1'
        build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f'
        resourceCount = 3480
        sourceRoot = Join-Path $repository '.local/core-source-49.3.0'
        runtimeRoot = Join-Path $repository '.local/core-49.3.0'
        provenanceLeaf = '.development-provenance.json'
    }
}

# An isolated host probe cannot extend the integrated client version list.
function Get-CoreDevelopmentHostProfile {
    param([string]$Version, [System.Collections.IDictionary]$Options)
    if (!$Options.ContainsKey('Standalone496')) { return Get-CoreRuntimeProfile $Version }
    if (!$Options['Standalone496'] -or $Options.ContainsKey('CoreVersion')) {
        throw 'Select the standalone 49.6.0 host alone, without CoreVersion.'
    }
    $repository = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    return [pscustomobject]@{
        version = '49.6.0'
        commit = '275cd2ffc4c140373a54a3c5062a9801fdf471a0'
        build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd'
        resourceCount = 3617
        sourceRoot = Join-Path $repository '.local/core-source-49.6.0'
        runtimeRoot = Join-Path $repository '.local/core-49.6.0'
        provenanceLeaf = '.development-provenance.json'
    }
}

function Assert-CoreRuntimeProvenance {
    param([Collections.IDictionary]$Record, $Profile, [string]$BasePython)
    # PowerShell string comparisons can ignore embedded NULs and other characters.
    $exact = [StringComparer]::Ordinal
    if ($Record['status'] -isnot [string] -or !$exact.Equals($Record['status'], 'INSTALLED_RUNTIME_PASS') -or
        $Record['coreCommit'] -isnot [string] -or !$exact.Equals($Record['coreCommit'], $Profile.commit) -or
        $Record['runtimeBuildId'] -isnot [string] -or !$exact.Equals($Record['runtimeBuildId'], $Profile.build)) {
        throw 'Prepared Core runtime provenance differs.'
    }
    # Check the original JSON types before PowerShell can unwrap single-element arrays.
    foreach ($field in 'contractVersion','runtimeRoot','sourceRoot','basePython','pythonSha256','basePythonSha256') {
        if ($Record[$field] -isnot [string]) { throw 'Prepared Core version or provenance type differs.' }
    }
    foreach ($field in 'schemaVersion','runtimeResourceCount') {
        if ($Record[$field] -isnot [int] -and $Record[$field] -isnot [long]) {
            throw 'Prepared Core version or provenance type differs.'
        }
    }
    # The installation records the prepared source, even when launching from another clean checkout of the same commit.
    $paths = if ($IsWindows) { [StringComparer]::OrdinalIgnoreCase } else { $exact }
    if ($Record['schemaVersion'] -ne 1 -or !$exact.Equals($Record['contractVersion'], $Profile.version) -or
        ![IO.Path]::IsPathFullyQualified($BasePython) -or !$paths.Equals($Record['basePython'], $BasePython) -or
        !$paths.Equals($Record['sourceRoot'], $Profile.sourceRoot) -or $Record['referenceUnchanged'] -isnot [bool] -or
        $Record['pythonSha256'] -cnotmatch '\A[A-F0-9]{64}\z' -or $Record['basePythonSha256'] -cnotmatch '\A[A-F0-9]{64}\z') {
        throw 'Prepared Core version or provenance type differs.'
    }
    if ($Record['runtimeResourceCount'] -ne $Profile.resourceCount -or !$Record['referenceUnchanged'] -or
        !$paths.Equals($Record['runtimeRoot'], $Profile.runtimeRoot)) {
        throw 'Prepared runtime resource/path provenance differs.'
    }
}

function ConvertFrom-CoreRuntimeProvenance {
    param([string]$Json, $Profile, [string]$BasePython)
    # ConvertFrom-Json collapses duplicate keys. Check the decoded field names first.
    $document = [System.Text.Json.JsonDocument]::Parse($Json)
    try {
        if ($document.RootElement.ValueKind -ne [System.Text.Json.JsonValueKind]::Object) {
            throw 'Expected a Core provenance object.'
        }
        $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
        foreach ($field in $document.RootElement.EnumerateObject()) {
            if (!$names.Add($field.Name)) { throw 'Duplicate Core provenance field.' }
        }
    } finally {
        $document.Dispose()
    }
    $record = ConvertFrom-Json -InputObject $Json -AsHashtable -Depth 100 -NoEnumerate -ErrorAction Stop
    if ($record -isnot [Collections.IDictionary]) { throw 'Expected a Core provenance object.' }
    Assert-CoreRuntimeProvenance $record $Profile $BasePython
    return $record
}
