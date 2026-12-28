# Exact development snapshots, not a claim of interchangeable sessions.
function Get-CoreRuntimeProfile {
    param([ValidateSet('49.6.0', '49.5.0', '49.4.0', '49.3.0', '46.0.0', '44.5.0', '44.3.33')][string]$Version = '49.3.0')
    $repository = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    if ($Version -eq '44.3.33') {
        return [pscustomobject]@{
            version = $Version
            commit = '5f509724da25a2f6ded0c2739a8e7c84bdf59c91'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:65fc8414407ae5d6a8ea779c8e737a22733459094db679a160c60f6e2129f96a'
            resourceCount = 3116
            sourceRoot = [IO.Path]::GetFullPath((Join-Path $repository '../Warhammer_40k_AI'))
            runtimeRoot = Join-Path $repository '.local/core-44.3.33'
            provenanceLeaf = '.e01-provenance.json'
            legacyProvenance = $true
        }
    }
    if ($Version -eq '44.5.0') {
        return [pscustomobject]@{
            version = $Version
            commit = '4f9bef0df2fb974d1285232a1009b8781926361d'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba'
            resourceCount = 3130
            sourceRoot = Join-Path $repository '.local/core-source-44.5.0'
            runtimeRoot = Join-Path $repository '.local/core-44.5.0'
            provenanceLeaf = '.development-provenance.json'
            legacyProvenance = $false
        }
    }
    if ($Version -eq '46.0.0') {
        return [pscustomobject]@{
            version = $Version
            commit = 'fc52e9166ff6380b606269ce362f4f1cbc6a2835'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:ae914a56833e43a3bbf086730b354c7a18673ccc15ca93e4b474347b95380f19'
            resourceCount = 3256
            sourceRoot = Join-Path $repository '.local/core-source-46.0.0'
            runtimeRoot = Join-Path $repository '.local/core-46.0.0'
            provenanceLeaf = '.development-provenance.json'
            legacyProvenance = $false
        }
    }
    # Opt-in player preview through secondary selection only. No delayed observers.
    if ($Version -eq '49.6.0') {
        return [pscustomobject]@{
            version = $Version
            commit = '275cd2ffc4c140373a54a3c5062a9801fdf471a0'
            build = 'warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd'
            resourceCount = 3617
            sourceRoot = Join-Path $repository '.local/core-source-49.6.0'
            runtimeRoot = Join-Path $repository '.local/core-49.6.0'
            provenanceLeaf = '.development-provenance.json'
            legacyProvenance = $false
        }
    }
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
            legacyProvenance = $false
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
            legacyProvenance = $false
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
        legacyProvenance = $false
    }
}

function Assert-CoreRuntimeProvenance {
    param([Collections.IDictionary]$Record, $Profile)
    # PowerShell string comparisons can ignore embedded NULs and other characters.
    $exact = [StringComparer]::Ordinal
    if ($Record['status'] -isnot [string] -or !$exact.Equals($Record['status'], 'INSTALLED_RUNTIME_PASS') -or
        $Record['coreCommit'] -isnot [string] -or !$exact.Equals($Record['coreCommit'], $Profile.commit) -or
        $Record['runtimeBuildId'] -isnot [string] -or !$exact.Equals($Record['runtimeBuildId'], $Profile.build)) {
        throw 'Prepared Core runtime provenance differs.'
    }
    if (!$Profile.legacyProvenance) {
        # Check the original JSON types before PowerShell can unwrap single-element arrays.
        foreach ($field in 'contractVersion','runtimeRoot','sourceRoot','pythonSha256','basePythonSha256') {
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
            !$paths.Equals($Record['sourceRoot'], $Profile.sourceRoot) -or $Record['referenceUnchanged'] -isnot [bool] -or
            $Record['pythonSha256'] -cnotmatch '\A[A-F0-9]{64}\z' -or $Record['basePythonSha256'] -cnotmatch '\A[A-F0-9]{64}\z') {
            throw 'Prepared Core version or provenance type differs.'
        }
        if ($Record['runtimeResourceCount'] -ne $Profile.resourceCount -or !$Record['referenceUnchanged'] -or
            !$paths.Equals($Record['runtimeRoot'], $Profile.runtimeRoot)) {
            throw 'Prepared runtime resource/path provenance differs.'
        }
    }
}

function ConvertFrom-CoreRuntimeProvenance {
    param([string]$Json, $Profile)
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
    Assert-CoreRuntimeProvenance $record $Profile
    return $record
}
