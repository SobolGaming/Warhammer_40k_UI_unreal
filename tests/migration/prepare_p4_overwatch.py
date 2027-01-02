"""Shared setup and Fire Overwatch offer checks for the player histories."""

import json
import runpy
from pathlib import Path
from types import SimpleNamespace

# Isolated Python (-I) excludes the script directory from sys.path.
normal = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().with_name("prepare_p4_normal.py"))))
core, setup = normal.core, normal.scout.setup
A, B = core.A, core.B
STEPS = normal.STEPS + tuple(
    step
    for unit in (setup.UNITS[A], *normal.RESERVES)
    for step in (
        (A, "select_movement_unit", unit),
        (A, "select_movement_action", "remain_stationary"),
    )
)


def require(condition, message):
    if not condition:
        raise SystemExit(f"P4 Overwatch failed — {message}")


def check_reaction(view):
    require(view["stage"] == "battle" and view["battle_round"] == 1 and view["current_setup_step"] is None
            and view["current_battle_phase"] == "movement" and view["active_player_id"] == A,
            "expected A's first Movement phase")
    pending = view["pending_decision"]
    request_id = setup.check_offer(view, B, "submit_stratagem_target_proposal", None)
    require(isinstance(request_id, str) and request_id.strip(), "missing reaction identity")
    options = pending["options"]
    require(pending["payload"]["declinable"] is True and len(options) == 1
            and options[0]["option_id"] == "submit_parameterized_payload"
            and options[0]["label"] == "Submit Parameterized Payload"
            and options[0]["payload"] == {"submission_kind": "parameterized"},
            "expected one declinable parameterized offer")
    proposal = view["pending_proposal"]
    # The decision digest omits the interaction. Reject nonfinite values anywhere in either input.
    json.dumps([pending, proposal], allow_nan=False)
    require(proposal == pending["payload"]["proposal_request"] and proposal["request_id"] == request_id
            and proposal["actor_id"] == B and proposal["decision_type"] == pending["decision_type"]
            and proposal["proposal_kind"] == "stratagem_target_binding"
            and proposal["catalog_record"]["definition"]["stratagem_id"] == "fire-overwatch"
            and proposal["target_binding"] is None and proposal["effect_selection"] is None,
            "expected B's unbound Fire Overwatch proposal")
    target = proposal["catalog_record"]["definition"]["target_spec"]
    require(target["enumerable"] is False and target["target_kind"] == "friendly_unit"
            and target["target_policy_id"] == "out_of_phase_shooting_unit", "unexpected target kind")
    context = proposal["context"]
    window = context["timing_window_id"]
    require(context["game_id"] == view["game_id"] and context["player_id"] == B
            and context["active_player_id"] == A and context["battle_round"] == 1
            and context["phase"] == "movement" and context["trigger_kind"] == "end_phase"
            and isinstance(window, str) and window.strip() and context["trigger_payload"] == {
                "timing_window_id": window, "trigger_window": "end_opponent_movement_phase",
            }, "wrong Fire Overwatch timing")
