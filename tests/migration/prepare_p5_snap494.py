"""One Fire Overwatch Snap declaration on disposable Core 49.4.0 at 127.0.0.1:19159.

--prepare spends B's CP and stops with B's declaration open. Only the client
declares the single rifle at (1, 17). --verify reads both players' histories
up to the first unanswered choice. Keep receipts private and never retry.
"""

import http.client
import json
import os
import re
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace

use = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_ow_use494.py"))))
ow, core, digest = use.ow, use.core, use.digest
A, B = PLAYERS = use.PLAYERS
SHOOTER, TARGET = use.setup.UNITS[B], use.setup.UNITS[A]
PREFIX = "p5snap494-"
VARIABLE = "WH_P5SNAP494_DISPOSABLE_SESSION"
SCHEMA = "proposal-payload.schema.json#/$defs/shooting_declaration"
RULE, SNAP = "core:fire-overwatch", "core:snap-shooting"
RIFLE = "core-bolt-rifle:standard"
ACCEPT = "out_of_phase_shooting_declaration_accepted"
RESOLVE, GROUP = "select_resolve_target_unit", "select_attack_weapon_group"
AUTO = ["decision_requested", "decision_recorded", "attack_sequence_auto_selection_recorded"]
OPENING = ["decision_recorded", ACCEPT, *AUTO, *AUTO]
COMPLETION = ["attack_sequence_models_attacked", "attack_sequence_completed", "out_of_phase_shooting_completed",
              "reaction_window_resolved", "reaction_parent_resumed", "timing_window_resolved", "battle_phase_completed",
              "timing_window_opened", "timing_window_resolved", "decision_requested"]


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Snap Shooting failed - {reason}")


def read_view(session, viewer, old):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    request, status = view["pending_decision"], meta["lifecycle_status"]
    require(old["viewer"] == view["viewer_player_id"] == viewer and view["viewer_role"] == "player"
            and type(revision) is int and revision == meta["session_revision"] > old["revision"]
            and view["game_id"] == meta["game_id"] and view["projection_state_hash"] == meta["projection_state_hash"]
            and meta["terminal_reason"] is None and view["stage"] == status["stage"] == "battle"
            and view["current_setup_step"] is None and view["active_player_id"] == A
            and type(view["battle_round"]) is int and view["battle_round"] == 1
            and status["status_kind"] == "waiting_for_decision" and status["actor_id"] == request["actor_id"] in PLAYERS
            and status["decision_type"] == request["decision_type"] and request["decision_type"].strip()
            and request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and status["pending_request_id"] == request["request_id"] != old["request"] and request["request_id"].strip(),
            "wrong viewer, checkpoint or pending decision")
    row = dict(viewer=viewer, revision=revision, cursor=meta["event_cursor"], request=request["request_id"],
               vp=digest(view["public_victory_point_ledgers"]), cp=digest(view["public_command_point_ledgers"]),
               uses=digest(view["public_stratagem_use_records"]))
    events = ow.multi.viewer_events(session, viewer, old, row, view)
    require(len({e["event_id"] for e in events}) == len(events) and all(e["event_id"].strip() for e in events),
            "duplicate or missing event identity")
    return row, view, events


def sight(p, model, candidate, targets, counts):
    los = candidate["line_of_sight_witness"]
    records = los["model_records"]
    require(los["observer_model_id"] == model and los["unit_visible"] is True
            and los["los_cache_key"] == p["visibility_cache_key"]
            and los["ruleset_descriptor_hash"] == p["ruleset_descriptor_hash"]
            and len(records) == len(targets) and set(los["target_model_ids"]) == set(targets)
            and [r["target_model_id"] for r in records] == los["target_model_ids"]
            and all(type(r["model_visible"]) is bool and type(r["model_fully_visible"]) is bool for r in records)
            and [r["target_model_id"] for r in records if r["model_visible"]] == los["visible_model_ids"]
            and [r["target_model_id"] for r in records if r["model_fully_visible"]] == los["fully_visible_model_ids"]
            and set(los["fully_visible_model_ids"]) <= set(los["visible_model_ids"])
            and los["unit_fully_visible"] is (len(los["fully_visible_model_ids"]) == len(targets)),
            "inconsistent line of sight")
    # These are independent inventories reported by Core for the fixed setup.
    visible, ranged = candidate["target_visible_model_ids"], candidate["target_in_range_model_ids"]
    require(type(visible) is list and len(visible) == len(set(visible)) == counts[0]
            and set(visible) <= set(los["visible_model_ids"])
            and type(ranged) is list and len(ranged) == len(set(ranged)) == counts[1]
            and set(ranged) <= set(targets), "wrong visible or in-range models")


def expected_declaration(view):
    # use.check_history already joins the paid use, both proposal copies and
    # the five physical rifles to the models and candidates in this viewer.
    p, ui = view["pending_proposal"], view["pending_decision"]["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(len(variants) == 1 and variants[0]["variant_id"] == ui["proposal_kind"]
            and variants[0]["interaction_kind"] == ui["interaction_kind"]
            and variants[0]["required_inputs"] == ui["required_inputs"]
            and variants[0]["proposal_schema_ref"] == limits["proposal_schema_ref"] == SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT]
            and limits["entity_kinds"] == ["attacking_model", "weapon_instance", "target_unit"]
            and limits["minimum_selections"] is limits["maximum_selections"] is None
            and p["firing_deck_value"] is None and p["shooting_weapon_selection_limits"] == []
            and p.get("targetless_weapon_candidates", []) == [] and view["nested_interaction_requests"] == [],
            "wrong allocation descriptor or additional choices")
    groups = use.board(view, moved=True)
    candidates = {c["weapon_instance_id"]: c for c in p["target_candidates"]}
    # Core may return each viewer's copies and candidates in different orders.
    # Match the expected visibility and range counts to the fixed setup poses.
    rifles = p["available_weapons"]
    by_position = {groups[B][w["model_instance_id"]]: w for w in rifles}
    positions = use.positions(B, True)
    require(len(rifles) == len(by_position) == len(candidates) == 5 and set(by_position) == set(positions)
            and {w["weapon_instance_id"] for w in rifles} == set(candidates), "wrong physical rifle inventory")
    counts = [(5, 4), (5, 2), None, (2, 4), (3, 2)]
    for position, expected in zip(positions, counts, strict=True):
        weapon = by_position[position]
        key, model, profile = weapon["weapon_instance_id"], weapon["model_instance_id"], weapon["weapon_profile"]
        c = candidates[key]
        target = dict(target_unit_instance_id=TARGET, weapon_profile=profile)
        context = dict(source_request_id=p["request_id"], weapon_instance_id=key, target_profiles=[target])
        require(weapon["wargear_id"] == "core-bolt-rifle" and profile["profile_id"] == weapon["weapon_profile_id"] == RIFLE
                and weapon.get("firing_deck_source_unit_instance_id") is None
                and weapon.get("firing_deck_source_model_instance_id") is None
                and digest(profile["attack_profile"]) == digest(dict(fixed_attacks=2, dice_expression=None))
                and digest(profile["range_profile"]) == digest(dict(kind="distance", distance_inches=24))
                and digest(c["weapon_ability_selection_context"]) == digest(context)
                and type(c["hit_roll_modifier"]) is int and c["hit_roll_modifier"] == 0,
                "wrong rifle or candidate context")
        if expected is None:
            require(c["is_legal"] is False and c["violation_code"] == "out_of_range"
                    and c["observer_model_id"] is c["line_of_sight_witness"] is None
                    and c["target_visible_model_ids"] == c["target_in_range_model_ids"] == [],
                    "unexpected out-of-range rifle availability")
        else:
            require(c["is_legal"] is True and c["shooting_types"] == ["snap"], "wrong Snap choice")
            sight(p, model, c, groups[A], expected)
    selected = by_position[(1, 17)]
    candidate = candidates[selected["weapon_instance_id"]]
    shot = dict(attacker_model_instance_id=selected["model_instance_id"], weapon_instance_id=selected["weapon_instance_id"],
                wargear_id=selected["wargear_id"], weapon_profile_id=selected["weapon_profile_id"],
                target_unit_instance_id=candidate["target_unit_instance_id"], shooting_type=candidate["shooting_types"][0],
                selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None, firing_deck_source_model_instance_id=None)
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    return dict({k: p[k] for k in keys}, proposal_request_id=p["request_id"], player_id=p["actor_id"],
                firing_deck_selection=None, declarations=[shot])


def prepare():
    session = use.start()
    require(re.fullmatch(use.SESSION, session), "wrong disposable game")
    before = {A: use.before_use(session, A)[0]}
    before[B], proposal = use.before_use(session, B)
    body = dict(submission_kind="parameterized_payload", payload=dict(proposal=proposal))
    ow.command(session, B, before[B]["revision"], body, before[B]["request"], prefix=PREFIX)
    baseline = {}
    for viewer, old in before.items():
        row, view, events = read_view(session, viewer, old)
        require(view["current_battle_phase"] == "movement" and row["vp"] == old["vp"]
                and digest(view["battlefield_view"]["authoritative"]["models_by_id"]) == old["models"],
                "activation changed the phase, scores or board")
        use.check_history(events, old, view)
        baseline[viewer] = dict(row, issued=digest(ow.decision(view["pending_decision"])),
                                window=digest(events[-1]["payload"]["reaction_window"]),
                                expected=digest(expected_declaration(view)))
    return dict(session_id=session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def acceptance(record, accepted, old, game):
    issued, result = record["request"], record["result"]
    body = result["payload"]
    require(record["record_id"].strip() and digest(issued) == old["issued"] and digest(body) == old["expected"]
            and issued["request_id"] == result["request_id"] == body["proposal_request_id"] == old["request"]
            and issued["actor_id"] == result["actor_id"] == B and issued["decision_type"] == result["decision_type"] == use.DECLARE
            and result["selected_option_id"] == ow.SUBMIT and result["result_id"].strip()
            and len(body["declarations"]) == 1, "wrong recorded Snap declaration")
    shot = body["declarations"][0]
    proposal = issued["payload"]["proposal_request"]
    candidate, = (c for c in proposal["target_candidates"] if c["weapon_instance_id"] == shot["weapon_instance_id"])
    binding = candidate["weapon_ability_selection_context"]
    history = dict(player_id=B, active_player_id=A, phase="movement", battle_round=1, unit_instance_id=SHOOTER,
                   request_id=old["request"], result_id=result["result_id"])
    require(accepted["game_id"] == game and accepted["parent_phase"] == "movement" and accepted["source_rule_id"] == RULE
            and accepted["request_id"] == accepted["proposal_request_id"] == old["request"]
            and accepted["result_id"] == result["result_id"] and accepted["attack_sequence_id"].strip()
            and accepted["player_id"] == B and accepted["unit_instance_id"] == SHOOTER
            and type(accepted["battle_round"]) is int and accepted["battle_round"] == 1
            and accepted["visibility_cache_key"] == body["visibility_cache_key"]
            and digest(accepted["ranged_attack_history_record"]) == digest(history)
            and accepted["one_shot_weapon_use_records"] == accepted.get("weapons_without_attacks", []) == []
            and type(accepted["attack_pools"]) is list and len(accepted["attack_pools"]) == 1,
            "wrong out-of-phase acceptance")
    pool = accepted["attack_pools"][0]
    require(digest({k: pool[k] for k in shot}) == digest(shot) and type(pool["attacks"]) is int and pool["attacks"] == 2
            and "pending_attack_count_bonus" not in pool and type(pool["targeting_rule_ids"]) is list
            and {RULE, SNAP} <= set(pool["targeting_rule_ids"])
            and pool["target_visible_model_ids"] == candidate["target_visible_model_ids"]
            and pool["target_in_range_model_ids"] == candidate["target_in_range_model_ids"]
            and digest(pool["weapon_selection_context"]) == digest(binding)
            and digest(pool["weapon_profile"]) == digest(binding["target_profiles"][0]["weapon_profile"]),
            "wrong rifle, target or attack pool")
    return shot


def automatic(events, kind, accepted, shot):
    choice, record, attestation = (e["payload"] for e in events)
    result, ctx = record["result"], choice["payload"]
    require(record["record_id"].strip() and digest(record["request"]) == digest(choice)
            and choice["actor_id"] == result["actor_id"] == ctx["attacker_player_id"] == B
            and choice["decision_type"] == result["decision_type"] == ctx["submission_kind"] == kind
            and choice["request_id"] == result["request_id"] and len(choice["options"]) == 1
            and ctx["game_id"] == accepted["game_id"] and ctx["phase"] == "shooting"
            and type(ctx["battle_round"]) is int and ctx["battle_round"] == 1 and ctx["attacking_unit_instance_id"] == SHOOTER,
            "wrong automatic selection")
    option, selected = choice["options"][0], result["payload"]
    require(option["option_id"].strip() and option["option_id"] == result["selected_option_id"]
            and digest(option["payload"]) == digest(selected) and selected["submission_kind"] == kind
            and ctx["sequence_id"] == selected["sequence_id"] == accepted["attack_sequence_id"]
            and selected["target_unit_instance_id"] == TARGET
            and attestation == {k: result[k] for k in ("request_id", "result_id", "selected_option_id", "decision_type")},
            "wrong automatic result or evidence")
    if kind == RESOLVE:
        require(ctx["target_unit_instance_ids"] == [TARGET], "wrong automatic target")
    else:
        group = selected["gathered_group"]
        contribution = {k: v for k, v in shot.items() if k not in ("shooting_type", "selected_weapon_ability_ids")}
        require(ctx["group_ids"] == [group["group_id"]] == [option["option_id"]]
                and ctx["target_unit_instance_id"] == group["target_unit_instance_id"] == TARGET
                and digest(group["pool_indices"]) == digest([0]) and type(group["total_attacks"]) is int
                and group["total_attacks"] == 2
                and digest(group["contributions"]) == digest([dict(contribution, pool_index=0, attacks=2)]),
                "wrong automatic weapon contribution")
    return result


def follow_up(events, old, view, record, accepted, shot):
    request, phase = view["pending_decision"], view["current_battle_phase"]
    sequence = accepted["attack_sequence_id"]
    kinds = [e["event_type"] for e in events]
    forbidden = {"decision_recorded", ACCEPT, "shooting_declaration_accepted", "command_points_spent",
                 "stratagem_used", "attack_sequence_auto_selection_recorded"}
    require(kinds.count("decision_requested") == 1 and not forbidden.intersection(kinds)
            and request["decision_type"] not in (use.DECLARE, RESOLVE, GROUP)
            and digest(events[kinds.index("decision_requested")]["payload"]) == digest(ow.decision(request)),
            "extra answer, duplicate acceptance or missing next request")
    steps = [e["payload"] for e in events if e["event_type"] == "attack_sequence_step"]
    hits = [s for s in steps if s["step"] == "hit"]
    dice = [e["payload"] for e in events if e["event_type"] == "dice_rolled"]
    rolls = [d for d in dice if d["spec"]["roll_type"] == "attack_sequence.hit"]
    require(all(s["sequence_id"] == sequence and type(s["pool_index"]) is int and s["pool_index"] == 0 for s in steps)
            and len(rolls) == len(hits) == 2 and len({d["roll_id"] for d in dice}) == len(dice)
            and len({s["attack_context_id"] for s in hits}) == 2, "wrong attack sequence or hit history")
    for roll, step in zip(rolls, hits, strict=True):
        hit = step["payload"]
        require(roll["roll_id"].strip() and roll["spec"]["actor_id"] == B and roll["source"] == "rng"
                and type(roll["total"]) is int and 1 <= roll["total"] <= 6 and digest(roll["values"]) == digest([roll["total"]])
                and hit["weapon_profile_id"] == RIFLE and type(hit["successful"]) is bool
                and digest(hit["roll_state"]["original_result"]) == digest(roll), "wrong hit evidence")
    if phase == "shooting":
        ow.shoot.check_offer(view, ow.shoot.UNIT)
        require(kinds[-len(COMPLETION):] == COMPLETION and not set(COMPLETION).intersection(kinds[:-len(COMPLETION)])
                and "reaction_window_continued" not in kinds,
                "incomplete Shooting transition")
        tail = [e["payload"] for e in events[-len(COMPLETION):]]
        models, finished, closed, resume, resumed, movement, transition, opened, resolved, _ = tail
        expected = dict(game_id=view["game_id"], active_player_id=A, battle_round=1, completed_phase="movement",
                        next_phase="shooting", phase_body_status="move_units_complete")
        require(models["sequence_id"] == finished["sequence_id"] == sequence and finished["attacker_player_id"] == B
                and models["model_instance_ids"] == [shot["attacker_model_instance_id"]]
                and models["attacking_unit_instance_id"] == finished["attacking_unit_instance_id"] == SHOOTER
                and closed["game_id"] == view["game_id"] and closed["source_rule_id"] == RULE
                and closed["parent_phase"] == "movement" and closed["player_id"] == B
                and closed["selected_unit_instance_id"] == SHOOTER and digest(resume) == digest(resumed)
                and movement["timing_window"]["phase"] == "movement" and digest(transition) == digest(expected)
                and opened["timing_window"]["phase"] == "shooting" and digest(opened) == digest(resolved),
                "wrong attack completion or parent reaction")
    else:
        require(phase == "movement" and kinds[-2:] == ["decision_requested", "reaction_window_continued"]
                and request["decision_type"] != ow.shoot.UNIT and request["options"]
                and kinds.count("reaction_window_continued") == 1
                and not {"out_of_phase_shooting_completed", "reaction_window_resolved", "battle_phase_completed"}.intersection(kinds),
                "wrong interrupted Movement reaction")
        resume = events[-1]["payload"]
        require(resume["next_request_id"] == request["request_id"], "wrong continuation request")
    require(resume["parent_phase"] == "movement" and resume["parent_step"] == ow.STEP
            and digest(resume["reaction_window"]) == old["window"] and digest(resume["decision_record"]) == digest(record),
            "unrelated reaction or declaration")
    # Compare public facts only. Each viewer retains their own aliases and event counts.
    outcomes = [(r["total"], h["payload"]["successful"]) for r, h in zip(rolls, hits, strict=True)]
    return phase, request["actor_id"], request["decision_type"], outcomes


def check_history(events, old, view):
    require([e["event_type"] for e in events[:len(OPENING)]] == OPENING, "missing declaration or automatic choices")
    record, accepted = events[0]["payload"], events[1]["payload"]
    shot = acceptance(record, accepted, old, view["game_id"])
    target = automatic(events[2:5], RESOLVE, accepted, shot)
    weapon = automatic(events[5:8], GROUP, accepted, shot)
    body = record["result"]["payload"]
    requests = [body["source_decision_request_id"], old["request"], target["request_id"], weapon["request_id"],
                view["pending_decision"]["request_id"]]
    results = [body["source_decision_result_id"], record["result"]["result_id"], target["result_id"], weapon["result_id"]]
    require(len(set(requests)) == 5 and len(set(results)) == 4 and all(k.strip() for k in requests + results),
            "stale or repeated decision")
    return follow_up(events[len(OPENING):], old, view, record, accepted, shot)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(use.SESSION, session)
            and os.environ.get(VARIABLE, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong session or receipt")
    hashes = ("issued", "expected", "window", "vp", "cp", "uses")
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "request", "cursor", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and old["request"].strip()
                and old["cursor"].strip() and len(old["cursor"]) <= 2048
                and all(re.fullmatch(ow.SHA, old[k]) for k in hashes), "invalid viewer receipt")
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, view, events = read_view(session, viewer, old)
        require(all(row[k] == old[k] for k in ("vp", "cp", "uses")), "changed public balances or stratagem use")
        observed[viewer] = check_history(events, old, view)
    require(observed[A] == observed[B], "players disagree on public results or next choice")


def main(args):
    # Never echo a bad argument, path or receipt.
    if args in (["-h"], ["--help"]):
        print(__doc__)
        return
    require(len(args) == 2 and args[0] in ("--prepare", "--verify"), "expected --prepare or --verify and a path")
    path = Path(args[1])
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected private receipt")
    for actor in (PLAYERS if args[0] == "--verify" else (core.ADMIN, *PLAYERS)):
        require(re.fullmatch(r"[!-~]{1,256}", os.environ.get(core.TOKENS[actor], "")), "invalid credentials")
    if args[0] == "--prepare":
        with path.open("x", encoding="utf-8") as stream:
            json.dump(prepare(), stream, allow_nan=False)
        print("Declare only B's rifle at (1, 17) against A. Leave the next request unanswered.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one Snap declaration, one attack pool and the next unanswered request.")


if __name__ == "__main__":
    try:
        main(sys.argv[1:])
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError,
            IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Snap Shooting failed - {type(error).__name__}") from None
