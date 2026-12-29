"""Portable launcher logic tests; no Core, engine, service or GUI is executed."""

import argparse
import contextlib
import importlib.util
import io
from itertools import product
from pathlib import Path
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / "scripts/Start-Client.py"
SPEC = importlib.util.spec_from_file_location("manual_client_launcher", SCRIPT)
launcher = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(launcher)

# This retired installation remains a mismatch input, never an available runtime.
RETIRED_493 = (
    "c343c5b43614dfe6b2c42a50818c38dbdf8d98d1",
    "warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f",
    3480,
)


class ManualClientTests(unittest.TestCase):
    def test_runtime_profiles_remain_distinct_exact_snapshots(self):
        self.assertEqual(set(launcher.CORE_PROFILES), {"49.6.0", "49.5.0", "49.4.0"})
        self.assertEqual(launcher.DEFAULT_CORE_VERSION, "49.4.0")
        self.assertEqual(launcher.CORE_PROFILES["49.6.0"], (
            "275cd2ffc4c140373a54a3c5062a9801fdf471a0",
            "warhammer40k-core-v2:runtime-tree-sha256-v1:4cf06a0aa748abb56c7b4465422ade4446a21736b3888fa1bb18c7494bacbccd",
            3617,
        ))
        self.assertEqual(launcher.CORE_PROFILES["49.5.0"], (
            "5429e04139c7378ed6e5e95ee0ec537a90f53a95",
            "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326",
            3549,
        ))
        self.assertEqual(launcher.CORE_PROFILES["49.4.0"], (
            "743670faed17002c2dfbb846c682e4aa34f8c23e",
            "warhammer40k-core-v2:runtime-tree-sha256-v1:0a6c9c223db5031b0eb2edd294b796912bdc7e2ce81bb944b99014f8f5886021",
            3512,
        ))
        self.assertEqual(launcher.CORE_PROFILES[launcher.DEFAULT_CORE_VERSION], (
            launcher.CORE_COMMIT, launcher.CORE_BUILD, launcher.CORE_RESOURCE_COUNT,
        ))

    def test_unsupported_profile_is_rejected_before_runtime_checks(self):
        unsupported = ("44.3.33", "44.5.0", "46.0.0", "49.3.0", "49.4.0\0", "49.4.1", "49.5", "49.5.1", "49.6", "49.6.1")
        for selection, version in product(("--client-executable", "--engine-root"), unsupported):
            with (
                self.subTest(selection=selection, version=version),
                patch.object(launcher, "packaged_path") as packaged,
                patch.object(launcher, "editor_path") as editor,
                patch.object(launcher, "verify_core_reference") as reference,
                patch.object(launcher, "verify_installed_core") as check,
                patch.object(launcher, "development_environment") as environment,
                patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run,
                contextlib.redirect_stderr(io.StringIO()) as errors,
            ):
                with self.assertRaises(SystemExit) as failure:
                    launcher.main([
                        selection, "synthetic", "--endpoint", "http://127.0.0.1:8765",
                        "--core-root", "synthetic-core", "--core-version", version,
                    ])
                self.assertEqual(failure.exception.code, 2)
                self.assertIn("--core-version", errors.getvalue())
                self.assertIn(repr(version), errors.getvalue())
                packaged.assert_not_called()
                editor.assert_not_called()
                reference.assert_not_called()
                check.assert_not_called()
                environment.assert_not_called()
                run.assert_not_called()

    def test_opt_in_matches_reference_runtime_and_native_player_profile(self):
        endpoint = "http://127.0.0.1:8765"
        for selection, version in product(("--client-executable", "--engine-root"), ("49.4.0", "49.5.0", "49.6.0")):
            with (
                self.subTest(selection=selection, version=version),
                patch.object(launcher, "packaged_path", return_value=Path("synthetic.exe")),
                patch.object(launcher, "editor_path", return_value=Path("synthetic-editor")),
                patch.object(launcher.Path, "is_file", return_value=True),
                patch.object(launcher, "verify_core_reference") as reference,
                patch.object(launcher, "verify_installed_core") as installed,
                patch.dict(launcher.os.environ, {
                    "WH_CORE_ADMIN_TOKEN": "synthetic-admin", "WH_CORE_PLAYER_TOKEN": "synthetic-a",
                    "WH_CORE_PLAYER_B_TOKEN": "synthetic-b", "WH_CORE_SPECTATOR_TOKEN": "synthetic-watch",
                }, clear=True),
                patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run,
                contextlib.redirect_stdout(io.StringIO()),
            ):
                result = launcher.main([
                    selection, "synthetic", "--endpoint", endpoint,
                    "--core-root", "synthetic-core", "--core-version", version,
                ])
                self.assertEqual(result, 0)
                reference.assert_called_once_with(Path("synthetic-core").resolve(), version)
                installed.assert_called_once_with(version)
                self.assertNotIn("WH_CORE_SPECTATOR_TOKEN", run.call_args.kwargs["env"])
                self.assertIn("WH_CORE_SPECTATOR_TOKEN", launcher.os.environ)
                run.assert_called_once()
                prefix = (["synthetic.exe"] if selection == "--client-executable" else
                          ["synthetic-editor", str(launcher.REPO_ROOT / "WarhammerClient.uproject"), "-game"])
                self.assertEqual(run.call_args.args[0], prefix + [
                    "-windowed", "-CoreUrl=" + endpoint, "-WarhammerCoreVersion=" + version,
                ])

    def test_repeated_profile_is_rejected_before_startup(self):
        for version, other in product(("49.4.0", "49.5.0", "49.6.0"), repeat=2):
            with (
                self.subTest(version=version, other=other),
                patch.object(launcher, "packaged_path") as packaged,
                patch.object(launcher, "verify_installed_core") as installed,
                patch.object(launcher, "development_environment") as environment,
                patch.object(launcher.subprocess, "run") as run,
                contextlib.redirect_stderr(io.StringIO()) as errors,
            ):
                with self.assertRaises(SystemExit) as failure:
                    launcher.main([
                        "--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:19159/",
                        "--core-version", version, "--core-version=" + other,
                    ])
                self.assertEqual(failure.exception.code, 2)
                self.assertIn("--core-version may be specified only once", errors.getvalue())
                packaged.assert_not_called()
                installed.assert_not_called()
                environment.assert_not_called()
                run.assert_not_called()

    def test_explicit_retained_profiles_keep_original_arguments(self):
        with (
            patch.object(launcher, "packaged_path", return_value=Path("synthetic.exe")),
            patch.object(launcher, "verify_installed_core") as check,
            patch.object(launcher, "development_environment", return_value={}),
            patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run,
            contextlib.redirect_stdout(io.StringIO()),
        ):
            self.assertEqual(launcher.main([
                "--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:8765",
                "--core-version", "49.4.0",
            ]), 0)
        check.assert_called_once_with("49.4.0")
        self.assertEqual(run.call_args.args[0], ["synthetic.exe", "-windowed", "-CoreUrl=http://127.0.0.1:8765", "-WarhammerCoreVersion=49.4.0"])

    def test_installed_identity_default_rejects_an_older_or_wrong_resource_runtime(self):
        core = types.ModuleType("warhammer40k_core")
        core.__file__ = str(Path(sys.prefix) / "synthetic-core" / "__init__.py")
        identity_module = types.ModuleType("warhammer40k_core.build_identity")
        for build, count, accepted in (
            (launcher.CORE_BUILD, 3512, True),
            (launcher.CORE_PROFILES["49.6.0"][1], 3617, False),
            (launcher.CORE_PROFILES["49.5.0"][1], 3549, False),
            (RETIRED_493[1], RETIRED_493[2], False),
            (launcher.CORE_BUILD, 3511, False),
            ("warhammer40k-core-v2:runtime-tree-sha256-v1:ae914a56833e43a3bbf086730b354c7a18673ccc15ca93e4b474347b95380f19", 3256, False),
            ("warhammer40k-core-v2:runtime-tree-sha256-v1:0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba", 3130, False),
            ("warhammer40k-core-v2:runtime-tree-sha256-v1:65fc8414407ae5d6a8ea779c8e737a22733459094db679a160c60f6e2129f96a", 3116, False),
        ):
            identity_module.verified_engine_build_identity = lambda: types.SimpleNamespace(build_id=build, resource_count=count)
            with self.subTest(build=build, count=count), patch.dict(sys.modules, {core.__name__: core, identity_module.__name__: identity_module}), patch.object(launcher.sys, "version_info", (3, 14, 5)), patch.object(launcher.sys, "flags", types.SimpleNamespace(isolated=1)), patch.object(launcher.sys, "dont_write_bytecode", True):
                if accepted:
                    launcher.verify_installed_core()
                else:
                    with self.assertRaisesRegex(launcher.StartupError, "differs from selected contract 49.4.0"):
                        launcher.verify_installed_core()

    def test_opt_in_requires_both_selected_build_and_resource_count(self):
        core = types.ModuleType("warhammer40k_core")
        core.__file__ = str(Path(sys.prefix) / "synthetic-core" / "__init__.py")
        identity_module = types.ModuleType("warhammer40k_core.build_identity")
        identity = types.SimpleNamespace()
        identity_module.verified_engine_build_identity = lambda: identity
        with (
            patch.dict(sys.modules, {core.__name__: core, identity_module.__name__: identity_module}),
            patch.object(launcher.sys, "version_info", (3, 14, 5)),
            patch.object(launcher.sys, "flags", types.SimpleNamespace(isolated=1)),
            patch.object(launcher.sys, "dont_write_bytecode", True),
        ):
            sources = {**launcher.CORE_PROFILES, "49.3.0": RETIRED_493}
            for version, build, count in product(launcher.CORE_PROFILES, sources, sources):
                with self.subTest(selected=version, build_source=build, count_source=count):
                    identity.build_id = sources[build][1]
                    identity.resource_count = sources[count][2]
                    if version == build == count:
                        launcher.verify_installed_core(version)
                    else:
                        with self.assertRaisesRegex(launcher.StartupError, f"differs from selected contract {version}"):
                            launcher.verify_installed_core(version)

    def test_opt_in_reference_requires_selected_clean_commit(self):
        sources = {**launcher.CORE_PROFILES, "49.3.0": RETIRED_493}
        for version, reference in product(launcher.CORE_PROFILES, sources):
            for changes in ("", " M synthetic.py\n"):
                completed = [
                    subprocess.CompletedProcess([], 0, stdout=sources[reference][0] + "\n"),
                    subprocess.CompletedProcess([], 0, stdout=changes),
                ]
                with (
                    self.subTest(selected=version, reference=reference, dirty=bool(changes)),
                    patch.object(launcher.Path, "is_file", return_value=True),
                    patch.object(launcher.subprocess, "run", side_effect=completed),
                ):
                    if version == reference and not changes:
                        launcher.verify_core_reference(Path("synthetic-core"), version)
                    else:
                        with self.assertRaisesRegex(launcher.StartupError, "must be clean at the selected revision"):
                            launcher.verify_core_reference(Path("synthetic-core"), version)

    def test_origin_validation_refuses_remote_and_embedded_values(self):
        self.assertEqual(launcher.local_endpoint("http://127.0.0.1:8765/"), "http://127.0.0.1:8765")
        self.assertEqual(launcher.local_endpoint("http://127.0.0.1:08765/"), "http://127.0.0.1:8765")
        for endpoint in ("http://example.com:8765", "https://127.0.0.1:8765", "http://[::1]:8765", "http://127.0.0.2:8765", "http://user:synthetic@127.0.0.1:8765", "http://127.0.0.1:8765/path", "http://127.0.0.1:8765/?x=y", "http://127.0.0.1"):
            with self.subTest(endpoint=endpoint), self.assertRaises(argparse.ArgumentTypeError):
                launcher.local_endpoint(endpoint)

    def test_existing_environment_is_preserved_without_importing_defaults(self):
        original = {"WH_CORE_ADMIN_TOKEN": "synthetic_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_player", "WH_CORE_PLAYER_B_TOKEN": "synthetic_player_b", "KEEP": "yes"}
        result = launcher.development_environment("http://127.0.0.1:8765", original)
        self.assertEqual(result["WH_CORE_ADMIN_TOKEN"], original["WH_CORE_ADMIN_TOKEN"])
        self.assertEqual(result["WH_CORE_PLAYER_B_TOKEN"], original["WH_CORE_PLAYER_B_TOKEN"])
        self.assertIsNot(result, original)
        self.assertEqual(result["WH_CORE_BASE_URL"], "http://127.0.0.1:8765")
        self.assertNotIn("WH_CORE_BASE_URL", original)

    def test_player_launch_does_not_inherit_a_spectator_credential(self):
        original = {name: "synthetic" for name in (
            "WH_CORE_ADMIN_TOKEN", "WH_CORE_PLAYER_TOKEN", "WH_CORE_PLAYER_B_TOKEN", "WH_CORE_SPECTATOR_TOKEN"
        )}
        result = launcher.development_environment("http://127.0.0.1:8765", original)
        self.assertNotIn("WH_CORE_SPECTATOR_TOKEN", result)
        self.assertIn("WH_CORE_SPECTATOR_TOKEN", original)

    def test_missing_environment_uses_only_named_stubbed_constants_silently(self):
        registry = types.ModuleType("warhammer40k_core.adapters.access_control")
        registry.DEV_ADMIN_TOKEN = "synthetic_default_admin"
        registry.DEV_PLAYER_A_TOKEN = "synthetic_default_player"
        registry.DEV_PLAYER_B_TOKEN = "synthetic_default_player_b"
        captured = io.StringIO()
        with patch.dict(sys.modules, {registry.__name__: registry}), contextlib.redirect_stdout(captured), contextlib.redirect_stderr(captured):
            result = launcher.development_environment("http://127.0.0.1:8765", {})
        self.assertEqual(result["WH_CORE_ADMIN_TOKEN"], registry.DEV_ADMIN_TOKEN)
        self.assertEqual(result["WH_CORE_PLAYER_TOKEN"], registry.DEV_PLAYER_A_TOKEN)
        self.assertEqual(result["WH_CORE_PLAYER_B_TOKEN"], registry.DEV_PLAYER_B_TOKEN)
        self.assertEqual(captured.getvalue(), "")

    def test_invalid_token_is_rejected_without_disclosing_it(self):
        with self.assertRaises(launcher.StartupError) as failure:
            launcher.development_environment("http://127.0.0.1:8765", {"WH_CORE_ADMIN_TOKEN": "synthetic invalid value", "WH_CORE_PLAYER_TOKEN": "synthetic_player", "WH_CORE_PLAYER_B_TOKEN": "synthetic_player_b"})
        self.assertNotIn("synthetic invalid value", str(failure.exception))

    def test_partial_defaults_keep_existing_principals_and_input_mapping(self):
        registry = types.ModuleType("warhammer40k_core.adapters.access_control")
        registry.DEV_ADMIN_TOKEN = "synthetic_default_admin"
        registry.DEV_PLAYER_A_TOKEN = "synthetic_default_player_a"
        registry.DEV_PLAYER_B_TOKEN = "synthetic_default_player_b"
        original = {"WH_CORE_ADMIN_TOKEN": "synthetic_override_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_override_player_a"}
        with patch.dict(sys.modules, {registry.__name__: registry}):
            result = launcher.development_environment("http://127.0.0.1:8765", original)
        self.assertEqual(result["WH_CORE_ADMIN_TOKEN"], original["WH_CORE_ADMIN_TOKEN"])
        self.assertEqual(result["WH_CORE_PLAYER_TOKEN"], original["WH_CORE_PLAYER_TOKEN"])
        self.assertEqual(result["WH_CORE_PLAYER_B_TOKEN"], registry.DEV_PLAYER_B_TOKEN)
        self.assertNotIn("WH_CORE_PLAYER_B_TOKEN", original)
        self.assertNotIn("WH_CORE_BASE_URL", original)

    def test_invalid_player_b_never_falls_back_to_another_credential(self):
        for bad in ("synthetic private value", "x" * 257, "non_ascii_é"):
            original = {"WH_CORE_ADMIN_TOKEN": "synthetic_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_player_a", "WH_CORE_PLAYER_B_TOKEN": bad}
            captured = io.StringIO()
            with self.subTest(kind="invalid player-b"), contextlib.redirect_stdout(captured), contextlib.redirect_stderr(captured), self.assertRaises(launcher.StartupError) as failure:
                launcher.development_environment("http://127.0.0.1:8765", original)
            self.assertIn("WH_CORE_PLAYER_B_TOKEN", str(failure.exception))
            self.assertNotIn(bad, str(failure.exception))
            self.assertEqual(captured.getvalue(), "")
            self.assertEqual(original["WH_CORE_PLAYER_B_TOKEN"], bad)

    def test_missing_player_b_default_fails_without_borrowing_admin_or_player_a(self):
        registry = types.ModuleType("warhammer40k_core.adapters.access_control")
        registry.DEV_ADMIN_TOKEN = "synthetic_default_admin"
        registry.DEV_PLAYER_A_TOKEN = "synthetic_default_player_a"
        original = {"WH_CORE_ADMIN_TOKEN": "synthetic_override_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_override_player_a"}
        with patch.dict(sys.modules, {registry.__name__: registry}), self.assertRaises(launcher.StartupError) as failure:
            launcher.development_environment("http://127.0.0.1:8765", original)
        self.assertEqual(str(failure.exception), "The selected Core development credential registry is unavailable.")
        self.assertNotIn("WH_CORE_PLAYER_B_TOKEN", original)

    def test_main_checks_runtime_before_environment_and_launches_client_only(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = Path(directory)
            (repo / "WarhammerClient.uproject").touch()
            engine = repo / "ue"
            editor = engine / "Engine/Binaries/Win64/UnrealEditor.exe"
            editor.parent.mkdir(parents=True)
            editor.touch()
            events = []
            environment = {"WH_CORE_ADMIN_TOKEN": "synthetic_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_player"}
            def checked(version):
                self.assertEqual(version, "49.4.0")
                events.append("runtime")
            def prepared(endpoint):
                self.assertEqual(events, ["runtime"])
                events.append("environment")
                return environment
            with patch.object(launcher, "REPO_ROOT", repo), patch.object(launcher.sys, "platform", "win32"), patch.object(launcher, "verify_installed_core", side_effect=checked), patch.object(launcher, "development_environment", side_effect=prepared), patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run, contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertEqual(launcher.main(["--engine-root", str(engine), "--endpoint", "http://127.0.0.1:8765/"]), 0)
            self.assertEqual(run.call_count, 1)
            self.assertEqual(run.call_args.args[0], [str(editor.resolve()), str(repo / "WarhammerClient.uproject"), "-game", "-windowed", "-CoreUrl=http://127.0.0.1:8765", "-WarhammerCoreVersion=49.4.0"])
            self.assertIs(run.call_args.kwargs["env"], environment)
            self.assertNotIn("shell", run.call_args.kwargs)
            self.assertNotIn("synthetic_admin", output.getvalue())

    def test_runtime_failure_prevents_environment_and_client_launch(self):
        with patch.object(launcher, "editor_path", return_value=Path("synthetic-editor")), patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher, "verify_installed_core", side_effect=launcher.StartupError("runtime mismatch")), patch.object(launcher, "development_environment") as environment, patch.object(launcher.subprocess, "run") as run, contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--engine-root", ".", "--endpoint", "http://127.0.0.1:8765"])
        self.assertEqual(failure.exception.code, 2)
        environment.assert_not_called()
        run.assert_not_called()

    def test_packaged_client_uses_its_folder_without_editor_or_project(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            executable = root / "packaged client with spaces" / "WarhammerClient.exe"
            executable.parent.mkdir()
            executable.touch()
            environment = {"WH_CORE_ADMIN_TOKEN": "synthetic_admin", "WH_CORE_PLAYER_TOKEN": "synthetic_player"}
            events = []
            def checked(version):
                self.assertEqual(version, "49.4.0")
                events.append("runtime")
            def prepared(endpoint):
                self.assertEqual(events, ["runtime"])
                events.append("environment")
                return environment
            with patch.object(launcher, "REPO_ROOT", root / "absent source checkout"), patch.object(launcher.sys, "platform", "win32"), patch.dict(launcher.os.environ, {"UE_ROOT": str(root / "absent engine")}), patch.object(launcher, "editor_path") as editor, patch.object(launcher, "verify_installed_core", side_effect=checked), patch.object(launcher, "development_environment", side_effect=prepared), patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run, contextlib.redirect_stdout(io.StringIO()) as output:
                self.assertEqual(launcher.main(["--client-executable", str(executable), "--endpoint", "http://127.0.0.1:8765"]), 0)
            editor.assert_not_called()
            run.assert_called_once()
            self.assertEqual(run.call_args.args[0], [str(executable.resolve()), "-windowed", "-CoreUrl=http://127.0.0.1:8765", "-WarhammerCoreVersion=49.4.0"])
            self.assertEqual(run.call_args.kwargs["cwd"], executable.parent)
            self.assertIs(run.call_args.kwargs["env"], environment)
            self.assertNotIn("shell", run.call_args.kwargs)
            self.assertNotIn("synthetic_admin", output.getvalue())

    def test_editor_route_still_uses_engine_environment_default(self):
        with patch.dict(launcher.os.environ, {"UE_ROOT": "synthetic engine with spaces"}), patch.object(launcher, "editor_path", return_value=Path("synthetic-editor")) as editor, patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher, "verify_installed_core"), patch.object(launcher, "development_environment", return_value={}), patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run, contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(launcher.main(["--endpoint", "http://127.0.0.1:8765"]), 0)
        editor.assert_called_once_with(Path("synthetic engine with spaces").resolve())
        self.assertEqual(run.call_args.args[0][1:3], [str(launcher.REPO_ROOT / "WarhammerClient.uproject"), "-game"])
        self.assertEqual(run.call_args.kwargs["cwd"], launcher.REPO_ROOT)

    def test_explicit_editor_and_packaged_selection_conflict_before_runtime(self):
        with patch.object(launcher, "verify_installed_core") as check, patch.object(launcher.subprocess, "run") as run, contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--engine-root", ".", "--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:8765"])
        self.assertEqual(failure.exception.code, 2)
        check.assert_not_called()
        run.assert_not_called()

    def test_missing_packaged_client_fails_before_core_or_credentials(self):
        with tempfile.TemporaryDirectory() as directory, patch.object(launcher.sys, "platform", "win32"), patch.object(launcher, "verify_installed_core") as check, patch.object(launcher, "development_environment") as environment, patch.object(launcher.subprocess, "run") as run, contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--client-executable", str(Path(directory) / "absent.exe"), "--endpoint", "http://127.0.0.1:8765"])
        self.assertEqual(failure.exception.code, 2)
        check.assert_not_called()
        environment.assert_not_called()
        run.assert_not_called()

    def test_packaged_runtime_failure_does_not_import_credentials_or_launch(self):
        with patch.object(launcher, "packaged_path", return_value=Path("synthetic.exe")), patch.object(launcher, "verify_installed_core", side_effect=launcher.StartupError("runtime mismatch")), patch.object(launcher, "development_environment") as environment, patch.object(launcher.subprocess, "run") as run, contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:8765"])
        self.assertEqual(failure.exception.code, 2)
        environment.assert_not_called()
        run.assert_not_called()

    def test_packaged_child_return_codes_are_preserved_without_stopping_core(self):
        for returncode, expected in ((7, 7), (-9, 1)):
            with self.subTest(returncode=returncode), patch.object(launcher, "packaged_path", return_value=Path("synthetic.exe")), patch.object(launcher, "verify_installed_core"), patch.object(launcher, "development_environment", return_value={}), patch.object(launcher.subprocess, "run", return_value=subprocess.CompletedProcess([], returncode)) as run, contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(launcher.main(["--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:8765"]), expected)
                run.assert_called_once()

    def test_packaged_launch_os_error_is_sanitized(self):
        with patch.object(launcher, "packaged_path", return_value=Path("synthetic.exe")), patch.object(launcher, "verify_installed_core"), patch.object(launcher, "development_environment", return_value={}), patch.object(launcher.subprocess, "run", side_effect=OSError("synthetic private detail")), contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as output:
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--client-executable", "synthetic.exe", "--endpoint", "http://127.0.0.1:8765"])
        self.assertEqual(failure.exception.code, 2)
        self.assertNotIn("synthetic private detail", output.getvalue())

    def test_windows_package_requires_exe_file(self):
        with patch.object(launcher.sys, "platform", "win32"), patch.object(launcher.Path, "is_file", return_value=True):
            with self.assertRaises(launcher.StartupError):
                launcher.packaged_path(Path("synthetic.txt"))

    def test_linux_package_executable_check_is_source_logic_only(self):
        with patch.object(launcher.sys, "platform", "linux"), patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher.os, "access", return_value=False):
            with self.assertRaises(launcher.StartupError):
                launcher.packaged_path(Path("synthetic-client"))
        with patch.object(launcher.sys, "platform", "linux"), patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher.os, "access", return_value=True):
            self.assertEqual(launcher.packaged_path(Path("synthetic-client")), Path("synthetic-client"))

    def test_linux_binary_selection_is_source_logic_only(self):
        with patch.object(launcher.sys, "platform", "linux"), patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher.os, "access", return_value=True):
            self.assertEqual(launcher.editor_path(Path("ue")), Path("ue/Engine/Binaries/Linux/UnrealEditor"))

    def test_help_does_not_check_runtime_or_launch(self):
        with patch.object(launcher, "verify_installed_core") as check, patch.object(launcher.subprocess, "run") as run, contextlib.redirect_stdout(io.StringIO()) as output:
            with self.assertRaises(SystemExit) as failure:
                launcher.main(["--help"])
        self.assertEqual(failure.exception.code, 0)
        for version in ("49.4.0", "49.5.0", "49.6.0"):
            self.assertIn(version, output.getvalue())
        for version in ("44.3.33", "44.5.0", "46.0.0", "49.3.0"):
            self.assertNotIn(version, output.getvalue())
        check.assert_not_called()
        run.assert_not_called()

    def test_optional_core_reference_uses_two_bounded_readonly_checks(self):
        completed = [subprocess.CompletedProcess([], 0, stdout=launcher.CORE_COMMIT + "\n"), subprocess.CompletedProcess([], 0, stdout="")]
        with patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher.subprocess, "run", side_effect=completed) as run:
            launcher.verify_core_reference(Path("synthetic-core"))
        self.assertEqual(run.call_count, 2)
        for call in run.call_args_list:
            self.assertEqual(call.kwargs["timeout"], 15)
            self.assertNotIn("shell", call.kwargs)

    def test_optional_core_reference_sanitizes_timeout(self):
        with patch.object(launcher.Path, "is_file", return_value=True), patch.object(launcher.subprocess, "run", side_effect=subprocess.TimeoutExpired(["synthetic-private-detail"], 15)):
            with self.assertRaises(launcher.StartupError) as failure:
                launcher.verify_core_reference(Path("synthetic-core"))
        self.assertNotIn("synthetic-private-detail", str(failure.exception))


if __name__ == "__main__":
    unittest.main()
