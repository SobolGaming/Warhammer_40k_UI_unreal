# Build the native Linux Development Game

This route is untested on Linux. Use a native x86-64 host with a working UE 5.8.3 Editor and its Linux toolchain, a Vulkan SM6 GPU and driver, Python 3.14, Git and Bash. Use a clean checkout of the source revision being tested. Keep the engine and the checkout separate. Run every block from the Unreal repository root. Change `UE_ROOT` to point at the native engine installation. Keep private logs outside Git.

[Offline results](../plans/evidence/2026-12-24-p1linuxgame-offline.json) apply to `e000950ea3b038fc3a3b7451e8d510b437a4b66b`. Use that revision to reproduce this milestone. P1-LINUX-GAME-V1 remains deferred.

## Build and copy

First [prepare a separate Linux Core environment](../development/core-startup.md#prepare-native-linux-core--untested) for the default 49.3.0 client. That procedure checks the source, interpreter and 3,480 runtime resources. Packaging itself does not start Core.

```bash
export UE_ROOT=/opt/UE_5.8
task_build="$HOME/WarhammerPackages/$(git rev-parse HEAD)/Linux"
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" \
  WarhammerClientEditor Linux Development "-Project=$PWD/WarhammerClient.uproject" -WaitMutex -NoUBA &&
python3.14 -I -B scripts/Build-LinuxClientPackage.py \
  --engine-root "$UE_ROOT" --destination "$task_build"
```

Use a new absolute destination outside the checkout and engine. Each attempt keeps its own stage, archive and logs under `.local/packages/linux-*/`. The helper runs AutomationTool in the foreground. It requests a Development Game, the Entry map, Pak and IoStore. A successful copy contains the launcher, Game binary, cooked containers and all other archived files. The check of required files does not establish a working runtime. If the build fails, preserve the terminal output, logs and any partial copy. Use a different destination for a new attempt and update the path in the launch block to match.

## Run the copied client

In terminal 1 start the prepared reference server. Use a free loopback port and keep the server running.

```bash
task_core="$PWD/.local/core-source-49.3.0"
"$PWD/.local/core-dev-linux-49.3.0/bin/python" -I -B \
  "$task_core/scripts/run_phase18m_reference_server.py" --host 127.0.0.1 --port 8765
```

Once the reference server announces the endpoint, open terminal 2 in the same checkout and run the wrapper from the copied folder.

```bash
task_build="$HOME/WarhammerPackages/$(git rev-parse HEAD)/Linux"
"$PWD/.local/core-dev-linux-49.3.0/bin/python" -I -B scripts/Start-Client.py \
  --client-executable "$task_build/WarhammerClient.sh" \
  --core-root "$PWD/.local/core-source-49.3.0" --core-version 49.3.0 \
  --endpoint http://127.0.0.1:8765
```

### P1-LINUX-GAME-V1 — Native package and display

1. A tester with native Linux desktop access records UTC time, tester, source SHA, distribution, architecture, GPU, driver, Vulkan, Editor and toolchain versions, Core identity and private log location. Follow the build and startup commands above. Retain the archive and copy. Record hashes of the wrapper, Game binary and cooked files in both locations. Compare executable modes and relative link targets in the archive and the standalone copy. If there are no links, record that link preservation remains untested on this host.
2. Confirm a standalone Game window renders the board and the controls. Check the application uses the copied Game and a Vulkan renderer. Create a local game as A. Choose a Fixed mission offered by Core, wait for HTTP 200 and refresh. Check the accepted choice and the next request survive refresh. Record the actual prompt and the model counts. Orbit and frame the board and confirm the UI keeps input while interacting with it.
3. Close the client normally. Confirm terminal 2 returns success and the foreground server is still running in terminal 1. Stop that server with Ctrl+C. Keep logs and images private. Record failures and the last successful step. A passing smoke test would still leave the full error, performance and release criteria in HV-06 and P8 open.

## Reproduce the offline checks

From the repository root on the development machine with Python 3.12 or later, run both commands. The packaging tests simulate the native platform and AutomationTool. They exercise argument construction, error handling and copying in temporary directories. The existing launcher tests check the separate startup path.

```powershell
python -I -B -m unittest discover -s tests/migration -p test_linux_client_package.py
if ($LASTEXITCODE) { throw 'Linux package helper tests failed.' }
python -B -m unittest discover -s tests/migration -p test_start_client.py
if ($LASTEXITCODE) { throw 'Launcher tests failed.' }
```
