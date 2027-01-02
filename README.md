# Warhammer 40k Unreal client

Develop on [the newest Core contract](docs/plans/unreal-migration-plan.md#frontier-first). Select `-CoreVersion 49.6.0` explicitly on Windows or `--core-version 49.6.0` in Python. Older profiles serve compatibility and diagnosis. The current launcher default is temporary.

Use [49.6.0 for setup, Remain Stationary, Normal Move and Advance](docs/plans/unreal-migration-plan.md#p2-advance--issued-advance-paths-on-core-496) or 49.5.0 for longer gameplay. Omit the version for the 49.4.0 default and delayed setup observer. See [active Core profiles](docs/development/core-startup.md). Keep sessions on their original Core. Instructions for 49.3.0 or older require the historical client and launchers.

In Movement, **Show on board** highlights a deployed unit and **Inspect reserve** shows an unplaced unit. Neither spends an action. Select **Submit now** on the unit to get its actions from Core. On 49.6.0 choose **Remain Stationary**, **Normal Move** or ordinary **Advance** when offered. Other movement modes and reserve arrival are preview only.

Selecting **Advance** sends the choice to Core immediately. Check the settled roll bonus above the path rows. The bonus is added movement in inches. Core checks the full move. Editing the draft does not reroll the dice.

For either path action, set a destination in inches and facing for each model. Use **Pick end** or enter coordinates. Add optional waypoints in travel order for circular bases. Review the paths, edit as needed, then confirm once. Core checks the move. If it records a violation and issues a new request, check the message and review fresh paths. If the outcome is unknown, reconcile before trying another move. Handing off clears the draft.

To leave a unit in reserve, select the unit and choose **Remain Stationary** if Core offers it. If [Fire Overwatch](docs/plans/unreal-migration-plan.md#p2-exit--from-movement-to-the-first-shooting-choice-on-496) interrupts Movement, hand off to the indicated player. **Decline Fire Overwatch** passes the opportunity immediately without spending CP. This preview only supports declining. Refresh and hand off as prompted.

In [either player’s Shooting phase](docs/plans/unreal-migration-plan.md#p2-shooterb--share-shooting-choices-and-show-the-next-round-on-496), inspect the available units and choose **Submit now** for the one you want. Choose a shooting type when offered. **End Shooting** immediately skips the units listed on that button. Core can finish Shooting without attacks. Weapon declarations are still pending.

When Core asks B to [draw Tactical missions](docs/plans/unreal-migration-plan.md#p2-drawb--answer-the-following-tactical-draw-on-496), hand off to B. Check the count on the draw button and choose **Submit now** once. Open **Session** to review both players’ disclosed missions. A can read public titles while B’s private prompt stays hidden.

If B sees [When Drawn](docs/plans/unreal-migration-plan.md#p2-whenb--answer-following-when-drawn-choices-on-496), choose one of the displayed answers for the named mission. Core may offer Keep, Shuffle or Discard. Wait for the updated hand. Answer again only if Core presents another choice.

If B draws [a mission with an objective or unit choice](docs/plans/unreal-migration-plan.md#p2-selectb--share-objective-and-unit-choices-on-496), follow the actor shown in **Action**. For A Tempting Target, hand off to A to select an offered objective for B. For Beacon or Burden of Trust, B selects a listed unit or chooses **Skip** when available. Wait for Core to confirm each answer. Check **Session** for the assignments visible to the current player. The guard decision count includes skips. Review the listed assignments to see which objectives have guards.

On 49.6.0 either player can [replace a Tactical mission or decline](docs/plans/unreal-migration-plan.md#p2-ordersb--share-tactical-payments-and-declines-on-496) when offered. New Orders shows the base CP cost. A separate replacement offer has its own price. Each button submits immediately. Check the updated balance, discarded cards and payment history in **Session** before answering another request. [Core #925](https://github.com/SobolGaming/Warhammer_40k_AI/issues/925) tracks a missing Beacon choice after a paid draw.

On [B’s Movement turn](docs/plans/unreal-migration-plan.md#p2-moveb--reuse-movement-on-the-following-turn-on-496), select an offered unit and use the same Movement controls. If A gets Fire Overwatch, hand off to A to review it. After a decline, follow the next prompt. When prompted, hand back to B to choose a shooter and type or to end Shooting. If Core offers mission actions before unit selection, the acting player can inspect the issued choices. Those actions are read-only for both players. Open **Session** to review the cards and costs after moving.

At [the next Movement turn](docs/plans/unreal-migration-plan.md#p2-roundmove--reuse-movement-across-rounds-on-496), hand off to the indicated player and refresh. Check the new round in the player header. Use the same Movement controls for the units Core offers. A reserve unit can show **Ingress** as a preview. If **Remain Stationary** is offered, you can choose it to leave that unit in reserve. Decline Fire Overwatch as the responder if offered. At [Shooting](docs/plans/unreal-migration-plan.md#p2-roundshoot--reuse-finite-shooting-across-rounds-on-496), check the player and round. Match the unit ID in the roster to the current offer. Both squads may display **CORE Intercessor-like Infantry**. Inspect the highlighted models and choose the unit, then select an offered shooting type. **End Shooting** lists the units that would be skipped. Follow the next request from Core. A mission action, weapon declaration or subsequent Tactical draw remains read-only. Only the actor sees its details. At a declaration, Core has accepted the shooting type. No weapons or targets have been submitted.

This C++ client presents the game state supplied by the separate Python Core. The internal preview supports a Windows Development Game package and an Unreal Editor launch. Players can create a session, choose secondary missions, inspect the public roster, hand off to another local player and reopen an active or completed game on a running service.

The [battle header](docs/development/p2-battle-turn.md) distinguishes who is viewing the game from whose turn it is and who must act. For example, **PLAYER A / R1 / TURN B / ACT A** means A is looking at the board and has a decision during B’s turn in round one. When the current decision cannot be verified, use the Action panel and refresh.

To [return to the player menu](docs/development/p2-return-start-494.md), open **Session**, copy the session ID privately and choose **Return to start**. Keep the Core server running. Enter the ID and select **Open existing session** for A or **Open as B** for B to resume. You can also create another game. Finish any open draft first or discard it with Refresh. Wait for pending requests and resolve uncertain submissions before leaving.

To [create a Two Warlords game](docs/development/p2-warlord-preset-494.md), launch the player client with `-CoreVersion 49.4.0`. Scroll below **Open as B** and choose **Two Warlords**. Keep Layout B for the original game or [select Layout C](docs/development/p2-warlord-fields-494.md) to deploy from the west and east. Check the battlefield, both detachments, the server and points before choosing **Confirm and create**. The following deployment example uses B. Choose Fixed missions, skip reserves for both armies, deploy B then A and resolve the Coterie pledge first. The original **Create a game** still starts the Scout matchup.

In the [Coterie pledge game](docs/development/p5-pledge-quantity-494.md), enter the number of enemy units you pledge to destroy this round. Zero is a valid pledge. Check the Warlord and amount before you confirm. Cancel returns to editing. Core issues the next decision.

After that pledge, the [Punishment choice](docs/development/p5-punishment-494.md) names the enemy Warlord as the fallback target. Selecting it sends the choice immediately. Pass to B for the next decision.

B can then [choose an ability mode](docs/development/p5-command-ability-494.md) for Fulgrim during A’s Command phase. Read the source, check the mode and submit once. Hand back to A when the offer changes.

A can then [review Unshakeable Opponents](docs/development/p5-command-stratagem-494.md). Both Warlords are called Fulgrim. Check the owner, unit ID and 1 CP cost before confirming. Declining is free. Core can offer the stratagem again later in the same phase. Each offer requires a new choice.

For [B’s Normal Scout declaration](docs/development/p5-b-shooting-494.md), B takes the turn after A moves the Scouts into range and ends Shooting. Select B’s eligible rifles, review the physical positions and confirm once. Leave the next group choice unanswered for the check.

After [declaring two rifles](docs/development/p5-b-order-494.md), B can pick the first weapon group by bearer position. Choosing the group sends it immediately. Check the hit roll before answering the reroll offer.

**[Strategic Reserves squads](docs/development/p4-reserve-squad-494.md)** on Core 49.4.0 can enter directly in round two when Core offers only Strategic Reserves. Select the unit and **Ingress**. Pick or type a ground position and facing for each of the two to five circular models, check the preview and confirm once. Core checks the edge distance and group placement.

**[Group arrivals](docs/development/p4-reserve-arrivals-494.md)** verify a three-model group from Strategic Reserves in round two of a 49.4.0 game. Select an offered method, enter positions and facing in the order shown, then review and confirm once. Core decides whether the group can arrive.

**[Reserve arrival methods](docs/development/p4-reserve-method-494.md)** on Core 49.4.0 let you choose Deep Strike or Strategic Reserves when Core offers both for a supported group. Choose before entering positions. Switching methods clears the positions and facing values.

**[Tactical discard privacy](docs/development/p5-tactical-privacy.md)** applies on 49.4.0. If discarding a card could reveal a private choice, the client disables the affected options. You can still keep the cards in New Orders and at the end of Command. A discard-only request with no safe options will remain blocked. This cannot protect games played through other clients.

**[End of Command](docs/development/p5-mission-replace-494.md)** can offer a separate 1 CP replacement under the Event Companion pack. Choose **Keep both missions** for free to enter Movement in the prepared game. Use disposable local games and avoid both paid redraws while [Core #877](https://github.com/SobolGaming/Warhammer_40k_AI/issues/877) remains unresolved. A discarded card’s event can contain a choice hidden in the opponent’s card view.

**[New Orders on Core 49.4.0](docs/development/p5-new-orders-494.md)** names the Tactical mission you would replace and shows the 1 CP base cost. **Keep both missions** declines New Orders for free. A separate replacement offer can appear at the end of Command. Each button submits immediately.

**[Tactical missions on Core 49.4.0](docs/development/p5-tactical-draw-494.md)** let the acting player draw the number of cards offered in Command. The button submits immediately. The header lists your active Tactical cards. For full titles open Session. A new choice can follow the draw, depending on the cards.

**[Frenzied Resilience](docs/development/p5-frenzied-resilience.md)** shows A the attacker, defending unit and 2 CP base cost after B selects the vehicle as a target. Choose the paid defense or decline. Core handles payment and damage. Hand off to B to inspect the first hit roll.

**[Ordered Retreat](docs/development/p4-ordered-retreat.md)** lets A select Fall Back after both vehicles survive the first Fight. Enter one destination and facing, review the direct path and confirm it. Core validates the move. For the same single-vehicle setup, [Desperate Escape](docs/development/p4-desperate-escape.md) adds a Hazard Roll and may trigger Battle-shock. Review the risk and the exact mode before confirming. Core resolves the outcome. Multi-model Fall Back remains unavailable.

**[End of turn scoring order](docs/development/p5-score-order.md)** lets B choose whether Outmanoeuvre or fixed Bring It Down resolves first when both are due after the Fight. Core handles the scoring. The [public points display](docs/development/p5-public-points.md) above the mission shows both players’ command points (CP) and victory points (VP). It clears while a view reloads or changes hands.

**[Use Counteroffensive on Core 49.4.0](docs/development/p5-counteroffensive-use-494.md)** with the eligible Lord of Skulls. Review the target and 2 CP cost, then cancel or confirm once. The client waits for Core to spend the points and issue the next action.

**[Decline Counteroffensive on Core 49.4.0](docs/development/p5-counteroffensive-494.md)** after the opposing Lord of Skulls fights. A can inspect the eligible vehicle, decline the response without spending 2 CP and continue to Remaining Combats. Target submission is limited to the reviewed 2 CP response above.

**[Counteroffensive diagnostic on 49.3.0](docs/development/p5-counteroffensive.md)** shows the eligible vehicle and CP price after the enemy fights. This earlier Core blocks the documented decline. Test once in a disposable game and expect the reaction to remain open. See [Core #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868).

**[Paid invulnerable save](docs/development/p5-melee-save.md)** shows A's original save roll, paid replacement, Core result and cost on the verified Strike route. Refresh or handoff clears the result.

**[Return attack and ongoing Consolidation](docs/development/p5-return-fight.md)** lets A activate a surviving fighter, declare melee attacks and review staying in place for both players in ongoing combat. The next choice comes from Core after the Fight.

**[Consolidate in place](docs/development/p4-fight-consolidate.md)** lets B review, edit, cancel and confirm staying in place after destroying the other vehicle. Movement toward an objective is still unavailable.

**[Defender saves and damage](docs/development/p5-melee-damage.md)** covers keeping the last save and inspecting the vehicles after damage. Select a placed model in battle to see its remaining and starting wounds where available.

**[Melee wound re-roll](docs/development/p5-melee-reroll.md)** shows B’s paid replacement and the result recorded by Core when A has invulnerable saves. Hand off to A for the defender’s save die, price and choices.

**[Hit result and wound offer](docs/development/p5-fight-wound.md)** distinguishes the last recorded hit from the pending die. After B keeps an offered hit roll, the HUD can show Core’s hit, miss or critical hit alongside the next hit or first wound offer.

**[Melee hit roll](docs/development/p5-melee-hit-roll.md)** shows the fighter, one offered D6 and the quoted Command Re-roll price. Decline once to keep the first die and inspect the next offer.

**[Melee declaration](docs/development/p5-melee-declaration.md)** lets B choose one profile on a single weapon against one engaged enemy, edit the draft and confirm all its attacks. The live check uses Strike and stops at A’s defensive choice or B’s first hit re-roll offer.

**[Apoplectic Clarity](docs/development/p5-selected-fighter.md)** shows the selected friendly fighter, the base cost and the modifiers Core allows the attacker to ignore this phase. Decline to continue to the melee declaration. This check ends before assigning attacks.

**[Fight activation](docs/development/p5-fight-activation.md)** lets B preview the first normal fighter using **Show on board** or by clicking the vehicle. Only **Submit now** selects it. Expect another stratagem prompt before melee attacks.

**[Hack and Slash](docs/development/p5-fight-stratagem.md)** shows B the friendly unit, 1 CP base cost and melee AP effect before choosing a fighter. Decline to preserve command points and continue to the normal Fight activation.

**[Pile In](docs/development/p4-fight-pile-in.md)** lets each player review a direct path toward the other vehicle or choose **Review staying in place**. Confirm to send either choice. Cancel clears the draft. This first Fight example covers one model per side and the standard three-inch limit.

**[Battle-shock result](docs/development/p5-battle-shock-result.md)** shows B the two dice, modifier, total, Leadership and pass or fail after using Terror of Khorne against A in the first Fight phase. Read it before refreshing or handing off. The next player gets a fresh view.

**[Two Terror of Khorne targets on 49.4.0](docs/development/p5-fight-pair-494.md)** lets B choose one of two enemies for a Battle-shock test at −1. Choose **Do not use this ability** to skip the test. Each button submits immediately. Check the roll against the chosen enemy before handing off to A.

**[Fight start](docs/development/p5-fight-start.md)** shows which unit can use Terror of Khorne and which enemy would take a Battle-shock test at -1. Selecting the enemy sends the choice immediately. In the two-vehicle game B can use the ability, then hand off for A’s own choice during B’s turn.

**[Two Crushing Impact choices on 49.4.0](docs/development/p5-impact-pair-494.md)** identifies both enemies and the friendly model that just charged. Match each numbered button to the enemy above it. Either paid choice has a base cost of 1 CP. Choose **Decline (free)** to skip both. Each button submits immediately.

**[Crushing Impact](docs/development/p5-crushing-impact.md)** shows the charging unit and model, the enemy and the base CP cost for one post-Charge offer. Submit now sends the selected option immediately. Declining in the two-vehicle example starts Fight with a Terror of Khorne choice.

**[Decline a Charge Move on Core 49.4.0](docs/development/p4-charge-decline-494.md)** after committing a target in the two-vehicle game. B can plan the ordinary move or review a decline. Confirming the decline leaves the charger in place without Fights First from this charge. Cancel only clears the local draft.

**[Two Charge targets on 49.4.0](docs/development/p5-charge-pair-494.md)** shows each reachable enemy and distance alongside the settled roll and movement limit. Choose one, both or decline when offered. Each button submits immediately. For a single rectangular ground vehicle, open [Charge Move](docs/development/p4-charge-pair-494.md), check every committed enemy and the limit, then review a path. Cancel to discard the draft or confirm once to move. Core checks the path. When no target is mandatory, use [Review decline](docs/development/p4-pair-decline-494.md) to stay in place instead. Confirming a decline sends your choice without a path and gives no Fights First from that charge. If Core offers [Heroic Intervention](docs/development/p5-heroic-decline-494.md) to A, A can review and decline for free. In round two, A can inspect the [Blessings pool and dice costs](docs/development/p5-blessings-pool-494.md) before choosing a Blessing. Submit now sends the selected option immediately. If A chooses No Blessing, hand off to [inspect B’s own dice](docs/development/p5-blessings-second-494.md) while A’s turn continues. To [choose Unbridled Bloodlust](docs/development/p5-blessing-choice-494.md) alone, use its single row. Wait for Movement, then hand back to A. In the three-model scenario, A can instead [review Into the Fray](docs/development/p5-heroic-paid-494.md) with Khârn for 2 CP. Confirming asks Core to apply the stratagem. In the resulting [charging-unit choice](docs/development/p5-heroic-charge-494.md), Show on board highlights Khârn. Confirm Charge selects him and Core rolls. Check the capped result before refreshing or handing off. Use a disposable game.

**[Charge target](docs/development/p5-charge-target.md)** shows the charging unit, final roll, movement limit and distance when Core offers one target and a decline. Choose the target to continue to the Charge Move request. For one ordinary ground model, [Charge Move](docs/development/p4-charge-move.md) carries that committed target into the path editor. Check the limit, enter the endpoint and facing, then review the pink preview. Confirm once to send the path. Cancel clears the local draft and leaves the request pending. Core 49.3.0 [rejects a no-move submission after target selection](https://github.com/SobolGaming/Warhammer_40k_AI/issues/867).

**[Charge roll](docs/development/p5-charge-roll.md)** shows the unit, both dice, their pending total and the CP cost when Core offers Command Re-roll. Decline to keep the roll. In the two-vehicle game, if that roll misses and play passes to the opponent’s Movement phase, [Missed Charge](docs/development/p5-charge-miss.md) shows the charger and settled dice until refresh or handoff. Command Re-roll replaces both dice together, without a second die selection.

**[Choose a charging unit](docs/development/p5-charge-selection.md)** previews an eligible ground unit on the board. Click its token to locate the matching choice, then submit once to select the unit. Completing Charge skips the remaining units. Core determines the roll and any later target choices.

**[Attack roll result](docs/development/p5-attack-outcome.md)** shows which die you replaced, its old and new face, the roll total and the attack count Core recorded. The two totals can differ because Core applies weapon rules. The summary covers one gathered weapon at the first pool. It clears on refresh, handoff or the next action. If the event history is unavailable, check the current action. An accepted selection remains accepted.

**[D3 attack count](docs/development/p5-d3-attack-count.md)** shows the Forgefiend’s pending face, total and offered cost before you decide whether to spend a Command Point. The roll belongs to the current weapon. Core gathers the final number of attacks later.

**[Attack count re-roll](docs/development/p5-attack-count-reroll.md)** shows the affected unit, both dice, the pending total and Core’s CP cost for a supported 2D6 shooting roll. **Command Re-roll** submits the choice immediately. Core may offer a cost modifier before spending CP. When the re-roll is granted, [choose one die privately](docs/development/p5-attack-die.md). Die 1 and Die 2 show their current faces. Choose by position even if both show the same number. The selected die can roll the same number again. **Decline Stratagem Window** leaves the roll unchanged.

**[Weapon group order](docs/development/p5-weapon-order.md)** lets the shooter choose which weapon resolves first. When two supported groups are pending, check the target and select **Resolve Skullhurler** or **Resolve Ichor cannon**. The button submits immediately. Core rolls the attack count for that weapon and may offer a Command Re-roll.

**[Goaded to Fury](docs/development/p4-goaded-to-fury.md)** is B’s reaction after the Rangers shoot at the Forgefiend. Check the price before choosing the stratagem. Payment spends 1 CP immediately. Core then offers a Surge distance and target. Payment alone leaves the Forgefiend in place.

**[Forgefiend Surge](docs/development/p4-forgefiend-surge.md)** lets B choose the offered Ranger target, review an oval endpoint and submit one direct path. The HUD shows the rolled distance. Core checks the approach and resolves the move.

**[Ranger long rifle](docs/development/p5-ranger-rifle.md)** shows all ten weapons when only one rifle can reach the Forgefiend. Check the Ranger’s model ID and the target. Review the exact weapon copy before choosing **Confirm shot**. The other nine weapons show Core’s reason for excluding them.

**[Three-weapon shooting](docs/development/p5-physical-weapons.md)** lets you choose any of three eligible weapons against one target. Check the number beside each weapon to distinguish identical copies. The review lists them in inventory order, even when you selected them in a different order.

**[Two-weapon shooting](docs/development/p5-shooting-multiple.md)** lets you choose either or both legal Normal weapons against one target between two single-model units. Select at least one weapon in **Action**, choose **Review selected**, then **Confirm shooting**. **Cancel** returns to editing. **Refresh** or **Hand off** clears the draft. Core chooses the next decision.

**[Assault shooting](docs/development/p5-assault-squad-494.md)** on Core 49.4.0 covers the five-model Scout squad after an Advance when B declines Fire Overwatch. Choose Assault if Core offers it. Select the rifles by position, review each copy marked **Assault** and confirm once. For [Assault weapon order](docs/development/p5-assault-order-494.md), check the bearer positions, attack counts and separate visibility and range counts. Choose **Submit now** to fire the selected rifle immediately. Core offers A the first hit re-roll in the two-rifle test.

With [Fixed Cleanse](docs/development/p5-cleanse-494.md) on 49.4.0, A’s Scouts can receive a choice at Expansion Objective 1 before the shooter selection. **Continue to shooting** skips Cleanse for this opportunity. The separate **Start Cleanse** button selects the action. With only these Scouts deployed, Core 49.4.0 returned [HTTP 409](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881) on Start Cleanse. Choose Continue for this route. To [start Cleanse](docs/development/p5-cleanse-start-494.md), deploy the strategic vehicle as well. With the vehicle available to shoot, Core can record the Scouts’ mission action and offer the vehicle as the sole shooter.

**[Normal Scout shooting](docs/development/p5-normal-squad-494.md)** on 49.4.0 covers the opening turn after B declines Fire Overwatch. Choose A’s Scout squad and Normal shooting. Select the bolt rifles by position, check the physical copies on review, then choose **Confirm shooting**. With [two to four eligible rifles](docs/development/p5-short-squad-494.md), select any of the available copies or hold fire. When [all five are eligible](docs/development/p5-full-squad-494.md), you can review all five together or choose a subset. When [only one Scout rifle can fire](docs/development/p5-solo-scout-494.md), it still starts unchecked. Select it explicitly to fire. Out-of-range rifles stay visible with their reason. Use [Show bearer](docs/development/p3-rifle-inspection.md) to see a Scout on the board, or click a Scout to find its rifle row. Inspection leaves the firing choices alone. To skip all shots, use **Review holding fire** and confirm separately. When there is only one group, Core can select it automatically. The two-rifle declaration test stops at A’s choice of which weapon group resolves first. With [five Normal Scout groups](docs/development/p5-full-order-494.md), scroll to compare all five positions before choosing the first rifle. For a [two-rifle volley](docs/development/p5-normal-volley-494.md), keep each die in turn and pass the screen when the defender must save or allocate damage. Check the defender’s position before choosing a model. For [Normal Scout weapon order](docs/development/p5-normal-order-494.md), check the position and the visible and in-range counts on each rifle. **Submit now** fires that rifle immediately. Core handles the rolls and offers A a Command Re-roll in the two-rifle test. For [Scout hit dice](docs/development/p5-normal-hit-494.md), check the attack number and current die. **Keep die** leaves the first roll unchanged at no cost. The next offer is for the second roll even when its face matches the first. After [keeping the second die](docs/development/p5-second-hit-494.md), check the roll name and attack number. A wound die belongs to the attack that hit. When both attacks miss, Core can automatically start the remaining rifle with another hit die.

**[Normal shooting declaration](docs/development/p5-normal-declaration.md)** supports a single legal weapon and a single opposing target between two single-model units. Check the shooter, target and weapon under **Action**. Choose **Review**, then **Confirm shot** to send once. **Cancel**, **Refresh** and **Hand off** discard the review. Core determines which weapons are available and issues the next decision.

To skip all attacks from a selected Normal shooter, choose **[Review holding fire](docs/development/p5-hold-fire.md)**. Check the shooter before choosing **Confirm hold fire**. This completes that unit’s declaration without firing. **Cancel** takes you back to your weapon choices. Clearing all the checkboxes alone cannot send a declaration.

[Path of the Outcast](docs/development/p4-ranger-reaction.md) lets the reacting player choose one offered Ranger squad or decline. The HUD shows the distance Core supplied after an enemy Normal Move. Choosing the Rangers opens a [path request](docs/development/p4-ranger-path.md). Use the [full ID under each model number](docs/development/p3-ground-model-ids.md) to match the rows to the board inspector. For up to five ordinary placed members, enter a destination for each model, review the ground paths and confirm once. Use a disposable session to try it.

[Player markings](docs/development/p3-owner-markings.md) use the deployment colors. A’s models are cyan with one stripe. B’s are orange with two. Zoom in to see small marks. The colors stay with the owner during handoff. Green highlights a selection and leaves the stripes visible.

[Point at a model](docs/development/p3-board-hover.md) to see its ID, owner and position in inches. To compare it to a different model, click the first model and point to the second. The inspector keeps the selected model. Moving away closes the temporary readout. [Hover over a gold objective](docs/development/p3-objective-hover.md) to read its ID, role, position and diameter. A model in the same spot takes priority. The marker role does not indicate which player controls it.

[Battle Focus](docs/development/p4-battle-focus.md) shows the Rangers’ two Normal Move grants and the option to decline. Check the token cost before selecting a grant. One Battle Focus token buys Flitting Shadows. Continue with [five direct Ranger paths](docs/development/p4-flitting-shadows.md). For this check, decline Outcast Ambush separately and stop at the shooting unit choice.

**[Swift as the Wind](docs/development/p4-swift-as-the-wind.md)** spends one Battle Focus token to add 2 inches until phase end. Choose the grant for the Rangers, review five direct paths and confirm the Normal Move. In the example game, B gets Fire Overwatch next.

Use **Session → Show zones** to check [deployment boundaries](docs/development/p3-deployment-zones.md). The player key matches A’s cyan outline and B’s orange outline. Toggle them separately from the grid. It supports rectangles and [L-shaped deployment zones](docs/development/p3-stepped-zones.md) with non-overlapping bounds and no cutouts. It clears on session updates. Core checks placement.

Use **Session → Advisory grid** for a [one-inch or five-inch grid](docs/development/p3-board-grid.md). It starts off and clears on refresh, submission or handoff. Zoom in if the lines are too close to display. The grid never snaps model positions or paths.

The [placed roster and model inspector](docs/development/p3-placed-names-494.md) show the visible unit name when Core provides it. Check the owner and current ID to distinguish two units with the same name. A missing name leaves the ID available.

In a live 49.x game, scroll down in **Session** to review [recent turn-end awards](docs/development/p5-turn-awards-494.md) for Outmanoeuvre and fixed Bring It Down. The header shows Core’s running totals. The list only covers disclosed events for these two missions.

**[Roster focus](docs/development/p3-roster-focus.md)** lists the visible placed units above the original army selections. Click a row to inspect a model. When Core offers the squad for Movement, its Action entry and models highlight together. Inspecting is local. Use **Submit now** to choose the unit. The same list appears beside the board in wide windows. While choosing a Movement unit, inspect [offered reserves](docs/development/p3-reserve-focus.md) from either panel to check their model IDs. These units have no board position. Focus clears any previous model highlight and sends no command.

**[Use Insane Bravery](docs/development/p5-bravery-payment-494.md)** on Core 49.4.0. B can review a 1 CP response for the lone wounded Leader or [decline for free](docs/development/p5-insane-bravery-494.md). On acceptance Core deducts the command point and passes the test automatically.

**[Respond to Rapid Ingress](docs/development/p5-rapid-ingress-494.md)** on Core 49.4.0. With A’s vehicle still in reserve at the end of B’s Movement, Core may ask A which reaction to handle first. Select Fire Overwatch and decline it. When Rapid Ingress opens, A can review the free decline, cancel or confirm it. In a disposable match with one reserve vehicle, A can also [confirm the vehicle for 1 CP](docs/development/p5-rapid-target-494.md). The [Rapid Ingress placement editor](docs/development/p5-rapid-placement-494.md) opens after payment. Review a point, confirm it once and check the outcome. If Core records an invalid point and returns a new request, correct the point without paying again.

**[Fire after arriving from reserves](docs/development/p5-reserve-shooting-494.md)** on Core 49.4.0. After A’s Scouts have held fire, choose a reserve unit and Normal shooting when offered. Check each weapon’s position and availability. Select the weapon to fire, review the defender and confirm once. The carbine and heavy cannon examples use separate games and stop at the first reroll.

**[Play from setup through Movement](docs/development/p4-fresh-match.md)** uses the local starter game with both players choosing Fixed missions, two reserve declarations and one five-model deployment per player. Follow the Action panel and use Hand off whenever play changes sides. Use the guide for exact coordinates and verification. To [finish the opening turn](docs/development/p4-fresh-turn-494.md) on Core 49.4.0, use the second guide’s positions. Keep both reserves off the board, decline Fire Overwatch and finish Shooting without firing. To [play through round one](docs/development/p4-fresh-round-494.md), keep B’s Scouts stationary, decline as A and end Shooting as B. The next choice belongs to A in round two. To [finish this Fixed mission](docs/development/p4-match-494.md), bring on both reserves in round two, remain stationary, decline Overwatch and skip Shooting. Keep the server running to reopen the completed game. On a separate run you can [review a Normal Scout declaration after the arrivals](docs/development/p5-late-hold-494.md). If the Scouts hold fire, the other two units remain available. After skipping those units, the [Scout reply](docs/development/p5-scout-reply-494.md) shows B which of the three enemies is in range. Select a rifle and review the target before firing. Core resolves attacks, dice and any model losses. During B’s round-two Scout reply, [check the die](docs/development/p5-shooting-dice-494.md) before keeping a hit, wound or armour roll. For a [Deep Strike armour save](docs/development/p5-deep-save-494.md), read the attack number and die face before choosing whether to keep it. For a [Deep Strike defender](docs/development/p5-deep-allocation-494.md), choose the model by its position and current wounds. If Core asks A to [choose a defending Scout](docs/development/p5-scout-allocation-494.md), check the unit and position before submitting. The die shown earlier does not select a defender. If Core offers [two enemy squads](docs/development/p5-split-fire-494.md), choose a target for each rifle. Pick the other target to switch or click the same one to clear it. Review the assignments before confirming. If each enemy receives a shot, [choose the first target to resolve](docs/development/p5-target-order-494.md). Use **Show on board** to check the unit. **Submit now** sends your choice to Core. [Follow both attacks](docs/development/p5-split-outcomes-494.md) as Core advances to the other unit automatically once the first rifle finishes.

**[Live battlefield HUD](docs/development/p6-live-hud.md)** opens on the connection form. During play, use **Action** for the current choice, **Roster** for disclosed public information and **Session** for the ID, server details and command outcome. The inspector sits below the board in compact windows and beside it in wide windows. The top bar offers **Frame board**, **Refresh** and **Hand off**. Only the next player should select Ready.

**[Vehicle inspection](docs/development/p3-rectangular-hulls.md)** shows vehicles with centered rectangular supports at their projected size and orientation. Click a vehicle to inspect its support dimensions, facing and owner. Core determines the rules measurement footprint separately. Scroll down in the inspector to see the full details. Ordinary deployment, Normal Move and Charge Move also support a single rectangular vehicle under the conditions below.

For [models on a centered oval](docs/development/p3-oval-inspection.md), point inside the base to identify the model. Click it to inspect its full length, width and local rotation. During [ordinary deployment](docs/development/p4-oval-deployment.md) you can also position a single vehicle on an oval. Check the dimensions, facing and pink preview before you confirm. For a single placed oval model you can also [review a direct Normal Move](docs/development/p4-oval-normal-move.md). Check the pink destination and amber path, then confirm once. Other movement variants and redeployment of oval models remain separate.

**[Scout reserve setup](docs/development/p4-scout-reserve-setup.md)** lets you place a squad from Strategic Reserves during prebattle. Choose the reserve setup action and enter or pick each model’s position in your deployment zone. Review the pink markers and confirm once. Core checks the positions. The separate Scout move uses paths for models already on the battlefield.

**[Select a shooter](docs/development/p5-shooting-selection.md)** in Shooting. Use **Show on board** for a local preview when the unit is identified, then **Submit now** to select it. Choose the shooting type separately. The tested case uses Normal with no targets. Core completes the choice without attacks. Finishing the phase is a separate option. On Core 49.4.0, check [which units will skip Shooting](docs/development/p5-shooting-skip-494.md) before submitting it. This ends the phase immediately.

**[Find a Movement unit](docs/development/p3-movement-focus.md)** before committing a choice. Look for the location and model count beside a verified unit. Click **Show on board** or inspect one of your placed models. The whole squad turns green and its row says **Highlighted**. Click empty ground to clear. Only **Submit now** selects the unit in Core. Units in reserve or embarked have no board button.

**[Combat Disembark](docs/development/p4-combat-disembark.md)** starts from the Tactical editor. Choose **Switch to Combat**, review the mode and pose, then confirm. Core can reject Combat when Tactical is available. For an HTTP error without a receipt, reconcile before editing again. To try Tactical, change the mode yourself and review again.

**[Rapid Disembark](docs/development/p4-rapid-disembark.md)** supports a single passenger after the transport completes a Normal Move in round one. Select the passenger and Disembark. Check the transport and mode, choose the passenger’s position and facing, review and select **Confirm Rapid Disembark**. After success, follow Core’s next unit choice. The guide includes a game with another unit in reserve.

**[Tactical Disembark](docs/development/p4-tactical-disembark.md)** works for a single passenger aboard an unmoved transport in round one. Select the passenger and **Tactical Disembark**, pick or enter a point, enter facing and review. **Confirm Tactical Disembark** asks Core to place the passenger. A recorded rejection returns to unit selection. The linked guide prepares a disposable game with starting cargo.

**[Strategic Reserves](docs/development/p4-strategic-reserves.md)** supports one ordinary single-model arrival in round two. Select the unit and **Ingress**. Pick or enter its ground position, enter facing, review and select **Confirm Strategic Reserves**. Core checks the edge distance. If Core records a rejected placement and returns to unit selection, choose the unit and action again.

**[Deep Strike](docs/development/p4-deep-strike.md)** supports one ordinary round-two arrival. Choose the unit and **Ingress**, enter a ground position and facing for each model, review and select **Confirm Deep Strike**. After a recorded rejection, reselect the unit and Ingress to get a new request. The linked test setup uses an opposing army entirely in reserve so it can reach round two.

**[Use Fire Overwatch on Core 49.4.0](docs/development/p5-overwatch-use-494.md)** as B in the two-squad Scout game. Review the proposed shooter and 1 CP cost, then cancel or confirm once. Core decides if the shooter can fire. For [Snap Shooting](docs/development/p5-overwatch-volley-494.md), select one to four available Scout rifles by bearer and position. Select a rifle again to remove it. Review the chosen copies and target, then cancel or choose **Confirm Snap Shooting** once. The earlier activation paid for the reaction. With all four rifles declared, [choose the first rifle](docs/development/p5-overwatch-order-494.md) by position. Each button shows two attacks and separate counts of visible and in-range targets. **Submit now** sends that group immediately. With [two or three rifles left](docs/development/p5-overwatch-remaining-494.md), choose by position again. Core handles the last rifle automatically if the attack continues. Wait for the next request before acting. If A gets an [armour save re-roll offer](docs/development/p5-overwatch-armour-494.md), check the defending unit, die and cost. [Keep die](docs/development/p5-overwatch-keep-494.md) declines this re-roll without spending a point. [Command Re-roll](docs/development/p5-overwatch-reroll-494.md) spends 1 CP. Both buttons send a choice immediately. Wait for Core’s next request. On a single re-rolled armour save the Scout choice shows both faces. The new roll counts even if the value stayed the same. A second save can have the same face as the first. If Core asks you to [choose a defending Scout](docs/development/p5-overwatch-allocation-494.md), match the Scout to its board position in inches. Select its coordinates once to submit. Core resolves the save and any damage after the choice.

**[Decline Fire Overwatch on Core 49.4.0](docs/development/p5-overwatch-494.md)** to finish the reviewed end-of-Movement reaction. The responding player can decline once without spending CP. Refresh shows the next decision from Core. Declining makes no shooter proposal.

**The retired 49.3.0 game stopped at Fire Overwatch.** Core 49.3.0 offers a decline but rejects it with HTTP 400. The responder can [reproduce the error](docs/development/p4-overwatch-decline.md) in a disposable session. The client preserves the pending command. Target selection and continued play through this reaction remain unavailable.

**P4-MV2 adds [Advance](docs/development/p4-advance.md).** Choose an eligible placed unit and **Advance**. The header shows the bonus rolled by Core. Pick or type each destination, review the paths and choose **Confirm Advance**. An invalid path can require a fresh draft with the same roll. This preview handles an ordinary Advance with no reroll, special grant, override or modifier. For a [single rectangular or elliptical vehicle](docs/development/p4-vehicle-advance.md), review the displayed bonus and support dimensions and choose one destination and facing. Only a direct ground path is available.

For [ordinary deployment of one rectangular model](docs/development/p4-rectangular-deployment.md) in a mission with polygonal zones without cutouts, enter its center in inches and facing in degrees. Review the pink rectangle before confirming. Core checks the placement and supplies the next decision.

For [one rectangular model](docs/development/p4-rectangular-normal-move.md), **Normal Move** shows the size of its base in inches. Set a single destination and facing, check the rectangular preview, then confirm once. Waypoints remain available for circular bases.

**P4-MV1 adds [Normal Move](docs/development/p4-normal-move.md).** In the Movement phase select an eligible placed unit and choose **Normal Move**. Pick or type each destination, add optional waypoints and review the paths. **Confirm Normal Move** submits all models together. Core can record an invalid path and issue a new request. Check the error and start a new draft on that request. Special movement grants, attachments and split units remain outside this editor.

**P4-SC2 adds [Scout waypoints](docs/development/p4-scout-waypoints.md).** Add up to eight waypoints per model. Use **Pick X/Y** for a waypoint and **Pick end** for its destination, or type coordinates and facing. Review shows the route in amber. Leave waypoints empty to move directly.

**P4-SC1 adds a straight Scout move.** Choose the Scout Move offered by Core. Check the starting poses and distance, pick or type each destination and set its facing. Review the pink endpoints, then select **Confirm Scout move**. Core checks every path together. This first editor supports one unattached, unsplit unit of up to five placed circular models on the ground. See the [Scout walkthrough and packaged launch](docs/development/p4-scout-testing.md).

**P4-RD1 adds standard redeployment.** When Core offers redeployment, select a unit of up to five placed circular models. Pick or type every replacement position and facing. Review the pink markers alongside the current tokens, then choose **Confirm unit redeployment**. Core replaces the unit together. The [redeployment guide](docs/development/p4-redeployment-testing.md) provides a disposable game for this step. Reserve arrivals remain separate work.

**[Deploy an attached unit](docs/development/p4-attached-place-495.md)** in the Core 49.5.0 preview. Open the prepared layout 1 game as A. Enter positions for ten Bodyguards and the Leader or pick points on the board. Review all eleven models and confirm once. Both players can inspect the result.

**[Choose the first effect](docs/development/p5-attached-order-495.md)** in the same game. Hand off to B to resolve Strategic Commander or Shadow Form first. Core reports B’s current command points. Keep this client open through placement and both choices so it can verify each command.

**[Choose a Shadow Form](docs/development/p5-attached-form-495.md)** as B after either order. Choose Wreathed in Shadows, Pall of Despair or Shadow Lord. Core resolves the effects. Check A at 1 CP and B at 2 CP. A’s first Movement choice is read-only.

**P4-DEP3 adds board input for ordinary deployment of one to five models.** Start a game and follow the [five-model walkthrough](docs/development/p4-board-deployment-testing.md#p4b-v1--input-and-privacy). Type X and Y in inches, or choose **Pick X/Y** for a model and click once on the board. The client fills only that row’s coordinates. You can edit them and enter a facing in degrees. Review the pink markers, then edit, cancel or confirm the entire unit. Only Core determines legality. A generic HTTP 422 locks further changes until explicit reconciliation and verification of the unchanged offer. This ordinary deployment flow covers unsplit units without a Leader. Use the 49.5.0 preview above for the supported attached unit.

Use **Session → Preferences** to [hide the phase in the header or change how overlapping models are selected](docs/development/p6-display-preferences.md). With cycling off, each click selects the nearest model. Both players share these settings on this installation. [Save preferences](docs/development/p6-saved-preferences.md) keeps them for the next interactive launch. **Reset both to defaults** turns both back on for now. Choose Save again to keep the defaults. [Import from Arcade](docs/development/p6-arcade-preferences.md) reads just these two switches from a version-one JSON copy named `Saved/Preferences/arcade.json` inside WarhammerClient. Other settings are ignored. Save separately to keep the changes. [Export Arcade copy](docs/development/p6-export-arcade-copy.md) takes the staged JSON and writes your two current switches into a new sibling file named `arcade-export.json`. The copy includes the rest of that file, so keep it private. Move an existing export aside before exporting again. An unreadable, unsupported or changed file is preserved. If you see a warning, close other clients and check the file before reopening.

**[Overlapping models](docs/development/p3-overlap-selection.md)** share a hover hint. With cycling on, click once to inspect the nearest token, then click again in the overlap to cycle through the others. The inspector follows your selection. Moving onto a different group and clicking starts with its nearest token.

**P3c adds read-only model inspection.** Left-click a model token to highlight it in green and inspect its supplied ID, owner, position in inches and facing in degrees. Click empty space to clear. Refresh or handoff also clears the selection. New games start with unplaced models. The [P3c guide](docs/development/p3c-manual-testing.md) includes a test position with five placed models.

**Try secondary missions on Core 49.6.0.** [Prepare the separate host](docs/development/p10-core496-client.md#one-time-opt-in-preparation) and [build and launch the matching player preview](docs/development/p2-strong-496.md). Select `-CoreVersion 49.6.0` for a standard Managed or Attach game. Choose Tactical or one of the three Fixed pairs as each player.

Player A can [declare reserves](docs/development/p2-reserves-496.md) or finish early. B can [select the Scouts](docs/development/p2-deploy-select-496.md). B can also [place all five Scouts](docs/development/p2-place-496.md). A can [select a unit for deployment](docs/development/p2-select-496.md). A can then [review and place that unit](docs/development/p2-alpha-496.md). A can [deploy the remaining units](docs/development/p2-deploy-496.md) one at a time. Both players see the updated board. [Terrain outlines](docs/development/p3-terrain-496.md#automated-footprint-check) show the footprint around each group of walls. Gold marks the six areas linked to objectives and green marks the other ten. A can choose [Complete Redeploys](docs/development/p2-redeploy-496.md), then hand off to B to do the same. This keeps both Scout squads in place. Then A and B can each choose [Complete Pre-battle Actions](docs/development/p2-prebattle-496.md) in order. This skips Scout moves.

If A chose Tactical, hand back to A and choose [Draw 2 Tactical missions](docs/development/p2-draw-496.md). Both players see the public cards. For [When Drawn](docs/development/p2-issued-496.md), A sees the named mission and the answers Core offered. Choose a displayed Keep, Shuffle or Discard. Wait for the hand to refresh before answering again. A mission can come back with a new prompt. Check the active cards and any discarded missions after each choice. Core may also replace a card automatically.

Either actor can [decline New Orders](docs/development/p2-orders-496.md) or [decline replacement](docs/development/p2-replace-496.md) to keep the active cards when offered. Follow the next issued action. See the Movement instructions above.

Follow the [objective and unit prompts](docs/development/p2-selection-496.md) in the order they appear. For **A Tempting Target**, hand off to B to choose one of the displayed objectives. Hand back to A to confirm the marker. B can see the choice on this client after submitting it. A fresh B client cannot recover that choice from the card.

For **Beacon**, choose a carrier from A’s list. For **Burden of Trust**, use the buttons for the current objective. Choose a unit or use Skip when offered. Check A’s summary for the recorded markers, assignments and skips. Follow the next prompt even if it asks for another guard. B sees a private decision notice while A chooses. Only A sees the carrier and guard history.

If A chose Fixed, follow the Movement selection when it appears. The default is 49.4.0. Open older sessions with their original profiles.

**Core 49.5.0 supports a limited player preview.** [Build and start the client](docs/development/p5-scout-finish-495.md) with `-CoreVersion 49.5.0` on a [separately prepared host](docs/development/p10-core495-runtime.md). Create a standard local game and choose secondary missions for each player. In [Reserve declarations](docs/development/p2-formations-495.md), A can select a reserve unit or finish. If A reserves only the vehicle and completes, [deploy B’s five Scouts](docs/development/p4-scout-deployment-495.md) and inspect the board as either player. Then [choose A’s first unit](docs/development/p4-first-a-deployment-495.md), deploy either group and [place A’s remaining unit](docs/development/p4-second-a-deployment-495.md). Inspect all 13 models as either player and [pass redeployment](docs/development/p4-pass-redeployment-495.md) as A and B. [Complete pre-battle actions](docs/development/p4-pass-prebattle-495.md) to reach round one. With A on Fixed Assassination and Bring It Down and B on Tactical, [select A’s deployed Scouts and remain stationary](docs/development/p4-fixed-movement-495.md). After the Scouts, [hold the remaining units in either order](docs/development/p4-fixed-holds-495.md). B can then [decline Fire Overwatch for free](docs/development/p5-overwatch-decline-495.md). A may [end Shooting and skip both shooters](docs/development/p5-end-shooting-495.md) to reach B’s Command phase. B can [draw two Tactical missions](docs/development/p5-tactical-draw-b-495.md). With A on Tactical and B on Fixed Bring It Down and Cleanse, A can [draw two Tactical missions](docs/development/p5-tactical-draw-a-495.md). Either Tactical player can [keep both missions](docs/development/p5-keep-tactical-495.md), answer any card setup prompts and decline both exchanges. Tactical A can [hold all three units](docs/development/p4-tactical-holds-495.md), starting with the Scouts. Play then stops at B’s Fire Overwatch offer. In either of these mixed games, A can instead [move the Scouts and hold the other two units](docs/development/p4-mixed-movement-495.md). Tactical B’s Movement stays read-only. If [both players take Fixed missions](docs/development/p4-fixed-pair-495.md), choose Assassination and Bring It Down for both A and B. A can [move the five Scouts](docs/development/p4-scout-normal-495.md) and then [hold Deep Strike and the vehicle in either order](docs/development/p4-scout-normal-holds-495.md) or keep all three units stationary. Once B declines Fire Overwatch, A can [choose the Scouts and Normal Shooting](docs/development/p5-scout-shooting-type-495.md). If the Scouts have no targets, A can activate Deep Strike next or end Shooting. When each of the five Scouts can target B’s Scouts, [hold fire](docs/development/p5-scout-hold-fire-495.md), [fire one rifle](docs/development/p5-scout-one-495.md), [select two to four](docs/development/p5-scout-subset-495.md) or [declare all five rifles](docs/development/p5-scout-rifle-declaration-495.md). With one rifle, Core selects the group and shows A the first hit die. With [two to four rifles](docs/development/p5-scout-resolve-495.md), choose the remaining declared rifles until Core selects the last one. Keep each die for free and assign saves when asked. After one to four rifles, A can [end Shooting](docs/development/p5-scout-partial-end-495.md) to skip Deep Strike. Stop at the next Core decision. With all five, choose four rifle groups one at a time and keep the rolls. As B choose a defending Scout for each armour die Core asks you to assign. Core selects the last rifle automatically. Keep the last rolls. Choose Deep Strike and then Normal Shooting, or end Shooting to skip the unit. If Core starts B’s Movement, pass to B. Select the surviving Scouts and choose Remain Stationary. As A decline Fire Overwatch for free. Pass to B. After the five rifles, B can [select the surviving Scouts and choose Normal Shooting](docs/development/p5-scout-return-495.md). If A skipped Deep Strike, B must select every eligible rifle. To let B choose a subset, A must select Deep Strike and choose Normal Shooting after the fifth rifle. On that route, if at least two rifles can target A’s Scouts, B can [hold fire](docs/development/p5-return-hold-495.md). Choose **Review holding fire** and **Confirm hold fire** to finish Shooting with no shots. Check A’s next Movement choice and leave it unanswered. To fire instead, [choose one or more eligible rifles](docs/development/p5-return-one-495.md), review those shots, confirm once and [resolve the Scout volley](docs/development/p5-return-volley-495.md). Stop after a partial volley. If B fired every eligible rifle, at least three Scouts remain on each side and Core opens A’s next Movement, [finish the game without further attacks](docs/development/p5-two-squads-495.md). Stop at any interruption. Alternatively, B can choose End Shooting before selecting the Scouts to skip the return volley. Both routes can reach round five. As A in round two select the Scouts and choose Remain Stationary. Repeat for Deep Strike. Select the reserve vehicle, choose Ingress and review its arrival before confirming. After the vehicle arrives, B can decline Fire Overwatch for free. A can then end Shooting without firing. From B’s second turn, keep each unit stationary, decline Fire Overwatch for free and end Shooting on each turn through round five. Inspect the result as either player. Other declarations stay read-only. If a target becomes invalid, the client shows Core’s replacement prompt without answering it. After A skips both shooters, B can [move all five Scouts](docs/development/p4-b-scout-normal-495.md). Review and confirm all five paths together. A can [decline Fire Overwatch for free](docs/development/p5-b-normal-end-495.md). End Shooting as B to start A’s second turn. To continue the game, finish the first round [after moving](docs/development/p5-scout-normal-round-495.md) or [after holding](docs/development/p5-fixed-round-495.md) by declining both Fire Overwatch windows, holding B’s Scouts and ending both Shooting phases without firing. In [round two](docs/development/p4-fixed-second-495.md), select and hold the Scouts and then Deep Strike as A. Select the vehicle and choose Ingress to [place it from Strategic Reserves](docs/development/p4-vehicle-arrival-495.md). Then [play through a final score](docs/development/p5-fixed-result-495.md) by holding each unit, declining Fire Overwatch and ending Shooting each turn. If A chose Bring It Down and Cleanse and B chose Tactical, B can still decline Fire Overwatch. Shooting stays read-only for that pair because Core 49.5.0 returns HTTP 409 when both shooters are skipped. Other formations stop before deployment. Omit the version to play on 49.4.0. Keep existing sessions on their original version. After the first five rifles, [skip Deep Strike and check unit coherency](docs/development/p5-scout-repeat-495.md). If Core asks B to remove a Scout, choose a living model for each issued request. If Core then offers [Insane Bravery](docs/development/p5-scout-bravery-495.md), B can review and confirm a free decline. Check the Battle-shock result, then [select and hold B’s surviving Scouts](docs/development/p4-scout-recovery-495.md).

**Core 49.4.0 is the default.** Follow [Core startup](docs/development/core-startup.md) for Windows Managed or Attach. Stay on one exact build per session. Catalog health alone cannot verify a service. Windows Attach also supports [delayed setup status on 49.4.0](docs/development/p7-delayed-setup-494.md). The reviewed Fire Overwatch and Counteroffensive windows support declining or proposing the reviewed friendly unit on 49.4.0.

**The preview defaults to Core 49.4.0** at [`743670faed17002c2dfbb846c682e4aa34f8c23e`](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/docs/ADAPTER_DECISION_CONTRACT.md). The previous [P3b guide](docs/development/p3b-manual-testing.md) records the contract upgrade and its separate package. See the [canonical migration plan](docs/plans/unreal-migration-plan.md) for the current results and prepared workstation copy.

Read [architecture.md](architecture.md) for the source tree, component boundaries and session flow. Native Linux testing, complete battles, broader battlefield selection and additional decision editors remain future work.

[PR #10](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/10) merged as `674e9e1`. It added the read-only roster summary of original selections, with separate notices for unavailable, empty and undisclosed information. Its [P3a package and test instructions](docs/development/p3a-manual-testing.md) are historical and require the matching scripts from that revision. Keep older packages, installations and sessions paired with their original Core.

## Get started playing

Run the commands below from the `Warhammer_40k_UI_unreal` repository root. For a standalone executable, use the [deployment package instructions](docs/development/p10-core496-client.md#prepare-and-compile). For the Editor route, complete [first-time setup and build](#first-time-setup-and-build).

### Windows: routine launch

Follow [Prepare and compile](docs/development/p10-core496-client.md#prepare-and-compile) on the integrated player branch. Save the printed receipt path after the packaged checks stage the complete build in `current`. Each packaged example verifies that same installation and source. Run the block from PowerShell 7.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$ErrorActionPreference = 'Stop'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain) -or $LASTEXITCODE) { throw 'Use the same clean source as the build.' }
$taskExe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Start-Client.ps1 -CoreVersion 49.4.0 -CoreMode Managed -Port 19158 -ClientExecutable $taskExe
```

For Editor development, first complete [first-time setup and build](#first-time-setup-and-build), prepare the separate Core 49.4.0 runtime, then run this whole block in PowerShell 7:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
& ./scripts/Start-Client.ps1 -CoreVersion 49.4.0 -CoreMode Managed
```

Managed starts the prepared development Core hidden, waits for authenticated readiness and then opens the client. Close the client normally to stop only that owned host. For a packaged executable or a retained Attach host, use the current guide's complete commands, which define the actual executable path and both terminals. `WarhammerClient/Binaries/...` is inside the packaged Windows folder; it is not a source-tree executable, and a fresh shell has no `$taskExe` value until assigned.

The [P2b manual guide](docs/development/manual-testing.md) records an older workflow. Its package was retired. To reproduce a historical check, use the matching source revision, launcher and Core in an isolated checkout.

The Editor route defaults to `C:\Program Files\Epic Games\UE_5.8`. For another installed matching native engine, pass `-EngineRoot 'D:\Unreal\UE_5.8'`. PowerShell does not automatically read `UE_ROOT`. The default Core 49.4.0 profile uses `.local/core-source-49.4.0` and `.local/core-49.4.0`. Use `-CoreRoot` to select a clean source at the same pin. The current launchers reject retired versions. The default port is 8765. Startup waits 60 seconds by default and accepts `-ReadinessSeconds` up to 120. [Core startup](docs/development/core-startup.md) covers installation, foreground hosting and Attach.

Current client endpoints must be **`http://127.0.0.1:<port>`**, optionally with a trailing slash. Other URL forms remain unsupported.

### Reopen a known active session (P2a)

The same steps open a [completed battle](docs/development/p5-game-complete.md). For a completed game the HUD shows the final round, Core’s winner or draw and each player’s final VP. The board stays available for inspection. Refresh and handoff are read-only. Final scoring caps can make these scores differ from the earlier running balances.

Keep the same selected Core process alive and use the client in **Attach** mode. Managed stops its owned in-memory Core when the client closes, so it cannot preserve sessions between launches. To reopen:

1. Create/start a session, select and copy its current ID from the session-ID field, then close the client normally with no uncertain command outstanding.
2. Launch a fresh matching client against the same host. Use the ordinary [foreground Core and Attach commands](docs/development/core-startup.md#windows-foreground-core-and-attach). The [P3b verification guide](docs/development/p3b-manual-testing.md) also includes a deliberate authentication failure for testing.
3. Paste the ID and choose **Open existing session** for A or [**Open as B**](docs/development/p2-open-as-b.md) for B. The game reads session metadata and the projection with the selected player’s credential. Opening sends no create, start or gameplay command. If B cannot authenticate, check the error and B’s credential. There is no automatic switch to A. The current ID remains selectable/copyable after opening.
4. Check the same session, authoritative revision and offered state. **Accepted actions in this client** starts at 0 because it is a local counter, not the session's historical total. During active play you can submit an offered option and refresh normally.

Use a known session on the exact selected Core 49.4.0 build. IDs must be bounded ASCII path tokens; invalid paths/escaped IDs are rejected before HTTP. A missing ID shows the actual HTTP 404 error without invented scene/options or automatic creation. Unstarted, closed and unrecognized terminal sessions display a lifecycle error. Player revisions are visible-event counts, and `last_activity_at` is null. Copy Core's current revision for that viewer; do not assume one increment per command or compare revisions across players. This is not session listing, new-user joining or durable/unknown-command restart recovery. Do not close a client with an UNKNOWN outcome to bypass its same-command reconciliation.

The [P2a visible check](docs/plans/evidence/2026-10-24-p2a-visible.md) used three sequential packaged Attach clients against one retained 44.5 Core. Copy/paste reopened the same session at revision1 with a fresh local action count0; one offered mission choice committed at revision2 and Refresh showed the hidden opposing decision. A separate client displayed local path-ID rejection and actual HTTP 404 `session_not_found` / “Session was not found.”, then reopened the known session at revision2 with its own mission state and local count0. All three clients closed normally and left Core healthy until its owner stopped it. Native instrumentation separately verifies that reopening uses only two player GETs.

### Local two-player handoff (P2b)

Use the two existing development players on the same session. The [P3b verification guide](docs/development/p3b-manual-testing.md) covers both the normal handoff and recovery from an authentication error.

1. Start normally in Managed or Attach mode and create a game as A or open a known active session as A. To start from B, open an existing game as B and reverse the handoff order below. Make an offered choice and Refresh.
2. Click **Hand off to the other local player**. The previous player's board, mission, decision, outcome and ID display are cleared. Pass the workstation to the named next player while the privacy screen remains visible.
3. The next player clicks **Ready: show player-b**. The client reads only that player's authenticated metadata and projection. It displays their own offered choices and starts **Accepted actions in this view** at0. Submit only Core-offered choices.
4. To return, click Hand off again, then let player-a click Ready. The client rereads that player's permitted state; it does not reuse the other player's cached view.

Handoff is unavailable while busy or a command outcome is UNKNOWN; use the retained same-command reconciliation first. A failed target read leaves the private display hidden and reports the actual error; Ready can retry a read. There is no automatic create/start, role selection or command submission during handoff. Closing a Managed client still stops its in-memory Core; use a separately kept-alive host with Attach to retain a session across launches.

The launchers preserve `WH_CORE_PLAYER_TOKEN` for player-a and add separate `WH_CORE_PLAYER_B_TOKEN` for player-b, supplying missing values silently from the exact Core development registry. Explicit environment overrides are validated and respected. Never put credentials in command-line flags, screenshots, PRs or reports. This privacy screen helps local turn-taking on a trusted workstation; it does not authenticate a human or secure a process from its operator. Remote play, a spectator board, general editors and durable recovery remain later work.

### Watch delayed session status

For the [49.4.0 Windows Attach observer](docs/development/p7-delayed-setup-494.md), keep your local Core host running. Only setup is available. Battle and final status require the retired 49.3.0 client and server. Match the port and launch from the built Editor using PowerShell 7.

```powershell
& ./scripts/Start-Client.ps1 -CoreMode Attach -DelayedSpectator -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:8765/'
```

Enter the existing session ID from the game owner and open its status. Use Refresh to check for a new delayed revision. Choose [Secondary missions](docs/development/p7-delayed-missions-494.md) during active setup to check the delayed spectator view. Choices stay hidden until Core releases them. Refresh clears the mission result and checks status again. It has no board or play controls. Closing the window leaves the attached server running.

### In the window

1. A black viewport before connection is expected. Click **Connect / create session**.
2. Once the Core projection arrives, click **Submit now: …** for one of the **Core-offered secondary-mission options**. This sends the choice immediately; there is no separate confirmation step.
3. Use **Refresh** to reread the state and inspect the accepted/committed result, revision and selected missions. Only the current viewer's private options should be visible.

The client distinguishes no pending decision, a hidden decision, a visible unsupported editor, another/unsupported actor and a finite request with or without options. Only the viewer's own finite choices become buttons. While refreshing, submitting or reconciling an unknown outcome, local decision controls are unavailable until authoritative data restores them. A visible unsupported request is not described as an absent or hidden decision.

The board's advisory terrain outlines and omission of undeployed models are intentional current limits. A full playable battle is not available yet. The board overlay switches between **Click board for keyboard focus** and **Board has keyboard focus**; that actual focus guidance was observed in the packaged P1b run.

The [P1b packaged check](docs/plans/evidence/2026-10-24-p1b-visible-preview.md) observed wheel zoom, **F** restoring the frame after board focus, the Frame board button, refresh preserving the view and panel F/wheel isolation. Native Maximize and Restore produced window captures of 3840×2088 and 2882×1668 with the board fitting; the initial corner drag did not change size and is not a successful resize test. The [older native input test](docs/plans/evidence/2026-10-24-live-core-native-camera-input.md) passed held-button orbit/pan, release stability, zoom limits and F routing on live widgets/CameraActor with synthetic bounds. Its [cancellation check](docs/plans/evidence/2026-10-24-live-core-cancellation.md) passed 386 assertions; application deactivation used deliberate event delivery. Packaged held-button gestures and actual OS app switching were not retested in P1b. Click the board to give it keyboard focus, then use:

| Control | Effect |
|---|---|
| **Pick X/Y** then left-click the board | Fill one row at ground level. Escape cancels. An outside click leaves the row unchanged. |
| Left-click without a pending pick | Inspect one model or clear the selection. Dragging cancels the click. |
| Right-drag over the board | Orbit, with elevation limited to 20–85 degrees. |
| Middle-drag over the board | Pan within the board's vicinity. |
| Wheel over the focused board | Zoom within extent-based limits. After editing a UI field, click the board again first. |
| **Frame board** in the panel | Fit the full board into the available area beside the panel; observed in the manual run. |
| **F** with board focus | Frame the board; observed working in the packaged P1b run. The earlier manual F failure remains historical with cause unestablished. |
| **Escape**, focus loss or application deactivation | Cancel the pending click or camera drag. |

UI clicks, text entry and panel scrolling retain their own input. Camera gestures do not submit game actions. Resizing deliberately reframes the board; a normal state Refresh preserves your view. See the [current verification checklist](docs/plans/unreal-migration-plan.md).

### Build a Windows standalone Development package

The [complete build and copy recipe](docs/development/p10-core496-client.md#prepare-and-compile) builds the Game, copies the full folder outside the checkout and records the nested executable path. To build the archive alone in PowerShell 7, run the following command.

```powershell
$package = & ./scripts/Build-ClientPackage.ps1
```

The command builds the Game and required Editor/cook targets, cooks the startup resources and runtime input, stages a runnable Windows folder and archives it under a fresh `.local/packages/<run>/archive/Windows`. It never opens a game window or runs the staged prerequisite installer. Its default time limit is 60 minutes (`-TimeoutMinutes`, range5–120); `-EngineRoot` selects another matching native installation. Inspect `package-result.json` and `uat-stdout.log`/`uat-stderr.log` in the returned output root on failure. A successful build is separate from startup or rendering verification.

The folder contains a root bootstrap executable, `WarhammerClient/Binaries/Win64/WarhammerClient.exe`, cooked content/engine dependencies and a separate prerequisite installer. Keep the entire folder together. Python Core remains separately installed/checked out; it is not embedded in this package. After following the full copy recipe, use the [Managed launch](#windows-routine-launch) above. To attach to a [separately started Core](docs/development/core-startup.md#windows-foreground-core-and-attach) on port 8765, run the following block.

```powershell
$ErrorActionPreference = 'Stop'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain) -or $LASTEXITCODE) { throw 'Use the same clean source as the build.' }
$taskExe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Start-Client.ps1 -CoreVersion 49.4.0 -CoreMode Attach -Endpoint 'http://127.0.0.1:8765/' -ClientExecutable $taskExe
```

The manual Python launcher supports `--client-executable /absolute/path/to/WarhammerClient.exe` instead of `--engine-root`, with the same `--endpoint` and selected installed Core runtime requirements. Packaged launches omit the Editor `.uproject -game` arguments, use the executable's directory and retain process-only credentials. PowerShell supervises only an owned Managed Core; Python remains Attach and leaves the server running. Rebuild/package after client source changes.

P1b verified three bounded visible packaged launches on this workstation: Managed, Attach and an intentional player-authentication error. All three Game/launcher pairs closed normally with exit 0, unchanged binary/four Config files and restored parent environment. Managed stopped its own Core; attached services survived client closure with HTTP200 health before their separate owner stopped them. This establishes the observed preview rendering/controls and lifecycle only. A Windows machine without Unreal installed, native Linux, general gameplay and packaged held-button/OS-switch behavior remain unverified.

For the offscreen checks, use the [complete build and copy steps](docs/development/p10-core496-client.md#prepare-and-compile) first. These commands verify the installed copy against its receipt.

```powershell
$ErrorActionPreference = 'Stop'
$copyReceipt = (Resolve-Path -LiteralPath (Read-Host 'Full path of the rebuilt package receipt')).Path
$build = (git rev-parse --verify HEAD).Trim()
if ($LASTEXITCODE -or (git status --porcelain) -or $LASTEXITCODE) { throw 'Use the same clean source as the build.' }
$taskCopiedExe = & ../.local/manual-client/tools/Resolve-PlaytestClient.ps1 -CopyReceipt $copyReceipt -SourceHead $build
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskCopiedExe -Mode Resources
& ./scripts/Test-ClientPackage.ps1 -ClientExecutable $taskCopiedExe -Mode Core -CoreVersion 49.4.0 -CoreMode Managed -Port 19084
```

Resources selects exactly four runtime-data/startup checks, including missing/corrupt-data controls. Core selects three real integration checks (create/action/refresh, fresh-client reopen/action/refresh and local-player handoff/action) and stops its owned development host afterward; `-CoreMode Attach -Endpoint 'http://127.0.0.1:19084/'` instead leaves an existing service running. These commands enforce NullRHI/RenderOffScreen, limit Resources to 120 seconds and the three-game batch to 720 seconds on 49.6.0 or 240 seconds on earlier versions, and retain reports under `.local/testpackage`. Use ordinary absolute local-drive paths; extended/device/UNC namespaces, short-name aliases, paths through reparse points and executables inside the checkout are rejected. The result records the accepted absolute path. These checks do not establish visible rendering or controls. The source checkout hosts only the test tooling.

### Linux x86-64: routine launch — UNTESTED

All Linux setup, compilation, Core startup, client input/rendering and packaging remain **UNTESTED** until a native host is arranged. The PowerShell `Start-Client.ps1` launcher is Windows-only; there is no Linux Managed mode.

After the native Linux setup/build below, open two terminals in this repository. In terminal 1, run the existing Core in the foreground:

```bash
task_core="$PWD/.local/core-source-49.4.0"
task_python="$PWD/.local/core-dev-linux-49.4.0/bin/python"
"$task_python" -I -B "$task_core/scripts/run_phase18m_reference_server.py" \
  --host 127.0.0.1 --port 8765
```

Wait for that process's own `Serving Phase 18M reference contract at http://127.0.0.1:8765` message. In terminal 2:

```bash
export UE_ROOT=/absolute/path/to/native/UE_5.8
"$PWD/.local/core-dev-linux-49.4.0/bin/python" -I -B ./scripts/Start-Client.py \
  --engine-root "$UE_ROOT" --core-root .local/core-source-49.4.0 \
  --endpoint http://127.0.0.1:8765
```

The manual Python launcher checks the installed Core identity, supplies missing development credentials silently through the client process environment and launches native `UnrealEditor -game -windowed -CoreUrl=...`. It does not start, health-check, own or stop Core. Close the client normally, then use Ctrl+C in terminal 1 when finished. See [manual startup details](docs/development/core-startup.md#linux-native-manual-route--untested).

## First-time setup and build

### Windows prerequisites and Editor build

Use UE 5.8.3, PowerShell 7, Git, Visual Studio 2022 with C++ build tools/Windows SDK, and VS Code. The existing workstation uses VS2022 17.14, MSVC 14.44.35229 (folder 14.44.35207), Windows SDK 10.0.22621.0 and Unreal's bundled .NET 10.0.203. The Core preparation route requires native Python 3.14; this workstation uses 3.14.5. Do not replace working tools or copy a Windows virtual environment to another host.

For a fresh Core environment, follow [native Windows Core preparation](docs/development/core-startup.md#prepare-a-fresh-native-windows-core-environment). The 49.4.0 installer requires separate, fresh destinations. Keep the 46 and 44.x environments intact.

Build the existing **Editor** target; do not rerun the project-creation script:

```powershell
$taskUeRoot = if ($env:UE_ROOT) { $env:UE_ROOT } else { 'C:\Program Files\Epic Games\UE_5.8' }
$taskProject = Join-Path (Get-Location).Path 'WarhammerClient.uproject'
$taskBuild = Join-Path $taskUeRoot 'Engine\Build\BatchFiles\Build.bat'
$taskLogs = Join-Path (Get-Location).Path '.local\development'
New-Item -ItemType Directory -Force -Path $taskLogs | Out-Null
& $taskBuild WarhammerClientEditor Win64 Development "-Project=$taskProject" -WaitMutex -NoUBA "-UBARootDir=$taskLogs\uba" "-Log=$taskLogs\editor-build.log"
if ($LASTEXITCODE -ne 0) { throw "Editor build failed: $LASTEXITCODE" }
```

Rebuild after source changes. Generating the VS Code workspace is a separate optional development step:

```powershell
& $taskBuild -ProjectFiles "-Project=$taskProject" -Game -VSCode -2022 -Automated "-Log=$taskLogs\ide-generation.log"
if ($LASTEXITCODE -ne 0) { throw "IDE generation failed: $LASTEXITCODE" }
```

Open `WarhammerClient.code-workspace`. Normal Unreal per-user build caches apply; local outputs are ignored. UE 5.8 may use local UBA storage even with `-NoUBA`, so the command routes its root explicitly.

### Linux native prerequisites and Editor build — UNTESTED

Use a native x86-64 Linux machine with a supported Vulkan GPU/driver and a native UE 5.8 installed build or source build. Epic lists Ubuntu 22.04/Rocky 8 and the v26 clang 20.1.8 native toolchain for UE 5.7–5.8. Follow the matching engine's setup/toolchain instructions, rather than substituting an unrelated system compiler: [Linux quickstart](https://dev.epicgames.com/documentation/unreal-engine/linux-development-quickstart-for-unreal-engine), [versioned requirements](https://dev.epicgames.com/documentation/unreal-engine/linux-development-requirements-for-unreal-engine?lang=en-US).

Prepare a separate native Python 3.14 environment as described in [Core startup](docs/development/core-startup.md#prepare-native-linux-core--untested). The Windows prepared environment/provenance cannot be reused. The project's Linux renderer selects Vulkan SM6.

Once the native engine/toolchain is installed, the proposed native Editor build is:

```bash
export UE_ROOT=/absolute/path/to/native/UE_5.8
task_project="$PWD/WarhammerClient.uproject"
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" \
  WarhammerClientEditor Linux Development "-Project=$task_project" -WaitMutex -NoUBA
```

This command is documented for the future native host; it has not been executed here. Do not use the Windows engine directory or Windows compiled project modules on Linux. After a successful native build use the two-terminal Linux routine above for the Editor, or [build and start the standalone Linux Game](docs/development/p1-linux-game.md) with the foreground Core.

## Troubleshooting

| Symptom | What to check |
|---|---|
| UnrealEditor missing, missing modules or a request to rebuild | Set the correct native engine location and build `WarhammerClientEditor` for your platform. The launcher does not build it. |
| Black viewport | Before Connect this is expected. After Connect, inspect the displayed connection/HTTP error and the Core terminal or managed logs; do not assume a sample game loaded. |
| Login or HTTP 401/403 | Use the selected local development Core and matching process credentials. Helpers preserve existing `WH_CORE_ADMIN_TOKEN`/`WH_CORE_PLAYER_TOKEN`; a stale value is not silently replaced. Do not print them or put them in a URL. |
| Endpoint rejected or HTTP 4xx | Use `http://127.0.0.1:<port>` without a path. Preserve the actual status/message: a timeout is not a rejection and missing diagnostic detail is not an invented rules violation. |
| Managed startup exceeds 60 seconds | Inspect `.local/development/core-host/<run>/stdout.log`, `stderr.log` and its receipt. Each [Managed catalog request](docs/development/p10-managed-catalog-budget.md) gets up to 15 seconds within the startup budget, which includes runtime verification. Use `-ReadinessSeconds 120` only for startup diagnosis. |
| Port busy or uncertain managed receipt | Stop the exact owned server with `./scripts/Stop-CoreDevelopmentServer.ps1`, or choose a dedicated different port. Never kill processes by port/name; Attach never stops the existing service. |
| Sessions disappear after Core restarts | This development server has in-memory state. Confirm the restart and begin a fresh client/session; durable save/resume is not provided. |
| **Reconcile unknown command** appears | The client retains one uncertain command envelope/ID in memory and blocks new actions. Reconcile that same command; do not submit a replacement/new ID. Restart recovery and injected response loss remain unverified. Unknown session creation cannot be retried safely. |

Additional startup/authentication details and **Python Core installation** recipes are in [Core development startup](docs/development/core-startup.md). Windows Game packaging is documented above. The [Linux Game package recipe](docs/development/p1-linux-game.md) and native execution remain untested on Linux.

## Related projects

- [Warhammer_40k_AI](../Warhammer_40k_AI/README.md) supplies the authoritative Python package `warhammer40k-core-v2`. Use the [selected Core 49.4.0 source](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/README.md) in a separate installation. The sibling checkout remains a read-only reference.
- [Warhammer_40k_UI_arcade](../Warhammer_40k_UI_arcade/README.md): existing Arcade client and behavioral/configuration reference; [original migration plan](../Warhammer_40k_UI_arcade/docs/plans/migration/unreal-migration-plan.md).
- `Warhammer_40k_UI` is the owner's reference name mapped to that local Arcade checkout. [Import provenance](docs/plans/unreal-migration-plan-through-r146.md#repository-routes-and-provenance) records the mapping.

## Status and evidence

Earlier milestones keep their original evidence. P1c [adopted Core 44.5](docs/plans/evidence/2026-10-24-p1c-core-adoption.md). P2a ([PR #7](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/7)) introduced active-session reopening with [native checks](docs/plans/evidence/2026-10-24-p2a-native.json), [source reviews](docs/plans/evidence/2026-10-24-p2a-source-reviews.json) and [visible checks](docs/plans/evidence/2026-10-24-p2a-visible.md). P2b ([PR #8](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/8)) added local handoff. P2c ([PR #9](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/9)) [adopted Core 46](docs/plans/research/2026-11-16-core-46-reference.md) and [verified the workflow](docs/plans/evidence/2026-11-16-p2c-visible.json). P3a [verified the public roster](docs/plans/evidence/2026-11-16-p3a-visible.json) on the same runtime.

The [Unreal migration plan](docs/plans/unreal-migration-plan.md) is the single canonical root roadmap and milestone checklist. Owner-confirmed Arcade parity is its initial useful milestone; the ultimate target covers the latest selected Core's supported capabilities beyond Arcade. The former development-plan filename is only a compatibility pointer. The plan covers standalone packaging, public interactions and data/services, automatic-rule presentation, geometry/selection, profiles/HUD, viewer modes, recovery, native Linux and release criteria. Its unchecked milestones remain future work; this preview is not full parity or full Core coverage.

The [active migration checklist](docs/plans/unreal-migration-plan.md) separates source implementation, checks, independent reviews and rendered behavior. At source `388b4fda24ad3bbdb5b5d92c799de9a2c2a71cee`, the [P1b build/native checks](docs/plans/evidence/2026-10-24-p1b-native-checks.md) passed an 83.439-second package build and 17 test executions across four native launches/16 distinct names: eleven unit tests, four resource tests and one real-Core integration test in each mode. [Independent CODE and requirements reviews](docs/plans/evidence/2026-10-24-p1b-source-reviews.json) passed their finite affected-source scope; this is not full-source certification. Native logs retain their recorded startup warnings and HTML-report-template error.

The [visible P1b results](docs/plans/evidence/2026-10-24-p1b-visible-preview.md) record one accepted/committed mission choice at revision 2 in each normal mode, explicit refresh into an honestly explained hidden decision, focus guidance, F/frame/zoom/UI isolation and normal lifecycle. An intentionally invalid child player credential produced actual **HTTP401**, `authentication_required`, and **“A valid bearer credential is required.”** Admin start had committed before the viewer projection failed; the client displayed unavailable projection state without inventing a board or options. Earlier supervisor failure and the subsequent 600-second approval/access timeout remain failed attempts, separate from the three completed runs.

The [older manual-camera record](docs/plans/evidence/2026-10-24-live-core-camera-visible.md), [synthetic native input](docs/plans/evidence/2026-10-24-live-core-native-camera-input.md) and [cancellation check](docs/plans/evidence/2026-10-24-live-core-cancellation.md) retain their original scopes. The earlier manual F failure has no established cause; the current packaged key success does not rewrite that history. Actual OS app switching/teardown, clean-machine execution and native Linux remain unverified. Full gameplay, profile/HUD migration, remote participants/spectators and production hosting remain later work.

[PR #3](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/3) [PR #4](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/4) and [PR #5](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/5) are merged. PR #4's [bounded P1a evidence](docs/plans/evidence/2026-10-24-p1a-windows-package.md) remains historical. P1b's completed checks do not close full P1, clean-machine or Linux requirements. The [earlier sequence-label correction](docs/plans/evidence/2026-10-24-architecture-mermaid.json) retains its original Mermaid parser evidence.

The coordinator runs functional and graphical checks. Owner review is reserved for future first-class interface styling. See the [evidence index](docs/plans/README.md) and [prior README](README-through-r146.md) for historical results. The canonical plan retains separate checklists for later platform and physical-input verification.
