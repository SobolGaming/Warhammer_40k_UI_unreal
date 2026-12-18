"""Offline controls for preparing and verifying one client declaration."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

game = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_declaration.py"))))
base = SimpleNamespace(**runpy.run_path(str(game.helpers / "test_prepare_p3_rect.py")))
A, B, UNITS, MODELS = base.A, base.B, base.UNITS, base.MODELS
GAME = "p5decl-" + "a" * 32
SESSION = "session-" + GAME
CONTEXT = {"game_id": GAME, "battle_round": 1, "active_player_id": A, "phase": "shooting"}
SKULL, CANNON = "000002642:skullhurler:standard", "000002642:gorestorm-cannon:standard"
DECLINE = "decline_stratagem_window"
REVISIONS = {A: 53, B: 38}


def shooting(viewer):
    view = base.shooting(viewer)
    view.update(game_id=GAME, nested_interaction_requests=[])
    view["pending_decision"]["payload"].update(CONTEXT)
    view["pending_decision"]["options"][1]["payload"].update(CONTEXT)
    return view


def window(viewer, after):
    view = shooting(viewer)
    trigger = {"selected_unit_instance_id": UNITS[A], "shooting_unit_selection": {
        "request_id": "shooter-" + viewer, "result_id": "result-" + viewer,
        "unit_instance_id": UNITS[A], "player_id": A,
    }}
    ctx = {**CONTEXT, "player_id": A, "trigger_kind": "after_dice_roll" if after
           else "just_after_friendly_unit_selected_to_shoot",
           "trigger_payload": {"affected_unit_instance_id": UNITS[A]} if after else trigger}
    payload = {"stratagem_context": ctx, "finite": True}
    if after:
        payload["submission_family"] = "opportunity_window"
        view["projection_state_hash"] = ("3" if viewer == A else "4") * 64
    view["pending_decision"].update(
        decision_type="use_stratagem", request_id=("after-" if after else "before-") + viewer, payload=payload,
        options=[{"option_id": "use-stratagem:command-reroll:target:" + UNITS[A] if after else "optional",
                  "payload": {"submission_kind": "use_stratagem"}},
                 {"option_id": DECLINE, "payload": {"submission_kind": DECLINE}}],
    )
    return view


def source(viewer):
    return {"unit_instance_id": UNITS[A], "source_decision_request_id": "shooter-" + viewer,
            "source_decision_result_id": "result-" + viewer}


def normal():
    view = shooting(A)
    ctx = {**CONTEXT, **source(A)}
    view["pending_decision"].update(
        decision_type="select_shooting_type", request_id="normal", payload={**ctx, "legal_shooting_types": ["normal"]},
        options=[{"option_id": "normal", "payload": {**ctx, "submission_kind": "select_shooting_type",
                                                     "shooting_type": "normal"}}],
    )
    return view


def pending(viewer):
    view = shooting(viewer)
    weapons, candidates = [], []
    for profile, physical in ((CANNON, "short"), (SKULL, "long")):
        legal = profile == SKULL
        identity = {"weapon_profile_id": profile, "weapon_instance_id": physical}
        weapons.append({**identity, "wargear_id": profile.rsplit(":", 1)[0], "model_instance_id": MODELS[A],
                        "weapon_profile": {"profile_id": profile}})
        candidates.append({
            **identity, "is_legal": legal, "shooting_types": ["normal"] if legal else [],
            "attacker_unit_instance_id": UNITS[A], "target_unit_instance_id": UNITS[B],
            "violation_code": None if legal else "out_of_range", "observer_model_id": MODELS[A] if legal else None,
            "target_visible_model_ids": [MODELS[B]] if legal else [], "visibility_cache_key": "cache-" + viewer,
            "target_in_range_model_ids": [MODELS[B]] if legal else [], "required_weapon_ability_selections": [],
        })
    proposal = {**CONTEXT, **source(viewer), "request_id": "declare-" + viewer, "actor_id": A,
                "proposal_kind": "shooting_declaration", "decision_type": "submit_shooting_declaration",
                "selected_shooting_type": "normal", "visibility_cache_key": "cache-" + viewer, "firing_deck_value": None,
                "shooting_weapon_selection_limits": [], "available_weapons": weapons, "target_candidates": candidates[::-1]}
    view["pending_proposal"] = proposal
    view["pending_decision"].update(
        request_id=proposal["request_id"], decision_type=proposal["decision_type"], is_parameterized=True,
        options=[{"option_id": "submit_parameterized_payload", "payload": {"submission_kind": "parameterized"}}],
        payload={"request_context": None, "nested_interaction_requests": [], "proposal_request": deepcopy(proposal)},
        interaction={"schema_version": "interaction-descriptor-v2-variants", "submission_kind": "parameterized",
                     "interaction_kind": "weapon_allocation_matrix", "selected_entity_ids": [UNITS[A]],
                     "proposal_kind": "shooting_declaration", "required_inputs": ["weapon_allocations", "target_allocations"]},
    )
    return view


def metadata(view, revision):
    viewer = view["viewer_player_id"]
    return {"session_id": SESSION, "game_id": GAME, "session_revision": revision, "session_state": "active",
            "schema_version": "session-metadata-v47-contract", "server_contract_version": "49.3.0",
            "projection_state_hash": view["projection_state_hash"], "engine_build_id": game.core.BUILD,
            "event_cursor": "cursor-" + viewer, "visibility": {"role": "player", "player_id": viewer}}


def automatic_choice(kind, option_id, group=None):
    identity = {"request_id": "request-" + kind, "decision_type": kind, "actor_id": A}
    payload = {"submission_kind": kind, "sequence_id": "attack-sequence", "game_id": GAME, "battle_round": 1,
               "phase": "shooting", "attacker_player_id": A, "attacking_unit_instance_id": UNITS[A]}
    selection = {"submission_kind": kind, "sequence_id": "attack-sequence", "target_unit_instance_id": UNITS[B]}
    if group is None:
        payload["target_unit_instance_ids"] = [UNITS[B]]
    else:
        payload.update(target_unit_instance_id=UNITS[B], group_ids=[option_id])
        selection["gathered_group"] = group
    choice = {**identity, "payload": payload, "options": [{"option_id": option_id, "payload": selection}]}
    selected = {**identity, "result_id": "result-" + kind, "selected_option_id": option_id,
                "payload": deepcopy(selection)}
    auto = {k: selected[k] for k in ("request_id", "decision_type", "result_id", "selected_option_id")}
    return [
        {"event_type": "decision_requested", "payload": choice},
        {"event_type": "decision_recorded", "payload": {"request": deepcopy(choice), "result": selected}},
        {"event_type": "attack_sequence_auto_selection_recorded", "payload": auto},
    ]


def events():
    request = {"request_id": "declare-" + A, "decision_type": "submit_shooting_declaration", "actor_id": A}
    attack = {"attacker_model_instance_id": MODELS[A], "weapon_instance_id": "long", "weapon_profile_id": SKULL,
              "wargear_id": "000002642:skullhurler", "target_unit_instance_id": UNITS[B], "shooting_type": "normal",
              "selected_weapon_ability_ids": [], "firing_deck_source_model_instance_id": None,
              "firing_deck_source_unit_instance_id": None}
    submitted = {**source(A), "proposal_request_id": request["request_id"], "proposal_kind": "shooting_declaration",
                 "player_id": A, "battle_round": 1, "visibility_cache_key": "cache-" + A,
                 "firing_deck_selection": None, "declarations": [attack]}
    result = {**request, "result_id": "accepted", "selected_option_id": "submit_parameterized_payload",
              "payload": submitted}
    request["payload"] = pending(A)["pending_decision"]["payload"]
    pool = {**deepcopy(attack), "attacks": 0, "target_visible_model_ids": [MODELS[B]], "target_in_range_model_ids": [MODELS[B]],
            "weapon_profile": {"profile_id": SKULL}}
    accepted = {**CONTEXT, "request_id": request["request_id"], "proposal_request_id": request["request_id"],
                "result_id": "accepted", "unit_instance_id": UNITS[A], "phase_body_status": "declaration_accepted",
                "visibility_cache_key": "cache-" + A, "attack_pools": [pool]}
    contribution = {k: v for k, v in attack.items() if k not in ("shooting_type", "selected_weapon_ability_ids")}
    group = {"group_id": "group", "target_unit_instance_id": UNITS[B], "pool_indices": [0], "total_attacks": 0,
             "contributions": [{**contribution, "pool_index": 0, "attacks": 0}]}
    dice = {"roll_id": "count-roll", "spec": {"actor_id": A, "roll_type": "number_of_attacks_roll"},
            "values": [3], "total": 3, "source": "rng"}
    count = {"characteristic": "attacks", "timing": "per_weapon", "scope_id": "count-scope",
             "roll_state": {"original_result": deepcopy(dice), "current_values": [3], "current_total": 3,
                            "rerolls": [], "result_override": None}, "value": 3}
    offered = window(A, True)["pending_decision"]
    offered["payload"]["stratagem_context"]["trigger_payload"].update(
        roll_id="count-roll", roll_type="number_of_attacks_roll", dice_roll_state=deepcopy(count["roll_state"]),
        ranged_attack_count_scope_id="count-scope")
    items = [
        {"event_type": "decision_recorded", "payload": {"request": request, "result": result}},
        {"event_type": "shooting_declaration_accepted", "payload": accepted},
        *automatic_choice("select_resolve_target_unit", "target"),
        *automatic_choice("select_attack_weapon_group", "group", group),
        {"event_type": "dice_rolled", "payload": dice},
        {"event_type": "random_characteristic_rolled", "payload": count},
        {"event_type": "decision_requested", "payload": {k: offered[k] for k in (
            "request_id", "decision_type", "actor_id", "payload", "options")}},
    ]
    return {"schema_version": "event-delta-v6-viewer-identities", "visibility_role": "player", "session_id": SESSION,
            "game_id": GAME, "supplied_cursor": "cursor-" + A, "from_revision": REVISIONS[A],
            "to_revision": REVISIONS[A] + len(items), "has_more": False, "resync_required": False,
            "projection_state_hash": "3" * 64,
            "events": [{**item, "event_id": f"event-{i}", "sequence_number": REVISIONS[A] + 1 + i} for i, item in enumerate(items)]}


class DeclarationChecks(unittest.TestCase):
    def setUp(self):
        self.pre = [(44, shooting(A)), (47, window(A, False)), (50, normal())]
        self.pending = {v: pending(v) for v in (A, B)}
        self.after = {v: window(v, True) for v in (A, B)}
        self.delta = events()
        self.revisions = {A: self.delta["to_revision"], B: REVISIONS[B] + 3}
        self.command = self.enterContext(patch.object(game.core, "command"))
        self.setup = self.enterContext(patch.object(game.rect, "prepare", return_value=SESSION))
        self.get = self.enterContext(patch.object(game.core, "request"))
        self.read = self.enterContext(patch.object(game.core, "projection"))

    def prepare(self):
        self.read.side_effect = self.pre + [(REVISIONS[v], self.pending[v]) for v in (A, B)]
        self.get.side_effect = [metadata(self.pending[v], REVISIONS[v]) for v in (A, B)]
        return game.prepare()

    def verify(self, saved):
        self.command.reset_mock()
        self.get.reset_mock()
        self.get.side_effect = [metadata(self.after[A], self.revisions[A]), self.delta,
                                metadata(self.after[B], self.revisions[B])]
        self.read.side_effect = [(self.revisions[v], self.after[v]) for v in (A, B)]
        game.verify(saved)

    def test_three_finite_commands_stop_before_declaration_and_verify_read_only(self):
        saved = self.prepare()
        self.setup.assert_called_once_with(prefix="p5decl-")
        self.assertEqual(self.command.call_args_list, [
            call(SESSION, A, revision, {"submission_kind": "finite_option", "option_id": option}, request)
            for revision, option, request in ((44, UNITS[A], "shooter-" + A), (47, DECLINE, "before-" + A),
                                              (50, "normal", "normal"))
        ])
        self.assertNotIn("expected", saved["baseline"][B])
        self.verify(saved)
        self.command.assert_not_called()
        self.assertEqual(self.get.call_args_list, [
            call(A, f"/sessions/{SESSION}"), call(A, f"/sessions/{SESSION}/events?cursor=cursor-{A}&limit=500"),
            call(B, f"/sessions/{SESSION}"),
        ])

    def test_wrong_prefix_before_any_client_reads(self):
        self.setup.return_value = base.SESSION
        with self.assertRaises(SystemExit):
            self.prepare()
        self.read.assert_not_called()
        self.command.assert_not_called()

    def test_wrong_actor_decline_source_and_revision_stop_before_affected_choice(self):
        for index, key, value in ((0, "actor_id", B), (1, "options", []), (1, "request_id", "shooter-" + A),
                                  (2, "is_parameterized", True)):
            with self.subTest(index=index, key=key), patch.dict(self.pre[index][1]["pending_decision"], {key: value}):
                self.command.reset_mock()
                with self.assertRaises(SystemExit):
                    self.prepare()
                self.assertEqual(self.command.call_count, index)
        self.pre[2][1]["pending_decision"]["payload"]["source_decision_request_id"] = "stale"
        with self.assertRaises(SystemExit):
            self.prepare()
        self.pre[2] = (47, normal())
        with self.assertRaises(SystemExit):
            self.prepare()

    def test_declaration_rejects_copy_drift_nested_choices_and_wrong_physical_pairs(self):
        view = self.pending[A]
        request = view["pending_decision"]
        p = view["pending_proposal"]
        with patch.dict(p, visibility_cache_key="other"), self.assertRaises(SystemExit):
            self.prepare()
        request["payload"]["proposal_request"] = p
        legal, illegal = p["target_candidates"]
        for target, key, value in (
            (p, "source_decision_result_id", "unrelated"), (p, "selected_shooting_type", "other"),
            (request["interaction"], "selected_entity_ids", [UNITS[B]]), (p, "firing_deck_value", 1),
            (request["payload"], "nested_interaction_requests", [{}]), (legal, "weapon_instance_id", "short"),
            (legal, "target_unit_instance_id", UNITS[A]), (legal, "required_weapon_ability_selections", ["choose"]),
            (legal, "target_visible_model_ids", []), (legal, "is_legal", 1), (illegal, "is_legal", True),
            (p["available_weapons"][0], "weapon_instance_id", "long"),
        ):
            with self.subTest(key=key), patch.dict(target, {key: value}), self.assertRaises(SystemExit):
                self.prepare()

    def test_rejects_changed_board_or_wrong_follow_up_in_either_scope(self):
        saved = self.prepare()
        for viewer in (A, B):
            view = self.after[viewer]
            model = view["battlefield_view"]["authoritative"]["models_by_id"][MODELS[B]]
            request = view["pending_decision"]
            for item, key, value in (
                (model, "extra_state", True), (model["pose"], "facing_degrees", 0),
                (self.revisions, viewer, REVISIONS[viewer]), (request, "actor_id", B),
                (request, "request_id", "declare-" + viewer), (request, "is_parameterized", True),
                (request["payload"], "finite", False), (request, "options", request["options"] * 2),
                (request["payload"]["stratagem_context"]["trigger_payload"], "affected_unit_instance_id", UNITS[B]),
                (request["options"][0], "option_id", "unrelated"),
            ):
                with self.subTest(viewer=viewer, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_rejects_incomplete_unrelated_or_additional_events_and_wrong_pool(self):
        saved = self.prepare()
        items = self.delta["events"]
        record, accepted, *_, offered = (e["payload"] for e in items)
        pool = accepted["attack_pools"][0]
        for item, key, value in (
            (self.delta, "has_more", True), (self.delta, "resync_required", True),
            (self.delta, "supplied_cursor", "cursor-" + B), (self.delta, "to_revision", 100),
            (self.delta, "events", items + [items[1]]), (self.delta, "events", items[1:]),
            (self.delta, "events", items + [items[0]]), (record["result"], "actor_id", B),
            (record["request"]["payload"]["proposal_request"], "source_decision_request_id", "other"),
            (record["result"]["payload"], "source_decision_result_id", "other"),
            (record["result"]["payload"]["declarations"][0], "weapon_instance_id", "another"),
            (offered, "request_id", "other"), (accepted, "proposal_request_id", "other"),
            (accepted, "result_id", "other"), (accepted, "visibility_cache_key", "other"),
            (accepted, "attack_pools", [pool, pool]), (pool, "target_unit_instance_id", UNITS[A]),
            (pool, "weapon_instance_id", "another"), (pool, "weapon_profile_id", CANNON),
            (pool, "shooting_type", "other"), (pool, "selected_weapon_ability_ids", ["extra"]),
            (pool, "target_visible_model_ids", []),
        ):
            with self.subTest(key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                self.verify(saved)
        self.command.assert_not_called()

    def test_requires_every_viewer_event_from_the_saved_cursor_through_the_new_revision(self):
        saved = self.prepare()
        items = self.delta["events"]
        for number in (items[0]["sequence_number"], items[2]["sequence_number"], None, True):
            with self.subTest(number=number), patch.dict(items[1], sequence_number=number), self.assertRaises(SystemExit):
                self.verify(saved)
        with patch.dict(items[1]), self.assertRaises(SystemExit):
            del items[1]["sequence_number"]
            self.verify(saved)
        missing = self.delta["to_revision"] + 1
        with patch.dict(self.delta, to_revision=missing), patch.dict(self.revisions, {A: missing}), self.assertRaises(SystemExit):
            self.verify(saved)
        self.command.assert_not_called()

    def test_requires_exactly_two_automatic_single_option_choices(self):
        saved = self.prepare()
        items = self.delta["events"]
        for index in (2, 5):
            choice, record, auto = (e["payload"] for e in items[index:index + 3])
            for item, key, value in (
                (self.delta, "events", items[:index + 2] + items[index + 3:]),
                (self.delta, "events", items[:index] + [items[index + 1]] + items[index:]),
                (items[index], "event_id", items[1]["event_id"]),
                (choice, "options", choice["options"] * 2),
                (record["request"], "request_id", "unrelated"), (record["result"], "actor_id", B),
                (record["result"], "selected_option_id", "unrelated"),
                (record["result"]["payload"], "target_unit_instance_id", UNITS[A]),
                (auto, "decision_type", "manual"), (auto, "request_id", "other"),
                (auto, "result_id", "other"), (auto, "selected_option_id", "other"),
            ):
                with self.subTest(index=index, key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                    self.verify(saved)
        self.command.assert_not_called()

    def test_automatic_selections_and_roll_must_match_the_accepted_attack(self):
        saved = self.prepare()
        items = self.delta["events"]
        dice, count, offered = (e["payload"] for e in items[-3:])
        trigger = offered["payload"]["stratagem_context"]["trigger_payload"]
        for item, key, value in (
            (self.delta, "events", items[:5] + items[2:5] + items[8:]),
            (self.delta, "events", items[:8] + items[9:10] + items[8:9] + items[10:]),
            (dice["spec"], "actor_id", B), (count, "characteristic", "damage"),
            (count["roll_state"]["original_result"], "roll_id", "unrelated"),
            (offered, "decision_type", "select_attack_weapon_group"), (offered, "actor_id", B),
            (trigger, "roll_id", "other"), (trigger, "ranged_attack_count_scope_id", "other"),
            (trigger["dice_roll_state"], "current_values", [4]),
        ):
            with self.subTest(key=key), patch.dict(item, {key: value}), self.assertRaises(SystemExit):
                self.verify(saved)
        # Keep the request, recorded option and result consistent with each other.
        # They still have to refer to this declaration's sequence and physical pool.
        for field in ("sequence_id", "weapon_instance_id"):
            changed = deepcopy(items)
            choice, record = (e["payload"] for e in changed[5:7])
            selection = choice["options"][0]["payload"]
            if field == "sequence_id":
                selection[field] = choice["payload"][field] = "unrelated"
            else:
                selection["gathered_group"]["contributions"][0][field] = "short"
            record["request"] = deepcopy(choice)
            record["result"]["payload"] = deepcopy(selection)
            with self.subTest(field=field), patch.dict(self.delta, events=changed), self.assertRaises(SystemExit):
                self.verify(saved)
        self.command.assert_not_called()


if __name__ == "__main__":
    unittest.main()
