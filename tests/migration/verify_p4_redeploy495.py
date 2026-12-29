"""Observe a disposable Standard 49.5.0 game on 127.0.0.1:19159 via player GETs.

Use --prepare at A's first redeployment, optionally --after-a before B acts,
then --verify while A's first Scout choice is unanswered. With the same private
receipt, use --after-prebattle-a when B can choose and --verify-prebattle at
A's unanswered first Tactical draw. Both players must explicitly complete each step.
At that same offer, use --prepare-draw with a NEW private receipt. After A
draws once, leave the next decision unanswered and use --verify-draw with
the new receipt. B's missions must be Fixed (Bring It Down and Cleanse).

For A Fixed (Assassination and Bring It Down) and B Tactical use --prepare-fixed
at A's first redeployment. Reuse that receipt for --after-fixed-prebattle,
--after-scout-selection and --verify-fixed-move. To check both other units,
use --after-second-selection, --after-second-hold, --after-last-selection
and --verify-fixed-holds at B's unanswered Fire Overwatch offer. After B
declines once, use --verify-fixed-ow at A's unanswered Shooting selection.
After A ends Shooting once, use --verify-fixed-skip before B draws any cards.
At that same offer, use --prepare-fixed-draw with a NEW private receipt.
After B draws once, leave the next decision unanswered and use
--verify-fixed-draw with the new receipt.

After either draw check, explicitly keep the cards, resolve any remaining
mission choices and decline both New Orders and end-of-Command replacement.
Leave the Tactical player's first Movement request unanswered. Reuse the draw
receipt for --verify-keep (A Tactical) or --verify-fixed-keep (B Tactical).

For A Tactical, continue from --verify-keep. Select A's Scouts first and choose Remain Stationary.
Select and hold Deep Strike and the reserved vehicle separately in either order.
Use --verify-tactical-holds with A's original --prepare-draw receipt before B
answers Fire Overwatch.

For a mixed game with a Normal Move, use A's original --prepare-fixed receipt
from before the four passes or --prepare-draw from before A's draw and keeps.
Complete the same Command choices above. Move A's Scouts as described below
and hold both other units separately. For Scouts deployed first, correct the
recorded detour, hold vehicle then Deep Strike and use
--verify-fixed-normal-holds-scout-first or --verify-tactical-normal-holds-scout-first.
For Deep Strike deployed first, move directly, hold Deep Strike then vehicle
and use --verify-fixed-normal-holds-deep-first or --verify-tactical-normal-holds-deep-first.
Choose the mode matching A's missions. Leave B's first Fire Overwatch unanswered.

For P4-PAIR495 choose Fixed (Assassination and Bring It Down) for both
players. Use --prepare-pair before A passes redeployment. Complete both
passes and both prebattle choices. Select and hold each unit separately,
starting with A's Scouts. At B's unanswered Fire Overwatch use the same
receipt with --verify-pair-scout-first for Scouts deployed at Y=50 and
vehicle held second, or --verify-pair-deep-first for Deep Strike deployed
at Y=50 and held second. To check the next round, start the matching
--verify-pair-round-scout-first or --verify-pair-round-deep-first command
while B's Fire Overwatch is unanswered. Leave it running. Decline as B,
end Shooting as A, select and hold B's Scouts. Press Enter while A's Fire
Overwatch is unanswered. Decline as A and end Shooting as B. Press Enter
again at A's unanswered round-two Movement choice.

For P4-PAIR-ORDER495 use --prepare-pair and the same four passes. With
Deep Strike deployed at Y=50, hold Deep Strike first and use
--verify-pair-order-dsv for Scouts then vehicle, or --verify-pair-order-dvs
for vehicle then Scouts. With Scouts deployed at Y=50, hold the vehicle
first and use --verify-pair-order-vsd for Scouts then Deep Strike, or
--verify-pair-order-vds for Deep Strike then Scouts. Stop at B's unanswered
Fire Overwatch on A's first turn.

For B's Normal Move, use --prepare-pair and the same holds by A. Start
--verify-pair-b-normal-scout-first or --verify-pair-b-normal-deep-first
before B declines Fire Overwatch. End Shooting as A without firing. As B
move the five Scouts along -X, facing 180. For Scouts deployed first,
move 1.5 inches, initially via (13, 1) for Scout 1. Correct the rejected
proposal with direct paths. For Deep Strike deployed first, move 1 inch
directly. Press Enter once at A's unanswered Fire Overwatch.

To finish that round instead, start --verify-pair-b-normal-end-scout-first
or --verify-pair-b-normal-end-deep-first before B declines Fire Overwatch.
Repeat the same move. Press Enter before A declines, wait for the second
prompt, decline for free as A and end Shooting as B. Press Enter again at
A's unanswered round-two Movement choice.

For a Normal Move, start with --prepare-pair and the same four passes.
As A select the Scouts, choose Normal Move and keep facing 0. For Scouts
deployed first, move all five 4 inches along +X. Initially route the model
at (2, 50) via (12, 50). After Core records the rejection, submit five direct
paths on the new request. For Deep Strike deployed first, move all five
1 inch along -X on the first attempt. Before selecting another unit, reuse the receipt with
--verify-pair-normal-scout-first or --verify-pair-normal-deep-first.
To continue, select each remaining unit and choose Remain Stationary for
each. At B's unanswered Fire Overwatch, reuse the original --prepare-pair
receipt with --verify-pair-normal-holds-scout-first for vehicle then Deep
Strike after the corrected move, or --verify-pair-normal-holds-deep-first
for Deep Strike then vehicle after the direct move.

For the Scout Shooting check, decline Fire Overwatch as B, select A's Scouts
as the first shooter, then choose Normal Shooting. At A's unanswered choice
of Deep Strike or completion, reuse the original --prepare-pair receipt with
--verify-pair-scout-type-scout-first or --verify-pair-scout-type-deep-first.
Core must complete the Scouts without attacks. Leave Deep Strike unanswered.

For the separate five-rifle check use --prepare-pair-range before A passes
redeployment. Both Fixed pairs are unchanged. Both deployment orders use
the same close positions below. The Editor records the deployment order.
Complete the four passes, move the Scouts directly and hold the vehicle
then Deep Strike for Scouts deployed first, or Deep Strike then the vehicle
for Deep Strike deployed first. Decline as B. As A choose Scouts, Normal
Shooting and all five rifles against B's Scouts. Confirm one declaration.
At A's first unanswered weapon group use --verify-pair-declare-scout-first
or --verify-pair-declare-deep-first with the original range receipt.

For P5-SCOUT-SUBSET495, repeat that range setup through Normal Shooting.
With five eligible rifles against B's Scouts, choose the fifth then first
displayed rifle for Scouts first, or fifth, third then first for Deep Strike
first. Review and confirm once. Leave A's first group choice unanswered.
Use --verify-pair-scout-subset-scout-first or --verify-pair-scout-subset-deep-first
with the original --prepare-pair-range receipt.

For P5-SCOUT-RESOLVE495, start --verify-pair-scout-resolve-scout-first or
--verify-pair-scout-resolve-deep-first with that range receipt at the same
unanswered group choice. Keep it running. After both histories pass, follow
each rifle prompt and press Enter at the next unanswered request. Core
selects the last rifle automatically. Pause at its first hit offer before
keeping either hit. Stop before A chooses Deep Strike or End Shooting.

For P5-SCOUT-ONE495, use that range setup and select only the first of
five rifles for Scouts deployed first, or only the last for Deep Strike
deployed first. Confirm against B's Scouts. Core selects the target and
group automatically. At A's unanswered first hit Command Re-roll start
--verify-pair-scout-one-scout-first or --verify-pair-scout-one-deep-first
with the original --prepare-pair-range receipt. Follow the single prompt
and press Enter with A's Deep Strike or End Shooting choice unanswered.

For P5-SCOUT-PARTIAL-END495, start at the first unanswered hit after A
confirms rifle 1 with --verify-pair-scout-partial-end-scout-first, or at
the four groups after A confirms rifles 5, 4, 2 and 1 with
--verify-pair-scout-partial-end-deep-first. Use the original range receipt.
Choose the last group whenever offered. Press Enter after each rifle,
including at the automatic last rifle's first hit before keeping it.
Wait for both histories before A ends Shooting once. Press Enter again
with Core's next decision unanswered.

For P5-SCOUT-HOLD495, follow the same range setup through Normal Shooting.
With all five rifles available against B's Scouts, review and confirm Hold
fire instead of choosing any shots. Leave Deep Strike and End Shooting
unanswered. Reuse the original --prepare-pair-range receipt with
--verify-pair-hold-fire-scout-first or --verify-pair-hold-fire-deep-first.

For P5-SCOUT-GROUP495, choose the first displayed rifle as A on the
Scouts-first path, or the last on the Deep Strike-first path. Stop after
the two hit dice, before keeping or re-rolling the first die. Use that
same receipt with --verify-pair-group-scout-first or --verify-pair-group-deep-first.
To continue that route, explicitly keep each of the two hit dice as A.
Leave the next choice unanswered, either the first wound die or one of
four remaining groups. Reuse the original --prepare-pair-range receipt with
--verify-pair-hits-scout-first or --verify-pair-hits-deep-first.
For P5-SCOUT-WOUNDS495, keep every issued wound die for this rifle as A.
Leave B's first armour offer or A's four remaining rifle groups unanswered.
If both hits missed there are no wound choices. Use the same range receipt
with --verify-pair-wounds-scout-first or --verify-pair-wounds-deep-first.
For P5-SCOUT-SAVES495, explicitly decline each offered armour Command Re-roll
as B. Stop before choosing a model for damage allocation. If no attack wounded,
leave A's four groups unanswered. Reuse the range receipt with
--verify-pair-scout-saves-scout-first or --verify-pair-scout-saves-deep-first.
For P5-SCOUT-ALLOCATE495, at that same stop start
--verify-pair-scout-allocate-scout-first or --verify-pair-scout-allocate-deep-first
with the original range receipt. Wait for the prompt before B chooses the
first or last displayed Scout respectively. Submit just that choice. Press
Enter before answering the next model or weapon group request. Without a
wound the check ends at the four remaining groups without prompting.
For P5-SCOUT-SECOND495, start --verify-pair-scout-second-scout-first or
--verify-pair-scout-second-deep-first instead at the same post-armour stop.
Use the original range receipt and follow the same first prompt. Only if
Core offers B a new allocation after a successful save, wait for the second
prompt, choose the opposite end of B's current list (last or first respectively)
and press Enter again. Always leave A's four remaining rifles unanswered.

For P5-SCOUT-LOOP495, start --verify-pair-scout-loop-scout-first or
--verify-pair-scout-loop-deep-first with the same range receipt BEFORE
selecting any group, while A has all five groups after the declaration.
At each prompt resolve one rifle. A chooses the first displayed rifle for
Scouts first, the last for Deep Strike first. Decline every Command Re-roll
as the player offered it. For each rifle, B chooses the same end of the
current list on the first explicit allocation, then the opposite end if
asked again. Automatic allocations need no input. Press Enter at A's
unanswered choices of four, three and two groups respectively. If Core
requests a replacement target, leave it unanswered and press Enter to
report the incomplete run. Wait for the next prompt before playing again.
Leave both last groups unanswered.

For P5-SCOUT-AUTO495 use --verify-pair-scout-auto-scout-first or
--verify-pair-scout-auto-deep-first instead. Follow the same three prompts.
At the fourth prompt choose and resolve one more rifle in the same order.
Core selects the last group automatically and rolls both hits. Press Enter
with A's first Command Re-roll for that fifth rifle unanswered.

For P5-SCOUT-LAST495 use --verify-pair-scout-last-scout-first or
--verify-pair-scout-last-deep-first with the original range receipt.
Follow the four prompts above. After the fifth prompt resolve the
automatic rifle with the same declines and allocation order. Press Enter
at A's next Shooting choice. Leave Deep Strike and End Shooting unanswered.

For P5-SCOUT-END495 use --verify-pair-scout-end-scout-first or
--verify-pair-scout-end-deep-first with the same --prepare-pair-range receipt.
Follow all five prompts as above. Only after the sixth prompt, choose End
Shooting as A, skipping Deep Strike alone. Press Enter at the first new
decision. Leave it unanswered, including any coherency or Insane Bravery offer.

For P5-SCOUT-COHERENCY495 move only B's third deployment point to
(2.8, 12.2), facing 180. Use --prepare-pair-coherency at A's redeployment.
Start --verify-pair-scout-coherency-scout-first or
--verify-pair-scout-coherency-deep-first with that receipt before picking
any rifle. Follow the same six End Shooting prompts, changing allocation
order only. B prefers the Scout at (2.8, 15.2), then the first other
offered Scout, keeping (2.8, 12.2) for last. Choose a different model
when asked twice for a rifle. Only after the seventh prompt choose one
issued coherency casualty as B. Press Enter at the next unanswered
decision, even if Core requests another casualty. Without a coherency
offer the check stops after prompt six.

For P5-SCOUT-REPEAT495 use --verify-pair-scout-repeat-scout-first or
--verify-pair-scout-repeat-deep-first with the same --prepare-pair-coherency
receipt, deployment and six prompts. On every allocation B chooses (2.8, 15.2)
if offered, even twice for one rifle. Otherwise choose the first offered
Scout other than (2.8, 12.2) if possible. At each further prompt B chooses
the first offered Scout other than (2.8, 12.2), or the first offer if necessary.
Press Enter after each removal with the new decision unanswered. Stop at
B's Movement or Insane Bravery offer. Fewer than two choices leave repeat
coverage untested.

For P5-SCOUT-BRAVERY495 use --verify-pair-scout-bravery-scout-first or
--verify-pair-scout-bravery-deep-first. Use the same --prepare-pair-coherency
receipt and all P5-SCOUT-REPEAT495 prompts. Only if the verifier confirms
the offer, decline Insane Bravery as B for free. Press Enter with B's first
Movement choice unanswered. Without the offer, the decline remains untested.

For P4-SCOUT-RECOVERY495 use --verify-pair-scout-recovery-scout-first or
--verify-pair-scout-recovery-deep-first with the same --prepare-pair-coherency
receipt. Follow the P5-SCOUT-BRAVERY495 prompts, including only the casualty
and free decline choices Core issues. When prompted, select B's surviving
Scouts as B and press Enter before choosing their Movement action. At the
next prompt choose Remain Stationary as B, even after a failed Battle-shock
test. Press Enter with A's Fire Overwatch unanswered.

For P5-SCOUT-DEEP495 use --verify-pair-scout-deep-scout-first or
--verify-pair-scout-deep-deep-first with the same --prepare-pair-range receipt.
Follow the five rifle prompts above. At the sixth prompt select Deep Strike as
A and press Enter with Normal Shooting unanswered. Wait for the seventh prompt,
choose Normal Shooting as A and press Enter at Core's next unanswered decision.
Core must complete Deep Strike without attacks and skip no units.

For P4-B-HOLD495 use --verify-pair-b-hold-scout-first or
--verify-pair-b-hold-deep-first with the same --prepare-pair-range receipt.
Follow all seven Deep Strike prompts above. If Core issues a casualty,
Insane Bravery or round-two choice, leave it unanswered. Only at the eighth
prompt select B's surviving Scouts as B. Press Enter before choosing an action.
At the ninth prompt choose Remain Stationary as B. Press Enter with A's
Fire Overwatch unanswered. Never decline it on this route.

For P5-A-OW495 use --verify-pair-a-overwatch-scout-first or
--verify-pair-a-overwatch-deep-first with the same --prepare-pair-range receipt.
Follow all nine B hold prompts above. Only at the tenth prompt, decline
Fire Overwatch for free as A. Press Enter with B's choice between the
surviving Scout unit and End Shooting unanswered.

For P5-B-END495 use --verify-pair-b-end-scout-first or
--verify-pair-b-end-deep-first with the same --prepare-pair-range receipt.
Follow all ten prompts above. Only at the eleventh prompt choose End Shooting
as B, skipping B's Scouts alone. Press Enter before A selects a unit in round two.

For P4-SCOUT-ROUND-TWO495 use --verify-pair-scout-round-two-scout-first or
--verify-pair-scout-round-two-deep-first with the same --prepare-pair-range
receipt. Follow all eleven prompts above. At the twelfth prompt select the
Scouts as A, choose Remain Stationary, select Deep Strike, choose Remain
Stationary and select the reserve vehicle. Press Enter with Ingress unanswered.

For P4-SCOUT-ARRIVAL495 use --verify-pair-scout-arrival-scout-first or
--verify-pair-scout-arrival-deep-first with the same --prepare-pair-range
receipt. Follow all twelve prompts above. At the thirteenth prompt choose
Ingress. Only for Deep Strike deployed first, submit (7, 55, 0) once and
after the recorded rejection select the vehicle and Ingress again. In both
cases submit (7, 57, 0) and press Enter before B answers Fire Overwatch.

For P5-SCOUT-TURN495 start --verify-pair-scout-turn-scout-first or
--verify-pair-scout-turn-deep-first with the same --prepare-pair-range
receipt before selecting the first rifle. Follow all thirteen prompts above.
At the fourteenth prompt decline Fire Overwatch for free as B. Press Enter
with A's Shooting choice unanswered. At the fifteenth prompt choose End
Shooting as A, skipping Deep Strike, the Scouts and the vehicle. Press Enter
before B selects the surviving Scouts in round-two Movement.

For P5-SCOUT-FINISH495 use --verify-pair-scout-finish-scout-first or
--verify-pair-scout-finish-deep-first with the same --prepare-pair-range
receipt. Follow the fifteen prompts above. From B's Movement in round two
select and hold B's surviving Scouts each turn. On A's turns select and
hold the Scouts, Deep Strike and vehicle in that order. Press Enter before
each opponent declines Fire Overwatch for free. End Shooting, skipping all
issued shooters. Pause before B ends Shooting in round five and again at
completion. Wait for both views to be checked at every prompt.

For the shorter Scouts-first check use --verify-pair-scout-finish-v1 to
stop before B declines Fire Overwatch in round three. For a completed
Editor game use --verify-pair-scout-terminal-snapshot alone. Enter the
private game or session ID at the hidden prompt. This checks only both
terminal player views and cannot establish how the game was played.

For P5-RETURN495 use --verify-pair-return-scout-first or
--verify-pair-return-deep-first with the same --prepare-pair-range receipt.
Follow the ten P5-A-OW495 prompts through A's free decline. At the eleventh
prompt select B's surviving Scouts as B. Press Enter before choosing Normal
Shooting. Only at the twelfth prompt choose Normal Shooting as B. Press
Enter with B's declaration or A's round-two Movement request unanswered.
Leave any other intervening request unanswered. Never declare a return shot.

For P5-RETURN-DECLARE495 use --verify-pair-return-declare-scout-first or
--verify-pair-return-declare-deep-first instead. Follow the same twelve
prompts. Wait for the thirteenth prompt before selecting every eligible
rifle against A's Scouts as B. Review and confirm once. Press Enter with
B's weapon group choice unanswered. Leave any other request unanswered.

For P5-RETURN-GROUP495 start --verify-pair-return-group-scout-first or
--verify-pair-return-group-deep-first with the original --prepare-pair-range
receipt before choosing A's first rifle. Follow the same thirteen prompts.
At the fourteenth prompt choose B's first displayed group for Scouts first
or last for Deep Strike first. Press Enter with B's first hit Command Re-roll
unanswered. Do not keep or re-roll either die.

For P5-RETURN-RIFLE495 use --verify-pair-return-rifle-scout-first or
--verify-pair-return-rifle-deep-first instead. Follow the same fourteen
prompts. Only at the fifteenth prompt keep B's two hits and every issued
wound. Keep each armour die as A. When asked, choose A's first displayed
Scout for Scouts first or last for Deep Strike first, then the opposite
if asked again. Press Enter with B's remaining group choice, automatic
last rifle's first hit re-roll or target replacement unanswered.

For P5-RETURN-VOLLEY495 use --verify-pair-return-volley-scout-first or
--verify-pair-return-volley-deep-first with the same --prepare-pair-range
receipt. Follow the same fifteen prompts, then resolve one rifle per prompt.
As B select the first displayed group for Scouts first or the last for
Deep Strike first. Core selects the final rifle. Keep all hit and wound
dice as B and armour dice as A. Restart A's choice order for each rifle.
Press Enter after each rifle. Leave target replacement, coherency, Insane
Bravery or round-two Movement unanswered. Never submit End Shooting.

For P5-RETURN-SUBSET495 use --verify-pair-return-subset-scout-first or
--verify-pair-return-subset-deep-first with the same --prepare-pair-range
receipt and return volley checkpoints. At B's declaration require at least
three rifles eligible against A's Scouts. Count only those rifles in B's
issued order. For Scouts first select last then first. For Deep Strike first
select first, third and last, or first and last if only three are eligible.
Leave all other rifles out. Review and confirm once. Resolve only the declared
groups and leave the same interruptions or next decision unanswered.

For P5-RETURN-ONE495 use --verify-pair-return-one-scout-first or
--verify-pair-return-one-deep-first with the same --prepare-pair-range
receipt. Follow the return volley prompts through B's declaration offer.
Require at least two rifles eligible against A's Scouts. Choose only the
first eligible rifle for Scouts first or the last for Deep Strike first.
Review and confirm once. Core selects the target and group automatically.
Press Enter at B's first unanswered hit re-roll. Keep both hits and each
wound as B, then keep each armour die as A. If asked, choose A's first
displayed Scout for Scouts first or last for Deep Strike first, then the
opposite if asked again. Press Enter with A's round-two Movement unanswered.

For P5-RETURN-HOLD495 use --verify-pair-return-hold-scout-first or
--verify-pair-return-hold-deep-first with the same --prepare-pair-range
receipt. Follow the five-rifle and Deep Strike prompts through B's Normal
Shooting declaration. Require at least two eligible rifles against A's Scouts.
Review holding fire. Cancel or hand off, refresh and rebuild the review as B.
Confirm once. Press Enter with A's round-two Movement choice unanswered.

For P5-TWO-SQUADS495 use --verify-pair-two-squads-scout-first or
--verify-pair-two-squads-deep-first with the original --prepare-pair-range
receipt before A chooses a rifle. Follow the return volley prompts above.
Continue only at A's second Movement with at least three Scouts per squad.
Follow the P5-SCOUT-TURN495 prompts from A selecting the Scouts, including
the Ingress correction for Deep Strike first. Then follow P5-SCOUT-FINISH495
from B's second Movement to the final result. Leave interruptions unanswered.
Use --verify-pair-two-squads-turn-scout-first to stop before B's second
Movement selection. For both final player views of a completed Editor game,
use --verify-pair-two-squads-terminal-snapshot alone and enter the game or
session ID at the hidden prompt. Snapshots cannot prove earlier decisions.

For a round-two check, start the verifier BEFORE B declines Fire Overwatch
in round one. Leave it running. Decline as B, end Shooting as A, then select
and hold B's Scouts. Press Enter before A declines, wait for the next prompt,
decline as A and end Shooting as B. Press Enter at the requested stop.
For A's unanswered Movement choice use --verify-pair-normal-round-scout-first or
--verify-pair-normal-round-deep-first with that same receipt.
For the reserve vehicle checkpoint, start --verify-pair-second-scout-first
or --verify-pair-second-deep-first instead at the same round-one offer. In
round two select and hold the Scouts, select and hold Deep Strike, then
select the vehicle. Press Enter before answering its round-two action.
For arrival, start --verify-pair-arrival-scout-first or
--verify-pair-arrival-deep-first instead before B declines in round one.
Follow the vehicle route but choose Ingress before the final Enter. Only
for Deep Strike deployed first, submit (7, 55, 0) once. After the recorded
rejection select the vehicle and Ingress again. In both cases submit
(7, 57, 0) and press Enter at B's unanswered round-two Fire Overwatch.
For a complete game use --verify-pair-end-scout-first or --verify-pair-end-deep-first
with the original --prepare-pair receipt. Start before the first Fire Overwatch
decline. Keep the verifier open and press Enter at each unanswered Fire Overwatch,
then before B ends Shooting in round five and finally after the game ends.
Wait for the next prompt before continuing play. Decline every reaction and
explicitly end every Shooting phase. After Ingress, hold B's Scouts and select
and hold A's Scouts, Deep Strike and vehicle in that order on each later turn.
The host keeps only a short visible history. Restarting loses the in-memory
checkpoints. These modes never answer a request.
"""

import getpass
import hashlib
import http.client
import json
import os
import re
import runpy
import sys
import warnings
from functools import cache
from pathlib import Path
from types import SimpleNamespace
from urllib.parse import urlencode

# Reuse only the loopback GET transport and viewer-neutral helpers.
fresh = SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p4_fresh_match.py"))))
A, B = PLAYERS = fresh.PLAYERS
SCOUT, DEEP, VEHICLE = fresh.SCOUT, fresh.DEEP, fresh.STRATEGIC
LOCAL, digest, matches = fresh.LOCAL, fresh.digest, fresh.matches
BUILD = "warhammer40k-core-v2:runtime-tree-sha256-v1:e649f342ed070aa5cf2cbbe17a000ce9b123c52f567fa03afc4b563a1b140326"
CATALOG = dict(catalog_id="phase9a-canonical", source_package_id="data-package:core-v2:phase9a-canonical:0.1.0")
LAYOUT = "take-and-hold-vs-purge-the-foe-layout-3"
MISSION = dict(mission_pack_id="11e-warhammer-event-companion-2026-07", terrain_layout_id=LAYOUT,
               deployment_map_id=LAYOUT + "-deployment")
ABILITY = "datasheet:core-intercessor-like-infantry:ability:setup-smoke-scouts-6"
# Standard 49.5.0 scout-redeploy-unit, including the two setup keywords.
SCOUT_KEYWORDS = (["BATTLELINE", "CORE INTERCESSOR-LIKE INFANTRY", "INFANTRY", "REDEPLOY", "SCOUTS"], ["CORE MARINES"])
REDEPLOY, PREBATTLE = "redeploy_units", "resolve_prebattle_actions"
SELECT, NEXT = "select_redeploy_unit", "select_prebattle_action"
PASS = "complete_redeploys"
DRAW = "draw_tactical_secondary_missions"
SHUFFLE = "tactical_secondary_when_drawn_shuffled"
STRONGHOLD = "defend-stronghold"
OPTIONAL = {"a-grievous-blow", "behind-enemy-lines", "bring-it-down", "forward-position"}
GUARD_OBJECTIVES = tuple(LAYOUT + "-" + suffix for suffix in (
    "attacker-home-01", "central-01", "central-02", "defender-home-01", "expansion-01", "expansion-02"))
REPLACE = "replace_tactical_secondary_mission"
PROCEDURE = "gw-11e-warhammer-event-companion-v1-1-2026-07:secondary:tactical-procedure"
WHEN_DRAWN, BEACON, GUARD = ("resolve_tactical_secondary_when_drawn", "select_beacon_unit",
                             "select_burden_of_trust_guard")
TEMPT, ORDERS, HIDDEN = "select_tempting_target_objective", "use_stratagem", "hidden_decision"
DECLINE = "decline_stratagem_window"
TACTICAL = {
    "a-grievous-blow", "a-tempting-target", "assassination", "beacon", "behind-enemy-lines", "bring-it-down",
    "burden-of-trust", "centre-ground", "cleanse", "defend-stronghold", "display-of-might", "engage-on-all-fronts",
    "forward-position", "no-prisoners", "outflank", "overwhelming-force", "plunder", "secure-no-mans-land",
}
UNIT, ACTION, HOLD = "select_movement_unit", "select_movement_action", "remain_stationary"
REACTION, TARGET = "submit_stratagem_target_proposal", "stratagem_target_binding"
STEP = "end_movement_phase_reactions"
MOVERS = (DEEP, SCOUT[A], VEHICLE)
ACTION_STOPS = (5, 7, 9)
RULE = "gw-11e-core-rules:movement-phase:move-units-step"
CONTROL = "gw-11e-rules-and-event-updates-2026-07-22:app-core-rules:14.02.01-control-first"
FIXED_MISSIONS = {A: ["assassination", "bring_it_down"], B: ["bring_it_down", "cleanse"]}
FIXED_CARDS = {A: ["assassination", "bring-it-down"], B: ["bring-it-down", "cleanse"]}
PAIR = "P4-PAIR495"
PAIR_ORDER_STOPS = {
    "--verify-pair-order-dsv": (DEEP, [DEEP, SCOUT[A], VEHICLE], "Deep Strike, Scouts and vehicle"),
    "--verify-pair-order-dvs": (DEEP, [DEEP, VEHICLE, SCOUT[A]], "Deep Strike, vehicle and Scouts"),
    "--verify-pair-order-vsd": (SCOUT[A], [VEHICLE, SCOUT[A], DEEP], "vehicle, Scouts and Deep Strike"),
    "--verify-pair-order-vds": (SCOUT[A], [VEHICLE, DEEP, SCOUT[A]], "vehicle, Deep Strike and Scouts"),
}
PAIR_STOPS = {
    **PAIR_ORDER_STOPS,
    "--verify-pair-scout-first": (SCOUT[A], [SCOUT[A], VEHICLE, DEEP], "Scouts, vehicle and Deep Strike"),
    "--verify-pair-deep-first": (DEEP, [SCOUT[A], DEEP, VEHICLE], "Scouts, Deep Strike and vehicle"),
}
PAIR_ROUND_STOPS = {
    "--verify-pair-round-scout-first": PAIR_STOPS["--verify-pair-scout-first"],
    "--verify-pair-round-deep-first": PAIR_STOPS["--verify-pair-deep-first"],
}
PAIR_B_NORMAL_STOPS = {
    "--verify-pair-b-normal-scout-first": (SCOUT[A], [SCOUT[A], VEHICLE, DEEP], "1.5 inches after a rejected detour"),
    "--verify-pair-b-normal-deep-first": (DEEP, [SCOUT[A], DEEP, VEHICLE], "1 inch directly"),
}
PAIR_B_NORMAL_END_STOPS = {
    "--verify-pair-b-normal-end-scout-first": PAIR_B_NORMAL_STOPS["--verify-pair-b-normal-scout-first"],
    "--verify-pair-b-normal-end-deep-first": PAIR_B_NORMAL_STOPS["--verify-pair-b-normal-deep-first"],
}
PAIR_NORMAL_STOPS = {
    "--verify-pair-normal-scout-first": (SCOUT[A], [SCOUT[A]], "one rejected detour and a corrected move"),
    "--verify-pair-normal-deep-first": (DEEP, [SCOUT[A]], "one direct move"),
}
PAIR_NORMAL_HOLDS_STOPS = {
    "--verify-pair-normal-holds-scout-first": (
        SCOUT[A], [SCOUT[A], VEHICLE, DEEP], "one rejected detour, corrected move, vehicle then Deep Strike"),
    "--verify-pair-normal-holds-deep-first": (
        DEEP, [SCOUT[A], DEEP, VEHICLE], "one direct move, Deep Strike then vehicle"),
}
PAIR_SCOUT_TYPE_STOPS = {
    "--verify-pair-scout-type-scout-first": PAIR_NORMAL_HOLDS_STOPS["--verify-pair-normal-holds-scout-first"],
    "--verify-pair-scout-type-deep-first": PAIR_NORMAL_HOLDS_STOPS["--verify-pair-normal-holds-deep-first"],
}
PAIR_RANGE = "P5-SCOUT-RANGE495"
PAIR_DECLARE_STOPS = {
    "--verify-pair-declare-scout-first": (PAIR_RANGE, [SCOUT[A], VEHICLE, DEEP], "vehicle then Deep Strike"),
    "--verify-pair-declare-deep-first": (PAIR_RANGE, [SCOUT[A], DEEP, VEHICLE], "Deep Strike then vehicle"),
}
PAIR_SCOUT_SUBSET_STOPS = {
    "--verify-pair-scout-subset-scout-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-scout-first"], (4, 0)),
    "--verify-pair-scout-subset-deep-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-deep-first"], (4, 2, 0)),
}
PAIR_SCOUT_RESOLVE_STOPS = {
    "--verify-pair-scout-resolve-scout-first": (PAIR_SCOUT_SUBSET_STOPS["--verify-pair-scout-subset-scout-first"], 0),
    "--verify-pair-scout-resolve-deep-first": (PAIR_SCOUT_SUBSET_STOPS["--verify-pair-scout-subset-deep-first"], -1),
}
PAIR_HOLD_FIRE_STOPS = {
    "--verify-pair-hold-fire-scout-first": PAIR_DECLARE_STOPS["--verify-pair-declare-scout-first"],
    "--verify-pair-hold-fire-deep-first": PAIR_DECLARE_STOPS["--verify-pair-declare-deep-first"],
}
DECLARE, GROUP = "submit_shooting_declaration", "select_attack_weapon_group"
HIT_OFFER = "use_stratagem"
AFTER_SCOUT_HITS = (HIT_OFFER, GROUP)
ALLOCATE_MODEL = "select_damage_allocation_model"
AFTER_SCOUT_SAVES = (ALLOCATE_MODEL, GROUP)
PAIR_GROUP_STOPS = {
    "--verify-pair-group-scout-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-scout-first"], 0),
    "--verify-pair-group-deep-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-deep-first"], -1),
}
PAIR_SCOUT_ONE_STOPS = {
    "--verify-pair-scout-one-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-one-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_PARTIAL_END_STOPS = {
    "--verify-pair-scout-partial-end-scout-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-scout-first"], 0, (0,)),
    "--verify-pair-scout-partial-end-deep-first": (PAIR_DECLARE_STOPS["--verify-pair-declare-deep-first"], -1,
                                                  (4, 3, 1, 0)),
}
PAIR_HIT_STOPS = {
    "--verify-pair-hits-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-hits-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_WOUND_STOPS = {
    "--verify-pair-wounds-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-wounds-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SAVE_STOPS = {
    "--verify-pair-scout-saves-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-saves-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_ALLOCATE_STOPS = {
    "--verify-pair-scout-allocate-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-allocate-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_SECOND_STOPS = {
    "--verify-pair-scout-second-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-second-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_LOOP_STOPS = {
    "--verify-pair-scout-loop-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-loop-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_AUTO_STOPS = {
    "--verify-pair-scout-auto-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-auto-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_LAST_STOPS = {
    "--verify-pair-scout-last-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-last-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_SCOUT_END_STOPS = {
    "--verify-pair-scout-end-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-end-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_COHERENCY = "P5-SCOUT-COHERENCY495"
PAIR_SCOUT_COHERENCY_STOPS = {
    "--verify-pair-scout-coherency-scout-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-scout-first"],
    "--verify-pair-scout-coherency-deep-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-deep-first"],
}
PAIR_SCOUT_REPEAT_STOPS = {
    "--verify-pair-scout-repeat-scout-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-scout-first"],
    "--verify-pair-scout-repeat-deep-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-deep-first"],
}
PAIR_SCOUT_BRAVERY_STOPS = {
    "--verify-pair-scout-bravery-scout-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-scout-first"],
    "--verify-pair-scout-bravery-deep-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-deep-first"],
}
PAIR_SCOUT_RECOVERY_STOPS = {
    "--verify-pair-scout-recovery-scout-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-scout-first"],
    "--verify-pair-scout-recovery-deep-first": PAIR_SCOUT_END_STOPS["--verify-pair-scout-end-deep-first"],
}
PAIR_SCOUT_DEEP_STOPS = {
    "--verify-pair-scout-deep-scout-first": PAIR_GROUP_STOPS["--verify-pair-group-scout-first"],
    "--verify-pair-scout-deep-deep-first": PAIR_GROUP_STOPS["--verify-pair-group-deep-first"],
}
PAIR_B_HOLD_STOPS = {
    "--verify-pair-b-hold-scout-first": PAIR_SCOUT_DEEP_STOPS["--verify-pair-scout-deep-scout-first"],
    "--verify-pair-b-hold-deep-first": PAIR_SCOUT_DEEP_STOPS["--verify-pair-scout-deep-deep-first"],
}
PAIR_A_OVERWATCH_STOPS = {
    "--verify-pair-a-overwatch-scout-first": PAIR_B_HOLD_STOPS["--verify-pair-b-hold-scout-first"],
    "--verify-pair-a-overwatch-deep-first": PAIR_B_HOLD_STOPS["--verify-pair-b-hold-deep-first"],
}
PAIR_RETURN_STOPS = {
    "--verify-pair-return-scout-first": PAIR_A_OVERWATCH_STOPS["--verify-pair-a-overwatch-scout-first"],
    "--verify-pair-return-deep-first": PAIR_A_OVERWATCH_STOPS["--verify-pair-a-overwatch-deep-first"],
}
PAIR_RETURN_DECLARE_STOPS = {
    "--verify-pair-return-declare-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-declare-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_GROUP_STOPS = {
    "--verify-pair-return-group-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-group-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_RIFLE_STOPS = {
    "--verify-pair-return-rifle-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-rifle-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_VOLLEY_STOPS = {
    "--verify-pair-return-volley-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-volley-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_SUBSET_STOPS = {
    "--verify-pair-return-subset-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-subset-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_ONE_STOPS = {
    "--verify-pair-return-one-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-one-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
PAIR_RETURN_HOLD_STOPS = {
    "--verify-pair-return-hold-scout-first": PAIR_RETURN_STOPS["--verify-pair-return-scout-first"],
    "--verify-pair-return-hold-deep-first": PAIR_RETURN_STOPS["--verify-pair-return-deep-first"],
}
TWO_SQUADS_TURN = "--verify-pair-two-squads-turn-scout-first"
TWO_SQUADS_SNAPSHOT = "--verify-pair-two-squads-terminal-snapshot"
PAIR_TWO_SQUADS_STOPS = {
    "--verify-pair-two-squads-scout-first": PAIR_RETURN_VOLLEY_STOPS["--verify-pair-return-volley-scout-first"],
    "--verify-pair-two-squads-deep-first": PAIR_RETURN_VOLLEY_STOPS["--verify-pair-return-volley-deep-first"],
    TWO_SQUADS_TURN: PAIR_RETURN_VOLLEY_STOPS["--verify-pair-return-volley-scout-first"],
}
REPLACE_TARGET = "select_target_replacement"
AFTER_RETURN_RIFLE = (GROUP, HIT_OFFER, REPLACE_TARGET)
AFTER_RETURN_VOLLEY = "after_return_volley"
AFTER_RETURN = (DECLARE, UNIT)
PAIR_B_END_STOPS = {
    "--verify-pair-b-end-scout-first": PAIR_A_OVERWATCH_STOPS["--verify-pair-a-overwatch-scout-first"],
    "--verify-pair-b-end-deep-first": PAIR_A_OVERWATCH_STOPS["--verify-pair-a-overwatch-deep-first"],
}
PAIR_SCOUT_ROUND_TWO_STOPS = {
    "--verify-pair-scout-round-two-scout-first": PAIR_B_END_STOPS["--verify-pair-b-end-scout-first"],
    "--verify-pair-scout-round-two-deep-first": PAIR_B_END_STOPS["--verify-pair-b-end-deep-first"],
}
PAIR_SCOUT_ARRIVAL_STOPS = {
    "--verify-pair-scout-arrival-scout-first": PAIR_SCOUT_ROUND_TWO_STOPS["--verify-pair-scout-round-two-scout-first"],
    "--verify-pair-scout-arrival-deep-first": PAIR_SCOUT_ROUND_TWO_STOPS["--verify-pair-scout-round-two-deep-first"],
}
PAIR_SCOUT_TURN_STOPS = {
    "--verify-pair-scout-turn-scout-first": PAIR_SCOUT_ARRIVAL_STOPS["--verify-pair-scout-arrival-scout-first"],
    "--verify-pair-scout-turn-deep-first": PAIR_SCOUT_ARRIVAL_STOPS["--verify-pair-scout-arrival-deep-first"],
}
SCOUT_FINISH_V1 = "--verify-pair-scout-finish-v1"
SCOUT_TERMINAL_SNAPSHOT = "--verify-pair-scout-terminal-snapshot"
PAIR_SCOUT_FINISH_STOPS = {
    "--verify-pair-scout-finish-scout-first": PAIR_SCOUT_TURN_STOPS["--verify-pair-scout-turn-scout-first"],
    "--verify-pair-scout-finish-deep-first": PAIR_SCOUT_TURN_STOPS["--verify-pair-scout-turn-deep-first"],
    SCOUT_FINISH_V1: PAIR_SCOUT_TURN_STOPS["--verify-pair-scout-turn-scout-first"],
}
SHOOTING_TYPE = "select_shooting_type"
COHERENCY = "select_coherency_casualty"
# Core 49.5.0 resolves the Event Companion mission to Chapter Approved
# 2026-27 with no overlays during cleanup. Session receipts use the setup hash.
CLEANUP_POLICY_HASH = "da187189f7dadcc49b7681a3d81bdbb37b1587ce8e37ed54eb146f8d40e05465"
AFTER_SCOUT_END = (COHERENCY, REACTION, UNIT)
AFTER_SCOUT_BRAVERY = "after_scout_bravery"
RANGE_START = {
    SCOUT[B]: ((1, 17), (1, 15.2), (1, 13.4), (2.8, 17), (2.8, 15.2)),
    SCOUT[A]: ((1, 43), (1, 44.8), (1, 46.6), (2.8, 43), (2.8, 44.8)),
    DEEP: ((2, 50), (2, 51.8), (2, 53.6)),
}
RANGE_END = ((1, 37.2), (1, 39), (1, 40.8), (2.8, 39), (2.8, 40.8))
COHERENCY_START = {**RANGE_START, SCOUT[B]: ((1, 17), (1, 15.2), (2.8, 12.2), (2.8, 17), (2.8, 15.2))}
MIXED_MOVE_STOPS = {
    f"--verify-{profile}-normal-holds-{layout}-first": (
        profile == "fixed", *PAIR_NORMAL_HOLDS_STOPS[f"--verify-pair-normal-holds-{layout}-first"])
    for profile in ("fixed", "tactical") for layout in ("scout", "deep")
}
PAIR_NORMAL_ROUND_STOPS = {
    "--verify-pair-normal-round-scout-first": PAIR_NORMAL_HOLDS_STOPS["--verify-pair-normal-holds-scout-first"],
    "--verify-pair-normal-round-deep-first": PAIR_NORMAL_HOLDS_STOPS["--verify-pair-normal-holds-deep-first"],
}
PAIR_SECOND_STOPS = {
    "--verify-pair-second-scout-first": PAIR_NORMAL_ROUND_STOPS["--verify-pair-normal-round-scout-first"],
    "--verify-pair-second-deep-first": PAIR_NORMAL_ROUND_STOPS["--verify-pair-normal-round-deep-first"],
}
PAIR_ARRIVAL_STOPS = {
    "--verify-pair-arrival-scout-first": PAIR_SECOND_STOPS["--verify-pair-second-scout-first"],
    "--verify-pair-arrival-deep-first": PAIR_SECOND_STOPS["--verify-pair-second-deep-first"],
}
PAIR_END_STOPS = {
    "--verify-pair-end-scout-first": PAIR_ARRIVAL_STOPS["--verify-pair-arrival-scout-first"],
    "--verify-pair-end-deep-first": PAIR_ARRIVAL_STOPS["--verify-pair-arrival-deep-first"],
}
SHOOTING, TERMINAL = "select_shooting_unit", "terminal"
SECOND_UNITS = (SCOUT[A], DEEP, VEHICLE)
ARRIVAL = "submit_placement_proposal"
STRATEGIC = "strategic_reserves"
FIXED_STOPS = {
    "--after-fixed-prebattle": (4, "Both histories confirm A's first Movement choice with three units."),
    "--after-scout-selection": (5, "Both histories confirm A selected the Scouts. Their action is unanswered."),
    "--verify-fixed-move": (6, "PASS - both histories confirm the Scouts remained stationary, 13 unchanged poses, "
                             "the reserved vehicle, 1 CP and 0 VP each and A's unanswered second Movement choice."),
    "--after-second-selection": (7, "Both histories confirm A's second unit selection. Its action is unanswered."),
    "--after-second-hold": (8, "Both histories confirm two holds and A's unanswered last unit choice."),
    "--after-last-selection": (9, "Both histories confirm A's last unit selection. Its action is unanswered."),
    "--verify-fixed-holds": (10, "PASS - both histories confirm all three holds in the same order, 13 unchanged poses, "
                              "the reserved vehicle, 1 CP and 0 VP each and B's unanswered Fire Overwatch on A's turn."),
    "--verify-fixed-ow": (11, "PASS - both histories confirm all three holds, B's single free Fire Overwatch decline, "
                           "13 unchanged poses, the reserved vehicle, 1 CP and 0 VP each and A's unanswered "
                           "Shooting choice."),
    "--verify-fixed-skip": (12, "PASS - both histories confirm A ended Shooting once, skipping Deep Strike and Scouts, "
                             "automatic Charge and Fight completion, 13 unchanged poses, the reserved vehicle, "
                             "2 CP and 0 VP each and B's unanswered two-card Tactical draw in round-one Command."),
}
STOPS = {
    "--after-a": (1, "Both histories confirm A completed redeployment. B has yet to choose."),
    "--verify": (2, "PASS - both histories confirm A then B completed redeployment, 13 unchanged poses, "
                  "the reserved vehicle, zero CP and VP each and A's unanswered first Scout choice."),
    "--after-prebattle-a": (3, "Both histories confirm A completed prebattle. B has yet to choose."),
    "--verify-prebattle": (4, "PASS - both histories confirm both prebattle completions without Scout moves, "
                            "13 unchanged poses, the reserved vehicle, 1 CP and 0 VP each and A's unanswered "
                            "two-card Tactical draw in round-one Command."),
}
CURSOR = r"[a-zA-Z0-9_-]{64}"


def require(ok, message):
    if not ok:
        raise SystemExit("P4 RD495 failed - " + message)


def fields(data, expected):
    return matches({key: data[key] for key in expected}, expected)


def range_board(rows, groups, moved, destroyed, *, coherency):
    # Both runs have identical positions. The earlier deployment order is
    # checked in the Editor. Here we can prove the subsequent hold order.
    normalized = rows.copy()
    layout = COHERENCY_START if coherency else RANGE_START
    for unit, starts in layout.items():
        points = RANGE_END if unit == SCOUT[A] and moved else starts
        for model, (x, y), (sx, sy) in zip(groups[unit], points, starts, strict=True):
            if model in destroyed:
                continue  # A standalone terminal view has no original pose to compare.
            position = dict(x_inches=x, y_inches=y, z_inches=0)
            pose = dict(position=position, facing_degrees=180 if unit == SCOUT[B] else 0)
            require(matches(rows[model]["pose"], pose), "wrong rifle range position")
            # Normalize only the five reviewed poses, retaining the entire
            # original model record for the before/after digest comparison.
            if unit == SCOUT[A]:
                start = dict(pose, position=dict(position, x_inches=sx, y_inches=sy))
                normalized[model] = dict(rows[model], pose=start)
    return digest(normalized), groups, PAIR_COHERENCY if coherency else PAIR_RANGE


def board(view, *, moved=False, moved_b=False, arrived=False, in_range=False, destroyed=(), coherency=False):
    # This fixture has one profile per unit. Check positions in issued model order.
    rows = view["battlefield_view"]["authoritative"]["models_by_id"]
    groups = {}
    # Every viewer of this Standard layout must still see a 44 × 60 inch board.
    require(matches(view["battlefield_view"].get("bounds"), dict(
        min_x_inches=0, min_y_inches=0, min_z_inches=0, max_x_inches=44, max_y_inches=60)),
        "wrong battlefield bounds")
    for owner, unit, profile, count in (
        (A, SCOUT[A], "core-intercessor-like", 5), (B, SCOUT[B], "core-intercessor-like", 5),
        (A, DEEP, "core-deep-strike-model", 3), (A, VEHICLE, "core-vehicle-monster", 1),
    ):
        members = sorted(key for key, row in rows.items() if row["unit_instance_id"] == unit)
        require(members == [f"{unit}:{profile}:{i:03}" for i in range(1, count + 1)], "wrong Standard members")
        groups[unit] = members
        reserve = unit == VEHICLE and not arrived
        # A placed vehicle retains its declared reserve kind in the public state context.
        context = dict(transport_unit_instance_id=None, reserve_kind=STRATEGIC if unit == VEHICLE else None)
        for key in members:
            row = rows[key]
            state = "destroyed" if key in destroyed else "reserves" if reserve else "placed"
            require(fields(row, dict(model_instance_id=key, entity_kind="model", rules_unit_instance_id=unit,
                    owner_player_id=owner, state_context=context, state=state))
                    and "split_origin" not in row and (row["pose"] is None) == (state != "placed"), "wrong model or reserve")
    require(len(rows) == 14, "unexpected model count")
    if arrived:
        vehicle, = groups[VEHICLE]
        expected = dict(position=dict(x_inches=7, y_inches=57, z_inches=0), facing_degrees=0)
        require(matches(rows[vehicle]["pose"], expected), "wrong final vehicle position")
        # Keep every field but state and pose for comparison with this viewer's original reserve.
        rows = {**rows, vehicle: dict(rows[vehicle], state="reserves", pose=None)}
    if in_range:
        return range_board(rows, groups, moved, destroyed, coherency=coherency)
    scout_y = rows[groups[SCOUT[A]][0]]["pose"]["position"]["y_inches"]
    require(scout_y in (44, 50), "unexpected A Scout start")
    deep_y = 44 if scout_y == 50 else 50
    dx = (-1 if scout_y == 44 else 4) if moved else 0
    b_dx = (-1.0 if scout_y == 44 else -1.5) if moved_b else 0
    for unit, x, y, angle in ((SCOUT[B], 3 + b_dx, 3, 180), (SCOUT[A], 2 + dx, scout_y, 0), (DEEP, 2, deep_y, 0)):
        for i, key in enumerate(groups[unit]):
            position = dict(x_inches=x + 1.8 * (i // 3), y_inches=y + 1.8 * (i % 3), z_inches=0)
            require(matches(rows[key]["pose"], dict(position=position, facing_degrees=angle)), "wrong ground pose")
    if moved or moved_b:
        # Compare every other field against the original receipt, including
        # the five movers' supports. Keep the actual projection untouched.
        rows = rows.copy()
        for key in groups[SCOUT[B if moved_b else A]]:
            pose = rows[key]["pose"]
            point = pose["position"]
            start = dict(point, x_inches=point["x_inches"] - (b_dx if moved_b else dx))
            rows[key] = dict(rows[key], pose=dict(pose, position=start))
    # The first deployment slot is at Y=50 in both Standard fixtures.
    return digest(rows), groups, SCOUT[A] if scout_y == 50 else DEEP


def offer(request, game, rules, groups, index):
    # The two public redeployment offers are followed by two public Scout offers.
    scout = index >= 2
    actor = (A, B, A, B)[index]
    step, kind = (PREBATTLE, NEXT) if scout else (REDEPLOY, SELECT)
    complete = "complete_prebattle_actions" if scout else PASS
    action = "scout_move" if scout else "redeploy"
    unit = SCOUT[actor]
    members = groups[unit]
    base = dict(game_id=game, setup_step=step, player_id=actor, ruleset_descriptor_hash=rules)
    done = dict(base, submission_kind=kind, action_kind=complete)
    other = dict(base, **MISSION, submission_kind=kind, action_kind=action, unit_instance_id=unit,
                 is_attached_rules_unit=False, component_unit_instance_ids=[unit], model_instance_ids=members,
                 deployment_zone_ids=[LAYOUT + ("-attacker" if actor == A else "-defender")],
                 source_rule_id="core_rules:scouts" if scout else "core_rules:redeploy",
                 proposal_kind="scout_move" if scout else "redeploy_placement", scout_distance_inches=6,
                 scout_ability_instances=[dict(model_instance_id=m, distance_inches=6, source_id=ABILITY)
                                          for m in members])
    options = [dict(option_id=complete, label="Complete Pre-battle Actions" if scout else "Complete Redeploys",
                    payload=done),
               dict(option_id=action + ":" + unit, label=f"Scout Move {unit} (6 inches)" if scout else f"Redeploy {unit}",
                    payload=other)]
    key = request["request_id"]
    require(re.fullmatch("view-request-" + fresh.SHA, key)
            and matches(request, dict(request_id=key, actor_id=actor, decision_type=kind, payload=base, options=options)),
            "unexpected finite request, alias or option")
    return done


def draw_request(request, game, actor):
    key = request["request_id"]
    payload = dict(battle_round=1, draw_count=2)
    option = dict(option_id="draw", label="Draw tactical secondary missions", payload=payload)
    expected = dict(request_id=key, decision_type=DRAW, actor_id=actor, options=[option],
                    payload=dict(payload, game_id=game, phase="command"))
    require(re.fullmatch("view-request-" + fresh.SHA, key) and digest(request) == digest(expected),
            "expected the active player's first two-card Tactical draw")


def draw_offer(request, game, interaction, actor):
    draw_request(request, game, actor)
    variant = dict(variant_id="finite_option", interaction_kind="confirmation", required_inputs=["selected_option"],
                   proposal_schema_ref=None, display_label="Confirm")
    limits = interaction["constraints"]
    require(fields(interaction, dict(schema_version="interaction-descriptor-v2-variants",
                   required_inputs=["selected_option"], submission_variants=[variant]))
            and fields(limits, dict(minimum_selections=1, maximum_selections=1, entity_kinds=[],
                       submission_schema_ref="finite-submission.schema.json", proposal_schema_ref=None)),
            "wrong draw confirmation")


def movement_offer(request, game, groups, index, selections, *, owner=A, battle_round=1):
    reserved = battle_round <= 2  # A's round-two choice is Ingress. All later choices are on the board.
    key = request["request_id"]
    payload = dict(game_id=game, active_player_id=owner, battle_round=battle_round, phase="movement", source_rule_id=RULE)
    action = index in ACTION_STOPS
    if action:
        unit = selections[-1]
        payload["unit_instance_id"] = unit
        hold = dict(movement_phase_action=HOLD, unit_instance_id=unit, movement_inches=0, model_movements=[], witness=None)
        if unit == VEHICLE and reserved:
            hold["unit_location"] = "strategic_reserves"
            options = [dict(option_id="ingress", label="Ingress", payload=dict(
                movement_phase_action="ingress", unit_instance_id=unit, unit_location="strategic_reserves",
                reserve_kind="strategic_reserves", reserve_origin="declare_battle_formations"))]
        else:
            options = [
                dict(option_id="advance", label="Advance", payload=dict(
                    movement_phase_action="advance", movement_mode="advance", unit_instance_id=unit)),
                dict(option_id="normal_move", label="Normal Move", payload=dict(
                    movement_phase_action="normal_move", movement_mode="normal", unit_instance_id=unit)),
            ]
        options.append(dict(option_id=HOLD, label="Remain Stationary", payload=hold))
    else:
        movers = MOVERS if owner == A else (SCOUT[B],)
        labels = {DEEP: "CORE Deep Strike Unit", SCOUT[owner]: "CORE Intercessor-like Infantry",
                  VEHICLE: "CORE Vehicle Monster"}
        options = [dict(option_id=u, label=labels[u], payload=dict(
            unit_instance_id=u, component_unit_instance_ids=[u], model_instance_ids=groups[u],
            unit_location="strategic_reserves" if u == VEHICLE and reserved else "battlefield"))
            for u in movers if u not in selections and (u != SCOUT[A] or groups[u])]
    expected = dict(request_id=key, decision_type=ACTION if action else UNIT, actor_id=owner,
                    payload=payload, options=options)
    require(re.fullmatch("view-request-" + fresh.SHA, key) and digest(request) == digest(expected),
            "wrong Movement offer, membership or action")
    return {option["option_id"]: option["payload"] for option in options}


def fixed_interaction(interaction, selected, ids, reaction, *, draw=False, followup=None, entity="unit"):
    action = bool(selected) or draw or followup in (TEMPT, WHEN_DRAWN, GUARD, ORDERS, REPLACE_TARGET)
    kind = "confirmation" if draw else "finite_option_list" if action else "entity_selection"
    inputs = ["selected_option" if action else "selected_entities"]
    label = "Confirm" if draw else "Confirm Option" if action else "Confirm Selection"
    if followup == ORDERS:
        kind, label = "opportunity_window", "Resolve Opportunity"
    proposal = "proposal-payload.schema.json#/$defs/stratagem_target_submission" if reaction else None
    submission = "parameterized" if reaction else "finite"
    entities = ["target"] if reaction else [] if action else [entity]
    variant = dict(variant_id=TARGET if reaction else "finite_option", interaction_kind=kind, required_inputs=inputs,
                   display_label=label, proposal_schema_ref=proposal)
    limits = dict(candidate_option_ids=ids, minimum_selections=1, maximum_selections=1,
                  entity_kinds=entities, placement_kinds=[], maximum_distance_in=None,
                  minimum_enemy_distance_in=None, must_preserve_coherency=None, may_enter_engagement_range=None,
                  exact_model_count=None, submission_schema_ref=submission + "-submission.schema.json",
                  proposal_schema_ref=proposal)
    expected = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind=kind,
                    required_inputs=inputs, submission_kind=submission, proposal_kind=TARGET if reaction else None,
                    constraints=limits, selected_entity_ids=selected, submission_variants=[variant],
                    display_hints=dict(confirm_label=label, decline_label="Decline" if followup == ORDERS else None))
    require(digest(interaction) == digest(expected), "wrong selection or confirmation")


def overwatch_offer(request, game, proposal, *, owner=A, battle_round=1):
    # Only the opponent may react. The current turn and suspended phase keep their owner.
    actor = B if owner == A else A
    key = request["request_id"]
    window = proposal["context"]["timing_window_id"]
    catalog_id = proposal["catalog_record"]["record_id"]
    trigger = dict(timing_window_id=window, trigger_window="end_opponent_movement_phase")
    phase = dict(game_id=game, battle_round=battle_round, phase="movement", active_player_id=owner)
    context = dict(phase, player_id=actor, trigger_kind="end_phase", timing_window_id=window, trigger_payload=trigger)
    target = dict(target_kind="friendly_unit", target_policy_id="out_of_phase_shooting_unit", enumerable=False,
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    policy = dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                  once_per_battle=False, once_per_target_per_phase=False, allow_battle_shocked_targets=False)
    definition = dict(stratagem_id="fire-overwatch", name="Fire Overwatch", handler_id="core:fire-overwatch",
                      source_id="gw-11e-core-stratagems:core:fire-overwatch", command_point_cost=1,
                      category="strategic_ploy", when_descriptor="End of your opponent\u2019s Movement phase.",
                      target_descriptor="One friendly unengaged unit (excluding TITANIC units).",
                      effect_descriptor="Your unit shoots using Snap Shooting (15.09).",
                      restrictions_descriptor="matched play same stratagem per phase",
                      timing=dict(phase="movement", trigger_kind="end_phase", timing_window_id=None),
                      target_spec=target, restriction_policy=policy, effect_payload=None, eligible_roll_types=[])
    catalog = dict(record_id=catalog_id, definition=definition, availability_kind="core", detachment_id=None,
                   disabled=False)
    identity = dict(request_id=key, decision_type=REACTION, actor_id=actor)
    expected = dict(identity, proposal_kind=TARGET, context=context, catalog_record=catalog, target_binding=None,
                    effect_selection=None)
    descriptor = dict(descriptor_id="core-fire-overwatch-end-opponent-movement", source_rule_id="core:fire-overwatch",
                      source_step=STEP, trigger_kind="end_phase", phase="movement", metadata=trigger)
    timing = dict(phase, window_id=window, descriptor=descriptor, trigger_event_id=None)
    reaction = dict(timing_window=timing, eligible_player_ids=[actor], blocks_parent=True)
    handler = dict(declinable=True, proposal_request=expected)
    payload = dict(handler, handler_payload=handler, reaction_window=reaction, interrupts_parent=True,
                   parent=dict(phase="movement", step=STEP))
    option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    require(digest(proposal) == digest(expected)
            and digest(request) == digest(dict(identity, options=[option], payload=payload)),
            "expected the opponent's Fire Overwatch offer")


def shooting_offer(request, game, *, owner=A, battle_round=1, scouts_complete=False):
    phase = dict(game_id=game, active_player_id=owner, battle_round=battle_round, phase="shooting")
    complete = "complete_shooting_phase"
    require(not scouts_complete or (owner == A and battle_round == 1), "wrong Scout Shooting turn")
    units = [] if scouts_complete else [(SCOUT[owner], "CORE Intercessor-like Infantry")]
    if owner == A:
        units.insert(0, (DEEP, "CORE Deep Strike Unit"))
        if battle_round >= 2:
            units.append((VEHICLE, "CORE Vehicle Monster"))
    options = [dict(option_id=unit, label=label, payload=dict(unit_instance_id=unit)) for unit, label in units]
    options.append(dict(option_id=complete, label="Complete Shooting Phase", payload=dict(
        phase, submission_kind=complete, phase_body_status="shooting_phase_complete",
        skipped_unit_ids=[unit for unit, _ in units])))
    expected = dict(actor_id=owner, decision_type="select_shooting_unit", request_id=request["request_id"],
                    payload=phase, options=options)
    require(digest(request) == digest(expected), "wrong Shooting actor, phase or unit options")
    return options[-1]


def player_projection(session, viewer, *, terminal=False):
    game = session.removeprefix("session-")
    meta = fresh.get(viewer, f"/sessions/{session}")
    scope = dict(role="player", player_id=viewer, delay_revisions=0, omniscient=False,
                 may_submit_decision=True, may_mutate_lifecycle=False)
    rules, revision, cursor = meta["ruleset_descriptor_hash"], meta["session_revision"], meta["event_cursor"]
    require(fields(meta, dict(CATALOG, schema_version="session-metadata-v47-contract", server_contract_version="49.5.0",
            engine_build_id=BUILD, session_id=session, game_id=game, session_state=TERMINAL if terminal else "active",
            visibility=scope)) and (terminal or meta["terminal_reason"] is None)
            and type(revision) is int and revision > 0 and re.fullmatch(CURSOR, cursor)
            and re.fullmatch(fresh.SHA, rules) and re.fullmatch(fresh.SHA, meta["source_hash"]),
            "unexpected session, viewer or Core")
    data = fresh.get(viewer, f"/sessions/{session}/projection")
    view = data["projection"]
    projection = view["projection_state_hash"]
    require(re.fullmatch(fresh.SHA, projection) and projection == meta["projection_state_hash"]
            and type(data["session_revision"]) is int and fields(data, dict(session_id=session, game_id=game,
            visibility_role="player", schema_version="session-projection-v10-viewer-identities",
            session_revision=revision, event_cursor=cursor, projection_state_hash=projection))
            and fields(view["rules_catalog"], dict(CATALOG, source_hash=meta["source_hash"]))
            and fields(view["mission_setup"], MISSION) and type(view["battle_round"]) is int
            and fields(view, dict(projection_schema="game-view-v14-viewer-identities", viewer_player_id=viewer,
            viewer_role="player", game_id=game, player_ids=list(PLAYERS),
            nested_interaction_requests=[], public_stratagem_use_records=[])), "wrong stage, player or stale projection")
    row = dict(viewer=viewer, revision=revision, cursor=cursor, projection=projection,
               rules=rules, source=meta["source_hash"])
    return meta, data, row


def public_missions(view, *, fixed, draw, pair, battle, after_draw=False):
    if fixed or draw:
        primary = [dict(player_id=A, force_disposition_id="take-and-hold", primary_mission_id="primary-immovable-object"),
                   dict(player_id=B, force_disposition_id="purge-the-foe", primary_mission_id="primary-unstoppable-force")]
        require(fields(view["mission_setup"], dict(battlefield_layout_id=LAYOUT, mission_pool_entry_id="mission-" + LAYOUT,
                       attacker_player_id=A, defender_player_id=B, primary_mission_assignments=primary)),
                "unexpected Standard mission")
    # In the two-Fixed route both players take Assassination and Bring It Down.
    fixed_profile = A if fixed else B
    fixed_players = PLAYERS if pair else (fixed_profile,)
    choices = [dict(player_id=p, selected=True, hidden=False, mode="fixed" if p in fixed_players else "tactical",
                    fixed_mission_ids=FIXED_MISSIONS[fixed_profile] if p in fixed_players else []) for p in PLAYERS]
    require(matches(view["public_secondary_mission_choices"], choices), "unexpected public missions")
    if battle or pair:
        cards = [dict(player_id=owner, mode="fixed", hidden=False, secondary_mission_id=mission, battle_round=1,
                      status="active", source_result_id=None, scored_transaction_id=None, discarded_result_id=None,
                      selection_payload=None) for owner in fixed_players for mission in FIXED_CARDS[fixed_profile]]
        public = view["public_secondary_mission_card_states"]
        # The projection sorts cards by player, then mission, independently of draw order.
        require(isinstance(public, list) and len(public) == (4 if after_draw else len(cards)), "unexpected active cards")
        fixed_cards = public[:len(cards)] if fixed else public[-len(cards):]
        require(digest(fixed_cards) == digest(cards), "unexpected Fixed cards")
        return fixed_cards


def check_points(view, turns):
    for name in ("command", "victory"):
        key = name + "_points"
        ledgers = view[f"public_{name}_point_ledgers"]
        points = turns if name == "command" else 0
        require([row["player_id"] for row in ledgers] == list(PLAYERS)
                and all(type(row[key]) is int and row[key] == points and isinstance(row["transactions"], list)
                        and len(row["transactions"]) == points for row in ledgers), "unexpected points or transactions")


def snapshot(session, viewer, index, *, fixed=False, draw=False, keep=False, pair=False, normal=False, in_range=False,
             coherency=False, b_normal_end=False):
    require(not in_range or pair and index in (0, 6), "wrong rifle range checkpoint")
    require(not b_normal_end or pair and index == 16 and not normal, "wrong B move checkpoint")
    if pair:
        require(index in ((6, 10, 16, 21, 23) if normal else (0, 10, 14, 16)) and not draw and not keep,
                "wrong Fixed pair checkpoint")
        fixed = True
    meta, data, row = player_projection(session, viewer)
    view = data["projection"]
    game, rules = meta["game_id"], row["rules"]
    battle = index >= 4
    tactical_holds = draw and keep and not fixed and index == 10
    after_draw = tactical_holds or (draw and index == (13 if fixed else 5))
    at_b_move = pair and index == 14
    moved_b = at_b_move or b_normal_end
    second_turn = at_b_move or (fixed and index in (12, 13))
    round_two = pair and index in (16, 21, 23)
    arrived = round_two and index == 23
    # Both rounds begin at the same unit-selection step in the Movement reader.
    movement_index = 4 + (index - 16) if round_two else index
    turns = 3 if round_two else 2 if second_turn else int(battle)
    active = B if second_turn else A if battle else None
    shooting = fixed and index == 11
    moving = tactical_holds or round_two or at_b_move or (fixed and 4 <= index <= 10)
    reaction = moving and (index == 10 or arrived or at_b_move)
    phase = "shooting" if shooting else "movement" if moving or keep else "command" if battle else None
    scout = index in (2, 3)
    stage = "battle" if battle else "setup"
    step = None if battle else PREBATTLE if scout else REDEPLOY
    require(fields(view, dict(stage=stage, battle_round=2 if round_two else int(battle),
                       current_setup_step=step, current_battle_phase=phase, active_player_id=active))
            and (reaction or view["pending_proposal"] is None), "wrong stage, player or stale projection")
    fixed_cards = public_missions(view, fixed=fixed, draw=draw, pair=pair, battle=battle, after_draw=after_draw)
    check_points(view, turns)
    poses, groups, first_group = board(view, moved=normal, moved_b=moved_b, arrived=arrived, in_range=in_range,
                                       coherency=coherency)
    pending = view["pending_decision"]
    request = fresh.decision(pending)
    row.update(board=poses, decision=digest(request))
    if (pair or normal) and battle:
        row["first_group"] = first_group
    if normal and not pair:
        limits = {key: data[key] for key in ("retention_limit", "revision_retention_limit")}
        require(index == 10 and fixed != draw and draw == keep and meta["last_activity_at"] is None
                and all(type(limit) is int and limit > 0 for limit in limits.values()), "wrong mixed Movement stop")
        row["limits"] = limits
    if battle:
        row["cp"] = view["public_command_point_ledgers"]
        row["turn"] = view["primary_rules_unit_turn_start_snapshots"]
        require(isinstance(row["turn"], list) and len(row["turn"]) == turns,
                "unexpected turn-start snapshot count")
    if moved_b:
        cards = view["model_display_by_id"]
        require(isinstance(cards, dict) and cards.keys() == {model for members in groups.values() for model in members},
                "wrong model cards after B's move")
        for unit, members in groups.items():
            wounds = 12 if unit == VEHICLE else 2
            for model in members:
                card = cards[model]
                require(fields(card, dict(unit_instance_id=unit, model_instance_id=model, visible_status="visible"))
                        and type(card["starting_wounds"]) is type(card["wounds_remaining"]) is int
                        and card["starting_wounds"] == card["wounds_remaining"] == wounds, "expected intact models")
    if round_two or at_b_move:
        # The first two grants belong to round one. Only the third starts round two.
        for ledger in row["cp"]:
            expected = [f"command-point:{ledger['player_id']}:round-{number:02d}:{i:06d}"
                        for i, number in enumerate((1, 1, 2)[:turns], 1)]
            require([tx["transaction_id"] for tx in ledger["transactions"]] == expected,
                    "wrong Command transaction identity")
    if draw:
        row["unchanged"] = digest([row["turn"], row["cp"], view["public_victory_point_ledgers"],
                                    view["mission_setup"], fixed_cards])
    if after_draw:
        public = view["public_secondary_mission_card_states"]
        tactical = public[:2] if active == A else public[2:]
        if not keep:
            row["active"] = active_cards(tactical, viewer, active)
            row["resolved"] = {card["secondary_mission_id"] for card in tactical if card["selection_payload"] is not None}
            followup_offer(meta["lifecycle_status"], view, row["active"], row["resolved"])
            return row, request, groups
        # Bind the final card payloads to this player's own history below.
        row["hand"] = tactical
        row["active"] = {card["secondary_mission_id"]: card["source_result_id"] for card in tactical}
        require(len(row["active"]) == 2 and list(row["active"]) == sorted(row["active"])
                and STRONGHOLD not in row["active"], "unexpected final Tactical cards")
        if not tactical_holds:
            options = movement_offer(request, game, groups, 4, [], owner=active)
            fixed_interaction(pending["interaction"], [], list(options), False)
            status = dict(stage="battle", status_kind="waiting_for_decision", decision_type=UNIT, actor_id=active,
                          pending_request_id=request["request_id"], message=None, payload=None)
            refs = [dict(reference_kind="decision_option", reference_id=unit) for unit in options]
            interaction = dict(request_id=request["request_id"], selected_or_acting_entity_ids=[],
                               legal_candidate_refs=refs, measurement_overlays=[], path_overlays=[])
            require(digest(meta["lifecycle_status"]) == digest(status)
                    and digest(pending) == digest(dict(request, schema_version="decision-request-view-v6-viewer-identities",
                                                      interaction=pending["interaction"], is_parameterized=False))
                    and digest(view["battlefield_view"]["interaction"]) == digest(interaction),
                    "wrong first Movement offer or waiting view")
            return row, request, groups
    if moving:
        decision = REACTION if reaction else ACTION if movement_index in ACTION_STOPS else UNIT
        actor = (B if active == A else A) if reaction else active
        require(request["decision_type"] == decision and request["actor_id"] == actor
                and (not reaction or isinstance(view["pending_proposal"], dict)),
                "wrong Movement decision or actor")
    if reaction:
        overwatch_offer(request, game, view["pending_proposal"], owner=active, battle_round=2 if arrived else 1)
    elif round_two:
        movement_offer(request, game, groups, movement_index, SECOND_UNITS if index == 21 else (), battle_round=2)
    elif shooting:
        shooting_offer(request, game)
    elif battle and not moving:
        draw_offer(request, game, pending["interaction"], active)
    elif not battle:
        offer(request, game, rules, groups, index)
    status = dict(actor_id=request["actor_id"], decision_type=request["decision_type"], stage=stage,
                  status_kind="waiting_for_decision", pending_request_id=request["request_id"], message=None, payload=None)
    ids = [o["option_id"] for o in request["options"]]
    interaction = pending["interaction"]
    selected = [request["payload"]["unit_instance_id"]] if movement_index in ACTION_STOPS else []
    if (fixed and battle) or draw:
        # History binds the pending offer to the exact selections in this viewer's stream.
        fixed_interaction(interaction, selected, ids, reaction, draw=phase == "command")
    kind = ("finite_option_list" if scout or selected else "confirmation" if phase == "command"
            else "entity_selection")
    refs = [dict(reference_kind="decision_option", reference_id=key) for key in ids] if kind == "entity_selection" else []
    board_interaction = dict(request_id=request["request_id"], selected_or_acting_entity_ids=selected,
                             legal_candidate_refs=refs)
    strict_board = tactical_holds or pair or normal
    if strict_board:
        board_interaction.update(measurement_overlays=[], path_overlays=[])
    compare_board = matches if strict_board else fields
    require(matches(meta["lifecycle_status"], status)
            and matches(pending, dict(request, schema_version="decision-request-view-v6-viewer-identities",
                        is_parameterized=reaction, interaction=interaction))
            and fields(interaction, dict(interaction_kind=kind,
                       submission_kind="parameterized" if reaction else "finite",
                       proposal_kind=TARGET if reaction else None, selected_entity_ids=selected))
            and interaction["constraints"]["candidate_option_ids"] == ids
            and compare_board(view["battlefield_view"]["interaction"], board_interaction), "mismatched pending offer")
    return row, request, groups


def tactical_card(key, source, owner):
    require(key in TACTICAL and re.fullmatch("view-result-" + fresh.SHA, source), "invalid Tactical card")
    return dict(player_id=owner, mode="tactical", secondary_mission_id=key, status="active", battle_round=1,
                source_result_id=source, selection_payload=None, discarded_result_id=None, scored_transaction_id=None)


def active_cards(cards, viewer, owner):
    active = {}
    for card in cards:
        key, source = card["secondary_mission_id"], card["source_result_id"]
        expected = dict(tactical_card(key, source, owner), hidden=False)
        if viewer == owner and card["selection_payload"] is not None:
            # Core can mark an ineligible option resolved before asking for input.
            require(key in ("cleanse", "plunder"), "unexpected owner selection")
            expected["selection_payload"] = selection()
        require(digest(card) == digest(expected), "unexpected active card or selection data")
        active[key] = source
    require(len(active) == 2 and list(active) == sorted(active), "duplicate or unordered Tactical cards")
    return active


def selection():
    return dict(tempting_objective_id=None, beacon_unit_instance_id=None, guarded_objective_unit_ids=[],
                resolved_guard_objective_ids=[], when_drawn_resolved=True, guard_selection_battle_round=None,
                resolved_objective_control_record_ids=[])


def new_orders_catalog(request):
    # The decline sorts before both targets. Only the targets carry the catalog.
    options = request["options"]
    require(len(options) == 3 and options[0]["option_id"] == DECLINE
            and options[1]["payload"]["submission_kind"] == ORDERS, "wrong New Orders options")
    return options[1]["payload"]["catalog_record"]


def new_orders_offer(request, turn, active):
    owner = turn["player_id"]
    context = request["payload"]["stratagem_context"]
    window = context["timing_window_id"]
    catalog = new_orders_catalog(request)
    record = catalog["record_id"]
    require(re.fullmatch("view-window-" + fresh.SHA, window) and re.fullmatch("view-record-" + fresh.SHA, record)
            and digest(context) == digest(dict(turn, active_player_id=owner, trigger_kind="start_phase",
                                               timing_window_id=window)), "wrong Command opportunity")
    target = dict(target_kind="tactical_secondary_card", target_policy_id="active_tactical_secondary_card",
                  enumerable=True, required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    policy = dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                  once_per_battle=True, once_per_target_per_phase=False, allow_battle_shocked_targets=False)
    definition = dict(stratagem_id="new-orders", name="New Orders", handler_id="core:new-orders",
        source_id="gw-11e-core-stratagems:core:new-orders", command_point_cost=1, category="strategic_ploy",
        when_descriptor="command phase tactical secondary mission step",
        target_descriptor="one active tactical secondary mission card",
        effect_descriptor="discard the card and draw a replacement",
        restrictions_descriptor="chapter approved tactical mission support",
        timing=dict(phase="command", trigger_kind="start_phase", timing_window_id=None), target_spec=target,
        restriction_policy=policy, effect_payload=None, eligible_roll_types=[])
    require(digest(catalog) == digest(dict(definition=definition, record_id=record, availability_kind="core",
                                           detachment_id=None, disabled=False)), "invalid Command catalog")
    options = [dict(option_id=DECLINE, label="Decline Stratagem Window", payload=dict(submission_kind=DECLINE))]
    for card in active:
        binding = dict(target_kind="tactical_secondary_card", target_player_id=owner,
                       target_unit_instance_id=None, target_secondary_mission_id=card)
        payload = dict(submission_kind=ORDERS, context=context, catalog_record=catalog, target_binding=binding,
                       effect_selection=None)
        options.append(dict(option_id="use-stratagem:new-orders:target:" + card, label="New Orders", payload=payload))
    return dict(stratagem_context=context, finite=True), options


def mission_offer(request, turn, active, *, objective=GUARD_OBJECTIVES[0], assigned=()):
    kind, card = request["decision_type"], request["payload"]["secondary_mission_id"]
    require(card in active, "follow-up does not match active cards")
    payload = dict(turn, secondary_mission_id=card, secret=kind != TEMPT)
    owner = turn["player_id"]
    units = (DEEP, SCOUT[A]) if owner == A else (SCOUT[B],)
    if kind == TEMPT:
        require(card == "a-tempting-target", "wrong public mission")
        payload["actor_player_id"] = B if owner == A else A
        objectives = [LAYOUT + "-" + suffix for suffix in ("central-01", "central-02", "expansion-01", "expansion-02")]
        rows = [("tempting:" + obj, "Select " + obj, dict(objective_id=obj)) for obj in objectives]
    elif kind == BEACON:
        require(card == "beacon", "wrong private mission")
        rows = [("beacon:" + unit, "Beacon " + unit, dict(unit_instance_id=unit)) for unit in units]
    elif kind == GUARD:
        require(card == "burden-of-trust", "wrong private mission")
        obj = objective
        payload["objective_id"] = obj
        rows = [("skip:" + obj, "Skip " + obj, dict(skip=True))]
        rows.extend((f"guard:{obj}:{unit}", f"Guard {obj} with {unit}", dict(skip=False, unit_instance_id=unit))
                    for unit in units if unit not in assigned)
    else:
        discard = card in ("a-grievous-blow", "bring-it-down")
        require(kind == WHEN_DRAWN and (discard or card in ("behind-enemy-lines", "forward-position")
                or set(active) == {"cleanse", "plunder"}), "wrong private mission")
        payload["active_player_id"] = owner
        rows = [(f"{action}:{card}", f"{action.title()} {card}", dict(action=action))
                for action in ("keep", "discard" if discard else "shuffle")]
    payload["legal_option_ids"] = [key for key, _, _ in rows]
    # DecisionRequest sorts options by ID after the mission declares its payload.
    # Interaction candidates follow that same sorted order. Never reorder the received data.
    rows.sort(key=lambda row: row[0])
    return payload, [dict(option_id=key, label=label, payload=dict(payload, **extra)) for key, label, extra in rows]


def followup_offer(status, view, active, resolved):
    owner = view["active_player_id"]
    opponent = B if owner == A else A
    pending = view["pending_decision"]
    viewer, kind, key = view["viewer_player_id"], pending["decision_type"], pending["request_id"]
    hidden = kind == HIDDEN
    refs = []
    if viewer == owner:
        # On the stationary Standard fixture these cards have an outstanding
        # choice before New Orders. Only the owner can inspect the private one.
        optional = OPTIONAL.copy()
        if set(active) == {"cleanse", "plunder"}:
            optional.update(active)
        missions = {"a-tempting-target": TEMPT, "beacon": BEACON, "burden-of-trust": GUARD}
        unresolved = [card for card in active if card in optional and card not in resolved]
        first = next((missions[key] for key in active if key in missions), ORDERS)
        require(kind == (WHEN_DRAWN if unresolved else first)
                and (not unresolved or pending["payload"]["secondary_mission_id"] == unresolved[0]),
                "inconsistent first follow-up")
    if hidden:
        require(viewer == opponent and key == "hidden-request", "wrong redacted player or placeholder")
        actor, ui, options, payload = None, None, [], dict(secret=True, hidden=True)
    else:
        actor = opponent if kind == TEMPT else owner
        require(kind in (ORDERS, TEMPT, BEACON, GUARD, WHEN_DRAWN) and re.fullmatch("view-request-" + fresh.SHA, key)
                and (viewer == owner or kind in (ORDERS, TEMPT)), "wrong follow-up visibility")
        turn = dict(game_id=view["game_id"], player_id=owner, battle_round=1, phase="command")
        reader = new_orders_offer if kind == ORDERS else mission_offer
        payload, options = reader(pending, turn, active)
        ui = pending["interaction"]
        ids = [option["option_id"] for option in options]
        fixed_interaction(ui, [], ids, False, followup=kind)
        if kind == BEACON:
            refs = [dict(reference_kind="decision_option", reference_id=key_id) for key_id in ids]
    expected = dict(schema_version="decision-request-view-v6-viewer-identities", request_id=key,
                    decision_type=kind, actor_id=actor, options=options, payload=payload,
                    is_parameterized=False, interaction=ui)
    lifecycle = dict(actor_id=actor, decision_type=kind, stage="battle", status_kind="waiting_for_decision",
                     pending_request_id=None if hidden else key, message=None, payload=None)
    battlefield = dict(request_id=key, selected_or_acting_entity_ids=[], legal_candidate_refs=refs,
                       measurement_overlays=[], path_overlays=[])
    require(digest(pending) == digest(expected) and digest(status) == digest(lifecycle)
            and digest(view["battlefield_view"]["interaction"]) == digest(battlefield),
            "inconsistent follow-up or exposed private data")


def turn_index(turn):
    return (turn["battle_round"] - 1) * len(PLAYERS) + PLAYERS.index(turn["active_player_id"])


def battle_start(take, unique, game, current, groups, *, full_round):
    turn = dict(game_id=game, active_player_id=A, battle_round=1)
    if full_round:
        turn_start_evidence(take, unique, turn, current, groups)
    else:
        evidence = take("primary_turn_start_evidence_recorded")
        require(fields(evidence, turn) and fields(evidence["primary_rules_unit_turn_start_snapshot"], turn)
                and matches(current["turn"][0], evidence["primary_rules_unit_turn_start_snapshot"]),
                "wrong first turn evidence")
    gate = take("setup_completion_gate_passed")
    start = take("battle_started")
    report = gate["setup_legality_report"]
    ready = report["readiness_snapshot"]
    require(fields(gate, dict(game_id=game, setup_step=PREBATTLE))
            and fields(report, dict(is_legal=True, violations=[]))
            and fields(ready, dict(game_id=game, current_setup_step=PREBATTLE, placed_model_count=13,
                       unarrived_reserve_unit_count=1, redeploy_next_player_id=None, prebattle_next_player_id=None))
            and fields(start, dict(turn, completed_setup_step=PREBATTLE, first_battle_phase="command",
                       ruleset_descriptor_hash=current["rules"], turn_order=list(PLAYERS),
                       setup_legality_report=report, readiness_snapshot=ready))
            and matches(take("setup_step_completed"), dict(turn, stage="battle", step=PREBATTLE,
                        next_setup_step=None, battle_phase="command")), "wrong setup completion or battle start")
    if full_round:
        round_window(take, unique, game, 1, "start_battle_round")
        start_window(take, unique, turn)
        start_window(take, unique, turn, "command")
    else:
        for trigger in ("start_battle_round", "start_turn", "start_phase"):
            opened = take("timing_window_opened")
            window = opened["timing_window"]
            unique(window["window_id"], "window")
            require(fields(window, dict(turn, phase="command" if trigger == "start_phase" else None))
                    and window["descriptor"]["trigger_kind"] == trigger and opened["resolution_order"] == []
                    and matches(take("timing_window_resolved"), opened), "wrong opening timing window")
    command_start(take, turn, current["cp"])
    return turn


def command_gain(player, number, active):
    return dict(player_id=player, battle_round=number, source_kind="command_phase_start",
                source_id=f"gw-11e-core-rules:command-phase:gain-core-cp:round-{number:02d}:active-{active}")


def command_start(take, turn, ledgers):
    phase = dict(turn, phase="command")
    active = turn["active_player_id"]
    index = turn_index(turn)
    number = turn["battle_round"]
    for kind in ("command_phase_start_synchronous_hooks_completed", "command_phase_start_effect_pass_completed",
                 "command_phase_start_boundary_completed"):
        require(fields(take(kind), phase), "wrong Command start")
    gains = [take("command_points_gained") for _ in PLAYERS]
    for player, ledger, gain in zip(PLAYERS, ledgers, gains, strict=True):
        tx = ledger["transactions"][index]
        source = command_gain(player, number, active)
        expected = dict(source, transaction_id=tx["transaction_id"], amount=1, cap_exempt=True)
        require(tx["transaction_id"].strip() and digest(tx) == digest(expected)
                and digest(gain) == digest(dict(source, requested_amount=1, applied_amount=1, status="applied",
                                          transaction=tx, capped_reason=None)), "wrong Command CP gain")
    ids = [tx["transaction_id"] for ledger in ledgers for tx in ledger["transactions"][:index + 1]]
    require(len(set(ids)) == len(ids)
            and matches(take("command_step_started"), dict(phase, command_point_gains=gains))
            and matches(take("command_phase_scoring_hooks_resolved"),
                        dict(phase, timing="command_step_after_cp_before_battle_shock")), "wrong Command step")


def scoring_checkpoint(take, phase, record, *, cards, boundary="ordinary"):
    scoring = take("primary_scoring_commit_checkpoint_recorded")
    owner = phase["active_player_id"]
    checkpoint = scoring["checkpoint"]
    private = {"active_secondary_mission_card_jsons", "completed_mission_action_state_jsons",
               "primary_unit_destruction_state_jsons", "starting_strength_record_jsons"}
    require(matches(scoring, dict(checkpoint=checkpoint, scoring_player_id=owner, scoring_boundary_kind=boundary,
                    objective_control_record_id=record)) and private.isdisjoint(checkpoint)
            and fields(checkpoint, dict(phase, schema_version="primary-mission-boundary-checkpoint-v1", player_id=owner,
                       boundary_kind="primary_scoring_commit", active_secondary_mission_ids=cards,
                       active_primary_marker_jsons=[])), "wrong player or private scoring checkpoint")


def battle_shock(take, phase, *, defenders=5, a_scouts=5):
    owner = phase["active_player_id"]
    candidates = []
    units = ((DEEP, 3, None), (SCOUT[A], 5, None), (VEHICLE, 1, 12)) if owner == A else ((SCOUT[B], 5, None),)
    for unit, size, wounds in units:
        current = a_scouts if unit == SCOUT[A] else defenders if unit == SCOUT[B] else size
        if not current:
            continue
        strength = dict(player_id=owner, unit_instance_id=unit, starting_model_count=size, current_model_count=current,
                        single_model_starting_wounds=wounds, single_model_wounds_remaining=wounds,
                        is_below_starting_strength=current < size, is_at_half_strength=False, is_below_half_strength=False)
        candidates.append(dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                               eligibility_reasons=[], forced_test_applications=[], below_half_strength_context=strength))
    snapshot = dict(phase, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=candidates)
    done = dict(phase, battle_shock_test_count=0, battle_shock_results=[], completed_battle_shock_test_request_ids=[])
    require(digest(take("battle_shock_step_snapshot_created")) == digest(snapshot)
            and digest(take("battle_shock_step_completed")) == digest(done),
            "unexpected Battle-shock inventory or test")


def command_end(take, unique, turn, viewer, *, full_round, check_record=True, defenders=5, a_scouts=5):
    phase = dict(turn, phase="command")
    battle_shock(take, phase, defenders=defenders, a_scouts=a_scouts)
    command_to_movement(take, unique, turn, viewer, full_round=full_round, check_record=check_record)


def command_to_movement(take, unique, turn, viewer, *, full_round, check_record=True):
    phase = dict(turn, phase="command")

    def window(trigger, name):
        opened = open_window(take, unique, turn, trigger, name, check_descriptor=full_round)
        require(digest(take("timing_window_resolved")) == digest(opened), "unexpected Command or Movement timing")

    window("during_phase", "command")
    control = take("end_boundary_objective_control_determined")
    require(isinstance(control["record_ids"], list) and len(control["record_ids"]) == 1, "missing control record")
    record = control["record_ids"][0]
    require(record.strip() and matches(control, dict(game_id=turn["game_id"], battle_round=turn["battle_round"],
            phase="command", record_ids=[record], source_rule_id=CONTROL)), "wrong objective control")
    if check_record:
        unique(record, "record")
    window("end_phase", "command")
    # Only the active player sees the commit. Unstoppable Force has a
    # Command boundary in rounds two through four on the Standard mission.
    if viewer == turn["active_player_id"] and (viewer == A or 2 <= turn["battle_round"] <= 4):
        scoring_checkpoint(take, phase, record, cards=FIXED_CARDS[A])
    require(matches(take("battle_phase_completed"), dict(turn, completed_phase="command", next_phase="movement",
                    phase_body_status="command_phase_complete")), "wrong phase transition")
    window("start_phase", "movement")
    require(matches(take("movement_phase_entered"), dict(turn, phase="movement")), "wrong Movement entry")


def movement_effect(take, game, index, result, *, battle_round):
    selected = result["payload"]
    effect = dict(game_id=game, active_player_id=result["actor_id"], phase="movement", battle_round=battle_round,
                  request_id=result["request_id"], result_id=result["result_id"])
    if index in ACTION_STOPS:
        expected = dict(effect, **selected, phase_body_status="activation_complete")
        require(digest(take("movement_activation_completed")) == digest(expected), "unexpected movement or activation")
    else:
        expected = dict(effect, source_rule_id=RULE, phase_body_status="unit_selected",
                        unit_instance_id=selected["unit_instance_id"], unit_location=selected["unit_location"])
        require(digest(take("movement_unit_selected")) == digest(expected), "wrong Movement unit selection")


def end_control(take, unique, game, phase, *, battle_round=1):
    control = take("end_boundary_objective_control_determined")
    ids = control["record_ids"]
    require(isinstance(ids, list) and len(ids) == 1 and matches(control, dict(game_id=game, battle_round=battle_round,
            phase=phase, record_ids=ids, source_rule_id=CONTROL)), "wrong objective control boundary")
    unique(ids[0], "record")
    return ids[0]


def open_window(take, unique, turn, trigger, phase=None, *, check_descriptor=True):
    opened = take("timing_window_opened")
    window = opened["timing_window"]["window_id"]
    unique(window, "window")
    edge = trigger.split("_")[0]
    round_edge = trigger in ("start_battle_round", "end_battle_round")
    prefix = f"timing-window:{turn['game_id']}:round-{turn['battle_round']:02d}"
    prefix += ":battle-round" if round_edge else f":turn:{turn['active_player_id']}"
    if phase:
        prefix += ":phase:" + phase
    step = "battle_round" if round_edge else phase or "player_turn"
    rule = "core-rules-lifecycle-timing"
    if trigger == "during_phase":
        edge, step, rule = "abilities", "command_abilities", "rule:08:08.04:1"
    descriptor_id = opened["timing_window"]["descriptor"]["descriptor_id"]
    require(descriptor_id.strip() and (not check_descriptor or descriptor_id == f"{prefix}:{edge}:descriptor"),
            "wrong timing descriptor")
    descriptor = dict(descriptor_id=descriptor_id, phase=phase, trigger_kind=trigger,
                      source_rule_id=rule, source_step=step, metadata=None)
    timing = dict(turn, phase=phase, descriptor=descriptor, window_id=window, trigger_event_id=None)
    order = ["non_mission_rules", "mission_rules"] if edge == "end" else []
    require(digest(opened) == digest(dict(timing_window=timing, resolution_order=order)), "wrong boundary timing")
    return opened


def start_window(take, unique, turn, phase=None):
    opened = open_window(take, unique, turn, "start_phase" if phase else "start_turn", phase)
    require(digest(take("timing_window_resolved")) == digest(opened), "wrong start window resolution")


def round_window(take, unique, game, number, trigger):
    # Both round boundaries use the first player in the turn order.
    turn = dict(game_id=game, battle_round=number, active_player_id=A)
    opened = open_window(take, unique, turn, trigger)
    require(digest(take("timing_window_resolved")) == digest(opened), "wrong round window resolution")


def overwatch_window(take, unique, game, owner, *, catalog_id, battle_round):
    turn = dict(game_id=game, battle_round=battle_round, active_player_id=owner)
    # The count covers only the active player's reserves.
    done = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=1 if owner == A and battle_round == 1 else 0)
    require(digest(take("move_units_completed")) == digest(done), "wrong Movement completion")
    end_control(take, unique, game, "movement", battle_round=battle_round)
    opened = open_window(take, unique, turn, "end_phase", "movement")
    opening = take("reaction_window_opened")
    request = take("decision_requested")
    proposal = request["payload"]["proposal_request"]
    overwatch_offer(request, game, proposal, owner=owner, battle_round=battle_round)
    reaction = request["payload"]["reaction_window"]
    unique(reaction["timing_window"]["window_id"], "window")
    # All reactions reference the same Core catalog entry within this viewer's stream.
    if owner == A and battle_round == 1:
        catalog_id = proposal["catalog_record"]["record_id"]
        unique(catalog_id, "record")
    else:
        require(proposal["catalog_record"]["record_id"] == catalog_id, "changed Fire Overwatch catalog record")
    require(matches(opening, dict(request_id=request["request_id"], reaction_window=reaction,
                    parent_phase="movement", parent_step=STEP)), "wrong Overwatch parent or request")
    return request, opened, catalog_id


def after_overwatch(take, unique, turn, request, movement_window):
    record = take("decision_recorded")
    key, result_id = request["request_id"], record["result"]["result_id"]
    unique(key, "request")
    unique(record["record_id"], "record")
    unique(result_id, "result")
    actor = request["actor_id"]
    result = dict(request_id=key, result_id=result_id, actor_id=actor, decision_type=REACTION,
                  selected_option_id="submit_parameterized_payload",
                  payload=dict(submission_kind="decline_stratagem_window"))
    expected = dict(record_id=record["record_id"], request=request, result=result)
    require(digest(record) == digest(expected), "expected one free decline of the issued Fire Overwatch")
    reaction = request["payload"]["reaction_window"]
    declined = dict(turn, phase="movement", player_id=actor, trigger_kind="end_phase", decision_type=REACTION,
                    request_id=key, result_id=result_id, timing_window_id=reaction["timing_window"]["window_id"])
    resumed = dict(reaction_window=reaction, parent_phase="movement", parent_step=STEP, decision_record=record)
    require(digest(take("stratagem_window_declined")) == digest(declined)
            and digest(take("reaction_window_resolved")) == digest(resumed)
            and digest(take("reaction_parent_resumed")) == digest(resumed)
            and digest(take("timing_window_resolved")) == digest(movement_window), "wrong Overwatch resumption")
    transition = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(take("battle_phase_completed")) == digest(transition), "wrong Movement to Shooting transition")
    start_window(take, unique, turn, "shooting")
    return take("decision_requested")


def empty_fight_step(take, turn, event, step):
    row = take(event)
    owner = turn["active_player_id"]
    state = row["fight_phase_state"]
    complete = event == "fight_phase_completed"
    status = "fight_phase_complete" if complete else event
    steps = ("start", "pile_in", "fight", "consolidate", "end")
    index = steps.index(step)
    states = [dict(step=name, status="complete" if complete or i < index else "active" if i == index else "pending")
              for i, name in enumerate(steps)]
    continuations = {"pending_completed_attack_sequence", "forced_activation_context", "suspended_state"}
    empty = dict(engaged_at_fight_step_start_unit_ids=[], activation_selections=[], selected_to_fight_unit_ids=[],
                 passed_player_ids=[], eligible_passes=[], resolved_interrupts=[])
    require(matches(row, dict(turn, phase="fight", phase_body_status=status, fight_phase_state=state))
            and fields(state, dict(active_player_id=owner, battle_round=turn["battle_round"], current_step=step,
                       phase_complete=complete,
                       step_states=states, active_activation=None, attack_sequence=None,
                       allocated_model_ids_this_phase=[], overrun_pile_in_completed_activation_result_ids=[]))
            and continuations.isdisjoint(state) and fields(state["fight_order_state"], empty),
            "unexpected Fight step, activation or attack")
    # FightMovementStepState sorts completed player IDs even on B's turn.
    # The next player, in contrast, still follows the active turn.
    order = sorted(PLAYERS)
    for move in ("pile_in", "consolidate"):
        players = order if steps.index(move) < index else []
        require(matches(state[move + "_state"], dict(step=move, next_player_id=owner, completed_player_ids=players,
                        completed_unit_ids=[])), "unexpected Fight movement")


def stationary_rows(memberships, groups, *, changed, arrived=False, losses=False):
    # Verify positions without inferring proximity. Only the mover and a
    # defending squad with recorded casualties can change their witnesses.
    terrain = {f"{LAYOUT}-terrain-area-{n:02d}" for n in (1, 2, 3, 4, 6, 8, 9, 11, 13, 14, 15, 16)}
    terrain.update(f"{LAYOUT}-logical-terrain-contact-icon-{n:02d}" for n in (1, 3))
    unchanged = []
    for row in memberships:
        unit = row["rules_unit_instance_id"]
        models = [] if unit == VEHICLE and not arrived else groups[unit]
        components = row["component_memberships"]
        require(isinstance(components, list) and len(components) == 1, "wrong turn-start component count")
        areas = components[0]["logical_terrain_area_ids"]
        witnesses = components[0]["objective_marker_witnesses"]
        require(areas == sorted(set(areas)) and set(areas) <= terrain and isinstance(witnesses, list)
                and (models or not areas and not witnesses), "wrong turn-start position evidence")
        markers = [w["objective_marker_id"] for w in witnesses]
        require(markers == sorted(set(markers)) and set(markers) <= set(GUARD_OBJECTIVES),
                "wrong turn-start objective markers")
        for witness in witnesses:
            ids = witness["model_instance_ids"]
            require(set(witness) == {"objective_marker_id", "model_instance_ids"} and ids and ids == sorted(set(ids))
                    and set(ids) <= set(models), "wrong turn-start objective witnesses")
        require(matches(row, dict(rules_unit_instance_id=unit, component_memberships=[
                dict(unit_instance_id=unit, evaluated_model_instance_ids=models,
                     logical_terrain_area_ids=areas, objective_marker_witnesses=witnesses)])),
                "wrong turn-start component evidence")
        unchanged.append(unit if unit == changed or losses and unit == SCOUT[B] else row)
    return unchanged


def turn_start_evidence(take, unique, turn, current, groups, *, scout_moved=False, survivors=None):
    evidence = take("primary_turn_start_evidence_recorded")
    turns = current["turn"]
    snapshot = turns[turn_index(turn)]
    owner = turn["active_player_id"]
    objective = evidence["primary_objective_turn_start_state"]
    control = objective["source_objective_control_record"]
    unique(control["record_id"], "record")
    require(matches(evidence, dict(turn, primary_objective_turn_start_state=objective,
                    primary_rules_unit_turn_start_snapshot=snapshot))
            and fields(objective, dict(turn, player_id=owner)) and fields(control, dict(turn, phase="command",
                       timing="turn_start")) and fields(snapshot, turn)
            and snapshot["snapshot_id"].strip() and len({row["snapshot_id"] for row in turns}) == len(turns),
            "wrong turn-start evidence")
    memberships = snapshot["rules_unit_memberships"]
    # A Normal Move can change only the moving squad's position witnesses
    # between its own turn start and the next player's turn start.
    previous = turns[max(0, turn_index(turn) - 1)]["rules_unit_memberships"]
    require(isinstance(memberships, list) and sorted(row["rules_unit_instance_id"] for row in memberships) == sorted(groups),
            "changed turn-start units")
    arrived = turn_index(turn) >= 3
    living = groups if survivors is None else {**groups, SCOUT[B]: survivors}
    if "a_survivors" in current and current["a_survivors"] != groups[SCOUT[A]]:
        require(turn_index(turn) == 2 and not scout_moved, "unexpected turn for return losses")
        after = {**living, SCOUT[A]: current["a_survivors"]}
        require(matches(stationary_rows(memberships, after, changed=SCOUT[A]),
                        stationary_rows(previous, living, changed=SCOUT[A])), "changed units after return fire")
        return
    if scout_moved or turn_index(turn) == 3:
        require(not scout_moved or turn_index(turn) == 1 or (turn_index(turn) == 2 and survivors is None),
                "unexpected Scout move")
        previous_owner = B if owner == A else A
        changed = SCOUT[previous_owner] if scout_moved else VEHICLE
        # Casualties change B's membership only on the first handoff. At
        # vehicle arrival both snapshots must contain the same survivors.
        before = groups if scout_moved else living
        losses = living[SCOUT[B]] != before[SCOUT[B]]
        require(matches(stationary_rows(memberships, living, changed=changed, arrived=arrived, losses=losses),
                        stationary_rows(previous, before, changed=changed, losses=losses)), "changed stationary units")
        return
    require(matches(memberships, previous), "changed turn-start units")
    for row in memberships:
        unit = row["rules_unit_instance_id"]
        components = row["component_memberships"]
        require(len(components) == 1 and fields(components[0], dict(unit_instance_id=unit,
                       evaluated_model_instance_ids=[] if unit == VEHICLE and not arrived else living[unit])),
                "changed turn-start models")


def after_shooting(take, unique, game, viewer, request, current, groups, *, owner, scout_moved=False, battle_round=1,
                   survivors=None):
    # A's Scouts fired only in round one. All three units can be skipped after arrival.
    choice = shooting_offer(request, game, owner=owner, battle_round=battle_round,
                            scouts_complete=owner == A and battle_round == 1 and survivors is not None)
    finite_answer(take, unique, request, required=choice["option_id"])
    done = dict(choice["payload"])
    del done["submission_kind"]
    require(digest(take("shooting_phase_completion_declared")) == digest(done)
            and digest(take("shooting_phase_completed")) == digest(dict(done, phase_body_status="complete")),
            "wrong skipped Shooting units")
    turn = dict(game_id=game, battle_round=battle_round, active_player_id=owner)
    return shooting_boundaries(take, unique, turn, viewer, current, groups, scout_moved=scout_moved, survivors=survivors)


def shooting_boundaries(take, unique, turn, viewer, current, groups, *, scout_moved=False, survivors=None):
    game, battle_round, owner = turn["game_id"], turn["battle_round"], turn["active_player_id"]
    following = dict(turn, active_player_id=B) if owner == A else dict(turn, active_player_id=A,
                                                                      battle_round=battle_round + 1)
    for phase, next_phase in (("shooting", "charge"), ("charge", "fight"), ("fight", "command")):
        end_control(take, unique, game, phase, battle_round=battle_round)
        opened = open_window(take, unique, turn, "end_phase", phase)
        if phase == "fight":
            empty_fight_step(take, turn, "fight_phase_completed", "end")
        require(digest(take("timing_window_resolved")) == digest(opened), "wrong phase resolution")
        if phase == "fight":
            # Turn-end control is distinct from Fight-end control. Only the owner sees this commit.
            control = end_control(take, unique, game, "fight", battle_round=battle_round)
            opened = open_window(take, unique, turn, "end_turn")
            if survivors is not None and "result" not in current and current["request"]["decision_type"] == COHERENCY:
                # Core suspends this boundary before the owner's mission commit.
                current["suspended_boundary"] = control, opened
                return None
            if viewer == owner:
                scoring_checkpoint(take, dict(turn, phase="fight"), control, cards=FIXED_CARDS[A])
            require(digest(take("timing_window_resolved")) == digest(opened), "wrong turn resolution")
            if owner == B:
                if battle_round == 5:
                    terminal_events(take, unique, turn, viewer, control, current["result"])
                    return None
                round_window(take, unique, game, battle_round, "end_battle_round")
            turn_start_evidence(take, unique, following, current, groups, scout_moved=scout_moved, survivors=survivors)
            turn = following
        transition = dict(turn, completed_phase=phase, next_phase=next_phase,
                          phase_body_status=phase + "_phase_complete")
        require(digest(take("battle_phase_completed")) == digest(transition), "wrong automatic phase transition")
        if next_phase == "command":
            if owner == B:
                round_window(take, unique, game, turn["battle_round"], "start_battle_round")
            start_window(take, unique, turn)
        start_window(take, unique, turn, next_phase)
        if next_phase == "charge":
            require(matches(take("charge_phase_completed"), dict(turn, phase="charge", skipped_unit_ids=[],
                            phase_body_status="charge_phase_complete")), "unexpected Charge")
        elif next_phase == "fight":
            for event, step in (("fight_phase_started", "pile_in"), ("pile_in_step_completed", "fight"),
                                ("fight_step_completed", "consolidate"), ("consolidate_step_completed", "end")):
                empty_fight_step(take, turn, event, step)
    command_start(take, following, current["cp"])
    return following


def viewer_delta(session, old, current=None):
    game = session.removeprefix("session-")
    viewer = old["viewer"]
    query = urlencode(dict(cursor=old["cursor"], limit=500))
    delta = fresh.get(viewer, f"/sessions/{session}/events?{query}")
    events = delta["events"]
    if current is None:
        current = dict(revision=delta["to_revision"], projection=delta["projection_state_hash"],
                       cursor=delta["next_cursor"])
    expected = dict(schema_version="event-delta-v6-viewer-identities", session_id=session, game_id=game,
                    visibility_role="player", from_revision=old["revision"], to_revision=current["revision"],
                    projection_state_hash=current["projection"], supplied_cursor=old["cursor"],
                    next_cursor=current["cursor"], has_more=False, resync_required=False, resync_reason=None,
                    command_id=None)
    limits = ("retention_limit", "revision_retention_limit")
    require(set(delta) == {*expected, "events", *limits}
            and all(type(delta[key]) is int and delta[key] > 0 for key in limits)
            and ("limits" not in current or fields(delta, current["limits"]))
            and fields(delta, expected) and type(delta["from_revision"]) is type(delta["to_revision"]) is int
            and re.fullmatch(CURSOR, current["cursor"]) and current["cursor"] != old["cursor"]
            and re.fullmatch(fresh.SHA, current["projection"])
            and isinstance(events, list) and 0 < len(events) == current["revision"] - old["revision"]
            and len(events) <= min(delta[key] for key in limits), "incomplete or stale history")
    return events, dict(viewer=viewer, cursor=current["cursor"], revision=current["revision"])


def collect_overwatch(saved, *, stop_at_a=False):
    # Core expires old cursors before the end of the round. Read each player's
    # deltas while play is paused. Keep private events only in this process.
    session, baseline = validate_receipt(saved, fixed=True, draw=False, pair=True)
    parts = {player: ([], baseline[player]) for player in PLAYERS}
    for actor, prompt in ((B, "A's unanswered Fire Overwatch in round one"),
                          (A, "the final verification stop")):
        for viewer in PLAYERS:
            prior, start = parts[viewer]
            events, anchor = viewer_delta(session, start)
            offer = events[-1]
            require(offer["event_type"] == "decision_requested" and fields(offer["payload"],
                    dict(actor_id=actor, decision_type=REACTION)), "expected unanswered Fire Overwatch")
            parts[viewer] = (prior + events, anchor)
        input(f"Both views captured. Continue play, then press Enter at {prompt}. ")
        if stop_at_a:
            break
    return parts


def viewer_stream(session, old, current, lengths, *, seen=None):
    prior, start = old.get("prior_events", ([], old))
    require(start["viewer"] == old["viewer"] == current["viewer"], "wrong viewer checkpoint")
    tail, _ = viewer_delta(session, start, current)
    events = prior + tail
    require(len(events) in lengths and len(events) == current["revision"] - old["revision"],
            "incomplete or stale history")
    if seen is None:
        seen = set()

    def unique(key, family):
        require(re.fullmatch(f"view-{family}-" + fresh.SHA, key) and key not in seen, "missing or repeated viewer alias")
        seen.add(key)

    stream = iter(enumerate(events, old["revision"] + 1))

    def take(kind, *, with_id=False, with_event=False):
        number, event = next(stream, (None, None))
        require(event is not None, "incomplete visible history")
        unique(event["event_id"], "event")
        require(set(event) == {"sequence_number", "event_id", "event_type", "payload"}
                and type(event["sequence_number"]) is int and event["sequence_number"] == number
                and event["event_type"] == kind, "unexpected public event or sequence")
        if with_event:
            return event
        if with_id:
            return event["event_id"], event["payload"]
        return event["payload"]

    return stream, take, unique


def finite_record(take, unique, request, *, required=None):
    key = request["request_id"]
    unique(key, "request")
    record = take("decision_recorded")
    result = record["result"]
    unique(record["record_id"], "record")
    unique(result["result_id"], "result")
    chosen = result["selected_option_id"]
    offered = {option["option_id"]: option["payload"] for option in request["options"]}
    require(chosen in offered and (required is None or chosen == required), "unexpected finite answer")
    expected_result = dict(result_id=result["result_id"], request_id=key, selected_option_id=chosen,
                           actor_id=request["actor_id"], decision_type=request["decision_type"], payload=offered[chosen])
    require(digest(record) == digest(dict(record_id=record["record_id"], request=request, result=expected_result)),
            "answer did not match this player's offer")
    return record


def finite_answer(take, unique, request, *, required=None):
    return finite_record(take, unique, request, required=required)["result"]


def movement_history(take, unique, game, groups, request, answers, *, owner=A, decline=False, catalog_id=None,
                     normal_first_group=None, battle_round=1, first_unit=None):
    request, selections = movement_choices(take, unique, game, groups, request, answers, owner=owner,
                                           normal_first_group=normal_first_group, battle_round=battle_round,
                                           first_unit=first_unit)
    if request is None:
        request, opened, catalog_id = overwatch_window(take, unique, game, owner, catalog_id=catalog_id,
                                                       battle_round=battle_round)
        if decline:
            turn = dict(game_id=game, active_player_id=owner, battle_round=battle_round)
            request = after_overwatch(take, unique, turn, request, opened)
    return request, selections, catalog_id


def movement_choices(take, unique, game, groups, request, answers, *, owner, battle_round, normal_first_group=None,
                     first_unit=None):
    # Count finite selections and actions. Scout proposals use the same viewer stream and alias set.
    if first_unit is None:
        first_unit = SCOUT[owner]
    selections = []
    last = 9 if owner == A else 5
    for index in range(4, 4 + answers):
        if index == 5 and normal_first_group is not None:
            require(battle_round == 1 and selections == [SCOUT[owner]], "wrong Scout activation")
            scout_normal(take, unique, game, groups, request, normal_first_group, owner=owner)
            # B has no second unit. Move Units completes before the next request.
            request = None if index == last else take("decision_requested")
            continue
        movement_offer(request, game, groups, index, selections, owner=owner, battle_round=battle_round)
        action = index in ACTION_STOPS
        required = HOLD if action else first_unit if index == 4 else None
        result = finite_answer(take, unique, request, required=required)
        if not action:
            selections.append(result["selected_option_id"])
        movement_effect(take, game, index, result, battle_round=battle_round)
        request = None if index == last else take("decision_requested")
    return request, selections


def scout_paths(members, first_group, rejected, *, owner):
    if owner == B:
        require(first_group in (SCOUT[A], DEEP), "wrong layout for B's Normal Move")
        distance = 1 if first_group == DEEP else 1.5
        paths = []
        for i, model in enumerate(members):
            start = fresh.pose(B, i)
            point = start["position"]
            end = dict(start, position=dict(point, x=point["x"] - distance))
            poses = [start, end]
            if rejected and i == 0:
                poses.insert(1, dict(position=dict(x=13, y=1, z=0), facing=dict(degrees=180)))
            paths.append(dict(model_id=model, poses=poses))
        return paths
    if first_group in (PAIR_RANGE, PAIR_COHERENCY):
        require(not rejected, "unexpected rifle range retry")
        return [dict(model_id=model, poses=[dict(position=dict(x=x, y=y, z=0), facing=dict(degrees=0))
                                             for x, y in (start, end)])
                for model, start, end in zip(members, RANGE_START[SCOUT[A]], RANGE_END, strict=True)]
    paths = []
    for i, model in enumerate(members):
        poses = [fresh.pose(A, i), fresh.pose(A, i, moved=True)]
        if first_group == DEEP:
            for pose in poses:
                pose["position"]["y"] -= 6
            poses[1]["position"]["x"] = poses[0]["position"]["x"] - 1
        if rejected and i == 0:
            poses.insert(1, dict(position=dict(x=12, y=50, z=0), facing=dict(degrees=0)))
        paths.append(dict(model_id=model, poses=poses))
    return paths


def scout_effect(take, phase, action, result, paths, rejected):
    # Rejection identifies the proposal answer. Completion identifies the
    # original finite action and carries the successful proposal separately.
    event = take("movement_proposal_invalid" if rejected else "movement_activation_completed")
    source = result if rejected else action
    expected = dict(phase, request_id=source["request_id"], result_id=source["result_id"],
                    proposal_request_id=result["request_id"], movement_mode="normal",
                    component_unit_instance_ids=[phase["unit_instance_id"]])
    require(fields(event, expected), "wrong Scout movement source or phase")
    by_model = {path["model_id"]: path for path in paths}

    def check_rows(rows, *, displacements=False):
        require(sorted(row["model_instance_id"] for row in rows) == sorted(by_model), "wrong Scout movement members")
        for row in rows:
            path = by_model[row["model_instance_id"]]
            poses = path["poses"]
            require(matches([row["start_pose"], row["end_pose"]], [poses[0], poses[-1]]), "wrong Scout displacement")
            if displacements:
                shift = dict(displacement_kind=fresh.NORMAL, source_phase="movement", source_step="move_units",
                             path_witness=dict(model_paths=[path]))
                require(fields(row, shift), "wrong individual path")
            else:
                invalid = rejected and path == paths[0]
                check = row["path_validation_result"]
                require(row["movement_mode"] == "normal" and check["is_valid"] is (not invalid)
                        and isinstance(check["violations"], list) and len(check["violations"]) == int(invalid),
                        "wrong Scout path validation")
                if invalid:
                    require(fields(check["violations"][0], dict(violation_code="movement_distance_exceeded",
                                   model_id=path["model_id"])), "wrong rejected Scout path")

    check_rows(event["model_movements"])
    checks = [row["path_validation_result"] for row in event["model_movements"]]
    require(matches(event["path_validation_results"], checks), "inconsistent Scout path validations")
    if rejected:
        error = dict(violation_code="movement_distance_exceeded", field="witness",
                     message="Normal Move path is invalid.")
        validation = dict(proposal_request_id=result["request_id"], proposal_kind=fresh.NORMAL,
                          is_valid=False, status="invalid", violations=[error])
        require(fields(event, dict(phase_body_status="movement_action_invalid", violation_code=error["violation_code"],
                                   proposal_validation=validation)) and "transition_batch" not in event,
                "expected a recorded over-distance rejection without movement")
        return
    batch = event["transition_batch"]
    require(fields(event, dict(phase_body_status="activation_complete", displacement_kind=fresh.NORMAL,
                               witness=dict(model_paths=paths))) and batch["placements"] == batch["removals"] == [],
            "wrong Scout completion or unexpected placements")
    check_rows(batch["displacements"], displacements=True)


def scout_normal(take, unique, game, groups, request, first_group, *, owner):
    unit = SCOUT[owner]
    movement_offer(request, game, groups, 5, [unit], owner=owner)
    action = finite_answer(take, unique, request, required=fresh.NORMAL)
    phase = dict(game_id=game, active_player_id=owner, battle_round=1, phase="movement",
                 unit_instance_id=unit, movement_phase_action=fresh.NORMAL)
    context = dict(movement_mode="normal", source_selected_option_id=fresh.NORMAL,
                   selected_movement_action_grants=[], selected_movement_action_grant_hook_ids=[])
    option = dict(option_id=fresh.SUBMIT, label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    retry = {}
    for rejected in ((True, False) if first_group == SCOUT[A] else (False,)):
        request = take("decision_requested")
        key = request["request_id"]
        unique(key, "request")
        spatial = request["payload"]["proposal_request"]["spatial_context_hash"]
        source = dict(source_decision_request_id=action["request_id"], source_decision_result_id=action["result_id"],
                      proposal_kind=fresh.NORMAL, request_id=key)
        proposal = dict(source, game_id=game, battle_round=1, phase="movement", actor_id=owner, decision_type=fresh.MOVE,
                        unit_instance_id=unit, movement_phase_action=fresh.NORMAL, context=context,
                        placement_kinds=[], spatial_context_hash=spatial)
        issued = dict(actor_id=owner, decision_type=fresh.MOVE, request_id=key, options=[option],
                      payload=dict(proposal_request=proposal))
        notice = dict(phase, **source, **retry, phase_body_status="movement_proposal_required")
        require(re.fullmatch(fresh.SHA, spatial) and digest(request) == digest(issued)
                and digest(take("movement_proposal_requested")) == digest(notice), "wrong Scout proposal or retry")
        record = take("decision_recorded")
        result = record["result"]
        unique(record["record_id"], "record")
        unique(result["result_id"], "result")
        paths = scout_paths(groups[unit], first_group, rejected, owner=owner)
        payload = dict(action["payload"], proposal_kind=fresh.NORMAL, proposal_request_id=key,
                       witness=dict(model_paths=paths))
        answer = dict(request_id=key, result_id=result["result_id"], actor_id=owner, decision_type=fresh.MOVE,
                      selected_option_id=fresh.SUBMIT, payload=payload)
        require(matches(record, dict(record_id=record["record_id"], request=request, result=answer)),
                "wrong Scout movement record or paths")
        scout_effect(take, phase, action, result, paths, rejected)
        retry = dict(previous_proposal_request_id=key, rejected_result_id=result["result_id"])


def vehicle_reserve():
    # The Standard roster reserved one unembarked vehicle during formations.
    deadline = dict(timing_kind="end_of_battle_round_n", battle_round=3,
                    exclude_during_battle_strategic_reserves=True, only_declare_battle_formations=True,
                    source_id="gw-11e-warhammer-event-companion-v1-1-2026-07:scoring:player-a:"
                              "primary-immovable-object:reserve-destruction")
    return dict(player_id=A, unit_instance_id=VEHICLE, reserve_origin="declare_battle_formations",
                reserve_kind=STRATEGIC, source_rule_ids=[STRATEGIC], points_contribution=300,
                declared_during_step="declare_battle_formations", entered_reserves_battle_round=None,
                entered_reserves_phase=None, required_arrival_battle_round=None, required_arrival_phase=None,
                required_arrival_source_rule_id=None, required_arrival_placement_kind=None,
                destruction_deadline_policy=deadline, status="in_reserves", embarked_unit_instance_ids=[],
                arrived_battle_round=None, arrived_phase=None, destroyed_battle_round=None,
                destroyed_at_end_of_battle=False, large_model_exception_used=False, post_arrival_restrictions=[],
                restriction_battle_round=None)


def ingress_answer(take, unique, scope, action, model, rejected):
    request = take("decision_requested")
    key = request["request_id"]
    unique(key, "request")
    spatial = request["payload"]["proposal_request"]["spatial_context_hash"]
    source = dict(proposal_kind="strategic_reserves_placement", placement_kinds=[STRATEGIC], request_id=key,
                  source_decision_request_id=action["request_id"], source_decision_result_id=action["result_id"],
                  spatial_context_hash=spatial)
    context = dict(step=scope["step"], component_unit_instance_ids=[VEHICLE], model_instance_ids=[model],
                   reserve_state=vehicle_reserve())
    proposal = dict(source, game_id=scope["game_id"], battle_round=2, phase="movement", actor_id=A,
                    decision_type=ARRIVAL, unit_instance_id=VEHICLE, movement_phase_action=None, context=context)
    option = dict(option_id=fresh.SUBMIT, label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    issued = dict(actor_id=A, decision_type=ARRIVAL, request_id=key, options=[option],
                  payload=dict(proposal_request=proposal))
    notice = dict(scope, **source, phase_body_status="placement_proposal_required")
    require(re.fullmatch(fresh.SHA, spatial) and digest(request) == digest(issued)
            and digest(take("placement_proposal_requested")) == digest(notice), "wrong vehicle placement offer")

    record = take("decision_recorded")
    result = record["result"]
    unique(record["record_id"], "record")
    unique(result["result_id"], "result")
    owner = dict(player_id=A, army_id=fresh.ARMY[A], unit_instance_id=VEHICLE)
    pose = dict(position=dict(x=7, y=55 if rejected else 57, z=0), facing=dict(degrees=0))
    placement = dict(owner, model_placements=[dict(owner, model_instance_id=model, pose=pose)])
    payload = dict(proposal_request_id=key, proposal_kind=source["proposal_kind"], unit_instance_id=VEHICLE,
                   placement_kind=STRATEGIC, attempted_placement=placement)
    answer = dict(request_id=key, result_id=result["result_id"], actor_id=A, decision_type=ARRIVAL,
                  selected_option_id=fresh.SUBMIT, payload=payload)
    require(digest(record["request"]) == digest(issued)
            and matches(record, dict(record_id=record["record_id"], request=request, result=answer)),
            "wrong submitted vehicle placement")
    return dict(scope, request_id=key, result_id=result["result_id"], placement_kind=STRATEGIC), placement


def rejected_ingress(take, effect, selection, model, rules):
    # Public history proves the recorded invalid attempt and fresh selection.
    # Only the submitting client can attest the HTTP status.
    event_id, invalid = take("reinforcement_placement_invalid", with_id=True)
    violation = dict(violation_code="strategic_reserves_edge_distance",
                     message="Strategic Reserves model is not wholly within 6 inches of an edge.",
                     model_instance_id=model, blocker_id=None, battlefield_edge=None)
    policy = dict(large_unit_model_count_threshold=None, max_all_models_distance_inches=None,
                  max_horizontal_inches=2.0, max_unit_span_inches=9.0, max_vertical_inches=5.0,
                  policy_kind="neighbor_count", required_neighbors_large_unit=None, required_neighbors_small_unit=1)
    coherence = dict(status="coherent", ruleset_descriptor_hash=rules, unit_instance_id=VEHICLE,
                     coherency_policy=policy, model_instance_ids=[model], offending_model_instance_ids=[], violations=[])
    require(matches(invalid, dict(effect, phase_body_status="reinforcement_placement_invalid", violations=[violation],
                                 coherency_result=coherence)), "wrong recorded vehicle rejection")
    failed = dict(game_id=effect["game_id"], battle_round=2, active_player_id=A, phase="movement",
                  unit_instance_id=VEHICLE, selection_request_id=selection["request_id"],
                  selection_result_id=selection["result_id"], request_id=effect["request_id"],
                  result_id=effect["result_id"], invalid_event_id=event_id,
                  source_observation_row_id="rule:03:03.02.01:1",
                  source_observation_sha256="28bc62101a93e202a54e55347fd55736350d1afd0fb33eec725ee818b01d48e8")
    require(digest(take("movement_setup_failed")) == digest(failed), "wrong failed vehicle selection")


def vehicle_selection(take, unique, game, groups, request):
    movement_offer(request, game, groups, 8, SECOND_UNITS[:2], battle_round=2)
    selection = finite_answer(take, unique, request, required=VEHICLE)
    movement_effect(take, game, 8, selection, battle_round=2)
    return selection, take("decision_requested")


def vehicle_arrival(take, unique, game, groups, request, current, *, selection=None, retry=False):
    # A Scout checkpoint already consumed the vehicle selection. Keep that
    # viewer's actual selection aliases for the possible setup failure.
    if selection is None:
        selection, request = vehicle_selection(take, unique, game, groups, request)
        retry = current["first_group"] == DEEP
    model, = groups[VEHICLE]
    scope = dict(game_id=game, battle_round=2, active_player_id=A, phase="movement", step="move_units",
                 unit_instance_id=VEHICLE)
    for rejected in ((True, False) if retry else (False,)):
        movement_offer(request, game, groups, 9, SECOND_UNITS, battle_round=2)
        action = finite_answer(take, unique, request, required="ingress")
        selected = dict(scope, request_id=action["request_id"], result_id=action["result_id"],
                        selected_move_type="ingress", phase_body_status="reinforcement_unit_selected")
        require(digest(take("reinforcement_unit_selected")) == digest(selected), "wrong vehicle Ingress choice")
        effect, placement = ingress_answer(take, unique, scope, action, model, rejected)
        if rejected:
            rejected_ingress(take, effect, selection, model, current["rules"])
            selection, request = vehicle_selection(take, unique, game, groups, take("decision_requested"))
            continue
        transition = dict(model_instance_id=model, placement_kind=STRATEGIC,
                          pose=placement["model_placements"][0]["pose"], source_phase="movement",
                          source_step="move_units", source_rule_id=STRATEGIC, source_event_id=None)
        unit = dict(rules_unit_instance_id=VEHICLE, component_unit_placements=[placement])
        batch = dict(removals=[], displacements=[], placements=[transition])
        arrived = dict(effect, player_id=A, movement_phase_action="set_up", component_unit_instance_ids=[VEHICLE],
                       phase_body_status="reinforcement_unit_arrived", large_model_exception_used=False,
                       post_arrival_restrictions=[], rules_unit_placement=unit, transition_batch=batch)
        require(matches(take("reinforcement_unit_arrived"), arrived), "wrong vehicle arrival or transition")


def setup_history(take, unique, game, old, current, groups, count, *, fixed, full_round):
    viewer = old["viewer"]
    issued = old["decision"]
    for index in range(min(count, 4)):
        actor = B if index in (1, 3) else A
        record = take("decision_recorded")
        request, result = record["request"], record["result"]
        selected = offer(request, game, old["rules"], groups, index)
        choice = selected["action_kind"]
        unique(request["request_id"], "request")
        unique(record["record_id"], "record")
        unique(result["result_id"], "result")
        require(set(record) == {"record_id", "request", "result"} and digest(request) == issued
                and matches(result, dict(request_id=request["request_id"], result_id=result["result_id"],
                            actor_id=actor, decision_type=request["decision_type"],
                            selected_option_id=choice, payload=selected)),
                "completion did not match the issued choice")
        effect_kind = "prebattle_redeploys_completed" if index < 2 else "prebattle_actions_completed"
        require(matches(take(effect_kind), dict(game_id=game, setup_step=selected["setup_step"], player_id=actor)),
                "missing completion effect")
        if index == 1:
            for step, next_step in ((REDEPLOY, "determine_first_turn"), ("determine_first_turn", PREBATTLE)):
                effect = take("setup_step_completed")
                require(type(effect["battle_round"]) is int and matches(effect, dict(game_id=game, stage="setup",
                        step=step, next_setup_step=next_step, battle_round=0, active_player_id=None, battle_phase=None)),
                        "unexpected setup transition")
        elif index == 3:
            turn = battle_start(take, unique, game, current, groups, full_round=full_round)
            if fixed:
                command_end(take, unique, turn, viewer, full_round=full_round, check_record=full_round or count >= 12)
        following = take("decision_requested")
        issued = digest(following)
    return following


def history(session, old, current, pending, groups, count, *, fixed=False, normal=False, b_normal_end=False,
            first_unit=None):
    game = session.removeprefix("session-")
    viewer = old["viewer"]
    b_normal = count == 14 or b_normal_end
    full_round = count in (16, 21, 23)
    # Each viewer sees only their own primary scoring checkpoints.
    length = 42 + int(viewer == A) + 3 * (min(count, 10) - 4) if fixed else {1: 3, 2: 8, 3: 11, 4: 31}[count]
    if normal or b_normal:
        # A proposal adds a request, notice and answer before activation.
        length += 3 + (4 if current["first_group"] == SCOUT[A] else 0)
    if count >= 10:
        length += 4  # Move Units, objective control, end-phase timing and the reaction opening
    if count >= 11:
        length += 9  # Overwatch decline through the first unanswered Shooting request
    if count >= 12:
        length += 41 + int(viewer == A)  # Shooting completion through B's first request
    if b_normal or full_round:
        length += 11 + 6 + 4  # B's Command end, selection, activation and reaction
    if full_round:
        length += 9 + 41 + int(viewer == B) + 4  # A's decline, B ends Shooting, both round windows
        length += 11 + int(viewer == A)  # A's round-two Command end through Movement
    if count in (21, 23):
        length += 5 * 3  # Five answers, each followed by its effect and a fresh offer.
    if count == 23:
        length += 6 + 5  # Ingress and placement, then Movement completion through Fire Overwatch.
        if current["first_group"] == DEEP:
            length += 11  # Invalid placement, cancelled selection, fresh unit and action choices.
    stream, take, unique = viewer_stream(session, old, current, (length,))
    following = setup_history(take, unique, game, old, current, groups, count, fixed=fixed,
                              full_round=b_normal or full_round)
    selections = []
    if fixed:
        following, selections, catalog = movement_history(
            take, unique, game, groups, following, min(count, 10) - 4, decline=count >= 11,
            normal_first_group=current["first_group"] if normal else None, first_unit=first_unit)
        if count >= 12:
            turn = after_shooting(take, unique, game, viewer, following, current, groups, owner=A, scout_moved=normal)
            if b_normal or full_round:
                command_end(take, unique, turn, viewer, full_round=True)
                following, _, _ = movement_history(
                    take, unique, game, groups, take("decision_requested"), 2, owner=B, decline=full_round,
                    catalog_id=catalog, normal_first_group=current["first_group"] if b_normal else None)
            if full_round:
                turn = after_shooting(take, unique, game, viewer, following, current, groups, owner=B,
                                      scout_moved=b_normal_end)
                command_end(take, unique, turn, viewer, full_round=True)
            if count != 14:
                following = take("decision_requested")
            if count == 21:
                # Start a fresh unit inventory, retaining this viewer's alias set across rounds.
                following, second, _ = movement_history(take, unique, game, groups, following, 5, battle_round=2)
                require(tuple(second) == SECOND_UNITS, "wrong round-two Movement order")
            elif count == 23:
                following, second, _ = movement_history(take, unique, game, groups, following, 4, battle_round=2)
                require(tuple(second) == SECOND_UNITS[:2], "wrong round-two Movement order")
                vehicle_arrival(take, unique, game, groups, following, current)
                following, _, _ = overwatch_window(take, unique, game, A, catalog_id=catalog, battle_round=2)
    unique(pending["request_id"], "request")
    require(digest(following) == digest(pending) and next(stream, None) is None, "next choice changed or was answered")
    if fixed and count < 10:
        movement_offer(pending, game, groups, count, selections)
    return selections


def terminal_result(meta, view):
    """Check the public final score against this viewer's ledgers and mission."""
    status = meta["lifecycle_status"]
    result = status["payload"]
    message = "Game ended after configured battle rounds."
    reason = dict(code="game_complete", message=message)
    expected = dict(stage="complete", status_kind=TERMINAL, pending_request_id=None, decision_type=None,
                    actor_id=None, message=message, payload=result)
    empty = dict(request_id=None, selected_or_acting_entity_ids=[], legal_candidate_refs=[],
                 measurement_overlays=[], path_overlays=[])
    require(matches(meta["terminal_reason"], reason) and matches(status, expected)
            and view["pending_decision"] is None and view["pending_proposal"] is None
            and matches(view["battlefield_view"]["interaction"], empty), "wrong terminal state or pending decision")

    source = "gw-11e-warhammer-event-companion-v1-1-2026-07:scoring"
    scores = [dict(player_id=row["player_id"], victory_points=row["victory_points"])
              for row in view["public_victory_point_ledgers"]]
    lines = [dict(score, raw_victory_points=0, raw_primary_vp=0, raw_secondary_vp=0, raw_battle_ready_vp=0,
                  raw_other_vp=0, capped_primary_vp=0, capped_secondary_vp=0, capped_battle_ready_vp=0,
                  capped_other_vp=0, cap_adjustment=0) for score in scores]
    windows = result["scoring_audit"]["scoring_windows"]
    kinds = (("end_of_game", "end_of_battle"), ("end_of_game", "turn_end_round_five_going_second"),
             ("end_of_round", "battle_round_end"))
    require(isinstance(windows, list) and len(windows) == len(kinds), "wrong final scoring window count")
    expected_windows = [dict(game_id=meta["game_id"], battle_round=5, window_kind=kind, window=name,
                             window_id=row["window_id"], source_id=f"{source}:window:{kind}:{name}")
                        for row, (kind, name) in zip(windows, kinds, strict=True)]
    audit = dict(policy_source_id=source, primary_vp_cap=45, secondary_vp_cap=45, battle_ready_vp_cap=10,
                 total_vp_cap=100, scoring_windows=expected_windows, player_scores=lines)
    expected_result = dict(game_id=meta["game_id"], result_id=result["result_id"], battle_round=5,
                           game_length_battle_rounds=5, mission_pack_id=MISSION["mission_pack_id"],
                           primary_mission_assignments=view["mission_setup"]["primary_mission_assignments"],
                           final_scores=scores, winner_player_ids=list(PLAYERS), is_draw=True, scoring_audit=audit)
    require(digest(result) == digest(expected_result), "wrong final score, draw or audit")
    return result


def terminal_events(take, unique, turn, viewer, control, result):
    # B's end-of-battle commit is separate from the ordinary turn-end commit.
    boundary = dict(turn, active_player_id=A)
    opened = open_window(take, unique, boundary, "end_battle_round")
    if viewer == B:
        scoring_checkpoint(take, dict(turn, phase="fight"), control, cards=FIXED_CARDS[A], boundary="end_of_battle")
    transition = dict(boundary, active_player_id=None, completed_phase="fight", next_phase=None,
                      phase_body_status="fight_phase_complete")
    require(digest(take("timing_window_resolved")) == digest(opened)
            and digest(take("battle_phase_completed")) == digest(transition)
            and digest(take("game_completed")) == digest(result), "terminal event and receipt disagree")
    unique(result["result_id"], "result")
    for window in result["scoring_audit"]["scoring_windows"]:
        unique(window["window_id"], "window")


def scout_bravery_offer(request, game, proposal, *, defender=B):
    # Command has a direct proposal, unlike the suspended Movement reaction.
    context = dict(game_id=game, player_id=defender, active_player_id=defender,
                   battle_round=1 if defender == B else 2, phase="command",
                   trigger_kind="start_phase", timing_window_id=proposal["context"]["timing_window_id"])
    target = dict(target_kind="friendly_unit", target_policy_id="battle_shock_test_unit", enumerable=False,
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    policy = dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                  once_per_battle=True, once_per_target_per_phase=False, allow_battle_shocked_targets=False)
    definition = dict(stratagem_id="insane-bravery", name="Insane Bravery", handler_id="core:insane-bravery",
                      source_id="gw-11e-core-stratagems:core:insane-bravery", command_point_cost=1, category="epic_deed",
                      when_descriptor="before a battle-shock test",
                      target_descriptor="one unit from the player's army about to take the test",
                      effect_descriptor="the battle-shock test is automatically passed",
                      restrictions_descriptor="once per battle; No, as a unit's controlling player cannot target "
                                              "that unit with stratagems (01.07).",
                      timing=dict(phase="command", trigger_kind="start_phase", timing_window_id=None),
                      target_spec=target, restriction_policy=policy, effect_payload=None, eligible_roll_types=[])
    catalog = dict(record_id=proposal["catalog_record"]["record_id"], definition=definition,
                   availability_kind="core", detachment_id=None, disabled=False)
    identity = dict(request_id=request["request_id"], decision_type=REACTION, actor_id=defender)
    expected = dict(identity, proposal_kind=TARGET, context=context, catalog_record=catalog,
                    target_binding=None, effect_selection=None)
    option = dict(option_id="submit_parameterized_payload", label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    payload = dict(proposal_request=expected, declinable=True)
    require(digest(proposal) == digest(expected)
            and digest(request) == digest(dict(identity, options=[option], payload=payload)),
            "wrong Scout Insane Bravery proposal or Command context")


def scout_coherency_offer(request, game, row, survivors, *, defender=B):
    # Bind Core's reported failure to the actual physical models. Never
    # evaluate distances or choose a member of the broken group here.
    unit = SCOUT[defender]
    owner = A if defender == B else B
    wounds, poses = (row["wounds"], row["poses"]) if defender == B else (row["a_wounds"], row["a_poses"])
    context = dict(cleanup_id=f"end-turn-cleanup:{game}:round-01:{owner}", phase="fight")
    group, = request["payload"]["rules_units"]
    result, models = group["coherency"], group["models"]
    violations = result["violations"]
    offending = sorted({v["model_instance_id"] for v in violations})
    require(offending and set(offending) <= set(survivors)
            and len({(v["model_instance_id"], v["violation_code"]) for v in violations}) == len(violations)
            and all(v["violation_code"].strip() and isinstance(v["related_model_instance_ids"], list)
                    and set(v["related_model_instance_ids"]) <= set(survivors)
                    for v in violations)
            and fields(result, dict(status="broken", unit_instance_id=unit, ruleset_descriptor_hash=CLEANUP_POLICY_HASH,
                                    model_instance_ids=survivors, offending_model_instance_ids=offending))
            and result["coherency_policy"]["policy_kind"] == "neighbor_count", "wrong Scout coherency evidence")
    require(sorted(m["model_instance_id"] for m in models) == sorted(wounds)
            and all(fields(m, dict(model_profile_id="core-intercessor-like", starting_wounds=2,
                    wounds_remaining=wounds[m["model_instance_id"]])) for m in models),
            "wrong Scout cleanup membership or wounds")
    if row["first_group"] == PAIR_COHERENCY:
        policy = dict(policy_kind="neighbor_count", required_neighbors_small_unit=1,
                      required_neighbors_large_unit=None, large_unit_model_count_threshold=None,
                      max_horizontal_inches=2, max_vertical_inches=5, max_all_models_distance_inches=None,
                      max_unit_span_inches=9)
        require(matches(result["coherency_policy"], policy)
                and all(type(m["starting_wounds"]) is type(m["wounds_remaining"]) is int for m in models),
                "wrong cleanup policy or Scout health")
    identity = dict(army_id=fresh.ARMY[defender], player_id=defender, unit_instance_id=unit)
    positions = []
    for model in survivors:
        pose = poses[model]
        point = {axis: pose["position"][axis + "_inches"] for axis in "xyz"}
        positions.append(dict(identity, model_instance_id=model,
                              pose=dict(position=point, facing=dict(degrees=pose["facing_degrees"]))))
    expected = dict(context, components=[unit], coherency=result, models=models,
                    placements=[dict(identity, model_placements=positions)])
    options = [dict(option_id=m, label="Remove " + m, payload=dict(model_instance_id=m)) for m in survivors]
    require(matches(request, dict(request_id=request["request_id"], decision_type=COHERENCY, actor_id=defender,
                    payload=dict(context, rules_units=[expected]), options=options)), "wrong Scout casualty choice")


def scout_end_scope(game, kind, survivors, *, defender=B):
    # Check which prompt Core issued before offering any further instructions.
    if kind == COHERENCY:
        require(2 <= len(survivors) < 5, "unexpected Scout coherency stop")
        owner, number, phase = (A if defender == B else B), 1, "fight"
    elif kind == REACTION:
        require(len(survivors) in (1, 2), "unexpected Scout Insane Bravery stop")
        owner, number, phase = defender, (1 if defender == B else 2), "command"
    else:
        require(kind == UNIT and len(survivors) in (0, 3, 4, 5), "unexpected Scout Movement stop")
        owner, number, phase = (B, 1, "movement") if defender == B and survivors else (A, 2, "movement")
    return dict(game_id=game, active_player_id=owner, battle_round=number), phase


def pair_end_offer(meta, view, owner, kind, *, scouts_complete=False, keep_wounds=False, ending=None):
    pending = view["pending_decision"]
    request = fresh.decision(pending)
    reaction = kind == REACTION
    if ending is not None:
        row, groups = ending
        defender = A if "a_survivors" in row else B
        survivors = row["a_survivors"] if defender == A else row["survivors"]
        require(reaction or view["pending_proposal"] is None, "unexpected proposal after Shooting")
        if reaction:
            scout_bravery_offer(request, meta["game_id"], view["pending_proposal"], defender=defender)
        elif kind == COHERENCY:
            scout_coherency_offer(request, meta["game_id"], row, survivors, defender=defender)
        else:
            living = {**groups, SCOUT[defender]: survivors}
            movement_offer(request, meta["game_id"], living, 4, [], owner=owner, battle_round=view["battle_round"])
    elif kind in (GROUP, HIT_OFFER, ALLOCATE_MODEL, REPLACE_TARGET):
        actor = B if kind == ALLOCATE_MODEL or (kind == HIT_OFFER and keep_wounds) else owner
        require(view["pending_proposal"] is None and request["actor_id"] == actor and request["decision_type"] == kind,
                "wrong finite Scout decision")
    elif kind == SHOOTING_TYPE:
        # The unit selection and both source aliases are verified in this viewer's delta.
        require(view["pending_proposal"] is None and request["actor_id"] == owner and request["decision_type"] == kind,
                "wrong Deep Strike Shooting type decision" if owner == A else "wrong B Shooting type decision")
    elif kind == DECLARE:
        require(owner == request["actor_id"] == B and request["decision_type"] == DECLARE
                and digest(view["pending_proposal"]) == digest(request["payload"]["proposal_request"]),
                "wrong pending B declaration")
    elif kind == ACTION:
        require(view["pending_proposal"] is None, "wrong Scout Movement action")
        if owner == A:
            require(view["battle_round"] == 2, "wrong reserve vehicle round")
            movement_offer(request, meta["game_id"], {}, 9, SECOND_UNITS, battle_round=2)
        else:
            movement_offer(request, meta["game_id"], {}, 5, [SCOUT[B]], owner=B)
    elif reaction:
        overwatch_offer(request, meta["game_id"], view["pending_proposal"],
                        owner=owner, battle_round=view["battle_round"])
    else:
        require(view["pending_proposal"] is None, "unexpected Shooting proposal")
        shooting_offer(request, meta["game_id"], owner=owner, battle_round=view["battle_round"],
                       scouts_complete=scouts_complete)
    ids = [option["option_id"] for option in request["options"]]
    if kind in (GROUP, DECLARE):
        # The declaration selects its shooter. Group selection focuses the declared target.
        selected = SCOUT[A] if kind == GROUP and owner == B else SCOUT[B]
        group_interaction(pending["interaction"], ids, selected, declaration=kind == DECLARE)
    elif kind in (SHOOTING_TYPE, ACTION):
        shooter = DEEP if owner == A else SCOUT[B]
        selected = [shooter if kind == SHOOTING_TYPE else request["payload"]["unit_instance_id"]]
        fixed_interaction(pending["interaction"], selected, ids, False)
    elif kind in (ALLOCATE_MODEL, COHERENCY):
        fixed_interaction(pending["interaction"], [], ids, False, entity="model")
    elif kind == REPLACE_TARGET:
        fixed_interaction(pending["interaction"], [], ids, False, followup=kind)
    elif kind != HIT_OFFER:  # The hit checker validates the interaction against both actions and the first die.
        fixed_interaction(pending["interaction"], [], ids, reaction)
    key = request["request_id"]
    status = dict(stage="battle", status_kind="waiting_for_decision", actor_id=request["actor_id"],
                  decision_type=kind, pending_request_id=key, message=None, payload=None)
    interaction = dict(request_id=key, selected_or_acting_entity_ids=[], measurement_overlays=[], path_overlays=[],
                       legal_candidate_refs=[dict(reference_kind="decision_option", reference_id=i) for i in ids])
    if kind in (GROUP, DECLARE):
        interaction.update(selected_or_acting_entity_ids=[selected], legal_candidate_refs=[])
    elif kind in (SHOOTING_TYPE, ACTION):
        interaction.update(selected_or_acting_entity_ids=selected, legal_candidate_refs=[])
    elif kind in (HIT_OFFER, REPLACE_TARGET):
        interaction.update(legal_candidate_refs=[])
    require(re.fullmatch("view-request-" + fresh.SHA, key) and matches(meta["lifecycle_status"], status)
            and matches(pending, dict(request, schema_version="decision-request-view-v6-viewer-identities",
                                      is_parameterized=reaction or kind == DECLARE, interaction=pending["interaction"]))
            and matches(view["battlefield_view"]["interaction"], interaction), "wrong pair offer or interaction")
    return request


def pair_turns(old, row, turn):
    turns = turn_index(turn) + 1
    game = turn["game_id"]
    require(isinstance(row["turn"], list) and len(row["turn"]) == turns, "wrong turn snapshot count")
    for i, snapshot in enumerate(row["turn"]):
        owner, number = PLAYERS[i % 2], i // 2 + 1
        suffix = f"round-{number:02d}:{owner}"
        require(fields(snapshot, dict(game_id=game, active_player_id=owner, battle_round=number,
                snapshot_id=f"primary-rules-unit-turn-start:{game}:{suffix}",
                source_id=f"{game}:primary-rules-unit-turn-start:{suffix}")), "wrong turn-start identity")
    if "turn" in old:
        require(row["mission"] == old["mission"] and digest(row["turn"][:len(old["turn"])]) == digest(old["turn"]),
                "prior turns or mission changed")
    for i, ledger in enumerate(row["cp"]):
        player = ledger["player_id"]
        expected = [f"command-point:{player}:round-{(n + 1) // 2:02d}:{n:06d}" for n in range(1, turns + 1)]
        transactions = ledger["transactions"]
        require([tx["transaction_id"] for tx in transactions] == expected, "wrong Command transaction identity")
        if "cp" in old:
            prior = old["cp"][i]["transactions"]
            require(digest(transactions[:len(prior)]) == digest(prior), "prior Command ledger changed")


def allocation_board(view, old, row, *, return_fire=False):
    # Use the prior verified pose only for the board digest. A casualty must
    # have no current pose. Its original placement must recur in the removal.
    field = view["battlefield_view"]
    models = field["authoritative"]["models_by_id"]
    cards, units = view["model_display_by_id"], view["unit_display_by_id"]
    rosters = view["public_army_rosters"]
    require(isinstance(cards, dict) and cards.keys() == models.keys() and isinstance(units, dict)
            and set(units) == {*MOVERS, SCOUT[B]} and isinstance(rosters, list)
            and [r["player_id"] for r in rosters] == list(PLAYERS)
            and [r["army_id"] for r in rosters] == [fresh.ARMY[p] for p in PLAYERS]
            and all(fields(r, CATALOG) for r in rosters), "wrong Standard roster")
    for roster in rosters:
        own = [SCOUT[B]] if roster["player_id"] == B else MOVERS
        selections = roster.get("unit_selections")
        require(isinstance(selections, list) and len(selections) == len(own)
                and {u["unit_selection_id"] for u in selections} == {u.split(":")[1] for u in own},
                "wrong public unit selections")
        for selection in selections:
            unit = roster["army_id"] + ":" + selection["unit_selection_id"]
            profile, count = {DEEP: ("core-deep-strike-model", 3), VEHICLE: ("core-vehicle-monster", 1)}.get(
                unit, ("core-intercessor-like", 5))
            profiles = [dict(model_profile_id=profile, model_count=count)]
            require(digest(selection["model_profile_selections"]) == digest(profiles), "wrong public model counts")
    row.update(rosters=digest(rosters), poses={}, wounds={}, model_keywords={}, a_poses={}, a_wounds={},
               a_model_keywords={})
    if old is not None and "rosters" in old:
        require(row["rosters"] == old["rosters"], "changed public roster")
    normalized = models.copy()
    for unit, card in units.items():
        owner = B if unit == SCOUT[B] else A
        ids = sorted(m for m, item in models.items() if item["unit_instance_id"] == unit)
        require(fields(card, dict(unit_instance_id=unit, visible_status="visible", owner_player_id=owner))
                and isinstance(card["model_instance_ids"], list) and sorted(card["model_instance_ids"]) == ids,
                "wrong Scout roster membership")
        if owner == B:
            row["unit_keywords"] = card.get("keywords"), card.get("faction_keywords")
        elif unit == SCOUT[A]:
            row["a_unit_keywords"] = card.get("keywords"), card.get("faction_keywords")
        for model in ids:
            item, display = models[model], cards[model]
            start = 12 if unit == VEHICLE else 2
            left = display["wounds_remaining"]
            damaged = (owner == B and (old is None or "poses" in old)) or (return_fire and unit == SCOUT[A])
            require(fields(display, dict(model_instance_id=model, unit_instance_id=unit, visible_status="visible"))
                    and type(display["starting_wounds"]) is type(left) is int and display["starting_wounds"] == start
                    and (0 <= left <= start if damaged else left == start),
                    "wrong public model wounds")
            if owner == B:
                row["wounds"][model] = left
                row["poses"][model] = item["pose"]
                row["model_keywords"][model] = display.get("keywords"), display.get("faction_keywords")
            elif unit == SCOUT[A]:
                row["a_wounds"][model] = left
                row["a_poses"][model] = item["pose"]
                row["a_model_keywords"][model] = display.get("keywords"), display.get("faction_keywords")
            if left == 0:
                require(item["state"] == "destroyed" and item["pose"] is None, "wrong destroyed Scout state")
                if old is None:
                    continue
                # Keep the prior verified pose for comparisons on later pages.
                poses = "poses" if owner == B else "a_poses"
                row[poses][model] = old[poses][model]
                normalized[model] = dict(item, state="placed", pose=row[poses][model])
    return dict(battlefield_view=dict(field, authoritative=dict(models_by_id=normalized)))


def check_scout_target(request):
    require(request["decision_type"] != "select_target_replacement",
            "Core issued select_target_replacement. Leave it unanswered. Scout rifle verification is incomplete.")


def pair_end_snapshot(session, old, turn, kind, first, *, scouts_complete=False, keep_wounds=False, allocating=False):
    terminal = kind == TERMINAL
    meta, data, row = player_projection(session, old["viewer"], terminal=terminal)
    view = data["projection"]
    bravery = kind == AFTER_SCOUT_BRAVERY
    if bravery:
        pending = view["pending_decision"]
        require(allocating and first == PAIR_COHERENCY and old["request"]["decision_type"] == REACTION
                and old["phase"] == "command" and turn["active_player_id"] == B
                and turn["battle_round"] == 1 and len(old["survivors"]) in (1, 2)
                and isinstance(pending, dict) and pending.get("decision_type") == UNIT and pending.get("actor_id") == B,
                "P5-SCOUT-BRAVERY495 incomplete. Leave the unexpected request unanswered.")
    if allocating and (kind == AFTER_RETURN or kind == SHOOTING_TYPE and turn["active_player_id"] == B):
        pending = view["pending_decision"]
        allowed = AFTER_RETURN if kind == AFTER_RETURN else (SHOOTING_TYPE,)
        require(isinstance(pending, dict) and pending.get("decision_type") in allowed
                and pending.get("actor_id") == (A if pending["decision_type"] == UNIT else B),
                "P5-RETURN495 incomplete. Leave the unexpected request unanswered.")
        kind = pending["decision_type"]
    vehicle = allocating and kind == ACTION and turn["active_player_id"] == A
    arrived = allocating and kind == REACTION and turn["active_player_id"] == A
    later = allocating and turn is not None and turn_index(turn) >= 3
    if allocating and kind in (ACTION, REACTION):
        pending = view["pending_decision"]
        actor = turn["active_player_id"] if kind == ACTION else B if arrived else A
        require(isinstance(pending, dict) and pending.get("decision_type") == kind
                and pending.get("actor_id") == actor
                and (kind != REACTION or isinstance(view["pending_proposal"], dict)),
                "P5-SCOUT-FINISH495 incomplete. Leave the unexpected request unanswered." if later else
                "P4-SCOUT-ARRIVAL495 incomplete. Leave the unexpected request unanswered." if arrived else
                "P4-SCOUT-ROUND-TWO495 incomplete. Leave the unexpected request unanswered." if vehicle else
                "P4-SCOUT-RECOVERY495 incomplete. Leave the unexpected request unanswered."
                if first == PAIR_COHERENCY else
                "P4-B-HOLD495 incomplete. Leave the unexpected request unanswered.")
    after_decline = allocating and kind == SHOOTING and (turn["active_player_id"] == B or turn["battle_round"] == 2)
    if after_decline:
        pending = view["pending_decision"]
        require(isinstance(pending, dict) and pending.get("decision_type") == SHOOTING
                and pending.get("actor_id") == turn["active_player_id"],
                "P5-SCOUT-FINISH495 incomplete. Leave the unexpected request unanswered." if later else
                "P5-SCOUT-TURN495 incomplete. Leave the unexpected request unanswered." if turn["battle_round"] == 2 else
                "P5-A-OW495 incomplete. Leave the unexpected request unanswered.")
    # Both explicit handoffs lead to round-two Movement. The earlier
    # AFTER_SCOUT_END route can also resolve to Movement after a wipeout.
    handoff = allocating and kind == UNIT
    if handoff:
        next_owner = B if turn["active_player_id"] == A else A
        pending = view["pending_decision"]
        require(isinstance(pending, dict) and pending.get("decision_type") == UNIT
                and pending.get("actor_id") == next_owner,
                "P5-SCOUT-TURN495 incomplete. Leave the unexpected request unanswered." if next_owner == B else
                "P5-B-END495 incomplete. Leave the unexpected request unanswered.")
    volley_end = allocating and kind == AFTER_RETURN_VOLLEY
    return_fire = allocating and (kind == AFTER_RETURN_RIFLE or volley_end)
    returning = allocating and kind in (GROUP, HIT_OFFER) and turn["active_player_id"] == B
    if return_fire:
        pending = view["pending_decision"]
        allowed = AFTER_SCOUT_END if volley_end else AFTER_RETURN_RIFLE
        milestone = "P5-RETURN-VOLLEY495" if volley_end else "P5-RETURN-RIFLE495"
        require(isinstance(pending, dict) and pending.get("decision_type") in allowed
                and pending.get("actor_id") == (A if volley_end else B)
                and turn["active_player_id"] == B and turn["battle_round"] == 1,
                f"{milestone} incomplete. Leave the unexpected request unanswered.")
        kind = pending["decision_type"]
    elif returning:
        pending = view["pending_decision"]
        milestone = "P5-RETURN-DECLARE495" if kind == GROUP else "P5-RETURN-GROUP495"
        require(isinstance(pending, dict) and pending.get("decision_type") == kind and pending.get("actor_id") == B,
                f"{milestone} incomplete. Leave the unexpected request unanswered.")
    if allocating and not terminal and not return_fire:
        check_scout_target(view["pending_decision"])
    after_saves = kind == AFTER_SCOUT_SAVES
    if after_saves or kind == AFTER_SCOUT_HITS:
        # The history must independently lead to exactly this viewer's unanswered request.
        allowed = kind
        kind = view["pending_decision"]["decision_type"]
        require(kind in allowed, "wrong decision after keeping armour dice" if after_saves else
                "wrong decision after keeping both hits")
    after_volley = allocating and "a_survivors" in old
    layout = allocation_board(view, old, row, return_fire=return_fire or after_volley) if allocating else view
    if first == PAIR_COHERENCY:
        # Check wound counts and any Battle-shock changes separately. All
        # other card data must remain stable within this viewer's history.
        cards = {m: dict(card, wounds_remaining=None) for m, card in view["model_display_by_id"].items()}
        if bravery or kind in (ACTION, REACTION):
            row["shocked"] = scout_shock_display(cards, old["wounds"])
            # The direct Movement path had no test. A failed test must
            # still be visible after selection and again after the hold.
            if not bravery:
                require(row["shocked"] == old.get("shocked", False), "changed Scout Battle-shock during Movement")
        row["cards"] = digest(cards)
        require("cards" not in old or row["cards"] == old["cards"], "changed Scout or other model card")
    cleanup = kind == AFTER_SCOUT_END and first == PAIR_COHERENCY and old["request"]["decision_type"] == COHERENCY
    ending = kind == AFTER_SCOUT_END or handoff or volley_end or bravery
    if ending:
        kind = view["pending_decision"]["decision_type"]
        health = row["wounds"] if cleanup else old["wounds"]
        row["survivors"] = sorted(m for m, left in health.items() if left)
        if volley_end:
            row["a_survivors"] = sorted(m for m, left in row["a_wounds"].items() if left)
            turn, phase = scout_end_scope(meta["game_id"], kind, row["a_survivors"], defender=A)
        elif bravery:
            phase = "movement"
        elif handoff:
            require(3 <= len(row["survivors"]) <= 5, "unexpected survivor count after Shooting")
            turn, phase = dict(game_id=meta["game_id"], active_player_id=next_owner, battle_round=2), "movement"
        else:
            turn, phase = scout_end_scope(meta["game_id"], kind, row["survivors"])
        row.update(scope=turn, phase=phase)
    else:
        phase = None if terminal else "movement" if kind in (REACTION, ACTION) else "shooting"
    owner, number = turn["active_player_id"], turn["battle_round"]
    require(meta["last_activity_at"] is None and fields(view, dict(stage="complete" if terminal else "battle",
            current_setup_step=None, active_player_id=None if terminal else owner, battle_round=number,
            current_battle_phase=phase)), "wrong pair checkpoint")
    public_missions(view, fixed=True, draw=False, pair=True, battle=True)
    check_points(view, turn_index(turn) + 1)
    on_board = number >= 2 and (not ending or owner == B) and not vehicle
    poses, groups, first_group = board(layout, moved=True, arrived=on_board,
                                       coherency=first == PAIR_COHERENCY,
                                       in_range=allocating or kind in (GROUP, HIT_OFFER, ALLOCATE_MODEL))
    if after_saves and not allocating:
        cards = view.get("model_display_by_id")
        require(isinstance(cards, dict), "missing Scout model cards")
        for model in groups[SCOUT[B]]:
            card = cards.get(model)
            require(isinstance(card, dict) and fields(card, dict(model_instance_id=model, unit_instance_id=SCOUT[B],
                    visible_status="visible")) and type(card["starting_wounds"]) is type(card["wounds_remaining"]) is int
                    and card["starting_wounds"] == card["wounds_remaining"] == 2, "expected five intact defending Scouts")
    require(first_group == first, "wrong Fixed pair deployment layout")
    limits = {key: data[key] for key in ("retention_limit", "revision_retention_limit")}
    require(all(type(limit) is int and limit > 0 for limit in limits.values()), "invalid player retention limits")
    row.update(board=poses, first_group=first_group, cp=view["public_command_point_ledgers"], limits=limits,
               turn=view["primary_rules_unit_turn_start_snapshots"], mission=digest(view["mission_setup"]))
    require(row["revision"] > old["revision"] and row["cursor"] != old["cursor"]
            and row["projection"] != old["projection"]
            and all(row[key] == old[key] for key in ("board", "rules", "source")), "unchanged view or altered board")
    pair_turns(old, row, turn)
    if terminal:
        row["result"] = terminal_result(meta, view)
    else:
        if cleanup:
            require(len(row["survivors"]) == len(old["survivors"]) - 1 and row["survivors"]
                    and kind in AFTER_SCOUT_END, "expected one Scout casualty and an unanswered B decision")
        elif (ending or returning or return_fire or kind in (SHOOTING_TYPE, DECLARE) or after_decline
                or allocating and kind in (ACTION, REACTION)):
            require(row["wounds"] == old["wounds"], "changed Scout wounds after the last rifle")
        if ending and first == PAIR_COHERENCY:
            require(row["unit_keywords"] == old["unit_keywords"], "changed Scout unit keywords at turn end")
        row["request"] = pair_end_offer(meta, view, owner, kind, scouts_complete=scouts_complete,
                                        keep_wounds=keep_wounds, ending=(row, groups) if ending else None)
        if kind == HIT_OFFER:
            row["hit_view"] = {key: view[key] for key in ("game_id", "pending_decision", "pending_proposal")}
    if after_volley:
        # Check all fourteen original profiles and the normalized board above.
        # Only living Scouts belong in subsequent selections and turn starts.
        require(all(row[key] == old[key] for key in ("wounds", "poses", "a_wounds", "a_poses")),
                "changed Scout damage or positions after the return volley")
        alpha, _ = two_squad_survivors(row)
        row["a_survivors"] = groups[SCOUT[A]] = alpha
    return row, groups


def pair_movement(take, unique, turn, groups, request, row, order):
    game, number, owner = turn["game_id"], turn["battle_round"], turn["active_player_id"]
    opening = number == 1 and owner == A
    ingress = number == 2 and owner == A
    units = SECOND_UNITS if owner == A else (SCOUT[B],)
    if opening:
        units = order
    elif ingress:
        units = SECOND_UNITS[:2]
    request, selected = movement_choices(take, unique, game, groups, request, 2 * len(units), owner=owner,
                                         battle_round=number, normal_first_group=row["first_group"] if opening else None)
    require(tuple(selected) == tuple(units), "wrong Fixed pair Movement order")
    if ingress:
        vehicle_arrival(take, unique, game, groups, request, row)


def shooting_type_request(take, unique, game, request, shooter, *, owner=A):
    shooting_offer(request, game, owner=owner, scouts_complete=shooter == DEEP)
    chosen = finite_answer(take, unique, request, required=shooter)
    unit = dict(request["payload"], unit_instance_id=shooter)
    selected = dict(unit, request_id=chosen["request_id"], result_id=chosen["result_id"],
                    phase_body_status="unit_selected")
    require(digest(take("shooting_unit_selected")) == digest(selected), "wrong shooter selection")

    # Source aliases belong to this viewer's unit selection. The type has
    # its own request and result, both required by the ordinary completion.
    source = dict(unit, source_decision_request_id=chosen["request_id"], source_decision_result_id=chosen["result_id"])
    types = take("decision_requested")
    offer = dict(source, legal_shooting_types=["normal"])
    normal = dict(option_id="normal", label="Normal Shooting",
                  payload=dict(source, submission_kind=SHOOTING_TYPE, shooting_type="normal"))
    expected = dict(actor_id=owner, decision_type=SHOOTING_TYPE, request_id=types["request_id"],
                    payload=offer, options=[normal])
    notice = dict(offer, request_id=types["request_id"])
    require(digest(types) == digest(expected) and digest(take("shooting_type_selection_requested")) == digest(notice),
            "wrong Normal Shooting request")
    return source, types


def normal_shooting(take, unique, types):
    answer = finite_answer(take, unique, types, required="normal")
    keys = ("game_id", "battle_round", "active_player_id", "phase", "unit_instance_id")
    unit = {key: types["payload"][key] for key in keys}
    effect = dict(unit, shooting_type="normal", request_id=answer["request_id"], result_id=answer["result_id"],
                  phase_body_status="shooting_type_selected")
    require(digest(take("shooting_type_selected")) == digest(effect), "wrong Normal Shooting selection")
    return answer


def no_attacks(take, source, answer):
    completed = dict(source, player_id=source["active_player_id"], shooting_type="normal",
                     type_request_id=answer["request_id"], type_result_id=answer["result_id"],
                     out_of_phase=False, firing_deck_embarked_unit_instance_ids=[])
    require(digest(take("shooting_without_attacks_completed")) == digest(completed),
            "wrong Shooting completion without attacks")


def scout_type(take, unique, game, request):
    source, types = shooting_type_request(take, unique, game, request, SCOUT[A])
    return source, normal_shooting(take, unique, types)


def scout_shooting(take, unique, game, request):
    source, answer = scout_type(take, unique, game, request)
    no_attacks(take, source, answer)
    return take("decision_requested")


@cache
def rifle_checks():
    # Reuse only the pure evidence checks shared with the five-rifle 49.4
    # fixture. All transport, aliases, setup and board checks remain on 49.5.
    return SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_squad494.py"))))


def group_interaction(interaction, ids, selected, *, declaration=False):
    kind = "weapon_allocation_matrix"
    inputs = ["weapon_allocations", "target_allocations"]
    entities = ["attacking_model", "weapon_instance", "target_unit"] if declaration else ["weapon_group"]
    proposal = "shooting_declaration" if declaration else None
    schema = "proposal-payload.schema.json#/$defs/shooting_declaration" if declaration else None
    submission = "parameterized" if declaration else "finite"
    limits = dict(candidate_option_ids=ids, entity_kinds=entities, minimum_selections=None,
                  maximum_selections=None, maximum_distance_in=None, minimum_enemy_distance_in=None,
                  exact_model_count=None, must_preserve_coherency=None, may_enter_engagement_range=None,
                  placement_kinds=[], submission_schema_ref=submission + "-submission.schema.json",
                  proposal_schema_ref=schema)
    variant = dict(variant_id=proposal or "finite_option", interaction_kind=kind, required_inputs=inputs,
                   proposal_schema_ref=schema, display_label="Submit Allocations")
    expected = dict(schema_version="interaction-descriptor-v2-variants", interaction_kind=kind,
                    required_inputs=inputs, submission_kind=submission, proposal_kind=proposal, constraints=limits,
                    selected_entity_ids=[selected], submission_variants=[variant],
                    display_hints=dict(confirm_label="Submit Allocations", decline_label=None))
    require(digest(interaction) == digest(expected), "wrong declaration interaction" if declaration else
            "wrong finite weapon group interaction")


def rifle_inventory(proposal, groups, *, coherency=False):
    squad = rifle_checks()
    weapons, candidates = proposal["available_weapons"], proposal["target_candidates"]
    by_copy = {c["weapon_instance_id"]: c for c in candidates}
    bearers = dict(zip(groups[SCOUT[A]], RANGE_END, strict=True))
    require(len(weapons) == len(candidates) == len(by_copy) == 5
            and set(by_copy) == {w["weapon_instance_id"] for w in weapons}
            and set(bearers) == {w["model_instance_id"] for w in weapons}, "wrong five-rifle inventory")
    shots = {}
    for weapon in weapons:
        model, key = weapon["model_instance_id"], weapon["weapon_instance_id"]
        profile, candidate = weapon["weapon_profile"], by_copy[key]
        rifle = dict(weapon_instance_id=key, wargear_id="core-bolt-rifle", weapon_profile_id=squad.snap.RIFLE)
        expected = dict(profile_id=rifle["weapon_profile_id"], attack_profile=dict(fixed_attacks=2, dice_expression=None),
                        range_profile=dict(kind="distance", distance_inches=24))
        require(key.strip() and matches(weapon, dict(rifle, model_instance_id=model, weapon_profile=profile))
                and fields(profile, expected), "wrong physical Scout rifle")
        binding = dict(source_request_id=proposal["request_id"], weapon_instance_id=key,
                       target_profiles=[dict(target_unit_instance_id=SCOUT[B], weapon_profile=profile)])
        target = dict(attacker_unit_instance_id=SCOUT[A], target_unit_instance_id=SCOUT[B], observer_model_id=model,
                      weapon_profile_id=rifle["weapon_profile_id"], is_legal=True, violation_code=None, message=None,
                      shooting_types=["normal"], hit_roll_modifier=0, visibility_cache_key=proposal["visibility_cache_key"],
                      required_weapon_ability_selections=[], weapon_ability_selection_context=binding)
        require(fields(candidate, target) and type(candidate["hit_roll_modifier"]) is int,
                "wrong Normal rifle candidate or source")
        counts = squad.FULL_COUNTS[bearers[model]]
        if coherency:
            # The third target moved. Check Core's actual nonempty witness and both
            # public pool memberships instead of assuming the original counts.
            counts = len(candidate["target_visible_model_ids"]), len(candidate["target_in_range_model_ids"])
            require(all(counts), "missing Scout target evidence")
        squad.snap.sight(proposal, model, candidate, groups[SCOUT[B]], counts)
        shots[key] = dict(rifle, attacker_model_instance_id=model, target_unit_instance_id=SCOUT[B],
                          shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                          firing_deck_source_model_instance_id=None)
    return shots


def rifle_groups(issued, context, shots, pools, *, target=SCOUT[B], one=False):
    squad = rifle_checks()
    ids = [o["option_id"] for o in issued["options"]]
    groups = issued["payload"]["group_ids"]
    expected = dict(context, submission_kind=GROUP, target_unit_instance_id=target, group_ids=groups)
    count = len(shots)
    if one:
        # The automatic request never appears in a projection. Verify its
        # entire envelope here before consuming the matching result.
        actor = context["attacker_player_id"]
        require(count == 1 and (actor, target) in ((A, SCOUT[B]), (B, SCOUT[A]))
                and issued["actor_id"] == actor and issued["decision_type"] == GROUP
                and set(issued) == {"actor_id", "decision_type", "request_id", "options", "payload"},
                "wrong automatic Scout group request")
    else:
        require(2 <= count <= 5, "wrong weapon group inventory or sequence")
    require(isinstance(groups, list) and len(ids) == len(set(ids)) == len(groups) == count == len(pools)
            and set(ids) == set(groups)
            and all(key.strip() for key in ids) and digest(issued["payload"]) == digest(expected),
            "wrong weapon group inventory or sequence")
    observed = {}
    for option in issued["options"]:
        key = option["option_id"]
        group = option["payload"]["gathered_group"]
        indices = group["pool_indices"]
        require(isinstance(indices, list) and len(indices) == 1 and type(indices[0]) is int
                and 0 <= indices[0] < count and indices[0] not in observed, "missing or repeated rifle pool")
        index = indices[0]
        pool = pools[index]
        signature = squad.signature(pool)
        expected_group = dict(group_id=key, target_unit_instance_id=target, target_has_character=False,
                              pool_indices=[index], total_attacks=2, signature=signature,
                              contributions=[squad.snap.contribution(shots[index], index)])
        selection = dict(sequence_id=context["sequence_id"], submission_kind=GROUP, target_unit_instance_id=target,
                         gathered_group=expected_group)
        require(digest(option) == digest(dict(option_id=key, label=key, payload=selection)),
                "wrong rifle group or contribution")
        # Compare the physical contribution by declaration index and public
        # bearer, never by group/weapon aliases or the order of the options.
        observed[index] = dict(signature, target_visible_model_ids=sorted(pool["target_visible_model_ids"]),
                               target_in_range_model_ids=sorted(pool["target_in_range_model_ids"]))
    return observed


def scout_declaration_request(take, unique, source, row, *, rifles, targets):
    request = take("decision_requested")
    key = request["request_id"]
    unique(key, "request")
    proposal = request["payload"]["proposal_request"]
    cache_key = proposal["visibility_cache_key"]
    identity = dict(request_id=key, decision_type=DECLARE, actor_id=source["active_player_id"])
    kind = "shooting_declaration"
    context = dict(source, request_id=key, selected_shooting_type="normal", visibility_cache_key=cache_key)
    expected = dict(context, **identity, proposal_kind=kind, ruleset_descriptor_hash=row["rules"],
                    firing_deck_value=None, shooting_weapon_selection_limits=[],
                    available_weapons=proposal["available_weapons"], target_candidates=proposal["target_candidates"])
    option = dict(option_id=fresh.SUBMIT, label="Submit Parameterized Payload",
                  payload=dict(submission_kind="parameterized"))
    payload = dict(proposal_request=expected, request_context=None, nested_interaction_requests=[])
    notice = dict(context, available_weapon_count=rifles, target_candidate_count=rifles * targets)
    require(cache_key.strip() and digest(request) == digest(dict(identity, options=[option], payload=payload))
            and digest(take("shooting_declaration_requested")) == digest(notice), "wrong Scout declaration request")
    return request


def empty_scout_sequence(take, proposal, result, accepted, *, owner):
    # Empty selection consumes the shooter. Core still completes an empty
    # attack sequence, unlike a type choice with no declaration available.
    phase = {k: proposal[k] for k in ("game_id", "battle_round", "active_player_id", "phase")}
    key = proposal["request_id"]
    expected = dict(phase, unit_instance_id=SCOUT[owner], request_id=key, result_id=result["result_id"],
                    proposal_request_id=key, visibility_cache_key=proposal["visibility_cache_key"],
                    attack_pools=[], weapons_without_attacks=[], one_shot_weapon_use_records=[],
                    ranged_attack_history_record=None, ineligible_unit_instance_ids=[],
                    phase_body_status="declaration_accepted")
    require(digest(accepted) == digest(expected), "wrong empty Scout declaration or expenditure")
    participants = take("attack_sequence_models_attacked")
    sequence = dict(sequence_id=participants["sequence_id"], attacking_unit_instance_id=SCOUT[owner])
    expected = dict(phase, **sequence, attack_phase="shooting", model_instance_ids=[])
    require(isinstance(sequence["sequence_id"], str) and sequence["sequence_id"].strip()
            and digest(participants) == digest(expected), "unexpected Scout participation")
    require(digest(take("attack_sequence_completed")) == digest(dict(sequence, attacker_player_id=owner)),
            "wrong empty Scout sequence completion")
    return sequence["sequence_id"]


def offered_scout_rifles(proposal, *, subset=False):
    # Compare even the unselected offers by public bearer. The two viewers
    # can have different request, weapon and sequence aliases.
    offered = {}
    contexts = set()
    for candidate in proposal["target_candidates"]:
        rules = candidate["targeting_rule_ids"]
        require(rules in ([], ["core-rules:benefit-of-cover"]), "unexpected Scout targeting rule")
        sight = candidate["line_of_sight_witness"]
        profile = candidate["weapon_ability_selection_context"]["target_profiles"][0]["weapon_profile"]
        offered[candidate["observer_model_id"]] = dict(
            visible=sorted(candidate["target_visible_model_ids"]), ranged=sorted(candidate["target_in_range_model_ids"]),
            seen=sorted(sight["visible_model_ids"]), full=sorted(sight["fully_visible_model_ids"]),
            profile=profile, rules=rules)
        if subset:
            require(len(candidate) == 17 and re.fullmatch("weapon-instance:" + fresh.SHA, candidate["weapon_instance_id"])
                    and re.fullmatch(r"los:[0-9a-f]{16}", proposal["visibility_cache_key"])
                    and profile.get("name") == "Core bolt rifle"
                    and digest(profile) == digest(proposal["available_weapons"][0]["weapon_profile"]),
                    "inconsistent Scout subset copy, visibility or profile")
            # Opening and return fire use the same 49.5.0 sight evidence.
            return_sight(sight, contexts, True)
            offered[candidate["observer_model_id"]]["sight"] = sight["context_fingerprint"]
    return offered


def scout_subset_acceptance(proposal, result, accepted):
    # Preserve the issued ability context and cover rule as the five rows
    # compact to just the declared copies.
    shots = result["payload"]["declarations"]
    candidates = {c["weapon_instance_id"]: c for c in proposal["target_candidates"]}
    pools = []
    for shot in shots:
        candidate = candidates[shot["weapon_instance_id"]]
        binding = candidate["weapon_ability_selection_context"]
        keys = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier", "targeting_rule_ids")
        pools.append(dict(shot, **{k: candidate[k] for k in keys}, attacks=2, weapon_selection_context=binding,
                          weapon_profile=binding["target_profiles"][0]["weapon_profile"]))
    unit = dict(request_id=proposal["request_id"], result_id=result["result_id"], active_player_id=A,
                battle_round=1, phase="shooting", unit_instance_id=SCOUT[A])
    expected = dict(unit, game_id=proposal["game_id"], phase_body_status="declaration_accepted",
                    proposal_request_id=proposal["request_id"], visibility_cache_key=proposal["visibility_cache_key"],
                    ranged_attack_history_record=dict(unit, player_id=A), one_shot_weapon_use_records=[],
                    ineligible_unit_instance_ids=[], attack_pools=pools)
    require(digest(accepted) == digest(expected), "wrong Scout subset history or accepted rifle pools")
    return shots


def scout_declaration(take, unique, source, row, groups, *, hold_fire=False, subset=None):
    squad = rifle_checks()
    request = scout_declaration_request(take, unique, source, row, rifles=5, targets=1)
    key = request["request_id"]
    identity = dict(request_id=key, decision_type=DECLARE, actor_id=A)
    proposal = request["payload"]["proposal_request"]
    kind, cache_key = proposal["proposal_kind"], proposal["visibility_cache_key"]
    inventory = rifle_inventory(proposal, groups, coherency=row["first_group"] == PAIR_COHERENCY)
    record = take("decision_recorded")
    result = record["result"]
    unique(record["record_id"], "record")
    unique(result["result_id"], "result")
    keys = []
    if subset is not None:
        # Local clicks are absent from history. A submits the selected copies
        # in issued order. B's independently ordered inventory uses B's aliases.
        # rifle_groups compares public bearers by compact pool index below.
        issued = list(inventory)
        declarations = result["payload"]["declarations"]
        require(isinstance(declarations, list) and len(declarations) == len(subset), "wrong Scout subset size")
        keys = [shot["weapon_instance_id"] for shot in declarations]
        require(len(set(keys)) == len(keys) and set(keys) <= inventory.keys()
                and (row["viewer"] != A or keys == [issued[i] for i in sorted(subset)]),
                "wrong Scout subset or issued order")
    elif not hold_fire:
        keys = [shot["weapon_instance_id"] for shot in result["payload"]["declarations"]]
        require(len(keys) == 5 and set(keys) == set(inventory) and (row["viewer"] != A or keys == list(inventory)),
                "expected all five rifles in A's issued order")
    body = dict(proposal_request_id=key, proposal_kind=kind, player_id=A, battle_round=1, unit_instance_id=SCOUT[A],
                source_decision_request_id=source["source_decision_request_id"],
                source_decision_result_id=source["source_decision_result_id"], visibility_cache_key=cache_key,
                firing_deck_selection=None, declarations=[inventory[k] for k in keys])
    answer = dict(identity, selected_option_id=fresh.SUBMIT, result_id=result["result_id"], payload=body)
    require(digest(record) == digest(dict(record_id=record["record_id"], request=request, result=answer)),
            "wrong Scout declaration answer")
    accepted = take("shooting_declaration_accepted")
    if hold_fire:
        empty_scout_sequence(take, proposal, result, accepted, owner=A)
        return take("decision_requested"), offered_scout_rifles(proposal)
    if subset is not None:
        shots = scout_subset_acceptance(proposal, result, accepted)
    else:
        old = dict(request=key, decision=digest(request), expected=digest(body))
        shots = squad.acceptance(record, accepted, old, source["game_id"], all_five=True)
    choice, auto = take("decision_requested"), take("decision_recorded")
    unique(choice["request_id"], "request")
    unique(auto["record_id"], "record")
    unique(auto["result"]["result_id"], "result")
    target = squad.automatic(choice, auto, take("attack_sequence_auto_selection_recorded"), source["game_id"])
    single = subset is not None and len(subset) == 1
    require(set(auto) == {"record_id", "request", "result"} and set(choice) == set(fresh.decision(choice))
            and (not single or set(choice["options"][0]) == {"option_id", "label", "payload"})
            and choice["options"][0]["label"] == SCOUT[B], "wrong automatic target record")
    issued = take("decision_requested")
    require(set(issued) == set(fresh.decision(issued)) and issued["actor_id"] == A
            and issued["decision_type"] == GROUP, "wrong Scout group request")
    verified = rifle_groups(issued, target, shots, accepted["attack_pools"], one=single)
    if subset is not None:
        return issued, dict(offered=offered_scout_rifles(proposal, subset=True), groups=verified)
    return issued, verified


@cache
def hit_checks():
    # Reuse only the pure die and opportunity checks. No 49.4 transport or commands.
    return SimpleNamespace(**runpy.run_path(str(Path(__file__).with_name("prepare_p5_normal_order494.py"))))


def scout_hit_catalog(unique, options, catalog_id=None, *, actor=A):
    use, = (o for o in options if o["option_id"] != DECLINE)
    catalog = use["payload"]["catalog_record"]
    if catalog_id is None:
        unique(catalog["record_id"], "record")
    else:
        require(catalog["record_id"] == catalog_id, "changed Scout Command Re-roll catalog record")
    policy = dict(same_stratagem_per_phase=True, same_unit_target_per_phase=True, once_per_turn=False,
                  once_per_battle=False, once_per_target_per_phase=False, allow_battle_shocked_targets=False)
    target = dict(target_kind="friendly_unit", target_policy_id="command_reroll_unit", enumerable=True,
                  required_keywords=[], required_keywords_any=[], required_faction_keywords=[],
                  excluded_keywords=[], excluded_faction_keywords=[])
    definition = dict(stratagem_id="command-reroll", name="Command Re-roll", handler_id="core:command-reroll",
        source_id="gw-11e-core-stratagems:core:command-reroll", command_point_cost=1, category="battle_tactic",
        when_descriptor="after dice roll", target_descriptor="That unit or model.", effect_descriptor="reroll that dice roll",
        restrictions_descriptor="same stratagem and same targeted unit per phase",
        timing=dict(phase=None, trigger_kind="after_dice_roll", timing_window_id=None), target_spec=target,
        restriction_policy=policy, effect_payload=None, eligible_roll_types=["advance_roll", "charge_roll",
        "damage_roll", "hazardous_test", "hit_roll", "number_of_attacks_roll", "save_roll", "wound_roll"])
    expected = dict(record_id=catalog["record_id"], definition=definition, availability_kind="core",
                    detachment_id=None, disabled=False)
    require(use["option_id"] == "use-stratagem:command-reroll:target:" + SCOUT[actor]
            and all(set(o) == {"option_id", "label", "payload"} for o in options)
            and digest(catalog) == digest(expected), "wrong Scout Command Re-roll")
    return catalog["record_id"]


def scout_hit_dice(take, unique, result):
    shot, = result["payload"]["gathered_group"]["contributions"]
    sequence = result["payload"]["sequence_id"]
    dice = []
    for index in (1, 2):
        attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
        dice.append(scout_roll(take, unique, result["actor_id"], "attack_sequence.hit",
                               f"Hit roll for {shot['weapon_profile_id']} attack {attack}"))
    faces = [event["payload"]["total"] for event in dice]
    return dice, dict(bearer=shot["attacker_model_instance_id"], pool=shot["pool_index"], faces=faces)


def selected_scout_group(take, unique, issued, viewer, position):
    # Only the shooter chooses by display order. The other viewer can
    # have different aliases and ordering for the same bearer and pool.
    required = issued["options"][position]["option_id"] if viewer == issued["actor_id"] else None
    result = finite_answer(take, unique, issued, required=required)
    dice, facts = scout_hit_dice(take, unique, result)
    return result, dice, facts


def scout_group(take, unique, issued, row, position, *, keep=None):
    result, dice, facts = selected_scout_group(take, unique, issued, row["viewer"], position)
    if keep == "save":
        row["rifle"] = issued, result
    if keep:
        following, outcomes = scout_hits(take, unique, issued, result, dice, row, keep=keep)
        return following, dict(facts, **outcomes)
    asked = take("decision_requested")
    hit_checks().hit_offer(row["hit_view"], asked, dice[0])
    payload = asked["payload"]
    window = payload["opportunity_window"]
    unique(window["window_id"], "window")
    unique(window["timing_window"]["descriptor"]["descriptor_id"], "derived")
    # Core anchors this opportunity to the first hit, but the boundary
    # includes both dice. Compare the second event's own visible sequence.
    require(window["sequence_number"] == dice[1]["sequence_number"]
            and set(window) == {"window_id", "timing_window", "state_hash", "sequence_number", "revision",
                                "anchor_event_ids", "acting_player_id", "eligible_player_ids", "priority_order",
                                "legal_actions", "default_action_id", "closes_on", "metadata"}
            and set(payload) == {"finite", "stratagem_context", "submission_family", "opportunity_window_id",
                                 "opportunity_window", "legal_action_fingerprint"}, "wrong Scout hit boundary")
    scout_hit_catalog(unique, asked["options"])
    return asked, facts


def scout_die_offer(take, unique, turn, event, catalog_id, authorities, *, actor=A):
    # A die may have been rolled several events before the window opened.
    # Bind its own anchor separately from this request's visible boundary.
    asked = take("decision_requested", with_event=True)
    request, die = asked["payload"], event["payload"]
    options, payload = request["options"], request["payload"]
    window = payload["opportunity_window"]
    key, fingerprint = window["window_id"], payload["legal_action_fingerprint"]
    descriptor_id = window["timing_window"]["descriptor"]["descriptor_id"]
    unique(key, "window")
    unique(descriptor_id, "derived")
    # Core projects these two hashes per request. The catalog, in contrast,
    # keeps the same record alias throughout this viewer's history.
    for family, value in (("state", window["state_hash"]), ("actions", fingerprint)):
        require(re.fullmatch(fresh.SHA, value) and (family, value) not in authorities, "stale Scout window authority")
        authorities.add((family, value))
    state = dict(original_result=die, current_values=die["values"], current_total=die["total"],
                 rerolls=[], result_override=None)
    target = dict(roll_id=die["roll_id"], roll_type=die["spec"]["roll_type"], affected_unit_instance_id=SCOUT[actor])
    trigger = dict(target, source_phase="shooting", dice_roll_state=state)
    scope = dict(turn, player_id=actor, timing_window_id=key, trigger_kind="after_dice_roll")
    context = dict(scope, trigger_payload=trigger)
    descriptor = dict(descriptor_id=descriptor_id, source_rule_id="core:command-reroll", trigger_kind="after_dice_roll",
                      phase="shooting", source_step=target["roll_type"], metadata=target)
    timing = dict(turn, window_id=key, descriptor=descriptor, trigger_event_id=event["event_id"])
    expected = dict(window_id=key, timing_window=timing, state_hash=window["state_hash"],
                    sequence_number=asked["sequence_number"] - 1, revision=1, anchor_event_ids=[event["event_id"]],
                    acting_player_id=turn["active_player_id"], eligible_player_ids=[actor], priority_order=[actor],
                    legal_actions=window["legal_actions"],
                    default_action_id=DECLINE, closes_on="all_players_pass_current_revision",
                    metadata=dict(phase="shooting", roll_type=target["roll_type"], roll_id=target["roll_id"]))
    body = dict(finite=True, submission_family="opportunity_window", opportunity_window_id=key,
                opportunity_window=expected, legal_action_fingerprint=fingerprint, stratagem_context=context)
    ids = [o["option_id"] for o in options]
    require(isinstance(options, list) and len(ids) == len(set(ids)) == 2 and DECLINE in ids
            and digest(request) == digest(dict(actor_id=actor, decision_type=HIT_OFFER, request_id=request["request_id"],
                                               options=options, payload=body)), "wrong Scout die, window or actor")
    catalog_id = scout_hit_catalog(unique, options, catalog_id, actor=actor)
    hit_checks().armour.check_actions(options, window, fingerprint, context, target, state, unit=SCOUT[actor], actor=actor)
    return request, catalog_id, scope, state


def decline_scout_die(take, unique, request, scope):
    result = finite_answer(take, unique, request, required=DECLINE)
    decline = dict(scope, request_id=request["request_id"], result_id=result["result_id"], decision_type=HIT_OFFER)
    require(digest(take("stratagem_window_declined")) == digest(decline), "wrong Scout decline")


def kept_scout_die(take, unique, request, scope, state, shot, sequence, index, kind):
    decline_scout_die(take, unique, request, scope)
    step = take("attack_sequence_step")
    require(step.get("step") == kind, f"missing Scout {kind} result")
    detail = step["payload"]
    attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
    successful, critical, target = detail["successful"], detail["critical"], detail["target_number"]
    # Verify the selected Standard rifle's evidence. Trust Core's result
    # flags and published target number without classifying the die face.
    evidence = dict(weapon_profile_id=shot["weapon_profile_id"], selected_weapon_ability_ids=[], is_psychic_attack=False,
                    roll_state=state, unmodified_roll=state["current_total"], final_roll=state["current_total"],
                    modifier=0, capped_modifier=0, skipped=False, target_number=target,
                    critical_threshold=6, critical_is_threshold=False, successful=successful, critical=critical)
    if kind == "hit":
        evidence.update(generated_hits=1, minimum_unmodified_success=2, success_requires_exact=False,
                        unmodified_success_threshold_active=False,
                        threshold_source_ids=["gw-11e-core-critical-hits:critical-hit-success-faq"])
    else:
        evidence.update(strength=4, toughness=4)
    expected = dict(step=kind, sequence_id=sequence, attack_context_id=attack, attack_index=index - 1,
                    pool_index=shot["pool_index"], payload=evidence)
    require(type(successful) is type(critical) is bool and type(target) is int and 2 <= target <= 6
            and digest(step) == digest(expected), f"wrong {kind} effect, die or attack")
    if critical:
        require(successful and digest(take("attack_sequence_step")) == digest(dict(expected, step="critical_" + kind)),
                f"missing or changed critical {kind}")
    # Allocation retains both rolls without the three weapon fields on the step.
    roll = {k: v for k, v in detail.items() if k not in ("weapon_profile_id", "is_psychic_attack",
                                                         "selected_weapon_ability_ids")}
    return (successful, critical, target), roll


def scout_rifle_completed(take, turn, issued, shot):
    completed = dict(turn, attack_phase="shooting", sequence_id=issued["payload"]["sequence_id"],
                     attacking_unit_instance_id=SCOUT[turn["active_player_id"]],
                     model_instance_ids=[shot["attacker_model_instance_id"]])
    require(digest(take("attack_sequence_models_attacked")) == digest(completed), "wrong completed Scout rifle")


def remaining_scout_groups(take, turn, issued, result, shot, *, automatic=False):
    scout_rifle_completed(take, turn, issued, shot)
    following = take("decision_requested")
    if turn["active_player_id"] == B and following["decision_type"] == REPLACE_TARGET:
        # Check the interrupted selection against the unresolved groups
        # and this viewer's original declaration pools in return_replacement.
        return following
    check_scout_target(following)
    remaining = {o["option_id"]: o for o in issued["options"] if o["option_id"] != result["selected_option_id"]}
    options, ids = following["options"], following["payload"]["group_ids"]
    # The original declaration indices survive. Neither list is a new pool order.
    counts = (1,) if automatic else (2, 3, 4)
    require(isinstance(options, list) and isinstance(ids, list) and len(remaining) in counts
            and len(options) == len(ids) == len(remaining)
            and set(ids) == remaining.keys() and digest({o["option_id"]: o for o in options}) == digest(remaining)
            and digest(following) == digest(dict(issued, request_id=following["request_id"], options=options,
                                                  payload=dict(issued["payload"], group_ids=ids))),
            "wrong remaining Scout groups")
    return following


def automatic_scout_group(take, unique, turn, issued, player, view):
    # The declaration or previous completion left exactly one group.
    # Core records its answer and a separate automatic-selection event.
    require(len(issued["options"]) == 1, "expected one automatic Scout group")
    result = finite_answer(take, unique, issued)
    evidence = {key: result[key] for key in ("request_id", "result_id", "decision_type", "selected_option_id")}
    require(digest(take("attack_sequence_auto_selection_recorded")) == digest(evidence),
            "wrong automatic Scout group record")
    dice, facts = scout_hit_dice(take, unique, result)
    # Core records any automatic casualty before the new opportunity.
    # Its receipt can advance the boundary without changing the first die's anchor.
    phase = dict(turn, phase="shooting")
    scout_pending_departure(take, unique, phase, player)
    actor = turn["active_player_id"]
    request, catalog_id, scope, state = scout_die_offer(take, unique, phase, dice[0], player["catalog_id"],
                                                        player["authorities"], actor=actor)
    player["catalog_id"] = catalog_id
    player["automatic"] = issued, result, dice, scope, state
    hit_checks().armour.check_interaction(view["pending_decision"], actor=actor)
    return request, facts


def scout_roll(take, unique, actor, kind, reason):
    event = take("dice_rolled", with_event=True)
    die = event["payload"]
    unique(die["roll_id"], "roll")
    spec = dict(actor_id=actor, roll_type=kind, expression=dict(quantity=1, sides=6, modifier=0),
                reason=reason, reroll_forbidden_rule_ids=[])
    face = die["total"]
    require(type(face) is int and 1 <= face <= 6 and digest(die) == digest(
        dict(roll_id=die["roll_id"], spec=spec, source="rng", values=[face], total=face)),
        f"wrong Scout {kind.rsplit('.', 1)[-1]} die")
    return event


def scout_allocation(take, result, allocation, attacks, states):
    # The next damage choice carries the lowest pending die, breaking ties
    # by attack index. Neither the roll representative nor its face selects a model.
    index = min(states, key=lambda i: (states[i]["current_total"], i))
    state = states[index]
    sequence = result["payload"]["sequence_id"]
    group = result["payload"]["gathered_group"]
    shot, = group["contributions"]
    pool = shot["pool_index"]
    attacker = result["actor_id"]
    defender = B if attacker == A else A
    attack = dict(attacks[index], sequence_id=sequence, source_phase="shooting", pool_index=pool,
                  attack_context_id=f"{sequence}:pool-{pool + 1:03d}:attack-{index:03d}",
                  attack_index=index - 1, generated_hit_index=0, attacker_player_id=attacker, defender_player_id=defender,
                  attacking_unit_instance_id=SCOUT[attacker], target_unit_instance_id=SCOUT[defender],
                  attacker_model_instance_id=shot["attacker_model_instance_id"],
                  weapon_instance_id=shot["weapon_instance_id"], weapon_profile_id=shot["weapon_profile_id"],
                  selected_weapon_ability_ids=[], is_psychic_attack=False, allocation=None, save_options=[],
                  damage_profile=json.loads(group["signature"]["damage"]))
    # The allocation group remains the original batch even after a casualty.
    models = allocation["allocation_context"]["alive_model_ids"]
    body = dict(selection_kind="damage_allocation_model", allocation_group=allocation["allocation_group"],
                allocation_context=allocation["allocation_context"], legal_model_ids=models, attack_context=attack,
                save_die=dict(attack_context=attack, roll_state=state, value=state["current_total"]))
    asked = take("decision_requested")
    require(isinstance(asked.get("options"), list), "missing Scout allocation options")
    ids = [o["option_id"] for o in asked["options"]]
    options = [dict(option_id=m, label=m, payload=dict(submission_kind=ALLOCATE_MODEL, selected_model_id=m))
               for m in ids]
    expected = dict(actor_id=defender, decision_type=ALLOCATE_MODEL, request_id=asked["request_id"], payload=body,
                    options=options)
    require(sorted(ids) == models and digest(asked) == digest(expected), "wrong Scout model choice, attack or save")
    return asked, index


def scout_damage_context(row, defender):
    alive = sorted(m for m, left in row["defenders"].items() if left)
    injured = [m for m in alive if row["defenders"][m] == 1]
    # On this single-profile board Core allocates the entire group. Later
    # contexts retain only surviving members, even after a successful save.
    return dict(target_unit_instance_id=SCOUT[defender], alive_model_ids=alive, wounded_model_ids=injured,
                already_allocated_model_ids=alive if row.get("allocated") else [],
                attached_unit_bodyguard_model_ids=[], attached_unit_character_model_ids=[], attacker_constraint=None)


def scout_save_batch(take, unique, turn, row, result, attacks, catalog_id, authorities, *, keep_saves):
    # The grouped event has its own zero index even if only attack two wounded.
    sequence = result["payload"]["sequence_id"]
    pool, = result["payload"]["gathered_group"]["pool_indices"]
    source = f"{sequence}:pool-{pool + 1:03d}"
    contexts = [f"{source}:attack-{i:03d}" for i in attacks]
    step = take("attack_sequence_step")
    require(step.get("step") == "allocate", "missing Scout allocation")
    group = step["payload"]["allocation_group"]
    group_id, evidence = group["group_id"], group["role_evidence"]
    defender = B if turn["active_player_id"] == A else A
    scope = scout_damage_context(row, defender)
    models, injured = scope["alive_model_ids"], scope["wounded_model_ids"]
    require(isinstance(group_id, str) and group_id.strip() and isinstance(evidence, list)
            and all(isinstance(item, str) and item.strip() for item in evidence)
            and "allocation-role:non_character" in evidence and len(set(evidence)) == len(evidence),
            "wrong Scout allocation identity")
    reasons = ["legal_allocation_group"]
    if scope["already_allocated_model_ids"]:
        reasons.insert(0, "already_allocated_group_priority")
    if injured:
        reasons.append("wounded_group_priority")
    expected = dict(target_unit_instance_id=SCOUT[defender], group_id=group_id, model_ids=models, role="non_character",
                    wounds=2, save=3, invulnerable_save=None, wounded=bool(injured), wounded_model_ids=injured,
                    already_allocated_model_ids=scope["already_allocated_model_ids"], bodyguard_model_ids=[],
                    character_model_ids=[], role_evidence=evidence, legality_reasons=reasons)
    detail = dict(allocation_group=expected, allocation_order_group_ids=[group_id], allocation_groups=[expected],
                  allocation_context=scope, attack_context_ids=contexts, forced=True, grouped_save_before_allocation=True)
    require(digest(step) == digest(dict(step="allocate", sequence_id=sequence, attack_context_id=source + ":grouped",
                                       pool_index=pool, attack_index=0, payload=detail)), "wrong Scout save allocation")

    # Core rolls the whole batch before offering its first die. The named
    # model represents this group. No damage recipient has been chosen.
    saves = [scout_roll(take, unique, defender, "attack_sequence.save.armour",
                        f"armour save for {models[0]} from {context}") for context in contexts]
    facts = [(i, event["payload"]["total"]) for i, event in zip(attacks, saves, strict=True)]
    if not keep_saves:
        asked, _, _, _ = scout_die_offer(take, unique, turn, saves[0], catalog_id, authorities, actor=B)
        require("hit_view" in row, "expected B's unanswered armour opportunity")
        hit_checks().armour.check_interaction(row["hit_view"]["pending_decision"], actor=B)
        return asked, facts, None, None
    # Both anchors precede the first answer. The second window starts at
    # the first decline, with no intervening save result or new die.
    states = {}
    for index, event in zip(attacks, saves, strict=True):
        asked, _, scope, states[index] = scout_die_offer(take, unique, turn, event, catalog_id, authorities,
                                                         actor=defender)
        decline_scout_die(take, unique, asked, scope)
    return None, facts, detail, states


def scout_hits(take, unique, issued, result, dice, row, *, keep, resume=None):
    shot, = result["payload"]["gathered_group"]["contributions"]
    sequence = issued["payload"]["sequence_id"]
    attacker = issued["actor_id"]
    turn = dict(game_id=issued["payload"]["game_id"], battle_round=1, phase="shooting", active_player_id=attacker)
    effects, wounds, hit_rolls = [], [], {}
    catalog_id, authorities = row.get("catalog_id"), row.get("authorities", set())
    for index, event in enumerate(dice, 1):
        if resume is not None and index == 1:
            # The previous page already verified the two dice and this offer.
            request, scope, state = resume
        else:
            request, catalog_id, scope, state = scout_die_offer(take, unique, turn, event, catalog_id, authorities,
                                                                actor=attacker)
        effect, hit_rolls[index] = kept_scout_die(take, unique, request, scope, state, shot, sequence, index, "hit")
        effects.append(effect)

    # Gather every wound die before the first wound choice. A lone second
    # success still belongs to attack-002. A miss never supplies a wound die.
    for index, (successful, _, _) in enumerate(effects, 1):
        if successful:
            attack = f"{sequence}:pool-{shot['pool_index'] + 1:03d}:attack-{index:03d}"
            event = scout_roll(take, unique, attacker, "attack_sequence.wound",
                               f"Wound roll for {shot['weapon_profile_id']} attack {attack}")
            wounds.append((index, event))
    outcomes = dict(effects=effects, wounds=[(index, event["payload"]["total"]) for index, event in wounds])
    if keep in ("wound", "save", "loop"):
        results, attacks = [], {}
        for index, event in wounds:
            request, _, scope, state = scout_die_offer(take, unique, turn, event, catalog_id, authorities, actor=attacker)
            resolved, roll = kept_scout_die(take, unique, request, scope, state, shot, sequence, index, "wound")
            results.append(resolved)
            if resolved[0]:
                attacks[index] = dict(hit_roll=hit_rolls[index], wound_roll=roll)
        outcomes.update(wound_effects=results, saves=[])
        following = None
        if keep == "save":
            outcomes["allocation_attack"] = None
        if keep == "loop":
            row.update(catalog_id=catalog_id, authorities=authorities)
            outcomes["allocations"] = []
        if attacks:
            following, outcomes["saves"], detail, states = scout_save_batch(
                take, unique, turn, row, result, attacks, catalog_id, authorities, keep_saves=keep != "wound")
            if keep == "save":
                following, outcomes["allocation_attack"] = scout_allocation(take, result, detail, attacks, states)
                row["batch"] = detail, attacks, states
            elif keep == "loop":
                outcomes["allocations"] = scout_damage_batch(take, unique, turn, row, result, detail, attacks, states)
        if resume is not None and len(issued["options"]) == 1:
            # Both players resume the automatic final rifle. Only A has
            # another unit to select after the sequence completes.
            scout_rifle_completed(take, turn, issued, shot)
            completion = dict(sequence_id=sequence, attacker_player_id=attacker,
                              attacking_unit_instance_id=SCOUT[attacker])
            require(digest(take("attack_sequence_completed")) == digest(completion), "wrong Scout sequence completion")
            scout_pending_departure(take, unique, turn, row)
            if attacker == A:
                following = take("decision_requested")
        elif following is None:
            automatic = keep == "loop" and len(issued["options"]) == 2
            following = remaining_scout_groups(take, turn, issued, result, shot, automatic=automatic)
            if keep == "loop" and (not automatic or following["decision_type"] == REPLACE_TARGET):
                scout_pending_departure(take, unique, turn, row)
    elif wounds:
        following, _, _, _ = scout_die_offer(take, unique, turn, wounds[0][1], catalog_id, authorities)
        require("hit_view" in row, "expected an unanswered wound opportunity")
        hit_checks().armour.check_interaction(row["hit_view"]["pending_decision"])
    else:
        following = remaining_scout_groups(take, turn, issued, result, shot)
    return following, outcomes


def verify_pair_scout_type(saved, mode):
    require(mode in PAIR_SCOUT_TYPE_STOPS, "wrong Scout Shooting mode")
    verify_pair_shooting(saved, PAIR_SCOUT_TYPE_STOPS[mode], declare=False)


def verify_pair_declare(saved, mode):
    require(mode in PAIR_DECLARE_STOPS, "wrong Scout declaration mode")
    verify_pair_shooting(saved, PAIR_DECLARE_STOPS[mode], declare=True)


def verify_pair_scout_subset(saved, mode):
    require(mode in PAIR_SCOUT_SUBSET_STOPS, "wrong Scout subset mode")
    route, subset = PAIR_SCOUT_SUBSET_STOPS[mode]
    verify_pair_shooting(saved, route, declare=True, subset=subset)


def verify_pair_scout_resolve(saved, mode):
    require(mode in PAIR_SCOUT_RESOLVE_STOPS, "wrong Scout resolution mode")
    (route, subset), position = PAIR_SCOUT_RESOLVE_STOPS[mode]
    return verify_scout_rifles(saved, route, position, automatic=True, complete=True, opening_subset=subset)


def verify_pair_scout_one(saved, mode):
    require(mode in PAIR_SCOUT_ONE_STOPS, "wrong single Scout rifle mode")
    route, position = PAIR_SCOUT_ONE_STOPS[mode]
    return verify_scout_rifles(saved, route, position, automatic=True, complete=True, opening_subset=(position,))


def verify_pair_scout_partial_end(saved, mode):
    require(mode in PAIR_SCOUT_PARTIAL_END_STOPS, "wrong partial Scout End Shooting mode")
    route, position, subset = PAIR_SCOUT_PARTIAL_END_STOPS[mode]
    return verify_scout_rifles(saved, route, position, automatic=True, complete=True, opening_subset=subset, finish="end")


def verify_pair_hold_fire(saved, mode):
    require(mode in PAIR_HOLD_FIRE_STOPS, "wrong Scout Hold fire mode")
    verify_pair_shooting(saved, PAIR_HOLD_FIRE_STOPS[mode], declare=True, hold_fire=True)


def verify_pair_group(saved, mode):
    require(mode in PAIR_GROUP_STOPS, "wrong Scout group mode")
    route, position = PAIR_GROUP_STOPS[mode]
    verify_pair_shooting(saved, route, declare=True, group_position=position)


def verify_pair_hits(saved, mode):
    require(mode in PAIR_HIT_STOPS, "wrong Scout hit mode")
    route, position = PAIR_HIT_STOPS[mode]
    return verify_pair_shooting(saved, route, declare=True, group_position=position, keep="hit")


def verify_pair_wounds(saved, mode):
    require(mode in PAIR_WOUND_STOPS, "wrong Scout wound mode")
    route, position = PAIR_WOUND_STOPS[mode]
    return verify_pair_shooting(saved, route, declare=True, group_position=position, keep="wound")


def verify_pair_saves(saved, mode):
    require(mode in PAIR_SAVE_STOPS, "wrong Scout save mode")
    route, position = PAIR_SAVE_STOPS[mode]
    return verify_pair_shooting(saved, route, declare=True, group_position=position, keep="save")


def verify_pair_shooting(saved, route, *, declare, hold_fire=False, subset=None, group_position=None, keep=None,
                         checkpoints=None):
    first, order, _ = route
    session, baseline = validate_receipt(saved, fixed=True, draw=False, pair=True, in_range=declare,
                                         coherency=first == PAIR_COHERENCY)
    game = session.removeprefix("session-")
    turn = dict(game_id=game, active_player_id=A, battle_round=1)
    stop = GROUP if declare and not hold_fire else SHOOTING
    single = subset is not None and len(subset) == 1
    if single:
        require(declare and not hold_fire and group_position is None and keep is None and checkpoints is not None,
                "expected automatic Scout rifle resolution")
        stop = HIT_OFFER
    elif group_position is not None:
        stop = {None: HIT_OFFER, "hit": AFTER_SCOUT_HITS, "wound": AFTER_SCOUT_HITS, "save": AFTER_SCOUT_SAVES}[keep]
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, groups = pair_end_snapshot(session, old, turn, stop, first, scouts_complete=stop == SHOOTING,
                                        keep_wounds=keep == "wound",
                                        allocating=hold_fire or subset is not None or checkpoints is not None)
        lengths = range(1, min(128, *row["limits"].values()) + 1)
        seen = set()
        stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
        opening = setup_history(take, unique, game, old, row, groups, 4, fixed=True, full_round=True)
        request, selected, row["catalog"] = movement_history(
            take, unique, game, groups, opening, 2 * len(order), normal_first_group=first, decline=True)
        require(selected == order, "wrong Fixed pair Movement order")
        rifles = shot = None
        if declare:
            source, _ = scout_type(take, unique, game, request)
            following, rifles = scout_declaration(take, unique, source, row, groups, hold_fire=hold_fire, subset=subset)
            if single:
                # No manual group or prior hit offer. Bind the catalog and
                # both dice here, before asking the tester to keep either.
                player = row["opening"] = dict(catalog_id=None, authorities=set())
                following, shot = automatic_scout_group(take, unique, turn, following, player, row["hit_view"])
                player["last_rifle"] = shot
            elif group_position is not None:
                row["defenders"] = dict.fromkeys(groups[SCOUT[B]], 2)
                following, shot = scout_group(take, unique, following, row, group_position, keep=keep)
        else:
            following = scout_shooting(take, unique, game, request)
        if checkpoints is not None:
            # finite_answer will consume this alias when the next page arrives.
            require(following["request_id"] not in seen, "repeated viewer alias")
            checkpoints[viewer] = row, seen
        else:
            unique(following["request_id"], "request")
        require(digest(following) == digest(row["request"]) and next(stream, None) is None,
                "wrong or answered decision after armour dice" if keep == "save" else
                "wrong or answered decision after wound dice" if keep == "wound" else
                "wrong or answered decision after both hits" if keep == "hit" else "wrong or answered Scout hit offer" if shot else
                "wrong or answered weapon groups" if stop == GROUP else "wrong or answered Deep Strike Shooting offer")
        memberships = row["turn"][0]["rules_unit_memberships"]
        observed[viewer] = dict(memberships=stationary_rows(memberships, groups, changed=None),
                                cp=row["cp"], rifles=rifles, shot=shot)
    require(matches(observed[A], observed[B]), "players disagree on turn-start positions, points, rifles or dice")
    if keep:
        return observed[A]["shot"]


def scout_removal(take, turn, shot, step, model, pose, damage_id):
    event_id, removed = take("model_destroyed", with_id=True)
    attacker = turn["active_player_id"]
    defender = B if attacker == A else A
    point = {axis: pose["position"][axis + "_inches"] for axis in "xyz"}
    placement = dict(army_id=fresh.ARMY[defender], player_id=defender, unit_instance_id=SCOUT[defender],
                     model_instance_id=model,
                     pose=dict(position=point, facing=dict(degrees=pose["facing_degrees"])))
    record = dict(model_instance_id=model, removal_kind="destroyed", source_phase="shooting", source_step="damage",
                  source_rule_id="core_rules_damage_allocation", source_event_id=damage_id, destination_id=None)
    expected = dict(turn, destroying_player_id=attacker, attacking_unit_instance_id=SCOUT[attacker],
                    source_rules_unit_instance_id=SCOUT[attacker], source_model_instance_id=shot["attacker_model_instance_id"],
                    attacking_model_instance_id=shot["attacker_model_instance_id"], sequence_id=step["sequence_id"],
                    attack_context_id=step["attack_context_id"], damage_kind="normal", damage_event_id=damage_id,
                    target_unit_instance_id=SCOUT[defender], rules_unit_instance_id=SCOUT[defender], model_instance_id=model,
                    destroyed_model_rules_triggered=True, destroyed_model_placement=placement, removal_record=record,
                    transition_batch=dict(placements=[], removals=[record], displacements=[]))
    origin = removed["destruction_provenance"]
    require(fields(removed, expected) and fields(origin, dict(destruction_source_kind="attack", attack_kind="ranged",
            attack_context_id=step["attack_context_id"])) and origin["source_weapon_profile"]["profile_id"]
            == shot["weapon_profile_id"], "wrong Scout removal, placement or damage event")
    return event_id, removed


def core_payload_hash(payload):
    # Core's public cleanup and departure evidence uses compact canonical JSON.
    return hashlib.sha256(json.dumps(payload, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()).hexdigest()


def scout_departure(take, unique, turn, model, *, wiped=False, cleanup=None):
    # Core records a Primary departure even when the unit still has models.
    # Its source and occurrence embed event identities, redacted per viewer.
    receipt = take("primary_battlefield_departure_recorded")
    edge = receipt["primary_battlefield_departure_state"]
    key = edge["departure_id"]
    defender = B if turn["active_player_id"] == A else A
    unit = SCOUT[defender]
    if cleanup is None:
        unique(edge["occurrence_id"], "derived")
        unique(edge["source_id"], "derived")
    else:
        # The cleanup source is public. It contains no ordinal event reference.
        source = f"{cleanup}:{unit}"
        identity = dict(turn, rules_unit_instance_id=unit, affected_component_unit_instance_ids=[unit],
                        departed_component_unit_instance_ids=[], removed_model_instance_ids=[model],
                        removal_kind="destroyed", occurrence_id=source, source_id=source)
        require(edge["source_id"] == edge["occurrence_id"] == source
                and key == "primary-battlefield-departure:" + core_payload_hash(identity),
                "wrong Scout cleanup departure source")
    expected = dict(turn, departure_id=key, occurrence_id=edge["occurrence_id"], source_id=edge["source_id"],
                    owner_player_id=defender, rules_unit_instance_id=unit, component_unit_instance_ids=[unit],
                    affected_component_unit_instance_ids=[unit], departed_component_unit_instance_ids=[unit] if wiped else [],
                    removed_model_instance_ids=[model], removal_kind="destroyed")
    require(re.fullmatch("primary-battlefield-departure:" + fresh.SHA, key)
            and digest(receipt) == digest(dict(turn, primary_battlefield_departure_state=expected)),
            "wrong Scout departure or casualty")
    return edge


def scout_save_result(take, turn, shot, step, group, state, model, pose, left):
    save = take("attack_sequence_step")
    require(save.get("step") == "save", "missing Scout save result")
    detail = save["payload"]
    passed, option, rule = detail["successful"], detail["option"], detail["resolution_rule"]
    final = detail["final_roll"]
    # Use the resolved public throw, including any cover effect. The die
    # named in the offer is unmodified and does not supply a success flag.
    throw = dict(save_kind="armour", target_number=group["save"], roll_state=state,
                 unmodified_roll=state["current_total"], final_roll=final, successful=passed,
                 resolution_rule=rule, option=option)
    profile = shot["weapon_profile_id"]
    body = dict(throw, weapon_profile_id=profile, allocated_model_id=model, allocation_group_id=group["group_id"],
                save_options=[option])
    require(type(passed) is bool and type(final) is int and 1 <= final <= 6 and isinstance(option, dict)
            and set(option) == {"save_kind", "characteristic_target_number", "target_number", "armor_penetration",
                                "cover_applied", "cover_result", "source_rule_ids"}
            and type(option["cover_applied"]) is bool and type(option["target_number"]) is int
            and fields(option, dict(save_kind="armour", characteristic_target_number=group["save"], armor_penetration=-1,
                                    target_number=3 if option["cover_applied"] else 4))
            and rule in (("armour_save",) if passed else ("failed", "unmodified_1"))
            and (rule == "unmodified_1") == (state["current_total"] == 1)
            and digest(save) == digest(dict(step, step="save", payload=body)), "wrong Scout save, model or die")
    if turn["active_player_id"] == B:
        # The original targeting witness does not decide cover for this
        # model. Require Core's own evidence when it reports a bonus.
        cover, sources = option["cover_result"], option["source_rule_ids"]
        require(isinstance(sources, list) and all(isinstance(s, str) and s.strip() for s in sources)
                and (cover is None or isinstance(cover, dict) and type(cover.get("has_benefit")) is bool)
                and (not option["cover_applied"] or cover is not None and cover["has_benefit"]
                     and cover.get("cover_effect") == "save_bonus" and "benefit_of_cover" in sources),
                "wrong return armour evidence")
    damage_id, damage = take("attack_sequence_step", with_id=True)
    application = mitigation = None
    if not passed:
        application = dict(target_unit_instance_id=group["target_unit_instance_id"], model_instance_id=model,
                           damage_kind="normal",
                           requested_damage=1, wounds_lost=1, excess_damage_lost=0, starting_wounds_remaining=left,
                           final_wounds_remaining=left - 1, destroyed=left == 1)
        mitigation = dict(requested_wounds=1, ignored_wounds=0, remaining_wounds=1, rolls=[], source=None)
        left -= 1
    effect = dict(weapon_profile_id=profile, saving_throw=throw, damage_application=application, feel_no_pain=mitigation)
    require(digest(damage) == digest(dict(step, step="damage", payload=effect)), "unmatched Scout damage")
    removal = None if left else scout_removal(take, turn, shot, step, model, pose, damage_id)
    outcome = step["attack_index"] + 1, passed, rule, final, option["target_number"], option["cover_applied"]
    return left, outcome, removal


def scout_unit_destroyed(take, turn, row, removal, source):
    attacker = turn["active_player_id"]
    defender = B if attacker == A else A
    event_id, removed = removal
    receipt = take("primary_unit_destruction_recorded")
    key = receipt["primary_unit_destruction_state"]["destruction_id"]
    membership, = [unit for unit in row["turn_start"]["rules_unit_memberships"]
                   if unit["rules_unit_instance_id"] == SCOUT[defender]]
    component, = membership["component_memberships"]
    markers = [witness["objective_marker_id"] for witness in component["objective_marker_witnesses"]]
    attribution = {k: removed[k] for k in ("destroying_player_id", "source_rules_unit_instance_id",
                   "source_model_instance_id", "attacking_unit_instance_id", "attacking_model_instance_id",
                   "destruction_provenance")}
    witness = removed["source_rules_unit_objective_proximity_witness"]
    expected = dict(turn, destruction_id=key, destroying_player_id=attacker, destroyed_player_id=defender,
                    source_id=source, destroyed_unit_instance_id=SCOUT[defender],
                    source_model_destroyed_event_id=event_id,
                    destruction_attribution=attribution, source_battlefield_departure_ids=sorted(row["departures"].values()),
                    source_rules_unit_objective_proximity_witness=witness, unattributed_cause=None, source_mutation_id=None,
                    started_turn_terrain_feature_ids=component["logical_terrain_area_ids"],
                    started_turn_objective_marker_ids=markers)
    require(re.fullmatch("primary-unit-destruction:" + fresh.SHA, key)
            and row["defenders"].keys() == row["departures"].keys()
            and fields(witness, dict(rules_unit_instance_id=SCOUT[attacker],
                                     component_unit_instance_ids=[SCOUT[attacker]]))
            and digest(receipt) == digest(dict(turn, source_model_destroyed_event_id=event_id,
                                                primary_unit_destruction_state=expected)),
            "wrong Scout unit destruction evidence")


def scout_pending_departure(take, unique, turn, row):
    if "casualty" in row:
        removal = row.pop("casualty")
        model = removal[1]["model_instance_id"]
        wiped = not any(row["defenders"].values())
        edge = scout_departure(take, unique, turn, model, wiped=wiped)
        departures = row.setdefault("departures", {})
        require(model not in departures and edge["departure_id"] not in departures.values(),
                "repeated Scout departure")
        departures[model] = edge["departure_id"]
        if wiped:
            scout_unit_destroyed(take, turn, row, removal, edge["source_id"])


def coherency_allocation(request, row, resolved):
    # Check only the path played by B. A's display order can differ.
    preferred, last = row["allocation_order"]
    used = {item["model"] for item in resolved if item["chosen"]} if row["distinct_allocations"] else set()
    fresh_options = [option["option_id"] for option in request["options"] if option["option_id"] not in used]
    require(fresh_options, "missing fresh allocation option")
    if preferred in fresh_options:
        return preferred
    return next((model for model in fresh_options if model != last), last)


def scout_damage_batch(take, unique, turn, row, result, detail, attacks, states):
    shot, = result["payload"]["gathered_group"]["contributions"]
    sequence, pool = result["payload"]["sequence_id"], shot["pool_index"]
    position = row["position"]
    defender = B if turn["active_player_id"] == A else A
    resolved = []
    for index in sorted(states, key=lambda i: (states[i]["current_total"], i)):
        context = scout_damage_context(row, defender)
        legal = context["wounded_model_ids"] or context["alive_model_ids"]
        require(legal and len(context["wounded_model_ids"]) <= 1, "ambiguous Scout allocation")
        if len(legal) == 1:
            model, = legal
        else:
            # The first explicit choice may follow an automatic casualty.
            # Retain the original batch and recheck the live choice separately.
            request, _ = scout_allocation(take, result, dict(detail, allocation_context=context),
                                           attacks, {index: states[index]})
            scout_pending_departure(take, unique, turn, row)
            required = request["options"][position]["option_id"] if row["viewer"] == defender else None
            if required is not None and "allocation_order" in row:
                required = coherency_allocation(request, row, resolved)
            model = finite_answer(take, unique, request, required=required)["selected_option_id"]
            position = -1 if position == 0 else 0
        step = dict(sequence_id=sequence, pool_index=pool, attack_index=index - 1,
                    attack_context_id=f"{sequence}:pool-{pool + 1:03d}:attack-{index:03d}")
        left, outcome, removal = scout_save_result(take, turn, shot, step, detail["allocation_group"], states[index],
                                                   model, row["poses"][model], row["defenders"][model])
        row["defenders"][model] = left
        row["allocated"] = True
        resolved.append(dict(model=model, chosen=len(legal) > 1, outcome=outcome, remaining=left))
        if not left:
            # An allocation answer returns to the lifecycle before the next
            # rifle. A wholly automatic loss during the save decline reaches
            # the next request first, then the lifecycle records the departure.
            row["casualty"] = removal
            if any(item["chosen"] for item in resolved):
                scout_pending_departure(take, unique, turn, row)
    return resolved


def scout_allocation_history(take, unique, turn, old, position):
    requested = old["request"]
    required = requested["options"][position]["option_id"] if old["viewer"] == B else None
    model = finite_answer(take, unique, requested, required=required)["selected_option_id"]
    issued, result = old["rifle"]
    shot, = result["payload"]["gathered_group"]["contributions"]
    detail, attacks, states = old["batch"]
    group = detail["allocation_group"]
    sequence, pool = result["payload"]["sequence_id"], shot["pool_index"]
    resolved, left = [], old["wounds"][model]
    for index in sorted(states, key=lambda i: (states[i]["current_total"], i)):
        if resolved and left == 2:
            # The group is the original batch. Only the live allocation
            # context gains the full set of previously allocated members.
            context = dict(detail["allocation_context"], already_allocated_model_ids=group["model_ids"])
            following, pending = scout_allocation(take, result, dict(detail, allocation_context=context),
                                                  attacks, {index: states[index]})
            break
        # After a failed save Core resolves the next die on the wounded
        # model without a second player choice, even when that die succeeds.
        step = dict(sequence_id=sequence, pool_index=pool, attack_index=index - 1,
                    attack_context_id=f"{sequence}:pool-{pool + 1:03d}:attack-{index:03d}")
        left, outcome, _ = scout_save_result(take, turn, shot, step, group, states[index], model, old["poses"][model], left)
        if not left:
            scout_departure(take, unique, turn, model)
        resolved.append(outcome)
    else:
        following = remaining_scout_groups(take, turn, issued, result, shot)
        pending = None
    return following, dict(model=model, remaining=left, resolved=resolved, pending_attack=pending)


def scout_allocation_checkpoint(saved, route, position, checkpoints, *, second=False):
    label = "first" if position == 0 else "last"
    if second:
        print(f"Both views confirm a passed save and a second choice. As B choose the {label} displayed Scout "
              "on this new offer once. Press Enter with A's four remaining groups unanswered.", flush=True)
    else:
        print(f"Both views checked. As B choose the {label} displayed Scout once. "
              "Press Enter at the next unanswered model or weapon group choice.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    session = saved["session_id"]
    turn = dict(game_id=session.removeprefix("session-"), active_player_id=A, battle_round=1)
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        stop = GROUP if second else AFTER_SCOUT_SAVES
        row, _ = pair_end_snapshot(session, old, turn, stop, route[0], allocating=True)
        previous = [saved["baseline"][viewer]]
        if second:
            previous.append(old["prefix"])
        require(all(row[k] != prior[k] for prior in previous for k in ("cursor", "projection"))
                and row["limits"] == old["limits"], "repeated or changed player checkpoint")
        # One recorded choice, one or two save/damage pairs, optional
        # removal with departure, rifle completion and one fresh request.
        lengths = (5,) if second else (4, 5, 7, 9)
        stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
        following, outcome = scout_allocation_history(take, unique, dict(turn, phase="shooting"), old, position)
        require(digest(following) == digest(row["request"]) and next(stream, None) is None,
                "wrong or answered decision after Scout allocation")
        pending = outcome["pending_attack"]
        if pending is None:
            unique(following["request_id"], "request")
        else:
            # The next finite_answer consumes this viewer's fresh alias.
            # Carry only the outstanding die from the original armour batch.
            require(not second and following["request_id"] not in seen, "missing or repeated viewer alias")
            detail, attacks, states = old["batch"]
            row["batch"] = detail, attacks, {pending: states[pending]}
            row["rifle"] = old["rifle"]
            row["prefix"] = {k: old[k] for k in ("cursor", "projection")}
            checkpoints[viewer] = row, seen
        wounds = old["wounds"].copy()
        wounds[outcome["model"]] = outcome["remaining"]
        require(wounds == row["wounds"], "Scout wounds disagree with damage")
        observed[viewer] = outcome
    require(observed[A] == observed[B], "players disagree on Scout allocation or damage")
    return observed[A]


def verify_pair_allocate(saved, mode):
    require(mode in PAIR_ALLOCATE_STOPS, "wrong Scout allocation mode")
    return verify_scout_allocations(saved, *PAIR_ALLOCATE_STOPS[mode], complete=False)


def verify_pair_second_allocate(saved, mode):
    require(mode in PAIR_SCOUT_SECOND_STOPS, "wrong second Scout allocation mode")
    return verify_scout_allocations(saved, *PAIR_SCOUT_SECOND_STOPS[mode], complete=True)


def verify_scout_allocations(saved, route, position, *, complete):
    # At 126 visible events the original cursor can expire on the very
    # next choice. Validate both prefixes now and retain only their bindings.
    checkpoints = {}
    shot = verify_pair_shooting(saved, route, declare=True, group_position=position, keep="save",
                                checkpoints=checkpoints)
    if not shot["saves"]:
        return dict(shot, model=None, remaining=None, resolved=[], pending_attack=None)
    first = scout_allocation_checkpoint(saved, route, position, checkpoints)
    if not complete or first["pending_attack"] is None:
        return dict(shot, **first)
    opposite = -1 if position == 0 else 0
    second = scout_allocation_checkpoint(saved, route, opposite, checkpoints, second=True)
    return dict(shot, model=first["model"], remaining=first["remaining"], second_model=second["model"],
                second_remaining=second["remaining"], resolved=first["resolved"] + second["resolved"], pending_attack=None)


def verify_pair_scout_loop(saved, mode):
    require(mode in PAIR_SCOUT_LOOP_STOPS, "wrong Scout loop mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_LOOP_STOPS[mode], automatic=False)


def verify_pair_scout_auto(saved, mode):
    require(mode in PAIR_SCOUT_AUTO_STOPS, "wrong Scout automatic selection mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_AUTO_STOPS[mode], automatic=True)


def verify_pair_scout_last(saved, mode):
    require(mode in PAIR_SCOUT_LAST_STOPS, "wrong last Scout rifle mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_LAST_STOPS[mode], automatic=True, complete=True)


def verify_pair_scout_end(saved, mode):
    require(mode in PAIR_SCOUT_END_STOPS, "wrong Scout End Shooting mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_END_STOPS[mode], automatic=True, complete=True, finish="end")


def verify_pair_scout_coherency(saved, mode):
    require(mode in PAIR_SCOUT_COHERENCY_STOPS, "wrong Scout coherency mode")
    (_, order, label), position = PAIR_SCOUT_COHERENCY_STOPS[mode]
    return verify_scout_rifles(saved, (PAIR_COHERENCY, order, label), position,
                               automatic=True, complete=True, finish="coherency")


def verify_pair_scout_repeat(saved, mode):
    require(mode in PAIR_SCOUT_REPEAT_STOPS, "wrong repeated Scout coherency mode")
    (_, order, label), position = PAIR_SCOUT_REPEAT_STOPS[mode]
    return verify_scout_rifles(saved, (PAIR_COHERENCY, order, label), position,
                               automatic=True, complete=True, finish="repeat")


def verify_pair_scout_bravery(saved, mode):
    require(mode in PAIR_SCOUT_BRAVERY_STOPS, "wrong Scout Insane Bravery mode")
    (_, order, label), position = PAIR_SCOUT_BRAVERY_STOPS[mode]
    return verify_scout_rifles(saved, (PAIR_COHERENCY, order, label), position,
                               automatic=True, complete=True, finish="bravery")


def verify_pair_scout_recovery(saved, mode):
    require(mode in PAIR_SCOUT_RECOVERY_STOPS, "wrong Scout recovery mode")
    (_, order, label), position = PAIR_SCOUT_RECOVERY_STOPS[mode]
    return verify_scout_rifles(saved, (PAIR_COHERENCY, order, label), position,
                               automatic=True, complete=True, finish="recovery")


def verify_pair_scout_deep(saved, mode):
    require(mode in PAIR_SCOUT_DEEP_STOPS, "wrong Scout Deep Strike mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_DEEP_STOPS[mode], automatic=True, complete=True, finish="deep")


def verify_pair_b_hold(saved, mode):
    require(mode in PAIR_B_HOLD_STOPS, "wrong B Scout hold mode")
    return verify_scout_rifles(saved, *PAIR_B_HOLD_STOPS[mode], automatic=True, complete=True, finish="b_hold")


def verify_pair_a_overwatch(saved, mode):
    require(mode in PAIR_A_OVERWATCH_STOPS, "wrong A Fire Overwatch mode")
    return verify_scout_rifles(saved, *PAIR_A_OVERWATCH_STOPS[mode], automatic=True, complete=True,
                               finish="a_overwatch")


def verify_pair_return(saved, mode):
    require(mode in PAIR_RETURN_STOPS, "wrong B return Shooting mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_STOPS[mode], automatic=True, complete=True, finish="return")


def verify_pair_return_declare(saved, mode):
    require(mode in PAIR_RETURN_DECLARE_STOPS, "wrong return declaration mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_DECLARE_STOPS[mode], automatic=True, complete=True,
                               finish="return_declare")


def verify_pair_return_group(saved, mode):
    require(mode in PAIR_RETURN_GROUP_STOPS, "wrong return group mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_GROUP_STOPS[mode], automatic=True, complete=True,
                               finish="return_group")


def verify_pair_return_rifle(saved, mode):
    require(mode in PAIR_RETURN_RIFLE_STOPS, "wrong return rifle mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_RIFLE_STOPS[mode], automatic=True, complete=True,
                               finish="return_rifle")


def verify_pair_return_volley(saved, mode):
    require(mode in PAIR_RETURN_VOLLEY_STOPS, "wrong return volley mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_VOLLEY_STOPS[mode], automatic=True, complete=True,
                               finish="return_volley")


def verify_pair_return_subset(saved, mode):
    require(mode in PAIR_RETURN_SUBSET_STOPS, "wrong return subset mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_SUBSET_STOPS[mode], automatic=True, complete=True,
                               finish="return_volley", return_subset=True)


def verify_pair_return_one(saved, mode):
    require(mode in PAIR_RETURN_ONE_STOPS, "wrong single return rifle mode")
    shots, stop = verify_scout_rifles(saved, *PAIR_RETURN_ONE_STOPS[mode], automatic=True, complete=True,
                                      finish="return_one")
    require(stop["kind"] == UNIT and stop["actor"] == stop["owner"] == A and stop["battle_round"] == 2
            and stop["phase"] == "movement" and len(stop["volley"]) == 1,
            "P5-RETURN-ONE495 incomplete. Leave the unexpected request unanswered.")
    return shots, stop


def verify_pair_return_hold(saved, mode):
    require(mode in PAIR_RETURN_HOLD_STOPS, "wrong return Hold fire mode")
    return verify_scout_rifles(saved, *PAIR_RETURN_HOLD_STOPS[mode], automatic=True, complete=True,
                               finish="return_hold")


def verify_pair_two_squads(saved, mode):
    require(mode in PAIR_TWO_SQUADS_STOPS, "wrong two-squad mode")
    return verify_scout_rifles(saved, *PAIR_TWO_SQUADS_STOPS[mode], automatic=True, complete=True,
                               finish="return_volley", two_squads="turn" if mode == TWO_SQUADS_TURN else "finish")


def verify_pair_b_end(saved, mode):
    require(mode in PAIR_B_END_STOPS, "wrong B End Shooting mode")
    return verify_scout_rifles(saved, *PAIR_B_END_STOPS[mode], automatic=True, complete=True, finish="b_end")


def verify_pair_scout_round_two(saved, mode):
    require(mode in PAIR_SCOUT_ROUND_TWO_STOPS, "wrong Scout round-two mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_ROUND_TWO_STOPS[mode], automatic=True, complete=True,
                               finish="round_two")


def verify_pair_scout_arrival(saved, mode):
    require(mode in PAIR_SCOUT_ARRIVAL_STOPS, "wrong Scout arrival mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_ARRIVAL_STOPS[mode], automatic=True, complete=True,
                               finish="arrival")


def verify_pair_scout_turn(saved, mode):
    require(mode in PAIR_SCOUT_TURN_STOPS, "wrong Scout turn mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_TURN_STOPS[mode], automatic=True, complete=True, finish="turn")


def verify_pair_scout_finish(saved, mode):
    require(mode in PAIR_SCOUT_FINISH_STOPS, "wrong Scout finish mode")
    return verify_scout_rifles(saved, *PAIR_SCOUT_FINISH_STOPS[mode], automatic=True, complete=True,
                               finish="v1" if mode == SCOUT_FINISH_V1 else "finish")


def scout_arrival_retry(route):
    # The two rifle layouts share identical positions. Distinguish the
    # correction run by the verified round-one order after the Scouts moved.
    _, order, _ = route
    return order[1] == DEEP


def rifle_snapshot(session, old, anchors, turn, kind, first):
    complete = kind == SHOOTING and turn["active_player_id"] == A and turn["battle_round"] == 1
    row, groups = pair_end_snapshot(session, old, turn, kind, first, allocating=True, scouts_complete=complete)
    row["catalog"] = old["catalog"]
    anchor = {(key, row[key]) for key in ("cursor", "projection")}
    require(row["limits"] == old["limits"] and anchors.isdisjoint(anchor), "repeated or changed player checkpoint")
    anchors.update(anchor)
    return row, groups


def scout_deep_checkpoint(session, checkpoints, anchors, turn, first):
    print("Both views checked. As A select Deep Strike. Press Enter with Normal Shooting unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, _ = rifle_snapshot(session, old, anchors[viewer], turn, SHOOTING_TYPE, first)
        stream, take, unique = viewer_stream(session, old, row, (4,), seen=seen)
        source, types = shooting_type_request(take, unique, turn["game_id"], old["request"], DEEP)
        # Keep the unanswered type and its source in this viewer's checkpoint.
        # finite_answer consumes the type alias only on the next page.
        require(types["request_id"] not in seen, "repeated viewer alias")
        require(digest(types) == digest(row["request"]) and next(stream, None) is None,
                "wrong or answered Deep Strike Normal Shooting request")
        row["shooting_source"] = source
        checkpoints[viewer] = row, seen


def scout_empty_turn(take, unique, turn, viewer, row, groups):
    # B has no surviving units. Require every automatic boundary, including
    # the empty phase completions. No B decision or skipped unit is allowed.
    done = dict(turn, phase="movement", step="move_units", phase_body_status="move_units_complete",
                unarrived_reserve_count=0)
    require(digest(take("move_units_completed")) == digest(done), "wrong empty Movement")
    end_control(take, unique, turn["game_id"], "movement")
    opened = open_window(take, unique, turn, "end_phase", "movement")
    transition = dict(turn, completed_phase="movement", next_phase="shooting", phase_body_status="move_units_complete")
    require(digest(take("timing_window_resolved")) == digest(opened)
            and digest(take("battle_phase_completed")) == digest(transition), "wrong empty Movement boundary")
    start_window(take, unique, turn, "shooting")
    done = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
    require(digest(take("shooting_phase_completed")) == digest(done), "wrong empty Shooting")
    return shooting_boundaries(take, unique, turn, viewer, row, groups, survivors=[])


def scout_end_history(session, old, row, groups, seen, *, hold):
    lengths = range(1, min(128, *row["limits"].values()) + 1)
    stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
    viewer, survivors, pending = row["viewer"], row["survivors"], row["request"]
    kind = pending["decision_type"]
    game = row["scope"]["game_id"]
    if old["request"]["decision_type"] == SHOOTING_TYPE:
        answer = normal_shooting(take, unique, old["request"])
        no_attacks(take, old["shooting_source"], answer)
        turn = dict(game_id=game, active_player_id=A, battle_round=1)
        done = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
        require(digest(take("shooting_phase_completed")) == digest(done), "wrong automatic Shooting completion")
        following = shooting_boundaries(take, unique, turn, viewer, row, groups, scout_moved=True, survivors=survivors)
    else:
        following = after_shooting(take, unique, game, viewer, old["request"], row, groups,
                                   owner=A, scout_moved=True, survivors=survivors)
    if kind == UNIT:
        command_end(take, unique, following, viewer, full_round=True, defenders=len(survivors))
        if not survivors:
            following = scout_empty_turn(take, unique, following, viewer, row, groups)
            command_end(take, unique, following, viewer, full_round=True)
    continuing = (hold and kind == UNIT and pending["actor_id"] == B
                  or kind == COHERENCY and row["first_group"] == PAIR_COHERENCY)
    return scout_end_stop(stream, take, unique, row, seen, following, continuing=continuing)


def scout_end_stop(stream, take, unique, row, seen, following, *, continuing=False):
    pending = row["request"]
    kind = pending["decision_type"]
    if kind == REACTION:
        proposal = pending["payload"]["proposal_request"]
        unique(proposal["catalog_record"]["record_id"], "record")
        unique(proposal["context"]["timing_window_id"], "window")
    require(following == (None if kind == COHERENCY else row["scope"]), "wrong turn after Shooting")
    if continuing:
        # Consume this alias with the exact selection on the following page.
        require(pending["request_id"] not in seen, "repeated viewer alias")
    else:
        unique(pending["request_id"], "request")
    require(digest(take("decision_requested")) == digest(pending) and next(stream, None) is None,
            "wrong or answered decision after Shooting")
    stop = dict(owner=row["scope"]["active_player_id"], actor=pending["actor_id"], kind=kind, phase=row["phase"],
                battle_round=row["scope"]["battle_round"], cp=row["cp"][0]["command_points"],
                survivors=len(row["survivors"]))
    # Only public fields cross this boundary. Request, catalog and timing
    # aliases were checked independently in the corresponding player stream.
    return dict(stop=stop, positions=[s["rules_unit_memberships"] for s in row["turn"]], cp=row["cp"],
                poses=row["poses"], wounds=row["wounds"], options=pending["options"],
                cleanup=pending["payload"] if kind == COHERENCY else None)


def scout_end_prompt(stop):
    return {COHERENCY: "B's coherency casualty choice in A's Fight phase",
            REACTION: "B's Insane Bravery offer in Command",
            UNIT: "B's first Movement choice" if stop["actor"] == B else
                  "A's first round-two Movement choice"}[stop["kind"]]


def scout_end_checkpoint(session, checkpoints, anchors, first, *, deep, continuation, recovery=False):
    choice = "Normal Shooting for Deep Strike" if deep else "End Shooting, skipping Deep Strike alone"
    print(f"Both views checked. As A choose {choice}. Press Enter with Core's next decision unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, groups = rifle_snapshot(session, old, anchors[viewer], None, AFTER_SCOUT_END, first)
        observed[viewer] = scout_end_history(session, old, row, groups, seen, hold=bool(continuation) or recovery)
        checkpoints[viewer] = row, seen
    route = "Deep Strike Normal Shooting" if deep else "Scout End Shooting"
    require(matches(observed[A], observed[B]), f"players disagree after {route}")
    stop = observed[A]["stop"]
    if continuation and (stop["kind"] != UNIT or stop["actor"] != B):
        raise SystemExit(f"{continuation} incomplete - leave {scout_end_prompt(stop)} unanswered.")
    return stop


def coherency_history(session, old, row, groups, seen, *, required=None, recovery=False):
    lengths = range(1, min(128, *row["limits"].values()) + 1)
    stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
    request = old["request"]
    record = finite_record(take, unique, request, required=required)
    model = record["result"]["selected_option_id"]
    require(model in old["survivors"] and row["wounds"] == {**old["wounds"], model: 0},
            "wrong Scout removed or another model changed")
    context = request["payload"]
    # cleanup_id is the public content-bound identifier, not this viewer's
    # request alias. The decision_record_id must match this viewer's record.
    key = context["cleanup_id"] + ":choice:" + core_payload_hash(context)
    turn = old["scope"]
    phase = dict(turn, phase="fight")
    destroyed = dict(model_instance_id=model, removal_kind="destroyed", source_rule_id="core_rules_unit_coherency_cleanup")
    removal = dict(destroyed, player_id=B, unit_instance_id=SCOUT[B], destroyed_model_rules_triggered=False)
    transition = dict(destroyed, source_phase="fight", source_step="end_turn_cleanup", source_event_id=None,
                      destination_id=None)
    cleanup = dict(phase, cleanup_id=key, completes_boundary=False, removals=[removal],
                   coherency_results=[context["rules_units"][0]["coherency"]],
                   transition_batch=dict(placements=[], removals=[transition], displacements=[]))
    expected = dict(cleanup_id=key, decision_record_id=record["record_id"], cleanup=cleanup)
    require(digest(take("coherency_cleanup_model_removed")) == digest(expected), "wrong Scout cleanup receipt")
    scout_departure(take, unique, phase, model, cleanup=key)
    following = None
    again = row["request"]["decision_type"] == COHERENCY
    if again:
        row["suspended_boundary"] = old["suspended_boundary"]
    else:
        # Finish the original open turn window. No new control check or second
        # removal may precede the scoring commit and B's Command phase.
        control, opened = old["suspended_boundary"]
        if row["viewer"] == A:
            scoring_checkpoint(take, phase, control, cards=FIXED_CARDS[A])
        require(digest(take("timing_window_resolved")) == digest(opened), "wrong suspended turn resolution")
        following = dict(turn, active_player_id=B)
        turn_start_evidence(take, unique, following, row, groups, scout_moved=True, survivors=row["survivors"])
        transition = dict(following, completed_phase="fight", next_phase="command", phase_body_status="fight_phase_complete")
        require(digest(take("battle_phase_completed")) == digest(transition), "wrong transition after Scout casualty")
        start_window(take, unique, following)
        start_window(take, unique, following, "command")
        command_start(take, following, row["cp"])
        if row["request"]["decision_type"] == UNIT:
            command_end(take, unique, following, row["viewer"], full_round=True, defenders=len(row["survivors"]))
    continuing = (again and required is not None
                  or recovery and row["request"]["decision_type"] == UNIT and row["request"]["actor_id"] == B)
    return dict(scout_end_stop(stream, take, unique, row, seen, following, continuing=continuing), removed=model)


def coherency_checkpoint(session, checkpoints, anchors, position, *, repeat=False, recovery=False):
    required = None
    if repeat:
        # Use B's current offer and the original five-model order, even after
        # earlier removals have changed the third position in the offer.
        prior, _ = checkpoints[B]
        third = sorted(prior["wounds"])[2]
        offered = [option["option_id"] for option in prior["request"]["options"]]
        required = next((model for model in offered if model != third), offered[0])
        instruction = "Choose the first offered Scout other than (2.8, 12.2), or the first if necessary."
    else:
        suggestion = "the Scout at (2.8, 12.2)" if position == 0 else "a Scout other than the one at (2.8, 12.2)"
        instruction = f"Prefer {suggestion} if offered."
    print(f"Both views checked. As B choose one issued coherency casualty. {instruction} "
          "Press Enter with the next decision unanswered, even for another casualty.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, groups = rifle_snapshot(session, old, anchors[viewer], None, AFTER_SCOUT_END, PAIR_COHERENCY)
        observed[viewer] = coherency_history(session, old, row, groups, seen, required=required, recovery=recovery)
        checkpoints[viewer] = row, seen
    require(matches(observed[A], observed[B]), "players disagree after the Scout coherency casualty")
    return observed[A]["stop"]


def scout_shock_display(cards, defenders):
    # Core renders Battle-shock on the whole rules unit, including the
    # retained cards of removed models. Normalize only the verified change
    # in these local copies so all other fields must match the previous view.
    ordinary = dict(characteristic="objective_control", label="OC", value_kind="numeric", raw=2, base=2, final=2,
                    display_value="2", applied_modifier_ids=[], redaction=dict(hidden=False, reason=None))
    dash = dict(ordinary, value_kind="replacement_dash", raw=0, base=0, final=0, display_value="-",
                applied_modifier_ids=["battle_shock"])
    shocked = None
    for model in defenders:
        card = cards[model]
        current = card["current_characteristics"]
        if shocked is None:
            shocked = current["OC"] == dash
        target = dict(target_kind="model_characteristic", model_instance_id=model,
                      characteristic="objective_control", characteristic_label="OC")
        modifier = dict(modifier_id="battle_shock", source_kind="engine_resolved_characteristic",
                        source_id="battle_shock", target=target, applies_status="applied", public_label="battle_shock",
                        operation_text="Engine-resolved modifier battle_shock applies to OC.")
        require(digest(card["base_characteristics"]["OC"]) == digest(ordinary)
                and digest(current["OC"]) == digest(dash if shocked else ordinary)
                and digest(card["visible_modifiers"]) == digest([modifier] if shocked else []),
                "wrong Scout Objective Control after Battle-shock")
        card.update(current_characteristics=dict(current, OC=ordinary), visible_modifiers=[])
    return shocked


def scout_battle_shock(take, unique, row):
    turn = row["scope"]
    phase = dict(turn, phase="command")
    unit = SCOUT[B]
    strength = dict(player_id=B, unit_instance_id=unit, starting_model_count=5,
                    current_model_count=len(row["survivors"]), single_model_starting_wounds=None,
                    single_model_wounds_remaining=None,
                    is_below_starting_strength=True, is_at_half_strength=False, is_below_half_strength=True)
    candidate = dict(unit_instance_id=unit, component_unit_instance_ids=[unit], is_battle_shocked=False,
                     eligibility_reasons=["at_or_below_half_strength"], forced_test_applications=[],
                     below_half_strength_context=strength)
    snapshot = dict(phase, battle_shock_phase_start_unit_ids=[], battle_shock_candidate_inventory=[candidate])
    require(digest(take("battle_shock_step_snapshot_created")) == digest(snapshot),
            "wrong Scout Battle-shock inventory")
    tested = take("battle_shock_test_requested")
    key = tested["battle_shock_test_request"]["request_id"]
    unique(key, "request")
    spec = dict(actor_id=unit, roll_type="battle_shock_roll", expression=dict(quantity=2, sides=6, modifier=0),
                reason="Battle-shock test for " + unit, reroll_forbidden_rule_ids=[])
    request = dict(request_id=key, game_id=turn["game_id"], battle_round=1, player_id=B,
                   unit_instance_id=unit, leadership_target=6, reason="command_phase_required",
                   below_half_strength_context=strength, spec=spec)
    scope = dict(phase, source_kind="command_battle_shock")
    require(digest(tested) == digest(dict(scope, battle_shock_test_request=request)), "wrong Scout Battle-shock test")
    die = take("dice_rolled")
    unique(die["roll_id"], "roll")
    faces = die["values"]
    require(isinstance(faces, list) and len(faces) == 2 and all(type(v) is int and 1 <= v <= 6 for v in faces),
            "wrong Scout Battle-shock dice")
    total = sum(faces)
    modifiers = dict(tested, phase_start_battle_shocked_unit_ids=[], battle_shock_modifier_applications=[])
    require(digest(die) == digest(dict(roll_id=die["roll_id"], spec=spec, source="rng", values=faces, total=total))
            and digest(take("battle_shock_modifier_applications_recorded")) == digest(modifiers),
            "wrong Scout Battle-shock roll or modifiers")
    resolved = take("battle_shock_test_resolved")
    result_id = resolved["battle_shock_result"]["result_id"]
    unique(result_id, "result")
    roll = dict(original_result=die, current_values=faces, current_total=total, rerolls=[], result_override=None)
    raw = dict(roll_id=die["roll_id"], roll_type=spec["roll_type"], value=total, component_values=faces,
               result_override=None)
    modified = dict(unmodified=raw, intrinsic_offset=0, modifiers=[], unbounded_value=total,
                    modified_value=total, final_value=total, applied_modifier_ids=[])
    passed = total >= request["leadership_target"]
    shock = dict(result_id=result_id, request=request, roll_state=roll, modified_roll=modified,
                 passed=passed, total=total, leadership_target=request["leadership_target"])
    expected = dict(scope, battle_shock_result=shock, auto_passed=False, cleared_battle_shocked_unit_ids=[],
                    state_update="not_required" if passed else "recorded_battle_shocked")
    done = dict(phase, battle_shock_test_count=1, battle_shock_results=[shock],
                completed_battle_shock_test_request_ids=[key])
    require(digest(resolved) == digest(expected) and row["shocked"] == (not passed)
            and digest(take("battle_shock_step_completed")) == digest(done), "wrong Scout Battle-shock outcome")
    return dict(dice=faces, total=total, passed=passed)


def bravery_history(session, old, row, seen, *, recovery=False):
    # Two decline events, six test events and the ten public events from
    # Command's abilities window through B's unanswered Movement request.
    stream, take, unique = viewer_stream(session, old, row, (18,), seen=seen)
    request = old["request"]
    # scout_end_stop already consumed this viewer's request, catalog and
    # timing aliases. Check the complete original request again on its record.
    record = take("decision_recorded")
    unique(record["record_id"], "record")
    result_id = record["result"]["result_id"]
    unique(result_id, "result")
    answer = dict(request_id=request["request_id"], decision_type=REACTION, result_id=result_id)
    result = dict(answer, actor_id=B, selected_option_id=request["options"][0]["option_id"],
                  payload=dict(submission_kind=DECLINE))
    expected = dict(record_id=record["record_id"], request=request, result=result)
    context = request["payload"]["proposal_request"]["context"]
    require(digest(record) == digest(expected)
            and digest(take("stratagem_window_declined")) == digest(dict(context, **answer)),
            "expected one free decline of the issued Scout Insane Bravery offer")
    shock = scout_battle_shock(take, unique, row)
    turn = old["scope"]
    command_to_movement(take, unique, turn, row["viewer"], full_round=True)
    return dict(scout_end_stop(stream, take, unique, row, seen, turn, continuing=recovery), shock=shock)


def bravery_checkpoint(session, checkpoints, anchors, *, recovery=False):
    print("Both views checked. As B decline Insane Bravery for free. "
          "Press Enter with B's first Movement choice unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, _ = rifle_snapshot(session, old, anchors[viewer], old["scope"], AFTER_SCOUT_BRAVERY, PAIR_COHERENCY)
        observed[viewer] = bravery_history(session, old, row, seen, recovery=recovery)
        checkpoints[viewer] = row, seen
    require(matches(observed[A], observed[B]), "players disagree after declining Insane Bravery")
    return dict(observed[A]["stop"], shock=observed[A]["shock"])


def return_sight(witness, contexts, legal):
    fingerprint = witness.get("context_fingerprint")
    require(isinstance(fingerprint, str) and re.fullmatch(fresh.SHA, fingerprint)
            and fingerprint not in contexts and bool(witness["visible_model_ids"]) == legal
            and all(fields(r["evidence"], dict(model_visible=r["model_visible"],
                    model_fully_visible=r["model_fully_visible"])) for r in witness["model_records"]),
            "inconsistent return sight evidence")
    contexts.add(fingerprint)
    if "rng_compatibility_projection" in witness:
        projection = witness["rng_compatibility_projection"]
        pairs = projection["pairs"]
        require(len(witness) == 11 and len(projection) == 3 and projection["version"] == "unchanged-scalar-los-rng:1"
                and re.fullmatch(fresh.SHA, projection["context_fingerprint"]) and isinstance(pairs, list)
                and [p["target_model_id"] for p in pairs] == witness["target_model_ids"]
                and all(len(p) == 2 and re.fullmatch(fresh.SHA, p["input_fingerprint"]) for p in pairs),
                "wrong return sight projection")
    else:
        require(len(witness) == 10, "wrong return sight fields")


def return_targets(proposal, groups, survivors, *, declare=False):
    # Both placed enemies occur for every copy, even when a row is illegal.
    # Only Core supplies eligibility. Do not derive it from board distances.
    targets = sorted((SCOUT[A], DEEP))
    weapons, rows = proposal["available_weapons"], proposal["target_candidates"]
    require(isinstance(weapons, list) and len(weapons) == len(survivors)
            and {w["model_instance_id"] for w in weapons} == set(survivors)
            and len({w["weapon_instance_id"] for w in weapons}) == len(weapons)
            and isinstance(rows, list) and len(rows) == len(weapons) * len(targets),
            "wrong surviving rifle inventory")
    by_pair = {(c["weapon_instance_id"], c["target_unit_instance_id"]): c for c in rows}
    require(set(by_pair) == {(w["weapon_instance_id"], t) for w in weapons for t in targets},
            "missing, duplicate or foreign return target")
    snap = rifle_checks().snap
    evidence = {}
    contexts = set()
    counts = dict.fromkeys(targets, 0)
    for weapon in weapons:
        model, key, profile = weapon["model_instance_id"], weapon["weapon_instance_id"], weapon["weapon_profile"]
        rifle = dict(weapon_instance_id=key, model_instance_id=model, wargear_id="core-bolt-rifle",
                     weapon_profile_id=snap.RIFLE, weapon_profile=profile)
        expected = dict(profile_id=snap.RIFLE, attack_profile=dict(fixed_attacks=2, dice_expression=None),
                        range_profile=dict(kind="distance", distance_inches=24))
        require(key.strip() and matches(weapon, rifle) and fields(profile, expected), "wrong surviving Scout rifle")
        if declare:
            require(re.fullmatch("weapon-instance:" + fresh.SHA, key) and profile.get("name") == "Core bolt rifle"
                    and re.fullmatch(r"los:[0-9a-f]{16}", proposal["visibility_cache_key"])
                    and digest(profile) == digest(weapons[0]["weapon_profile"]), "inconsistent return rifle profile")
        profiles = [dict(target_unit_instance_id=t, weapon_profile=profile) for t in targets]
        binding = dict(source_request_id=proposal["request_id"], weapon_instance_id=key, target_profiles=profiles)
        for target in targets:
            candidate = by_pair[key, target]
            visible = candidate["target_visible_model_ids"]
            ranged = candidate["target_in_range_model_ids"]
            legal, code = candidate["is_legal"], candidate["violation_code"]
            rules = candidate["targeting_rule_ids"]
            common = dict(attacker_unit_instance_id=SCOUT[B], weapon_profile_id=snap.RIFLE,
                          visibility_cache_key=proposal["visibility_cache_key"], required_weapon_ability_selections=[],
                          weapon_ability_selection_context=binding, hit_roll_modifier=0)
            require(set(candidate) == {*common, "weapon_instance_id", "target_unit_instance_id", "is_legal",
                    "violation_code", "message", "observer_model_id", "target_visible_model_ids",
                    "target_in_range_model_ids", "line_of_sight_witness", "shooting_types", "targeting_rule_ids"}
                    and fields(candidate, common) and type(candidate["hit_roll_modifier"]) is int
                    and type(legal) is bool and isinstance(visible, list) and isinstance(ranged, list)
                    and len(set(ranged)) == len(ranged) and set(ranged) <= set(groups[target]),
                    "wrong return rifle, target evidence or source")
            if legal:
                require(candidate["shooting_types"] == ["normal"] and code is candidate["message"] is None
                        and candidate["observer_model_id"] == model and visible and ranged
                        and rules in ([], ["core-rules:benefit-of-cover"]), "wrong legal return assignment")
                counts[target] += 1
            else:
                require(candidate["shooting_types"] == [] and visible == rules == []
                        and code in ("out_of_range", "not_visible")
                        and isinstance(candidate["message"], str) and candidate["message"].strip()
                        and bool(ranged) == (code != "out_of_range"), "wrong excluded return assignment")
            witness = candidate["line_of_sight_witness"]
            if declare:
                require(digest(candidate["weapon_ability_selection_context"]) == digest(binding),
                        "changed return weapon binding")
            # Only out-of-range exclusions omit the observer and witness.
            # Both the summary and the editor require consistent model evidence.
            if code == "out_of_range":
                require(witness is None and candidate["observer_model_id"] is None, "unexpected return sight evidence")
            else:
                require(isinstance(witness, dict) and candidate["observer_model_id"] == model,
                        "missing return sight evidence or wrong return observer")
                return_sight(witness, contexts, legal)
                # Visibility and range can be witnessed by different models in this unit.
                snap.sight(proposal, model, candidate, groups[target], (len(visible), len(ranged)),
                           visible=legal)
            # Compare by public bearer and target, independent of copy IDs and row order.
            evidence[model, target] = dict(legal=legal, reason=code, visible=sorted(visible),
                                           ranged=sorted(ranged), rules=rules, profile=profile)
            if declare and witness is not None:
                evidence[model, target].update(sight=witness["context_fingerprint"],
                                               seen=sorted(witness["visible_model_ids"]),
                                               full=sorted(witness["fully_visible_model_ids"]))
    require(any(counts.values()), "declaration without a legal Normal assignment")
    return counts, evidence


def return_rifles(proposal):
    # The full matrix has been checked. Compact the eligible Scout pairs in
    # issued weapon order, even when Deep Strike is also legal on the same copy.
    candidates = {(c["weapon_instance_id"], c["target_unit_instance_id"]): c for c in proposal["target_candidates"]}
    rifles = {}
    for weapon in proposal["available_weapons"]:
        key, model = weapon["weapon_instance_id"], weapon["model_instance_id"]
        candidate = candidates[key, SCOUT[A]]
        if not candidate["is_legal"]:
            continue
        shot = dict(weapon_instance_id=key, attacker_model_instance_id=model, wargear_id=weapon["wargear_id"],
                    weapon_profile_id=weapon["weapon_profile_id"], target_unit_instance_id=SCOUT[A],
                    shooting_type="normal", selected_weapon_ability_ids=[], firing_deck_source_unit_instance_id=None,
                    firing_deck_source_model_instance_id=None)
        fields = ("target_visible_model_ids", "target_in_range_model_ids", "hit_roll_modifier", "targeting_rule_ids")
        pool = dict(shot, **{k: candidate[k] for k in fields}, attacks=2, weapon_profile=weapon["weapon_profile"],
                    weapon_selection_context=candidate["weapon_ability_selection_context"])
        rifles[model] = shot, pool
    return rifles


def return_declaration_record(take, unique, old, eligible, order):
    # Compare each viewer's own issued copy and aliases in the public bearer
    # order of B's submission. The declaration request was consumed on page 12.
    request = old["request"]
    proposal = request["payload"]["proposal_request"]
    rifles = old["return_rifles"]
    require(set(rifles) == set(eligible), "different eligible return rifles")
    shots = [rifles[model][0] for model in order]
    record = take("decision_recorded")
    unique(record["record_id"], "record")
    unique(record["result"]["result_id"], "result")
    ids = dict(request_id=request["request_id"], result_id=record["result"]["result_id"])
    keys = ("proposal_kind", "battle_round", "unit_instance_id", "source_decision_request_id",
            "source_decision_result_id", "visibility_cache_key")
    body = dict({k: proposal[k] for k in keys}, proposal_request_id=request["request_id"], player_id=B,
                firing_deck_selection=None, declarations=shots)
    result = dict(ids, selected_option_id=fresh.SUBMIT, actor_id=B, decision_type=DECLARE, payload=body)
    require(digest(record) == digest(dict(record_id=record["record_id"], request=request, result=result)),
            "wrong B declaration, target or issued rifle order")
    return proposal, ids, shots


def return_declaration(take, unique, old, eligible, order, *, one=False):
    proposal, ids, shots = return_declaration_record(take, unique, old, eligible, order)
    pools = [old["return_rifles"][model][1] for model in order]
    unit = dict(ids, active_player_id=B, battle_round=1, phase="shooting", unit_instance_id=SCOUT[B])
    accepted = dict(unit, game_id=proposal["game_id"], phase_body_status="declaration_accepted",
                    proposal_request_id=ids["request_id"], visibility_cache_key=proposal["visibility_cache_key"],
                    ranged_attack_history_record=dict(unit, player_id=B), one_shot_weapon_use_records=[],
                    ineligible_unit_instance_ids=[], attack_pools=pools)
    require(digest(take("shooting_declaration_accepted")) == digest(accepted),
            "wrong B attack history or accepted rifle pools")

    choice = take("decision_requested")
    resolve = rifle_checks().snap.RESOLVE
    sequence = choice["payload"]["sequence_id"]
    context = dict(game_id=proposal["game_id"], battle_round=1, phase="shooting", sequence_id=sequence,
                   attacker_player_id=B, attacking_unit_instance_id=SCOUT[B])
    payload = dict(context, submission_kind=resolve, target_unit_instance_ids=[SCOUT[A]])
    selected = dict(sequence_id=sequence, submission_kind=resolve, target_unit_instance_id=SCOUT[A])
    option = dict(option_id=choice["options"][0]["option_id"], label=SCOUT[A], payload=selected)
    expected = dict(request_id=choice["request_id"], actor_id=B, decision_type=resolve,
                    payload=payload, options=[option])
    require(sequence.strip() and option["option_id"].strip() and digest(choice) == digest(expected),
            "wrong automatic return target")
    answer = finite_answer(take, unique, choice)
    evidence = {k: answer[k] for k in ("request_id", "result_id", "decision_type", "selected_option_id")}
    require(digest(take("attack_sequence_auto_selection_recorded")) == digest(evidence),
            "wrong automatic return target evidence")
    issued = take("decision_requested")
    return issued, rifle_groups(issued, context, shots, pools, target=SCOUT[A], one=one)


def return_one_checkpoint(session, checkpoints, anchors, first, stop, players):
    require(stop["kind"] == DECLARE and stop["scout_assignments"] >= 2,
            "P5-RETURN-ONE495 incomplete. Leave the current request unanswered.")
    eligible = list(checkpoints[B][0]["return_rifles"])
    require(len(eligible) == stop["scout_assignments"], "wrong eligible return rifle count")
    position = players[B]["position"]
    chosen = eligible[position]
    side = "first" if position == 0 else "last"
    print(f"Both views checked. As B select only the {side} of {len(eligible)} eligible rifles against A's Scouts "
          "in issued order. Review and confirm once. Core selects the target and group automatically. "
          "Press Enter with B's first hit Command Re-roll unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        turn = old["scope"]
        row, _ = rifle_snapshot(session, old, anchors[viewer], turn, HIT_OFFER, first)
        scout_survivors(row)
        # Six events through the group request, its result and automatic
        # receipt, both hit dice and the unanswered first window. No manual
        # group selection or intermediate checkpoint is possible here.
        stream, take, unique = viewer_stream(session, old, row, (11,), seen=seen)
        issued, groups = return_declaration(take, unique, old, eligible, [chosen], one=True)
        player = players[viewer]
        asked, facts = automatic_scout_group(take, unique, turn, issued, player, row["hit_view"])
        rifle = player.pop("automatic")
        _, _, dice, _, _ = rifle
        require(asked["request_id"] not in seen and digest(asked) == digest(row["request"])
                and asked["payload"]["opportunity_window"]["sequence_number"] == dice[1]["sequence_number"]
                and next(stream, None) is None, "wrong or answered automatic return hit")
        row.update(scope=turn, rifle=rifle, hit_facts=facts, return_pools=[old["return_rifles"][chosen][1]])
        checkpoints[viewer] = row, seen
        observed[viewer] = dict(facts, groups=groups, wounds=row["wounds"], poses=row["poses"], cp=row["cp"])
    require(matches(observed[A], observed[B]), "players disagree on B's automatic return rifle or hit dice")
    return dict(stop, kind=HIT_OFFER, declared_rifles=1)


def return_hold_checkpoint(session, checkpoints, anchors, first, stop, players):
    require(stop["kind"] == DECLARE and stop["scout_assignments"] >= 2,
            "P5-RETURN-HOLD495 incomplete. Leave the current request unanswered.")
    eligible = set(checkpoints[B][0]["return_rifles"])
    require(len(eligible) == stop["scout_assignments"], "wrong eligible return rifle count")
    review = "Cancel" if players[B]["position"] == 0 else "Hand off to A, check privacy and return to B"
    print(f"Both views checked. B has {len(eligible)} eligible rifles against A's Scouts. "
          f"As B review holding fire. {review}, refresh B and rebuild the review. Confirm once. "
          "Press Enter with A's round-two Movement choice unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        turn = old["scope"]
        row, groups = rifle_snapshot(session, old, anchors[viewer], turn, UNIT, first)
        require(row["survivors"] == scout_survivors(row)
                and all(row[k] == old[k] for k in ("poses", "wounds", "a_poses", "a_wounds")),
                "changed Scout positions or wounds after B held fire")
        # Four events for the empty declaration replace the answer and
        # explicit skip on the 57-event End Shooting page. No dice or groups.
        stream, take, unique = viewer_stream(session, old, row, (59,), seen=seen)
        proposal, ids, _ = return_declaration_record(take, unique, old, eligible, [])
        sequence = empty_scout_sequence(take, proposal, ids, take("shooting_declaration_accepted"), owner=B)
        require(re.fullmatch(r"attack-sequence:\S+", sequence) and sequence != players[viewer]["opening_sequence"],
                "wrong or reused empty return sequence")
        following = return_shooting_end(take, unique, turn, row, groups)
        observed[viewer] = scout_end_stop(stream, take, unique, row, seen, following)
        # The empty sequence is public for the client-generated declaration.
        # Request and result aliases stay local to each viewer.
        observed[viewer].update(a_wounds=row["a_wounds"], a_poses=row["a_poses"], empty_sequence=sequence)
    require(matches(observed[A], observed[B]), "players disagree after B held fire")
    return dict(stop, **observed[A]["stop"], declared_rifles=0)


def return_declaration_checkpoint(session, checkpoints, anchors, first, stop, *, continuing, subset_position):
    subset = subset_position is not None
    milestone = "P5-RETURN-SUBSET495" if subset else "P5-RETURN-DECLARE495"
    require(stop["kind"] == DECLARE and stop["scout_assignments"] >= (3 if subset else 2),
            f"{milestone} incomplete. Leave the current request unanswered.")
    eligible = list(checkpoints[B][0]["return_rifles"])
    require(len(eligible) == stop["scout_assignments"], "wrong eligible return rifle count")
    if subset:
        # Clicks are local. The public submission must compact the selection
        # in B's issued order, even when A sees the weapons in another order.
        order = [eligible[0], eligible[-1]]
        clicks = "last then first" if subset_position == 0 else "first then last"
        if subset_position == -1 and len(eligible) >= 4:
            order.insert(1, eligible[2])
            clicks = "first, third then last"
        stop = dict(stop, declared_rifles=len(order))
        action = (f"count only the {len(eligible)} eligible rifles against A's Scouts in issued order. "
                  f"Select {clicks} against A's Scouts only. Leave the other rifles out.")
    else:
        order = eligible
        action = f"select all {len(order)} eligible rifles against A's Scouts only."
    print(f"Both views checked. As B {action} Review and confirm once. "
          "Press Enter with B's weapon group choice unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, _ = rifle_snapshot(session, old, anchors[viewer], old["scope"], GROUP, first)
        scout_survivors(row)
        stream, take, unique = viewer_stream(session, old, row, (6,), seen=seen)
        issued, groups = return_declaration(take, unique, old, eligible, order)
        require(digest(issued) == digest(row["request"]) and next(stream, None) is None,
                "wrong or answered B weapon group choice")
        if continuing:
            # finite_answer consumes this viewer's group request on the next page.
            require(issued["request_id"] not in seen, "repeated viewer alias")
            row["scope"] = old["scope"]
            row["return_pools"] = [old["return_rifles"][model][1] for model in order]
            checkpoints[viewer] = row, seen
        else:
            unique(issued["request_id"], "request")
        observed[viewer] = dict(groups=groups, wounds=row["wounds"], poses=row["poses"], cp=row["cp"])
    require(matches(observed[A], observed[B]), "players disagree on B's return rifle groups")
    return dict(stop, kind=GROUP)


def return_group_checkpoint(session, checkpoints, anchors, first, stop, players, position, *, continuing):
    side = "first" if position == 0 else "last"
    print(f"Both views checked. As B choose the {side} displayed rifle group. "
          "Press Enter with B's first hit Command Re-roll unanswered. Do not keep or re-roll either die.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")
    observed = {}
    for viewer in PLAYERS:
        old, seen = checkpoints[viewer]
        row, _ = rifle_snapshot(session, old, anchors[viewer], old["scope"], HIT_OFFER, first)
        scout_survivors(row)
        stream, take, unique = viewer_stream(session, old, row, (4,), seen=seen)
        issued = old["request"]
        result, dice, facts = selected_scout_group(take, unique, issued, viewer, position)

        # Reuse this viewer's Command Re-roll catalog and prior authorities
        # from A's five rifles. The checkpoint catalog is for Fire Overwatch.
        player = players[viewer]
        turn = dict(old["scope"], phase="shooting")
        asked, _, scope, state = scout_die_offer(take, unique, turn, dice[0], player["catalog_id"],
                                                 player["authorities"], actor=B)
        if continuing:
            # The next page must begin with a decline of this exact window.
            require(asked["request_id"] not in seen, "repeated viewer alias")
            row.update(scope=old["scope"], rifle=(issued, result, dice, scope, state), hit_facts=facts,
                       return_pools=old["return_pools"])
            checkpoints[viewer] = row, seen
        else:
            unique(asked["request_id"], "request")
        hit_checks().armour.check_interaction(row["hit_view"]["pending_decision"], actor=B)
        require(asked["payload"]["opportunity_window"]["sequence_number"] == dice[1]["sequence_number"]
                and digest(asked) == digest(row["request"]) and next(stream, None) is None,
                "wrong or answered first hit Command Re-roll for B")
        observed[viewer] = dict(facts, wounds=row["wounds"], poses=row["poses"], cp=row["cp"])
    require(matches(observed[A], observed[B]), "players disagree on B's return rifle or hit dice")
    return dict(stop, kind=HIT_OFFER)


def return_replacement(request, issued, result, pools, deep_models):
    # Normal Shooting replaces one unresolved copy at a time. Core may
    # offer only a decline or also a plan against the other placed unit.
    body = request["payload"]
    candidates = body["options"]
    remaining = {f"weapons:{i}": i for option in issued["options"]
                 if option["option_id"] != result["selected_option_id"]
                 for i in option["payload"]["gathered_group"]["pool_indices"]}
    require(body["selection_id"] in remaining and isinstance(candidates, list) and len(candidates) <= 1,
            "wrong return replacement pool or alternatives")
    index = remaining[body["selection_id"]]
    context = dict(source_rule_id="gw-11e-core-target-replacement:target-no-longer-eligible-or-viable",
                   action_id=issued["payload"]["sequence_id"], selection_id=body["selection_id"], actor_id=B,
                   source_unit_instance_id=SCOUT[B], original_target_ids=[SCOUT[A]], invalid_target_ids=[SCOUT[A]],
                   options=candidates)
    decline = dict(option_id="decline_target_replacement", label="Decline replacement",
                   payload=dict(context=context, target_ids=None))
    options = {decline["option_id"]: decline}
    alternative = None
    if candidates:
        candidate, = candidates
        label = candidate["label"]
        replacement, = candidate["selection_payload"]["replacement_pools"]
        pool = replacement["attack_pool"]
        visible, ranged = pool["target_visible_model_ids"], pool["target_in_range_model_ids"]
        rules = pool["targeting_rule_ids"]
        require(isinstance(label, str) and label.strip() and rules in ([], ["core-rules:benefit-of-cover"])
                and all(isinstance(ids, list) and ids and len(ids) == len(set(ids)) and set(ids) <= set(deep_models)
                        for ids in (visible, ranged)), "wrong Deep Strike replacement evidence")
        # Preserve the physical rifle and its selection context. Do not
        # decide eligibility from the old visibility or range witnesses.
        attack = dict(pools[index], target_unit_instance_id=DEEP, target_visible_model_ids=visible,
                      target_in_range_model_ids=ranged, targeting_rule_ids=rules)
        plan = dict(pool_indices=[index], replacement_pools=[dict(pool_index=index, attack_pool=attack)],
                    forgone_pool_indices=[])
        key = "target:" + DEEP
        expected = dict(option_id=key, label=label, selection_payload=plan, target_ids=[DEEP])
        require(digest(candidate) == digest(expected), "wrong Deep Strike replacement plan")
        options[key] = dict(option_id=key, label=label, payload=dict(context=context, target_ids=[DEEP],
                                                                    selection_payload=plan))
        alternative = dict(visible=sorted(visible), ranged=sorted(ranged), rules=rules)
    rows = request["options"]
    require(isinstance(rows, list) and len(rows) == len(options) and digest(body) == digest(context)
            and digest({o["option_id"]: o for o in rows}) == digest(options), "wrong return replacement offer")
    return dict(pool=index, alternative=alternative)


def return_shooting_end(take, unique, turn, row, groups):
    # B has no further shooter. An explicit skip, even of an empty list,
    # or another submitted action cannot stand in for automatic completion.
    done = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
    require(digest(take("shooting_phase_completed")) == digest(done), "wrong automatic return Shooting completion")
    pending, viewer = row["request"], row["viewer"]
    kind = pending["decision_type"]
    following = shooting_boundaries(take, unique, turn, viewer, row, groups, survivors=row["survivors"])
    require(following == (None if kind == COHERENCY else row["scope"]), "wrong turn after return fire")
    if kind == UNIT:
        command_end(take, unique, following, viewer, full_round=True,
                    a_scouts=sum(left > 0 for left in row["a_wounds"].values()))
    elif kind == REACTION:
        proposal = pending["payload"]["proposal_request"]
        unique(proposal["catalog_record"]["record_id"], "record")
        unique(proposal["context"]["timing_window_id"], "window")
    return following


def return_rifle_prompt(position, number, remaining):
    side, opposite = ("first", "last") if position == 0 else ("last", "first")
    if number == 1:
        action = ""
    elif remaining:
        action = f"As B select the {side} displayed group. "
    else:
        action = "Core selected the last rifle. "
    stop = ("B's next group, automatic last rifle's first hit re-roll or target replacement" if remaining else
            "A's coherency, Insane Bravery or round-two Movement choice")
    if number == 1 and not remaining:
        stop = "A's round-two Movement choice"
    print(f"Both views checked. {action}As B keep both hits and each wound for this rifle. As A keep each armour die. "
          f"If asked, A chooses the {side} displayed Scout, then the {opposite} if asked again. "
          f"Press Enter with {stop} unanswered.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")


def return_rifle_history(session, old, row, seen, groups, player, number, remaining):
    lengths = range(1, min(128, *row["limits"].values()) + 1)
    stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
    turn = old["scope"]
    if number == 1 or not remaining:
        # The first and automatic last hit offers were checked on the
        # preceding page. Neither may be selected or rolled a second time.
        issued, result, dice, scope, state = old["rifle"]
        facts = old["hit_facts"]
        resume = old["request"], scope, state
    else:
        issued = old["request"]
        result, dice, facts = selected_scout_group(take, unique, issued, row["viewer"], player["position"])
        resume = None
    require(len(issued["options"]) == remaining + 1, "wrong return rifle count")
    following, outcomes = scout_hits(take, unique, issued, result, dice, player, keep="loop", resume=resume)
    if not remaining:
        require(following is None, "unexpected choice after the last return rifle")
        return_shooting_end(take, unique, turn, row, groups)
        following = take("decision_requested")
    elif following["decision_type"] == REPLACE_TARGET:
        require(any(item["remaining"] == 0 for item in outcomes["allocations"]),
                "return replacement without a new casualty")
        outcomes["replacement"] = return_replacement(following, issued, result, old["return_pools"], groups[DEEP])
    elif remaining == 1:
        require("hit_view" in row, "missing automatic return hit")
        following, outcomes["automatic"] = automatic_scout_group(take, unique, turn, following, player, row["hit_view"])
        row.update(rifle=player.pop("automatic"), hit_facts=outcomes["automatic"])
    if remaining:
        row.update(scope=turn, phase="shooting", return_pools=old["return_pools"])
    require(following["request_id"] not in seen and digest(following) == digest(row["request"])
            and next(stream, None) is None, "wrong, repeated or answered request after B's rifle")
    require(row["a_wounds"] == player["defenders"] and row["a_poses"] == old["a_poses"]
            and row["poses"] == old["poses"] and "casualty" not in player,
            "wrong return damage, removal or positions")
    return dict(kind=following["decision_type"], actor=following["actor_id"], outcomes=dict(facts, **outcomes),
                cleanup=following["payload"] if following["decision_type"] == COHERENCY else None,
                a_wounds=row["a_wounds"], a_poses=row["a_poses"], wounds=row["wounds"], poses=row["poses"],
                cp=row["cp"], scope=row["scope"], phase=row["phase"],
                positions=row["turn"][-1]["rules_unit_memberships"])


def return_rifle_checkpoint(session, checkpoints, anchors, first, stop, players, position, *, volley=False):
    # Keep the viewer's catalog and used authorities. A's allocation and
    # casualty history starts here and persists through every B rifle.
    defenders = {}
    for viewer, (old, _) in checkpoints.items():
        previous = players[viewer]
        defenders[viewer] = dict(viewer=viewer, position=position, catalog_id=previous["catalog_id"],
                                 authorities=previous["authorities"], defenders=old["a_wounds"].copy(),
                                 poses=old["a_poses"], turn_start=old["turn"][1])
    shots = []
    count = len(checkpoints[B][0]["return_pools"])
    for number in range(1, count + 1):
        remaining = count - number
        return_rifle_prompt(position, number, remaining)
        observed = {}
        for viewer in PLAYERS:
            old, seen = checkpoints[viewer]
            kind = AFTER_RETURN_RIFLE if remaining else AFTER_RETURN_VOLLEY
            row, groups = rifle_snapshot(session, old, anchors[viewer], old["scope"], kind, first)
            scout_survivors(row)
            player = defenders[viewer]
            observed[viewer] = return_rifle_history(session, old, row, seen, groups, player, number, remaining)
            prior = players[viewer].get("departures", {}).values()
            require(set(player.get("departures", {}).values()).isdisjoint(prior), "repeated return departure")
            checkpoints[viewer] = row, seen
        require(matches(observed[A], observed[B]), "players disagree on B's rifle resolution or next offer")
        facts = observed[A]
        shots.append(facts["outcomes"])
        if not volley or facts["kind"] == REPLACE_TARGET:
            break
    scope = facts["scope"]
    return dict(stop, kind=facts["kind"], actor=facts["actor"], owner=scope["active_player_id"],
                battle_round=scope["battle_round"], phase=facts["phase"], cp=facts["cp"][0]["command_points"],
                outcomes=facts["outcomes"], volley=shots,
                a_survivors=sum(left > 0 for left in facts["a_wounds"].values()))


def return_checkpoints(session, checkpoints, anchors, first, *, finish, subset_position, players):
    declare = finish in ("return_declare", "return_group", "return_rifle", "return_volley", "return_one", "return_hold")
    for selecting, choice in (
        (True, "As B select the surviving Scouts to shoot. Press Enter with Normal Shooting unanswered."),
        (False, "As B choose Normal Shooting. Press Enter with Core's next decision unanswered."),
    ):
        print(f"Both views checked. {choice}", flush=True)
        require(input() == "", "expected an empty line at the checkpoint")
        observed = {}
        for viewer in PLAYERS:
            old, seen = checkpoints[viewer]
            turn = old["scope"]
            kind = SHOOTING_TYPE if selecting else AFTER_RETURN
            row, groups = rifle_snapshot(session, old, anchors[viewer], turn, kind, first)
            survivors = scout_survivors(row)
            pending = row["request"]
            movement = pending["decision_type"] == UNIT
            # No-attack completion adds one event to the 57-event B End Shooting page.
            stream, take, unique = viewer_stream(session, old, row, (58 if movement else 4,), seen=seen)
            counts = evidence = None
            if selecting:
                source, issued = shooting_type_request(take, unique, turn["game_id"], old["request"],
                                                       SCOUT[B], owner=B)
                row.update(shooting_source=source, scope=turn)
                require(issued["request_id"] not in seen, "repeated viewer alias")
            else:
                answer = normal_shooting(take, unique, old["request"])
                source = old["shooting_source"]
                if movement:
                    no_attacks(take, source, answer)
                    done = dict(turn, phase="shooting", phase_body_status="shooting_phase_complete", skipped_unit_ids=[])
                    require(digest(take("shooting_phase_completed")) == digest(done), "wrong B Shooting completion")
                    turn = shooting_boundaries(take, unique, turn, viewer, row, groups, survivors=survivors)
                    require(turn == row["scope"], "wrong turn after B Normal Shooting")
                    command_end(take, unique, turn, viewer, full_round=True, defenders=len(survivors))
                    issued = take("decision_requested")
                    unique(issued["request_id"], "request")
                else:
                    issued = scout_declaration_request(take, unique, source, row, rifles=len(survivors), targets=2)
                    proposal = issued["payload"]["proposal_request"]
                    counts, evidence = return_targets(proposal, groups, survivors, declare=declare)
                    if declare:
                        row.update(return_rifles=return_rifles(proposal), scope=turn)
            require(digest(issued) == digest(pending) and next(stream, None) is None,
                    "wrong or answered decision after B's Shooting choice")
            stop = dict(owner=turn["active_player_id"], actor=pending["actor_id"], kind=pending["decision_type"],
                        battle_round=turn["battle_round"], phase="movement" if movement else "shooting",
                        survivors=len(survivors), cp=row["cp"][0]["command_points"])
            if counts is not None:
                stop.update(scout_assignments=counts[SCOUT[A]], deep_assignments=counts[DEEP])
            observed[viewer] = dict(stop=stop, wounds=row["wounds"], poses=row["poses"], cp=row["cp"],
                                    positions=row["turn"][-1]["rules_unit_memberships"], assignments=evidence)
            checkpoints[viewer] = row, seen
        require(matches(observed[A], observed[B]), "players disagree on B's return Shooting")
    if finish == "return_one":
        return return_one_checkpoint(session, checkpoints, anchors, first, observed[A]["stop"], players)
    if finish == "return_hold":
        return return_hold_checkpoint(session, checkpoints, anchors, first, observed[A]["stop"], players)
    if declare:
        return return_declaration_checkpoint(session, checkpoints, anchors, first, observed[A]["stop"],
                                             subset_position=subset_position,
                                             continuing=finish in ("return_group", "return_rifle", "return_volley"))
    return observed[A]["stop"]


def b_turn_checkpoints(session, checkpoints, anchors, first, *, finish, retry=False, continuing=False,
                       after_volley=False):
    # The completed return volley already reached A's second Movement.
    steps = [] if after_volley else [
        (ACTION, "As B select the surviving Scouts. Press Enter with their Movement action unanswered.", 3),
        (REACTION, "As B choose Remain Stationary. Press Enter with Core's next decision unanswered.", 7),
    ]
    arrival = finish in ("arrival", "turn")
    round_two = finish == "round_two" or arrival
    b_end = finish == "b_end" or round_two
    decline = finish == "a_overwatch" or b_end
    if decline and not after_volley:
        prompt = "As A decline Fire Overwatch for free. Press Enter with B's Shooting choice unanswered."
        steps.append((SHOOTING, prompt, 9))
    if b_end and not after_volley:
        prompt = ("As B choose End Shooting, skipping only B's Scouts. "
                  "Press Enter with A's first round-two Movement choice unanswered.")
        steps.append((UNIT, prompt, 57))
    if round_two:
        prompt = ("As A select the Scouts, choose Remain Stationary, select Deep Strike, choose Remain Stationary "
                  "and select the reserve vehicle. Press Enter with Ingress unanswered.")
        steps.append((ACTION, prompt, 15))
    if arrival:
        prompt = "As A choose Ingress. "
        if retry:
            prompt += ("Submit (7, 55, 0) once. After the recorded rejection select the vehicle "
                       "and choose Ingress again. ")
        prompt += "Submit (7, 57, 0). Press Enter with B's round-two Fire Overwatch unanswered."
        steps.append((REACTION, prompt, 22 if retry else 11))
    if finish == "turn":
        prompt = "As B decline Fire Overwatch for free. Press Enter with A's round-two Shooting choice unanswered."
        steps.append((SHOOTING, prompt, 9))
        prompt = ("As A choose End Shooting, skipping Deep Strike, the Scouts and the vehicle. "
                  "Press Enter with B's round-two Movement choice unanswered.")
        # Each viewer sees one scoring commit, A at turn end and B in Command.
        steps.append((UNIT, prompt, 53))
    for step, (kind, choice, count) in enumerate(steps, 1):
        print(f"Both views checked. {choice}", flush=True)
        require(input() == "", "expected an empty line at the checkpoint")
        observed = {}
        for viewer in PLAYERS:
            old, seen = checkpoints[viewer]
            turn = old["scope"]
            owner, number = turn["active_player_id"], turn["battle_round"]
            vehicle = kind == ACTION and owner == A
            arrived = kind == REACTION and owner == A
            row, groups = rifle_snapshot(session, old, anchors[viewer], turn, kind, first)
            if decline or finish == "recovery":
                require(row["model_keywords"] == old["model_keywords"] == dict.fromkeys(row["wounds"], SCOUT_KEYWORDS)
                        and row["unit_keywords"] == old["unit_keywords"] == SCOUT_KEYWORDS,
                        "changed Scout keywords in round two" if number == 2 else
                        "changed Scout keywords on B's turn")
            stream, take, unique = viewer_stream(session, old, row, (count,), seen=seen)
            if number == 2 and kind != UNIT:
                require(digest(row["cp"]) == digest(old["cp"]), "changed round-two Command ledger")
            if arrived:
                vehicle_arrival(take, unique, turn["game_id"], groups, old["request"], row,
                                selection=old["selection"], retry=retry)
                pending, row["window"], _ = overwatch_window(take, unique, turn["game_id"], A,
                                                             catalog_id=row["catalog"], battle_round=2)
            elif vehicle:
                request, units = movement_choices(take, unique, turn["game_id"], groups, old["request"], 4,
                                                   owner=A, battle_round=2)
                require(tuple(units) == SECOND_UNITS[:2], "wrong round-two Movement order")
                row["selection"], pending = vehicle_selection(take, unique, turn["game_id"], groups, request)
            elif kind == UNIT:
                turn = after_shooting(take, unique, turn["game_id"], viewer, old["request"], row, groups,
                                      owner=owner, battle_round=number, survivors=row["survivors"])
                require(turn == row["scope"], "wrong turn after Shooting")
                command_end(take, unique, turn, viewer, full_round=True, defenders=len(row["survivors"]))
                pending = take("decision_requested")
            elif kind == SHOOTING:
                pending = after_overwatch(take, unique, turn, old["request"], old["window"])
            else:
                select = kind == ACTION
                result = finite_answer(take, unique, old["request"], required=SCOUT[B] if select else HOLD)
                movement_effect(take, turn["game_id"], 4 if select else 5, result, battle_round=1)
                if select:
                    pending = take("decision_requested")
                else:
                    pending, row["window"], _ = overwatch_window(take, unique, turn["game_id"], B,
                                                                 catalog_id=row["catalog"], battle_round=1)
            if step == len(steps) and not continuing:
                unique(pending["request_id"], "request")
            else:
                # Consume continuing aliases once, with the answer on the next page.
                require(pending["request_id"] not in seen, "repeated viewer alias")
            require(digest(pending) == digest(row["request"]) and next(stream, None) is None,
                    "wrong or answered round-two Fire Overwatch" if arrived else
                    "wrong or answered reserve vehicle action" if vehicle else
                    "wrong or answered round-two Movement choice" if kind == UNIT else
                    "wrong or answered round-two Shooting choice" if kind == SHOOTING and number == 2 else
                    "wrong or answered B Shooting choice" if kind == SHOOTING else
                    "wrong or answered Scout Movement action or Fire Overwatch")
            row["scope"] = turn
            checkpoints[viewer] = row, seen
            # Compare public outcomes only. Each catalog, timing window and
            # request alias was checked against the issuing viewer's history.
            stop = dict(owner=turn["active_player_id"], actor=pending["actor_id"], kind=pending["decision_type"],
                        phase="shooting" if kind == SHOOTING else "movement", battle_round=turn["battle_round"],
                        cp=row["cp"][0]["command_points"],
                        survivors=sum(left > 0 for left in row["wounds"].values()))
            observed[viewer] = dict(stop=stop, wounds=row["wounds"], poses=row["poses"], cp=row["cp"],
                                    options=pending["options"])
            if after_volley:
                observed[viewer].update(a_wounds=row["a_wounds"], a_poses=row["a_poses"])
            if kind == UNIT or vehicle or arrived:
                observed[viewer]["positions"] = row["turn"][-1]["rules_unit_memberships"]
        require(matches(observed[A], observed[B]), "players disagree after vehicle arrival" if arrived else
                "players disagree at the reserve vehicle" if vehicle else
                "players disagree at the round-two handoff" if number == 2 else
                "players disagree after B ended Shooting" if kind == UNIT else
                "players disagree on B's Shooting choice" if kind == SHOOTING else
                "players disagree on B's Scout Movement")
    return observed[A]["stop"]


def verify_scout_rifles(saved, route, position, *, automatic, complete=False, finish=None, two_squads=None,
                        return_subset=False, opening_subset=None):
    checkpoints = {}
    # Only the two documented partial volleys can continue to a single skip.
    if opening_subset is not None:
        partial_end = finish == "end" and (route, position, opening_subset) in PAIR_SCOUT_PARTIAL_END_STOPS.values()
        require(automatic and complete and (finish is None or partial_end) and two_squads is None and not return_subset,
                "unexpected continuation after A's Scout subset")
    recovery = finish == "recovery"
    bravery = finish == "bravery" or recovery
    repeat = finish == "repeat" or bravery
    coherency = finish == "coherency" or repeat
    # Consume both prefixes before any rifle, while both original cursors
    # are still valid. Each later delta spans just one resolved rifle.
    verify_pair_shooting(saved, route, declare=True, subset=opening_subset, checkpoints=checkpoints)
    session = saved["session_id"]
    turn = dict(game_id=session.removeprefix("session-"), active_player_id=A, battle_round=1)
    players, anchors = {}, {}
    for viewer, (row, _) in checkpoints.items():
        players[viewer] = dict(row.get("opening", {}), viewer=viewer, position=position, poses=row["poses"],
                               defenders=row["wounds"].copy(), turn_start=row["turn"][0])
        if finish == "return_hold":
            players[viewer]["opening_sequence"] = row["request"]["payload"]["sequence_id"]
        if coherency:
            defenders = sorted(row["wounds"])
            players[viewer]["allocation_order"] = defenders[4], defenders[2]
            players[viewer]["distinct_allocations"] = finish == "coherency"
        if complete:
            require(row["unit_keywords"] == SCOUT_KEYWORDS
                    and row["model_keywords"] == dict.fromkeys(row["wounds"], SCOUT_KEYWORDS),
                    "wrong Scout declaration keywords")
            players[viewer]["model_keywords"] = row["model_keywords"]
        anchors[viewer] = {(key, point[key]) for point in (saved["baseline"][viewer], row)
                           for key in ("cursor", "projection")}
    side, opposite = ("first", "last") if position == 0 else ("last", "first")
    allocation = (f"If asked, B chooses the {side} displayed Scout, then the {opposite} if asked again for this rifle.")
    if coherency and finish != "coherency":
        allocation = ("Each time B is asked, choose (2.8, 15.2) if offered, even if chosen for the previous die. "
                      "Otherwise choose the first offered Scout except (2.8, 12.2) unless it is the only choice.")
    elif coherency:
        allocation = ("If asked, B chooses (2.8, 15.2) if offered, then the first other issued Scout. "
                      "Use a new choice for each die on this rifle. Leave (2.8, 12.2) for last.")
    shots = []
    count = 5 if opening_subset is None else len(opening_subset)
    last = "fifth" if count == 5 else "last"
    stop_at = 0 if complete else 1 if automatic else 2
    for remaining in range(count - 1, stop_at - 1, -1):
        final = remaining == 0
        stop = f"Press Enter with A's {remaining} remaining groups unanswered."
        action = f"As A choose the {side} displayed rifle."
        if remaining == 1:
            stop = f"Core selects the {last} rifle automatically. Press Enter with A's first hit re-roll unanswered."
        if final:
            action = ("Core selected the only rifle automatically. Resolve it." if count == 1 else
                      f"Resolve the automatic {last} rifle.")
            stop = ("Press Enter before A ends Shooting." if opening_subset is not None and finish else
                    "Press Enter with A's Deep Strike or End Shooting choice unanswered.")
        rolls = ("As A keep both hit dice and every wound die. As B keep every armour die."
                 if opening_subset is not None else "Decline every Command Re-roll for this rifle.")
        print(f"Both views checked. {action} {rolls} {allocation} {stop}", flush=True)
        require(input() == "", "expected an empty line at the checkpoint")
        observed = {}
        for viewer in PLAYERS:
            old, seen = checkpoints[viewer]
            kind = SHOOTING if final else HIT_OFFER if remaining == 1 else GROUP
            row, _ = rifle_snapshot(session, old, anchors[viewer], turn, kind, route[0])
            lengths = range(1, min(128, *row["limits"].values()) + 1)
            stream, take, unique = viewer_stream(session, old, row, lengths, seen=seen)
            player = players[viewer]
            if final:
                issued, result, dice, scope, state = player.pop("automatic")
                following, outcomes = scout_hits(take, unique, issued, result, dice, player, keep="loop",
                                                  resume=(old["request"], scope, state))
                observed[viewer] = dict(player["last_rifle"], **outcomes)
            else:
                following, observed[viewer] = scout_group(take, unique, old["request"], player, position, keep="loop")
                require(len(following["options"]) == remaining, "wrong number of remaining rifle groups")
                if remaining == 1:
                    following, player["last_rifle"] = automatic_scout_group(
                        take, unique, turn, following, player, row["hit_view"])
                    observed[viewer]["automatic"] = player["last_rifle"]
            if final and not finish:
                unique(following["request_id"], "request")
            else:
                # Consume each continuing alias only with its answer on the next page.
                require(following["request_id"] not in seen, "repeated viewer alias")
            require(row["wounds"] == player["defenders"], "Scout wounds disagree with damage")
            if complete:
                # Even removed models keep their own lists. Only the unit loses both on a wipeout.
                require(row["model_keywords"] == player["model_keywords"], "changed Scout model keywords")
                expected = SCOUT_KEYWORDS if any(player["defenders"].values()) else ([], [])
                require(row["unit_keywords"] == expected, "wrong Scout unit keywords")
            require(digest(following) == digest(row["request"]) and next(stream, None) is None,
                    "wrong or answered Deep Strike Shooting choice" if final else
                    f"wrong or answered {last} rifle hit" if remaining == 1 else "wrong or answered remaining rifle groups")
            checkpoints[viewer] = row, seen
        require(observed[A] == observed[B], "players disagree on Scout rifle, dice, allocations or damage")
        shots.append(observed[A])
    continuing = finish in ("v1", "finish")
    continuation = {"b_hold": "P4-B-HOLD495", "a_overwatch": "P5-A-OW495", "b_end": "P5-B-END495",
                    "return": "P5-RETURN495", "return_declare": "P5-RETURN-DECLARE495",
                    "return_group": "P5-RETURN-GROUP495", "return_rifle": "P5-RETURN-RIFLE495",
                    "return_one": "P5-RETURN-ONE495",
                    "return_hold": "P5-RETURN-HOLD495",
                    "return_volley": "P5-RETURN-SUBSET495" if return_subset else "P5-RETURN-VOLLEY495",
                    "round_two": "P4-SCOUT-ROUND-TWO495", "arrival": "P4-SCOUT-ARRIVAL495",
                    "turn": "P5-SCOUT-TURN495", "v1": "P5-SCOUT-FINISH495", "finish": "P5-SCOUT-FINISH495"}.get(finish)
    deep = finish == "deep" or bool(continuation)
    if deep:
        scout_deep_checkpoint(session, checkpoints, anchors, turn, route[0])
    if finish:
        stop = scout_end_checkpoint(session, checkpoints, anchors, route[0], deep=deep, continuation=continuation,
                                    recovery=recovery)
        if coherency:
            count = 0
            # Every verified removal reduces the live roster by exactly one.
            while stop["kind"] == COHERENCY:
                stop = coherency_checkpoint(session, checkpoints, anchors, position, repeat=repeat, recovery=recovery)
                count += 1
                if not repeat:
                    break
            if repeat:
                require(stop["actor"] == B and stop["kind"] in (UNIT, REACTION),
                        "P4-SCOUT-RECOVERY495 incomplete. Leave the round-two Movement choice unanswered."
                        if recovery else
                        "P5-SCOUT-BRAVERY495 incomplete. Insane Bravery untested. Leave the request unanswered."
                        if finish == "bravery" else
                        "P5-SCOUT-REPEAT495 incomplete. Leave the unexpected request unanswered.")
                if bravery:
                    if stop["kind"] == REACTION:
                        stop = bravery_checkpoint(session, checkpoints, anchors, recovery=recovery)
                    else:
                        stop["shock"] = None
                    if recovery:
                        held = b_turn_checkpoints(session, checkpoints, anchors, route[0], finish=finish)
                        stop = dict(held, shock=stop["shock"])
                stop["coherency_answers"] = count
            else:
                stop["casualty_chosen"] = bool(count)
        if continuation:
            returning = finish in ("return", "return_declare", "return_group", "return_rifle", "return_volley",
                                   "return_one", "return_hold")
            stage = "turn" if continuing else "a_overwatch" if returning else finish
            stop = b_turn_checkpoints(session, checkpoints, anchors, route[0], finish=stage,
                                      continuing=continuing or returning,
                                      retry=stage in ("arrival", "turn") and scout_arrival_retry(route))
            if returning:
                stop = return_checkpoints(session, checkpoints, anchors, route[0], finish=finish,
                                          subset_position=position if return_subset else None, players=players)
                if finish in ("return_group", "return_rifle", "return_volley"):
                    stop = return_group_checkpoint(session, checkpoints, anchors, route[0], stop, players, position,
                                                   continuing=finish != "return_group")
                if finish in ("return_rifle", "return_volley", "return_one"):
                    stop = return_rifle_checkpoint(session, checkpoints, anchors, route[0], stop, players, position,
                                                   volley=finish in ("return_volley", "return_one"))
                if two_squads:
                    stop = two_squad_checkpoints(session, checkpoints, anchors, route, stop, short=two_squads == "turn")
            elif continuing:
                stop = scout_finish_checkpoints(session, checkpoints, anchors, route[0], short=finish == "v1")
        return shots, stop
    return shots


def pair_end_history(session, old, row, groups, turn, kind, order, seen, *, survivors=None):
    # Contract 49.5 retains 128 visible events per player on this host. Consume
    # exactly one page per checkpoint and keep only the next receipt in memory.
    limit = min(128, *row["limits"].values())
    stream, take, unique = viewer_stream(session, old, row, range(1, limit + 1), seen=seen)
    game, viewer = turn["game_id"], row["viewer"]
    if "turn" not in old:
        request = setup_history(take, unique, game, old, row, groups, 4, fixed=True, full_round=True)
    elif survivors is not None and old["request"]["decision_type"] == UNIT:
        # The rifle route has already reached B's round-two Movement offer.
        require(turn == old["scope"] and turn_index(turn) == 3 and kind == REACTION, "wrong Scout continuation")
        request = old["request"]
    else:
        prior = old["scope"]
        shooting = old["request"]
        if kind != TERMINAL:
            shooting = after_overwatch(take, unique, prior, old["request"], old["window"])
        if kind == SHOOTING:
            request = shooting
        else:
            following = after_shooting(take, unique, game, viewer, shooting, row, groups,
                                       owner=prior["active_player_id"], battle_round=prior["battle_round"],
                                       scout_moved=turn_index(prior) == 0, survivors=survivors)
            if kind == TERMINAL:
                require(following is None and next(stream, None) is None, "events after completion")
                return
            require(following == turn, "wrong next turn")
            command_end(take, unique, turn, viewer, full_round=True,
                        defenders=5 if survivors is None else len(survivors), a_scouts=len(groups[SCOUT[A]]))
            request = take("decision_requested")
    if kind == REACTION:
        living = groups if survivors is None else {**groups, SCOUT[B]: survivors}
        pair_movement(take, unique, turn, living, request, row, order)
        request, row["window"], row["catalog"] = overwatch_window(
            take, unique, game, turn["active_player_id"], catalog_id=old.get("catalog"),
            battle_round=turn["battle_round"])
    row["scope"] = turn
    require(digest(request) == digest(row["request"]) and request["request_id"] not in seen
            and next(stream, None) is None, "unexpected, repeated or already answered checkpoint")


def pair_end_stops():
    for number in range(1, 6):
        for owner in PLAYERS:
            yield number, owner, REACTION
    # Finalizing a session keeps only the most recent pre-terminal cursor
    # for each viewer. Both players must checkpoint B's last unanswered offer.
    yield 5, B, SHOOTING
    yield 5, B, TERMINAL


def scout_survivors(row):
    survivors = sorted(m for m, left in row["wounds"].items() if left)
    require(3 <= len(survivors) <= 5 and row["unit_keywords"] == SCOUT_KEYWORDS
            and row["model_keywords"] == dict.fromkeys(row["wounds"], SCOUT_KEYWORDS),
            "wrong surviving Scouts or keywords")
    return survivors


def two_squad_survivors(row):
    living = sorted(m for m, left in row["a_wounds"].items() if left)
    require(3 <= len(living) <= 5 and row["a_unit_keywords"] == SCOUT_KEYWORDS
            and row["a_model_keywords"] == dict.fromkeys(row["a_wounds"], SCOUT_KEYWORDS),
            "wrong surviving A Scouts or keywords")
    require(all(sum(left == 1 for left in row[key].values()) <= 1 for key in ("wounds", "a_wounds")),
            "multiple wounded Scouts in one squad")
    return living, scout_survivors(row)


def two_squad_checkpoints(session, checkpoints, anchors, route, stop, *, short):
    require(fields(stop, dict(kind=UNIT, actor=A, owner=A, phase="movement", battle_round=2, cp=3))
            and len(stop["volley"]) == stop["scout_assignments"] and min(stop["survivors"], stop["a_survivors"]) >= 3,
            "P5-TWO-SQUADS495 incomplete. Leave the intervening choice unanswered.")
    for row, _ in checkpoints.values():
        require((row["a_survivors"], row["survivors"]) == two_squad_survivors(row), "wrong return volley survivors")
    result = b_turn_checkpoints(session, checkpoints, anchors, route[0], finish="turn",
                                after_volley=True, continuing=not short, retry=scout_arrival_retry(route))
    if not short:
        result = scout_finish_checkpoints(session, checkpoints, anchors, route[0], short=False)
    return dict(result, a_survivors=stop["a_survivors"], return_rifles=len(stop["volley"]))


def scout_finish_checkpoints(session, checkpoints, anchors, first, *, short):
    # Reuse the Fixed game's windows, keeping each player's original alias
    # set, ledger, casualties and cursor through the last Shooting offer.
    for number, owner, kind in pair_end_stops():
        turn = dict(game_id=session.removeprefix("session-"), active_player_id=owner, battle_round=number)
        if turn_index(turn) < 3:
            continue
        wait_for_checkpoint(number, owner, kind)
        public = {}
        for viewer in PLAYERS:
            old, seen = checkpoints[viewer]
            row, groups = rifle_snapshot(session, old, anchors[viewer], turn, kind, first)
            require(row["wounds"] == old["wounds"], "changed Scout wounds after arrival")
            survivors = scout_survivors(row)
            pair_end_history(session, old, row, groups, turn, kind, SECOND_UNITS, seen, survivors=survivors)
            checkpoints[viewer] = row, seen
            public[viewer] = dict(wounds=row["wounds"], poses=row["poses"], cp=row["cp"],
                                  positions=row["turn"][-1]["rules_unit_memberships"])
            if "a_survivors" in row:
                public[viewer].update(a_wounds=row["a_wounds"], a_poses=row["a_poses"])
        require(matches(public[A], public[B]), "players disagree after Scout Movement")
        if short and number == 3 or kind == TERMINAL:
            return dict(owner=owner if short else None, actor=B if short else None, kind=kind,
                        phase="movement" if short else None, battle_round=number,
                        cp=row["cp"][0]["command_points"], survivors=len(survivors))


def scout_terminal_view(session, viewer, *, two_squads=False):
    """Inspect a completed Editor game without a receipt or earlier event cursor."""
    meta, data, row = player_projection(session, viewer, terminal=True)
    view = data["projection"]
    require(meta["last_activity_at"] is None and fields(view, dict(stage="complete", current_setup_step=None,
            active_player_id=None, battle_round=5, current_battle_phase=None)), "wrong final Scout view")
    public_missions(view, fixed=True, draw=False, pair=True, battle=True)
    check_points(view, 10)
    result = terminal_result(meta, view)
    windows = [w["window_id"] for w in result["scoring_audit"]["scoring_windows"]]
    require(re.fullmatch("view-result-" + fresh.SHA, result["result_id"])
            and len(set(windows)) == len(windows) and all(re.fullmatch("view-window-" + fresh.SHA, w) for w in windows),
            "wrong terminal aliases")

    layout = allocation_board(view, None, row, return_fire=two_squads)
    if two_squads:
        alpha, survivors = two_squad_survivors(row)
    else:
        survivors = scout_survivors(row)
        require(sum(left == 1 for left in row["wounds"].values()) <= 1, "multiple wounded Scouts in the final view")
    destroyed = {m for key in ("wounds", "a_wounds") for m, left in row[key].items() if not left}
    poses, groups, _ = board(layout, moved=True, arrived=True, in_range=True, destroyed=destroyed)
    row.update(turn=view["primary_rules_unit_turn_start_snapshots"], cp=view["public_command_point_ledgers"])
    pair_turns({}, row, dict(game_id=meta["game_id"], active_player_id=B, battle_round=5))
    for ledger in row["cp"]:
        for i, tx in enumerate(ledger["transactions"]):
            expected = command_gain(ledger["player_id"], i // 2 + 1, PLAYERS[i % 2])
            require(digest(tx) == digest(dict(expected, transaction_id=tx["transaction_id"], amount=1,
                    cap_exempt=True)), "wrong terminal Command ledger")
    living = {**groups, SCOUT[B]: survivors}
    if two_squads:
        # A's losses first appear at the start of round two. The vehicle
        # arrives on A's turn. No earlier events are fetched for this check.
        for snapshot, units in zip(row["turn"][:3], (groups, living, {**living, SCOUT[A]: alpha}), strict=True):
            memberships = snapshot["rules_unit_memberships"]
            require(sorted(r["rules_unit_instance_id"] for r in memberships) == sorted(units),
                    "wrong earlier turn-start units")
            stationary_rows(memberships, units, changed=None)
        living[SCOUT[A]] = alpha
    positions = row["turn"][3]["rules_unit_memberships"]
    require(sorted(r["rules_unit_instance_id"] for r in positions) == sorted(living)
            and all(matches(s["rules_unit_memberships"], positions) for s in row["turn"][4:]),
            "wrong terminal turn-start positions")
    stationary_rows(positions, living, changed=None, arrived=True)
    public = dict(rules=row["rules"], source=row["source"], poses=poses, wounds=row["wounds"],
                  positions=positions, survivors=len(survivors))
    if two_squads:
        # Check every original Scout card in this viewer's projection, including
        # casualties that have no token. The roster alone cannot verify a card.
        visible = dict(hidden=False, reason=None)
        for unit in (SCOUT[A], SCOUT[B]):
            card = view["unit_display_by_id"][unit]
            require(card.get("datasheet_id") == "core-intercessor-like-infantry"
                    and matches(card.get("redaction"), visible), "wrong terminal Scout unit card")
            for model in groups[unit]:
                detail = view["model_display_by_id"][model]
                require(detail.get("datasheet_id") == "core-intercessor-like-infantry"
                        and detail.get("model_profile_id") == "core-intercessor-like"
                        and matches(detail.get("redaction"), visible), "wrong terminal Scout model card")
        public.update(a_wounds=row["a_wounds"], a_survivors=len(alpha),
                      earlier_positions=[s["rules_unit_memberships"] for s in row["turn"][:3]])
    return public


def verify_pair_scout_terminal_snapshot(*, two_squads=False):
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        game = getpass.getpass("Completed disposable Unreal game ID (hidden) ")
    session = "session-" + game.removeprefix("session-")
    require(re.fullmatch(fresh.SESSION, session), "expected a disposable Unreal game")
    a, b = (scout_terminal_view(session, viewer, two_squads=two_squads) for viewer in PLAYERS)
    require(matches(a, b), "players disagree on the final Scout board")
    if two_squads:
        return a["a_survivors"], a["survivors"]
    return a["survivors"]


def wait_for_checkpoint(number, owner, kind):
    responder = "B" if owner == A else "A"
    when = (f"before {responder} declines Fire Overwatch" if kind == REACTION else
            "before B ends Shooting" if kind == SHOOTING else "after B ends Shooting and the game is complete")
    print(f"Round {number}. Press Enter {when}. Keep play paused until the next prompt.", flush=True)
    require(input() == "", "expected an empty line at the checkpoint")


def verify_pair_end(saved, mode, *, advance=None):
    """Read both players at each stop. Tests can drive the same stops synchronously."""
    require(mode in PAIR_END_STOPS, "wrong Fixed pair checkpoint")
    session, baseline = validate_receipt(saved, fixed=True, draw=False, pair=True)
    first, order, _ = PAIR_END_STOPS[mode]
    previous = baseline.copy()
    seen = {p: set() for p in PLAYERS}
    checkpoints = {p: {key: {baseline[p][key]} for key in ("cursor", "projection")} for p in PLAYERS}
    if advance is None:
        advance = wait_for_checkpoint
    for number, owner, kind in pair_end_stops():
        advance(number, owner, kind)
        turn = dict(game_id=session.removeprefix("session-"), active_player_id=owner, battle_round=number)
        for viewer in PLAYERS:
            old = previous[viewer]
            row, groups = pair_end_snapshot(session, old, turn, kind, first)
            for key, issued in checkpoints[viewer].items():
                require(row[key] not in issued, "repeated player checkpoint")
                issued.add(row[key])
            pair_end_history(session, old, row, groups, turn, kind, order, seen[viewer])
            previous[viewer] = row
        # Compare public positions alone. Each viewer binds every alias,
        # checkpoint and revision separately to its own history.
        a, b = ([s["rules_unit_memberships"] for s in previous[p]["turn"]] for p in PLAYERS)
        require(matches(a, b), "players disagree on turn-start positions")


def draw_checkpoint(row, game, actor):
    # A fresh draw receipt can be taken without reading the earlier redeployment receipt.
    turns = PLAYERS if actor == B else (A,)
    for player, snapshot_row in zip(turns, row["turn"], strict=True):
        require(fields(snapshot_row, dict(game_id=game, active_player_id=player, battle_round=1))
                and snapshot_row["snapshot_id"].strip(), "wrong turn-start evidence")
    require(len({item["snapshot_id"] for item in row["turn"]}) == len(turns), "duplicate turn evidence")
    ids = set()
    for player, ledger in zip(PLAYERS, row["cp"], strict=True):
        for owner, tx in zip(turns, ledger["transactions"], strict=True):
            key = tx["transaction_id"]
            expected = dict(transaction_id=key, amount=1, player_id=player, battle_round=1, cap_exempt=True,
                            source_kind="command_phase_start",
                            source_id=f"gw-11e-core-rules:command-phase:gain-core-cp:round-01:active-{owner}")
            require(key.strip() and key not in ids and digest(tx) == digest(expected), "wrong Command ledger")
            ids.add(key)


def prepare(*, fixed=False, draw=False, pair=False, in_range=False, coherency=False):
    require(not coherency or in_range, "coherency requires the special rifle range")
    require(not in_range or pair, "rifle range requires two Fixed players")
    require(not (pair and draw), "Fixed players have no Tactical draw")
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        session = getpass.getpass("Disposable Unreal session ID (hidden) ")
    require(re.fullmatch(fresh.SESSION, session), "expected a disposable Unreal session")
    index = (12 if fixed else 4) if draw else 0
    baseline = {viewer: snapshot(session, viewer, index, fixed=fixed, draw=draw, pair=pair, in_range=in_range,
                                 coherency=coherency)[0]
                for viewer in PLAYERS}
    if draw:
        for row in baseline.values():
            draw_checkpoint(row, session.removeprefix("session-"), B if fixed else A)
            # Keep hashes, never the underlying projections or records.
            del row["cp"], row["turn"]
    require(baseline[A]["board"] == baseline[B]["board"], "players disagree on the deployed board")
    saved = dict(session_id=session, baseline=baseline)
    if pair:
        saved["profile"] = PAIR_COHERENCY if coherency else PAIR_RANGE if in_range else PAIR
    elif fixed or draw:
        saved["fixed_player"] = A if fixed else B
    if draw:
        saved["draw_player"] = B if fixed else A
    return saved


def validate_receipt(saved, *, fixed, draw, pair=False, in_range=False, coherency=False):
    session, baseline = saved["session_id"], saved["baseline"]
    keys = {"session_id", "baseline"}
    if pair:
        keys.add("profile")
    elif fixed or draw:
        keys.add("fixed_player")
    if draw:
        keys.add("draw_player")
    require(set(saved) == keys and ("fixed_player" not in keys or saved["fixed_player"] == (A if fixed else B))
            and (not pair or saved["profile"] == (PAIR_COHERENCY if coherency else PAIR_RANGE if in_range else PAIR))
            and re.fullmatch(fresh.SESSION, session) and set(baseline) == set(PLAYERS)
            and (not draw or saved["draw_player"] == (B if fixed else A)), "invalid receipt")
    hashes = ("board", "decision", "rules", "projection", "source")
    if draw:
        hashes += ("unchanged",)
    for viewer in PLAYERS:
        old = baseline[viewer]
        require(set(old) == {"viewer", "revision", "cursor", *hashes} and old["viewer"] == viewer
                and type(old["revision"]) is int and old["revision"] > 0 and re.fullmatch(CURSOR, old["cursor"])
                and all(isinstance(old[key], str) and re.fullmatch(fresh.SHA, old[key]) for key in hashes),
                "invalid player receipt")
    require(baseline[A]["board"] == baseline[B]["board"], "inconsistent receipt")
    return session, baseline


def verify_pair_range_move(saved):
    """Optional GET checkpoint for both layouts, before A chooses a second unit."""
    verify(saved, 6, pair_stop=PAIR_RANGE)


def verify(saved, count, *, fixed=False, pair_stop=None, checkpoints=None):
    pair = pair_stop is not None
    require(type(count) is int, "invalid receipt")
    if pair:
        pair_stops = {6: PAIR_NORMAL_STOPS | {PAIR_RANGE: (PAIR_RANGE, [SCOUT[A]])},
                      10: PAIR_STOPS | PAIR_NORMAL_HOLDS_STOPS, 14: PAIR_B_NORMAL_STOPS,
                      16: PAIR_ROUND_STOPS | PAIR_NORMAL_ROUND_STOPS | PAIR_B_NORMAL_END_STOPS,
                      21: PAIR_SECOND_STOPS,
                      23: PAIR_ARRIVAL_STOPS}.get(count, {})
        require(pair_stop in pair_stops, "wrong Fixed pair checkpoint")
        fixed = True
    else:
        stops = {n for n, _ in (FIXED_STOPS if fixed else STOPS).values()}
        require(count in stops, "invalid receipt")
    in_range = pair_stop == PAIR_RANGE
    b_normal_end = pair_stop in PAIR_B_NORMAL_END_STOPS
    normal = in_range or pair_stop in (*PAIR_NORMAL_STOPS, *PAIR_NORMAL_HOLDS_STOPS, *PAIR_NORMAL_ROUND_STOPS,
                                       *PAIR_SECOND_STOPS, *PAIR_ARRIVAL_STOPS)
    session, baseline = validate_receipt(saved, fixed=fixed, draw=False, pair=pair, in_range=in_range)
    # Only these four round-one stops replace the original Scout-first requirement.
    first_unit = PAIR_ORDER_STOPS[pair_stop][1][0] if pair_stop in PAIR_ORDER_STOPS else None
    orders, memberships = {}, {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        if checkpoints is not None:
            old = dict(old, prior_events=checkpoints[viewer])
        row, pending, groups = snapshot(session, viewer, count, fixed=fixed, pair=pair, normal=normal, in_range=in_range,
                                        b_normal_end=b_normal_end)
        if pair:
            require(row["first_group"] == pair_stops[pair_stop][0], "wrong Fixed pair deployment layout")
        require(row["revision"] > old["revision"] and row["cursor"] != old["cursor"]
                and row["projection"] != old["projection"]
                and all(row[key] == old[key] for key in ("board", "rules", "source")), "unchanged view or altered board")
        orders[viewer] = history(session, old, row, pending, groups, count, fixed=fixed, normal=normal,
                                 b_normal_end=b_normal_end, first_unit=first_unit)
        if count == 14 or b_normal_end or (normal and count in (16, 21, 23)):
            memberships[viewer] = [turn["rules_unit_memberships"] for turn in row["turn"]]
    # Compare only the public unit order and complete membership rows. Keep
    # each viewer's snapshot, event and decision aliases and revisions separate.
    if memberships:
        require(matches(memberships[A], memberships[B]), "players disagree on turn-start positions")
    require(orders[A] == orders[B], "players disagree on the Movement order")
    if pair:
        require(orders[A] == pair_stops[pair_stop][1], "wrong Fixed pair Movement order")


def draw_start(session, old, row, owner, lengths):
    viewer, active = old["viewer"], row["active"]
    stream, take, unique = viewer_stream(session, old, row, lengths)
    record = take("decision_recorded")
    request, source = record["request"], record["result"]["result_id"]
    unique(request["request_id"], "request")
    unique(record["record_id"], "record")
    unique(source, "result")
    draw_request(request, session.removeprefix("session-"), owner)
    result = dict(request_id=request["request_id"], result_id=source, decision_type=DRAW, actor_id=owner,
                  selected_option_id="draw", payload=dict(battle_round=1, draw_count=2))
    require(digest(request) == old["decision"]
            and digest(record) == digest(dict(record_id=record["record_id"], request=request, result=result)),
            "wrong draw record")
    turn = dict(game_id=session.removeprefix("session-"), player_id=owner, battle_round=1, phase="command")
    drawn = take("tactical_secondary_missions_drawn")
    cards = drawn["secondary_mission_card_states"]
    initial = {c["secondary_mission_id"]: tactical_card(c["secondary_mission_id"], source, owner) for c in cards}
    require(len(initial) == 2 and digest(drawn) == digest(dict(turn, draw_count=2,
            secondary_mission_card_states=list(initial.values()))), "wrong Tactical draw or source")

    removed, change = STRONGHOLD, None
    replacement = set(active) - set(initial)
    if replacement:
        require(len(replacement) == 1 and set(initial) - set(active) == {removed}, "unexpected card replacement")
        new = next(iter(replacement))
        unique(active[new], "result")
        if viewer == owner:
            change = dict(turn, active_player_id=owner, action="shuffle", hidden=True, mandatory=True,
                          result_id=active[new], secondary_mission_id=removed, secondary_mission_card_state=initial[removed],
                          drawn_secondary_mission_card_states=[tactical_card(new, active[new], owner)])
    require(all(active[key] == source for key in active if key in initial), "wrong retained card source")
    return stream, take, unique, turn, initial, change


def draw_history(session, old, row, pending, owner):
    viewer, active, kind = old["viewer"], row["active"], pending["decision_type"]
    # Only the owner sees a mandatory shuffle and a private follow-up request.
    lengths = (3, 4) if viewer == owner else (2,) if kind == HIDDEN else (3,)
    stream, take, unique, _, initial, change = draw_start(session, old, row, owner, lengths)
    removed = STRONGHOLD
    if change:
        require(digest(take(SHUFFLE)) == digest(change), "unbound automatic card change")
    if kind != HIDDEN:
        unique(pending["request_id"], "request")
        if kind == ORDERS:
            unique(new_orders_catalog(pending)["record_id"], "record")
        require(digest(take("decision_requested")) == digest(pending), "wrong next request")
    require(next(stream, None) is None, "unexpected event after draw")
    if viewer == owner:
        # Core processes When Drawn cards by mission ID. An earlier optional choice can defer the shuffle.
        if removed in initial:
            earlier = set(initial).intersection({"a-grievous-blow", "behind-enemy-lines", "bring-it-down"})
            require((removed in active) == bool(earlier), "inconsistent automatic card change")
        # A lone Cleanse is already resolved before a mandatory shuffle can introduce Plunder.
        pair = {"cleanse", "plunder"}
        if set(initial) == {"cleanse", removed}:
            resolved = {"cleanse"}
        else:
            resolved = set() if set(active) == pair else pair.intersection(active)
            if kind == WHEN_DRAWN:
                resolved = {key for key in resolved if key < pending["payload"]["secondary_mission_id"]}
        require(row["resolved"] == resolved, "inconsistent automatic resolution")
    # Join only public facts. Never compare viewer aliases, cursors, revisions or private choice details.
    return tuple(initial), tuple(active), kind if kind in (ORDERS, TEMPT) else HIDDEN


def recorded_answer(take, unique, request, actor, kind, payload, options, *, required=None):
    expected = dict(request_id=request["request_id"], actor_id=actor, decision_type=kind, payload=payload, options=options)
    require(digest(request) == digest(expected), "wrong issued Command request")
    return finite_answer(take, unique, request, required=required)


def kept_choices(take, unique, turn, active, initial, change, viewer):
    owner = turn["player_id"]
    opponent = B if owner == A else A
    cards = {key: tactical_card(key, source, owner) for key, source in active.items()}

    def mission(key, kind, event, *, objective=None, assigned=()):
        request = take("decision_requested")
        require(request["decision_type"] == kind and request["payload"]["secondary_mission_id"] == key,
                "wrong mission setup order")
        actor = opponent if kind == TEMPT else owner
        payload, options = mission_offer(request, turn, active, objective=objective, assigned=assigned)
        result = recorded_answer(take, unique, request, actor, kind, payload, options,
                                 required="keep:" + key if kind == WHEN_DRAWN else None)
        chosen = result["payload"]
        state = cards[key]
        details = dict(turn, active_player_id=owner, secondary_mission_id=key, hidden=kind != TEMPT,
                       result_id=result["result_id"], secondary_mission_card_state=state)
        # Keep records the original card. Other effects contain the updated selection.
        resolved = state["selection_payload"] or selection()
        if kind == WHEN_DRAWN:
            details["action"] = "keep"
        else:
            if kind == TEMPT:
                resolved["tempting_objective_id"] = chosen["objective_id"]
            elif kind == BEACON:
                resolved["beacon_unit_instance_id"] = chosen["unit_instance_id"]
            else:
                resolved["guard_selection_battle_round"] = 1
                resolved["resolved_guard_objective_ids"].append(objective)
                if not chosen["skip"]:
                    resolved["guarded_objective_unit_ids"].append([objective, chosen["unit_instance_id"]])
            state["selection_payload"] = resolved
        require(digest(take(event)) == digest(details), "wrong mission choice effect")
        state["selection_payload"] = resolved
        return resolved

    def when_drawn(key):
        auto_cleanse = key == "cleanse" and set(initial) == {"cleanse", STRONGHOLD}
        if key in OPTIONAL or (set(active) == {"cleanse", "plunder"} and not auto_cleanse):
            mission(key, WHEN_DRAWN, "tactical_secondary_when_drawn_kept")
        elif key in ("cleanse", "plunder"):
            cards[key]["selection_payload"] = selection()

    # Hidden work contributes no events to the opponent's cursor. The owner
    # can have an earlier Keep before Core shuffles Defend Stronghold. A lone
    # Cleanse can also auto-resolve before the shuffle introduces Plunder.
    if viewer == owner:
        earlier = {key for key in initial if key < STRONGHOLD} if change else set()
        for key in sorted(earlier):
            when_drawn(key)
        if change:
            require(digest(take(SHUFFLE)) == digest(change), "wrong mandatory shuffle")
        for key in active:
            if key not in earlier:
                when_drawn(key)

    objective = None
    if "a-tempting-target" in active:
        chosen = mission("a-tempting-target", TEMPT, "tempting_target_objective_selected")
        objective = chosen["tempting_objective_id"]
    if viewer == owner:
        if "beacon" in active:
            mission("beacon", BEACON, "beacon_unit_selected")
        if "burden-of-trust" in active:
            assigned = set()
            for marker in GUARD_OBJECTIVES:
                chosen = mission("burden-of-trust", GUARD, "burden_of_trust_guard_selected",
                                 objective=marker, assigned=assigned)
                assigned = {unit for _, unit in chosen["guarded_objective_unit_ids"]}
    # Even the public Tempting Target event leaves the selection field
    # redacted in the opponent's final card projection.
    projected = [dict(card, hidden=False, selection_payload=card["selection_payload"] if viewer == owner else None)
                 for card in cards.values()]
    return projected, objective


def free_declines(take, unique, turn, active):
    owner = turn["player_id"]
    request = take("decision_requested")
    require(request["decision_type"] == ORDERS, "missing New Orders")
    payload, options = new_orders_offer(request, turn, active)
    context = payload["stratagem_context"]
    unique(context["timing_window_id"], "window")
    unique(new_orders_catalog(request)["record_id"], "record")
    result = recorded_answer(take, unique, request, owner, ORDERS, payload, options, required=DECLINE)
    declined = dict(context, request_id=request["request_id"], result_id=result["result_id"], decision_type=ORDERS)
    require(digest(take("stratagem_window_declined")) == digest(declined), "wrong New Orders decline")

    phase = dict(game_id=turn["game_id"], battle_round=1, active_player_id=owner, phase="command")
    battle_shock(take, phase)
    window = take("timing_window_opened")
    key = window["timing_window"]["window_id"]
    unique(key, "window")
    prefix = f"timing-window:{turn['game_id']}:round-01:turn:{owner}"
    descriptor = dict(descriptor_id=prefix + ":phase:command:abilities:descriptor",
                      phase="command", trigger_kind="during_phase", metadata=None, source_step="command_abilities",
                      source_rule_id="rule:08:08.04:1")
    timing = dict(phase, window_id=key, trigger_event_id=None, descriptor=descriptor)
    require(digest(window) == digest(dict(timing_window=timing, resolution_order=[]))
            == digest(take("timing_window_resolved")), "wrong Command abilities timing")

    request = take("decision_requested")
    decline = "decline_tactical_secondary_replacement"
    end = dict(turn, active_player_id=owner, timing="end_of_command_phase")
    common = dict(end, replacement_source_id=PROCEDURE, replacement_cost_cp=1,
                  replacement_discard_count=1, replacement_draw_count=1)
    payload = dict(common, legal_secondary_mission_ids=list(active), replacement_used=False)
    options = [dict(option_id=decline, label="Decline tactical secondary replacement", payload=common)]
    options.extend(dict(option_id="replace:" + key, label="Replace " + key,
                        payload=dict(common, secondary_mission_id=key)) for key in active)
    recorded_answer(take, unique, request, owner, REPLACE, payload, options, required=decline)
    require(digest(take("tactical_secondary_replacement_declined")) == digest(dict(end, source_id=PROCEDURE)),
            "wrong replacement decline")


def kept_command(take, unique, turn, initial, change, row):
    viewer, active, owner = row["viewer"], row["active"], turn["player_id"]
    projected, objective = kept_choices(take, unique, turn, active, initial, change, viewer)
    require(digest(row["hand"]) == digest(projected), "changed hand or leaked mission selection")
    free_declines(take, unique, turn, active)

    game = turn["game_id"]
    scope = dict(game_id=game, battle_round=1, active_player_id=owner)
    control = end_control(take, unique, game, "command")
    opened = open_window(take, unique, scope, "end_phase", "command")
    require(digest(take("timing_window_resolved")) == digest(opened), "wrong Command end")
    # Unstoppable Force has no round-one Command scoring boundary.
    if viewer == owner == A:
        scoring_checkpoint(take, dict(scope, phase="command"), control, cards=list(active))
    transition = dict(scope, completed_phase="command", next_phase="movement", phase_body_status="command_phase_complete")
    require(digest(take("battle_phase_completed")) == digest(transition), "wrong Command completion")
    start_window(take, unique, scope, "movement")
    require(digest(take("movement_phase_entered")) == digest(dict(scope, phase="movement")), "wrong Movement entry")
    return take("decision_requested"), objective


def keep_history(session, old, row, pending, owner, groups, *, holds=False):
    # Twenty common events, up to seven three-event mission decisions,
    # one mandatory shuffle and A's private Command scoring checkpoint.
    # Each Movement answer adds a record, effect and new request. The final
    # hold also completes Move Units and opens the end-phase reaction.
    extra = 6 * 3 + 4 if holds else 0
    stream, take, unique, turn, initial, change = draw_start(session, old, row, owner, range(20 + extra, 44 + extra))
    following, objective = kept_command(take, unique, turn, initial, change, row)
    selections = []
    if holds:
        following, selections, _ = movement_history(take, unique, turn["game_id"], groups, following, 6)
    unique(pending["request_id"], "request")
    require(digest(following) == digest(pending) and next(stream, None) is None,
            "wrong or answered Movement request")
    return tuple(initial), tuple(row["active"]), objective, tuple(selections)


def mixed_move_history(session, old, row, pending, groups, *, fixed, order):
    # Each opening and the six Movement choices fit in a single retained
    # page. Keep one alias set for this viewer across the Command boundary.
    game = session.removeprefix("session-")
    lengths = range(1, min(128, *row["limits"].values()) + 1)
    if fixed:
        stream, take, unique = viewer_stream(session, old, row, lengths)
        request = setup_history(take, unique, game, old, row, groups, 4, fixed=True, full_round=True)
        public_draw = ()
    else:
        stream, take, unique, turn, initial, change = draw_start(session, old, row, A, lengths)
        request, objective = kept_command(take, unique, turn, initial, change, row)
        public_draw = (tuple(initial), tuple(row["active"]), objective)
    following, selected, _ = movement_history(take, unique, game, groups, request, 2 * len(order),
                                              normal_first_group=row["first_group"])
    require(selected == order, "wrong mixed Movement order")
    unique(pending["request_id"], "request")
    require(digest(following) == digest(pending) and next(stream, None) is None, "wrong or answered Fire Overwatch")
    return public_draw


def verify_mixed_move(saved, mode):
    require(mode in MIXED_MOVE_STOPS, "wrong mixed Movement mode")
    fixed, first, order, _ = MIXED_MOVE_STOPS[mode]
    session, baseline = validate_receipt(saved, fixed=fixed, draw=not fixed)
    turn = dict(game_id=session.removeprefix("session-"), active_player_id=A, battle_round=1)
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, pending, groups = snapshot(session, viewer, 10, fixed=fixed, draw=not fixed, keep=not fixed, normal=True)
        require(row["first_group"] == first, "wrong mixed deployment layout")
        require(row["revision"] > old["revision"] and row["cursor"] != old["cursor"]
                and row["projection"] != old["projection"] and (fixed or row["unchanged"] == old["unchanged"])
                and all(row[k] == old[k] for k in ("board", "rules", "source")), "stale or changed mixed game")
        pair_turns(old, row, turn)
        draw = mixed_move_history(session, old, row, pending, groups, fixed=fixed, order=order)
        memberships = row["turn"][0]["rules_unit_memberships"]
        require(isinstance(memberships, list)
                and sorted(unit["rules_unit_instance_id"] for unit in memberships) == sorted(groups),
                "wrong mixed turn-start units")
        # Viewer aliases, private card choices and cursors stay local to this history.
        observed[viewer] = dict(draw=draw, memberships=stationary_rows(memberships, groups, changed=None), cp=row["cp"])
    require(matches(observed[A], observed[B]), "players disagree on public draw, turn or points")


def verify_draw(saved, *, fixed=True, keep=False, holds=False):
    require(not (holds and fixed), "Tactical holds require A's draw receipt")
    keep = keep or holds
    index = 10 if holds else 13 if fixed else 5
    session, baseline = validate_receipt(saved, fixed=fixed, draw=True)
    observed = {}
    for viewer in PLAYERS:
        old = baseline[viewer]
        row, pending, groups = snapshot(session, viewer, index, fixed=fixed, draw=True, keep=keep)
        require(row["revision"] > old["revision"] and row["cursor"] != old["cursor"]
                and row["projection"] != old["projection"]
                and all(row[k] == old[k] for k in ("board", "rules", "source", "unchanged")),
                "stale view or changed board, missions, turn or ledgers")
        if keep:
            observed[viewer] = keep_history(session, old, row, pending, saved["draw_player"], groups, holds=holds)
        else:
            observed[viewer] = draw_history(session, old, row, pending, saved["draw_player"])
    require(observed[A] == observed[B], "players disagree on public draw, follow-up or Movement order")


def player_credentials():
    for name in fresh.TOKENS.values():
        token = os.environ.get(name, "")
        require(0 < len(token) <= 256 and all(32 < ord(c) < 127 for c in token), "invalid player credentials")


def scout_resolve_summary(shots, position, *, stop=None):
    side = "first" if position == 0 else "last"
    times = {2: "once", 3: "twice", 4: "three times"}.get(len(shots))
    groups = (f"A declared the {side} rifle. Core selected the sole target and group automatically. "
              "A made no group choice." if len(shots) == 1 else
              f"A chose the {side} displayed group {times}. Core selected the last rifle automatically.")
    hits = sum(len(shot["faces"]) for shot in shots)
    wounds = sum(len(shot["wounds"]) for shot in shots)
    saves = sum(len(shot["saves"]) for shot in shots)
    allocations = [item for shot in shots for item in shot["allocations"]]
    chosen = sum(item["chosen"] for item in allocations)
    damage = sum(not item["outcome"][1] for item in allocations)
    lost = sum(item["remaining"] == 0 for item in allocations)
    outcome = "Four Fixed cards, 1 CP and 0 VP each. A's Deep Strike or End Shooting choice unanswered."
    if stop is not None:
        outcome = (f"A ended Shooting once, skipping only Deep Strike. Four Fixed cards, the vehicle in reserve, "
                   f"{stop['cp']} CP and 0 VP each. {scout_end_prompt(stop)} unanswered.")
    return (f"PASS - both histories confirm A resolved {len(shots)} of 5 Normal rifles against B's Scouts. "
            f"{groups} "
            f"A kept {hits} hit dice and {wounds} wound roll{'s' if wounds != 1 else ''}. "
            f"B kept {saves} armour roll{'s' if saves != 1 else ''}. "
            f"The players declined {hits + wounds + saves} Command Re-rolls for free. "
            f"B chose {chosen} allocation{'s' if chosen != 1 else ''} and Core assigned {len(allocations) - chosen} "
            f"automatically. B lost {damage} wound{'s' if damage != 1 else ''} and {lost} Scout{'s' if lost != 1 else ''}. "
            f"{outcome}")


def return_volley_summary(endpoint):
    rifles = endpoint["volley"]
    choices = [item for shot in rifles for item in shot["allocations"]]
    selected = sum(item["chosen"] for item in choices)
    wounds = sum(len(shot["wounds"]) for shot in rifles)
    declared = endpoint.get("declared_rifles", endpoint["scout_assignments"])
    outcome = (f" B resolved {len(rifles)} of {declared} rifle{'s' if declared != 1 else ''}, keeping "
               f"{2 * len(rifles)} hit dice and {wounds} wound roll{'s' if wounds != 1 else ''}. "
               f"A kept {len(choices)} armour roll{'s' if len(choices) != 1 else ''}. "
               f"A chose {selected} allocation{'s' if selected != 1 else ''} "
               f"and Core assigned {len(choices) - selected} automatically. "
               f"A has {endpoint['a_survivors']} Scout{'s' if endpoint['a_survivors'] != 1 else ''} left. "
               "B's Scouts stayed unchanged. A's vehicle remains the only reserve.")
    if endpoint["kind"] == REPLACE_TARGET:
        alternative = rifles[-1]["replacement"]["alternative"]
        outcome += " Core offered Deep Strike." if alternative else " Core offered only a decline."
        return outcome, "B's read-only target replacement"
    if declared == 1:
        outcome += " Core completed Shooting automatically. No units skipped."
    else:
        outcome += " Core selected the final rifle and completed Shooting automatically. No units skipped."
    prompt = {COHERENCY: "A's coherency choice in B's Fight phase",
              REACTION: "A's Insane Bravery in round-two Command",
              UNIT: "A's round-two Movement choice"}[endpoint["kind"]]
    return outcome, prompt


def run(argv):
    try:
        if argv == [TWO_SQUADS_SNAPSHOT]:
            player_credentials()
            alpha, beta = verify_pair_scout_terminal_snapshot(two_squads=True)
            print(f"PASS - terminal snapshots only. Both players show {alpha} A Scouts and {beta} B Scouts, "
                  f"{4 + alpha + beta} models placed, no reserves, four Fixed cards, 10 CP each and a 0-0 draw "
                  "in round five. No event history checked.")
            return
        if argv == [SCOUT_TERMINAL_SNAPSHOT]:
            player_credentials()
            survivors = verify_pair_scout_terminal_snapshot()
            print(f"PASS - terminal snapshots only. Both players show {survivors} surviving Scouts, "
                  f"{9 + survivors} models placed, no reserves, four Fixed cards, 10 CP each and a 0-0 draw "
                  "in round five. No event history checked.")
            return
        prepare_modes = ("--prepare", "--prepare-fixed", "--prepare-draw", "--prepare-fixed-draw",
                         "--prepare-pair", "--prepare-pair-range", "--prepare-pair-coherency")
        draw_modes = ("--verify-draw", "--verify-fixed-draw")
        keep_modes = ("--verify-keep", "--verify-fixed-keep", "--verify-tactical-holds")
        after_rifles = {mode: (stops, verify_route) for stops, verify_route in (
            (PAIR_SCOUT_END_STOPS, verify_pair_scout_end), (PAIR_SCOUT_DEEP_STOPS, verify_pair_scout_deep),
            (PAIR_SCOUT_COHERENCY_STOPS, verify_pair_scout_coherency),
            (PAIR_SCOUT_REPEAT_STOPS, verify_pair_scout_repeat),
            (PAIR_SCOUT_BRAVERY_STOPS, verify_pair_scout_bravery),
            (PAIR_SCOUT_RECOVERY_STOPS, verify_pair_scout_recovery),
            (PAIR_B_HOLD_STOPS, verify_pair_b_hold), (PAIR_A_OVERWATCH_STOPS, verify_pair_a_overwatch),
            (PAIR_RETURN_STOPS, verify_pair_return), (PAIR_RETURN_DECLARE_STOPS, verify_pair_return_declare),
            (PAIR_RETURN_GROUP_STOPS, verify_pair_return_group),
            (PAIR_RETURN_RIFLE_STOPS, verify_pair_return_rifle),
            (PAIR_RETURN_VOLLEY_STOPS, verify_pair_return_volley),
            (PAIR_RETURN_SUBSET_STOPS, verify_pair_return_subset),
            (PAIR_RETURN_ONE_STOPS, verify_pair_return_one),
            (PAIR_RETURN_HOLD_STOPS, verify_pair_return_hold),
            (PAIR_B_END_STOPS, verify_pair_b_end), (PAIR_SCOUT_ROUND_TWO_STOPS, verify_pair_scout_round_two),
            (PAIR_SCOUT_ARRIVAL_STOPS, verify_pair_scout_arrival), (PAIR_SCOUT_TURN_STOPS, verify_pair_scout_turn),
        ) for mode in stops}
        modes = (*prepare_modes, *draw_modes, *keep_modes, *STOPS, *FIXED_STOPS, *PAIR_STOPS, *PAIR_ROUND_STOPS,
                 *PAIR_B_NORMAL_STOPS, *PAIR_B_NORMAL_END_STOPS, *PAIR_NORMAL_STOPS, *PAIR_NORMAL_HOLDS_STOPS,
                 *PAIR_NORMAL_ROUND_STOPS,
                 *PAIR_SECOND_STOPS, *PAIR_ARRIVAL_STOPS, *PAIR_END_STOPS, *MIXED_MOVE_STOPS, *PAIR_SCOUT_TYPE_STOPS,
                 *PAIR_DECLARE_STOPS,
                 *PAIR_SCOUT_SUBSET_STOPS, *PAIR_SCOUT_RESOLVE_STOPS, *PAIR_SCOUT_ONE_STOPS,
                 *PAIR_SCOUT_PARTIAL_END_STOPS, *PAIR_HOLD_FIRE_STOPS,
                 *PAIR_GROUP_STOPS, *PAIR_HIT_STOPS, *PAIR_WOUND_STOPS, *PAIR_SAVE_STOPS,
                 *PAIR_ALLOCATE_STOPS, *PAIR_SCOUT_SECOND_STOPS, *PAIR_SCOUT_LOOP_STOPS, *PAIR_SCOUT_AUTO_STOPS,
                 *PAIR_SCOUT_LAST_STOPS, *after_rifles, *PAIR_SCOUT_FINISH_STOPS, *PAIR_TWO_SQUADS_STOPS)
        require(len(argv) == 2 and argv[0] in modes, "supply a documented mode and the private receipt path")
        path = Path(argv[1])
        require(path.is_absolute() and re.fullmatch(r"p4rd495-[a-f0-9]{32}\.json", path.name)
                and path.parent == LOCAL == LOCAL.resolve() and path.resolve() == path, "invalid private receipt path")
        player_credentials()
        if argv[0] in prepare_modes:
            require(not path.exists(), "receipt already exists")
            draw = argv[0] in ("--prepare-draw", "--prepare-fixed-draw")
            fixed = argv[0] in ("--prepare-fixed", "--prepare-fixed-draw")
            coherency = argv[0] == "--prepare-pair-coherency"
            in_range = coherency or argv[0] == "--prepare-pair-range"
            saved = prepare(fixed=fixed, draw=draw, pair=in_range or argv[0] == "--prepare-pair", in_range=in_range,
                            coherency=coherency)
            with path.open("x", encoding="utf-8") as stream:
                json.dump(saved, stream, allow_nan=False)
            print(f"Recorded both views before {'B' if fixed else 'A'}'s mandatory two-card draw." if draw else
                  "Recorded both deployed boards at A's first redeployment.")
        else:
            require(path.is_file() and path.stat().st_size <= 8192, "missing or oversized receipt")
            if argv[0] in PAIR_TWO_SQUADS_STOPS:
                _, stop = verify_pair_two_squads(json.loads(path.read_bytes()), argv[0])
                alpha, beta = stop["a_survivors"], stop["survivors"]
                outcome = ("B's round-two Movement unanswered." if argv[0] == TWO_SQUADS_TURN else
                           "Core confirmed a 0-0 draw in round five.")
                print(f"PASS - both histories confirm five A rifles, {stop['return_rifles']} B rifles, Ingress, "
                      f"{alpha} A Scouts and {beta} B Scouts, {4 + alpha + beta} models placed, no reserves, "
                      f"four Fixed cards, {stop['cp']} CP and 0 VP each. {outcome}")
                return
            if argv[0] in PAIR_SCOUT_FINISH_STOPS:
                _, stop = verify_pair_scout_finish(json.loads(path.read_bytes()), argv[0])
                survivors = stop["survivors"]
                outcome = ("B's round-three Fire Overwatch unanswered." if argv[0] == SCOUT_FINISH_V1 else
                           "Seven more free Fire Overwatch declines and seven skipped Shooting phases "
                           "after A's second turn. Core confirmed a 0-0 draw in round five.")
                print(f"PASS - both histories confirm five Scout rifles, Ingress, {survivors} surviving Scouts, "
                      f"{9 + survivors} models placed, no reserves, four Fixed cards, {stop['cp']} CP and 0 VP each. "
                      f"{outcome}")
                return
            if argv[0] in MIXED_MOVE_STOPS:
                verify_mixed_move(json.loads(path.read_bytes()), argv[0])
                fixed, _, _, route = MIXED_MOVE_STOPS[argv[0]]
                opening = ("A Fixed, B Tactical and four passes" if fixed else
                           "A Tactical, B Fixed, two retained cards and both free declines")
                print(f"PASS - both histories confirm {opening}, A's Scout Normal Move and two holds ({route}), "
                      "five verified Scout paths, eight unchanged poses, the reserved vehicle, two Fixed cards, "
                      "1 CP and 0 VP each and B's unanswered Fire Overwatch.")
                return
            if argv[0] in PAIR_NORMAL_STOPS:
                verify(json.loads(path.read_bytes()), 6, pair_stop=argv[0])
                motion = "1 inch along -X" if PAIR_NORMAL_STOPS[argv[0]][0] == DEEP else "4 inches along +X"
                print(f"PASS - both histories confirm A's Scout Normal Move ({PAIR_NORMAL_STOPS[argv[0]][2]}), "
                      f"five Scouts moved {motion}, eight unchanged poses, the reserved vehicle, four Fixed cards, "
                      "1 CP and 0 VP each and A's unanswered choice between Deep Strike and the vehicle.")
                return
            if argv[0] in PAIR_NORMAL_HOLDS_STOPS:
                verify(json.loads(path.read_bytes()), 10, pair_stop=argv[0])
                print("PASS - both histories confirm A's Scout Normal Move and two holds "
                      f"({PAIR_NORMAL_HOLDS_STOPS[argv[0]][2]}), five verified Scout paths, eight unchanged poses, "
                      "the reserved vehicle, four Fixed cards, 1 CP and 0 VP each and B's unanswered Fire Overwatch.")
                return
            if argv[0] in PAIR_SCOUT_ONE_STOPS:
                shots = verify_pair_scout_one(json.loads(path.read_bytes()), argv[0])
                print(scout_resolve_summary(shots, PAIR_SCOUT_ONE_STOPS[argv[0]][1]))
                return
            if argv[0] in PAIR_SCOUT_RESOLVE_STOPS:
                shots = verify_pair_scout_resolve(json.loads(path.read_bytes()), argv[0])
                print(scout_resolve_summary(shots, PAIR_SCOUT_RESOLVE_STOPS[argv[0]][1]))
                return
            if argv[0] in PAIR_SCOUT_PARTIAL_END_STOPS:
                shots, stop = verify_pair_scout_partial_end(json.loads(path.read_bytes()), argv[0])
                print(scout_resolve_summary(shots, PAIR_SCOUT_PARTIAL_END_STOPS[argv[0]][1], stop=stop))
                return
            if argv[0] in (*PAIR_SCOUT_LOOP_STOPS, *PAIR_SCOUT_AUTO_STOPS, *PAIR_SCOUT_LAST_STOPS, *after_rifles):
                saved = json.loads(path.read_bytes())
                points = 1
                if argv[0] in after_rifles:
                    stops, verifier = after_rifles[argv[0]]
                    shots, endpoint = verifier(saved, argv[0])
                    arrived = stops in (PAIR_SCOUT_ARRIVAL_STOPS, PAIR_SCOUT_TURN_STOPS)
                    round_two = stops is PAIR_SCOUT_ROUND_TWO_STOPS or arrived
                    b_ended = stops is PAIR_B_END_STOPS or round_two
                    if stops in (PAIR_SCOUT_END_STOPS, PAIR_SCOUT_COHERENCY_STOPS, PAIR_SCOUT_REPEAT_STOPS,
                                 PAIR_SCOUT_BRAVERY_STOPS, PAIR_SCOUT_RECOVERY_STOPS):
                        outcome = "A ended Shooting once, skipping only Deep Strike."
                        if stops in (PAIR_SCOUT_REPEAT_STOPS, PAIR_SCOUT_BRAVERY_STOPS, PAIR_SCOUT_RECOVERY_STOPS):
                            answers = endpoint["coherency_answers"]
                            outcome += (f" B made {answers} coherency choice{'s' if answers != 1 else ''}."
                                        f" B has {endpoint['survivors']} surviving Scout{'s' if endpoint['survivors'] != 1 else ''}.")
                            if answers < 2:
                                outcome += " Repeated selection untested."
                        if stops in (PAIR_SCOUT_BRAVERY_STOPS, PAIR_SCOUT_RECOVERY_STOPS):
                            shock = endpoint["shock"]
                            if shock is None:
                                outcome += " Core issued no Insane Bravery offer. Decline untested."
                            else:
                                result = "passed" if shock["passed"] else "failed"
                                outcome += (" B declined Insane Bravery once for free. "
                                            f"Core resolved Battle-shock and the Scouts {result} on {shock['total']}.")
                                if stops is PAIR_SCOUT_BRAVERY_STOPS:
                                    outcome += " Wounds, positions and the reserve stayed unchanged."
                        if stops is PAIR_SCOUT_COHERENCY_STOPS:
                            outcome += (" B chose one additional Scout for coherency. Core removed only that model."
                                        if endpoint["casualty_chosen"] else
                                        " Core issued no coherency choice. Casualty selection untested.")
                            outcome += f" B has {endpoint['survivors']} surviving Scouts."
                    else:
                        outcome = "Deep Strike completed Normal Shooting without attacks."
                        outcome += " A skipped no units." if b_ended else " No units skipped."
                    points = endpoint["cp"]
                    one = stops is PAIR_RETURN_ONE_STOPS
                    held_fire = stops is PAIR_RETURN_HOLD_STOPS
                    volley = stops in (PAIR_RETURN_VOLLEY_STOPS, PAIR_RETURN_SUBSET_STOPS)
                    chose_group = volley or stops in (PAIR_RETURN_GROUP_STOPS, PAIR_RETURN_RIFLE_STOPS)
                    returning = held_fire or one or chose_group or stops in (PAIR_RETURN_STOPS, PAIR_RETURN_DECLARE_STOPS)
                    holds = stops in (PAIR_SCOUT_RECOVERY_STOPS, PAIR_B_HOLD_STOPS, PAIR_A_OVERWATCH_STOPS)
                    if holds or returning or b_ended:
                        scouts = "Scout" if endpoint["survivors"] == 1 else "Scouts"
                        outcome += (f" B selected {endpoint['survivors']} surviving {scouts} and chose Remain Stationary. "
                                    "All wounds, positions and the reserve stayed unchanged.")
                        prompt = "A's Fire Overwatch"
                        if stops is PAIR_A_OVERWATCH_STOPS or returning or b_ended:
                            outcome += " A declined Fire Overwatch once for free."
                            prompt = "B's choice between the surviving Scout unit and End Shooting"
                        if returning:
                            outcome += " B selected the surviving Scouts and chose Normal Shooting."
                            if held_fire:
                                outcome += (f" B held fire with {endpoint['scout_assignments']} eligible rifles against "
                                            "A's Scouts. Both histories confirm one empty declaration, no weapons "
                                            "used, no attacks, no new dice and no skipped shooter.")
                                prompt = "A's round-two Movement choice"
                            elif one or chose_group or stops is PAIR_RETURN_DECLARE_STOPS:
                                partial = one or stops is PAIR_RETURN_SUBSET_STOPS
                                quantity = f"{endpoint['declared_rifles']} of" if partial else "all"
                                pools = "one pool" if one else "the pools"
                                outcome += (f" B declared {quantity} {endpoint['scout_assignments']} eligible rifles against "
                                            f"A's Scouts. Core accepted {pools} and selected A's Scouts automatically.")
                                prompt = "B's weapon group choice"
                                if one:
                                    outcome += " Core selected the only group automatically. B made no group choice."
                                elif chose_group:
                                    side = "first" if stops[argv[0]][1] == 0 else "last"
                                    outcome += f" B chose the {side} displayed group. Core rolled two hit dice."
                                    prompt = "B's first hit Command Re-roll"
                                if one or volley:
                                    summary, prompt = return_volley_summary(endpoint)
                                    outcome += summary
                                elif stops is PAIR_RETURN_RIFLE_STOPS:
                                    resolved = endpoint["outcomes"]
                                    choices = sum(item["chosen"] for item in resolved["allocations"])
                                    wounds, saves = len(resolved["wounds"]), len(resolved["saves"])
                                    outcome += (f" B kept both hits and {wounds} wound roll{'s' if wounds != 1 else ''}. "
                                                f"A kept {saves} armour {'dice' if saves != 1 else 'die'} and made "
                                                f"{choices} allocation choice{'s' if choices != 1 else ''}. "
                                                f"A has {endpoint['a_survivors']} Scouts left. "
                                                "B's Scouts and the reserve stayed unchanged.")
                                    if endpoint["kind"] == REPLACE_TARGET:
                                        prompt = "B's read-only target replacement"
                                    elif endpoint["kind"] == HIT_OFFER:
                                        prompt = "B's first hit Command Re-roll for the automatic last rifle"
                                    else:
                                        prompt = f"B's {endpoint['scout_assignments'] - 1} remaining rifle groups"
                            elif endpoint["kind"] == DECLARE:
                                outcome += (f" Both histories confirm {endpoint['scout_assignments']} "
                                            f"legal rifle assignments against A's Scouts and "
                                            f"{endpoint['deep_assignments']} against Deep Strike.")
                                prompt = "B's declaration"
                            else:
                                outcome += " B completed Shooting without attacks."
                                prompt = scout_end_prompt(endpoint)
                        if b_ended:
                            outcome += " B ended Shooting once, skipping only B's Scouts."
                            if round_two:
                                outcome += " In round two A held the Scouts and Deep Strike and selected the reserve vehicle."
                                prompt = "A's choice between Ingress and Remain Stationary"
                                if arrived:
                                    retry = scout_arrival_retry(stops[argv[0]][0])
                                    path_kind = ("reselection after a recorded rejection" if retry
                                                 else "direct placement")
                                    outcome += (f" A chose Ingress ({path_kind}). The vehicle arrived at (7, 57, 0). "
                                                "No reserves remain. Scout wounds and positions stayed unchanged.")
                                    prompt = "B's round-two Fire Overwatch"
                                    if stops is PAIR_SCOUT_TURN_STOPS:
                                        outcome += (" B declined Fire Overwatch for free. A ended Shooting, skipping "
                                                    "Deep Strike, the Scouts and the vehicle. Each player kept 3 CP "
                                                    "through Shooting and gained 1 CP in B's Command phase. "
                                                    f"{9 + endpoint['survivors']} models remain placed.")
                                        prompt = "B's round-two Movement choice"
                            else:
                                prompt = scout_end_prompt(endpoint)
                    else:
                        prompt = scout_end_prompt(endpoint)
                    kept = "A kept all ten hit dice." if one or chose_group else "All ten hit dice kept."
                    stop = f"{kept} {outcome} {prompt} unanswered."
                elif argv[0] in PAIR_SCOUT_LAST_STOPS:
                    shots, stops = verify_pair_scout_last(saved, argv[0]), PAIR_SCOUT_LAST_STOPS
                    stop = ("Core selected the fifth rifle automatically. All ten hit dice kept. "
                            "A's Deep Strike or End Shooting choice unanswered.")
                elif argv[0] in PAIR_SCOUT_AUTO_STOPS:
                    shots, stops = verify_pair_scout_auto(saved, argv[0]), PAIR_SCOUT_AUTO_STOPS
                    stop = ("Core selected the fifth rifle automatically and rolled both hits. "
                            "A's first hit re-roll unanswered.")
                else:
                    shots, stops = verify_pair_scout_loop(saved, argv[0]), PAIR_SCOUT_LOOP_STOPS
                    stop = "A's two remaining groups unanswered."
                allocations = [item for shot in shots for item in shot["allocations"]]
                selected = sum(item["chosen"] for item in allocations)
                destroyed = sum(item["remaining"] == 0 for item in allocations)
                declines = sum(2 + len(shot["wounds"]) + len(shot["saves"]) for shot in shots)
                side = "first" if stops[argv[0]][1] == 0 else "last"
                count = "three" if stops is PAIR_SCOUT_LOOP_STOPS else "four"
                print(f"PASS - both histories confirm five Normal rifles. A chose the {side} displayed group "
                      f"{count} times. The players declined {declines} Command Re-rolls for free. B made {selected} "
                      f"allocation choice{'s' if selected != 1 else ''}. Core handled {len(allocations) - selected} automatically. "
                      f"During Shooting, B lost {destroyed} Scout{'s' if destroyed != 1 else ''}. Four Fixed cards, {points} CP and 0 VP each. "
                      f"{stop}")
                return
            if argv[0] in PAIR_ALLOCATE_STOPS or argv[0] in PAIR_SCOUT_SECOND_STOPS:
                complete = argv[0] in PAIR_SCOUT_SECOND_STOPS
                verifier = verify_pair_second_allocate if complete else verify_pair_allocate
                stops = PAIR_SCOUT_SECOND_STOPS if complete else PAIR_ALLOCATE_STOPS
                shot = verifier(json.loads(path.read_bytes()), argv[0])
                prefix = "PASS - both histories confirm five Normal rifles, four Fixed cards, 1 CP and 0 VP each. "
                stop = "A's four remaining groups"
                detail = "No armour dice rolled. B made no allocation"
                if shot["saves"]:
                    side = "first" if stops[argv[0]][1] == 0 else "last"
                    result = ("Core destroyed that Scout", "One wound remains", "Both wounds remain")[shot["remaining"]]
                    detail = (f"B kept all armour dice and chose the {side} displayed Scout for attack "
                              f"{shot['allocation_attack']}. {result}")
                    if shot["pending_attack"] is not None:
                        stop = f"B's next five-model allocation for attack {shot['pending_attack']}"
                    elif "second_model" in shot:
                        other = "last" if side == "first" else "first"
                        result = "One wound remains" if shot["second_remaining"] == 1 else "Both wounds remain"
                        detail += f". B then chose the {other} displayed Scout for attack {shot['resolved'][1][0]}. {result}"
                print(f"{prefix}{detail}. {stop} unanswered.")
                return
            if argv[0] in PAIR_WOUND_STOPS or argv[0] in PAIR_SAVE_STOPS:
                saves = argv[0] in PAIR_SAVE_STOPS
                verifier, stops = (verify_pair_saves, PAIR_SAVE_STOPS) if saves else (verify_pair_wounds, PAIR_WOUND_STOPS)
                shot = verifier(json.loads(path.read_bytes()), argv[0])
                route, position = stops[argv[0]]
                wounds = [f"attack {i} " + ("critical wound" if critical else "wound" if success else "failed")
                          for (i, _), (success, critical, _) in zip(shot["wounds"], shot["wound_effects"], strict=True)]
                kept = (f"A declined {len(wounds)} wound re-roll{'s' if len(wounds) == 2 else ''} for free "
                        f"({', '.join(wounds)})" if wounds else "Both attacks missed. No wound dice rolled")
                stop = "B's first armour save" if shot["saves"] else "A's four remaining groups"
                if saves and shot["saves"]:
                    count = len(shot["saves"])
                    kept += f". B declined {count} armour re-roll{'s' if count == 2 else ''} for free"
                    stop = f"B's damage allocation for attack {shot['allocation_attack']} (one of five intact Scouts)"
                elif saves:
                    kept += ". No armour dice rolled"
                print("PASS - both histories confirm five direct Scout paths, eight unchanged poses, "
                      f"the reserved vehicle, two holds ({route[2]}), B's free Fire Overwatch decline, "
                      "four Fixed cards, 1 CP and 0 VP each. A declared five Normal rifles at B's Scouts, "
                      f"chose the {'first' if position == 0 else 'last'} displayed group and kept both hit dice for free. "
                      f"{kept}. {stop} unanswered.")
                return
            if argv[0] in PAIR_HIT_STOPS:
                shot = verify_pair_hits(json.loads(path.read_bytes()), argv[0])
                route, position = PAIR_HIT_STOPS[argv[0]]
                results = ["critical hit" if critical else "hit" if successful else "miss"
                           for successful, critical, _ in shot["effects"]]
                wounds = shot["wounds"]
                stop = (f"the wound roll for attack {wounds[0][0]}" if wounds else "the choice of four remaining groups")
                print("PASS - both histories confirm five direct Scout paths, eight unchanged poses, "
                      f"the reserved vehicle, two holds ({route[2]}), B's free Fire Overwatch decline, "
                      "four Fixed cards, 1 CP and 0 VP each. A declared five Normal rifles at B's Scouts, "
                      f"chose the {'first' if position == 0 else 'last'} displayed group and kept both hit dice "
                      f"with two free declines ({results[0]}, {results[1]}). A left {stop} unanswered.")
                return
            if argv[0] in PAIR_GROUP_STOPS:
                verify_pair_group(json.loads(path.read_bytes()), argv[0])
                route, position = PAIR_GROUP_STOPS[argv[0]]
                print("PASS - both histories confirm five direct Scout paths, eight unchanged poses, "
                      f"the reserved vehicle, two holds ({route[2]}), B's free Fire Overwatch decline, "
                      "four Fixed cards, 1 CP and 0 VP each. A declared five Normal rifles at B's Scouts, "
                      f"Core selected the sole target and A chose the {'first' if position == 0 else 'last'} "
                      "displayed group once. Two hit dice rolled. Keep or Command Re-roll on the first is unanswered.")
                return
            if argv[0] in PAIR_HOLD_FIRE_STOPS:
                verify_pair_hold_fire(json.loads(path.read_bytes()), argv[0])
                print("PASS - both histories confirm A's direct Scout move and two holds "
                      f"({PAIR_HOLD_FIRE_STOPS[argv[0]][2]}), B's free Fire Overwatch decline and A's Scout Normal "
                      "Shooting. Hold fire confirmed with five eligible rifles against B's Scouts. Core completed "
                      "one empty declaration without attacks or spend. All 13 placed models and the reserved vehicle "
                      "are intact. Four Fixed cards, 1 CP and 0 VP each. A's Deep Strike or End Shooting unanswered.")
                return
            if argv[0] in PAIR_SCOUT_SUBSET_STOPS:
                verify_pair_scout_subset(json.loads(path.read_bytes()), argv[0])
                route, subset = PAIR_SCOUT_SUBSET_STOPS[argv[0]]
                positions = "first and fifth" if len(subset) == 2 else "first, third and fifth"
                print("PASS - both histories confirm A's direct Scout move and two holds "
                      f"({route[2]}), B's free Fire Overwatch decline, four Fixed cards, 1 CP and 0 VP each. "
                      f"A declared the {positions} of five eligible Normal rifles in issued order against B's Scouts. "
                      f"Core selected the sole target. A has {len(subset)} unanswered weapon groups. No dice rolled.")
                return
            if argv[0] in PAIR_DECLARE_STOPS:
                verify_pair_declare(json.loads(path.read_bytes()), argv[0])
                print("PASS - both histories confirm five direct Scout paths, eight unchanged poses, "
                      f"the reserved vehicle, two holds ({PAIR_DECLARE_STOPS[argv[0]][2]}), "
                      "B's free Fire Overwatch decline, A's Scouts and Normal Shooting, four Fixed cards, "
                      "1 CP and 0 VP each. Five distinct rifles declared against B's Scouts, one automatic "
                      "target and five unanswered weapon groups for A. No dice rolled.")
                return
            if argv[0] in PAIR_SCOUT_TYPE_STOPS:
                verify_pair_scout_type(json.loads(path.read_bytes()), argv[0])
                print("PASS - both histories confirm A's Scout Normal Move and two holds "
                      f"({PAIR_SCOUT_TYPE_STOPS[argv[0]][2]}), B's free Fire Overwatch decline, A's Scout selection "
                      "and Normal Shooting completed without attacks. Five Scouts moved, eight other poses unchanged, "
                      "the vehicle reserved, four Fixed cards, 1 CP and 0 VP each. A's choice of Deep Strike or "
                      "completion skipping Deep Strike remains unanswered.")
                return
            if argv[0] in PAIR_NORMAL_ROUND_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 16, pair_stop=argv[0], checkpoints=collect_overwatch(saved))
                print("PASS - both histories confirm A's Scout Normal Move and two holds "
                      f"({PAIR_NORMAL_ROUND_STOPS[argv[0]][2]}), B's Scout hold, two free Fire Overwatch declines, "
                      "both skipped Shooting phases, five verified Scout paths, eight unchanged poses, "
                      "the reserved vehicle, four Fixed cards, 3 CP and 0 VP each and A's unanswered "
                      "round-two Movement choice.")
                return
            if argv[0] in PAIR_END_STOPS:
                verify_pair_end(json.loads(path.read_bytes()), argv[0])
                print("PASS - both player histories confirm ten Fire Overwatch declines, ten skipped Shooting phases, "
                      "14 placed models, four Fixed cards, 10 CP each and a 0-0 draw in round five.")
                return
            if argv[0] in PAIR_ARRIVAL_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 23, pair_stop=argv[0], checkpoints=collect_overwatch(saved))
                path_kind = ("reselection after a recorded rejection" if PAIR_ARRIVAL_STOPS[argv[0]][0] == DEEP
                             else "direct placement")
                print(f"PASS - both histories confirm A's round-two Ingress ({path_kind}), the vehicle at (7, 57, 0), "
                      "14 placed, zero in reserve, four Fixed cards, 3 CP and 0 VP each "
                      "and B's unanswered Fire Overwatch.")
                return
            if argv[0] in PAIR_SECOND_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 21, pair_stop=argv[0], checkpoints=collect_overwatch(saved))
                print("PASS - both histories confirm A's Scout Normal Move and two holds "
                      f"({PAIR_SECOND_STOPS[argv[0]][2]}), B's Scout hold, two free declines, both skipped Shooting "
                      "phases, then A's round-two Scout and Deep Strike holds. Five Scouts remain moved, eight other "
                      "poses unchanged, four Fixed cards, 3 CP and 0 VP each. A's reserve vehicle action is unanswered.")
                return
            if argv[0] in PAIR_B_NORMAL_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 14, pair_stop=argv[0], checkpoints=collect_overwatch(saved, stop_at_a=True))
                print("PASS - P4-B-NORMAL495 both histories confirm A's three holds, B's free decline, "
                      f"A skipping both shooters and B moving five Scouts {PAIR_B_NORMAL_STOPS[argv[0]][2]} along -X. "
                      "Eight unchanged poses, one reserve, four Fixed cards, 2 CP and 0 VP each. "
                      "A's Fire Overwatch is unanswered.")
                return
            if argv[0] in PAIR_B_NORMAL_END_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 16, pair_stop=argv[0], checkpoints=collect_overwatch(saved))
                print("PASS - P5-B-NORMAL-END495 both histories confirm A's three holds, "
                      f"B moving five Scouts {PAIR_B_NORMAL_END_STOPS[argv[0]][2]} along -X, "
                      "two free Fire Overwatch declines and both skipped Shooting phases. "
                      "Eight unchanged poses, one reserve, four Fixed cards, 3 CP and 0 VP each. "
                      "A's unanswered round-two Movement choice.")
                return
            if argv[0] in PAIR_ROUND_STOPS:
                saved = json.loads(path.read_bytes())
                verify(saved, 16, pair_stop=argv[0], checkpoints=collect_overwatch(saved))
                print(f"PASS - P5-PAIR-ROUND495 both histories confirm A's holds ({PAIR_ROUND_STOPS[argv[0]][2]}), "
                      "B's Scout hold, two free Fire Overwatch declines, both skipped Shooting phases, "
                      "empty Charge and Fight phases, four Fixed cards, no draw, 13 unchanged poses, "
                      "the reserved vehicle, 3 CP and 0 VP each and A's unanswered round-two Movement choice.")
                return
            if argv[0] in PAIR_STOPS:
                verify(json.loads(path.read_bytes()), 10, pair_stop=argv[0])
                label = "P4-PAIR-ORDER495" if argv[0] in PAIR_ORDER_STOPS else PAIR
                print(f"PASS - {label} both histories confirm four active Fixed cards, no Tactical draw, "
                      f"three selections and holds in order ({PAIR_STOPS[argv[0]][2]}), 13 unchanged poses, "
                      "the reserved vehicle, 1 CP and 0 VP each and B's unanswered Fire Overwatch on A's turn.")
                return
            if argv[0] in (*draw_modes, *keep_modes):
                fixed = argv[0] in ("--verify-fixed-draw", "--verify-fixed-keep")
                keep = argv[0] in keep_modes
                holds = argv[0] == "--verify-tactical-holds"
                verify_draw(json.loads(path.read_bytes()), fixed=fixed, keep=keep, holds=holds)
                actor, opponent, cp = ("B", "A", 2) if fixed else ("A", "B", 1)
                if holds:
                    print("PASS - both histories confirm A's draw and two retained Tactical cards, B's Fixed cards, "
                          "both free declines, Scouts first and all three holds in the same order, 13 unchanged poses, "
                          "the reserved vehicle, 1 CP and 0 VP each and B's unanswered Fire Overwatch on A's turn.")
                    return
                if keep:
                    print(f"PASS - both histories confirm one draw for {actor}, two retained Tactical cards, "
                          f"{opponent}'s Fixed cards, both free declines, 13 unchanged poses, the reserved vehicle, "
                          f"{cp} CP and 0 VP each and {actor}'s unanswered first Movement choice.")
                    return
                print(f"PASS - both histories confirm one draw for {actor}, two active Tactical cards, "
                      f"{opponent}'s Fixed cards, 13 unchanged poses, the reserved vehicle, "
                      f"{cp} CP and 0 VP each and no further answer.")
                return
            fixed = argv[0] in FIXED_STOPS
            count, message = (FIXED_STOPS if fixed else STOPS)[argv[0]]
            verify(json.loads(path.read_bytes()), count, fixed=fixed)
            print(message)
    except (OSError, http.client.HTTPException, ValueError, KeyError, TypeError, IndexError, AttributeError,
            EOFError, getpass.GetPassWarning, RuntimeError, OverflowError, StopIteration) as error:
        raise SystemExit("P4 RD495 failed - " + type(error).__name__) from None


if __name__ == "__main__":
    run(sys.argv[1:])
