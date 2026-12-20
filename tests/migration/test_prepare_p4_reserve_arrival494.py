"""Synthetic reserve arrival histories. No server, game or credentials."""

import importlib.util
import json
import runpy
import unittest
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
from urllib.parse import urlencode

spec = importlib.util.spec_from_file_location("prepare_p4_reserve_arrival494",
                                             Path(__file__).with_name("prepare_p4_reserve_arrival494.py"))
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
dual = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("test_prepare_p4_reserve_method494.py"))))
A, B, UNIT, MEMBERS = dual.A, dual.B, dual.UNIT, dual.MEMBERS
SCOUTS, DEEP_UNIT = "army-alpha:scout-redeploy-unit", "army-alpha:deep-strike-unit"


def fixture(viewer, kind, *, squad=False):
    _, offered, _ = dual.fixture(viewer, squad=squad)
    turn = dict(dual.TURN, game_id=offered["game_id"])
    members = dual.SQUAD_MEMBERS if squad else MEMBERS
    positions = [(2, 56), (4, 56), (6, 56)]
    if squad:
        positions.extend([(2, 58), (4, 58)])
    view = deepcopy(offered)
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    owner = dict(player_id=A, army_id="army-alpha", unit_instance_id=UNIT)
    models, transitions = [], []
    for key, (x, y) in zip(members, positions, strict=True):
        pose = dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
        models.append(dict(owner, model_instance_id=key, pose=pose))
        transitions.append(dict(model_instance_id=key, pose=deepcopy(pose), placement_kind=kind,
                                source_phase="movement", source_step="move_units", source_rule_id=kind,
                                source_event_id=None))
        placed = dict(position=dict(x_inches=float(x), y_inches=float(y), z_inches=0.0), facing_degrees=0.0)
        rows[key].update(state="placed", pose=placed)
    # Keep the projection, submitted rows and transitions in different orders.
    view["battlefield_view"]["authoritative"]["models_by_id"] = dict(reversed(list(rows.items())))
    request = offered["pending_decision"]
    key, result_id = request["request_id"], viewer + "-placed"
    attempt = dict(owner, model_placements=models)
    payload = dict(proposal_request_id=key, unit_instance_id=UNIT, placement_kind=kind,
                   proposal_kind="strategic_reserves_placement", attempted_placement=attempt)
    result = dict(request_id=key, result_id=result_id, actor_id=A, selected_option_id=dual.SUBMIT,
                  decision_type=dual.PLACEMENT, payload=payload)
    recorded = dict(record_id=viewer + "-record", request=check.ow.decision(request), result=result)
    component = dict(owner, model_placements=deepcopy(models[::-1]))
    group = dict(rules_unit_instance_id=UNIT, component_unit_placements=[component])
    batch = dict(placements=transitions[1:] + transitions[:1], removals=[], displacements=[])
    arrived = dict(turn, player_id=A, step="move_units", unit_instance_id=UNIT, component_unit_instance_ids=[UNIT],
                   movement_phase_action="set_up", placement_kind=kind, phase_body_status="reinforcement_unit_arrived",
                   request_id=key, result_id=result_id, large_model_exception_used=False, post_arrival_restrictions=[],
                   rules_unit_placement=group, transition_batch=batch)
    options = []
    for unit, location, count in ((SCOUTS, "battlefield", 5), (DEEP_UNIT, "strategic_reserves", 3)):
        choice = dict(unit_instance_id=unit, unit_location=location, component_unit_instance_ids=[unit],
                      model_instance_ids=[f"{unit}:{i}" for i in range(count)])
        options.append(dict(option_id=unit, label=unit, payload=choice))
    turn["source_rule_id"] = "gw-11e-core-rules:movement-phase:move-units-step"
    next_request = dict(request_id=viewer + "-next", actor_id=A, decision_type="select_movement_unit",
                        schema_version=dual.REQUEST, payload=turn, is_parameterized=False, options=options)
    view.update(pending_decision=next_request, pending_proposal=None, projection_state_hash="c" * 64)
    bodies = [("decision_recorded", recorded), ("reinforcement_unit_arrived", arrived),
              ("decision_requested", check.ow.decision(next_request))]
    baseline = dual.REVISIONS[viewer] + 4
    events = [dict(sequence_number=baseline + i, event_type=name, event_id=f"{viewer}-arrival-{i}",
                   payload=deepcopy(body)) for i, (name, body) in enumerate(bodies, 1)]
    return offered, view, events


class ArrivalTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(check.os, "environ", {}))
        self.enterContext(patch.object(check.http.client, "HTTPConnection", side_effect=AssertionError("unexpected HTTP")))
        self.command = self.enterContext(patch.object(check.ow, "command", side_effect=AssertionError("unexpected command")))
        self.projections = self.enterContext(patch.object(check.core, "projection", side_effect=self.projection))
        self.reads = self.enterContext(patch.object(check.core, "request", side_effect=self.read))
        self.changes = {}
        self.start(check.DEEP)

    def start(self, arrival):
        self.arrival = arrival
        squad = arrival == check.SQUAD
        self.game = dual.SQUAD_GAME if squad else dual.GAME
        self.session = "session-" + self.game
        check.os.environ.clear()
        check.os.environ[arrival.variable] = self.session
        self.views = {v: fixture(v, arrival.kind, squad=squad) for v in (A, B)}
        self.preparing = True
        baseline = {v: check.method.snapshot(self.session, v, fixture=arrival.fixture)[0] for v in (A, B)}
        prior = dict(session_id=self.session, version=check.ow.VERSION, build=check.ow.BUILD, baseline=baseline)
        with patch.object(check.method, "prepare", return_value=prior) as setup:
            self.saved = json.loads(json.dumps(check.prepare(arrival)))
        setup.assert_called_once_with(arrival.fixture)
        self.preparing = False
        self.reads.reset_mock()
        self.projections.reset_mock()
        _, self.view, self.events = self.views[B]
        self.record, self.arrived, self.asked = (e["payload"] for e in self.events)

    def projection(self, session, viewer):
        self.assertEqual(session, self.session)
        offered, after, events = self.views[viewer]
        revision = dual.REVISIONS[viewer] + 4
        return (revision, offered) if self.preparing else (revision + len(events), after)

    def read(self, viewer, path):
        revision, view = self.projection(self.session, viewer)
        meta = dual.metadata(viewer, revision, view, game=self.game)
        if path == f"/sessions/{self.session}":
            return meta
        self.assertFalse(self.preparing)
        original = dual.REVISIONS[viewer] + 4
        cursor = f"{viewer}-{original}"
        self.assertEqual(path, f"/sessions/{self.session}/events?" + urlencode(dict(cursor=cursor, limit=4)))
        page = dict(schema_version="event-delta-v6-viewer-identities", session_id=self.session, game_id=self.game,
                    visibility_role="player", supplied_cursor=cursor, next_cursor=meta["event_cursor"],
                    from_revision=original, to_revision=revision, projection_state_hash=view["projection_state_hash"],
                    has_more=False, resync_required=False, resync_reason=None, command_id=None, events=self.views[viewer][2])
        if viewer == B:
            page.update(self.changes)
        return page

    def reject(self, mutations):
        for target, change in mutations:
            with self.subTest(change=change), patch.dict(target, change), self.assertRaises(SystemExit):
                check.verify(self.saved, self.arrival)

    def test_each_method_reads_both_views_from_distinct_cursors_without_commands(self):
        for arrival in (check.DEEP, check.EDGE, check.SQUAD):
            with self.subTest(mode=arrival.prefix):
                self.start(arrival)
                check.verify(self.saved, arrival)
                self.assertEqual([r.args[0] for r in self.reads.call_args_list], [A, A, B, B])
                self.assertEqual([r.args[1] for r in self.projections.call_args_list], [A, B])
                for private in ("private_rng_seed", "model_instance_ids", "proposal_request", "options", "models_by_id"):
                    self.assertNotIn(private, json.dumps(self.saved))
        self.command.assert_not_called()

    def test_wrong_mode_session_viewer_or_build_fail_before_reads(self):
        a, b = (self.saved["baseline"][v] for v in (A, B))
        self.reject([(self.saved, dict(placement_kind="strategic_reserves")), (self.saved, dict(version="49.3.0")),
                     (self.saved, dict(build="other")), (self.saved, dict(session_id="session-dual494-" + "e" * 32)),
                     (self.saved, dict(baseline={A: b, B: a})), (self.saved, dict(baseline={A: a})),
                     (self.saved, dict(unexpected=True)), (b, dict(revision=True)), (b, dict(cursor=" ")),
                     (b, dict(decision="invalid")), (b, dict(unchanged="invalid"))])
        with self.assertRaises(SystemExit):
            check.verify(self.saved, check.EDGE)
        self.reads.assert_not_called()
        self.projections.assert_not_called()

    def test_squad_and_dual_edge_receipts_cannot_be_exchanged(self):
        self.assertEqual(check.SQUAD.variable, "WH_P4SQUAD494_DISPOSABLE_SESSION")
        self.assertEqual(check.SQUAD.kind, "strategic_reserves")
        for actual, other in ((check.SQUAD, check.EDGE), (check.EDGE, check.SQUAD)):
            self.start(actual)
            with self.assertRaises(SystemExit):
                check.verify(self.saved, other)
            with patch.dict(check.os.environ, {actual.variable: "other"}), self.assertRaises(SystemExit):
                check.verify(self.saved, actual)
            self.reads.assert_not_called()
            self.projections.assert_not_called()

    def test_squad_binds_every_model_to_its_reviewed_point_and_method(self):
        self.start(check.SQUAD)
        check.verify(self.saved, self.arrival)
        rows = self.view["battlefield_view"]["authoritative"]["models_by_id"]
        self.assertEqual(sum(row["state"] == "placed" for row in rows.values()), 10)
        self.assertEqual(sum(row["state"] == "reserves" for row in rows.values()), 6)
        payload = self.record["result"]["payload"]
        attempt = payload["attempted_placement"]
        component = self.arrived["rules_unit_placement"]["component_unit_placements"][0]
        batch = self.arrived["transition_batch"]
        members = dual.SQUAD_MEMBERS
        models = attempt["model_placements"]
        self.reject([(payload, dict(placement_kind="deep_strike")), (self.arrived, dict(placement_kind="deep_strike")),
                     (attempt, dict(model_placements=models[:3] + models[3:][::-1])),
                     (component, dict(model_placements=component["model_placements"][1:])),
                     (batch, dict(placements=batch["placements"][:-1])),
                     (rows[members[-2]]["pose"]["position"], dict(y_inches=56)),
                     (rows[members[-1]]["pose"], dict(facing_degrees=45)),
                     (rows[members[-1]], dict(state="reserves", pose=None))])
        for group in (models, component["model_placements"], batch["placements"]):
            fourth, fifth = (next(m for m in group if m["model_instance_id"] == key) for key in members[-2:])
            self.reject([(fourth["pose"]["position"], dict(y=56)), (fifth["pose"]["facing"], dict(degrees=45)),
                         (fifth, dict(model_instance_id=members[0]))])

    def test_squad_keeps_eleven_other_models_balances_and_next_choice_unchanged(self):
        self.start(check.SQUAD)
        rows = self.view["battlefield_view"]["authoritative"]["models_by_id"]
        others = [row for row in rows.values() if row["unit_instance_id"] != UNIT]
        self.assertEqual(len(others), 11)
        self.reject([(row, dict(state="destroyed")) for row in others])
        self.reject([(self.view["public_command_point_ledgers"][0], dict(command_points=7)),
                     (self.view["public_victory_point_ledgers"][1], dict(victory_points=3)),
                     (self.view["pending_decision"], dict(options=[])),
                     (self.asked, dict(request_id="other")), (self.changes, dict(has_more=True)),
                     (self.changes, dict(events=self.events[:-1]))])
        self.events.append(dict(self.events[0], event_id="next", sequence_number=self.events[-1]["sequence_number"] + 1))
        with self.assertRaises(SystemExit):
            check.verify(self.saved, self.arrival)
        self.command.assert_not_called()

    def test_no_later_actions_or_incomplete_history(self):
        self.events.append(dict(self.events[0], event_id="another", sequence_number=self.events[-1]["sequence_number"] + 1))
        with self.assertRaises(SystemExit):
            check.verify(self.saved, self.arrival)
        self.events.pop()
        a = self.saved["baseline"][A]
        self.reject([(self.events[0], dict(sequence_number=3)), (self.events[1], dict(event_id=self.events[0]["event_id"])),
                     (self.events[1], dict(event_type="reinforcement_placement_invalid")),
                     (self.events[2], dict(event_type="decision_recorded")), (self.asked, dict(request_id=A + "-next"))])
        for change in (dict(events=self.events[1:]), dict(has_more=True), dict(resync_required=True),
                       dict(resync_reason="expired"), dict(visibility_role="administrator"), dict(command_id="other"),
                       dict(supplied_cursor=a["cursor"]), dict(next_cursor=a["cursor"]), dict(from_revision=a["revision"]),
                       dict(to_revision=a["revision"]), dict(projection_state_hash="e" * 64), dict(game_id="other")):
            with self.subTest(change=change), patch.dict(self.changes, change), self.assertRaises(SystemExit):
                check.verify(self.saved, self.arrival)

    def test_wrong_result_proposal_method_unit_or_arrival_link(self):
        result = self.record["result"]
        payload = result["payload"]
        event = self.arrived
        group = event["rules_unit_placement"]
        self.reject([(self.record["request"], dict(request_id=A + "-place")), (result, dict(actor_id=B)),
                     (result, dict(request_id=A + "-place")), (result, dict(selected_option_id="other")),
                     (payload, dict(proposal_kind="deep_strike_placement")), (payload, dict(unit_instance_id=DEEP_UNIT)),
                     (payload, dict(placement_kind="strategic_reserves")), (payload, dict(proposal_request_id="other")),
                     (payload, dict(large_model_exceptions=[])), (payload["attempted_placement"], dict(army_id="army-beta")),
                     (event, dict(unit_instance_id=DEEP_UNIT)), (event, dict(result_id=A + "-placed")),
                     (event, dict(request_id=A + "-place")), (event, dict(placement_kind="strategic_reserves")),
                     (event, dict(large_model_exception_used=True)), (event, dict(component_unit_instance_ids=[SCOUTS])),
                     (group, dict(rules_unit_instance_id=DEEP_UNIT)), (group["component_unit_placements"][0], dict(player_id=B)),
                     (event, dict(ingress_placement_restrictions=dict(placement_kind=self.arrival.kind)))])

    def test_poses_bound_by_id_at_each_stage(self):
        attempt = self.record["result"]["payload"]["attempted_placement"]
        component = self.arrived["rules_unit_placement"]["component_unit_placements"][0]
        batch = self.arrived["transition_batch"]
        self.reject([(attempt, dict(model_placements=attempt["model_placements"][::-1]))])
        for models in (attempt["model_placements"], component["model_placements"], batch["placements"]):
            first, second, _ = models
            self.reject([(first, dict(model_instance_id=second["model_instance_id"])),
                         (first["pose"]["position"], dict(z=False)), (first["pose"]["facing"], dict(degrees=15))])
            left, right = first["pose"], second["pose"]
            with patch.dict(first, pose=right), patch.dict(second, pose=left), self.assertRaises(SystemExit):
                check.verify(self.saved, self.arrival)
        self.reject([(batch, dict(removals=["other"])), (batch["placements"][0], dict(placement_kind="strategic_reserves"))])

    def test_projection_models_points_and_options(self):
        rows = self.view["battlefield_view"]["authoritative"]["models_by_id"]
        request = self.view["pending_decision"]
        first, second = request["options"]
        self.reject([(self.view, dict(viewer_player_id=A)), (self.view, dict(battle_round=3)),
                     (self.view, dict(active_player_id=B)), (self.view, dict(pending_proposal={})),
                     (request, dict(actor_id=B)), (request, dict(is_parameterized=True)), (request, dict(options=[first])),
                     (second, dict(option_id=UNIT)), (second["payload"], dict(model_instance_ids=MEMBERS)),
                     (first["payload"], dict(unit_location="strategic_reserves")),
                     (rows[MEMBERS[0]], dict(owner_player_id=B)), (rows[MEMBERS[1]], dict(state="reserves")),
                     (rows[MEMBERS[2]]["pose"], dict(facing_degrees=False)),
                     (rows[SCOUTS + ":1"]["pose"], dict(facing_degrees=30)),
                     (rows[DEEP_UNIT + ":2"]["state_context"], dict(reserve_kind="strategic_reserves")),
                     (rows["army-beta:deep-strike-unit:1"], dict(state="destroyed")),
                     (self.view["public_command_point_ledgers"][0], dict(command_points=4)),
                     (self.view["public_victory_point_ledgers"][1], dict(victory_points=2))])
        left, right = (rows[key] for key in MEMBERS[:2])
        left["pose"], right["pose"] = right["pose"], left["pose"]
        with self.assertRaises(SystemExit):
            check.verify(self.saved, self.arrival)

    def check_disagreement(self):
        self.preparing = True
        self.saved["baseline"][B] = check.method.snapshot(self.session, B, fixture=self.arrival.fixture)[0]
        self.preparing = False
        with self.assertRaisesRegex(SystemExit, "players disagree"):
            check.verify(self.saved, self.arrival)

    def test_both_views_must_agree_even_if_each_ledger_is_unchanged(self):
        offered, view, _ = self.views[B]
        for snapshot in (offered, view):
            snapshot["public_command_point_ledgers"][0]["command_points"] = 2
        self.check_disagreement()

    def test_both_views_must_agree_even_if_each_scout_is_unchanged(self):
        offered, view, _ = self.views[B]
        for snapshot in (offered, view):
            rows = snapshot["battlefield_view"]["authoritative"]["models_by_id"]
            rows[SCOUTS + ":1"]["pose"]["position"]["x_inches"] = 3
        self.check_disagreement()


class CommandLineTests(unittest.TestCase):
    def test_exclusive_receipts_are_per_method(self):
        tokens = {var: f"fake-{actor}" for actor, var in check.core.TOKENS.items()}
        path = check.core.LOCAL / ("p4deep494-" + "a" * 32 + ".json")
        with patch.object(check.os, "environ", tokens), patch.object(check, "prepare") as setup:
            edge = path.with_name("p4edge494-" + "a" * 32 + ".json")
            for args in (["--prepare", str(path)], ["--prepare", str(path), "--edge"],
                         ["--squad", "--prepare", str(edge)], ["--squad", "--submit-test", str(path)],
                         ["--deep", "--edge", "--prepare", str(path)], ["--prepare", path.name, "--deep"],
                         ["--prepare", str(path.parent.parent / path.name), "--deep"], ["--submit-test", str(path), "--deep"]):
                with self.subTest(args=args), self.assertRaises(SystemExit):
                    check.main(args)
            for flag, prefix in (("--deep", "p4deep494-"), ("--edge", "p4edge494-"), ("--squad", "p4squad494-")):
                valid = path.with_name(prefix + "b" * 32 + ".json")
                with patch.object(Path, "open", side_effect=FileExistsError) as opening, self.assertRaises(FileExistsError):
                    check.main([flag, "--prepare", str(valid)])
                opening.assert_called_once_with("x", encoding="utf-8")
            setup.assert_not_called()

    def test_verify_reads_only_player_credentials_and_uses_matching_method(self):
        tokens = {check.core.TOKENS[v]: f"fake-{v}" for v in (A, B)}
        with (patch.object(check.os, "environ", tokens), patch.object(check, "verify") as verify,
              patch.object(Path, "is_file", return_value=True), patch.object(Path, "read_bytes", return_value=b"{}"),
              patch.object(Path, "stat", return_value=SimpleNamespace(st_size=2)), patch("builtins.print")):
            for mode, flag in ((check.EDGE, "--edge"), (check.SQUAD, "--squad")):
                path = check.core.LOCAL / (mode.prefix + "f" * 32 + ".json")
                check.main(["--verify", str(path), flag])
                verify.assert_called_once_with({}, mode)
                verify.reset_mock()


if __name__ == "__main__":
    unittest.main()
