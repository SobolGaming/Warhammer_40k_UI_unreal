"""Offline coverage for the read-only contract report."""

import importlib.util
import json
import unittest
from pathlib import Path
from unittest.mock import patch


script = Path(__file__).resolve().parents[2] / "scripts" / "compare_core_contracts.py"
spec = importlib.util.spec_from_file_location("core_diff", script)
core_diff = importlib.util.module_from_spec(spec)
spec.loader.exec_module(core_diff)
OLD, NEW = "1" * 40, "2" * 40


def bundle(version):
    return {
        "manifest.json": {
            "contract_version": version,
            "registered_decision_type_count": 1,
            "known_external_decision_token_count": 1,
            "proposal_kind_count": 2,
            "example_schema_by_path": {"examples/session.json": "session.schema.json"},
        },
        "openapi.yaml": {
            "info": {"version": version},
            "paths": {"/games": {"get": {"operationId": "read"}, "parameters": []}},
        },
        "examples/decisions/family-coverage.json": {
            "families": [{"decision_type": "choose", "registry_scope": "registered"}],
        },
        "schemas/proposal-payload.schema.json": {
            "oneOf": [{"$ref": "#/$defs/move"}],
            "$defs": {"move": {"properties": {"proposal_kind": {"enum": ["walk", "run"]}}}},
        },
    }


class CompareCoreContracts(unittest.TestCase):
    def setUp(self):
        self.old = bundle("1.0.0")
        self.new = bundle("1.1.0")
        self.mock = self.enterContext(patch.object(core_diff, "git", side_effect=self.read))

    def read(self, root, command, *args):
        if command == "ls-tree":
            self.assertIn("--full-tree", args)
            pin = args[args.index("--") - 1]
            return b"".join(
                f"100644 blob {pin}\t{path}\0".encode()
                for path in ("contracts/schemas/sample.json", "contracts/examples/session.json", core_diff.DECISION_DOC)
            )
        self.assertEqual(command, "cat-file")
        if args[0] == "-t":
            return b"commit\n"
        pin, path = args[1].split(":contracts/")
        return json.dumps({OLD: self.old, NEW: self.new}[pin][path]).encode()

    def test_version_only_openapi_with_additive_interaction_and_changed_files(self):
        self.new["manifest.json"].update(
            registered_decision_type_count=2, known_external_decision_token_count=2, proposal_kind_count=3
        )
        self.new["examples/decisions/family-coverage.json"]["families"].append(
            {"decision_type": "place", "registry_scope": "registered"}
        )
        schema = self.new["schemas/proposal-payload.schema.json"]
        schema["oneOf"].append({"$ref": "#/$defs/place"})
        schema["$defs"]["place"] = {"properties": {"proposal_kind": {"const": "place_unit"}}}
        report = core_diff.compare(".", OLD, NEW)
        self.assertEqual(report["openapi"], "version-only")
        self.assertEqual(report["operations"]["after"], 1)
        self.assertFalse(report["operations"]["changed"])
        self.assertEqual(report["decisions"]["added"], ["place"])
        self.assertEqual(report["proposals"]["added"], ["place_unit"])
        self.assertEqual(report["schemas"]["changed"], ["contracts/schemas/sample.json"])
        self.assertEqual(report["examples"]["changed"], ["contracts/examples/session.json"])
        self.assertEqual(report["review_docs"]["changed"], [core_diff.DECISION_DOC])

    def test_same_version_build_drift(self):
        self.assertEqual(core_diff.compare(".", OLD, OLD)["openapi"], "unchanged")
        self.new = bundle("1.0.0")
        self.old["openapi.yaml"]["paths"]["/old"] = {"delete": {}}
        self.new["openapi.yaml"]["paths"] = {"/games": {"get": {"operationId": "changed"}}, "/new": {"post": {}}}
        report = core_diff.compare(".", OLD, NEW)
        self.assertEqual(report["openapi"], "changed")
        self.assertEqual(report["paths"]["added"], ["/new"])
        self.assertEqual(report["operations"]["changed"], ["GET /games"])
        self.assertEqual(report["operations"]["removed"], ["DELETE /old"])
        self.assertEqual(report["operations"]["added"], ["POST /new"])

    def test_reject_unpinned_or_inconsistent_input(self):
        with self.assertRaises(ValueError):
            core_diff.snapshot(".", "HEAD")
        self.mock.assert_not_called()
        self.new["manifest.json"]["proposal_kind_count"] = 99
        with self.assertRaisesRegex(ValueError, "inventory"):
            core_diff.snapshot(".", NEW)
        self.new["openapi.yaml"]["info"]["version"] = "1.2.0"
        with self.assertRaisesRegex(ValueError, "versions"):
            core_diff.snapshot(".", NEW)


if __name__ == "__main__":
    unittest.main()
