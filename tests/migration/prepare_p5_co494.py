"""Disposable Counteroffensive decline on exact Core 49.4.0 at 127.0.0.1:19159.

--prepare stops at A's optional response to B's completed Fight activation.
Only the client declines it. --verify reads both histories through A's next
unanswered Fight choice. Never resume preparation or retry a command.
"""

import argparse
import http.client
import json
import os
import re
import runpy
import secrets
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace

here = Path(__file__).resolve().parent
ow = SimpleNamespace(**runpy.run_path(str(here / "prepare_p5_ow494.py")))
sweep = SimpleNamespace(**runpy.run_path(str(here / "prepare_engaged_sweep.py")))
core, digest, decision = ow.core, ow.digest, ow.decision
fight, melee, pile, roll = sweep.fight, sweep.melee, sweep.pile, sweep.roll
target, rect, units, models = pile.impact.target, pile.rect, sweep.units, sweep.models
A, B = PLAYERS = ow.PLAYERS
PREFIX = "p5co494-"
SESSION = "session-" + PREFIX + r"[0-9a-f]{32}"
ENV = "WH_P5CO494_DISPOSABLE_SESSION"
EVENTS = ["decision_recorded", "stratagem_window_declined", "reaction_window_resolved",
          "reaction_parent_resumed", "decision_requested", "fight_activation_selection_requested"]
TRIGGER = "just_after_enemy_unit_has_fought"
HANDLER = "core:counteroffensive"
TAIL = ["attack_sequence_models_attacked", "attack_sequence_completed", "melee_attack_sequence_completed",
        "fight_selection_completed", "unit_has_fought", "fight_activation_completed", "reaction_window_opened",
        "decision_requested"]
SHARED = ("ledgers", "health", "models", "objectives")


def require(ok, reason):
    if not ok:
        raise SystemExit(f"P5 Counteroffensive 49.4 failed - {reason}")


def create():
    # The old two-vehicle builder and live workflows pin the 49.3 build and session family.
    # Keep their pure roster reduction, geometry and public decision checks.
    from warhammer40k_core.build_identity import verified_engine_build_identity
    from warhammer40k_core.core.ruleset_descriptor import RulesetDescriptor
    from warhammer40k_core.engine.game_state import GameConfig
    from warhammer40k_core.engine.mission_setup import MissionSetup
    from warhammer40k_core.engine.tournament import current_tournament_muster

    require(verified_engine_build_identity().build_id == ow.BUILD, "wrong installed Core")
    armies = [current_tournament_muster("vehicle-zerkers", army_id=rect.ARMIES[p], player_id=p) for p in PLAYERS]
    mission = MissionSetup.from_mission_pack(
        mission_pack=armies[0].mission_pack, mission_pool_entry_id="mission-" + target.LAYOUT,
        terrain_layout_id=target.LAYOUT, attacker_player_id=A, defender_player_id=B,
        attacker_force_disposition_id="disruption", defender_force_disposition_id="disruption")
    game = PREFIX + secrets.token_hex(16)
    session = "session-" + game
    config = GameConfig(
        game_id=game, private_rng_seed=secrets.token_hex(32),
        ruleset_descriptor=RulesetDescriptor.warhammer_40000_eleventh_chapter_approved_2026_27(
            descriptor_version="world-eaters-v1008"),
        army_catalog=armies[0].catalog, model_geometries=armies[0].model_geometries,
        army_muster_requests=tuple(replace(rect.one_lord(a.request), force_disposition_id="disruption") for a in armies),
        player_ids=PLAYERS, turn_order=PLAYERS, allow_legacy_non_strict_rosters=True, mission_setup=mission,
        fixed_secondary_mission_ids=("assassination", "bring_it_down", "cleanse"))
    body = dict(schema_version="session-create-v6-numerical-identity", config=config.to_payload())
    created = core.request(core.ADMIN, "/sessions", body, expected=201)
    ow.metadata(created, session, core.ADMIN, "created")
    require(created["session_revision"] == 0, "unexpected creation revision")
    ow.command(session, core.ADMIN, created["session_revision"], dict(submission_kind="start_session"), prefix=PREFIX)
    return session


def read(session, viewer):
    revision, view = core.projection(session, viewer)
    meta = core.request(viewer, f"/sessions/{session}")
    ow.metadata(meta, session, viewer)
    require(type(revision) is int and revision == meta["session_revision"]
            and view["game_id"] == meta["game_id"] and view["viewer_player_id"] == viewer
            and view["viewer_role"] == "player" and meta["projection_state_hash"] == view["projection_state_hash"],
            "wrong player projection")
    request = view["pending_decision"]
    return SimpleNamespace(view=view, meta=meta, revision=revision, request=request, viewer=viewer, session=session)


def pending(frame):
    view, request = frame.view, frame.request
    status = frame.meta["lifecycle_status"]
    require(request["schema_version"] == "decision-request-view-v6-viewer-identities"
            and request["request_id"].strip() and request["actor_id"] in PLAYERS
            and status["stage"] == view["stage"] and status["status_kind"] == "waiting_for_decision"
            and status["actor_id"] == request["actor_id"] and status["decision_type"] == request["decision_type"]
            and status["pending_request_id"] == request["request_id"]
            and request["is_parameterized"] is (view["pending_proposal"] is not None)
            and digest(view["pending_proposal"]) == digest(request["payload"].get("proposal_request")),
            "inconsistent pending request")
    frame.issued = decision(request)
    return frame


class Setup:
    """Adapter for the first-turn geometry helper. All commands use the actor's current 49.4 view."""

    choose = staticmethod(rect.flow.choose)

    def __init__(self, session):
        self.session = session
        self.game = session.removeprefix("session-")
        self.preferred = A
        self.seen = set()
        self.last = {}
        self.frame = None

    def current(self, session):
        require(session == self.session and self.frame is None, "wrong session or outstanding choice")
        for actor in (self.preferred, fight.OTHER[self.preferred]):
            frame = read(session, actor)
            if frame.request and frame.request.get("actor_id") == actor:
                self.frame = pending(frame)
                require(frame.revision > self.last.get(actor, -1)
                        and (actor, frame.request["request_id"]) not in self.seen, "repeated setup choice")
                return actor, frame.revision, frame.view, frame.request
        raise SystemExit("P5 Counteroffensive 49.4 failed - no actionable request")

    def command(self, session, actor, revision, submission, key):
        frame = self.frame
        require(frame is not None and session == self.session and frame.viewer == actor
                and frame.revision == revision and key == frame.request["request_id"]
                and frame.request["decision_type"] != ow.REACTION and len(self.seen) < 150,
                "wrong setup command, reaction or step limit")
        self.seen.add((actor, key))
        self.preferred = actor
        self.last[actor] = revision
        self.frame = None
        ow.command(session, actor, revision, submission, key, prefix=PREFIX)

    def send(self, submission):
        frame = self.frame
        self.command(self.session, frame.viewer, frame.revision, submission, frame.request["request_id"])

    def choose_id(self, option):
        self.send(target.finite(self.frame.request, option))

    def expect(self, actor, kind, phase="fight"):
        self.current(self.session)
        frame = self.frame
        require(frame.viewer == actor and frame.request["decision_type"] == kind
                and frame.view["current_battle_phase"] == phase, "unexpected Fight or Charge decision")
        pile.impact.check_phase(dict(frame.view, phase=phase), self.game, phase)
        rect.check_models(frame.view)
        return frame


def charge_target(route):
    # The bounded legacy first-turn loop accepts explicit creation, current-view and command functions.
    rect.POSES.update({A: target.A_START, B: target.B_START})
    fixture = SimpleNamespace(**{**vars(rect), "core": route, "flow": route, "create": lambda: route.session})
    target.charge.start(fixture, target.A_START, target.A_END)
    route.choose_id(target.charge.SKIP)
    steps = iter(("select_movement_unit", "select_movement_action", target.MOVE, "select_shooting_unit",
                  target.charge.CHARGE, melee.USE, target.TARGETS))
    step = next(steps)
    for _ in range(30):
        actor, _, view, req = route.current(route.session)
        kind = req["decision_type"]
        require(view["stage"] == "battle" and type(view["battle_round"]) is int and view["battle_round"] == 1,
                "outside round one")
        rect.check_models(view)
        if kind != step:
            require(step not in (melee.USE, target.TARGETS), "unexpected Charge interruption")
            if kind == "resolve_sequencing_order":
                option = req["options"][0]["option_id"]
            elif kind == fight.ACTIVATE:
                option = rect.flow.OPTIONS[kind]
            else:
                require(kind in ("select_movement_action_grant", "start_mission_action", melee.USE,
                                 "select_faction_rule_battle_round_option"), "unexpected turn change")
                option = rect.CHOICES[kind]
            route.choose_id(option)
            continue
        phase = "movement" if kind in ("select_movement_unit", "select_movement_action", target.MOVE) else (
            "shooting" if kind == "select_shooting_unit" else "charge")
        require(actor == view["active_player_id"] == B and view["current_battle_phase"] == phase,
                "wrong B phase or actor")
        if kind == "select_movement_unit":
            route.choose_id(units[B])
        elif kind == "select_movement_action":
            require(req["payload"]["unit_instance_id"] == units[B], "wrong moving unit")
            route.choose_id("normal_move")
        elif kind == target.MOVE:
            route.send(target.normal_move(view, req))
            rect.POSES[B] = target.END
        elif kind == "select_shooting_unit":
            route.choose_id("complete_shooting_phase")
        elif kind == target.charge.CHARGE:
            selection = req["request_id"]
            option = route.choose(req, (units[B],))
            candidate, = option["payload"]["eligibility_context"]["target_candidates"]
            require(candidate["target_unit_instance_id"] == units[A] and candidate["is_legal"] is True,
                    "wrong Charge candidate")
            route.choose_id(option["option_id"])
        elif kind == melee.USE:
            ctx = req["payload"]["stratagem_context"]
            trigger = ctx["trigger_payload"]
            state = trigger["dice_roll_state"]
            require(ctx["phase"] == "charge" and ctx["trigger_kind"] == "after_dice_roll" and ctx["player_id"] == B
                    and trigger["roll_type"] == "charge_roll" and trigger["affected_unit_instance_id"] == units[B]
                    and state["rerolls"] == [] and type(state["current_total"]) is int
                    and state["original_result"]["spec"]["expression"] == dict(quantity=2, sides=6, modifier=0),
                    "wrong Charge roll")
            if state["current_total"] == 2:
                raise SystemExit("UNTESTED - B rolled 2 before the required Charge. Stop this game.")
            route.choose_id(melee.DECLINE)
        else:
            target.check_targets(req, route.game, trigger, selection)
            option, = (o for o in req["options"] if o["payload"]["target_ids"] == [units[A]])
            route.choose_id(option["option_id"])
            return req
        step = next(steps)
    raise SystemExit("P5 Counteroffensive 49.4 failed - turn change limit")


def reach_sweep(route):
    selected = charge_target(route)
    frame = route.expect(B, target.MOVE, "charge")
    proposal = frame.view["pending_proposal"]
    ctx = proposal["context"]
    choice = ctx["target_selection"]
    require(proposal["actor_id"] == B and proposal["game_id"] == route.game and proposal["phase"] == "charge"
            and proposal["request_id"] == frame.request["request_id"] and proposal["unit_instance_id"] == units[B]
            and proposal["proposal_kind"] == proposal["movement_phase_action"] == "charge_move"
            and ctx["movement_mode"] == "charge" and ctx["charge_move_required_target_unit_instance_ids"] == []
            and choice["target_ids"] == [units[A]] and choice["request_id"] == selected["request_id"]
            and digest(ctx["charge_roll"]) == digest(selected["payload"]["charge_roll"])
            and ctx["charge_roll"]["request"]["take_to_the_skies"] is False, "wrong Charge Move")
    path = dict(model_id=models[B], poses=[pile.pose(target.END), pile.pose(pile.START)])
    answer = dict(proposal_request_id=proposal["request_id"], proposal_kind="charge_move", movement_mode="charge",
                  movement_phase_action="charge_move", unit_instance_id=units[B],
                  charge_target_unit_instance_ids=choice["target_ids"], witness=dict(model_paths=[path]))
    route.send(dict(submission_kind="parameterized_payload", payload=answer))
    rect.POSES[B] = pile.START
    pile.impact.check_offer(route.expect(B, melee.USE, "charge").request, route.game)
    route.choose_id(melee.DECLINE)
    for actor in (B, A):
        frame = route.expect(actor, pile.impact.FIGHT)
        route.choose_id(pile.decline_option(frame.request, route.game, actor)["option_id"])
    for actor in (B, A):
        frame = route.expect(actor, target.MOVE)
        p = pile.check_request(frame.issued, route.game, actor)
        payload = dict(proposal_request_id=p["request_id"], proposal_kind="pile_in", movement_phase_action="pile_in",
                       movement_mode="pile_in", unit_instance_id=units[actor])
        if actor == B:
            path = dict(model_id=models[B], poses=[pile.pose(pile.START), pile.pose(pile.END)])
            payload.update(pile_in_target_unit_instance_ids=[units[A]], witness=dict(model_paths=[path]))
        route.send(dict(submission_kind="parameterized_payload", payload=payload))
        rect.POSES[B] = pile.END
    melee.clarity.activation.hack.check_offer(route.expect(B, melee.USE).issued, route.game)
    route.choose_id(melee.DECLINE)
    activation = route.expect(B, fight.ACTIVATE).request
    option, = activation["options"]
    value = option["payload"]
    require(value["submission_kind"] == fight.ACTIVATE and value["fight_type"] == "normal"
            and value["ordering_band"] == "fights_first" and value["unit_instance_id"] == units[B]
            and activation["payload"]["eligible_pass_available"] is False, "wrong first activation")
    route.choose_id(option["option_id"])
    frame = route.expect(B, melee.USE)
    selection = frame.request["payload"]["stratagem_context"]["trigger_payload"]["activation_selection"]
    expected = fight.activation(B, activation["request_id"], selection["result_id"])
    melee.clarity.check_offer(frame.issued, route.game, digest(expected))
    route.choose_id(melee.DECLINE)
    frame = route.expect(B, fight.MELEE)
    p = frame.view["pending_proposal"]
    require(p["source_decision_request_id"] == activation["request_id"]
            and p["source_decision_result_id"] == selection["result_id"], "wrong melee source")
    route.send(dict(submission_kind="parameterized_payload", payload=sweep.sweep(frame)))


def snapshot(session, viewer):
    frame = pending(read(session, viewer))
    view, request = frame.view, frame.request
    pile.impact.check_phase(dict(view, phase=view["current_battle_phase"]), view["game_id"], "fight")
    require(view["stage"] == "battle" and view["current_setup_step"] is None
            and view["nested_interaction_requests"] == [], "wrong stage or nested request")
    health = fight.damage.display(view)
    if any(left == 0 for _, left in health.values()):
        raise SystemExit("UNTESTED - both vehicles must survive Sweep. Stop this game.")
    rect.POSES.update(fight.POSES)
    rect.check_models(view)
    ledgers = roll.ledger_map(view)
    require(all(ledgers[p]["command_points"] == 2 for p in PLAYERS) and view["public_stratagem_use_records"] == [],
            "wrong CP or stratagem already used")
    board = view["battlefield_view"]["authoritative"]
    frame.row = dict(viewer=viewer, revision=frame.revision, cursor=frame.meta["event_cursor"],
                     request=request["request_id"], decision=digest(frame.issued), ledgers=digest(ledgers),
                     health=health, models=digest(board["models_by_id"]), objectives=digest(board["objectives_by_id"]))
    return frame


def collect_sweep(before, frame):
    # The server checks the age of a player cursor against a 128-visible-event floor
    # before applying the page size. Read each player's contiguous segments during play.
    anchor = getattr(before, "anchor", before.row)
    require(frame.viewer == before.row["viewer"] and frame.revision > anchor["revision"]
            and frame.meta["event_cursor"].strip(), "invalid Sweep cursor advance")
    events = ow.multi.viewer_events(frame.session, frame.viewer, anchor, dict(revision=frame.revision), frame.view)
    before.events = getattr(before, "events", []) + events
    before.anchor = dict(revision=frame.revision, cursor=frame.meta["event_cursor"])
    return before.events


def finish_sweep(route):
    defense = {p: snapshot(route.session, p) for p in PLAYERS}
    frame = route.expect(A, melee.USE)
    req = frame.request
    ctx = req["payload"]["stratagem_context"]
    trigger = ctx["trigger_payload"]
    use, = (o["payload"] for o in req["options"] if o["option_id"] != melee.DECLINE)
    require(ctx["trigger_kind"] == "after_unit_selected_as_target" and ctx["player_id"] == A
            and trigger["attacking_unit_instance_id"] == units[B] and trigger["selected_target_unit_instance_ids"] == [units[A]]
            and use["catalog_record"]["definition"]["stratagem_id"] == sweep.RESILIENCE
            and frame.revision == defense[A].revision and digest(frame.issued) == defense[A].row["decision"],
            "wrong Frenzied Resilience offer")
    route.choose_id(melee.DECLINE)
    # The declaration validator requires exactly 19 attacks. Keep each offered die.
    # No parameterized Stratagem is answered by the helper.
    rolls = {fight.HIT: B, fight.WOUND: B, fight.SAVE: A, "attack_sequence.save.armour": A}
    batches = {}
    seen = set()
    for _ in range(3 * 19 + 1):
        actor, _, view, req = route.current(route.session)
        if req["decision_type"] == ow.REACTION:
            require(actor == A and seen, "wrong reacting player or missing Sweep")
            return defense
        require(req["decision_type"] == melee.USE and view["current_battle_phase"] == "fight",
                "unexpected decision during Sweep")
        ctx = req["payload"]["stratagem_context"]
        trigger = ctx["trigger_payload"]
        roll_id, kind = trigger["roll_id"], trigger["roll_type"]
        key = (actor, roll_id)
        require(actor == rolls.get(kind) and key not in seen and roll_id.strip(), "wrong or repeated roll")
        seen.add(key)
        if kind not in batches or len(seen) % 10 == 0:
            for viewer in PLAYERS:
                collect_sweep(defense[viewer], route.frame if viewer == actor else read(route.session, viewer))
        if kind not in batches:
            events = defense[actor].events
            batches[kind] = [e for e in events if e["event_type"] == "dice_rolled"
                             and e["payload"]["spec"]["roll_type"] == kind]
            require(0 < len(batches[kind]) <= 19, "wrong Sweep batch size")
        event, = (e for e in batches[kind] if e["payload"]["roll_id"] == roll_id)
        require(event["event_id"].strip() and event["payload"]["spec"]["actor_id"] == actor, "wrong die identity")
        melee.check_offer(decision(req), route.game, req, event, roll_type=kind, actor=actor)
        route.choose_id(melee.DECLINE)
    raise SystemExit("P5 Counteroffensive 49.4 failed - Sweep limit")


def check_definition(record):
    definition = record["definition"]
    timing = dict(trigger_kind=TRIGGER, phase="fight", timing_window_id=None)
    target = dict(target_kind="friendly_unit", enumerable=False, target_policy_id="counteroffensive_unit",
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[], excluded_keywords=[],
                  excluded_faction_keywords=[])
    require(record["record_id"].strip() and record["disabled"] is False and record["availability_kind"] == "core"
            and record["detachment_id"] is None and definition["stratagem_id"] == "counteroffensive"
            and definition["name"] == "Counteroffensive" and definition["category"] == "strategic_ploy"
            and definition["handler_id"] == HANDLER and definition["source_id"] == "gw-11e-core-stratagems:core:counteroffensive"
            and type(definition["command_point_cost"]) is int and definition["command_point_cost"] == 2
            and digest(definition["target_spec"]) == digest(target) and digest(definition["timing"]) == digest(timing)
            and definition["eligible_roll_types"] == [] and definition["restriction_policy"]["same_stratagem_per_phase"] is True
            and digest(definition["effect_payload"]) == digest(dict(requires_opponent_turn=True)),
            "wrong stratagem, cost or target policy")
    return definition


def offer(frame):
    req, game = frame.request, frame.view["game_id"]
    p = frame.view["pending_proposal"]
    catalog, ctx = p["catalog_record"], p["context"]
    check_definition(catalog)
    window, trigger = ctx["timing_window_id"], ctx["trigger_payload"]
    selection = trigger["fought_selection"]
    event, key = trigger["trigger_event_id"], req["request_id"]
    require(fight.distinct([key, selection["request_id"], selection["result_id"]]) and window.strip()
            and event.strip(), "missing activation or window identity")
    expected = fight.activation(B, selection["request_id"], selection["result_id"])
    require(digest(trigger) == digest(dict(fought_unit_instance_id=units[B], fought_selection=expected,
                                          trigger_event_id=event, eligible_unit_instance_ids=[units[A]])),
            "wrong completed activation or eligible unit")
    turn = dict(game_id=game, phase="fight", battle_round=1, active_player_id=B)
    context = dict(turn, player_id=A, trigger_kind=TRIGGER, trigger_payload=trigger, timing_window_id=window)
    identity = dict(request_id=key, actor_id=A, decision_type=ow.REACTION)
    proposal = dict(identity, proposal_kind=ow.KIND, context=context, catalog_record=catalog,
                    target_binding=None, effect_selection=None)
    descriptor = dict(descriptor_id="core-counteroffensive-after-enemy-fought", source_rule_id=HANDLER,
                      phase="fight", source_step="fight", trigger_kind=TRIGGER, metadata=trigger)
    timing = dict(turn, descriptor=descriptor, trigger_event_id=event, window_id=window)
    reaction = dict(timing_window=timing, eligible_player_ids=[A], blocks_parent=True)
    handler = dict(proposal_request=proposal, declinable=True)
    payload = dict(handler, interrupts_parent=True, handler_payload=handler, reaction_window=reaction,
                   parent=dict(phase="fight", step="fight"))
    option = dict(option_id=ow.SUBMIT, label="Submit Parameterized Payload", payload=dict(submission_kind="parameterized"))
    require(digest(dict(identity, options=[option], payload=payload)) == frame.row["decision"], "wrong Fight offer")
    ui = req["interaction"]
    limits, variants = ui["constraints"], ui["submission_variants"]
    require(req["is_parameterized"] is True and ui["schema_version"] == "interaction-descriptor-v2-variants"
            and ui["submission_kind"] == "parameterized" and ui["selected_entity_ids"] == [] and len(variants) == 1
            and ui["proposal_kind"] == variants[0]["variant_id"] == ow.KIND
            and ui["interaction_kind"] == variants[0]["interaction_kind"] == "entity_selection"
            and ui["required_inputs"] == variants[0]["required_inputs"] == ["selected_entities"]
            and limits["proposal_schema_ref"] == variants[0]["proposal_schema_ref"] == ow.SCHEMA
            and limits["submission_schema_ref"] == "parameterized-submission.schema.json"
            and limits["candidate_option_ids"] == [ow.SUBMIT] and limits["entity_kinds"] == ["target"]
            and all(type(limits[k]) is int and limits[k] == 1 for k in ("minimum_selections", "maximum_selections")),
            "wrong 49.4 target descriptor")
    return reaction


def check_opening(before, frame):
    reaction = offer(frame)
    row, view = frame.row, frame.view
    require(all(before.row[k] == row[k] for k in ("models", "objectives", "ledgers")),
            "positions, objectives or CP changed during Sweep")
    events = collect_sweep(before, frame)
    fight.history(events, before.row, row)
    require([e["event_type"] for e in events[-8:]] == TAIL
            and not any(e["event_type"] in ("command_points_spent", "stratagem_used") for e in events),
            "unexpected Sweep history")
    context = before.request["payload"]["stratagem_context"]
    sequence = context["trigger_payload"]["attack_sequence_id"]
    trigger = reaction["timing_window"]["descriptor"]["metadata"]
    fight.finished(events[-8:-2], view["game_id"], B, sequence, trigger["fought_selection"])
    opened = dict(reaction_window=reaction, request_id=row["request"], parent_phase="fight", parent_step="fight")
    require(trigger["trigger_event_id"] == events[-4]["event_id"]
            and digest(events[-2]["payload"]) == digest(opened) and digest(events[-1]["payload"]) == row["decision"],
            "wrong opening history")


def prepare():
    route = Setup(create())
    reach_sweep(route)
    defense = finish_sweep(route)
    baseline = {}
    for viewer in PLAYERS:
        frame = snapshot(route.session, viewer)
        check_opening(defense[viewer], frame)
        baseline[viewer] = frame.row
    require(all(baseline[A][k] == baseline[B][k] for k in SHARED), "public boards, health or CP disagree")
    return dict(session_id=route.session, version=ow.VERSION, build=ow.BUILD, baseline=baseline)


def check_history(events, before, frame):
    require([e["event_type"] for e in events] == EVENTS, "unexpected decline or continuation history")
    tail = fight.history(events, before, frame.row)
    record, declined, resolved, resumed = (e["payload"] for e in tail[:4])
    issued, result = record["request"], record["result"]
    require(issued["actor_id"] == A and issued["decision_type"] == ow.REACTION
            and digest(issued) == before["decision"], "different reaction")
    fight.choose(record, A, ow.SUBMIT, dict(submission_kind="decline_stratagem_window"))
    reaction = issued["payload"]["reaction_window"]
    expected = dict(game_id=frame.view["game_id"], battle_round=1, active_player_id=B, player_id=A,
                    phase="fight", trigger_kind=TRIGGER, timing_window_id=reaction["timing_window"]["window_id"],
                    decision_type=ow.REACTION, request_id=before["request"], result_id=result["result_id"])
    resume = dict(reaction_window=reaction, parent_phase="fight", parent_step="fight", decision_record=record)
    require(digest(declined) == digest(expected) and digest(resolved) == digest(resumed) == digest(resume),
            "wrong decline or resumed Fight")
    fight.opening(tail[4:], frame.view, frame.request)


def verify(saved):
    session, baseline = saved["session_id"], saved["baseline"]
    require(set(saved) == {"session_id", "version", "build", "baseline"} and re.fullmatch(SESSION, session)
            and os.environ.get(ENV, session) == session and saved["version"] == ow.VERSION
            and saved["build"] == ow.BUILD and set(baseline) == set(PLAYERS), "wrong receipt or session")
    for viewer in PLAYERS:
        before = baseline[viewer]
        require(set(before) == {"viewer", "revision", "cursor", "request", "decision", *SHARED}
                and before["viewer"] == viewer and type(before["revision"]) is int and before["revision"] > 0
                and before["cursor"].strip() and len(before["cursor"]) <= 2048 and before["request"].strip()
                and all(re.fullmatch(ow.SHA, before[k]) for k in ("decision", "models", "ledgers", "objectives")),
                "invalid viewer receipt")
    require(all(baseline[A][k] == baseline[B][k] for k in SHARED), "inconsistent public receipt")
    for viewer in PLAYERS:
        before = baseline[viewer]
        frame = snapshot(session, viewer)
        require(frame.row["revision"] > before["revision"] and frame.view["pending_proposal"] is None
                and frame.request["decision_type"] == fight.ACTIVATE and frame.request["actor_id"] == A
                and all(digest(before[k]) == digest(frame.row[k]) for k in SHARED),
                "stale request, wrong next choice or changed board, wounds or CP")
        events = ow.multi.viewer_events(session, viewer, before, frame.row, frame.view)
        check_history(events, before, frame)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--prepare", type=Path)
    mode.add_argument("--verify", type=Path)
    args = parser.parse_args()
    path = args.prepare or args.verify
    require(path.is_absolute() and re.fullmatch(PREFIX + r"[0-9a-f]{32}\.json", path.name)
            and path.parent == core.LOCAL == core.LOCAL.resolve() and path.resolve() == path, "expected a private receipt")
    for actor in (PLAYERS if args.verify else (core.ADMIN, *PLAYERS)):
        token = os.environ.get(core.TOKENS[actor], "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid credentials")
    if args.prepare:
        with path.open("x", encoding="utf-8") as stream:
            private = json.dumps(prepare(), allow_nan=False)
            require(len(private.encode()) <= 8192, "oversized receipt")
            stream.write(private)
        print("Decline Counteroffensive once as A. Stop at A's Remaining Combats activation.")
    else:
        require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
        verify(json.loads(path.read_bytes()))
        print("PASS - both histories confirm one decline, no spend or use, unchanged vehicles and A's Fight choice.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, AttributeError, ImportError,
            RuntimeError, IndexError, OverflowError, RecursionError) as error:
        raise SystemExit(f"P5 Counteroffensive 49.4 failed - {type(error).__name__}") from None
