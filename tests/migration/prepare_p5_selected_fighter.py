"""Prepare B's Apoplectic Clarity offer. Verify one decline and stop at B's melee declaration."""

import argparse
import http.client
import json
import os
import re
import runpy
from pathlib import Path
from types import SimpleNamespace

activation = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_fight_activation.py"))))
A, B, units, core = activation.A, activation.B, activation.units, activation.core
pile, roll, digest = activation.pile, activation.roll, activation.digest
USE, DECLINE, TRIGGER = activation.USE, activation.DECLINE, activation.TRIGGER
MELEE = "submit_melee_declaration"
KINDS = ["decision_recorded", "stratagem_window_declined", "decision_requested", "melee_declaration_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 selected fighter failed — {reason}")


def prepare(*, decline_terror=False):
    saved = activation.prepare(decline_terror=decline_terror)
    session, original = saved["session_id"], saved["baseline"][B]
    row, _, request = pile.snapshot(session, B, True, following=activation.ACTIVATE)
    require(all(row[key] == original[key] for key in ("revision", "request", "decision", "rows", "ledgers"))
            and request["options"][0]["option_id"] == original["option"], "stale Fight activation")
    core.command(session, B, row["revision"], dict(submission_kind="finite_option", option_id=original["option"]),
                 row["request"])
    activation.verify(saved)

    # Bind each new cursor to that viewer's actual activation and selected-to-fight window.
    baseline = {}
    for viewer in (A, B):
        before = saved["baseline"][viewer]
        row, view, request = pile.snapshot(session, viewer, True)
        require(row["rows"] == before["rows"] and row["ledgers"] == before["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, before, row, view)
        activation.check_events(events, view["game_id"], before, request)
        row.update(summary=before["summary"], selection=digest(events[1]["payload"]["activation_selection"]))
        check_offer(roll.decision_fields(request), view["game_id"], row["selection"])
        interaction = request["interaction"]
        require(interaction["interaction_kind"] == "opportunity_window" and interaction["submission_kind"] == "finite"
                and interaction["constraints"]["candidate_option_ids"] == [o["option_id"] for o in request["options"]],
                "wrong Clarity interaction")
        baseline[viewer] = row
    return {"session_id": session, "baseline": baseline}


def check_effect(definition):
    description = "The selected Daemon Vehicle may ignore BS, WS, Hit and Wound modifiers."
    source = "gw-11e-world-eaters-faction-pack-2026-09-v1.3:p2:apoplectic-clarity"
    rule = definition["effect_payload"]["rule_ir"]
    span = dict(start=0, end=len(description), text=description)
    kinds = ["ballistic_skill_characteristic", "weapon_skill_characteristic", "hit_roll", "wound_roll"]
    params = [dict(key="ability", value="modifier_ignore_permission"), dict(key="attack_role", value="attacker"),
              dict(key="modifier_kinds", value=kinds), dict(key="selection", value="any_or_all")]
    clause = dict(clause_id="apoplectic-clarity", template_id="phase17c:grant-ability", source_span=span,
                  conditions=[], diagnostics=[], trigger=None, unsupported_reason=None,
                  target=dict(kind="friendly_unit", parameters=[], source_span=span),
                  duration=dict(kind="until_timing_endpoint", parameters=[dict(key="endpoint", value="phase")],
                                source_span=span),
                  effects=[dict(kind="grant_ability", parameters=params, source_span=span)])
    require(definition["handler_id"] == "generic:rule-ir" and definition["source_id"] == rule["source_id"] == source
            and definition["effect_descriptor"] == rule["normalized_text"] == description
            and set(definition["effect_payload"]) == {"rule_ir"} and rule["rule_id"] == source + ":rule"
            and rule["diagnostics"] == [] and re.fullmatch(r"[0-9a-f]{64}", rule["ir_hash"])
            and digest(rule["clauses"]) == digest([clause]), "wrong modifier permission or duration")


def check_offer(issued, game, selection_digest):
    ctx = issued["payload"]["stratagem_context"]
    pile.impact.check_phase(ctx, game, "fight")
    trigger = ctx["trigger_payload"]
    selection = trigger["activation_selection"]
    require(issued["actor_id"] == ctx["player_id"] == B and issued["decision_type"] == USE
            and issued["payload"]["finite"] is True and issued["request_id"].strip()
            and ctx["timing_window_id"].strip() and ctx["trigger_kind"] == TRIGGER
            and trigger["selected_unit_instance_id"] == trigger["selected_to_fight_unit_instance_id"] == units[B]
            and digest(selection) == selection_digest and selection["unit_instance_id"] == units[B]
            and selection["player_id"] == B and selection["fight_type"] == "normal"
            and selection["ordering_band"] == "fights_first" and selection["interrupt_id"] is None
            and len({selection["request_id"], selection["result_id"], issued["request_id"]}) == 3,
            "wrong selected fighter or timing")
    options = issued["options"]
    decline = dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))
    require(len(options) == 2 and decline in options and len({o["option_id"] for o in options}) == 2,
            "wrong Clarity choices")
    choice, = (o for o in options if o != decline)
    use = choice["payload"]
    catalog = use["catalog_record"]
    definition = catalog["definition"]
    target = definition["target_spec"]
    require(choice["option_id"].strip() and choice["label"] == definition["name"] == "Apoplectic Clarity"
            and use["submission_kind"] == USE and use["effect_selection"] is None and digest(use["context"]) == digest(ctx)
            and use["target_binding"] == dict(target_kind="friendly_unit", target_player_id=B, target_unit_instance_id=units[B])
            and catalog["disabled"] is False and catalog["availability_kind"] == "detachment"
            and catalog["detachment_id"] == "brazen-engines" and definition["stratagem_id"] == "apoplectic-clarity"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 1
            and definition["timing"] == dict(phase="fight", trigger_kind=TRIGGER, timing_window_id=None)
            and target["target_policy_id"] == "selected_to_fight_unit" and target["target_kind"] == "friendly_unit"
            and target["enumerable"] is True and target["required_keywords"] == ["DAEMON", "VEHICLE"],
            "wrong Clarity target, catalog or cost")
    check_effect(definition)
    return ctx


def check_weapons(weapons):
    require(len(weapons) == 2 and len({w["weapon_profile_id"] for w in weapons}) == 2
            and len({(w["wargear_id"], w["weapon_instance_id"]) for w in weapons}) == 1, "wrong melee profiles")
    for weapon in weapons:
        context = weapon["weapon_ability_selection_context"]
        targets = context["target_profiles"]
        require(weapon["model_instance_id"] == pile.rect.MODELS[B] and weapon["wargear_id"].strip()
                and weapon["weapon_instance_id"].strip() and context["weapon_instance_id"] == weapon["weapon_instance_id"]
                and weapon["engaged_target_unit_instance_ids"] == [units[A]] and weapon["is_extra_attacks"] is False
                and weapon["required_weapon_ability_selections"] == [] and len(targets) == 1
                and targets[0]["target_unit_instance_id"] == units[A], "wrong melee model or target")
        profile = targets[0]["weapon_profile"]
        require(weapon["weapon_profile_id"].strip()
                and weapon["weapon_profile_id"] == weapon["weapon_profile"]["profile_id"] == profile["profile_id"]
                and weapon["weapon_profile"]["range_profile"]["kind"] == profile["range_profile"]["kind"] == "melee"
                and type(weapon["fixed_attacks"]) is int and weapon["fixed_attacks"] > 0
                and type(weapon["maximum_declared_targets"]) is int
                and type(profile["attack_profile"]["fixed_attacks"]) is int
                and weapon["fixed_attacks"] == weapon["maximum_declared_targets"] == profile["attack_profile"]["fixed_attacks"],
                "inconsistent melee profile")


def check_melee(asked, opened, game, selection, request, proposal):
    p = asked["payload"]["proposal_request"]
    option = dict(option_id=pile.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    interaction = request["interaction"]
    require(request["is_parameterized"] is True and digest(asked) == digest(roll.decision_fields(request))
            and asked["actor_id"] == B and asked["decision_type"] == MELEE and asked["options"] == [option]
            and asked["payload"]["nested_interaction_requests"] == [] and digest(p) == digest(proposal)
            and interaction["interaction_kind"] == "weapon_allocation_matrix" and interaction["submission_kind"] == "parameterized"
            and interaction["selected_entity_ids"] == [units[B]] and interaction["proposal_kind"] == "melee_declaration"
            and interaction["constraints"]["candidate_option_ids"] == [pile.SUBMIT], "wrong pending melee offer")
    pile.impact.check_phase(p, game, "fight")
    require(p["actor_id"] == B and p["decision_type"] == MELEE and p["proposal_kind"] == "melee_declaration"
            and p["request_id"] == asked["request_id"] and p["unit_instance_id"] == units[B]
            and p["source_decision_request_id"] == selection["request_id"]
            and p["source_decision_result_id"] == selection["result_id"] and p["target_unit_instance_ids"] == [units[A]]
            and re.fullmatch(r"[0-9a-f]{64}", p["ruleset_descriptor_hash"]), "wrong melee source or target")
    check_weapons(p["available_weapons"])
    expected = dict(game_id=game, phase="fight", battle_round=1, phase_body_status="melee_declaration_required",
                    request_id=asked["request_id"], activation_selection=selection, available_weapon_count=2,
                    target_unit_instance_ids=[units[A]])
    require(digest(opened) == digest(expected), "wrong melee opening")


def check_events(events, game, original, request, proposal):
    record, declined, asked, opened = pile.history(events, original, KINDS)
    ctx = check_offer(record["request"], game, original["selection"])
    selection = ctx["trigger_payload"]["activation_selection"]
    result = record["result"]
    expected = dict(result_id=result["result_id"], request_id=original["request"], actor_id=B, decision_type=USE,
                    selected_option_id=DECLINE, payload=dict(submission_kind=DECLINE))
    require(record["record_id"].strip() and result["result_id"].strip() and digest(result) == digest(expected),
            "wrong recorded decline")
    window = {k: ctx[k] for k in ("game_id", "battle_round", "phase", "active_player_id", "player_id",
                                 "timing_window_id", "trigger_kind")}
    window.update({k: result[k] for k in ("request_id", "result_id", "decision_type")})
    require(digest(window) == digest(declined) and asked["request_id"].strip()
            and len({selection["request_id"], selection["result_id"], original["request"],
                     result["result_id"], asked["request_id"]}) == 5, "wrong decline window or stale decision")
    check_melee(asked, opened, game, selection, request, proposal)


def verify(saved):
    session, before = saved["session_id"], saved["baseline"]
    require(re.fullmatch(r"session-p3rect-[a-f0-9]{32}", session) and set(before) == {A, B}, "invalid session")
    for viewer in (A, B):
        original = before[viewer]
        require(type(original["revision"]) is int and original["revision"] >= 0 and original["cursor"].strip()
                and original["request"].strip() and all(re.fullmatch(r"[0-9a-f]{64}", original[k])
                for k in ("rows", "ledgers", "decision", "selection")), "invalid receipt")
        revision, view = core.projection(session, viewer)
        meta = core.request(viewer, f"/sessions/{session}")
        core.check_metadata(meta, session, viewer)
        pile.impact.check_phase({**view, "phase": view["current_battle_phase"]}, session.removeprefix("session-"), "fight")
        request = view["pending_decision"]
        require(meta["session_state"] == "active" and meta["game_id"] == view["game_id"]
                and type(revision) is int and type(meta["session_revision"]) is int and revision == meta["session_revision"]
                and view["viewer_player_id"] == viewer and view["stage"] == "battle" and view["current_setup_step"] is None
                and re.fullmatch(r"[a-f0-9]{64}", view["projection_state_hash"])
                and meta["projection_state_hash"] == view["projection_state_hash"]
                and request["schema_version"] == "decision-request-view-v6-viewer-identities", "wrong Fight projection")
        pile.rect.POSES[A], pile.rect.POSES[B] = pile.impact.target.A_END, pile.END
        pile.rect.check_models(view)
        require(digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == original["rows"]
                and digest(roll.ledger_map(view)) == original["ledgers"], "board or CP changed")
        events = pile.multi.viewer_events(session, viewer, original, dict(revision=revision), view)
        check_events(events, view["game_id"], original, request, view["pending_proposal"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.verify or args.prepare
    require(path.is_absolute() and re.fullmatch(r"p5clarity-[0-9a-f]{32}\.json", path.name)
            and core.LOCAL.resolve() == core.LOCAL and path.resolve() == core.LOCAL / path.name,
            "expected an absolute private Clarity receipt path")
    for actor in ((A, B) if args.verify else (core.ADMIN, A, B)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(ch) < 127 for ch in token), "invalid credentials")
    if args.verify:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS — B declined once, both boards and CP ledgers unchanged, B's melee declaration pending")
        return
    require(not path.exists(), "receipt already exists")
    saved = prepare()
    with path.open("x", encoding="utf-8") as stream:
        json.dump(saved, stream)
    print("Prepared B's pending Apoplectic Clarity offer")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            ImportError, RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 selected fighter failed — {type(error).__name__}") from None
