"""Shared player projections and setup for synthetic 49.4 fresh-game histories."""

import runpy
from copy import deepcopy
from pathlib import Path
from types import SimpleNamespace

check = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fresh_match.py"))))
A, B = PLAYERS = check.PLAYERS
GAME = "unreal-live-" + "aB31" * 8
SESSION = "session-" + GAME
SCOUT, DEEP, STRATEGIC = check.SCOUT, check.DEEP, check.STRATEGIC
FIXED, SUBMIT = check.FIXED, check.SUBMIT
CHOICES = [dict(player_id=p, mode="fixed", fixed_mission_ids=["assassination", "bring_it_down"]) for p in PLAYERS]
RESERVES = [dict(player_id=A, unit_instance_id=DEEP, reserve_kind="deep_strike"),
            dict(player_id=A, unit_instance_id=STRATEGIC, reserve_kind="strategic_reserves")]


def pose(point):
    x, y, facing = point
    return dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=facing))


def snapshot(viewer, pending, revision, after, build):
    hidden = viewer == B and not after
    scope = dict(player_id=viewer, role="player", may_mutate_lifecycle=False, may_submit_decision=True,
                 omniscient=False, delay_revisions=0)
    stage = "battle" if after else "setup"
    common = dict(session_id=SESSION, game_id=GAME, session_revision=revision,
                  projection_state_hash=("d" if after else "b") * 64, event_cursor=f"cursor-{viewer}-{revision}")
    status = dict(stage=stage, status_kind="waiting_for_decision", decision_type=pending["decision_type"],
                  actor_id=pending["actor_id"], pending_request_id=None if hidden else pending["request_id"],
                  message=None, payload=None)
    meta = dict(common, visibility=scope, schema_version="session-metadata-v47-contract",
                server_contract_version="49.4.0", engine_build_id=build, session_state="active",
                terminal_reason=None, lifecycle_status=status)
    request = dict(deepcopy(pending), schema_version="decision-request-view-v6-viewer-identities",
                   is_parameterized=False, interaction=None if hidden else {})
    view = dict(game_id=GAME, projection_state_hash=common["projection_state_hash"], viewer_role="player",
                projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer, player_ids=list(PLAYERS),
                stage=stage, current_setup_step=None if after else "select_secondary_missions",
                current_battle_phase="movement" if after else None, active_player_id=A if after else None,
                battle_round=int(after), pending_decision=request, pending_proposal=None, nested_interaction_requests=[],
                public_command_point_ledgers=[dict(player_id=p, command_points=0, transactions=[]) for p in PLAYERS])
    envelope = dict(common, schema_version="session-projection-v10-viewer-identities", visibility_role="player",
                    projection=view)
    return meta, envelope
