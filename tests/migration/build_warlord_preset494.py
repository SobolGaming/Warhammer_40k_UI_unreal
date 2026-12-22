"""Reproduce the opt-in 49.4.0 development preset without starting Core.

Run from the Unreal checkout with .local/core-49.4.0/Scripts/python.exe -I -B
and this file's path. Check by default. Pass --write to emit the pinned bytes.
"""

import argparse
import hashlib
import json
import runpy
from pathlib import Path

REVISION = "743670faed17002c2dfbb846c682e4aa34f8c23e"
SCHEMA = "session-create-v6-numerical-identity"
SHA256 = "2b57952523059dafd42bc121f7b59793fa0765f145573e61f2c5f747ab95624f"
PLEDGE = Path(__file__).resolve().with_name("prepare_p5_pledge494.py")
TEMPLATE = PLEDGE.parents[2] / "Content/RuntimeData/Core" / REVISION / "warlord-template.json"


def template_bytes(config: dict) -> bytes:
    # Work on a copy. Never serialize the two per-game values, even temporarily.
    stripped = config.copy()
    del stripped["game_id"], stripped["private_rng_seed"]
    payload = {"schema_version": SCHEMA, "config": stripped}
    text = json.dumps(payload, ensure_ascii=False, allow_nan=False, sort_keys=True, separators=(",", ":"))
    return (text + "\n").encode("utf-8")


def build() -> bytes:
    from warhammer40k_core.adapters import external_contract as contract

    if contract.EXTERNAL_CONTRACT_VERSION != "49.4.0" or contract.SESSION_CREATE_SCHEMA_VERSION != SCHEMA:
        raise SystemExit("Expected the pinned Core 49.4.0 session-create contract.")
    # configuration() also verifies the exact installed build and the reviewed
    # December sources. Do not call create(), prepare() or any transport helper.
    configuration = runpy.run_path(str(PLEDGE))["configuration"]
    raw = template_bytes(configuration().to_payload())
    if hashlib.sha256(raw).hexdigest() != SHA256:
        raise SystemExit("Warlord preset differs from the reviewed template. No file written.")
    return raw


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--write", action="store_true", help="Write the checked template to Content.")
    modes.add_argument("--check", action="store_true", help="Compare with the shipped template (default).")
    args = parser.parse_args(argv)
    raw = build()
    if args.write:
        TEMPLATE.parent.mkdir(parents=True, exist_ok=True)
        TEMPLATE.write_bytes(raw)
    if not TEMPLATE.is_file() or TEMPLATE.read_bytes() != raw:
        raise SystemExit("Missing or changed Warlord template.")
    print(f"Warlord template verified ({len(raw)} UTF-8 bytes).")


if __name__ == "__main__":
    main()
