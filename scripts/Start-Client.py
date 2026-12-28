"""Launch an Editor or packaged player client. Delayed status uses Start-Client.ps1 in Attach mode."""

# Interactive user entry point. Do not invoke during an owner screen HOLD.

from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import urlsplit, urlunsplit

REPO_ROOT = Path(__file__).resolve().parents[1]
CORE_PROFILES = {
    "49.6.0": ("275cd2ffc4c140373a54a3c5062a9801fdf471a0", "warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd", 3617),
    "49.5.0": ("5429e04139c7378ed6e5e95ee0ec537a90f53a95", "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326", 3549),
    "49.4.0": ("743670faed17002c2dfbb846c682e4aa34f8c23e", "warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021", 3512),
    "49.3.0": ("c343c5b43614dfe6b2c42a50818c38dbdf8d98d1", "warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f", 3480),
    "46.0.0": ("fc52e9166ff6380b606269ce362f4f1cbc6a2835", "warhammer40k-core-v2:runtime-tree-sha256-v1:ae914a56833e43a3bbf086730b354c7a18673ccc15ca93e4b474347b95380f19", 3256),
    "44.5.0": ("4f9bef0df2fb974d1285232a1009b8781926361d", "warhammer40k-core-v2:runtime-tree-sha256-v1:0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba", 3130),
    "44.3.33": ("5f509724da25a2f6ded0c2739a8e7c84bdf59c91", "warhammer40k-core-v2:runtime-tree-sha256-v1:65fc8414407ae5d6a8ea779c8e737a22733459094db679a160c60f6e2129f96a", 3116),
}
CORE_COMMIT, CORE_BUILD, CORE_RESOURCE_COUNT = CORE_PROFILES["49.3.0"]


class StartupError(RuntimeError):
    pass


def local_endpoint(value: str) -> str:
    try:
        uri = urlsplit(value)
        port = uri.port
    except ValueError as error:
        raise argparse.ArgumentTypeError("Use http://127.0.0.1:<port>/.") from error
    if (uri.scheme != "http" or uri.hostname != "127.0.0.1"
            or port is None or not 1024 <= port <= 65535
            or uri.username is not None or uri.password is not None
            or uri.path not in {"", "/"} or uri.query or uri.fragment):
        raise argparse.ArgumentTypeError("This client requires http://127.0.0.1:<port> with port 1024–65535 and no credentials, path, query or fragment.")
    return urlunsplit(("http", f"127.0.0.1:{port}", "", "", ""))


def verify_core_reference(root: Path, version: str = "49.3.0") -> None:
    if not (root / "scripts/run_phase18m_reference_server.py").is_file():
        raise StartupError("CoreRoot must contain the selected development-server checkout.")
    options = ["git", "--no-optional-locks", "-c", "core.fsmonitor=false", "-c", "core.untrackedCache=false", "-c", "core.hooksPath=" + ("NUL" if sys.platform == "win32" else "/dev/null"), "-C", str(root)]
    try:
        head = subprocess.run(options + ["rev-parse", "HEAD"], capture_output=True, text=True, check=True, timeout=15).stdout.strip()
        changes = subprocess.run(options + ["status", "--porcelain=v1", "--untracked-files=normal"], capture_output=True, text=True, check=True, timeout=15).stdout
    except (OSError, subprocess.SubprocessError) as error:
        raise StartupError("Could not verify the read-only Core checkout; each Git check has a 15-second limit.") from error
    if head != CORE_PROFILES[version][0] or changes:
        raise StartupError("Core checkout must be clean at the selected revision; this launcher never resets it.")


def verify_installed_core(version: str = "49.3.0") -> None:
    if sys.version_info[:2] != (3, 14) or not sys.flags.isolated or not sys.dont_write_bytecode:
        raise StartupError("Use the native Core Python 3.14 environment with -I -B.")
    try:
        import warhammer40k_core
        from warhammer40k_core.build_identity import verified_engine_build_identity

        if not Path(warhammer40k_core.__file__).resolve().is_relative_to(Path(sys.prefix).resolve()):
            raise StartupError("Core must resolve inside this interpreter's installed environment.")
        identity = verified_engine_build_identity()
    except (ImportError, OSError, ValueError, RuntimeError) as error:
        raise StartupError("Installed Core verification failed; check the pinned package and native dependencies.") from error
    _, build, resource_count = CORE_PROFILES[version]
    if identity.build_id != build or identity.resource_count != resource_count:
        raise StartupError(f"Installed Core build/resource identity differs from selected contract {version}.")


def development_environment(endpoint: str, source: dict[str, str] | None = None) -> dict[str, str]:
    environment = dict(os.environ if source is None else source)
    environment.pop("WH_CORE_SPECTATOR_TOKEN", None)
    names = ("WH_CORE_ADMIN_TOKEN", "WH_CORE_PLAYER_TOKEN", "WH_CORE_PLAYER_B_TOKEN")
    if any(not environment.get(name, "").strip() for name in names):
        try:
            from warhammer40k_core.adapters.access_control import DEV_ADMIN_TOKEN, DEV_PLAYER_A_TOKEN, DEV_PLAYER_B_TOKEN
        except (ImportError, OSError, ValueError, RuntimeError) as error:
            raise StartupError("The selected Core development credential registry is unavailable.") from error

        defaults = dict(zip(names, (DEV_ADMIN_TOKEN, DEV_PLAYER_A_TOKEN, DEV_PLAYER_B_TOKEN), strict=True))
        for name in names:
            if not environment.get(name, "").strip():
                environment[name] = defaults[name]
    for name in names:
        if len(environment[name]) > 256 or re.fullmatch(r"[A-Za-z0-9._~+/\-]+=*", environment[name], flags=re.ASCII) is None:
            raise StartupError(f"{name} must be a valid bearer token; its value is not displayed.")
    environment["WH_CORE_BASE_URL"] = endpoint
    return environment


def editor_path(engine: Path) -> Path:
    if sys.platform == "win32":
        relative = "Engine/Binaries/Win64/UnrealEditor.exe"
    elif sys.platform.startswith("linux"):
        relative = "Engine/Binaries/Linux/UnrealEditor"
    else:
        raise StartupError("This manual development launcher supports Windows and Linux only; Linux remains untested.")
    editor = engine / relative
    if not editor.is_file() or (sys.platform.startswith("linux") and not os.access(editor, os.X_OK)):
        raise StartupError("Native UnrealEditor is missing or not executable; install the matching engine and build WarhammerClientEditor first.")
    return editor


def packaged_path(executable: Path) -> Path:
    if sys.platform == "win32":
        valid = executable.suffix.lower() == ".exe" and executable.is_file()
    elif sys.platform.startswith("linux"):
        valid = executable.is_file() and os.access(executable, os.X_OK)
    else:
        raise StartupError("This manual launcher supports Windows and Linux only; Linux remains untested.")
    if not valid:
        raise StartupError("The packaged client executable is missing, has the wrong native file type or is not executable.")
    return executable


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument("--engine-root", type=Path, help="Native UE 5.8 root; defaults to UE_ROOT when no packaged executable is selected.")
    selection.add_argument("--client-executable", type=Path, help="Explicit packaged native client executable; ignores UE_ROOT and runs from its containing folder.")
    parser.add_argument("--endpoint", required=True, type=local_endpoint, help="Already running http://127.0.0.1:<port> origin; no credentials in URLs.")
    parser.add_argument("--core-root", type=Path, help="Optional pinned clean checkout to verify as the manual server's script reference.")
    parser.add_argument(
        "--core-version", action="append", choices=tuple(CORE_PROFILES),
        help="Defaults to 49.3.0. Select 49.4.0, 49.5.0 or 49.6.0 only with a matching player client and host. The 49.6.0 preview stops after secondary selection. "
             "49.5.0 supports standard reserve declarations, B’s Scouts, both A deployments, redeployment and pre-battle passes when A reserves only the vehicle. On Fixed against Tactical, A can keep Scouts stationary, then hold Deep Strike and the reserve vehicle in either order. Against Bring It Down and Cleanse, Tactical B can decline Fire Overwatch but Shooting stays read-only (Core HTTP 409). Against Assassination and Bring It Down, B can decline Fire Overwatch, A can skip both shooters and B can draw two Tactical missions. Tactical A can draw first against Bring It Down and Cleanse. Either Tactical player can keep the hand and decline both exchanges. Tactical A can hold all three units before B’s unanswered Fire Overwatch. Both mixed games support A’s Scout Normal Move when the Fixed player is A with Assassination and Bring It Down or B with Bring It Down and Cleanse. Two Fixed players on Assassination and Bring It Down can hold, decline Fire Overwatch and skip Shooting through the start of round two. A can also reach that point after one Normal Move with the Scouts and holding both remaining units. After A skips both shooters, B can instead use Normal Move with five intact Scouts. Decline Fire Overwatch as A, then end Shooting as B to start round two. Alternatively, on the first turn select the Scouts as A and choose Normal Shooting. If all five can fire at B’s Scouts, review and confirm Hold fire or declare one to five rifles. For one rifle Core selects the group automatically. With two to four rifles choose the groups until Core selects the last. Keep the rolls and assign saves when asked. After one to four rifles, choose End Shooting as A to skip only Deep Strike and stop at the next decision. With all five choose four rifle groups one at a time and keep the dice. As B choose a Scout for each offered allocation. Keep the last rifle’s rolls too. After all five rifles or if the Scouts have no attacks, A can choose End Shooting to skip Deep Strike or select Deep Strike and then choose Normal Shooting. If Core then starts B’s Movement, select the surviving Scouts as B and choose Remain Stationary. Hand off to A to decline Fire Overwatch for free. After the five rifles B can select the surviving Scouts and choose Normal Shooting to inspect targets. If A skipped Deep Strike, B must select every eligible rifle. If A chose Normal Shooting for Deep Strike after the fifth rifle and at least two rifles can target A’s Scouts, B can review holding fire and confirm to finish without attacks. Stop at A’s next Movement choice. To fire instead, select one or more eligible shots against A’s Scouts. Review and confirm as B. Core selects a single rifle automatically. Choose a group only when asked. Keep the issued rolls as their owners and allocate saves as A when prompted. Stop at any interruption. Stop after a partial volley. If B fired every eligible rifle and A starts round-two Movement with at least three Scouts per side, finish without further attacks. Alternatively, B can skip the return volley by choosing End Shooting before selecting the Scouts. On either route, start round two as A. Hold the Scouts and Deep Strike in that order, then select the reserve vehicle. Choose Ingress, review the pose and confirm. B can decline Fire Overwatch for free and A can end Shooting. Keep units stationary, decline Fire Overwatch and end Shooting through round five. Leave any intervening request unanswered. After A skips Deep Strike, B may remove one Scout per issued coherency request and decline Insane Bravery for free if offered. B can then select the remaining Scouts and choose Remain Stationary. This preview does not support Deep Strike declarations. On the earlier path where neither player fired, in round two A can hold the Scouts and Deep Strike, select the vehicle, choose Ingress and place the vehicle from Strategic Reserves. After arrival, hold each unit, decline Fire Overwatch and end Shooting to play through the result. "
             "Older profiles require their matching older preview executable.",
    )
    args = parser.parse_args(argv)
    if args.core_version and len(args.core_version) > 1:
        parser.error("--core-version may be specified only once")
    version = args.core_version[0] if args.core_version else "49.3.0"
    try:
        if args.client_executable is not None:
            executable = packaged_path(args.client_executable.expanduser().resolve())
            arguments = [str(executable)]
            working_directory = executable.parent
        else:
            engine = args.engine_root or os.environ.get("UE_ROOT")
            if engine is None:
                raise StartupError("Set UE_ROOT, pass --engine-root or select --client-executable.")
            executable = editor_path(Path(engine).expanduser().resolve())
            project = REPO_ROOT / "WarhammerClient.uproject"
            if not project.is_file():
                raise StartupError("WarhammerClient.uproject is missing beside the scripts directory.")
            arguments = [str(executable), str(project), "-game"]
            working_directory = REPO_ROOT
        if args.core_root:
            verify_core_reference(args.core_root.expanduser().resolve(), version)
        verify_installed_core(version)  # Verify before importing development credential constants.
        environment = development_environment(args.endpoint)
        print(f"Opening Unreal client at {args.endpoint}. Core remains running when the client closes.")
        arguments.extend(["-windowed", "-CoreUrl=" + args.endpoint])
        if version in ("49.4.0", "49.5.0", "49.6.0"):
            arguments.append("-WarhammerCoreVersion=" + version)
        result = subprocess.run(arguments, cwd=working_directory, env=environment, check=False)
        if result.returncode:
            print(f"Unreal client exited with code {result.returncode}.", file=sys.stderr)
        return result.returncode if result.returncode >= 0 else 1
    except StartupError as error:
        parser.exit(2, f"Client startup failed: {error}\n")
    except OSError:
        parser.exit(2, "Client startup failed: check required file paths, permissions and selected native client availability.\n")


if __name__ == "__main__":
    raise SystemExit(main())
