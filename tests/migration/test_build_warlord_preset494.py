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
        raw = preset.TEMPLATE.read_bytes()
        self.assertEqual(len(raw), 989670)
        self.assertEqual(hashlib.sha256(raw).hexdigest(), preset.SHA256)
        self.assertEqual(hashlib.sha1(raw, usedforsecurity=False).hexdigest(), "24cd5f6c804ce819c3e53c0b81d40908b0d36582")
        self.assertTrue(raw.endswith(b"\n") and raw.count(b"\n") == 1 and b"\r" not in raw)
        self.assertFalse(b"seed" in raw.lower() or b"game_id" in raw.lower())
        parsed = json.loads(raw.decode("utf-8"))
        self.assertEqual(set(parsed), {"schema_version", "config"})
        self.assertEqual(parsed["schema_version"], "session-create-v6-numerical-identity")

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


@unittest.skipUnless(importlib.util.find_spec("warhammer40k_core"), "Use the isolated Core 49.4.0 interpreter")
class InstalledCoreTests(unittest.TestCase):
    def test_different_game_configs_reproduce_the_same_pinned_file(self):
        raw = preset.TEMPLATE.read_bytes()
        self.assertTrue(preset.build() == raw)
        self.assertTrue(preset.build() == raw)

    def test_only_completed_create_matches_the_contract(self):
        from warhammer40k_core.adapters import external_contract as contract
        from warhammer40k_core.engine.game_state import GameConfig

        payload = json.loads(preset.TEMPLATE.read_bytes())

        def validate():
            contract.validate_external_request_payload(
                schema_name=contract.SESSION_CREATE_SCHEMA_NAME, payload=payload, payload_name="Warlord create")

        with self.assertRaises(contract.ExternalContractValidationError):
            validate()
        payload["config"].update(game_id=uuid4().hex, private_rng_seed=secrets.token_hex(32))
        validate()
        # Boolean comparisons avoid logging either ephemeral value on failure.
        restored = GameConfig.from_payload(payload["config"])
        self.assertTrue(restored.to_payload() == payload["config"])


if __name__ == "__main__":
    unittest.main()
