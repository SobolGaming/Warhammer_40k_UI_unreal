"""Offline Warlord template checks. The final two checks use installed Core 49.4.0."""

import hashlib
import importlib.util
import json
import secrets
import unittest
from pathlib import Path
from unittest.mock import patch
from uuid import uuid4

spec = importlib.util.spec_from_file_location("preset494", Path(__file__).with_name("build_warlord_preset494.py"))
preset = importlib.util.module_from_spec(spec)
spec.loader.exec_module(preset)


class WarlordTemplateTests(unittest.TestCase):
    def test_exact_utf8_bytes(self):
        for path, size, digest, portable in (
            (preset.TEMPLATE, 989670, preset.SHA256, "24cd5f6c804ce819c3e53c0b81d40908b0d36582"),
            (preset.TEMPLATE_C, 998917, preset.SHA256_C, "6c2fc695c486c29668d1fd20d706e75ba4d2d33f"),
        ):
            with self.subTest(path=path.name):
                raw = path.read_bytes()
                self.assertEqual(len(raw), size)
                self.assertEqual(hashlib.sha256(raw).hexdigest(), digest)
                self.assertEqual(hashlib.sha1(raw, usedforsecurity=False).hexdigest(), portable)
                self.assertTrue(raw.endswith(b"\n") and raw.count(b"\n") == 1 and b"\r" not in raw)
                self.assertFalse(b"seed" in raw.lower() or b"game_id" in raw.lower())
                parsed = json.loads(raw.decode("utf-8"))
                self.assertEqual(set(parsed), {"schema_version", "config"})
                self.assertEqual(parsed["schema_version"], "session-create-v6-numerical-identity")

    def test_layout_c_changes_only_the_mission_setup(self):
        b = json.loads(preset.TEMPLATE.read_bytes())["config"]
        c = json.loads(preset.TEMPLATE_C.read_bytes())["config"]
        b_mission, c_mission = b.pop("mission_setup"), c.pop("mission_setup")
        self.assertTrue(b == c)
        for mission, suffix, attacker, defender in ((b_mission, 2, "north", "south"), (c_mission, 3, "west", "east")):
            layout = f"purge-the-foe-vs-disruption-layout-{suffix}"
            self.assertEqual(mission["terrain_layout_id"], layout)
            self.assertEqual(mission["battlefield_layout_id"], layout)
            self.assertEqual(mission["mission_pool_entry_id"], "mission-" + layout)
            self.assertEqual(mission["deployment_map_id"], layout + "-deployment")
            self.assertEqual(mission["attacker_battlefield_edge"], attacker)
            self.assertEqual(mission["defender_battlefield_edge"], defender)
        for key in ("terrain_features", "deployment_zones", "objective_markers"):
            self.assertTrue(b_mission[key] != c_mission[key], key)

    def test_reviewed_warlord_only_game(self):
        config = json.loads(preset.TEMPLATE.read_bytes())["config"]
        self.assertEqual(config["player_ids"], ["player-a", "player-b"])
        self.assertEqual(config["turn_order"], config["player_ids"])
        self.assertFalse(config["allow_legacy_non_strict_rosters"])
        self.assertEqual(config["mission_setup"]["terrain_layout_id"], "purge-the-foe-vs-disruption-layout-2")
        self.assertEqual(config["numerical_identity"]["version"], "engine-numerical-identity-v1")
        armies = config["army_muster_requests"]
        self.assertEqual([a["player_id"] for a in armies], config["player_ids"])
        self.assertEqual([a["force_disposition_id"] for a in armies], ["purge-the-foe", "disruption"])
        self.assertEqual(armies[0]["detachment_selection"]["detachment_ids"], ["coterie-of-the-conceited"])
        for army in armies:
            self.assertTrue(army["roster_legality_required"])
            unit, = army["unit_selections"]
            self.assertEqual(unit["datasheet_id"], "000004077")
            self.assertEqual(unit["unit_selection_id"], "fulgrim")
            self.assertEqual(army["warlord_selection"]["unit_selection_id"], unit["unit_selection_id"])

    def test_ephemeral_values_are_removed_before_serialization(self):
        # Non-serializable sentinels ensure even a temporary dump would fail.
        config = dict(private_rng_seed=object(), game_id=object(), name="caf\u00e9", ids=[2, 1])
        raw = preset.template_bytes(config)
        self.assertTrue(b"caf\xc3\xa9" in raw)
        self.assertEqual(json.loads(raw)["config"], {"name": "caf\u00e9", "ids": [2, 1]})
        self.assertEqual(len(config), 4)
        other = dict(ids=[2, 1], name="caf\u00e9", game_id=object(), private_rng_seed=object())
        self.assertTrue(raw == preset.template_bytes(other))

    def test_incomplete_source_and_non_finite_numbers_fail(self):
        for key in ("private_rng_seed", "game_id"):
            with self.assertRaises(KeyError):
                preset.template_bytes({key: object()})
        with self.assertRaises(ValueError):
            preset.template_bytes(dict(private_rng_seed=object(), game_id=object(), value=float("nan")))

    def test_check_rejects_changed_bytes_without_writing(self):
        with patch.object(preset, "build", return_value=b"changed"), patch.object(Path, "write_bytes") as write:
            with self.assertRaisesRegex(SystemExit, "Missing or changed"):
                preset.main(["--check"])
            write.assert_not_called()

    def test_missing_malformed_or_swapped_layouts_do_not_fall_back(self):
        b, c = preset.TEMPLATE.read_bytes(), preset.TEMPLATE_C.read_bytes()
        expected = {preset.LAYOUT_B: b, preset.LAYOUT_C: c}
        for path, replacement in (
            (preset.TEMPLATE, c), (preset.TEMPLATE_C, b),
            (preset.TEMPLATE_C, b"!" + c[1:]), (preset.TEMPLATE_C, None),
        ):
            files = {preset.TEMPLATE: b, preset.TEMPLATE_C: c, path: replacement}
            with (
                self.subTest(path=path.name, size=len(replacement or b"")),
                patch.object(preset, "build", side_effect=expected.__getitem__),
                patch.object(Path, "is_file", lambda p: files[p] is not None),
                patch.object(Path, "read_bytes", lambda p: files[p]),
                patch.object(Path, "write_bytes") as write,
            ):
                with self.assertRaisesRegex(SystemExit, "Missing or changed .*" + path.name):
                    preset.main(["--check"])
                write.assert_not_called()

    def test_unknown_layout_fails_before_loading_core(self):
        with self.assertRaisesRegex(SystemExit, "Unknown Warlord battlefield"):
            preset.build("purge-the-foe-vs-disruption-layout-4")


@unittest.skipUnless(importlib.util.find_spec("warhammer40k_core"), "Use the isolated Core 49.4.0 interpreter")
class InstalledCoreTests(unittest.TestCase):
    def test_different_game_configs_reproduce_the_same_pinned_file(self):
        for layout, (path, _) in preset.TEMPLATES.items():
            with self.subTest(path=path.name):
                raw = path.read_bytes()
                self.assertTrue(preset.build(layout) == raw)
                self.assertTrue(preset.build(layout) == raw)

    def test_only_completed_create_matches_the_contract(self):
        from warhammer40k_core.adapters import external_contract as contract
        from warhammer40k_core.engine.game_state import GameConfig

        def validate(payload):
            contract.validate_external_request_payload(
                schema_name=contract.SESSION_CREATE_SCHEMA_NAME, payload=payload, payload_name="Warlord create")

        for path in (preset.TEMPLATE, preset.TEMPLATE_C):
            with self.subTest(path=path.name):
                payload = json.loads(path.read_bytes())
                with self.assertRaises(contract.ExternalContractValidationError):
                    validate(payload)
                payload["config"].update(game_id=uuid4().hex, private_rng_seed=secrets.token_hex(32))
                validate(payload)
                # Boolean comparisons avoid logging either ephemeral value on failure.
                restored = GameConfig.from_payload(payload["config"])
                self.assertTrue(restored.to_payload() == payload["config"])


if __name__ == "__main__":
    unittest.main()
