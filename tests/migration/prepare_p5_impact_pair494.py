"""Prepare a disposable 49.4.0 game at B's two-enemy Crushing Impact offer.

--prepare submits the established pair and one Charge Move. Only Unreal may
decline the resulting window. --verify reads both player histories through
B's unanswered Terror of Khorne offer. Never retry a failed command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
move = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p4_charge_pair494.py")))
pair, core, co, ow, digest = move.pair, move.core, move.co, move.ow, move.digest
impact = co.pile.impact
A, B = PLAYERS = pair.PLAYERS
PREFIX = "p5impactpair494-"
ENV = "WH_P5IMPACTPAIR494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Crushing Impact pair failed - {reason}")


def opportunity(frame):
    ui, options = frame.request["interaction"], frame.issued["options"]
    ids = [o["option_id"] for o in options]
    require(frame.request["is_parameterized"] is False and len(ids) == 3 and co.fight.distinct(ids)
            and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "finite" and ui["interaction_kind"] == "opportunity_window"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and ui["required_inputs"] == ["selected_option"] and ui["constraints"]["candidate_option_ids"] == ids,
            "expected three finite options")


def offer(issued, game):
    # This timing participant enumerates its legal choices in options. The two
    # identical labels do not identify a target. Bind each issued ID to its effect.
    payload = issued["payload"]
    context = payload["stratagem_context"]
    trigger = context["trigger_payload"]
    impact.check_phase(context, game, "charge")
    keys = {"triggering_unit_instance_id", "trigger_event_id"}
    require(set(payload) == {"finite", "stratagem_context", "timing_participant_id"} and payload["finite"] is True
            and issued["actor_id"] == context["player_id"] == B and issued["decision_type"] == move.USE
            and payload["timing_participant_id"].strip() and context["timing_window_id"].strip()
            and context["trigger_kind"] == move.TRIGGER and trigger["trigger_event_id"].strip()
            and trigger["triggering_unit_instance_id"] == pair.CHARGER
            and (set(trigger) == keys or (set(trigger) == keys | {"engaged_enemy_unit_instance_ids"}
                                          and trigger["engaged_enemy_unit_instance_ids"] == pair.PAIR)),
            "wrong Impact trigger")
    options = issued["options"]
    ids = [o["option_id"] for o in options]
    require(len(ids) == 3 and co.fight.distinct(ids) and move.DECLINE in ids, "wrong Impact options")
    binding = dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=pair.CHARGER)
    enemies, catalogs = [], []
    for option in options:
        choice = option["payload"]
        if option["option_id"] == move.DECLINE:
            require(option["label"] == "Decline Stratagem Window" and choice == dict(submission_kind=move.DECLINE),
                    "wrong free decline")
            continue
        selection, catalog = choice["effect_selection"], choice["catalog_record"]
        definition = catalog["definition"]
        spec = definition["target_spec"]
        require(set(choice) == {"context", "submission_kind", "target_binding", "effect_selection", "catalog_record"}
                and choice["submission_kind"] == move.USE and digest(choice["context"]) == digest(context)
                and choice["target_binding"] == binding and selection["model_instance_id"] == move.MODEL
                and set(selection) == {"model_instance_id", "enemy_target_unit_instance_id"}
                and option["label"] == definition["name"] == "Crushing Impact"
                and catalog["record_id"].strip() and catalog["detachment_id"] is None and catalog["disabled"] is False
                and catalog["availability_kind"] == "core" and definition["stratagem_id"] == "crushing-impact"
                and definition["handler_id"] == "core:crushing-impact" and definition["effect_payload"] is None
                and definition["source_id"] == "gw-11e-core-stratagems:core:crushing-impact"
                and definition["timing"] == dict(phase="charge", trigger_kind=move.TRIGGER, timing_window_id=None)
                and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
                and spec["target_kind"] == "friendly_unit" and spec["enumerable"] is True
                and spec["target_policy_id"] == "crushing_impact_unit", "wrong Impact source, binding or price")
        enemy = selection["enemy_target_unit_instance_id"]
        # Check the pin's public ID against its payload. Only Unreal submits
        # an issued option, and the acceptance run submits the decline alone.
        require(option["option_id"] == (f"use-stratagem:crushing-impact:target:{pair.CHARGER}"
                                        f":effect:enemy:{enemy}:model:{move.MODEL}"),
                "wrong Impact option ID for source, enemy or model")
        enemies.append(enemy)
        catalogs.append(digest(catalog))
    require(sorted(enemies) == pair.PAIR and len(set(catalogs)) == 1, "wrong Impact targets or catalogs")
    return context


def capture(frame):
    view = frame.view
    board = view["battlefield_view"]["authoritative"]
    display = view["model_display_by_id"]
    # Store the actual post-move board. The P4 checker reconstructs the old
    # position in a copy only to prove that the move was the sole change.
    health = {m: [row[k] for k in ("unit_instance_id", "model_instance_id", "datasheet_id", "visible_status",
                                   "starting_wounds", "wounds_remaining")] for m, row in display.items()}
    return dict(viewer=frame.viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                request=frame.request["request_id"], decision=digest(frame.issued),
                models=digest(board["models_by_id"]), objectives=digest(board["objectives_by_id"]),
                health=digest(health), cp=digest(co.roll.ledger_map(view)),
                vp=digest(view["public_victory_point_ledgers"]))


def prepare():
    saved = move.prepare()
    session, prior = saved["session_id"], saved["baseline"]
    require(re.fullmatch(pair.SESSION, session) and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and set(prior) == set(PLAYERS), "wrong Charge Move session")
    frame = pair.snapshot(session, B, pair.MOVE)
    proposal = frame.view["pending_proposal"]
    context = proposal["context"]
    summary = pair.public_summary(context, frame.points)
    require(digest(dict(frame.row, summary=digest(summary))) == digest(prior[B])
            and proposal["request_id"] == frame.row["request"] and proposal["unit_instance_id"] == pair.CHARGER
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "charge_move"
            and context["movement_mode"] == "charge" and context["target_selection"]["target_ids"] == pair.PAIR
            and context["charge_move_required_target_unit_instance_ids"] == [], "stale B Charge Move")
    path = dict(model_id=move.MODEL, poses=[pair.pose(move.START), pair.pose(move.END)])
    body = dict(proposal_request_id=frame.row["request"], proposal_kind="charge_move",
                movement_phase_action="charge_move", movement_mode="charge", unit_instance_id=pair.CHARGER,
                charge_target_unit_instance_ids=pair.PAIR,
                witness=dict(model_paths=[path]))
    ow.command(session, B, frame.revision, pair.parameterized(body), frame.row["request"], prefix=PREFIX)
    baseline, gaps = {}, {}
    for viewer in PLAYERS:
        before = prior[viewer]
        frame = move.after(session, viewer, before)
        events = ow.multi.viewer_events(session, viewer, before, dict(revision=frame.revision), frame.view)
        gaps[viewer] = move.history(events, before, frame)
        opportunity(frame)
        offer(frame.issued, frame.view["game_id"])
        baseline[viewer] = capture(frame)
    require(digest(gaps[A]) == digest(gaps[B]), "different public engagement distances")
    print(pair.describe(dict(summary, gaps=gaps[B])))
    print("B may use Crushing Impact against either enemy for 1 CP. Decline once for free. Leave Fight unanswered.")
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def fight(asked, opened, frame):
    game = frame.view["game_id"]
    context = asked["payload"]
    impact.check_phase(context, game, "fight")
    impact.check_phase(opened, game, "fight")
    opportunity(frame)
    require(digest(asked) == digest(frame.issued) and asked["decision_type"] == opened["decision_type"] == impact.FIGHT
            and asked["request_id"] == opened["request_id"]
            and asked["actor_id"] == opened["actor_id"] == context["player_id"] == B
            and context["submission_kind"] == "catalog_selected_target_fight_start_effect"
            and context["hook_id"] == "catalog-ir:selected-target-effect"
            and context["ability_name"] == "Terror of Khorne"
            and context["optional"] is True and context["source_unit_instance_id"] == pair.CHARGER
            and context["source_model_instance_id"] is None, "wrong pending Fight ability")
    targets = context["available_target_unit_instance_ids"]
    selections = context["available_catalog_selected_target_options"]
    require(sorted(targets) == pair.PAIR and [s["target_unit_instance_id"] for s in selections] == targets
            and co.fight.distinct([s["option_id"] for s in selections]), "wrong Fight targets")
    by_id = {o["option_id"]: o for o in asked["options"]}
    common = {k: v for k, v in context.items() if k not in ("available_target_unit_instance_ids",
                                                            "available_catalog_selected_target_options")}
    for selected in selections:
        key, target = selected["option_id"], selected["target_unit_instance_id"]
        require(key in by_id and set(selected) == {"option_id", "target_unit_instance_id"}, "wrong Fight option ID")
        option = by_id.pop(key)
        value = option["payload"]
        records = value["generic_rule_effect_records"]
        expected = dict(common, use_ability=True, selected_catalog_target_effect=selected,
                        generic_rule_effect_records=records)
        require(option["label"] == "Select " + target and digest(value) == digest(expected)
                and len(records) == 1 and records[0]["source_unit_instance_id"] == pair.CHARGER
                and records[0]["selected_target_unit_instance_id"] == target
                and records[0]["target_unit_instance_ids"] == [target]
                and records[0]["immediate_effect_kind"] == "force_battle_shock_test", "wrong Fight target binding")
    decline, = by_id.values()
    expected = dict(common, use_ability=False, selected_catalog_target_effect=None, generic_rule_effect_records=[])
    require(decline["label"] == "Do not use this ability" and digest(decline["payload"]) == digest(expected),
            "wrong pending Fight decline")


def history(events, before, frame):
    require([event["event_type"] for event in events] == impact.KINDS
            and co.fight.distinct([event["event_id"] for event in events]), "expected one decline through Fight start")
    record, declined, done, control, start, end, advance, opened, asked, notice = (e["payload"] for e in events)
    issued, result = record["request"], record["result"]
    game = frame.view["game_id"]
    context = offer(issued, game)
    require(record["record_id"].strip() and digest(issued) == before["decision"]
            and issued["request_id"] == result["request_id"] == before["request"]
            and co.fight.distinct([before["request"], result["result_id"], asked["request_id"]])
            and result["actor_id"] == B and result["decision_type"] == move.USE
            and result["selected_option_id"] == move.DECLINE and result["payload"] == dict(submission_kind=move.DECLINE),
            "wrong recorded decline")
    expected = {k: context[k] for k in ("game_id", "phase", "battle_round", "active_player_id", "player_id",
                                         "timing_window_id", "trigger_kind")}
    expected.update({k: result[k] for k in ("decision_type", "request_id", "result_id")})
    require(digest(declined) == digest(expected), "wrong decline event")
    impact.check_phase(done, game, "charge")
    require(done["phase_body_status"] == "charge_phase_complete" and done["skipped_unit_ids"] == []
            and control["game_id"] == game and type(control["battle_round"]) is int and control["battle_round"] == 1
            and control["phase"] == "charge" and len(control["record_ids"]) == 1 and control["record_ids"][0].strip()
            and digest(start) == digest(end), "wrong Charge completion or objective control")
    for event, phase, trigger in ((start, "charge", "end_phase"), (opened, "fight", "start_phase")):
        window = event["timing_window"]
        impact.check_phase(window, game, phase)
        require(window["descriptor"]["phase"] == phase and window["descriptor"]["trigger_kind"] == trigger,
                "wrong phase window")
    require(co.fight.distinct([context["timing_window_id"], start["timing_window"]["window_id"],
                               opened["timing_window"]["window_id"]])
            and advance["game_id"] == game and type(advance["battle_round"]) is int and advance["battle_round"] == 1
            and advance["active_player_id"] == B and advance["phase_body_status"] == done["phase_body_status"]
            and advance["completed_phase"] == "charge" and advance["next_phase"] == "fight", "wrong phase transition")
    fight(asked, notice, frame)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        row = baseline[viewer]
        require(set(row) == {"viewer", "revision", "cursor", "request", "decision", *pair.SHARED}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in ("decision", *pair.SHARED)), "wrong viewer receipt")
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = co.pending(co.read(session, viewer))
        view = frame.view
        impact.check_phase(dict(view, phase=view["current_battle_phase"]), view["game_id"], "fight")
        require(frame.revision > before["revision"] and view["stage"] == "battle" and view["current_setup_step"] is None
                and view["pending_proposal"] is None and view["nested_interaction_requests"] == []
                and view["public_stratagem_use_records"] == [], "wrong Fight stage, request or spend")
        row = capture(frame)
        require(all(row[k] == before[k] for k in pair.SHARED), "changed models, wounds, objectives, CP or VP")
        history(ow.multi.viewer_events(session, viewer, before, row, view), before, frame)
    print("PASS - both histories confirm one free Crushing Impact decline by B, unchanged models, wounds, objectives, "
          "CP and VP, and B's unanswered Terror of Khorne against either enemy or decline.")


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path,
            "expected a private receipt")
    for player in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[player], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "missing development credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            private = json.dumps(prepare(), allow_nan=False)
            require(len(private.encode()) <= 8192, "oversized receipt")
            stream.write(private)
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Crushing Impact pair failed - {type(error).__name__}") from None
