# Core 49.5.0 development host

## Compatibility review

The [upstream change](https://github.com/SobolGaming/Warhammer_40k_AI/compare/743670faed17002c2dfbb846c682e4aa34f8c23e...5429e04139c7378ed6e5e95ee0ec537a90f53a95) spans five commits and 245 files. The new reference is [`5429e04`](https://github.com/SobolGaming/Warhammer_40k_AI/commit/5429e04139c7378ed6e5e95ee0ec537a90f53a95) from 2026-12-21. The [Core build manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/src/warhammer40k_core/_engine_build_manifest.json) lists 3,549 resources, up 37 from 49.4.0. I checked the normalized lengths and SHA-256 digests of all 3,549 resources, including 27 packaged schemas. Recomputing the [build identity](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/src/warhammer40k_core/build_identity.py) gave `warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326`. The package configuration, dependency lock and development server launcher are unchanged. Installed runtime checks are separate.

The [contract manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/contracts/manifest.json) still binds 99 examples to the same schemas. All 187 hashes on each side matched after converting the compatibility policy's CRLF line endings to LF. No schema changed. The only [OpenAPI](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/contracts/openapi.yaml) edit was the version. Both session creation examples retained their digests. The client’s standard [session-create.json](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/contracts/examples/sessions/session-create.json) has SHA-256 `e42a429ece3ad10ad4710cc351ade3308de10eb02992264a72960e7157fe87b3`. Identical fixture bytes do not establish that an active session may change runtimes.

| Core contract | 49.4.0 | 49.5.0 |
| --- | ---: | ---: |
| Registered decisions | 94 | 96 |
| Registered finite choices | 79 | 81 |
| Parameterized decisions | 15 | 15 |
| Known external tokens | 96 | 98 |
| Interaction examples | 106 | 108 |
| Interaction kinds | 13 | 13 |
| Proposal kinds | 21 | 21 |
| Parameterized payload kinds | 26 | 26 |
| Live scenarios | 4 | 4 |

The [two new families](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/contracts/examples/decisions/family-coverage.json) have envelope coverage only. The [adapter contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/docs/ADAPTER_DECISION_CONTRACT.md) defines their actual behavior.

- `select_command_bodyguard_revival` gives the owner a Harmonic Alignment opportunity. Show the public context to both players and restrict return or decline to the actor. A return uses Core's D3 and may require a model choice and `submit_healing_revival_placement`. Unreal still needs this placement path.
- `select_fight_completion_option` offers Gift of Chaos at the end of a fight. The actor must select a target. There is no CP charge. Core resolves Leadership and any D3 damage. Do not create a decline option.

Keep player and spectator support separate. Audit every version guard, including target and command checks, before enabling a new client profile. A dedicated host test does not authorize gameplay controls. Keep 49.3.0 as default, 49.4.0 opt-in and earlier proof profiles intact.

## Reaching the new decisions

The standard sample game and Two Warlords lack the required units. These are candidate public routes from the pinned source. Neither has live acceptance yet. Use the public army muster and catalog fields in a new session as in the [pledge preparation helper](../../tests/migration/prepare_p5_pledge494.py). Check admission before asking the client to play a new roster. Preserve trials where a required roll or casualty did not occur.

- [Gift of Chaos](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/src/warhammer40k_core/engine/faction_content/warhammer_40000_11th/chaos_daemons/detachments/shadow_legion/gift.py) needs the Shadow Legion Sorcerer to score a qualifying Psychic hit on an enemy that remains in play. Try a surviving solo enemy first. Verify the required target and engine outcome on both views.
- [Harmonic Alignment](https://github.com/SobolGaming/Warhammer_40k_AI/blob/5429e04139c7378ed6e5e95ee0ec537a90f53a95/src/warhammer40k_core/engine/command_bodyguard_revival.py) needs a surviving Infernal Enrapturess leading Daemonettes with a destroyed Bodyguard at the owner’s Command opportunity. This requires a separate extension to attached deployment first. The proposed group has 11 models in two components. [The editor](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.h) currently permits five members and [the reader](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp) accepts one component. Verify membership, viewer privacy, proposal identity and real placement before trying to exercise revival.

## Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,010,369,798 bytes. The executable SHA-256 is `c194ea9fa14b19c25b30b0f02b1a48186ad9a4a833543b95a269fc62efd54d26`. From a new PowerShell 7 shell, use this verified PR #172 copy with the new launcher scripts and no separate host.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6save\30fdd27\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

## Setup

Use Windows x64 and fresh PowerShell 7 shells. Follow the [49.3.0 preparation and build guide](../development/p6-compact-actions.md#prepare-and-compile) first for the existing default runtime, Python 3.14, Git, uv, UE 5.8.3 and the complete copied Game. Close any earlier test host. Keep port 19159 free. No client executable changes in this milestone.

## One-time opt-in preparation

Use an ordinary reference checkout containing the exact object. This example keeps it under ignored development storage. For a fresh clone, use GitHub access through the usual credential manager. Leave an existing reference in place. Run only when both `.local/core-source-49.5.0` and `.local/core-49.5.0` are absent. Preparation requires fresh destinations and never replaces earlier versions.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ref = Join-Path (Get-Location).Path '.local/development/reference-5429e04'
$pin = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
if (!(Test-Path -LiteralPath $ref)) {
    git clone --no-checkout https://github.com/SobolGaming/Warhammer_40k_AI.git $ref
    if ($LASTEXITCODE) { throw 'Reference clone failed.' }
    git -C $ref -c core.autocrlf=false checkout --detach $pin
    if ($LASTEXITCODE) { throw 'Reference checkout failed.' }
}
if ((git -C $ref rev-parse HEAD) -cne $pin -or $LASTEXITCODE) { throw 'Check the reference commit.' }
$python = & ./.local/core-49.3.0/Scripts/python.exe -I -B -c 'import os, sys; print(os.path.realpath(sys._base_executable))'
if ($LASTEXITCODE) { throw 'Check Python 3.14.' }
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion 49.5.0 -ReferenceCoreRoot $ref -PythonExecutable $python
```

Expect `INSTALLED_RUNTIME_PASS`. Verify the receipt in `.local/core-49.5.0/.development-provenance.json`, its reference-unchanged flag, the identity above and a clean prepared source. The preparation verifies the installed package in isolation. Keep the full results private.

## Automated controls and host checks

From the repository root run each of the following. Inspect every PASS result. The Python launcher checks use the system Python on Windows. Linux remains untested.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
foreach ($test in 'CoreRuntimeProfiles','StartClient','CoreStartupControls','CoreDevelopmentCredentials','CoreStopControls','ClientPackageGuards','DelayedSpectator') {
    & "./tests/migration/Test-$test.ps1"
}
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Fixture controls failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Python launcher tests failed.' }
```

Use a separate terminal for the following check. Managed verifies the installed package before serving. Attach checks authenticated catalog access to the existing host. Its receipt must leave service identity unverified. Stop only with the Managed receipt. Exit the shell to discard development credentials.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$server = $null
try {
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.5.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check owned startup.' }
    $owned = Get-Content -Raw -LiteralPath $server.receiptPath | ConvertFrom-Json
    if ($owned.contractVersion -cne '49.5.0' -or $owned.coreCommit -cne '5429e04139c7378ed6e5e95ee0ec537a90f53a95' -or $owned.runtimeResourceCount -ne 3549 -or $owned.runtimeBuildId -cne 'warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326') { throw 'Unexpected host identity.' }
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.5.0 -Endpoint 'http://127.0.0.1:19159/'
    $check = Get-Content -Raw -LiteralPath $probe.receiptPath | ConvertFrom-Json
    if ($probe.owned -or $probe.status -cne 'ATTACHED_HEALTHY' -or $check.serviceIdentity -cne 'NOT_VERIFIED_BY_ATTACHMENT') { throw 'Check attachment.' }
    $null = Get-Process -Id $server.pid -ErrorAction Stop
    $probe | Select-Object status, owned
} finally {
    if ($server -and $server.owned) {
        $closed = & ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $server.receiptPath -GraceSeconds 15
        if ($closed.status -cne 'STOPPED' -or $closed.forcedTermination) { throw 'Check owner cleanup.' }
        $closed | Select-Object status, forcedTermination
    }
}
```

[Automated checks](../plans/evidence/2026-12-22-core495-native.json) and [P10-R495-V1](../plans/evidence/2026-12-22-core495-visible.json) passed. Reproduction is optional.

## P10-R495-V1 — Verify default play

Use the [complete build and copy procedure](../development/p6-saved-preferences.md#prepare-and-compile) on the unchanged Windows x64 game from PR #172. Use these new scripts and the copied nested executable in a fresh PowerShell 7 terminal. Leave the prepared 49.5.0 host stopped. Use free port 19159.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$exe = (Get-Content -LiteralPath ./.local/p6save-client-executable.txt -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -Port 19159 -ClientExecutable $exe
```

1. Choose **Create a game** once. Check the first acting player, available setup choices and both public rosters. Open Session and check the last HTTP response. Do not answer the opening decision.
2. Refresh once. Confirm the same decision is available to the same player and that neither side spent CP. Close normally. Verify the Managed receipt shows 49.3.0, STOPPED and no forced termination.
3. This is a blocking default regression. Codex records UTC, tester, script and package revisions, package hash, Core identity, private screenshots, observed outcomes and cleanup. Use one window for up to ten minutes. No human approval is required.
