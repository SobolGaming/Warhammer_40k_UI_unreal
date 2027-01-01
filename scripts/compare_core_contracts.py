"""Compare two local Core commits without checking out or executing either one.

The report inventories review targets. It does not certify compatibility.
Only the pinned Core bundle format (including JSON-encoded OpenAPI) is read.
"""

import argparse
import json
import os
import re
import subprocess
from pathlib import Path


METHODS = {"get", "put", "post", "delete", "options", "head", "patch", "trace"}
DECISION_DOC = "docs/ADAPTER_DECISION_CONTRACT.md"


def git(root, *args):
    # A partial clone must fail locally if it lacks an object.
    return subprocess.run(
        ["git", "--no-replace-objects", *args],
        cwd=root,
        env={**os.environ, "GIT_ALLOW_PROTOCOL": "", "GIT_NO_LAZY_FETCH": "1"},
        check=True,
        capture_output=True,
    ).stdout


def index(rows, key):
    result = {}
    for row in rows:
        name = row[key]
        if not isinstance(name, str) or not name or name in result:
            raise ValueError(f"Invalid or duplicate {key}")
        result[name] = row
    return result


def proposal_kinds(schema):
    """Expand shared branches such as normal_move and advance for the inventory."""
    result = {}
    for variant in schema["oneOf"]:
        definition = variant["$ref"].removeprefix("#/$defs/")
        branch = schema["$defs"][definition]
        kind = branch.get("properties", {}).get("proposal_kind")
        if kind is None:
            # The same union also covers distinct submission_kind payloads.
            continue
        for name in kind["enum"] if "enum" in kind else [kind["const"]]:
            if not isinstance(name, str) or not name or name in result:
                raise ValueError("Invalid or duplicate proposal_kind")
            result[name] = definition
    return result


def snapshot(root, pin):
    if not re.fullmatch("[0-9a-fA-F]{40}", pin) or git(root, "cat-file", "-t", pin).strip() != b"commit":
        raise ValueError("Supply a full 40-digit local Core commit SHA")

    def read(path):
        return json.loads(git(root, "cat-file", "blob", f"{pin}:contracts/{path}"))

    manifest = read("manifest.json")
    api = read("openapi.yaml")
    version = api["info"].pop("version")
    if not version or version != manifest["contract_version"]:
        raise ValueError(f"OpenAPI and manifest versions disagree at {pin}")
    coverage = read("examples/decisions/family-coverage.json")
    decisions = index(coverage["families"], "decision_type")
    schema = read("schemas/proposal-payload.schema.json")
    proposals = proposal_kinds(schema)
    registered = sum(row["registry_scope"] == "registered" for row in decisions.values())
    if (registered != manifest["registered_decision_type_count"]
            or len(decisions) != manifest["known_external_decision_token_count"]
            or len(proposals) != manifest["proposal_kind_count"]):
        raise ValueError(f"Decision or proposal inventory disagrees with the manifest at {pin}")

    # Read actual blob IDs so edits are visible even with a stale manifest.
    files = {}
    # Resolve path filters from the top level just like cat-file, even
    # when the supplied repository path is a subdirectory.
    tree = git(root, "ls-tree", "--full-tree", "-r", "-z", pin, "--", "contracts/", DECISION_DOC)
    for entry in tree.decode("utf-8").split("\0"):
        if entry:
            metadata, path = entry.split("\t", 1)
            files[path] = metadata.split()[2]
    operations = {
        f"{method.upper()} {path}": operation
        for path, item in api["paths"].items()
        for method, operation in item.items()
        if method in METHODS
    }
    return (
        {"commit": pin, "contract": version, "registered_decisions": registered},
        api,
        {
            "paths": api["paths"],
            "operations": operations,
            "decisions": decisions,
            "proposals": proposals,
            "proposal_definitions": schema["$defs"],
            "schemas": {k: v for k, v in files.items() if k.startswith("contracts/schemas/")},
            "examples": {k: v for k, v in files.items() if k.startswith("contracts/examples/")},
            "example_bindings": manifest["example_schema_by_path"],
            "review_docs": {k: v for k, v in files.items() if k.endswith(".md")},
        },
    )


def delta(before, after):
    return {
        "before": len(before),
        "after": len(after),
        "added": sorted(after.keys() - before.keys()),
        "removed": sorted(before.keys() - after.keys()),
        "changed": sorted(k for k in before.keys() & after.keys() if before[k] != after[k]),
    }


def compare(root, before, after):
    old, old_api, old_index = snapshot(root, before)
    new, new_api, new_index = snapshot(root, after)
    api_change = "unchanged"
    if old_api != new_api:
        api_change = "changed"
    elif old["contract"] != new["contract"]:
        api_change = "version-only"
    return {
        "before": old,
        "after": new,
        "openapi": api_change,
        **{key: delta(old_index[key], new_index[key]) for key in old_index},
        "limits": (
            "Review input only. Operations compare inline method definitions. "
            "Review shared schemas, proposal definitions, viewer data and behavior separately. "
            "Run representative client interactions on the new pin."
        ),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core-root", required=True, type=Path, help="Existing local Core Git repository")
    parser.add_argument("--before", required=True, help="Full previous Core commit SHA")
    parser.add_argument("--after", required=True, help="Full candidate Core commit SHA")
    args = parser.parse_args()
    try:
        report = compare(args.core_root, args.before, args.after)
    except subprocess.CalledProcessError as exc:
        parser.error(f"Cannot read pinned Core object or bundle at {exc.cmd[-1]}. Check the local commits.")
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        parser.error(f"Cannot compare Core contract bundles: {exc}")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
