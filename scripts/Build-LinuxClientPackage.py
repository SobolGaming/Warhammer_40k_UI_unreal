"""Prepare a Linux x86-64 Development Game folder. Native execution remains untested."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import sys
import tempfile


REPO = Path(__file__).resolve().parents[1]


class PackageError(RuntimeError):
    pass


def nonempty_file(path: Path) -> bool:
    return path.is_file() and path.stat().st_size > 0


def require_executable(path: Path) -> None:
    if not nonempty_file(path) or not os.access(path, os.X_OK):
        raise PackageError(f"Missing, empty or non-executable file: {path}")


def check_bundle(folder: Path) -> Path:
    if not folder.is_dir() or folder.resolve() != folder:
        raise PackageError(f"Expected a Linux Game folder at {folder}")
    for item in folder.rglob("*"):
        if item.is_symlink() and (
            item.readlink().is_absolute() or not item.resolve(strict=True).is_relative_to(folder)
        ):
            raise PackageError(f"Package link is not relocatable: {item}")
    launcher = folder / "WarhammerClient.sh"
    game = folder / "WarhammerClient"
    require_executable(launcher)
    require_executable(game / "Binaries/Linux/WarhammerClient")
    paks = game / "Content/Paks"
    # The current Game uses a single, unchunked IoStore container.
    for name in (
        "global.utoc", "global.ucas",
        "WarhammerClient-Linux.pak", "WarhammerClient-Linux.utoc", "WarhammerClient-Linux.ucas",
    ):
        if not nonempty_file(paks / name):
            raise PackageError(f"Missing or empty cooked Game file: {paks / name}")
    return launcher


def build_package(engine_root: Path, destination: Path) -> Path:
    if sys.platform != "linux" or platform.machine().lower() != "x86_64":
        raise PackageError("Run this build on native Linux x86-64.")
    if not engine_root.is_absolute() or not destination.is_absolute():
        raise PackageError("Use absolute paths for the engine root and destination.")
    engine = engine_root.resolve(strict=True)
    output = destination.resolve()
    if os.path.lexists(destination) or os.path.lexists(output):
        raise PackageError(f"Choose a fresh destination. Already exists: {destination}")
    if output.is_relative_to(REPO) or output.is_relative_to(engine):
        raise PackageError("The standalone destination must be outside the repository and engine.")
    project = REPO / "WarhammerClient.uproject"
    if not project.is_file():
        raise PackageError(f"Project missing: {project}")
    uat = engine / "Engine/Build/BatchFiles/RunUAT.sh"
    editor = engine / "Engine/Binaries/Linux/UnrealEditor"
    require_executable(uat)
    setup = uat.parent / "Linux/SetupEnvironment.sh"
    if not nonempty_file(setup):
        raise PackageError(f"Missing or empty native UAT setup script: {setup}")
    require_executable(editor)

    packages = REPO / ".local/packages"
    if packages.resolve() != packages:
        raise PackageError("Use a local package directory without redirected paths.")
    packages.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(prefix="linux-", dir=packages))
    print(f"Retaining Linux build output in {run}", flush=True)
    # UE 5.8 skips appending Linux when any archive path component starts with
    # that platform name, including our linux-* run folder. Name it explicitly.
    archive = run / "archive" / "Linux"
    arguments = [
        str(uat), "-NoP4", "-UTF8Output", "BuildCookRun",
        f"-project={project}", "-target=WarhammerClient", "-platform=Linux", "-clientconfig=Development",
        "-build", "-cook", "-stage", "-pak", "-iostore", "-package", "-archive", "-unattended",
        "-map=/Engine/Maps/Entry", f"-unrealexe={editor}",
        f"-stagingdirectory={run / 'stage'}", f"-archivedirectory={archive}",
        "-UbtArgs=-NoUBA -MaxParallelActions=1",
        "-AdditionalCookerOptions=-NullRHI -RenderOffScreen -NoSplash -nosound -NoLiveCoding -SkipZenStore",
    ]
    # Let this installation's AutomationTool discover its own engine and
    # rules directories even when invoked from another engine's build shell.
    environment = {
        key: value for key, value in os.environ.items()
        if key not in {"GH_TOKEN", "GITHUB_TOKEN", "WH_LIVE_CORE_TEST_URL",
                       "uebp_LOCAL_ROOT", "uebp_EngineSavedFolder"}
        and not key.startswith("WH_CORE_")
    }
    environment["uebp_LogFolder"] = str(run / "uat-logs")
    environment["uebp_FinalLogFolder"] = environment["uebp_LogFolder"]
    # Leave UAT stdout and stderr attached to the foreground terminal.
    subprocess.run(arguments, cwd=REPO, env=environment, check=True)
    check_bundle(archive)
    # The requested path or its resolved parent may have changed while UAT ran.
    current_destination = destination.resolve()
    current_output = output.resolve()
    if current_destination != output or current_output != output:
        raise PackageError("Destination changed during build. Retaining the archive without copying.")
    # copytree reserves a new destination and fails if another process created it.
    # Preserve the complete archive, relative symlinks, modes and any partial copy on failure.
    shutil.copytree(archive, output, symlinks=True)
    return check_bundle(output)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine-root", type=Path, required=True, help="Absolute native UE 5.8 root.")
    parser.add_argument("--destination", type=Path, required=True, help="New absolute Linux folder outside the checkout.")
    args = parser.parse_args(argv)
    try:
        launcher = build_package(args.engine_root, args.destination)
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"RunUAT.sh failed with exit code {error.returncode}.\n")
    except (OSError, PackageError) as error:
        parser.exit(1, f"Linux packaging failed: {error}\n")
    print(f"Copied Linux Game. Runtime unverified. Use --client-executable {shlex.quote(str(launcher))}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
