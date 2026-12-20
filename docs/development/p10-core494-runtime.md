# Core 49.4.0 development host

Use Windows x64 and fresh PowerShell 7 shells. Follow the [49.3.0 preparation and build guide](../development/p6-compact-actions.md#prepare-and-compile) first for the existing default runtime, Python 3.14, Git, uv, UE 5.8.3 and the complete copied Game. Close any earlier test host. Keep port 19159 free. No client executable changes in this milestone.

## One-time opt-in preparation

Use an ordinary reference checkout containing the exact object. This example keeps it under ignored development storage. For a fresh clone, use GitHub access through the usual credential manager. Leave an existing reference in place. Run only when both `.local/core-source-49.4.0` and `.local/core-49.4.0` are absent. Preparation requires fresh destinations and never replaces earlier versions.

```powershell
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ref = Join-Path (Get-Location).Path '.local/development/reference-743670f'
$pin = '743670faed17002c2dfbb846c682e4aa34f8c23e'
if (!(Test-Path -LiteralPath $ref)) {
    git clone --no-checkout https://github.com/SobolGaming/Warhammer_40k_AI.git $ref
    if ($LASTEXITCODE) { throw 'Reference clone failed.' }
    git -C $ref -c core.autocrlf=false checkout --detach $pin
    if ($LASTEXITCODE) { throw 'Reference checkout failed.' }
}
if ((git -C $ref rev-parse HEAD) -cne $pin -or $LASTEXITCODE) { throw 'Check the reference commit.' }
$python = & ./.local/core-49.3.0/Scripts/python.exe -I -B -c 'import os, sys; print(os.path.realpath(sys._base_executable))'
if ($LASTEXITCODE) { throw 'Check Python 3.14.' }
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion 49.4.0 -ReferenceCoreRoot $ref -PythonExecutable $python
```

Expect `INSTALLED_RUNTIME_PASS`. Verify the receipt in `.local/core-49.4.0/.development-provenance.json`, its reference-unchanged flag, the identity below and a clean prepared source. The preparation verifies the installed package in isolation. Keep the full results private.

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
    $server = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -CoreVersion 49.4.0 -Port 19159
    if (!$server.owned -or $server.status -cne 'READY') { throw 'Check owned startup.' }
    $owned = Get-Content -Raw -LiteralPath $server.receiptPath | ConvertFrom-Json
    if ($owned.contractVersion -cne '49.4.0' -or $owned.coreCommit -cne '743670faed17002c2dfbb846c682e4aa34f8c23e' -or $owned.runtimeResourceCount -ne 3512 -or $owned.runtimeBuildId -cne 'warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021') { throw 'Unexpected host identity.' }
    $probe = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/'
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

## P10-R494-V1 — Check the existing default

Codex runs this merge-blocking graphical regression on Windows x64 with the PR #92 executable and the new host scripts. The [complete build and copy procedure](../development/p6-compact-actions.md#prepare-and-compile) can reproduce the package. For the verified copy on this machine run the following in a fresh PowerShell 7 shell.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6compact\3699249\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

1. In one window, connect and create a disposable game once. Let startup finish. Check the first active player, issued setup choices, roster and session status. Keep this choice unanswered.
2. Refresh once and verify the same decision remains available without an identity error. Close normally within ten minutes. Verify the matching owned host receipt says 49.3.0, STOPPED and no forced termination.
3. Record tester, UTC time, script revision, package hash, Core identity, visible results, private captures and cleanup. Retain failures. No human judgment is required. Client sessions on 49.4.0 are deferred to P10-C494.

## Core 49.4.0 source delta for Unreal

This compares [Core 49.3.0 through 49.4.0](https://github.com/SobolGaming/Warhammer_40k_AI/compare/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1...743670faed17002c2dfbb846c682e4aa34f8c23e), eight commits and 195 changed files. The target is `743670faed17002c2dfbb846c682e4aa34f8c23e` (#873, 2026-12-20 04:48:24 UTC). This review covers Git objects only. The canonical migration plan owns adoption, runtime results and acceptance.

## Exact identity and public contract

The [build manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/_engine_build_manifest.json) declares 3,512 resources, up from 3,480, and build ID `warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021`. A read-only comparison verified each listed length and digest against normalized Git content, including the 27 schemas mapped from `contracts/schemas` by [wheel configuration](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/pyproject.toml). Recomputing the [fingerprint](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/build_identity.py) from schema version, algorithm and ordered resources matched. All 187 [contract manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/manifest.json) hashes matched after universal newline normalization. The package specification, lockfile and development server entry point have no diff. Verify the installed tree independently.

[OpenAPI](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/openapi.yaml) changes only its version. All 27 schema IDs and 99 example bindings remain stable. Only [proposal-payload.schema.json](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/schemas/proposal-payload.schema.json) changes under schemas. The [family inventory](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/examples/decisions/family-coverage.json) still has 94 registered decisions (79 finite and 15 parameterized), one nested finite token and one redaction token. The manifest still counts 13 interaction kinds, 21 proposal kinds, 26 parameterized payload kinds and four live decision scenarios. These counts measure upstream coverage, independent of which workflows Unreal implements.

Ten canonical examples change. Only `parameterized:stratagem_target_binding` differs among the 106 [interaction cases](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/examples/decisions/interaction-conformance.json). The [proposal example](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/examples/decisions/proposals/stratagem_target_binding.json) equals the [parameterized example’s payload](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/examples/decisions/parameterized/stratagem_target_binding.json). Created metadata, started command, command outcome and three support profiles update version fields. Persistence also refreshes dependent commitments and hashes. [Session creation](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/examples/sessions/session-create.json) remains identical at 225,070 bytes, SHA-256 `e42a429ece3ad10ad4710cc351ade3308de10eb02992264a72960e7157fe87b3`. Check its staged path and provenance in `LiveCoreRuntimeData.cpp` and the package verifier even though the bytes match.

## Player actions repaired upstream

[Core #871 HTTP controls](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/infrastructure/adapters/unit/test_http_charge_and_stratagem_windows.py) cover two previously blocked submission paths. Preserve the historical 49.3.0 failures. Prove each new path on a fresh exact-build session.

- **Charge Move (#867, P4-CH2).** The [Charge contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/ADAPTER_DECISION_CONTRACT.md#L3189-L3202) makes `witness` optional in the schema. Offer no move only for an issued proposal with no mandatory targets. Respect the optional `charge_move_required_target_unit_instance_ids` constraint. A short roll can instead produce `charge_no_move_possible` with no proposal. Keep that automatic outcome separate from the player’s decision, and never infer a decline from a missing request. Preserve proposal request ID, proposal kind, unit ID, movement action and mode. Send `charge_target_unit_instance_ids: []` and omit the witness. A null witness fails schema validation with HTTP 400. A witness without targets or targets without a witness fails lifecycle validation with HTTP 422. A committed move still needs the target IDs and paths for every model. Verify a single `charge_move_declined`, unchanged positions, no charge benefit and the next eligible decision. Keep the successful witnessed move as a regression control.
- **Optional Stratagems (#868).** The [interaction mapping](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/engine/interaction_metadata.py#L419) points both variant and constraint schema references to `#/$defs/stratagem_target_submission`. Keep the proposal kind and variant ID `stratagem_target_binding`. Update both checks in `LiveCoreSession.cpp`, the HTTP 400 forecasts in `WarhammerClientGameMode.cpp` and tests expecting unresolved commands. The [adapter contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/ADAPTER_DECISION_CONTRACT.md#L2218-L2227) allows exactly `{"submission_kind":"decline_stratagem_window"}` inside the parameterized payload when the request is declinable. Finite windows retain their issued option. Confirm one decline, unchanged CP, no use, no duplicate command and fresh views for both players. In the upstream test scenarios A’s decline returns control to B for shooter selection or Fight activation. Follow the actual actor and request on each client fixture.
- **Accepting a target** needs separate controls. Submit an object with one `proposal` member containing only `proposal_kind`, `context`, `catalog_record`, a non-null `target_binding` and `effect_selection`. The old flat form remains schema-valid but returns HTTP 422 `proposal_invalid`. Check wrong actor, invalid target, stale request and mixed decline/accept payloads leave the choice and CP intact. Verify accepted Fire Overwatch and Counteroffensive independently, including each subsequent prompt. In the upstream scenarios, Fire Overwatch costs one CP and leads to A’s Shooting declaration. Counteroffensive costs two CP and leads to another Stratagem target request for A. Those expectations belong to those fixtures. Derive costs and follow-ups from Core in the client.

Unreal’s `MakeStratagemDecline` already serializes the single-key decline. Keep its guards for the current offer, authenticated actor, request, revision and projection version. In `LiveCoreOverwatchIntegrationTests.cpp` and `LiveCoreCounterIntegrationTests.cpp`, distinguish a matched acceptance from an unusable receipt. After acceptance, retire the pending command and refresh the authenticated projection before enabling another action. Retain a negative test for an ambiguous response, including the actual HTTP diagnostic and disabled replay. A client-side target picker can follow in its own milestone.

## Delayed spectators

[Core #872](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/adapters/redaction.py#L315-L344) addresses #870. A public viewer no longer inherits the first player’s private secondary choices. [Projection](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/adapters/projection.py) uses owner-aware visibility for choices and cards, and redaction applies it to scoring transactions. Reveal depends on the **delayed visible revision**, even when both players have already committed on the live server. P7-WATCH1 covers metadata only. Before displaying full projections, reproduce the [two player orders, Tactical draw and scoring controls](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/infrastructure/adapters/unit/test_delayed_secondary_visibility.py) across metadata, projections and event pages. Check placeholders before reveal, public values afterwards, contiguous cursors, no player controls and no cached private data after a viewer change. Remote hosting, persistence and reconnect remain separate.

## Catalog and gameplay consequences

Use the [December catalog selector](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/rules/source_packages/warhammer_40000_11th/mfm_2026_12.py) to distinguish base lists from optional supplements. Surface only public roster entries, actions and outcomes. Core owns legality, geometry and effects.

- [#864](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/chaos-daemons-december-qualification.md) expands two Chaos Daemons catalogs and covers foot Prince allegiance and Fluxmaster attached-unit defenses. Preserve identity and attachment context. The faction’s supported datasheet count stays at 39 of 53.
- [#863](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/factions/emperors_children/unit/test_lord_of_the_host_formation.py) covers Court of Slaughter and Lord Exultant formations. [#865](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/factions/emperors_children/integration/test_december_court_export.py) adds the Chaos Rhino with provisional geometry and a required starting passenger manifest. [Destruction handling](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/engine/destruction_removal.py) retires empty cargo after the last placement disappears. Verify updated board and cargo without assuming passenger choices. The [solid endpoint calculation](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/geometry/terrain_solid.py#L180-L203) can now skip widely separated footprints before precise overlap checks. Keep endpoint validation in Core, including for rotated or offset parts.
- #866 adds World Eaters Warband, Butchers and Daemonkin supplements. [Disciple](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/factions/world_eaters/integration/test_december_disciple.py) and [Brass Stampede](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/factions/world_eaters/integration/test_december_brass_stampede.py) exercise conditional Deep Strike and post-charge effects. [#873](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/factions/world-eaters.md) adds Helbrute Devoted to Destruction attack modifiers and Skarbrand Murderlust Advance-and-Charge. Preserve issued weapon counts and movement grants. Blood Tithe remains unqualified.
- [#869](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/tests/factions/aeldari/unit/test_twilight_flickers_session.py) adds Aeldari Twilight Flickers, Dance of Distortion, two enhancements and three Stratagems. Verify issued selections, declines and CP changes before claiming client support.

## Adoption checks

Keep separate source, interpreter and provenance directories for 49.4.0. Align `scripts/CoreRuntimeProfile.ps1`, the PowerShell preparation and launch scripts, `scripts/Start-Client.py`, the packaged fixture and C++ contract and build checks. Reject mismatched sessions and retain older packages with their original sessions. Run native Windows tests and packaged graphical checks for affected workflows, including host cleanup and stale input. Linux x86-64 still needs a native host.
