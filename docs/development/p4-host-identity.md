# P4-HOST1 verification

Use Windows x64, PowerShell 7 and the `codex/p4-host-identity` launcher with Core 49.3.0. Keep port 19159 free and close earlier sessions normally before beginning. The [canonical plan](../plans/unreal-migration-plan.md) owns the checklist.

## P4H-V1 — Managed standalone launch

This machine has the [verified whole PR #20 package](../plans/evidence/2026-12-18-p4advance-native.json) from `340286c`. Use this command from a fresh shell. One window, ten minutes maximum.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -CoreVersion 49.3.0 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4advance\340286c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

For a fresh installation follow [Core preparation, compilation, whole-package copy and Unit checks](p4-advance.md#prepare-and-compile) through the end of that section on this branch. Use a separate checkout to preserve the previous path file. Then run this alternative from PowerShell.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = (Get-Content -LiteralPath './.local/p4advance-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -Port 19159 -CoreVersion 49.3.0 -ClientExecutable $taskExe
```

1. Wait for the development game. Confirm the loopback endpoint uses port 19159. Click **Connect / create session** once.
2. Expect the board, player A, a fresh setup decision and HTTP 200. Avoid choosing an option. Close with Alt+F4.
3. Wait for the launcher to return without error. In the same shell, verify the host and shutdown record before starting another host.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$index = Get-Content -LiteralPath './.local/development/core-host/current.json' -Raw -ErrorAction Stop | ConvertFrom-Json
$receipt = Get-Content -LiteralPath $index.receiptPath -Raw -ErrorAction Stop | ConvertFrom-Json
$receipt | Select-Object status, mode, owned, endpoint, contractVersion
if ($receipt.status -cne 'STOPPED' -or !$receipt.owned -or $receipt.endpoint -cne 'http://127.0.0.1:19159/' -or $receipt.contractVersion -cne '49.3.0') { throw 'Check the owned host receipt.' }
```

Record tester, UTC, launcher and package commits, Core identity, observations, private captures and exit results. Never publish credentials or session identifiers.
