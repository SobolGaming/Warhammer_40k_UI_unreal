# Core development startup

Run commands from `Warhammer_40k_UI_unreal`. The client defaults to [Core 49.4.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/ADAPTER_DECISION_CONTRACT.md) at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The [canonical plan](../plans/unreal-migration-plan.md) records verification and the prepared workstation package. The [player guide](p10-core496-client.md) gives the complete build, copy and test commands for 49.4.0 through 49.6.0. The launchers use Core’s existing `scripts/run_phase18m_reference_server.py`. Preparation leaves the reference sibling `../Warhammer_40k_AI` unchanged and installs the selected source and runtime separately under the UI repository’s ignored `.local` directory.

For [Core 49.6.0](p10-core496-runtime.md), use the [matching player preview and package tests](p10-core496-client.md). In PowerShell 7, select `-CoreVersion 49.6.0` for Managed or Attach. In Python, use `--core-version 49.6.0` with a matching installation and running service. Use the [current preview limits](../plans/unreal-migration-plan.md#first-playable-windows-game). Choose 49.6.0 explicitly for all forward development. The older versions are legacy and the no-argument default is transitional. Keep each existing game on its exact runtime. Delayed observers remain limited to setup on 49.4.0.

## Compare Core contracts

Use Python 3.12 or newer and a local Git repository containing both exact Core commits. The [comparison script](../../scripts/compare_core_contracts.py) reads Git objects directly. It does not fetch, switch branches, install packages or execute Core. A missing object or inconsistent inventory fails the comparison. These commands reproduce the 49.5.0 to 49.6.0 review from the Unreal root. Point `$core` at a clone containing both pins if using another location.

```powershell
$core = '.local/development/reference-275cd2f'
$before = '5429e04139c7378ed6e5e95ee0ec537a90f53a95'
$after = '275cd2ffc4c140373a54a3c5062a9801fdf471a0'
python -I -B scripts/compare_core_contracts.py --core-root $core --before $before --after $after
if ($LASTEXITCODE) { throw 'Check exact local commits and contract bundle' }
python -I -B tests/migration/test_compare_core_contracts.py
if ($LASTEXITCODE) { throw 'Contract comparison checks failed' }
```

Record both build IDs from their verified runtime manifests. Review the JSON report for paths, methods, proposal definitions, decision metadata, example bindings, schemas and changed contract documents. Inspect referenced schemas and semantic changes even if all inline operations are unchanged. For these two commits the version is the only OpenAPI change. All 16 operations remain. One proposal schema changes, adding the `fight_model_sacrifice` proposal for `submit_fight_model_sacrifice`. Inspect the changed Fixed mission IDs and Tactical privacy behavior separately.

Next run [the adoption checks](../plans/unreal-migration-plan.md#adopt-a-core-release) with the installed exact successor. Pass its version explicitly and use new sessions through Managed and Attach. Preserve original errors. Distinguish a hard-coded client stop from a genuine changed API. This report is an inventory and cannot certify runtime behavior.

## Choose a route

| Situation | Route |
|---|---|
| Native Windows, one-command owned Core/client | Prepare the separate 49.4.0 runtime once, then `Start-Client.ps1 -CoreMode Managed`. |
| Foreground Core or an existing local development service | Use the matching selected source/package and `-CoreMode Attach`; client exit leaves Core running. |
| Standard opening on the newest profile | Select `-CoreVersion 49.6.0`. For longer games select `-CoreVersion 49.5.0` or use the default 49.4.0. |
| Native Linux x86-64 | Separate native Python/UE, foreground Core and `Start-Client.py`; **all Linux execution remains UNTESTED**. |

For a standalone development host, [prepare 49.5.0 in a new location](#prepare-core-4950). For a [limited two-player start](p5-scout-finish-495.md) use `-CoreVersion 49.5.0` with the matching launchers and package. After both secondary mission choices, follow [Reserve declarations](p2-formations-495.md). When A reserves only the vehicle, continue through [B’s five Scouts](p4-scout-deployment-495.md). Then deploy [A’s first unit](p4-first-a-deployment-495.md) and [the remaining group](p4-second-a-deployment-495.md). Both players can [pass redeployment](p4-pass-redeployment-495.md) and [complete pre-battle actions](p4-pass-prebattle-495.md). With A on Fixed and B on Tactical, [select A’s Scouts and keep them in place](p4-fixed-movement-495.md), then [hold Deep Strike and the vehicle in either order](p4-fixed-holds-495.md). With A on Bring It Down and Cleanse, [Tactical B can decline Fire Overwatch](p5-overwatch-decline-495.md). Shooting stays read-only because Core returns HTTP 409 for that pair. For a new game use Fixed Assassination and Bring It Down for A and Tactical for B. B can decline Fire Overwatch and A can [skip both shooters](p5-end-shooting-495.md) so that [B can draw two Tactical missions](p5-tactical-draw-b-495.md). With A Tactical and B on Fixed Bring It Down and Cleanse, [A draws two missions](p5-tactical-draw-a-495.md) before Movement. In either case the Tactical player can [keep both missions](p5-keep-tactical-495.md) and decline both exchanges. With A Tactical, [hold A’s three units](p4-tactical-holds-495.md) up to B’s unanswered Fire Overwatch. In these two mixed games A can also [move the Scouts and hold the remaining units](p4-mixed-movement-495.md). Use Assassination and Bring It Down when A is Fixed. For [two Fixed players](p4-fixed-pair-495.md), give both players Assassination and Bring It Down. Hold the Scouts first and the other two units in either order. A can instead [move the Scouts](p4-scout-normal-495.md) and [hold both remaining units](p4-scout-normal-holds-495.md) before B’s Fire Overwatch. If B declines and A ends Shooting without firing, select B’s Scouts. Choose [Normal Move](p4-b-scout-normal-495.md) to edit all five paths. If Core rejects a detour, use the replacement proposal and review the corrected endpoints again. Next, [decline Fire Overwatch as A](p5-b-normal-end-495.md), then end Shooting as B. Check A’s round-two Movement, all five moved Scouts, 3 CP and 0 VP each. To reach round two [after moving](p5-scout-normal-round-495.md) or [after holding](p5-fixed-round-495.md), decline each Fire Overwatch window and skip each Shooting phase. Hold B’s Scouts during B’s Movement. In [round two](p4-fixed-second-495.md), hold A’s Scouts and Deep Strike in that order and select the vehicle. Use Ingress to [place the vehicle from Strategic Reserves](p4-vehicle-arrival-495.md). A can also [select the Scouts and Normal Shooting](p5-scout-shooting-type-495.md) on the first turn. Against B’s Scouts, [hold fire](p5-scout-hold-fire-495.md), [review a subset](p5-scout-subset-495.md) or [declare all five rifles](p5-scout-rifle-declaration-495.md) if Core offers all five. Holding fire leaves Deep Strike or End Shooting available. With [a single rifle](p5-scout-one-495.md), Core selects the group. Keep A’s hit and wound dice and let B keep and assign any saves. With two to four rifles, [resolve the declared groups](p5-scout-resolve-495.md). After one to four rifles, choose [End Shooting](p5-scout-partial-end-495.md) as A. Check it skips only Deep Strike. Both players can inspect the next decision. Leave it unanswered. With all five, resolve [five Scout rifle groups](p5-scout-finish-495.md). A chooses a rifle and keeps its hit and wound rolls. B keeps any armour rolls and chooses a surviving Scout by position when asked. Keep the game open while you play. The client needs the roll history to continue. After four groups Core chooses the last automatically. Keep the last rolls as above. As A, select Deep Strike and choose Normal Shooting separately. The session must stay open between those choices. You can also end Shooting to skip that unit. Both paths work if the Scouts had no targets. At B’s Movement, pass to B, select the surviving Scouts and choose Remain Stationary. Pass to A and decline Fire Overwatch. Hand off to B. After all five rifles, B can [select the survivors and choose Normal Shooting](p5-scout-return-495.md). If A skipped Deep Strike, B must select every eligible rifle. To let B choose a subset, A must select Deep Strike and choose Normal Shooting after the fifth rifle. On that route, if at least two rifles can target A’s Scouts, B can [review holding fire](p5-return-hold-495.md). Confirm once to complete the declaration without attacks and check the start of A’s second turn. To shoot instead, [select one or more eligible rifles, review and confirm once](p5-return-one-495.md). For a single rifle Core selects the target and group automatically. With several rifles, [choose a group](p5-return-volley-495.md) only when asked. Keep each hit and wound roll as B. As A keep any armour rolls and choose a defender only when asked. Repeat for each rifle. Core selects the last group automatically. Leave target replacement or any interruption unanswered. After a partial volley leave the next decision unanswered. After a full volley with three or more Scouts on each side and A’s second Movement, [continue without further attacks](p5-two-squads-495.md). Alternatively, B can skip the return volley by choosing End Shooting before selecting the Scouts. On either route, pass to A when round two starts. Select the Scouts and keep them stationary. Repeat for Deep Strike. Select the reserve vehicle and choose Ingress. Review its pose and confirm once. A recorded rejection requires a fresh vehicle and Ingress selection. B can decline Fire Overwatch for free and A can end Shooting. Check that all three shooters are listed. From B’s second turn keep all units stationary, decline Overwatch and end Shooting each turn. In round five check both players’ final scores and the surviving Scouts. If A used Normal Shooting for Deep Strike after the five rifles and Core asks B to remove a Scout for coherency, B can answer once. Leave any further request on that path unanswered. End Shooting without selecting a shooter to follow the full game instead. After arrival, [complete the game](p5-fixed-result-495.md) with stationary units, free declines and End Shooting. Other formations stop before deployment. Leave existing sessions on their original hosts. Attach cannot determine a remote build from a successful catalog read.

If A skips Deep Strike after firing all five rifles and Core asks for a [coherency casualty](p5-scout-repeat-495.md), hand off to B. Remove one Scout per issued request until Core moves on. If B receives [Insane Bravery](p5-scout-bravery-495.md) after this attack, review and confirm the free decline as B. Check the Battle-shock result. On B’s turn [select the surviving Scouts](p4-scout-recovery-495.md) and choose Remain Stationary. Leave Fire Overwatch pending.

On 49.4.0 follow [Windows preparation](#prepare-a-fresh-native-windows-core-environment). For Python Attach use the 49.4.0 interpreter, `--core-root .local/core-source-49.4.0` and `--core-version 49.4.0` with an independently identified endpoint on that build. Omission selects 49.4.0. Windows Attach supports [49.4.0 delayed setup status](p7-delayed-setup-494.md) with `-DelayedSpectator -CoreVersion 49.4.0`. Use PowerShell for spectator sessions. Attach authenticates catalog access without proving the remote build.

The client requires the exact selected Core build. Old sessions remain tied to their own build. Keep the complete copied Game folder together. Omit `-ClientExecutable` only for the built Editor route. See the [README](../../README.md) for Editor and package instructions.

## Prepare a fresh native Windows Core environment
Use a native Python 3.14 interpreter, PowerShell 7, Git and uv. Use a clean reference containing the selected commit. The example clones an independent reference if missing. The runtime installer requires fresh destinations.
Prerequisites: installed native Python 3.14 (workspace 3.14.5), PowerShell 7, Git, `uv`, and the selected Git object available in the reference repository. Safe-fetch that branch if necessary using normal private Git authentication; never reset the reference checkout. The preparation script requires fresh destinations and never deletes/replaces an existing environment:

```powershell
$ref = Join-Path (Get-Location).Path '.local/development/reference-743670f'
if (!(Test-Path -LiteralPath $ref)) {
    git -c core.autocrlf=false clone https://github.com/SobolGaming/Warhammer_40k_AI.git $ref
    if ($LASTEXITCODE) { throw 'Reference clone failed.' }
    git -C $ref checkout --detach 743670faed17002c2dfbb846c682e4aa34f8c23e
}
if ((git -C $ref rev-parse HEAD) -cne '743670faed17002c2dfbb846c682e4aa34f8c23e' -or $LASTEXITCODE -or (git -C $ref status --porcelain) -or $LASTEXITCODE) { throw 'Check the reference commit.' }
$taskPython = 'C:\Users\Rabid\AppData\Roaming\uv\python\cpython-3.14.5-windows-x86_64-none\python.exe'
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion 49.4.0 -PythonExecutable $taskPython -ReferenceCoreRoot $ref
```

Use the physical path of your native Python 3.14 interpreter. On this workstation the minorless `cpython-3.14-windows-x86_64-none` alias is a junction and fails the path check. If the selected environment already exists, inspect its receipt before reuse.

[Preparation](../../scripts/Prepare-CoreDevelopmentRuntime.ps1) independently clones Git objects without hardlinks and preserves the committed bytes through clone-local attributes. It checks out the selected commit in `.local/core-source-49.4.0`, creates `.local/core-49.4.0`, installs dependencies from the frozen `uv.lock` with hashes, installs Core and verifies the resulting runtime against the manifest. It compares the reference checkout’s HEAD and status before and after preparation. Each tool runs in a bounded Windows job with output limits and descendant cleanup. A successful run writes `.development-provenance.json`. Inspect failures under `.local/development/core-prepare/<run>` before retrying.

[Runtime profiles](../../scripts/CoreRuntimeProfile.ps1) pin Core 49.4.0 to 3,512 resources and build `warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021`. [Published session examples](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/contracts/README.md#L101-L104) deliberately carry a stable sample build ID. Live APIs must match the verified installed fingerprint.

### Prepare Core 49.5.0

Once the 49.4.0 environment is ready, use its native base interpreter. Run this only for fresh 49.5.0 destinations. Keep the read-only sibling unchanged. Use your normal GitHub credentials for the independent reference clone. Reuse an existing verified installation when available.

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
if ((git -C $ref rev-parse HEAD) -cne $pin -or $LASTEXITCODE -or (git -C $ref status --porcelain) -or $LASTEXITCODE) { throw 'Check the reference commit.' }
$python = & ./.local/core-49.4.0/Scripts/python.exe -I -B -c 'import os, sys; print(os.path.realpath(sys._base_executable))'
if ($LASTEXITCODE) { throw 'Check Python 3.14.' }
& ./scripts/Prepare-CoreDevelopmentRuntime.ps1 -CoreVersion 49.5.0 -ReferenceCoreRoot $ref -PythonExecutable $python
```

Require ``INSTALLED_RUNTIME_PASS`` with the selected commit and 3,549 resources.

### Install the Python package from Git instead

Core is a real installable package named `warhammer40k-core-v2`, Python `>=3.14,<3.15`, using Hatchling/native dependencies. Package version 0.1.0 alone is not the build identity. In a **separate disposable native environment**, normal pip supports:

```powershell
$taskVenv = Join-Path (Get-Location).Path ('.local/pip-core-49.4.0-' + [guid]::NewGuid().ToString('N'))
& 'C:\Users\Rabid\AppData\Roaming\uv\python\cpython-3.14.5-windows-x86_64-none\python.exe' -I -B -m venv $taskVenv
if ($LASTEXITCODE -ne 0) { throw 'Could not create a separate Python environment.' }
$taskPython = Join-Path $taskVenv 'Scripts/python.exe'
& $taskPython -I -B -m pip install 'git+https://github.com/SobolGaming/Warhammer_40k_AI.git@743670faed17002c2dfbb846c682e4aa34f8c23e'
if ($LASTEXITCODE -ne 0) { throw 'Pinned Core package installation failed' }
& $taskPython -I -B -c 'from warhammer40k_core.build_identity import verified_engine_build_identity; i=verified_engine_build_identity(); assert i.build_id == "warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021" and i.resource_count == 3512; print("Selected Core verified")'
if ($LASTEXITCODE -ne 0) { throw 'Installed Core identity differs' }
```

Use normal Git credential handling and keep tokens out of URLs. Pip resolves dependencies separately and does not produce Managed provenance. For this route, use a clean copy of the selected Core source for the server script. In the foreground command below, keep the pip environment’s `$taskPython` value and set `$taskCore` to that copy’s root. For Attach, pass the same source path to `-CoreRoot` if it differs from the default. Keep builds and installations outside the reference sibling.

## Windows foreground Core and Attach

After the standard preparation and [package verification and staging](p10-core496-client.md#prepare-and-compile), run the server in terminal 1.

```powershell
$taskCore = (Resolve-Path -LiteralPath './.local/core-source-49.4.0').Path
$taskPython = (Resolve-Path -LiteralPath './.local/core-49.4.0/Scripts/python.exe').Path
& $taskPython -I -B (Join-Path $taskCore 'scripts/run_phase18m_reference_server.py') --host 127.0.0.1 --port 8765
```

Wait for that process's own `Serving Phase 18M reference contract at http://127.0.0.1:8765` message. Terminal 2:

```powershell
$ErrorActionPreference = 'Stop'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain) -or $LASTEXITCODE) { throw 'Use the same clean source as the build.' }
$taskExe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Start-Client.ps1 -CoreVersion 49.4.0 -CoreMode Attach -Endpoint 'http://127.0.0.1:8765/' -ClientExecutable $taskExe
```

The 49.4.0 profile/source is default. `-CoreRoot` selects another clean source at the same exact pin. Attach reads only named development credential defaults when missing, then performs authenticated `GET /rules-catalog` with a three-second timeout before opening the client. It does not require Managed provenance and does not prove the endpoint's build; client responses validate selected identity. Close the client normally; stop foreground Core with Ctrl+C in terminal 1.

For direct Editor startup, run the helper **in the same shell**, then launch the already-built Editor:

```powershell
$attached = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -Endpoint 'http://127.0.0.1:8765/'
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
& (Join-Path $taskUeRoot 'Engine/Binaries/Win64/UnrealEditor.exe') (Join-Path (Get-Location).Path 'WarhammerClient.uproject') -game -windowed ("-CoreUrl=" + $attached.endpoint)
```

A separately spawned `pwsh -File` cannot initialize its parent's environment. The Python alternative runs from the selected installed environment and leaves Core alone:

```powershell
$taskUeRoot = 'C:\Program Files\Epic Games\UE_5.8'
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./scripts/Start-Client.py --engine-root $taskUeRoot --core-root .local/core-source-49.4.0 --endpoint http://127.0.0.1:8765
```

## Existing Windows Managed runtime

After preparation and a matching client build:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain) -or $LASTEXITCODE) { throw 'Use the same clean source as the build.' }
$taskExe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Start-Client.ps1 -CoreVersion 49.4.0 -CoreMode Managed -ClientExecutable $taskExe
```

The [P3c guide](p3c-manual-testing.md) creates this dedicated path file after a successful build and whole-folder copy. If the path is absent, complete those steps first. Older executables require their matching historical scripts and exact Core.

Managed validates interpreter/base-interpreter hashes, selected source/provenance and installed Core, then starts the existing source host hidden. Windows may briefly withhold the executable while initializing a live process. Managed checks the same retained launcher or server up to 20 times with waits of at most 25 ms inside the readiness budget. A different path, exit or unexpected OS failure stops startup and triggers owned cleanup. Readiness requires owned process identity, verified-build marker, its own flushed bind marker and authenticated catalog HTTP200. The default 60-second budget includes verification. Managed [catalog probes](p10-managed-catalog-budget.md) wait up to 15 seconds each, capped by the remaining startup time. Retry delays share that deadline. A response at or after the deadline fails readiness. Attach keeps its three-second probe. Both check JSON response headers and can close before the server finishes writing the body. Use `-ReadinessSeconds 120` for startup diagnostics. Gameplay timeouts are unchanged. `-Port` selects a dedicated port. A Managed `-Endpoint` must match that port.

For separate management in the same shell:

```powershell
$hostInfo = & ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Managed -Port 8765
# Launch the matching client here; stop only this owned service afterwards.
& ./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $hostInfo.receiptPath
```

Logs/bootstrap/shutdown marker/receipt are under `.local/development/core-host/<run>`. Without `-ReceiptPath`, Stop uses only the current Managed receipt. It verifies PID, creation time and executable, requests shutdown with a shared 5-second default grace (`-GraceSeconds`, 1–90), then allows 3 seconds for verified owned termination (`-CleanupSeconds`,1–3). Marker/persistence/other-process errors do not bypass remaining cleanup. STOPPED requires confirmed exit. Attach receipts return `ATTACHED_NOT_STOPPED`; never kill by port/name.

A full five-round game with both Scout volleys exceeded a 15-second stop on Windows. For a dedicated test server you started, allow up to 90 seconds for a normal exit with `./scripts/Stop-CoreDevelopmentServer.ps1 -ReceiptPath $hostInfo.receiptPath -GraceSeconds 90`. Keep the separate three-second cleanup limit. Check both `status` and `forcedTermination`. A forced stop still fails the normal shutdown check. Start-Client continues to use the five-second default.

### Preserved previews

The [three-contract limit](../plans/unreal-migration-plan.md#supported-core-contracts) applies to preparation, hosting, launch and package checks. Choose 49.6.0, 49.5.0 or default 49.4.0 once. Only 49.4.0 allows delayed observation on Windows Attach, during setup. The temporary `-Standalone496` option has been removed.

The current tools reject 49.3.0, 46.0.0, 44.5.0 and 44.3.33. Historical guides for those versions require the corresponding Git revision of both the scripts and client plus the recorded Core. Retain those records and keep any old environments separate. Never open an old session with a different version.

## Optional Linux authority backend

Core offers operator-selected `LinuxAuthority` and `LinuxGameSession` through registered profiles. The development runner defaults to native `LocalGameSession`. These launchers do not provision or register an alternative executor. The current numerical policy is `binary-inch-milli-inch-movement-budget-v1` with `binary-float-pose-v1`. [Core rounds the entire path once](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/DISTANCE_PRECISION.md) for the budget comparison. Preserve the original coordinates and facings. See [Core setup](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/README.md#linux-authoritative-execution-from-windows-and-linux). Windows and Linux numerical equivalence remains unverified.

## Prepare native Linux Core — UNTESTED

No Linux host is arranged. Native dependencies, Python/package identity, startup, UE build, graphics/input and packaging are all **UNTESTED**. Use native Python 3.14 and native UE 5.8; no Windows environment/provenance is portable and no Linux Managed launcher is provided.

From this UI repository, after obtaining the selected Git object in the reference repository, the proposed independent source/native install route is:

```bash
task_core="$PWD/.local/core-source-49.4.0"
test ! -e "$task_core" || exit 1
git -c core.autocrlf=false clone --no-hardlinks --no-checkout ../Warhammer_40k_AI "$task_core" || exit 1
mkdir -p "$task_core/.git/info" || exit 1
printf '%s\n' '* -text -filter -ident -working-tree-encoding' > "$task_core/.git/info/attributes" || exit 1
git -C "$task_core" checkout --detach 743670faed17002c2dfbb846c682e4aa34f8c23e || exit 1
task_venv="$PWD/.local/core-dev-linux-49.4.0"
test ! -e "$task_venv" || exit 1
python3.14 -I -B -m venv "$task_venv" || exit 1
"$task_venv/bin/python" -I -B -m pip install 'git+https://github.com/SobolGaming/Warhammer_40k_AI.git@743670faed17002c2dfbb846c682e4aa34f8c23e' || exit 1
"$task_venv/bin/python" -I -B -c 'from warhammer40k_core.build_identity import verified_engine_build_identity; i=verified_engine_build_identity(); assert i.build_id == "warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021" and i.resource_count == 3512; print("Selected Core verified")' || exit 1
```

## Linux native manual route — UNTESTED

Terminal 1:

```bash
task_core="$PWD/.local/core-source-49.4.0"
task_python="$PWD/.local/core-dev-linux-49.4.0/bin/python"
"$task_python" -I -B "$task_core/scripts/run_phase18m_reference_server.py" --host 127.0.0.1 --port 8765
```

After its own bind message, terminal 2:

```bash
export UE_ROOT=/absolute/path/to/native/UE_5.8
"$PWD/.local/core-dev-linux-49.4.0/bin/python" -I -B ./scripts/Start-Client.py \
  --engine-root "$UE_ROOT" --core-root .local/core-source-49.4.0 --endpoint http://127.0.0.1:8765
```

The Python helper verifies installed identity, optional clean source and native executable selection. It copies credentials to the client environment, runs the client and leaves Core alone; it does not health-check/own it. Close the client and Ctrl+C foreground Core when finished. Use [the Linux Game recipe](p1-linux-game.md) to prepare and launch the copied `WarhammerClient.sh` with `--client-executable`. Native packaging and startup remain unverified.

## Credentials, endpoint and manual launcher options

Only `http://127.0.0.1:<1024-65535>` with optional trailing slash is supported. Hostnames/HTTPS/IPv6/otheraddresses/paths/query/fragments/URL credentials are rejected before credential access/networking.

The process variables are `WH_CORE_ADMIN_TOKEN`, `WH_CORE_PLAYER_TOKEN` (player-a), `WH_CORE_PLAYER_B_TOKEN` (player-b), `WH_CORE_BASE_URL` and test-only `WH_LIVE_CORE_TEST_URL`. Never echo token values or put credentials/private sessions in commands/logs/receipts/reviews. Nonempty caller credentials are preserved; correct stale values deliberately. Windows launchers restore all five caller variables after exit. Named `DEV_ADMIN_TOKEN`, `DEV_PLAYER_A_TOKEN` and `DEV_PLAYER_B_TOKEN` are read silently only from the matching clean source/package; Python supplies a copied child environment. Each player has a separate credential: a missing or malformed player-b declaration is never replaced by the administrator or player-a token. Both existing development principals are available for local handoff; this adds no production login, account creation or remote authorization flow. Package builds and resource-only checks strip both player credentials from their child environment.

```powershell
& ./.local/core-49.4.0/Scripts/python.exe -I -B ./scripts/Start-Client.py --help
```

Python options include required `--endpoint`, `--engine-root` (or `UE_ROOT`), `--client-executable`, optional `--core-root`, and `--core-version 49.5.0|49.4.0|49.4.0`. Source checks are bounded to 15 seconds. Neither source/package verification nor authenticated catalog health alone identifies the answering HTTP process.

## Development limits and troubleshooting

- The host uses fixed development principals and in-memory sessions. Restart loses sessions; no production credentials, persistence/recovery or remote limits are implemented by this client.
- Core 46 introduced Windows exclusive listener binding for [Core #589](https://github.com/SobolGaming/Warhammer_40k_AI/issues/589); preserve the older failure history. Still use a dedicated port and the launched process's own bind marker; a prelaunch probe checks only one instant.
- Reads use 30-second budgets and mutations120 seconds. The historical invalid-move 30-second failure and 120-second diagnostic in [Core #590](https://github.com/SobolGaming/Warhammer_40k_AI/issues/590) remain historical, not proof of current latency. A timeout means completion unknown, not rejected; reconcile the retained exact command ID.
- Display the actual HTTP status/error and permitted typed diagnostics. Generic/no-detail branches still retain their fidelity gap; never invent violations. Player revisions are viewer-visible event counts, with nullable activity time and viewer-scoped IDs; see the [Core 46 history](../plans/research/2026-11-16-core-46-reference.md).
- The [canonical plan](../plans/unreal-migration-plan.md) records build, runtime and rendering checks independently for each selected version.
