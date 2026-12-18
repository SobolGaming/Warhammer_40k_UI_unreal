"""Offline controls for one two-weapon declaration and the pending group choice."""

import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import call, patch

here = Path(__file__).parent
game = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_multi.py")))
prior = SimpleNamespace(**runpy.run_path(str(here / "test_prepare_p5_declaration.py")))
A, B, GAME, UNITS, MODELS = prior.A, prior.B, prior.GAME, prior.UNITS, prior.MODELS
ICHOR = "000002642:ichor-cannon:standard"
GROUP = "select_attack_weapon_group"


def decision(request):
    return deepcopy({key: request[key] for key in ("request_id", "actor_id", "decision_type", "payload", "options")})


def pending(viewer):
    view = prior.pending(viewer)
    proposal = view["pending_proposal"]
    weapon = proposal["available_weapons"][0]
    weapon.update(weapon_instance_id="first", weapon_profile_id=ICHOR, wargear_id="000002642:ichor-cannon",
                  weapon_profile={"profile_id": ICHOR})
    # Candidate order is deliberately different from the physical inventory.
    proposal["target_candidates"][1] = dict(deepcopy(proposal["target_candidates"][0]),
                                           weapon_instance_id="first", weapon_profile_id=ICHOR)
    proposal["ruleset_descriptor_hash"] = "9" * 64
    for candidate in proposal["target_candidates"]:
        candidate["weapon_ability_selection_context"] = {
            "weapon_instance_id": candidate["weapon_instance_id"], "source_request_id": proposal["request_id"],
            "target_profiles": [{"target_unit_instance_id": UNITS[B], "weapon_profile": {"profile_id": candidate["weapon_profile_id"]}}]}
        candidate["line_of_sight_witness"] = {
            "observer_model_id": MODELS[A], "unit_visible": True, "visible_model_ids": [MODELS[B]],
            "target_model_ids": [MODELS[B]], "los_cache_key": proposal["visibility_cache_key"],
            "ruleset_descriptor_hash": proposal["ruleset_descriptor_hash"]}
    view["pending_decision"]["payload"]["proposal_request"] = deepcopy(proposal)
    return view


def history(viewer):
    before = pending(viewer)
    request = before["pending_decision"]
    proposal = before["pending_proposal"]
    record, accepted = [event["payload"] for event in prior.events()["events"][:2]]
    record["request"] = decision(request)
    submitted = record["result"]["payload"]
    record["result"].update(request_id=request["request_id"], result_id="submitted-" + viewer)
    submitted.update(prior.source(viewer), proposal_request_id=request["request_id"],
                     visibility_cache_key=proposal["visibility_cache_key"])
    skull, = submitted["declarations"]
    ichor = dict(deepcopy(skull), weapon_instance_id="first", weapon_profile_id=ICHOR, wargear_id="000002642:ichor-cannon")
    submitted["declarations"] = [ichor, skull]
    accepted.update(request_id=request["request_id"], proposal_request_id=request["request_id"],
                    result_id=record["result"]["result_id"], visibility_cache_key=proposal["visibility_cache_key"])
    pools = accepted["attack_pools"]
    pools.insert(0, {**deepcopy(pools[0]), **deepcopy(ichor), "weapon_profile": {"profile_id": ICHOR}})
    target = prior.automatic_choice("select_resolve_target_unit", "resolve-target:" + UNITS[B])
    # The first issued group belongs to the second accepted pool.
    options = []
    for index in (1, 0):
        pool = pools[index]
        group_id = "attack-group:" + ("a" if index else "b") * 16
        contribution = {k: pool[k] for k in ("weapon_instance_id", "attacker_model_instance_id", "weapon_profile_id",
                        "wargear_id", "target_unit_instance_id", "attacks", "firing_deck_source_unit_instance_id",
                        "firing_deck_source_model_instance_id")}
        group = {"group_id": group_id, "pool_indices": [index], "target_unit_instance_id": UNITS[B],
                 "total_attacks": 0, "contributions": [{**contribution, "pool_index": index}]}
        choice = prior.automatic_choice(GROUP, group_id, group)[0]["payload"]
        options.append({**choice["options"][0], "label": group_id})
    choice["options"] = options
    choice["payload"]["group_ids"] = [o["option_id"] for o in options]
    choice.update(request_id="groups-" + viewer, is_parameterized=False,
                  schema_version="decision-request-view-v6-viewer-identities")
    events = [{"event_type": "decision_recorded", "payload": record},
              {"event_type": "shooting_declaration_accepted", "payload": accepted}, *target,
              {"event_type": "decision_requested", "payload": decision(choice)}]
    revision = prior.REVISIONS[viewer]
    for i, event in enumerate(events, 1):
        event.update(sequence_number=revision + i, event_id=f"{viewer}-{i}")
    original = {"revision": revision, "request": request["request_id"],
                "expected": game.digest(submitted), "decision": game.digest(record["request"])}
    return events, original, choice


class MultipleWeaponChecks(unittest.TestCase):
    def setUp(self):
        self.events, self.original, self.request = history(A)
        self.record, self.accepted, self.target, self.selected, self.auto, self.asked = (
            e["payload"] for e in self.events)
        self.pools = self.accepted["attack_pools"]

    def check(self):
        game.check_events(self.events, GAME, self.original, self.request)

    def reject(self, cases, *, sync_group=False):
        for item, key, value in cases:
            with self.subTest(key=key, value=value), patch.dict(item, {key: value}):
                # Keep the next projection and event in agreement while testing the joins.
                offered = decision(self.request) if sync_group else self.asked
                with patch.dict(self.events[-1], payload=offered), self.assertRaises(SystemExit):
                    self.check()

    def test_both_histories_allow_group_order_to_differ_from_declaration_order(self):
        self.check()
        events, original, request = history(B)
        game.check_events(events, GAME, original, request)
        with self.assertRaises(SystemExit):
            game.check_events(events, GAME, self.original, request)

    def test_loadout_keeps_the_skullhurler_and_changes_only_the_shooter(self):
        skull = {"model_profile_id": "000002642:khorne-lord-of-skulls", "option_id": "000002642:skullhurler:option-2",
                 "wargear_ids": ["000002642:skullhurler"]}
        unit = {"datasheet_id": "000002642", "unit_selection_id": "khorne-lord-of-skulls", "wargear_selections": [skull]}
        armies = [{"player_id": player, "unit_selections": [deepcopy(unit)]} for player in (A, B)]
        config = {"config": {"army_muster_requests": armies}}
        game.add_ichor(config)
        self.assertEqual(armies[1]["unit_selections"], [unit])
        ichor, retained = armies[0]["unit_selections"][0]["wargear_selections"]
        self.assertEqual(retained, skull)
        self.assertEqual(ichor["option_id"], "000002642:gorestorm-cannon-ichor-cannon:option-1")
        self.assertEqual(ichor["bearer_assignments"], [
            {"wargear_id": "000002642:ichor-cannon", "model_ordinal": 1, "selection_count": 1}])

    def test_setup_stops_before_declaration_and_verification_only_reads_both_histories(self):
        setup = self.enterContext(patch.object(game.rect, "prepare", return_value=prior.SESSION))
        command = self.enterContext(patch.object(game.core, "command"))
        read = self.enterContext(patch.object(game.core, "projection"))
        get = self.enterContext(patch.object(game.core, "request"))
        shots = [(prior.REVISIONS[v], pending(v)) for v in (A, B)]
        read.side_effect = [(44, prior.shooting(A)), (47, prior.window(A, False)), (50, prior.normal()), *shots]
        get.side_effect = [prior.metadata(view, revision) for revision, view in shots]
        saved = game.prepare()
        setup.assert_called_once_with(prefix="p5decl-", equipment=game.add_ichor)
        self.assertEqual(command.call_args_list, [
            call(prior.SESSION, A, revision, {"submission_kind": "finite_option", "option_id": option}, request)
            for revision, option, request in ((44, UNITS[A], "shooter-" + A), (47, prior.DECLINE, "before-" + A),
                                              (50, "normal", "normal"))])
        command.reset_mock()
        reads, replies = [], []
        for viewer in (A, B):
            events, original, choice = history(viewer)
            self.assertEqual({k: saved["baseline"][viewer][k] for k in original}, original)
            revision = original["revision"] + len(events)
            view = prior.shooting(viewer)
            view.update(pending_decision=choice, projection_state_hash=("3" if viewer == A else "4") * 64)
            delta = prior.events()
            delta.update(from_revision=original["revision"], to_revision=revision, supplied_cursor="cursor-" + viewer,
                         events=events, projection_state_hash=view["projection_state_hash"])
            reads.append((revision, view))
            replies.extend([prior.metadata(view, revision), delta])
        read.side_effect, get.side_effect = reads, replies
        game.verify(saved)
        replies[-1]["supplied_cursor"] = "cursor-" + A
        read.side_effect, get.side_effect = reads, replies
        with self.assertRaises(SystemExit):
            game.verify(saved)
        command.assert_not_called()

    def test_record_must_match_the_saved_request_and_the_ordered_submission(self):
        request, result = self.record["request"], self.record["result"]
        submitted = result["payload"]
        rows = submitted["declarations"]
        self.reject(((self.original, "request", "other"), (self.original, "decision", "changed"),
                     (request["payload"]["proposal_request"], "visibility_cache_key", "stale"),
                     (result, "actor_id", B), (result, "selected_option_id", "other"),
                     (submitted, "source_decision_result_id", "other"), (submitted, "declarations", rows[::-1]),
                     (submitted, "declarations", [rows[0], rows[0]]), (submitted, "declarations", rows[:1])))

    def test_acceptance_must_belong_to_this_shooter_and_result(self):
        self.reject((self.accepted, key, value) for key, value in (
            ("request_id", "old"), ("proposal_request_id", "other"), ("result_id", "wrong"),
            ("unit_instance_id", UNITS[B]), ("visibility_cache_key", "other"), ("phase", "fight"),
            ("phase_body_status", "other"), ("weapons_without_attacks", [{}])))

    def test_exactly_two_distinct_ordered_physical_pools(self):
        first, second = self.pools
        self.reject((self.accepted, "attack_pools", rows) for rows in (
            [first], [second, first], [first, first], [first, second, second]))
        for pool in self.pools:
            self.reject(((pool, "weapon_instance_id", "other"), (pool, "attacker_model_instance_id", MODELS[B]),
                         (pool, "target_unit_instance_id", UNITS[A]), (pool, "wargear_id", "wrong"),
                         (pool, "shooting_type", "snap"), (pool, "selected_weapon_ability_ids", ["extra"]),
                         (pool["weapon_profile"], "profile_id", "other"), (pool, "target_visible_model_ids", []),
                         (pool, "target_in_range_model_ids", []), (pool, "attacks", 1), (pool, "attacks", False)))

    def test_only_the_single_target_choice_is_automatic(self):
        result = self.selected["result"]
        self.reject(((self.target, "options", self.target["options"] * 2), (self.selected["request"], "request_id", "old"),
                     (result, "actor_id", B), (result, "selected_option_id", "other"),
                     (result["payload"], "target_unit_instance_id", UNITS[A]), (self.auto, "decision_type", GROUP),
                     (self.auto, "selected_option_id", "other"), (self.auto, "request_id", "wrong"),
                     (self.auto, "result_id", self.record["result"]["result_id"])))
        for key, value in (("attacking_unit_instance_id", UNITS[B]), ("phase", "fight"), ("game_id", "other"),
                           ("battle_round", True)):
            with self.subTest(key=key), patch.dict(self.target["payload"], {key: value}):
                with patch.dict(self.selected, request=deepcopy(self.target)), self.assertRaises(SystemExit):
                    self.check()

    def test_group_request_must_match_the_new_projection_and_attack_sequence(self):
        self.reject(((self.asked, "request_id", "other"), (self.asked, "options", self.asked["options"][::-1])))
        ctx = self.request["payload"]
        self.reject(((self.request, "actor_id", B), (self.request, "request_id", self.target["request_id"]),
                     (self.request, "decision_type", "use_stratagem"), (ctx, "sequence_id", "old"),
                     (ctx, "attacking_unit_instance_id", UNITS[B]), (ctx, "target_unit_instance_id", UNITS[A]),
                     (ctx, "attacker_player_id", B), (ctx, "phase", "fight"), (ctx, "game_id", "other"),
                     (ctx, "battle_round", True)), sync_group=True)

    def test_group_ids_and_option_bindings_must_be_bijective(self):
        options = self.request["options"]
        first, second = options
        binding = first["payload"]
        self.reject(((self.request, "options", [first]), (self.request, "options", [first, first]),
                     (self.request["payload"], "group_ids", [first["option_id"]] * 2),
                     (first, "option_id", second["option_id"]), (binding, "sequence_id", "other"),
                     (binding, "target_unit_instance_id", UNITS[A]), (binding, "submission_kind", "other"),
                     (binding["gathered_group"], "group_id", second["option_id"])), sync_group=True)

    def test_groups_cannot_reuse_split_or_swap_pool_contributions(self):
        first, second = (o["payload"]["gathered_group"] for o in self.request["options"])
        self.reject(((first, "pool_indices", [0]), (first, "pool_indices", [0, 1]), (first, "total_attacks", 1),
                     (first, "pool_indices", [True]), (first, "total_attacks", False),
                     (first, "target_unit_instance_id", UNITS[A]), (first, "contributions", first["contributions"] * 2),
                     (first, "contributions", second["contributions"])), sync_group=True)
        with patch.dict(first, pool_indices=[0], contributions=deepcopy(second["contributions"])):
            with patch.dict(self.events[-1], payload=decision(self.request)), self.assertRaises(SystemExit):
                self.check()

    def test_each_contribution_keeps_its_pool_identity_and_pending_count(self):
        for option in self.request["options"]:
            contribution, = option["payload"]["gathered_group"]["contributions"]
            self.reject(((contribution, "pool_index", 1 - contribution["pool_index"]),
                         (contribution, "weapon_instance_id", "unrelated"), (contribution, "weapon_profile_id", "other"),
                         (contribution, "wargear_id", "wrong"), (contribution, "attacker_model_instance_id", MODELS[B]),
                         (contribution, "target_unit_instance_id", UNITS[A]), (contribution, "attacks", 2)), sync_group=True)

    def test_no_missing_duplicate_or_additional_events_before_the_group_choice(self):
        self.reject(((self.events[2], "event_id", self.events[0]["event_id"]), (self.events[3], "event_id", ""),
                     (self.events[4], "sequence_number", self.events[3]["sequence_number"]),
                     (self.events[0], "sequence_number", self.original["revision"])))
        for kind in ("decision_recorded", "shooting_declaration_accepted", "attack_sequence_auto_selection_recorded",
                     "dice_rolled", "random_characteristic_rolled", "ranged_attack_counts_gathered"):
            extra = {"event_type": kind, "payload": {}, "event_id": "extra",
                     "sequence_number": self.events[-1]["sequence_number"] + 1}
            with self.subTest(kind=kind), self.assertRaises(SystemExit):
                game.check_events(self.events + [extra], GAME, self.original, self.request)
        with self.assertRaises(SystemExit):
            game.check_events(self.events[:4] + self.events[5:], GAME, self.original, self.request)


if __name__ == "__main__":
    unittest.main()
