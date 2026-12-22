"""One Deep Strike armour offer on a dedicated Core 49.4.0 host at 127.0.0.1:19159.

--prepare uses one new absolute private .local/p4match494-<32 lowercase hex>.json
path. Keep all eight files. Never resume, retry, or answer a no-save game.
--offer rechecks the same unanswered offer. In Unreal open as A, decline
Command Re-roll exactly once and leave the next request unanswered. --verify
checks both histories. Only --prepare sends commands.
"""

import http.client
import re
import runpy
from collections import deque
from pathlib import Path
from time import monotonic
from types import SimpleNamespace

helpers = Path(__file__).resolve().parent
resolve = SimpleNamespace(**runpy.run_path(str(helpers / "prepare_p5_resolve494.py")))
matrix, match, split, setup, opening = resolve.matrix, resolve.match, resolve.split, resolve.setup, resolve.opening
same, fields, digest, take, snap = matrix.same, matrix.fields, matrix.digest, matrix.take, matrix.snap
volley, order = matrix.volley, resolve.order
armour = volley.second.armour
A, B = PLAYERS = matrix.PLAYERS
UNIT, DEEP = matrix.UNIT, match.DEEP
BEARER = (1, 15.2)
PREFIX = "p5deepsave494-"
STAGE = "deep-save"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Deep Strike save failed - {reason}")


def choices(request, view):
    # Use the physical rifle at this position in *this viewer's* inventory.
    proposal = request["payload"]["proposal_request"]
    models = view["battlefield_view"]["authoritative"]["models_by_id"]
    copy, = (k for k, point in split.rifles(proposal, models).items() if point == BEARER)
    return [(copy, DEEP)]


def accepted(queue, view, phase):
    record = take(queue, "decision_recorded")
    pool, = matrix.accepted_pools(queue, phase, record, choices(record["request"], view))
    shot, = record["result"]["payload"]["declarations"]

    def triple():
        return [volley.take(queue, kind) for kind in snap.AUTO]

    target = snap.automatic_record(triple(), snap.RESOLVE)
    issued = target["request"]
    sequence = issued["payload"]["sequence_id"]
    require(sequence.strip(), "missing attack sequence")
    context = dict(sequence_id=sequence, submission_kind=snap.RESOLVE)
    same(issued["payload"], dict(context, game_id=view["game_id"], phase="shooting", battle_round=2,
         attacker_player_id=B, attacking_unit_instance_id=UNIT, target_unit_instance_ids=[DEEP]),
         "wrong automatic target")
    same(target["result"]["payload"], dict(context, target_unit_instance_id=DEEP), "wrong resolved target")
    resolve.automatic(triple(), issued, shot, pool, 0, DEEP)
    return shot, sequence


def snapshot(session, viewer, old):
    # The active player stays B even when A must answer. The shared matrix
    # snapshot requires the actor and active player to match.
    meta = matrix.fresh.get(viewer, f"/sessions/{session}")
    setup.ow.metadata(meta, session, viewer)
    same(meta["visibility"], dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
         may_submit_decision=True, may_mutate_lifecycle=False), "wrong player permissions")
    data = matrix.fresh.get(viewer, f"/sessions/{session}/projection")
    view, status = data["projection"], meta["lifecycle_status"]
    revision, cursor = meta["session_revision"], meta["event_cursor"]
    require(data["schema_version"] == "session-projection-v10-viewer-identities"
            and data["session_id"] == session and data["visibility_role"] == "player"
            and data["game_id"] == view["game_id"] == meta["game_id"]
            and type(data["session_revision"]) is int and data["session_revision"] == revision
            and data["event_cursor"] == cursor and cursor.strip()
            and view["projection_state_hash"] == data["projection_state_hash"] == meta["projection_state_hash"]
            and view["projection_schema"] == "game-view-v14-viewer-identities" and view["viewer_role"] == "player"
            and view["viewer_player_id"] == viewer, "wrong player, session or projection")
    req = view["pending_decision"]
    require(meta["terminal_reason"] is None and status["status_kind"] == "waiting_for_decision"
            and status["stage"] == "battle" and status["actor_id"] == req["actor_id"] in PLAYERS
            and status["decision_type"] == req["decision_type"] and status["pending_request_id"] == req["request_id"]
            and req["request_id"].strip() and req["schema_version"] == "decision-request-view-v6-viewer-identities",
            "inconsistent pending decision")
    require(old["viewer"] == viewer and 0 < revision - old["revision"] <= 128 and cursor != old["cursor"]
            and len(cursor) <= 2048 and view["projection_state_hash"] != old["projection"]
            and view["player_ids"] == list(PLAYERS) and view["stage"] == "battle"
            and view["current_setup_step"] is None and view["pending_proposal"] is None
            and req["is_parameterized"] is False and view["nested_interaction_requests"] == []
            and view["public_stratagem_use_records"] == [] and digest(view["public_victory_point_ledgers"]) == old["vp"]
            and digest(view["model_display_by_id"]) == old["display"], "changed player, board or points")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=view["projection_state_hash"])
    units = match.board(view, old, "reply")
    if req["decision_type"] == match.first.UNIT:
        fields(view, dict(match.turn(view["game_id"], "a3"), current_battle_phase="movement"),
               "wrong Movement turn")
    else:
        fields(view, dict(match.turn(view["game_id"], "b2"), current_battle_phase="shooting"),
               "wrong Shooting turn")
        require(digest(view["public_command_point_ledgers"]) == old["cp"], "changed CP")
    events = matrix.late.event_page(session, viewer, old, row, view["game_id"])
    require(events[0]["event_type"] == "decision_recorded"
            and digest(events[0]["payload"]["request"]) == old["decision"]
            and events[-1]["event_type"] == "decision_requested", "wrong decision interval")
    same(events[-1]["payload"], matrix.fresh.decision(req), "changed pending decision")
    used = old["used"] + opening.identities(events)
    require(len(used) == len(set(used)) and digest(req["request_id"]) not in used, "reused identity")
    volley.second.identities(events)
    return row, view, units, events


def pending(request, phase, event, asked, kind):
    """Check the issued opportunity against its own original die, not the last roll."""
    actor, target = (A, DEEP) if kind == armour.ROLL else (B, UNIT)
    die = event["payload"]
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 result_override=None, rerolls=[])
    trigger = dict(roll_type=kind, affected_unit_instance_id=target, roll_id=die["roll_id"])
    payload = request["payload"]
    window = payload["opportunity_window"]
    key, fingerprint = window["window_id"], payload["legal_action_fingerprint"]
    context = dict(phase, player_id=actor, trigger_kind="after_dice_roll", timing_window_id=key,
                   trigger_payload=dict(trigger, source_phase="shooting", dice_roll_state=state))
    descriptor = dict(descriptor_id=window["timing_window"]["descriptor"]["descriptor_id"],
                      source_rule_id=armour.RULE, trigger_kind="after_dice_roll", phase="shooting",
                      source_step=kind, metadata=trigger)
    timing = dict(phase, window_id=key, descriptor=descriptor, trigger_event_id=event["event_id"])
    require(request["actor_id"] == actor and request["decision_type"] == order.REROLL and key.strip()
            and descriptor["descriptor_id"].strip() and re.fullmatch(setup.ow.SHA, window["state_hash"])
            and re.fullmatch(setup.ow.SHA, fingerprint), "wrong reroll actor or authority")
    order.controls(request)
    same(window, dict(window_id=key, sequence_number=asked["sequence_number"] - 1, revision=1,
         anchor_event_ids=[event["event_id"]], state_hash=window["state_hash"], timing_window=timing,
         acting_player_id=B, priority_order=[actor], eligible_player_ids=[actor],
         legal_actions=window["legal_actions"], default_action_id=volley.DECLINE,
         closes_on="all_players_pass_current_revision",
         metadata=dict(phase="shooting", roll_id=die["roll_id"], roll_type=kind)), "wrong roll window or anchor")
    same(payload, dict(finite=True, submission_family="opportunity_window", opportunity_window=window,
         opportunity_window_id=key, legal_action_fingerprint=fingerprint, stratagem_context=context),
         "wrong roll trigger or unit")
    args = (request["options"], window, fingerprint, context, trigger, state)
    if actor == A:
        armour.check_actions(*args, unit=DEEP)
    else:
        order.actions(*args)
        paid, = (o for o in request["options"] if o["option_id"] != volley.DECLINE)
        eligible = paid["payload"]["catalog_record"]["definition"]["eligible_roll_types"]
        require(eligible.count("wound_roll" if kind == volley.second.WOUND else "hit_roll") == 1,
                "ineligible attacker roll")


def save_group(queue, attacks, batch, models):
    grouped = dict(attacks[0], attack_index=0, attack_context_id=batch + ":grouped")
    row = volley.body(volley.attack_step(queue, grouped, "allocate"))
    group = row["allocation_group"]
    matrix.check_targets(row["allocation_context"], models, DEEP)
    require(group["group_id"].strip() and group["target_unit_instance_id"] == DEEP
            and volley.inventory(group["model_ids"], models) and len(models) == 3
            and group["wounded_model_ids"] == [], "wrong Deep Strike save group")
    fields(row, dict(forced=True, grouped_save_before_allocation=True, allocation_groups=[group],
           allocation_order_group_ids=[group["group_id"]], attack_context_ids=[a["attack_context_id"] for a in attacks]),
           "wrong grouped save attacks")
    dice = []
    for attack in attacks:
        event = volley.take(queue, "dice_rolled")
        die = event["payload"]
        face, reason = die["total"], die["spec"]["reason"]
        reasons = {f"armour save for {m} from {attack['attack_context_id']}" for m in models}
        require(type(face) is int and 1 <= face <= 6 and reason in reasons, "wrong armour die or representative")
        spec = dict(actor_id=A, roll_type=armour.ROLL, reason=reason, reroll_forbidden_rule_ids=[],
                    expression=dict(quantity=1, sides=6, modifier=0))
        same(die, dict(roll_id=die["roll_id"], spec=spec, source="rng", values=[face], total=face), "wrong save roll")
        dice.append(event)
    return group, dice


def allocation(request, attack, shot, group, state, models):
    payload = request["payload"]
    context = payload["attack_context"]
    fields(context, dict(attack, source_phase="shooting", attacker_player_id=B, defender_player_id=A,
           attacking_unit_instance_id=UNIT, target_unit_instance_id=DEEP, weapon_profile_id=snap.RIFLE,
           attacker_model_instance_id=shot["attacker_model_instance_id"], weapon_instance_id=shot["weapon_instance_id"]),
           "wrong allocation attack")
    fields(payload, dict(selection_kind="damage_allocation_model", allocation_group=group,
           save_die=dict(attack_context=context, roll_state=state, value=state["current_total"])), "changed saved die")
    matrix.check_targets(payload["allocation_context"], models, DEEP)
    ids = [o["option_id"] for o in request["options"]]
    require(request["decision_type"] == volley.ALLOCATE and volley.inventory(ids, models)
            and volley.inventory(payload["legal_model_ids"], models), "wrong Deep Strike recipients")
    for option in request["options"]:
        same(option["payload"], dict(submission_kind=volley.ALLOCATE, selected_model_id=option["option_id"]),
             "wrong allocation option")
    ui = request["interaction"]
    fields(ui, dict(submission_kind="finite", interaction_kind="entity_selection", required_inputs=["selected_entities"]),
           "wrong allocation interaction")
    fields(ui["constraints"], dict(entity_kinds=["model"], candidate_option_ids=ids), "wrong model controls")


def history(viewer, old, view, units, events, declined):
    request = view["pending_decision"]
    require(request["actor_id"] == A, "expected A to act")
    current = match.turn(view["game_id"], "b2")
    phase = dict(current, phase="shooting")
    queue = deque(events)
    shot, sequence = accepted(queue, view, phase)
    batch = sequence + ":pool-001"
    attacks = [dict(sequence_id=sequence, pool_index=0, attack_index=i,
                    attack_context_id=f"{batch}:attack-{i + 1:03d}") for i in (0, 1)]
    facts = []
    hits = matrix.rolls(queue, phase, attacks, "hit", facts)
    successful = matrix.rolls(queue, phase, hits, "wound", facts)
    if not successful:
        require(not declined and request["decision_type"] == match.first.UNIT, "no save opportunity in this game")
        source = dict(sequence_id=sequence, attacking_unit_instance_id=UNIT)
        same(take(queue, "attack_sequence_models_attacked"), dict(phase, **source, attack_phase="shooting",
             model_instance_ids=[shot["attacker_model_instance_id"]]), "wrong shooter completion")
        same(take(queue, "attack_sequence_completed"), dict(source, attacker_player_id=B), "wrong attack completion")
        same(take(queue, "shooting_phase_completed"), dict(phase, phase_body_status="shooting_phase_complete",
             skipped_unit_ids=[]), "wrong Shooting completion")
        following = match.turn(view["game_id"], "a3")
        tail = match.public_events(queue, viewer, current, following)
        movement = matrix.change_turn(tail, current, following, old, view, units)
        same(movement, matrix.fresh.decision(request), "wrong next Movement choice")
        require(not tail, "extra events after Movement")
        return dict(status="missed", rolls=facts)
    models = units[DEEP]
    group, dice = save_group(queue, successful, batch, models)
    if declined:
        state = matrix.keep(queue, dice[0], phase, successful[0], "save.armour", models, DEEP)
    asked = volley.take(queue, "decision_requested")
    require(not queue, "extra events after pending decision")
    if declined and len(dice) == 1:
        allocation(request, successful[0], shot, group, state, models)
        status = "allocation"
    else:
        pending(request, phase, dice[int(declined)], asked, armour.ROLL)
        status = "second" if declined else "offer"
    rolls = [(attack["attack_index"] + 1, die["payload"]["total"]) for attack, die in zip(successful, dice, strict=True)]
    return dict(status=status, rolls=facts, saves=rolls)


def observe(session, reply, *, saved=None, declined=False):
    pages, facts = {}, {}
    for viewer in PLAYERS:
        old = reply["pages"][viewer]
        row, view, units, events = snapshot(session, viewer, old)
        pages[viewer] = dict(snapshot=digest([row, view]), count=len(events))
        pages[viewer]["history"] = digest([old, pages[viewer]["snapshot"], events])
        if saved is not None:
            before = saved[viewer]
            count = before["count"]
            require(len(events) == count + (3 if declined else 0)
                    and digest([old, before["snapshot"], events[:count]]) == before["history"],
                    "changed original history or incorrect number of decisions")
            if not declined:
                same(pages[viewer], before, "changed view during review")
        facts[viewer] = history(viewer, old, view, units, events, declined)
    same(facts[A], facts[B], "players disagree on attacks, dice or outcome")
    return facts[A], pages


def declare(session, hold, reply, deadline):
    row, view, _ = matrix.snapshot(session, B, hold["pages"][B], matrix.late.DECLARE)
    same(row, reply["pages"][B], "changed B declaration")
    request = view["pending_decision"]
    same(view["pending_proposal"], request["payload"]["proposal_request"], "changed proposal")
    matrix.reply.matrix(request, UNIT, [setup.ow.SUBMIT], finite=False)
    body, _ = matrix.declaration_body(request, choices(request, view))
    require(monotonic() < deadline, "setup timed out")
    setup.ow.command(session, B, row["revision"], dict(submission_kind="parameterized_payload", payload=body),
                     request["request_id"], prefix=PREFIX)
    # Two original hit dice and at most two wound dice. Only B's free passes.
    previous, seen = [], set()
    for index in range(5):
        row, view, _, events = snapshot(session, B, reply["pages"][B])
        same(events[:len(previous)], previous, "changed previous roll history")
        if previous:
            suffix = deque(events[len(previous):])
            result = volley.selection(suffix, previous[-1]["payload"], B, order.REROLL, [volley.DECLINE])
            context = previous[-1]["payload"]["payload"]["stratagem_context"]
            scope = {k: v for k, v in context.items() if k != "trigger_payload"}
            ids = {k: result[k] for k in ("request_id", "result_id", "decision_type")}
            same(take(suffix, "stratagem_window_declined"), dict(scope, **ids), "wrong previous decline")
        request = view["pending_decision"]
        if request["actor_id"] == A:
            return
        require(index < 4 and request["actor_id"] == B and request["request_id"] not in seen,
                "unexpected or repeated attacker request")
        phase = dict(match.turn(view["game_id"], "b2"), phase="shooting")
        shot, sequence = accepted(deque(events), view, phase)
        kind = order.HIT if index < 2 else volley.second.WOUND
        dice = [e for e in events if e["event_type"] == "dice_rolled" and e["payload"]["spec"]["roll_type"] == kind]
        require(len(dice) in ((2,) if index < 2 else (1, 2)), "unexpected attacker dice")
        event = dice[index % 2]
        die = event["payload"]
        reason = die["spec"]["reason"]
        rolls = (index + 1,) if index < 2 else (1, 2)
        step = "Hit" if index < 2 else "Wound"
        reasons = {f"{step} roll for {shot['weapon_profile_id']} attack {sequence}:pool-001:attack-{i:03d}" for i in rolls}
        face = die["total"]
        require(reason in reasons and type(face) is int and 1 <= face <= 6, "wrong attacker die")
        spec = dict(actor_id=B, roll_type=kind, reason=reason, reroll_forbidden_rule_ids=[],
                    expression=dict(quantity=1, sides=6, modifier=0))
        same(die, dict(roll_id=die["roll_id"], spec=spec, source="rng", values=[face], total=face), "wrong attacker roll")
        pending(request, phase, event, events[-1], kind)
        seen.add(request["request_id"])
        previous = events
        require(monotonic() < deadline, "setup timed out")
        skip, = (o for o in request["options"] if o["option_id"] == volley.DECLINE)
        setup.ow.command(session, B, row["revision"], dict(submission_kind="finite_option", option_id=skip["option_id"]),
                         request["request_id"], prefix=PREFIX)
    raise SystemExit("P5 Deep Strike save failed - attacker decision limit")


def prepare(path, deadline):
    session, hold, files = matrix.receipts(path, "reply")
    require(not files["reply"].exists(), "reply already recorded")
    reply = matrix.observe(session, hold, False, target_counts=split.B_COUNTS, stage=STAGE)
    declare(session, hold, reply, deadline)
    facts, pages = observe(session, reply)
    opening.save(files["reply"], dict(reply=reply, status=facts["status"], pages=pages))
    report(facts)


def check(path, mode):
    session, hold, files = matrix.receipts(path, "verify")
    saved = opening.read(files["reply"], 512 * 1024)
    reply, pages = saved["reply"], saved["pages"]
    matrix.reply_receipt(hold, reply, STAGE)
    require(set(saved) == {"reply", "status", "pages"} and saved["status"] in ("offer", "missed")
            and set(pages) == set(PLAYERS) and all(set(p) == {"snapshot", "history", "count"}
            and type(p["count"]) is int and 0 < p["count"] <= 128
            and all(re.fullmatch(setup.ow.SHA, p[k]) for k in ("snapshot", "history")) for p in pages.values()),
            "invalid save checkpoint")
    missed = saved["status"] == "missed"
    require(mode != "offer" or not missed, "no save opportunity in this game")
    declined = mode == "verify" and not missed
    facts, _ = observe(session, reply, saved=pages, declined=declined)
    require(declined or facts["status"] == saved["status"], "wrong saved outcome")
    report(facts)


def report(facts):
    count = 44 + len(facts["rolls"])
    if facts["status"] == "missed":
        print(f"NO SAVE - {count} decisions. Both histories confirm no save opportunity. "
              "5 CP and 0 VP each. Leave A's round-three Movement unanswered. Preserve this game.")
        return
    first, *more = facts["saves"]
    face = f"attack {first[0]}, armour die {first[1]}"
    if facts["status"] == "offer":
        print(f"Both histories confirm {count} decisions. A's Deep Strike {face}. Command Re-roll costs 1 CP. "
              "4 CP and 0 VP each. Leave the first save unanswered until review.")
    else:
        next_step = (f"second save on attack {more[0][0]}, armour die {more[0][1]}" if more
                     else "allocation between the three Deep Strike models")
        print(f"PASS - {count + 1} decisions. A kept {face}. 4 CP and 0 VP each. "
              f"A's {next_step} is unanswered.")


def main(argv=None):
    parser = opening.Parser(description=__doc__, allow_abbrev=False)
    modes = parser.add_mutually_exclusive_group(required=True)
    for name in ("prepare", "offer", "verify"):
        modes.add_argument("--" + name, type=Path, action="append")
    mode, paths = next((k, v) for k, v in vars(parser.parse_args(argv)).items() if v is not None)
    require(len(paths) == 1, "expected one private receipt")
    path, = paths
    if mode == "prepare":
        deadline = monotonic() + setup.SETUP_SECONDS
        split.prepare(path, lambda args: prepare(path, deadline))
    else:
        check(path, mode)


def run(argv=None):
    try:
        main(argv)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, IndexError,
            RuntimeError, OverflowError) as error:
        raise SystemExit(f"P5 Deep Strike save failed - {type(error).__name__}") from None


if __name__ == "__main__":
    run()
