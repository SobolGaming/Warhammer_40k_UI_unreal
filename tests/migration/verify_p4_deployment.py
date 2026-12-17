"""Read-only P4-DEP1 checks against a private prepare_p3c_session.py receipt.

Use --verify after the game closes or --pending while A is editing the pose.
Both modes use only player GETs on the dedicated 127.0.0.1:19159 host.
"""

import http.client
import json
import os
import re
import runpy
import sys
from collections import Counter
from pathlib import Path

# Isolated Python (-I) omits the script directory from the import path.
p3c = runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p3c_session.py")))
A, B = p3c["A"], p3c["B"]

# Exact public fixture identities. Never recover membership by splitting a model ID.
UNIT = "army-alpha:strategic-reserve-unit"
MODEL = "army-alpha:strategic-reserve-unit:core-vehicle-monster:001"
SCOUTS = {
    "army-beta:scout-redeploy-unit:core-intercessor-like:001": (3, 3),
    "army-beta:scout-redeploy-unit:core-intercessor-like:002": (3, 4.8),
    "army-beta:scout-redeploy-unit:core-intercessor-like:003": (3, 6.6),
    "army-beta:scout-redeploy-unit:core-intercessor-like:004": (4.8, 3),
    "army-beta:scout-redeploy-unit:core-intercessor-like:005": (4.8, 4.8),
}


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4-DEP1 failed — {message}")


def read_receipt(receipt):
    local = p3c["LOCAL"]
    require(local.resolve() == local and receipt.parent.resolve() == local
            and re.fullmatch(r"p3c-[0-9a-f]{32}\.json", receipt.name)
            and receipt.resolve() == local / receipt.name and receipt.is_file(),
            "expected a private P3c receipt")
    with receipt.open("rb") as stream:
        raw = stream.read(4097)
    require(len(raw) <= 4096, "oversized receipt")
    saved = json.loads(raw)
    require(re.fullmatch(r"session-p3c-[0-9a-f]{32}", saved["session_id"]), "invalid session")
    for actor in (A, B):
        before = saved["baseline"][actor]
        require(type(before["revision"]) is int and before["revision"] >= 0
                and re.fullmatch(r"[0-9a-f]{64}", before["hash"]), "invalid baseline")
        name = p3c["TOKENS"][actor]
        token = os.environ.get(name, "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token),
                f"missing or invalid {name}")
    return saved


def check_placed(row, owner, unit, x, y, facing):
    pose = row["pose"]
    require(row["state"] == "placed" and row["owner_player_id"] == owner
            and row["unit_instance_id"] == row["rules_unit_instance_id"] == unit
            and "split_origin" not in row and isinstance(pose, dict), "wrong placed model")
    position = pose["position"]
    values = (position["x_inches"], position["y_inches"], position["z_inches"], pose["facing_degrees"])
    require(all(type(value) in (int, float) for value in values) and values == (x, y, 0, facing),
            "unexpected authoritative pose")


def check_board(view, pending):
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    require(isinstance(models, dict) and len(models) == 14
            and all(key and row["entity_kind"] == "model" and row["model_instance_id"] == key
                    for key, row in models.items()), "unexpected model inventory")
    for key, (x, y) in SCOUTS.items():
        check_placed(models[key], B, "army-beta:scout-redeploy-unit", x, y, 180)
    remaining = [row for key, row in models.items() if key not in SCOUTS and key != MODEL]
    require(len(remaining) == 8
            and all(row["owner_player_id"] == A and row["state"] == "undeployed"
                    and row["pose"] is None for row in remaining)
            and Counter(row["unit_instance_id"] for row in remaining)
            == {"army-alpha:deep-strike-unit": 3, "army-alpha:scout-redeploy-unit": 5},
            "expected eight other undeployed models")
    if not pending:
        check_placed(models[MODEL], A, UNIT, 7, 57, 0)
        return
    target = models[MODEL]
    require(target["owner_player_id"] == A and target["unit_instance_id"] == UNIT
            and target["state"] == "undeployed" and target["pose"] is None, "draft was placed")
    if view["viewer_player_id"] == A:
        request, offer = view["pending_decision"], view["pending_proposal"]
        require(request["actor_id"] == offer["player_id"] == A
                and request["decision_type"] == "submit_deployment_placement"
                and request["request_id"] == offer["request_id"]
                and request["payload"]["proposal_request"] == offer
                and offer["unit_instance_id"] == UNIT and offer["model_instance_ids"] == [MODEL],
                "unexpected pending placement")


def main():
    require(len(sys.argv) == 3 and sys.argv[1] in ("--verify", "--pending"),
            "use --verify or --pending followed by the private receipt path")
    pending = sys.argv[1] == "--pending"
    saved = read_receipt(Path(sys.argv[2]))
    session_id = saved["session_id"]
    for actor in (A, B):
        metadata = p3c["request"](actor, f"/sessions/{session_id}")
        p3c["check_metadata"](metadata, session_id, actor)
        revision, view = p3c["projection"](session_id, actor)
        before = saved["baseline"][actor]
        require(metadata["session_state"] == "active" and metadata["game_id"] == view["game_id"]
                and type(revision) is int and metadata["session_revision"] == revision >= before["revision"]
                and metadata["projection_state_hash"] == view["projection_state_hash"]
                and re.fullmatch(r"[0-9a-f]{64}", view["projection_state_hash"])
                and (pending or view["projection_state_hash"] != before["hash"]),
                "inconsistent player snapshot")
        check_board(view, pending)
    print("PASS — both views retain the five scouts and A has the pending request" if pending else
          "PASS — both views show the five scouts, A at (7,57,0) facing 0 degrees and eight undeployed")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, RecursionError) as error:
        # Never echo a receipt path, session ID, credentials or a response body.
        raise SystemExit(f"P4-DEP1 failed — {type(error).__name__}") from None
