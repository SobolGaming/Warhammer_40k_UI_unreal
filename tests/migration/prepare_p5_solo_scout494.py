"""One eligible Normal Scout rifle on disposable Core 49.4.0 at 127.0.0.1:19159.

Use --prepare or --verify with an absolute .local/p5soloscout494-<32 lowercase hex>.json path.
Preparation declines B's Fire Overwatch and stops at A's declaration.
Only the client chooses a rifle. Verification reads both public histories
through A's unanswered first hit roll. Never share a receipt or retry a command.
"""

import http.client
import json
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

hits = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_second_hit494.py"))))
squad, order, digest = hits.squad, hits.order, hits.digest
use, snap = squad.use, squad.snap
A, B = PLAYERS = squad.PLAYERS
PREFIX = "p5soloscout494-"
VARIABLE = "WH_P5SOLOSCOUT494_DISPOSABLE_SESSION"
EVENTS = ["decision_recorded", "shooting_declaration_accepted", *snap.AUTO, *snap.AUTO,
          "dice_rolled", "dice_rolled", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 solo Scout failed - {reason}")


def prepare():
    return squad.begin_shooting(use.prepare(solo=True), PREFIX, "normal", solo=True)


def automatic_group(context, choice, recorded, evidence, shot, pool):
    # Core records the sole group using the same option, contribution and
    # signature fields that the player would see in a multiple-group choice.
    require(len(choice["options"]) == 1, "expected one automatic weapon group")
    option, = choice["options"]
    key = option["option_id"]
    require(re.fullmatch("attack-group:[0-9a-f]{16}", key), "wrong weapon group identity")
    contribution = snap.contribution(shot, 0)
    group = dict(group_id=key, target_unit_instance_id=squad.TARGET, target_has_character=False,
                 signature=squad.signature(pool), contributions=[contribution], pool_indices=[0], total_attacks=2)
    selected = dict(submission_kind=snap.GROUP, target_unit_instance_id=squad.TARGET,
                    sequence_id=context["sequence_id"], gathered_group=group)
    scope = dict(context, submission_kind=snap.GROUP, target_unit_instance_id=squad.TARGET, group_ids=[key])
    identity = dict(request_id=choice["request_id"], decision_type=snap.GROUP)
    expected = dict(identity, actor_id=A, payload=scope, options=[dict(option_id=key, label=key, payload=selected)])
    ids = dict(identity, result_id=recorded["result"]["result_id"], selected_option_id=key)
    result = dict(ids, actor_id=A, payload=selected)
    require(digest(choice) == digest(expected) and digest(evidence) == digest(ids)
            and digest(recorded) == digest(dict(record_id=recorded["record_id"], request=expected, result=result)),
            "wrong group, physical copy, pool, automatic result or evidence")
    return contribution


def check_history(events, old, view):
    require([e["event_type"] for e in events] == EVENTS, "missing, extra or reordered declaration event")
    declaration, accepted, target, target_record, target_evidence, group, group_record, group_evidence = (
        event["payload"] for event in events[:8])
    shot, = squad.acceptance(declaration, accepted, old, view["game_id"], solo=True)
    pool, = accepted["attack_pools"]
    context = squad.automatic(target, target_record, target_evidence, view["game_id"])
    contribution = automatic_group(context, group, group_record, group_evidence, shot, pool)
    # The first die anchors the opportunity even though both dice have
    # already been rolled. Never identify a roll by face alone.
    faces = tuple(order.hit_roll(event, context["sequence_id"], contribution, index)
                  for index, event in enumerate(events[-3:-1], 1))
    order.hit_offer(view, events[-1]["payload"], events[-3])
    hits.check_boundary(events)
    hits.identities(events)
    positions = use.board(view, moved=True, solo=True)
    require(positions[A][shot["attacker_model_instance_id"]] == (1, 40.8), "wrong firing Scout")
    # Compare public positions, never viewer aliases. Visibility and range
    # are separate inventories and neither may be inferred from the other.
    visible, ranged = (sorted(positions[B][model] for model in pool[field])
                       for field in ("target_visible_model_ids", "target_in_range_model_ids"))
    rules = {key: value for key, value in squad.signature(pool).items() if key not in snap.GROUP_POOL_FIELDS}
    return faces, visible, ranged, digest(rules)


def verify(saved):
    session, baseline = squad.check_receipt(saved, VARIABLE)
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        _, view, events = hits.first.history(session, viewer, old)
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on dice, targeting or weapon rules")
    return observed[A][0]


def main(args):
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    path, preparing = squad.receipt_path(args, PREFIX)
    if preparing:
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Select A's Normal rifle at (1, 40.8), review and confirm once. Leave the first hit offer unanswered.")
    else:
        first, second = verify(json.loads(path.read_bytes()))
        print(f"PASS - both histories confirm one rifle at (1, 40.8), automatic target and weapon group, "
              f"hit dice {first} and {second}, 1 CP each and A's unanswered Command Re-roll on {first}.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 solo Scout failed - {type(error).__name__}") from None
