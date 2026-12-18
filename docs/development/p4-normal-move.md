# P4-MV1 verification

Use PowerShell 7, Windows x64 and the pinned Core 49.3.0. This candidate is the head of `codex/p4-normal-move`. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist. Perform these checks after building the implementation. Keep previous packages intact.

## Build and launch

On a fresh machine follow [Prepare and compile](p4-scout-testing.md#prepare-and-compile) through the whole-folder copy and package checks on this branch. In the copy block substitute `p4normal-client-executable.txt` for `p4scout-client-executable.txt`. For this branch, require the prior 57 Unit and Camera tests and the new Normal Move tests. Run those tests after building the Editor. On a prepared machine go directly to the two commands below.

## Dedicated game

In PowerShell 7 terminal 1 start one disposable reference host. Leave it running until the verification below finishes.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./.local/core-source-49.3.0/scripts/run_phase18m_reference_server.py --host 127.0.0.1 --port 19159
```

In terminal 2 use the following block once. It launches the game using the saved executable path. The test helper creates a fresh disposable game through authenticated public commands. Both players select Assassination and Bring It Down. A declares strategic reserves and deep strike. B deploys scouts near (3,3), A deploys scouts near (2,50), then both players complete redeploys and prebattle actions. Keep the printed session ID private.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_normal.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4normal-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

## P4M-V1 — Select and edit

1. Paste the printed ID into **Session ID**. Choose **Open existing session**. Check for round one movement and inspect A’s model at (2,50).
2. Select the placed unit containing `scout-redeploy-unit`, then **Normal Move**. Avoid both reserve units. Expect five model starts and no Scout distance.
3. Add one waypoint on row one. Pick the waypoint on the board and check that only its X/Y fields fill. Cancel the draft. Verify the model stays put and the draft resets. Reopen the editor if needed.

## P4M-V2 — Review and move

1. Add a waypoint to row one and type (5,50.1). Use (6,50), (6,51.8), (6,53.6), (7.8,50), (7.8,51.8) for the five destinations. Row one may be board-picked within 0.3 inches of each coordinate. Keep all facings at zero.
2. Review. Check start, waypoint and end order, five pink endpoints, the intermediate point, paths and original tokens. Edit, check the preview clears and values remain, then review again. Confirm once. Stop on any error and retain evidence.
3. Inspect the new first model and its empty start, refresh and hand off to B. Verify the same moved model, ten placed, four unplaced and no controls for A’s turn. A should have just the deep strike and strategic reserve choices left. Leave them untouched and close with Alt+F4.
4. In terminal 2 check host survival and both player views. Stop terminal 1 with Ctrl+C after verification.

```powershell
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
& ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_normal.py --verify $receiptPath --picked-first
if ($LASTEXITCODE -ne 0) { throw 'Normal Move verification failed.' }
```
