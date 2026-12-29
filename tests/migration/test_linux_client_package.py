"""Offline Linux recipe checks using simulated hosts and files. No Unreal, client or Core."""

import contextlib
import importlib.util
import io
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch


HERE = Path(__file__).resolve().parent


def load_script(module_name, script_name):
    spec = importlib.util.spec_from_file_location(module_name, HERE.parents[1] / "scripts" / script_name)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


package = load_script("linux_client_package", "Build-LinuxClientPackage.py")
launcher = load_script("linux_package_launcher", "Start-Client.py")


def file(path: Path, contents: bytes = b"synthetic") -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(contents)
    return path


def option(arguments, name):
    value, = [value for value in arguments if value.startswith(name + "=")]
    return Path(value.split("=", 1)[1])


def linux_archive(arguments):
    # UE 5.8 AutomationTool, DeploymentContext.cs:507–520.
    folder = option(arguments, "-archivedirectory")
    if any(part.casefold().startswith("linux") for part in folder.parts):
        return folder
    return folder / "Linux"


class LinuxPackageTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.repo = self.root / "client checkout"
        self.engine = self.root / "UE 5.8"
        self.output = self.root / "standalone game/Linux"
        self.project = file(self.repo / "WarhammerClient.uproject")
        self.uat = file(self.engine / "Engine/Build/BatchFiles/RunUAT.sh")
        self.setup = file(self.uat.parent / "Linux/SetupEnvironment.sh")
        self.editor = file(self.engine / "Engine/Binaries/Linux/UnrealEditor")
        self.paks = {
            "global.utoc": b"global index",
            "global.ucas": b"global data",
            "WarhammerClient-Linux.pak": b"assets",
            "WarhammerClient-Linux.utoc": b"index",
            "WarhammerClient-Linux.ucas": b"data",
        }
        self.cli = ["--engine-root", str(self.engine), "--destination", str(self.output)]
        self.enterContext(patch.object(package, "REPO", self.repo))
        self.simulated_env = {name: "stub" for name in (
            "GH_TOKEN", "GITHUB_TOKEN", "WH_CORE_BASE_URL", "WH_CORE_ADMIN_TOKEN", "WH_LIVE_CORE_TEST_URL", "PATH",
            "uebp_LogFolder", "uebp_FinalLogFolder", "uebp_LOCAL_ROOT", "uebp_EngineSavedFolder",
        )}
        self.enterContext(patch.object(os, "environ", dict(self.simulated_env)))
        self.enterContext(patch.object(package.sys, "platform", "linux"))
        self.enterContext(patch.object(package.platform, "machine", return_value="x86_64"))
        self.access = self.enterContext(patch.object(package.os, "access", return_value=True))
        self.command = self.enterContext(patch.object(package.subprocess, "run", side_effect=self.fake_build))
        self.stdout = self.enterContext(contextlib.redirect_stdout(io.StringIO()))
        self.stderr = self.enterContext(contextlib.redirect_stderr(io.StringIO()))

    def fake_build(self, args, **kwargs):
        self.source = linux_archive(args)
        file(self.source / "WarhammerClient.sh")
        file(self.source / "WarhammerClient/Binaries/Linux/WarhammerClient")
        for name, contents in self.paks.items():
            file(self.source / "WarhammerClient/Content/Paks" / name, contents)
        file(self.source / "Engine/extra dependency")
        file(self.source / ".hidden")
        return subprocess.CompletedProcess(args, 0)

    def test_development_game_and_full_copy(self):
        self.assertEqual(package.main(self.cli), 0)
        self.assertEqual(dict(os.environ), self.simulated_env)
        self.command.assert_called_once()
        args, = self.command.call_args.args
        kwargs = self.command.call_args.kwargs
        self.assertEqual(args[0], str(self.uat))
        self.assertTrue(kwargs["check"])
        self.assertEqual(kwargs["cwd"], self.repo)
        self.assertFalse(kwargs.get("shell"))
        self.assertFalse(kwargs.get("capture_output"))
        self.assertIsNone(kwargs.get("stdout"))
        self.assertIsNone(kwargs.get("stderr"))
        self.assertEqual(option(args, "-project"), self.project)
        self.assertEqual(option(args, "-unrealexe"), self.editor)
        run = option(args, "-stagingdirectory").parent
        self.assertEqual(run.parent, self.repo / ".local/packages")
        self.assertEqual(option(args, "-stagingdirectory"), run / "stage")
        self.assertEqual(option(args, "-archivedirectory"), run / "archive/Linux")
        self.assertEqual(self.source, run / "archive/Linux")
        self.assertEqual(kwargs["env"], {
            "PATH": "stub", "uebp_LogFolder": str(run / "uat-logs"), "uebp_FinalLogFolder": str(run / "uat-logs"),
        })
        for expected in ("BuildCookRun", "-target=WarhammerClient", "-platform=Linux",
                         "-clientconfig=Development", "-map=/Engine/Maps/Entry",
                         "-build", "-cook", "-stage", "-pak", "-iostore", "-package", "-archive", "-unattended",
                         "-UbtArgs=-NoUBA -MaxParallelActions=1",
                         "-AdditionalCookerOptions=-NullRHI -RenderOffScreen -NoSplash -nosound -NoLiveCoding -SkipZenStore"):
            self.assertIn(expected, args)
        self.assertFalse({"-run", "-deploy", "-prereqs", "-client"}.intersection(args))
        for path in self.source.rglob("*"):
            if path.is_file():
                self.assertEqual((self.output / path.relative_to(self.source)).read_bytes(), path.read_bytes())
        self.assertIn(str(self.output / "WarhammerClient.sh"), self.stdout.getvalue())
        self.assertIn("Runtime unverified", self.stdout.getvalue())

    def test_copied_wrapper_passes_to_python_attach_without_editor_or_shell(self):
        wrapper = package.build_package(self.engine, self.output)
        self.assertEqual(wrapper, self.output / "WarhammerClient.sh")
        self.command.assert_called_once()
        self.command.reset_mock()
        self.command.side_effect = None
        self.command.return_value = subprocess.CompletedProcess([], 0)
        endpoint = "http://127.0.0.1:8765"
        reference = self.root / "synthetic reference"
        environment = {"WH_CORE_BASE_URL": endpoint}
        with (
            patch.dict(os.environ, {"UE_ROOT": str(self.root / "absent engine")}),
            patch.object(launcher, "editor_path") as editor,
            patch.object(launcher, "verify_core_reference") as verify_reference,
            patch.object(launcher, "verify_installed_core") as verify_runtime,
            patch.object(launcher, "development_environment", return_value=environment) as prepare,
        ):
            status = launcher.main([
                "--client-executable", str(wrapper), "--core-root", str(reference), "--endpoint", endpoint,
            ])
        self.assertEqual(status, 0)
        editor.assert_not_called()
        verify_reference.assert_called_once_with(reference, "49.4.0")
        verify_runtime.assert_called_once_with("49.4.0")
        prepare.assert_called_once_with(endpoint)
        self.command.assert_called_once_with(
            [str(wrapper), "-windowed", "-CoreUrl=" + endpoint, "-WarhammerCoreVersion=49.4.0"], cwd=self.output, env=environment, check=False,
        )

    def test_wrong_host_stops_before_build_or_output(self):
        for host, arch in (("win32", "AMD64"), ("darwin", "x86_64"), ("linux", "aarch64")):
            with self.subTest(host=host, arch=arch), patch.object(package.sys, "platform", host), \
                    patch.object(package.platform, "machine", return_value=arch):
                with self.assertRaisesRegex(package.PackageError, "Linux x86-64"):
                    package.build_package(self.engine, self.output)
        self.command.assert_not_called()
        self.assertFalse((self.repo / ".local").exists())
        self.assertFalse(self.output.exists())

    def test_destination_must_be_fresh_absolute_and_external(self):
        existing = file(self.output / "keep")
        for dest in (self.output, existing, Path("relative"), self.repo / "copy", self.engine / "copy"):
            with self.subTest(dest=dest), self.assertRaises(package.PackageError):
                package.build_package(self.engine, dest)
        self.assertEqual(existing.read_bytes(), b"synthetic")
        self.command.assert_not_called()

    def test_nonexecutable_editor_stops_before_build(self):
        self.access.side_effect = lambda path, mode: path != self.editor
        with self.assertRaisesRegex(package.PackageError, "UnrealEditor"):
            package.build_package(self.engine, self.output)
        self.command.assert_not_called()

    def test_empty_native_setup_script_stops_before_build(self):
        file(self.setup, b"")
        with self.assertRaisesRegex(package.PackageError, "SetupEnvironment.sh"):
            package.build_package(self.engine, self.output)
        self.command.assert_not_called()
        self.assertFalse((self.repo / ".local").exists())

    def test_external_alias_back_into_checkout_stops_before_build(self):
        resolve = Path.resolve

        def redirected(path, **kwargs):
            if path == self.output:
                return self.repo / "copy"
            return resolve(path, **kwargs)

        with patch.object(Path, "resolve", redirected), self.assertRaisesRegex(package.PackageError, "outside"):
            package.build_package(self.engine, self.output)
        self.command.assert_not_called()

    def test_absolute_link_in_archive_stops_before_copy(self):
        # Simulate symlinks without requiring a Windows privilege to create one.
        with patch.object(Path, "is_symlink", lambda path: path.name == "extra dependency"), \
                patch.object(Path, "readlink", return_value=self.project), \
                self.assertRaisesRegex(package.PackageError, "not relocatable"):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_relative_link_outside_archive_stops_before_copy(self):
        resolve = Path.resolve

        def redirect(path, **kwargs):
            if path.name == "extra dependency":
                return self.project
            return resolve(path, **kwargs)

        with (
            patch.object(Path, "is_symlink", lambda path: path.name == "extra dependency"),
            patch.object(Path, "readlink", return_value=Path("../../other/game")),
            patch.object(Path, "resolve", redirect),
            self.assertRaisesRegex(package.PackageError, "not relocatable"),
        ):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_uat_failure_retains_failed_run_and_allows_fresh_retry(self):
        self.command.side_effect = subprocess.CalledProcessError(37, ["synthetic"])
        with self.assertRaises(SystemExit) as failure:
            package.main(self.cli)
        self.assertEqual(failure.exception.code, 1)
        self.assertIn("exit code 37", self.stderr.getvalue())
        failed = option(self.command.call_args.args[0], "-stagingdirectory").parent
        self.assertFalse(self.output.exists())
        self.command.side_effect = self.fake_build
        package.build_package(self.engine, self.output)
        self.assertTrue(failed.is_dir())
        self.assertNotEqual(failed, option(self.command.call_args.args[0], "-stagingdirectory").parent)

    def test_zero_exit_with_wrong_platform_layout_stops_before_copy(self):
        def wrong_platform(args, **kwargs):
            file(linux_archive(args).parent / "LinuxClient/WarhammerClient.sh")
            return subprocess.CompletedProcess(args, 0)
        self.command.side_effect = wrong_platform
        with self.assertRaisesRegex(package.PackageError, "Linux Game folder"):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_missing_or_empty_cooked_files_stop_before_copy(self):
        for name in tuple(self.paks):
            for missing in (True, False):
                with self.subTest(name=name, missing=missing), patch.dict(self.paks):
                    if missing:
                        del self.paks[name]
                    else:
                        self.paks[name] = b""
                    with self.assertRaisesRegex(package.PackageError, "cooked Game"):
                        package.build_package(self.engine, self.output)
                    self.assertFalse(self.output.exists())

    def test_unrelated_container_cannot_replace_missing_game_data(self):
        self.paks["other.ucas"] = self.paks.pop("WarhammerClient-Linux.ucas")
        with self.assertRaisesRegex(package.PackageError, "cooked Game"):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_unrelated_complete_container_cannot_replace_game(self):
        for suffix in (".pak", ".utoc", ".ucas"):
            self.paks["OtherGame-Linux" + suffix] = self.paks.pop("WarhammerClient-Linux" + suffix)
        with self.assertRaisesRegex(package.PackageError, "WarhammerClient-Linux"):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_empty_launcher_or_native_game_stops_before_copy(self):
        for name in ("WarhammerClient.sh", "WarhammerClient/Binaries/Linux/WarhammerClient"):
            with self.subTest(name=name):
                def empty_binary(args, **kwargs):
                    result = self.fake_build(args, **kwargs)
                    file(self.source / name, b"")
                    return result

                self.command.side_effect = empty_binary
                with self.assertRaisesRegex(package.PackageError, "empty"):
                    package.build_package(self.engine, self.output)
                self.assertFalse(self.output.exists())

    def test_nonexecutable_native_game_stops_before_copy(self):
        self.access.side_effect = lambda path, mode: path.name != "WarhammerClient"
        with self.assertRaisesRegex(package.PackageError, "non-executable"):
            package.build_package(self.engine, self.output)
        self.assertFalse(self.output.exists())

    def test_output_created_during_build_is_never_merged(self):
        def racing_build(args, **kwargs):
            file(self.output / "keep")
            return self.fake_build(args, **kwargs)
        self.command.side_effect = racing_build
        with self.assertRaises(FileExistsError):
            package.build_package(self.engine, self.output)
        self.assertEqual(list(self.output.iterdir()), [self.output / "keep"])

    def test_destination_redirected_during_build_stops_before_copy(self):
        # Model parent symlink changes without requiring permission to create Windows links.
        alias = self.root / "external alias/Linux"
        resolve = Path.resolve
        for requested, redirected, target in (
            (self.output, self.output, self.repo),
            (alias, alias, self.engine),
            (alias, self.output, self.repo),
        ):
            with self.subTest(requested=requested, redirected=redirected):
                paths = {requested: self.output}

                def resolve_path(path, **kwargs):
                    return paths[path] if path in paths else resolve(path, **kwargs)

                def racing_build(args, **kwargs):
                    result = self.fake_build(args, **kwargs)
                    paths[redirected] = target / "Linux"
                    return result

                self.command.side_effect = racing_build
                with patch.object(Path, "resolve", resolve_path), patch.object(package.shutil, "copytree") as copy:
                    with self.assertRaisesRegex(package.PackageError, "Destination changed"):
                        package.build_package(self.engine, requested)
                    copy.assert_not_called()
                self.assertFalse((target / "Linux").exists())

    def test_lost_execute_permission_on_copy_is_reported(self):
        self.access.side_effect = lambda path, mode: path != self.output / "WarhammerClient.sh"
        with self.assertRaisesRegex(package.PackageError, "WarhammerClient.sh"):
            package.build_package(self.engine, self.output)
        self.assertTrue((self.output / "WarhammerClient.sh").is_file())
        self.assertNotIn("Copied Linux Game", self.stdout.getvalue())


if __name__ == "__main__":
    unittest.main()
