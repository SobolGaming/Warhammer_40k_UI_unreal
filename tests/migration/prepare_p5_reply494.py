"""Prepare B's unanswered round-two Normal declaration on disposable Core 49.4.0.

Use --prepare with a new absolute .local/p4match494-<32 lowercase hex>.json
receipt. Dedicated 127.0.0.1:19159 only. Keep the original receipt and seven
sidecars private. Never resume or retry. Reopen as B, and use the same receipt
with prepare_p5_matrix494.py --reply before submitting anything in Unreal.
"""

import hashlib
import http.client
import json
import os
import re
import runpy
import secrets
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

matrix = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_matrix494.py"))))
match, late, fresh, ow = matrix.match, matrix.late, matrix.fresh, matrix.ow
core, layout, opening = ow.core, match.first.layout, match.opening
A, B, LOCAL = match.A, match.B, match.LOCAL
PREFIX = "p5reply494-"
SETUP_SECONDS = 480


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 reply setup failed - {reason}")


def stationary(actor):
    return ((actor, fresh.UNIT, match.SCOUT[actor]), (actor, match.first.ACTION, match.first.HOLD))


def normal(actor):
    return ((actor, late.UNIT, match.SCOUT[actor]), (actor, late.TYPE, "normal"))


# Fixed setup, A's four-inch Normal Move and both reserve units held back.
# The only declaration submitted here is A's Hold fire.
STEPS = (
    *layout.STEPS,
    (B, ow.REACTION, None), (A, late.UNIT, opening.COMPLETE),
    *stationary(B), (A, ow.REACTION, None), (B, late.UNIT, opening.COMPLETE),
    *((A, kind, choice) for unit in (match.VEHICLE, match.DEEP) for kind, choice in (
        (fresh.UNIT, unit), (match.first.ACTION, "ingress"), (match.PLACE, None))),
    *stationary(A), (B, ow.REACTION, None),
    *normal(A), (A, late.DECLARE, None), (A, late.UNIT, opening.COMPLETE),
    *stationary(B), (A, ow.REACTION, None), *normal(B),
)
CHECKPOINTS = {
    0: (match, "prepare"), 15: (match, "checkpoint"), 21: (match, "turn"), 25: (match, "a2"),
    34: (late, "shoot"), 36: (late, "declaration"), 37: (matrix, "hold"), 43: (matrix, "reply"),
}


def create():
    raw = (core.ROOT / "Content/RuntimeData/Core" / core.PIN / "session-create.json").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == core.FIXTURE_SHA256, "unexpected creation fixture")
    body = json.loads(raw)
    game = "unreal-live-" + secrets.token_hex(16)
    session = "session-" + game
    body["config"].update(game_id=game, private_rng_seed=secrets.token_hex(32))
    meta = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(meta, session, core.ADMIN, "created")
    require(meta["session_revision"] == 0, "wrong creation revision")
    ow.command(session, core.ADMIN, 0, dict(submission_kind="start_session"), prefix=PREFIX)
    return session


def current(session, actor, kind, option, last, seen):
    meta = core.request(actor, f"/sessions/{session}")
    ow.metadata(meta, session, actor)
    revision, view = core.projection(session, actor)
    status, request = meta["lifecycle_status"], view["pending_decision"]
    key = layout.setup.check_offer(view, actor, kind, option)
    matrix.same(meta["visibility"], dict(role="player", player_id=actor, delay_revisions=0, omniscient=False,
                may_submit_decision=True, may_mutate_lifecycle=False), "wrong player permissions")
    require(type(revision) is int and revision == meta["session_revision"] > last.get(actor, 0)
            and view["game_id"] == meta["game_id"] and view["viewer_player_id"] == actor
            and view["projection_state_hash"] == meta["projection_state_hash"]
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == actor
            and status["decision_type"] == kind and status["pending_request_id"] == key
            and key.strip() and (actor, key) not in seen, "stale or inconsistent player request")
    ids = [row["option_id"] for row in request["options"]]
    require(len(ids) == len(set(ids)) and all(i.strip() for i in ids), "ambiguous options")
    last[actor] = revision
    seen.add((actor, key))
    return revision, view, key


def arrival(proposal, unit, points=match.POINTS):
    kind = fresh.RESERVES[unit]
    context = proposal["context"]
    ids = context["model_instance_ids"]
    require(proposal["unit_instance_id"] == unit and proposal["placement_kinds"] == [kind]
            and proposal["proposal_kind"] == kind + "_placement" and proposal["battle_round"] == 2
            and proposal["phase"] == "movement" and context["component_unit_instance_ids"] == [unit]
            and len(ids) == len(set(ids)) == len(points[unit]) and all(m.strip() for m in ids),
            "wrong reserve arrival")
    owner = dict(player_id=A, army_id=fresh.ARMY[A], unit_instance_id=unit)
    models = [dict(owner, model_instance_id=model, pose=layout.pose(x, y, 0))
              for model, (x, y) in zip(ids, points[unit], strict=True)]
    return dict(proposal_request_id=proposal["request_id"], proposal_kind=proposal["proposal_kind"],
                placement_kind=proposal["placement_kinds"][0], unit_instance_id=unit,
                attempted_placement=dict(owner, model_placements=models))


def proposal_body(view, actor, kind, previous, selected, points=match.POINTS):
    request, p = view["pending_decision"], view["pending_proposal"]
    matrix.same(request["payload"]["proposal_request"], p, "wrong proposal copy")
    require([o["option_id"] for o in request["options"]] == [ow.SUBMIT]
            and request["options"][0]["payload"] == dict(submission_kind="parameterized")
            and p["request_id"] == request["request_id"] and p["actor_id"] == actor
            and p["decision_type"] == kind, "wrong proposal binding")
    if kind == ow.REACTION:
        context = p["context"]
        require(request["payload"]["declinable"] is True and p["proposal_kind"] == ow.KIND
                and p["catalog_record"]["definition"]["handler_id"] == "core:fire-overwatch"
                and p["catalog_record"]["disabled"] is False and context["game_id"] == view["game_id"]
                and context["player_id"] == actor and context["active_player_id"] == (B if actor == A else A)
                and context["trigger_payload"]["trigger_window"] == "end_opponent_movement_phase",
                "expected a declinable Fire Overwatch offer")
        return dict(submission_kind="decline_stratagem_window")
    require(p["game_id"] == view["game_id"], "wrong proposal game")
    if kind == late.DECLARE:
        require(actor == A and p["unit_instance_id"] == match.SCOUT[A] and p["battle_round"] == 2
                and p["proposal_kind"] == "shooting_declaration" and p["selected_shooting_type"] == "normal"
                and p["source_decision_request_id"] == selected, "expected A's Normal declaration")
        keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
                "source_decision_result_id", "visibility_cache_key")
        return dict({k: p[k] for k in keys}, proposal_request_id=p["request_id"], player_id=A,
                    firing_deck_selection=None, declarations=[])
    require(p["source_decision_request_id"] == previous, "wrong source request")
    if kind == fresh.PLACE:
        body = layout.setup.placement(actor, p)["payload"]
        for model, point in zip(body["model_placements"], layout.positions(actor, False), strict=True):
            model["pose"] = layout.pose(*point, 0 if actor == A else 180)
        return body
    require(actor == A, "unexpected Movement actor")
    if kind == fresh.MOVE:
        return layout.move(view, previous)["payload"]
    require(kind == match.PLACE, "unexpected proposal")
    return arrival(p, selected, points)


def play(session, path, deadline, points, readers, *, through_hold=False):
    last, seen = {}, set()
    previous = selected = None
    for count in range(44):
        require(monotonic() < deadline, "setup timed out")
        if count in CHECKPOINTS:
            reader, stage = CHECKPOINTS[count]
            read = readers.get(stage, reader.main)
            read(["--" + stage, str(path)])
        if count == 43 or (through_hold and count == 37):
            return
        actor, kind, option = STEPS[count]
        revision, view, key = current(session, actor, kind, option, last, seen)
        if option is None:
            payload = proposal_body(view, actor, kind, previous, selected, points)
            submission = dict(submission_kind="parameterized_payload", payload=payload)
        else:
            require(view["pending_proposal"] is None, "unexpected proposal with a finite option")
            submission = dict(submission_kind="finite_option", option_id=option)
            if kind == fresh.UNIT:
                selected = option
            if kind == late.UNIT:
                selected = key
        require(monotonic() < deadline, "setup timed out")
        ow.command(session, actor, revision, submission, key, prefix=PREFIX)
        previous = key


def main(argv=None, *, points=match.POINTS, readers=None, through_hold=False):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--prepare", type=Path, action="append", required=True)
    paths = parser.parse_args(argv).prepare
    require(len(paths) == 1 and match.VARIABLE not in os.environ, "expected a fresh game")
    path = paths[0]
    require(path.is_absolute() and path.parent == LOCAL == LOCAL.resolve() and LOCAL.is_dir()
            and re.fullmatch(r"p4match494-[0-9a-f]{32}\.json", path.name), "invalid private receipt path")
    stages = ("moved", *match.COUNTS.keys(), "late-shoot", "late-declaration", "matrix-hold", "matrix-reply")
    files = (path, *(path.with_suffix(f".{stage}.json") for stage in stages))
    require(all(p.resolve() == p and not p.is_symlink() and not p.exists() for p in files),
            "unsafe or existing receipt")
    tokens = [os.environ.get(key, "") for key in core.TOKENS.values()]
    require(len(set(tokens)) == 3 and all(re.fullmatch(r"[!-~]{1,256}", t) for t in tokens), "invalid credentials")
    require(len(STEPS) == 43, "unexpected fixture length")
    deadline = monotonic() + SETUP_SECONDS
    session = create()
    # The original reader binds every checkpoint to this one freshly created game.
    os.environ[match.VARIABLE] = session
    try:
        if through_hold:
            play(session, path, deadline, points, readers or {}, through_hold=True)
        else:
            play(session, path, deadline, points, readers or {})
    finally:
        del os.environ[match.VARIABLE]


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 reply setup failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
