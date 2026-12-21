"""Round-two Blessings on disposable Core 49.4.0.

--prepare declines the free Heroic Intervention once and stops at A's offer.
Only Unreal chooses No Blessing. --verify reads both player histories through
B's unanswered offer. Never resume preparation or retry a command.
"""

import http.client
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
hi = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_heroic494.py")))
pair, co, ow, fight, digest = hi.pair, hi.co, hi.ow, hi.fight, hi.digest
A, B = PLAYERS = hi.PLAYERS
PREFIX = "p5blessingssecond494-"
ENV = "WH_P5BLESSINGS494_DISPOSABLE_SESSION"
NEXT = hi.single.NEXT
NONE = co.rect.CHOICES[NEXT]
HOOK = "warhammer_40000_11th:world_eaters:army_rule:blessings_of_khorne"
RULE = "phase17f:phase17e:world-eaters:army-rule"
UPDATE = "warhammer_40000_11th:world_eaters:faction_pack:rules_updates:unbridled_bloodlust"
SHARED = (*pair.SHARED, "board")
EVENTS = ["decision_recorded", "world_eaters_blessings_of_khorne_selected", "dice_rolled",
          "decision_requested", "battle_round_start_faction_rule_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Blessings 49.4 failed - {reason}")


def decline_heroic(session, before):
    """Recheck A's own live offer before the only additional setup command."""
    frame = pair.capture_board(co.pending(co.read(session, A)))
    view, req = frame.view, frame.request
    hi.check_offer(frame.issued, view["game_id"])
    hi.check_descriptor(req["interaction"])
    catalog = view["pending_proposal"]["catalog_record"]
    public = digest({k: v for k, v in catalog.items() if k != "record_id"})
    require(digest(dict(frame.row, summary=digest([public, frame.points]))) == digest(before)
            and view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and view["current_battle_phase"] == "charge" and view["active_player_id"] == B
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "stale Heroic Intervention or wrong turn")
    submission = pair.parameterized(dict(submission_kind="decline_stratagem_window"))
    ow.command(session, A, frame.revision, submission, before["request"], prefix=PREFIX)


def check_frame(frame, actor):
    view, req = frame.view, frame.request
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and type(view["battle_round"]) is int and view["battle_round"] == 2
            and view["current_battle_phase"] == "command" and view["active_player_id"] == A
            and req["actor_id"] == actor and req["decision_type"] == NEXT and req["is_parameterized"] is False
            and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
            and view["public_stratagem_use_records"] == [] and frame.points == {A: (2, 0), B: (2, 4)},
            "wrong turn, actor, points or pending choice")
    frame.row["board"] = digest(view["battlefield_view"]["authoritative"])
    ui = req["interaction"]
    variants, limits = ui["submission_variants"], ui["constraints"]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants" and ui["submission_kind"] == "finite"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["interaction_kind"] == ui["interaction_kind"] == "opportunity_window"
            and variants[0]["required_inputs"] == ui["required_inputs"] == ["selected_option"]
            and variants[0]["proposal_schema_ref"] is limits["proposal_schema_ref"] is None
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections"))
            and limits["candidate_option_ids"] == [o["option_id"] for o in req["options"]],
            "wrong finite Blessings descriptor")


def check_options(issued, actor, game):
    """Bind the supplied choices to the pool without recomputing legal combinations."""
    data, options = issued["payload"], issued["options"]
    faces = data["dice_values"]
    common = dict(battle_round=2, faction_id="world-eaters", hook_id=HOOK, source_rule_id=RULE,
                  effect_kind=fight.consolidate.BLESSINGS, bloodshed_points_spent=0,
                  rules_update_sources=[UPDATE], dice_values=faces)
    targets = pair.PAIR if actor == A else [pair.CHARGER]
    expected = dict(common, game_id=game, phase="command", base_dice_count=8, target_unit_instance_ids=targets,
                    idol_source_model_ids=[co.models[actor]], roll_state=data["roll_state"])
    ids = [o["option_id"] for o in options]
    require(issued["actor_id"] == actor and issued["decision_type"] == NEXT
            and digest(data) == digest(expected) and type(faces) is list and len(faces) == 9
            and len(ids) > 1 and fight.distinct(ids) and NONE in ids, "wrong round-two pool, owner or targets")
    for option in options:
        payload = option["payload"]
        selected, labels = payload["selected_blessing_ids"], payload["selected_blessing_labels"]
        consumed = payload["consumed_dice_by_blessing_id"]
        require(type(selected) is list and type(labels) is list and type(consumed) is dict
                and fight.distinct(selected) and fight.distinct(labels) and len(selected) == len(labels)
                and set(consumed) == set(selected) and (not selected) == (option["option_id"] == NONE)
                and (not selected or option["option_id"] == "world_eaters:blessings:" + "+".join(selected))
                and option["label"] == (", ".join(labels) if selected else "No Blessing")
                and all(type(indices) is list and indices for indices in consumed.values()),
                "wrong Blessings selection, label or dice map")
        used = [index for indices in consumed.values() for index in indices]
        choice = dict(common, player_id=actor, submission_kind="select_world_eaters_blessings",
                      selected_blessing_ids=selected, selected_blessing_labels=labels, consumed_dice_by_blessing_id=consumed)
        require(all(type(i) is int and 0 <= i < len(faces) for i in used) and len(set(used)) == len(used)
                and digest(payload) == digest(choice), "wrong dice indices or option payload")
    return next(o["payload"] for o in options if o["option_id"] == NONE)


def prepare():
    saved = hi.prepare()
    session, reactions = saved["session_id"], saved["baseline"]
    decline_heroic(session, reactions[A])
    baseline = {}
    for viewer in PLAYERS:
        before = reactions[viewer]
        frame = hi.after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        summary = hi.history(events, before, frame)
        check_frame(frame, A)
        check_options(frame.issued, A, frame.view["game_id"])
        baseline[viewer] = dict(frame.row, summary=summary)
    require(baseline[A]["summary"] == baseline[B]["summary"], "public A offers disagree")
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def check_selection(record, selected, game, before):
    issued, result = record["request"], record["result"]
    data = issued["payload"]
    choice = check_options(issued, A, game)
    die = data["roll_state"]["original_result"]
    hi.check_blessings(die, issued)
    require(die["spec"]["actor_id"] == A and die["spec"]["roll_type"] == fight.consolidate.BLESSINGS
            and digest(data["roll_state"]) == digest(fight.roll_state(dict(payload=die)))
            and digest([dict(data, roll_state=None), issued["options"]]) == before["summary"],
            "recorded A offer differs from the verified pool")
    fight.choose(record, A, NONE, choice)
    # Core records the empty round effect even when no dice are consumed.
    effect_data = {k: v for k, v in choice.items() if k != "submission_kind"}
    effect_data.update(phase="command", request_id=before["request"], result_id=result["result_id"],
                       selected_option_id=NONE)
    expiration = dict(expiration_kind="end_battle_round", battle_round=2, phase=None, player_id=None)
    effect = dict(effect_id=f"{HOOK}:{A}:round-02:active-blessings", owner_player_id=A, source_rule_id=RULE,
                  target_unit_instance_ids=pair.PAIR, started_battle_round=2, started_phase="command",
                  expiration=expiration, effect_payload=effect_data)
    expected = dict(game_id=game, battle_round=2, phase="command", player_id=A, source_rule_id=RULE, hook_id=HOOK,
                    selected_blessing_ids=[], bloodshed_points_spent=0, persisting_effect=effect)
    require(digest(selected) == digest(expected), "wrong recorded Blessings effect")


def history(events, before, frame):
    require([e["event_type"] for e in events] == EVENTS, "expected one choice, one roll and B's next offer")
    fight.history(events, before, frame.row)
    record, selected, die, issued, notice = (e["payload"] for e in events)
    game = frame.view["game_id"]
    check_selection(record, selected, game, before)
    original = record["request"]["payload"]["roll_state"]["original_result"]
    require(fight.distinct([before["request"], record["result"]["result_id"], issued["request_id"]])
            and fight.distinct([original["roll_id"], die["roll_id"]]), "reused decision or roll identity")
    summary = fight.consolidate.check_next(die, issued, notice, frame.request, game, before["request"])
    check_options(issued, B, game)
    return summary


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    hashes = ("decision", "summary", *SHARED)
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "invalid viewer receipt")
    require(baseline[A]["summary"] == baseline[B]["summary"], "public receipt summaries disagree")
    offers = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = pair.capture_board(co.pending(co.read(session, viewer)))
        check_frame(frame, B)
        require(frame.revision > before["revision"] and all(frame.row[k] == before[k] for k in SHARED),
                "no advance or changed board, wounds, CP or VP")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        offers[viewer] = history(events, before, frame)
    require(offers[A] == offers[B], "public B offers disagree")


def main():
    if hi.single.run_cli(__doc__, PREFIX, prepare, verify):
        print("Choose No Blessing once as A. Leave B's round-two Blessings unanswered.")
    else:
        print("PASS - both histories confirm A chose No Blessing once, unchanged models, wounds and points, "
              "and B's unanswered nine-die Blessings offer on A's turn.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Blessings 49.4 failed - {type(error).__name__}") from None
