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
