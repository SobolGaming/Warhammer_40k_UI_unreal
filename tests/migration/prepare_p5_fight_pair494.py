"""Two Terror of Khorne targets in B's first Fight on disposable Core 49.4.0.

--prepare completes the pair Charge and declines Crushing Impact once. Only
Unreal selects A's Lord of Skulls. --verify reads both player histories and
leaves A's reciprocal ability unanswered. Never retry a failed submission.
"""

import argparse
import http.client
import json
import os
import re
import runpy
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace

root = next(p for p in Path(__file__).resolve().parents if (p / "WarhammerClient.uproject").is_file())
impact = SimpleNamespace(**runpy.run_path(str(root / "tests/migration/prepare_p5_impact_pair494.py")))
pair, core, co, ow, digest = impact.pair, impact.core, impact.co, impact.ow, impact.digest
fight = co.pile.fight
A, B = PLAYERS = pair.PLAYERS
PREFIX = "p5fightpair494-"
ENV = "WH_P5FIGHTPAIR494_DISPOSABLE_SESSION"


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Fight pair failed - {reason}")


def receipt(saved, *, verifying):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(pair.SESSION, session)
            and (not verifying or os.environ.get(ENV, session) == session)
            and saved["version"] == ow.VERSION and saved["build"] == ow.BUILD
            and set(baseline) == set(PLAYERS), "wrong session or receipt")
    for viewer in PLAYERS:
        row = baseline[viewer]
        hashes = ("decision", *pair.SHARED, "option") if verifying else ("decision", *pair.SHARED)
        require(set(row) == {"viewer", "revision", "cursor", "request", *hashes}
                and row["viewer"] == viewer and type(row["revision"]) is int and row["revision"] > 0
                and row["cursor"].strip() and len(row["cursor"]) <= 2048 and row["request"].strip()
                and all(re.fullmatch(ow.SHA, row[k]) for k in hashes), "wrong viewer receipt")
    return session, baseline


def snapshot(session, viewer, phase):
    frame = co.pending(co.read(session, viewer))
    view = frame.view
    fight.impact.check_phase(dict(view, phase=view["current_battle_phase"]), view["game_id"], phase)
    require(view["stage"] == "battle" and view["current_setup_step"] is None and view["pending_proposal"] is None
            and view["nested_interaction_requests"] == [] and view["public_stratagem_use_records"] == [],
            "unexpected stage, proposal or spend")
    ui = frame.request["interaction"]
    limits = ui["constraints"]
    variants = ui["submission_variants"]
    ids = [o["option_id"] for o in frame.issued["options"]]
    require(ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "finite" and ui["interaction_kind"] == "opportunity_window"
            and ui["proposal_kind"] is None and ui["selected_entity_ids"] == []
            and ui["required_inputs"] == ["selected_option"] and limits["candidate_option_ids"] == ids
            and digest([limits["minimum_selections"], limits["maximum_selections"]]) == digest([1, 1])
            and limits["submission_schema_ref"] == "finite-submission.schema.json"
            and len(variants) == 1 and variants[0]["variant_id"] == "finite_option"
            and variants[0]["interaction_kind"] == ui["interaction_kind"]
            and variants[0]["required_inputs"] == ui["required_inputs"] and variants[0]["proposal_schema_ref"] is None,
            "expected one finite opportunity")
    return frame


def parameters(items, expected):
    return len(items) == len(expected) and digest({p["key"]: p["value"] for p in items}) == digest(expected)


def effect(ctx, record, target):
    # The option, effect record, RuleIR binding and trigger must all name the same enemy.
    identity = {k: ctx[k] for k in ("catalog_record_id", "ability_id", "ability_name", "source_unit_instance_id",
                                     "source_model_instance_id", "selection_clause_id")}
    detail = record["effect_payload"]
    expiration = dict(expiration_kind="end_phase", phase="fight", battle_round=1, player_id=B)
    expected = dict(identity, source_rule_id=fight.RULE, owner_player_id=ctx["player_id"], started_battle_round=1,
                    started_phase="fight", expiration=expiration, selected_target_unit_instance_id=target,
                    target_unit_instance_ids=[target], effect_clause_id="terror-02-battle-shock", effect_index=0,
                    immediate_effect_kind="force_battle_shock_test", effect_payload=detail)
    binding = dict(identity, hook_id=ctx["hook_id"], submission_kind=ctx["submission_kind"],
                   selected_target_unit_instance_id=target, attack_sequence_id=None)
    require(digest(record) == digest(expected) and digest(detail["catalog_selected_target"]) == digest(binding)
            and detail["effect_kind"] == "generic_rule_execution" and detail["source_id"] == fight.RULE
            and detail["rule_id"] == ctx["catalog_record_id"] and detail["rule_ir_hash"] == ctx["rule_ir_hash"]
            and detail["clause_id"] == expected["effect_clause_id"] and type(detail["effect_index"]) is int
            and detail["effect_index"] == 0 and detail["conditions"] == [] and detail["duration"] is None
            and detail["target"]["kind"] == "selected_target" and detail["target"]["parameters"] == []
            and detail["target_unit_instance_ids"] == [target], "wrong Terror effect identity")
    actual = detail["context"]
    trigger = dict(selected_target_unit_instance_id=target, selected_target_unit_instance_ids=[target],
                   target_unit_statuses=[], catalog_record_id=ctx["catalog_record_id"],
                   selection_clause_id=ctx["selection_clause_id"], submission_kind=ctx["submission_kind"])
    fight.impact.check_phase(actual, ctx["game_id"], "fight")
    require(actual["player_id"] == ctx["player_id"] and actual["source_unit_instance_id"] == ctx["source_unit_instance_id"]
            and actual["source_model_instance_id"] is None and actual["target_player_id"] is None
            and actual["record_persisting_effects"] is False and actual["target_unit_instance_ids"] == [target]
            and actual["trigger_payload"] == trigger and re.fullmatch("view-window-" + ow.SHA, actual["timing_window_id"]),
            "wrong Terror trigger")
    params = dict(reason="forced_by_ability", required=True, roll_modifier=-1, rules_context="battle_shock",
                  selected_target_unit_instance_id=target, status="force_battle_shock_test", target_scope="selected_unit")
    require(detail["effect"]["kind"] == "set_contextual_status" and parameters(detail["effect"]["parameters"], params),
            "wrong forced Battle-shock effect")
    return actual["timing_window_id"]


def offer(issued, game, actor):
    ctx, choices = issued["payload"], issued["options"]
    fight.impact.check_phase(ctx, game, "fight")
    source = co.units[actor]
    targets = pair.PAIR if actor == B else [pair.CHARGER]
    clause = ctx["selection_clause"]
    require(issued["actor_id"] == ctx["player_id"] == actor and issued["decision_type"] == fight.impact.FIGHT
            and ctx["submission_kind"] == "catalog_selected_target_fight_start_effect"
            and ctx["hook_id"] == "catalog-ir:selected-target-effect" and ctx["optional"] is True
            and ctx["source_unit_instance_id"] == source and ctx["source_model_instance_id"] is None
            and ctx["ability_name"] == "Terror of Khorne" and ctx["ability_id"] == fight.RULE + ":terror-of-khorne"
            and ctx["catalog_record_id"] == fight.RULE + ":rule" and ctx["source_rule_id"] == fight.RULE
            and re.fullmatch(ow.SHA, ctx["rule_ir_hash"]) and ctx["effect_clause_ids"] == ["terror-02-battle-shock"]
            and ctx["selection_clause_id"] == clause["clause_id"] == "terror-01-target"
            and clause["target"]["kind"] == "enemy_unit" and clause["trigger"]["kind"] == "timing_window"
            and parameters(clause["target"]["parameters"], dict(allegiance="enemy"))
            and parameters(clause["trigger"]["parameters"], dict(edge="start", phase="fight", owner=None, optional=True)),
            "wrong Terror ability or source")
    available = ctx["available_target_unit_instance_ids"]
    mappings = ctx["available_catalog_selected_target_options"]
    require(len(ctx) == 20 and sorted(available) == targets and len(choices) == len(targets) + 1
            and [o["target_unit_instance_id"] for o in mappings] == available
            and co.fight.distinct([o["option_id"] for o in choices]), "wrong Terror targets")
    common = {k: v for k, v in ctx.items() if k not in ("available_target_unit_instance_ids",
                                                       "available_catalog_selected_target_options")}
    by_id = {o["option_id"]: o for o in choices}
    selected, windows = {}, set()
    for mapping in mappings:
        key, enemy = mapping["option_id"], mapping["target_unit_instance_id"]
        # Check structured IDs against this pin's public format. Unreal submits the issued ID.
        expected = f"catalog-ir:selected-target:{ctx['catalog_record_id']}:{source}:model:unit:terror-01-target:target:{enemy}"
        require(set(mapping) == {"option_id", "target_unit_instance_id"} and key in by_id and key == expected,
                "wrong Terror option ID")
        option = selected[enemy] = by_id.pop(key)
        records = option["payload"]["generic_rule_effect_records"]
        value = dict(common, use_ability=True, selected_catalog_target_effect=mapping, generic_rule_effect_records=records)
        require(option["label"] == "Select " + enemy and len(records) == 1
                and digest(option["payload"]) == digest(value), "wrong Terror target binding")
        windows.add(effect(ctx, records[0], enemy))
    decline, = by_id.values()
    value = dict(common, use_ability=False, selected_catalog_target_effect=None, generic_rule_effect_records=[])
    require(len(windows) == 1 and decline["option_id"] == ctx["hook_id"] + ":" + ctx["catalog_record_id"] + ":decline"
            and decline["label"] == "Do not use this ability" and digest(decline["payload"]) == digest(value),
            "different timing windows or wrong decline")
    return selected[co.units[co.fight.OTHER[actor]]], windows.pop()


def transition(session, viewer, before):
    frame = snapshot(session, viewer, "fight")
    row = impact.capture(frame)
    require(frame.revision > before["revision"] and row["request"] != before["request"]
            and all(row[k] == before[k] for k in pair.SHARED), "stale decision or changed models, wounds, objectives or points")
    events = ow.multi.viewer_events(session, viewer, before, row, frame.view)
    return frame, row, events


def prepare():
    # Suppress the previous workflow's instruction to stop before the decline.
    with redirect_stdout(None):
        saved = impact.prepare()
    session, prior = receipt(saved, verifying=False)
    frame = snapshot(session, B, "charge")
    require(digest(impact.capture(frame)) == digest(prior[B]), "stale B Crushing Impact offer")
    impact.offer(frame.issued, frame.view["game_id"])
    decline, = (o for o in frame.issued["options"] if o["option_id"] == impact.move.DECLINE)
    ow.command(session, B, frame.revision, dict(submission_kind="finite_option", option_id=decline["option_id"]),
               frame.request["request_id"], prefix=PREFIX)
    baseline = {}
    for viewer in PLAYERS:
        frame, row, events = transition(session, viewer, prior[viewer])
        impact.history(events, prior[viewer], frame)
        target, _ = offer(frame.issued, frame.view["game_id"], B)
        baseline[viewer] = dict(row, option=digest(target))
    print("Both histories confirm one free Crushing Impact decline. B may target Khârn or A's Lord of Skulls "
          "with Terror of Khorne. Select A's Lord of Skulls once in Unreal. Leave A's reply unanswered.")
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def history(events, before, frame):
    record, *shock, selected, asked, opened = co.pile.history(events, before, fight.KINDS)
    issued, result = record["request"], record["result"]
    game = frame.view["game_id"]
    choice, window = offer(issued, game, B)
    expected = dict(actor_id=B, decision_type=fight.impact.FIGHT, request_id=before["request"],
                    result_id=result["result_id"], selected_option_id=choice["option_id"], payload=choice["payload"])
    require(co.fight.distinct([before["request"], result["result_id"], record["record_id"], asked["request_id"],
                               shock[0]["battle_shock_test_request"]["request_id"],
                               shock[3]["battle_shock_result"]["result_id"]])
            and digest(choice) == before["option"] and digest(result) == digest(expected), "wrong recorded Terror choice")
    keys = ("active_player_id", "battle_round", "catalog_record_id", "game_id", "hook_id", "phase", "player_id",
            "selection_clause_id", "source_model_instance_id", "source_rule_id", "source_unit_instance_id")
    expected = {k: issued["payload"][k] for k in keys}
    expected.update(attack_sequence_id=None, persisting_effects=[shock[3]], request_id=before["request"],
                    result_id=result["result_id"], selected_option_id=choice["option_id"],
                    target_unit_instance_id=pair.LORD, use_ability=True)
    require(digest(selected) == digest(expected), "wrong Terror selection or resolution")
    # The existing Lord of Skulls verifier binds every copy of the full issued request, result,
    # effect, test, dice, modifier, resolution and state update. No target is stripped from it.
    fight.check_shock(shock, game, issued, selected)
    fight.impact.check_fight(asked, opened, frame.request, game, before["request"], actor=A)
    _, reciprocal = offer(frame.issued, game, A)
    require(reciprocal == window and issued["payload"]["rule_ir_hash"] == asked["payload"]["rule_ir_hash"]
            and digest(issued["payload"]["selection_clause"]) == digest(asked["payload"]["selection_clause"]),
            "different reciprocal timing or rule")
    outcome = shock[3]["battle_shock_result"]
    return dict(dice=outcome["roll_state"]["current_values"], modifier=outcome["modified_roll"]["modifiers"][0]["operand"],
                total=outcome["total"], leadership=outcome["leadership_target"], passed=outcome["passed"])


def verify(saved):
    session, baseline = receipt(saved, verifying=True)
    summaries = {}
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame, _, events = transition(session, viewer, before)
        summaries[viewer] = history(events, before, frame)
    require(digest(summaries[A]) == digest(summaries[B]), "different public Battle-shock outcomes")
    print("PASS - both histories confirm B selected A's Lord of Skulls once. Unchanged models, wounds, objectives, "
          "CP and VP. A's Terror of Khorne remains unanswered. Battle-shock", json.dumps(summaries[B], sort_keys=True))
    return summaries[B]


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
        raise SystemExit(f"P5 Fight pair failed - {type(error).__name__}") from None
