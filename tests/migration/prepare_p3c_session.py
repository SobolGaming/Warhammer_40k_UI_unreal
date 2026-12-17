"""Test-only P3c setup on an already verified, dedicated 127.0.0.1:19159 host.

Follow the first five decisions in Core's ai/canonical_deployment.py through
public HTTP. Never resume or retry a mutation. Only --verify reads a prior ID.
"""

import argparse
import hashlib
import http.client
import json
import os
import re
import secrets
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
LOCAL = ROOT / ".local"
PIN = "c343c5b43614dfe6b2c42a50818c38dbdf8d98d1"
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f"
FIXTURE_SHA256 = "e42a429ece3ad10ad4710cc351ade3308de10eb02992264a72960e7157fe87b3"
ADMIN, A, B = "administrator", "player-a", "player-b"
TOKENS = {ADMIN: "WH_CORE_ADMIN_TOKEN", A: "WH_CORE_PLAYER_TOKEN", B: "WH_CORE_PLAYER_B_TOKEN"}
FIXED = "fixed:assassination:bring_it_down"
STEPS = (
    (A, "select_secondary_missions", FIXED),
    (B, "select_secondary_missions", FIXED),
    (A, "select_reserve_declaration", "complete_reserve_declarations"),
    (B, "select_deployment_unit", "deploy:army-beta:scout-redeploy-unit"),
    (B, "submit_deployment_placement", None),
)


def require(condition, message):
    if not condition:
        raise SystemExit(f"P3c failed — {message}")


def request(actor, path, body=None, expected=200):
    # Direct connection, no proxies or redirects. Never log headers, URI or body.
    connection = http.client.HTTPConnection("127.0.0.1", 19159, timeout=30 if body is None else 120)
    try:
        connection.request(
            "GET" if body is None else "POST", path,
            body=None if body is None else json.dumps(body).encode("utf-8"),
            headers={"Authorization": "Bearer " + os.environ[TOKENS[actor]],
                     "Content-Type": "application/json"},
        )
        response = connection.getresponse()
        require(response.status == expected, f"HTTP {response.status} for {actor}")
        data = response.read(8 * 1024 * 1024 + 1)
        require(len(data) <= 8 * 1024 * 1024, "response exceeds limit")
        return json.loads(data)
    finally:
        connection.close()


def check_metadata(metadata, session_id, actor):
    scope = metadata["visibility"]
    require(metadata["schema_version"] == "session-metadata-v47-contract"
            and metadata["session_id"] == session_id
            and metadata["server_contract_version"] == "49.3.0"
            and metadata["engine_build_id"] == BUILD
            and scope["role"] == ("administrator" if actor == ADMIN else "player")
            and scope["player_id"] == (None if actor == ADMIN else actor),
            "wrong session, viewer, contract or build")


def command(session_id, actor, revision, submission, request_id=None):
    command_id = "p3c-" + secrets.token_hex(16)
    result = request(actor, f"/sessions/{session_id}/commands", {
        "schema_version": "session-command-envelope-v3-viewer-identities",
        "session_id": session_id,
        "command_id": command_id,
        "expected_session_revision": revision,
        "request_id": request_id,
        "result_id": None if request_id is None else command_id + "-result",
        "submission": submission,
    })
    require(result["schema_version"] == "session-command-outcome-v47-contract"
            and result["command_id"] == command_id and result["committed"] is True
            and result["accepted"] is True, "command not accepted")
    check_metadata(result["session"], session_id, actor)


def projection(session_id, actor):
    data = request(actor, f"/sessions/{session_id}/projection")
    view = data["projection"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session_id and data["visibility_role"] == "player"
            and view["projection_schema"] == "game-view-v14-viewer-identities"
            and view["viewer_role"] == "player" and view["viewer_player_id"] == actor
            and view["projection_state_hash"] == data["projection_state_hash"],
            "unexpected player projection")
    return data["session_revision"], view


def deployment(proposal):
    models = proposal["model_instance_ids"]
    require(proposal["proposal_kind"] == "deployment_placement" and proposal["player_id"] == B
            and proposal["unit_instance_id"] == "army-beta:scout-redeploy-unit"
            and len(models) == len(set(models)) == 5, "unexpected deployment request")
    payload = {key: proposal[key] for key in (
        "proposal_kind", "game_id", "ruleset_descriptor_hash", "setup_step",
        "player_id", "unit_instance_id", "placement_kind", "context",
    )}
    payload["proposal_request_id"] = proposal["request_id"]
    payload["model_placements"] = [
        {
            "army_id": "army-beta", "player_id": B,
            "unit_instance_id": proposal["unit_instance_id"], "model_instance_id": model,
            "pose": {
                "position": {"x": 3.0 + (i // 3) * 1.8, "y": 3.0 + (i % 3) * 1.8, "z": 0.0},
                "facing": {"degrees": 180.0},
            },
        }
        for i, model in enumerate(models)
    ]
    return {"submission_kind": "parameterized_payload", "payload": payload}


def prepare():
    raw = (ROOT / "Content/RuntimeData/Core" / PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == FIXTURE_SHA256, "creation fixture changed")
    payload = json.loads(raw)
    game = "p3c-" + secrets.token_hex(16)
    payload["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    created = request(ADMIN, "/sessions", payload, expected=201)
    session_id = created["session_id"]
    require(created["game_id"] == game and session_id == "session-" + game
            and created["session_revision"] == 0 and created["session_state"] == "created",
            "expected a new disposable session")
    check_metadata(created, session_id, ADMIN)
    command(session_id, ADMIN, 0, {"submission_kind": "start_session"})
    for actor, decision, option in STEPS:
        revision, view = projection(session_id, actor)
        pending = view["pending_decision"]
        require(pending["actor_id"] == actor and pending["decision_type"] == decision
                and pending["is_parameterized"] is (option is None), "unexpected setup decision")
        if option is None:
            submission = deployment(view["pending_proposal"])
        else:
            offered = [item["option_id"] for item in pending["options"] if item["option_id"] == option]
            require(len(offered) == 1, "expected setup option unavailable")
            submission = {"submission_kind": "finite_option", "option_id": offered[0]}
        command(session_id, actor, revision, submission, pending["request_id"])
    return session_id


def snapshot(session_id):
    baseline = {}
    for actor in (A, B):
        revision, view = projection(session_id, actor)
        models = view["battlefield_view"]["authoritative"]["models_by_id"].values()
        require(len(models) == 14
                and sum(m["owner_player_id"] == B and m["state"] == "placed" for m in models) == 5
                and sum(m["owner_player_id"] == A and m["state"] == "undeployed" for m in models) == 9,
                "expected five placed and nine undeployed models")
        baseline[actor] = {"revision": revision, "hash": view["projection_state_hash"]}
    return baseline


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", type=Path, help="Read-only check against a private preparation receipt")
    receipt = parser.parse_args().verify
    for actor in ((A, B) if receipt else (ADMIN, A, B)):
        token = os.environ.get(TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token),
                f"missing or invalid {TOKENS[actor]}")
    require(LOCAL.resolve() == LOCAL, "unexpected private output directory")
    if receipt:
        receipt = receipt.resolve()
        require(receipt.parent == LOCAL and re.fullmatch(r"p3c-[0-9a-f]{32}\.json", receipt.name),
                "expected a private P3c receipt")
        saved = json.loads(receipt.read_bytes())
        require(re.fullmatch(r"session-p3c-[0-9a-f]{32}", saved["session_id"]), "invalid receipt")
        require(snapshot(saved["session_id"]) == saved["baseline"], "viewer revision or state changed")
        print("PASS — both player revisions and projection hashes unchanged")
        return
    LOCAL.mkdir(exist_ok=True)
    session_id = prepare()
    saved = {"session_id": session_id, "baseline": snapshot(session_id)}
    receipt = LOCAL / f"p3c-{secrets.token_hex(16)}.json"
    with receipt.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print(receipt)


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError) as error:
        # Transport and parsing errors may carry private paths, headers or payloads.
        raise SystemExit(f"P3c failed — {type(error).__name__}") from None
