"""Offline synthetic player envelopes for the read-only 49.5.0 redeployment checks."""

import io
import json
import os
import runpy
import tempfile
import unittest
from contextlib import redirect_stdout
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

probe = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("verify_p4_redeploy495.py"))))
A, B = PLAYERS = probe.PLAYERS
GAME = "unreal-live-" + "0123abcd" * 4
SESSION = "session-" + GAME
RULES, SOURCE = "0" * 64, "1" * 64
UNITS = {unit: [f"{unit}:{profile}:{i:03d}" for i in range(1, count + 1)] for unit, profile, count in (
    (probe.SCOUT[A], "core-intercessor-like", 5), (probe.SCOUT[B], "core-intercessor-like", 5),
    (probe.DEEP, "core-deep-strike-model", 3), (probe.VEHICLE, "core-vehicle-monster", 1))}
BASE = {A: 50, B: 39}


def models(deep_first):
    first = [(2, 50), (2, 51.8), (2, 53.6), (3.8, 50), (3.8, 51.8)]
    last = [(2, 44), (2, 45.8), (2, 47.6), (3.8, 44), (3.8, 45.8)]
    places = {probe.SCOUT[A]: last if deep_first else first, probe.DEEP: first if deep_first else last,
              probe.SCOUT[B]: [(3, 3), (3, 4.8), (3, 6.6), (4.8, 3), (4.8, 4.8)], probe.VEHICLE: [(0, 0)]}
    rows = {}
    for unit, members in UNITS.items():
        owner = B if unit == probe.SCOUT[B] else A
        reserve = unit == probe.VEHICLE
        for key, (x, y) in zip(members, places[unit]):
            pose = dict(position=dict(x_inches=x, y_inches=y, z_inches=0), facing_degrees=180 if owner == B else 0)
            rows[key] = dict(entity_kind="model", owner_player_id=owner, unit_instance_id=unit,
                             rules_unit_instance_id=unit, model_instance_id=key, pose=None if reserve else pose,
                             state="reserves" if reserve else "placed", state_context=dict(
                             transport_unit_instance_id=None, reserve_kind="strategic_reserves" if reserve else None))
    return rows


def request(viewer, index):
    actor = (A, B, A)[index]
    unit = probe.SCOUT[actor]
    scout = index == 2
    step = "resolve_prebattle_actions" if scout else "redeploy_units"
    kind = "select_prebattle_action" if scout else "select_redeploy_unit"
    key = "view-request-" + f"{BASE[viewer] + index:064x}"
    detail = dict(game_id=GAME, player_id=actor, setup_step=step, ruleset_descriptor_hash=RULES)
    end = "complete_prebattle_actions" if scout else "complete_redeploys"
    move = "scout_move" if scout else "redeploy"
    data = dict(detail, **probe.MISSION, submission_kind=kind, action_kind=move, unit_instance_id=unit,
                component_unit_instance_ids=[unit], is_attached_rules_unit=False, model_instance_ids=UNITS[unit][:],
                deployment_zone_ids=[probe.LAYOUT + ("-defender" if actor == B else "-attacker")],
                scout_distance_inches=6.0, proposal_kind="scout_move" if scout else "redeploy_placement",
                source_rule_id="core_rules:scouts" if scout else "core_rules:redeploy",
                scout_ability_instances=[dict(model_instance_id=m, distance_inches=6.0, source_id=probe.ABILITY)
                                         for m in UNITS[unit]])
    options = [dict(option_id=end, payload=dict(detail, submission_kind=kind, action_kind=end),
                    label="Complete Pre-battle Actions" if scout else "Complete Redeploys"),
               dict(option_id=f"{move}:{unit}", payload=data,
                    label="Scout Move " + unit + " (6 inches)" if scout else "Redeploy " + unit)]
    return dict(actor_id=actor, decision_type=kind, request_id=key, payload=detail, options=options)


def replies(viewer, count, deep_first=False):
    events = []

    def add(kind, payload):
        n = BASE[viewer] + len(events) + 1
        events.append(dict(sequence_number=n, event_id=f"view-event-{n:064x}", event_type=kind, payload=payload))

    for i, actor in enumerate(PLAYERS[:count]):
        issued = request(viewer, i)
        selected = issued["options"][0]
        result = dict(actor_id=actor, request_id=issued["request_id"], decision_type="select_redeploy_unit",
                      result_id=f"view-result-{BASE[viewer] + i:064x}", selected_option_id="complete_redeploys",
                      payload=deepcopy(selected["payload"]))
        add("decision_recorded", dict(request=issued, result=result, record_id=f"view-record-{BASE[viewer] + i:064x}"))
        add("prebattle_redeploys_completed", dict(game_id=GAME, setup_step="redeploy_units", player_id=actor))
        if i:
            for before, after in (("redeploy_units", "determine_first_turn"),
                                  ("determine_first_turn", "resolve_prebattle_actions")):
                add("setup_step_completed", dict(game_id=GAME, step=before, next_setup_step=after,
                    stage="setup", battle_round=0, active_player_id=None, battle_phase=None))
        add("decision_requested", request(viewer, i + 1))
    issued = request(viewer, count)
    ids = [o["option_id"] for o in issued["options"]]
    ui = dict(interaction_kind="finite_option_list" if count == 2 else "entity_selection", submission_kind="finite",
              proposal_kind=None, selected_entity_ids=[], constraints=dict(candidate_option_ids=ids))
    pending = dict(issued, schema_version="decision-request-view-v6-viewer-identities", is_parameterized=False,
                   interaction=ui)
    refs = [dict(reference_kind="decision_option", reference_id=key) for key in ids] if count < 2 else []
    board = dict(request_id=issued["request_id"], selected_or_acting_entity_ids=[], legal_candidate_refs=refs)
    revision = BASE[viewer] + len(events)
    common = dict(game_id=GAME, session_id=SESSION, session_revision=revision, event_cursor=f"{revision:064d}",
                  projection_state_hash=f"{revision:064x}")
    status = dict(stage="setup", status_kind="waiting_for_decision", pending_request_id=issued["request_id"],
                  actor_id=issued["actor_id"], decision_type=issued["decision_type"], message=None, payload=None)
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    meta = dict(common, **probe.CATALOG, schema_version="session-metadata-v47-contract", visibility=scope,
                server_contract_version="49.5.0", engine_build_id=probe.BUILD, source_hash=SOURCE,
                ruleset_descriptor_hash=RULES, session_state="active", terminal_reason=None, lifecycle_status=status)
    view = dict(game_id=GAME, projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer,
                projection_state_hash=common["projection_state_hash"], viewer_role="player", player_ids=[A, B],
                mission_setup=probe.MISSION.copy(), rules_catalog=dict(probe.CATALOG, source_hash=SOURCE),
                stage="setup", current_setup_step=issued["payload"]["setup_step"], battle_round=0,
                current_battle_phase=None, active_player_id=None, pending_proposal=None, pending_decision=pending,
                nested_interaction_requests=[], public_stratagem_use_records=[], public_secondary_mission_choices=[
                    dict(player_id=A, mode="tactical", fixed_mission_ids=[], selected=True, hidden=False),
                    dict(player_id=B, mode="fixed", fixed_mission_ids=["bring_it_down", "cleanse"], selected=True, hidden=False)],
                public_command_point_ledgers=[dict(player_id=p, command_points=0, transactions=[]) for p in PLAYERS],
                public_victory_point_ledgers=[dict(player_id=p, victory_points=0, transactions=[]) for p in PLAYERS],
                battlefield_view=dict(interaction=board, authoritative=dict(models_by_id=models(deep_first))))
    projection = dict(common, schema_version="session-projection-v10-viewer-identities",
                      visibility_role="player", projection=view)
    delta = dict(schema_version="event-delta-v6-viewer-identities", game_id=GAME, session_id=SESSION,
                 projection_state_hash=common["projection_state_hash"], visibility_role="player",
                 supplied_cursor=f"{BASE[viewer]:064d}", next_cursor=common["event_cursor"], from_revision=BASE[viewer],
                 to_revision=revision, retention_limit=500, revision_retention_limit=500, events=events,
                 has_more=False, resync_required=False, resync_reason=None, command_id=None)
    return meta, projection, delta


class Redeploy495(unittest.TestCase):
    def setUp(self):
        # The only available endpoints are these two synthetic player histories.
        self.responses = {}
        self.calls = []
        self.enterContext(patch.object(probe.fresh, "get", side_effect=self.get))
        self.enterContext(patch.object(probe.getpass, "getpass", return_value=SESSION))
        self.stage(0)
        self.saved = probe.prepare()

    def stage(self, count, deep_first=False):
        self.responses = {viewer: replies(viewer, count, deep_first) for viewer in PLAYERS}

    def get(self, viewer, path):
        self.calls.append(viewer)
        meta, projection, delta = self.responses[viewer]
        root = f"/sessions/{SESSION}"
        return {root: meta, root + "/projection": projection,
                root + f"/events?cursor={BASE[viewer]:064d}&limit=500": delta}[path]

    def test_both_orders_and_stops(self):
        for deep_first in (False, True):
            self.stage(0, deep_first)
            saved = probe.prepare()
            self.assertEqual(self.calls[-4:], [A, A, B, B])
            for count in (1, 2):
                self.stage(count, deep_first)
                probe.verify(saved, count)
                self.assertEqual(self.calls[-6:], [A, A, A, B, B, B])

    def test_wrong_stop_or_swapped_viewer(self):
        self.stage(1)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)
        self.stage(2)
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)
        self.responses[B] = self.responses[A]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)

    def test_preparation_requires_the_public_a_offer_on_both_boards(self):
        for viewer in PLAYERS:
            self.stage(0)
            view = self.responses[viewer][1]["projection"]
            view["pending_decision"]["options"][0]["payload"]["secret"] = True
            with self.assertRaises(SystemExit):
                probe.prepare()
            self.stage(0)
            view = self.responses[viewer][1]["projection"]
            view["battlefield_view"]["authoritative"]["models_by_id"] = models(True)
            with self.assertRaises(SystemExit):
                probe.prepare()

    def test_after_a_requires_b_unanswered_and_joins_a_baseline(self):
        self.stage(1)
        events = self.responses[B][2]["events"]
        events[2]["payload"]["options"].reverse()
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)
        self.stage(1)
        self.saved["baseline"][A]["decision"] = self.saved["baseline"][B]["decision"]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 1)

    def test_bad_scope_endpoint_or_choice(self):
        for viewer in PLAYERS:
            for case in range(13):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(2)
                    meta, data, _ = self.responses[viewer]
                    view = data["projection"]
                    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
                    pending = view["pending_decision"]
                    target, change = [
                        (meta, dict(engine_build_id="old")), (meta["visibility"], dict(omniscient=True)),
                        (data, dict(session_revision=BASE[viewer])), (view, dict(viewer_role="administrator")),
                        (rows[UNITS[probe.VEHICLE][0]], dict(state="placed")),
                        (rows[UNITS[probe.SCOUT[B]][4]]["pose"], dict(facing_degrees=0)),
                        (rows[UNITS[probe.DEEP][2]]["pose"]["position"], dict(z_inches=False)),
                        (view["public_command_point_ledgers"][1], dict(command_points=1)),
                        (view["public_victory_point_ledgers"][0], dict(transactions=[{}])),
                        (pending, dict(decision_type="resolve_sequencing_order")),
                        (pending["options"][1]["payload"], dict(model_instance_ids=UNITS[probe.SCOUT[B]])),
                        (meta["lifecycle_status"], dict(payload={"unexpected": True})),
                        (view["battlefield_view"]["interaction"], dict(legal_candidate_refs=[{}])),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 2)

    def test_incomplete_wrong_or_private_events(self):
        for viewer in PLAYERS:
            for case in range(16):
                with self.subTest(viewer=viewer, case=case), self.assertRaises(SystemExit):
                    self.stage(2)
                    delta = self.responses[viewer][2]
                    events = delta["events"]
                    event = [e["payload"] for e in events]
                    target, change = [
                        (delta, dict(resync_required=True)), (delta, dict(has_more=True)),
                        (delta, dict(next_cursor="x" * 64)), (delta, dict(command_id="private")),
                        (events[4], dict(sequence_number=0)), (events[5], dict(event_id=events[2]["event_id"])),
                        (event[0]["result"], dict(selected_option_id="redeploy:" + probe.SCOUT[A])),
                        (event[0]["result"]["payload"], dict(action_kind="redeploy")),
                        (event[1], dict(player_id=B)), (event[2], dict(request_id="view-request-" + "a" * 64)),
                        (event[3]["request"], dict(actor_id=A)), (event[4], dict(unexpected_secret=True)),
                        (event[6], dict(next_setup_step="battle")), (event[7], dict(request_id="decision-request-000001")),
                        (event[3], dict(record_id=event[0]["record_id"])), (events[7], dict(event_type="decision_recorded")),
                    ][case]
                    target.update(change)
                    probe.verify(self.saved, 2)

    def test_bad_receipt_cannot_reuse_player_cursor(self):
        self.calls.clear()
        self.saved["baseline"][B] = self.saved["baseline"][A]
        with self.assertRaises(SystemExit):
            probe.verify(self.saved, 2)
        self.assertEqual(self.calls, [])

    def test_cli_reuses_one_private_receipt(self):
        directory = self.enterContext(tempfile.TemporaryDirectory())
        root = Path(directory).resolve()
        path = root / ("p4rd495-" + "b" * 32 + ".json")
        self.enterContext(patch.dict(probe.run.__globals__, LOCAL=root))
        self.enterContext(patch.dict(os.environ, {k: "synthetic" for k in probe.fresh.TOKENS.values()}, clear=True))
        output = self.enterContext(redirect_stdout(io.StringIO()))
        probe.run(["--prepare", str(path)])
        receipt = json.loads(path.read_bytes())
        self.assertEqual(receipt, self.saved)
        self.assertNotIn("synthetic", path.read_text())
        with self.assertRaises(SystemExit):
            probe.run(["--prepare", str(path)])
        for count, flag in ((1, "--after-a"), (2, "--verify")):
            self.stage(count)
            probe.run([flag, str(path)])
            self.assertEqual(json.loads(path.read_bytes()), receipt)
        self.assertIn("PASS", output.getvalue())
        self.assertNotIn(SESSION, output.getvalue())
        with self.assertRaises(SystemExit) as failure:
            probe.run(["--verify", SESSION])
        self.assertNotIn(SESSION, str(failure.exception))


if __name__ == "__main__":
    unittest.main()
