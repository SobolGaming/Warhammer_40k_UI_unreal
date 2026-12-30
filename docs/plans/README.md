# Plans and evidence index

[unreal-migration-plan.md](unreal-migration-plan.md) is the **single canonical root plan** for current scope, all feature-parity milestones and implementation/verification status. `unreal-development-plan.md` preserves old links as a pointer only. The owner has confirmed `Warhammer_40k_UI_arcade` as the Python UI baseline.

**P10-JSON** in [PR #284](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/284) improves [internal JSON writing](../development/bound-json-performance.md). [3,233 checks](evidence/2026-12-29-jsoncost-native.json) and [two packaged graphical runs](evidence/2026-12-29-jsoncost-visible.json) passed.

**P2-SELECT496** in [PR #288](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/288) covers [Select A’s first deployment unit on Core 49.6.0](../development/p2-select-496.md). [3,229 automated checks](evidence/2026-12-30-p2select496-native.json), five Slate controls and [two graphical checks](evidence/2026-12-30-p2select496-visible.json) passed. The next step is A’s first placement.

**P2-PLACE496** in [PR #287](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/287) covers [Place B’s five Scouts on Core 49.6.0](../development/p2-place-496.md). [3,229 automated checks](evidence/2026-12-29-p2place496-native.json), five Slate controls and [two graphical checks](evidence/2026-12-29-p2place496-visible.json) passed. The next step is A’s first selection.

**P2-DEP496** in [PR #286](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/286) covers [Select B’s first deployment unit on Core 49.6.0](../development/p2-deploy-select-496.md). [3,229 automated checks](evidence/2026-12-29-p2deployselect496-native.json), five Slate controls and [two graphical checks](evidence/2026-12-29-p2deployselect496-visible.json) passed. The next step is B’s first placement.

**P2-R496** in [PR #285](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/285) covers [Declare reserves on Core 49.6.0](../development/p2-reserves-496.md). [3,229 automated checks](evidence/2026-12-29-p2reserves496-native.json), five Slate controls and [two graphical checks](evidence/2026-12-29-p2reserves496-visible.json) passed. The next step is B’s first deployment selection.

**P10-C496** in [PR #272](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/272) covers [Create, reopen and hand off a Core 49.6.0 game](../development/p10-core496-client.md). [3228 automated checks](evidence/2026-12-29-client496-native.json) and [both screen checks](evidence/2026-12-29-client496-visible.json) passed.

**P10-R496** in [PR #271](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/271) covers [Set up a standalone Core 49.6.0 host](../development/p10-core496-runtime.md). [3252 automated checks](evidence/2026-12-29-core496-native.json) and [the screen check](evidence/2026-12-29-core496-visible.json) passed.

**P6-OPENING-GUIDE495** in [PR #270](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/270) covers [Choose a playable setup from Create a game on Core 49.5.0](../development/p6-opening-guide-495.md). [2907 automated checks](evidence/2026-12-29-p6openingguide495-native.json) and [both screen checks](evidence/2026-12-29-p6openingguide495-visible.json) passed.

**P4-PAIR-ORDER495** in [PR #267](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/267) covers [Choose which unit activates first on Core 49.5.0](../development/p4-pair-order-495.md). [2916 automated checks](evidence/2026-12-29-p4pairorder495-native.json) and [both screen checks](evidence/2026-12-29-p4pairorder495-visible.json) passed.

**P5-ATTACHED-SECOND-COMMAND495** in [PR #266](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/266) covers [Choose round-two effects for Be’lakor on Core 49.5.0](../development/p5-attached-second-command-495.md). [2903 automated checks](evidence/2026-12-29-p5attachedsecondcommand495-native.json) and [both screen checks](evidence/2026-12-29-p5attachedsecondcommand495-visible.json) passed.

**P5-ATTACHED-DEFENDER-END495** in [PR #265](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/265) covers [End the first round after B skips Shooting on Core 49.5.0](../development/p5-attached-defender-end-495.md). [2892 automated checks](evidence/2026-12-29-p5attacheddefenderend495-native.json) and [both screen checks](evidence/2026-12-29-p5attacheddefenderend495-visible.json) passed.

**P5-ATTACHED-DEFENDER-DECLINE495** in [PR #264](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/264) covers [Decline A’s Fire Overwatch on Core 49.5.0](../development/p5-attached-defender-decline-495.md). [2883 automated checks](evidence/2026-12-29-p5attacheddefenderdecline495-native.json) and [both screen checks](evidence/2026-12-29-p5attacheddefenderdecline495-visible.json) passed.

**P5-ATTACHED-DEFENDER-HOLD495** in [PR #263](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/263) covers [Keep Be’lakor in place on Core 49.5.0](../development/p5-attached-defender-hold-495.md). [2876 automated checks](evidence/2026-12-29-p5attacheddefenderhold495-native.json) and [both screen checks](evidence/2026-12-29-p5attacheddefenderhold495-visible.json) passed.

**P5-ATTACHED-DEFENDER495** in [PR #262](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/262) covers [Select Be’lakor for Movement on Core 49.5.0](../development/p5-attached-defender-495.md). [2867 automated checks](evidence/2026-12-29-p5attacheddefender495-native.json) and [both screen checks](evidence/2026-12-29-p5attacheddefender495-visible.json) passed.

**P5-ATTACHED-DEATH495** in [PR #261](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/261) covers [Resolve B’s three free Death Denied decisions on Core 49.5.0](../development/p5-attached-death-495.md). [2860 automated checks](evidence/2026-12-28-p5attacheddeath495-native.json) and [both screen checks](evidence/2026-12-29-p5attacheddeath495-visible.json) passed.

**P5-ATTACHED-BINDING495** in [PR #260](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/260) covers [Enter B’s Command phase after declining Binding Shadow on Core 49.5.0](../development/p5-attached-binding-495.md). [2850 automated checks](evidence/2026-12-28-p5attachedbinding495-native.json) and [both screen checks](evidence/2026-12-28-p5attachedbinding495-visible.json) passed.

**P5-ATTACHED-WARP495** in [PR #259](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/259) covers [Decline Warp Surge after Normal Shooting on Core 49.5.0](../development/p5-attached-warp-495.md). [2837 automated checks](evidence/2026-12-28-p5attachedwarp495-native.json) and [both screen checks](evidence/2026-12-28-p5attachedwarp495-visible.json) passed.

**P5-ATTACHED-NORMAL495** in [PR #258](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/258) covers [Finish attached Shooting without attacks on Core 49.5.0](../development/p5-attached-normal-495.md). [2828 automated checks](evidence/2026-12-28-p5attachednormal495-native.json) and [both screen checks](evidence/2026-12-28-p5attachednormal495-visible.json) passed.

**P5-ATTACHED-SHOOTER495** in [PR #257](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/257) covers [Choose the attached unit for Shooting on Core 49.5.0](../development/p5-attached-shooter-495.md). [2818 automated checks](evidence/2026-12-28-p5attachedshooter495-native.json) and [both screen checks](evidence/2026-12-28-p5attachedshooter495-visible.json) passed.

**P5-ATTACHED-DRAUGHT495** in [PR #256](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/256) covers [Resolve Draught of Terror before choosing a shooter on Core 49.5.0](../development/p5-attached-draught-495.md). [2812 automated checks](evidence/2026-12-28-p5attacheddraught495-native.json) and [both screen checks](evidence/2026-12-28-p5attacheddraught495-visible.json) passed.

**P5-ATTACHED-DECLINE495** in [PR #255](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/255) covers [Decline Fire Overwatch against the attached unit on Core 49.5.0](../development/p5-attached-decline-495.md). [2803 automated checks](evidence/2026-12-28-p5attacheddecline495-native.json) and [both screen checks](evidence/2026-12-28-p5attacheddecline495-visible.json) passed.

**P4-ATTACHED-HOLD495** in [PR #254](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/254) covers [Keep the attached unit stationary on Core 49.5.0](../development/p4-attached-hold-495.md). [2794 automated checks](evidence/2026-12-28-p4attachedhold495-native.json) and [both screen checks](evidence/2026-12-28-p4attachedhold495-visible.json) passed.

**P4-ATTACHED-UNIT495** in [PR #253](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/253) covers [Select the attached unit for Movement on Core 49.5.0](../development/p4-attached-unit-495.md). [2786 automated checks](evidence/2026-12-28-p4attachedunit495-native.json) and [both screen checks](evidence/2026-12-28-p4attachedunit495-visible.json) passed.

**P5-ATTACHED-FORM495** in [PR #252](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/252) covers [Choose a Shadow Form before moving the attached unit on Core 49.5.0](../development/p5-attached-form-495.md). [2783 automated checks](evidence/2026-12-28-p5attachedform495-native.json) and [both screen checks](evidence/2026-12-28-p5attachedform495-visible.json) passed.

**P5-ATTACHED-ORDER495** in [PR #251](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/251) covers [Choose the order of Be’lakor’s round-one effects on Core 49.5.0](../development/p5-attached-order-495.md). [2769 automated checks](evidence/2026-12-28-p5attachedorder495-native.json) and [both screen checks](evidence/2026-12-28-p5attachedorder495-visible.json) passed.

**P4-ATTACHED-PLACE495** in [PR #250](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/250) covers [Deploy an attached unit on Core 49.5.0](../development/p4-attached-place-495.md). [2758 automated checks](evidence/2026-12-28-p4attachedplace495-native.json) and [both screen checks](evidence/2026-12-28-p4attachedplace495-visible.json) passed.

**P4-ATTACHED-VIEW495** in [PR #249](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/249) covers [Inspect an attached deployment on Core 49.5.0](../development/p4-attached-view-495.md). [2747 automated checks](evidence/2026-12-28-p4attachedview495-native.json) and [both screen checks](evidence/2026-12-28-p4attachedview495-visible.json) passed.

**P5-RETURN-HOLD495** in [PR #248](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/248) covers [Hold fire with B’s surviving Scouts on Core 49.5.0](../development/p5-return-hold-495.md). [2728 automated checks](evidence/2026-12-27-p5returnhold495-native.json) and [both screen checks](evidence/2026-12-27-p5returnhold495-visible.json) passed.

**P5-B-NORMAL-END495** in [PR #247](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/247) covers [Complete round one after B’s Scout move on Core 49.5.0](../development/p5-b-normal-end-495.md). [2716 automated checks](evidence/2026-12-27-p5bnormalend495-native.json) and [both screen checks](evidence/2026-12-27-p5bnormalend495-visible.json) passed.

**P4-B-NORMAL495** in [PR #246](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/246) covers [Move B’s five Scouts on Core 49.5.0](../development/p4-b-scout-normal-495.md). [2707 automated checks](evidence/2026-12-27-p4bscoutnormal495-native.json) and [both screen checks](evidence/2026-12-27-p4bscoutnormal495-visible.json) passed.

**P5-SCOUT-PARTIAL-END495** in [PR #245](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/245) covers [End Shooting after a partial opening volley on Core 49.5.0](../development/p5-scout-partial-end-495.md). [2694 automated checks](evidence/2026-12-27-p5scoutpartialend495-native.json) and [both screen checks](evidence/2026-12-27-p5scoutpartialend495-visible.json) passed.

**P5-SCOUT-ONE495** in [PR #244](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/244) covers [Fire one opening Scout rifle on Core 49.5.0](../development/p5-scout-one-495.md). [2686 automated checks](evidence/2026-12-27-p5scoutone495-native.json) and [both screen checks](evidence/2026-12-27-p5scoutone495-visible.json) passed.

**P5-SCOUT-RESOLVE495** in [PR #243](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/243) covers [Resolve a partial opening Scout volley on Core 49.5.0](../development/p5-scout-resolve-495.md). [2675 automated checks](evidence/2026-12-27-p5scoutresolve495-native.json) and [both screen checks](evidence/2026-12-27-p5scoutresolve495-visible.json) passed.

**P5-SCOUT-SUBSET495** in [PR #242](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/242) covers [Declare two to four of A’s Scout rifles on Core 49.5.0](../development/p5-scout-subset-495.md). [2667 automated checks](evidence/2026-12-27-p5scoutsubset495-native.json) and [both screen checks](evidence/2026-12-27-p5scoutsubset495-visible.json) passed.

**P5-RETURN-ONE495** in [PR #241](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/241) covers [Fire one Scout rifle in reply on Core 49.5.0](../development/p5-return-one-495.md). [2656 automated checks](evidence/2026-12-27-p5returnone495-native.json) and [both screen checks](evidence/2026-12-27-p5returnone495-visible.json) passed.

**P5-RETURN-SUBSET495** in [PR #240](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/240) covers [Choose which Scout rifles fire back on Core 49.5.0](../development/p5-return-subset-495.md). [2646 automated checks](evidence/2026-12-26-p5returnsubset495-native.json) and [both screen checks](evidence/2026-12-27-p5returnsubset495-visible.json) passed.

**P5-SCOUT-HOLD495** in [PR #239](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/239) covers [Hold fire with A’s Scouts on Core 49.5.0](../development/p5-scout-hold-fire-495.md). [2636 automated checks](evidence/2026-12-26-p5scouthold495-native.json) and [both screen checks](evidence/2026-12-26-p5scouthold495-visible.json) passed.

**P5-TWO-SQUADS495** in [PR #238](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/238) covers [Finish a Fixed game after both Scout volleys on Core 49.5.0](../development/p5-two-squads-495.md). [2628 automated checks](evidence/2026-12-26-p5twosquads495-native.json) and [both screen checks](evidence/2026-12-26-p5twosquads495-visible.json) passed.

**P4-SCOUT-RECOVERY495** in [PR #237](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/237) covers [Hold B’s Scouts after the opening attack on Core 49.5.0](../development/p4-scout-recovery-495.md). [2616 automated checks](evidence/2026-12-26-p4scoutrecovery495-native.json) and [both screen checks](evidence/2026-12-26-p4scoutrecovery495-visible.json) passed.

**P5-SCOUT-BRAVERY495** in [PR #236](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/236) covers [Check B’s free Insane Bravery decline on Core 49.5.0](../development/p5-scout-bravery-495.md). [2603 automated checks](evidence/2026-12-25-p5scoutbravery495-native.json) and [both screen checks](evidence/2026-12-26-p5scoutbravery495-visible.json) passed.

**P5-SCOUT-REPEAT495** in [PR #235](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/235) covers [Resolve repeated Scout coherency choices on Core 49.5.0](../development/p5-scout-repeat-495.md). [2590 automated checks](evidence/2026-12-25-p5scoutrepeat495-native.json) and [both screen checks](evidence/2026-12-25-p5scoutrepeat495-visible.json) passed.

**P5-RETURN-VOLLEY495** in [PR #234](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/234) covers [Finish B’s declared Scout attacks on Core 49.5.0](../development/p5-return-volley-495.md). [2564 automated checks](evidence/2026-12-25-p5returnvolley495-native.json) and [both screen checks](evidence/2026-12-25-p5returnvolley495-visible.json) passed.

**P5-RETURN-DECLARE495** in [PR #233](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/233) covers [Declare B’s return volley on Core 49.5.0](../development/p5-return-declare-495.md). [2513 automated checks](evidence/2026-12-25-p5returndeclare495-native.json) and [both screen checks](evidence/2026-12-25-p5returndeclare495-visible.json) passed.

**P5-RETURN495** in [PR #232](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/232) covers [Inspect B’s return fire options on Core 49.5.0](../development/p5-scout-return-495.md). [2502 automated checks](evidence/2026-12-25-p5return495-native.json) and [both screen checks](evidence/2026-12-25-p5return495-visible.json) passed.

**P5-SCOUT-FINISH495** in [PR #231](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/231) covers [Finish a game after the Scout attack on Core 49.5.0](../development/p5-scout-finish-495.md). [2488 automated checks](evidence/2026-12-24-p5scoutfinish495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutfinish495-visible.json) passed.

**P5-SCOUT-TURN495** in [PR #230](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/230) covers [Finish A’s second turn after the Scout attack on Core 49.5.0](../development/p5-scout-turn-495.md). [2479 automated checks](evidence/2026-12-24-p5scoutturn495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutturn495-visible.json) passed.

**P4-SCOUT-ARRIVAL495** in [PR #229](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/229) covers [Bring in A’s vehicle after the Scout attack on Core 49.5.0](../development/p4-scout-arrival-495.md). [2469 automated checks](evidence/2026-12-24-p4scoutarrival495-native.json) and [both screen checks](evidence/2026-12-24-p4scoutarrival495-visible.json) passed.

**P4-SCOUT-ROUND-TWO495** in [PR #228](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/228) covers [Move in round two after the Scout attack on Core 49.5.0](../development/p4-scout-round-two-495.md). [2460 automated checks](evidence/2026-12-24-p4scoutroundtwo495-native.json) and [both screen checks](evidence/2026-12-24-p4scoutroundtwo495-visible.json) passed.

**P1-LINUX-GAME** in [PR #227](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/227) has [50 offline checks](evidence/2026-12-24-p1linuxgame-offline.json) and covers [Prepare the native Linux Development Game package](../development/p1-linux-game.md). Native Linux execution is deferred.

**P5-B-END495** in [PR #226](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/226) covers [Finish the first round after the Scout attack on Core 49.5.0](../development/p5-b-end-shooting-495.md). [2452 automated checks](evidence/2026-12-24-p5bend495-native.json) and [both screen checks](evidence/2026-12-24-p5bend495-visible.json) passed.

**P5-A-OW495** in [PR #225](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/225) covers [Decline Fire Overwatch as A after B holds the Scouts on Core 49.5.0](../development/p5-a-overwatch-495.md). [2444 automated checks](evidence/2026-12-24-p5aow495-native.json) and [both screen checks](evidence/2026-12-24-p5aow495-visible.json) passed.

**P4-B-HOLD495** in [PR #224](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/224) covers [Keep B’s surviving Scouts stationary on Core 49.5.0](../development/p4-b-hold-495.md). [2436 automated checks](evidence/2026-12-24-p4bhold495-native.json) and [both screen checks](evidence/2026-12-24-p4bhold495-visible.json) passed.

**P5-SCOUT-DEEP495** in [PR #223](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/223) covers [Choose Deep Strike after the Scouts on Core 49.5.0](../development/p5-scout-deep-shooting-495.md). [2426 automated checks](evidence/2026-12-24-p5scoutdeep495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutdeep495-visible.json) passed.

**P5-SCOUT-END495** in [PR #222](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/222) covers [End Shooting after the Scout attack on Core 49.5.0](../development/p5-scout-end-shooting-495.md). [2417 automated checks](evidence/2026-12-24-p5scoutend495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutend495-visible.json) passed.

**P5-SCOUT-LAST495** in [PR #221](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/221) covers [Resolve the last Scout rifle on Core 49.5.0](../development/p5-scout-final-rifle-495.md). [2403 automated checks](evidence/2026-12-24-p5scoutlast495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutlast495-visible.json) passed.

**P5-SCOUT-AUTO495** in [PR #220](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/220) covers [Check automatic selection of the last Scout rifle on Core 49.5.0](../development/p5-scout-automatic-rifle-495.md). [2389 automated checks](evidence/2026-12-24-p5scoutauto495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutauto495-visible.json) passed.

**P5-SCOUT-LOOP495** in [PR #219](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/219) covers [Resolve the first three Scout rifle groups on Core 49.5.0](../development/p5-scout-rifle-groups-495.md). [2376 automated checks](evidence/2026-12-24-p5scoutloop495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutloop495-visible.json) passed.

**P5-SCOUT-SECOND495** in [PR #218](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/218) covers [Finish the first rifle group’s allocations on Core 49.5.0](../development/p5-scout-second-allocation-495.md). [2363 automated checks](evidence/2026-12-24-p5scoutsecond495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutsecond495-visible.json) passed.

**P5-SCOUT-ALLOCATE495** in [PR #217](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/217) covers [Choose the first defending Scout on Core 49.5.0](../development/p5-scout-allocation-495.md). [2354 automated checks](evidence/2026-12-24-p5scoutallocate495-native.json) and [both screen checks](evidence/2026-12-24-p5scoutallocate495-visible.json) passed.

**P5-SCOUT-SAVES495** in [PR #216](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/216) covers [Keep Scout armour saves on Core 49.5.0](../development/p5-scout-keep-saves-495.md). [2343 automated checks](evidence/2026-12-23-p5scoutsaves495-native.json) and [both screen checks](evidence/2026-12-23-p5scoutsaves495-visible.json) passed.

**P5-SCOUT-WOUNDS495** in [PR #215](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/215) covers [Keep Scout rifle wound rolls on Core 49.5.0](../development/p5-scout-keep-wounds-495.md). [2331 automated checks](evidence/2026-12-23-p5scoutwounds495-native.json) and [both screen checks](evidence/2026-12-23-p5scoutwounds495-visible.json) passed.

**P5-SCOUT-HITS495** in [PR #214](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/214) covers [Keep both hit rolls for one Scout rifle on Core 49.5.0](../development/p5-scout-keep-hits-495.md). [2317 automated checks](evidence/2026-12-23-p5scouthits495-native.json) and [both screen checks](evidence/2026-12-23-p5scouthits495-visible.json) passed.

**P5-SCOUT-GROUP495** in [PR #213](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/213) covers [Choose a Scout rifle group on Core 49.5.0](../development/p5-scout-weapon-group-495.md). [2302 automated checks](evidence/2026-12-23-p5scoutgroup495-native.json) and [both screen checks](evidence/2026-12-23-p5scoutgroup495-visible.json) passed.

**P5-SCOUT-DECLARE495** in [PR #212](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/212) covers [Declare five Scout rifles against B’s Scouts on Core 49.5.0](../development/p5-scout-rifle-declaration-495.md). [2289 automated checks](evidence/2026-12-23-p5scoutdeclare495-native.json) and [both screen checks](evidence/2026-12-23-p5scoutdeclare495-visible.json) passed.

**P5-SCOUT-TYPE495** in [PR #211](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/211) covers [Choose Normal Shooting for A’s Scouts on Core 49.5.0](../development/p5-scout-shooting-type-495.md). [2275 automated checks](evidence/2026-12-23-p5scouttype495-native.json) and [both screen checks](evidence/2026-12-23-p5scouttype495-visible.json) passed.

**P4-MIXED-NORMAL495** in [PR #210](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/210) covers [Move A’s Scouts with one Tactical and one Fixed player](../development/p4-mixed-movement-495.md). [2264 automated checks](evidence/2026-12-23-p4mixed495-native.json) and [both screen checks](evidence/2026-12-23-p4mixed495-visible.json) passed.

**P5-PAIR-END495** in [PR #209](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/209) covers [Complete a game with two Fixed players on Core 49.5.0](../development/p5-fixed-result-495.md). [2252 automated checks](evidence/2026-12-23-p5end495-native.json) and [both screen checks](evidence/2026-12-23-p5end495-visible.json) passed.

**P4-PAIR-ARRIVAL495** in [PR #208](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/208) covers [Bring the reserve vehicle onto the board on Core 49.5.0](../development/p4-vehicle-arrival-495.md). [2243 automated checks](evidence/2026-12-23-p4arrival495-native.json) and [both screen checks](evidence/2026-12-23-p4arrival495-visible.json) passed.

**P4-PAIR-SECOND495** in [PR #207](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/207) covers [Hold the Scouts and Deep Strike in round two on Core 49.5.0](../development/p4-fixed-second-495.md). [2236 automated checks](evidence/2026-12-23-p4second495-native.json) and [both screen checks](evidence/2026-12-23-p4second495-visible.json) passed.

**P5-NORMAL-ROUND495** in [PR #206](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/206) covers [Finish the first round after the Scouts move on Core 49.5.0](../development/p5-scout-normal-round-495.md). [2229 automated checks](evidence/2026-12-23-p5normalround495-native.json) and [both screen checks](evidence/2026-12-23-p5normalround495-visible.json) passed.

**P4-NORMAL-HOLDS495** in [PR #205](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/205) covers [Hold A’s remaining units after the Scouts move on Core 49.5.0](../development/p4-scout-normal-holds-495.md). [2223 automated checks](evidence/2026-12-23-p4normalholds495-native.json) and [both screen checks](evidence/2026-12-23-p4normalholds495-visible.json) passed.

**P4-NORMAL495** in [PR #204](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/204) covers [Move A’s five Scouts in round one on Core 49.5.0](../development/p4-scout-normal-495.md). [2216 automated checks](evidence/2026-12-23-p4normal495-native.json) and [both screen checks](evidence/2026-12-23-p4normal495-visible.json) passed.

**P5-PAIR-ROUND495** in [PR #203](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/203) covers [Finish round one with both players on Fixed missions](../development/p5-fixed-round-495.md). [2209 automated checks](evidence/2026-12-23-p5pairround495-native.json) and [both screen checks](evidence/2026-12-23-p5pairround495-visible.json) passed.

**P10-CAT495** in [PR #202](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/202) covers [Allow a slow first catalog response during Managed startup](../development/p10-managed-catalog-budget.md). [2196 automated checks](evidence/2026-12-23-p10cat495-native.json) and [the screen check](evidence/2026-12-23-p10cat495-visible.json) passed.

**P4-PAIR495** in [PR #201](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/201) covers [Play the opening Movement phase with two Fixed players](../development/p4-fixed-pair-495.md). [2191 automated checks](evidence/2026-12-23-p4pair495-native.json) and [both screen checks](evidence/2026-12-23-p4pair495-visible.json) passed.

**P6-KEY1** in [PR #200](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/200) covers [Keep keyboard focus visible in Session preferences](../development/p6-session-keyboard-focus.md). [2176 automated checks](evidence/2026-12-23-p6key1-native.json) and [both screen checks](evidence/2026-12-23-p6key1-visible.json) passed.

**P4-TACTICAL-HOLDS495** in [PR #199](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/199) covers [Hold A’s units after keeping Tactical missions on Core 49.5.0](../development/p4-tactical-holds-495.md). [2180 automated checks](evidence/2026-12-23-p4tactholds495-native.json) and [both screen checks](evidence/2026-12-23-p4tactholds495-visible.json) passed.

**P5-KEEP495** in [PR #198](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/198) covers [Keep both Tactical missions on Core 49.5.0](../development/p5-keep-tactical-495.md). [2169 automated checks](evidence/2026-12-23-p5keep495-native.json) and [both screen checks](evidence/2026-12-23-p5keep495-visible.json) passed.

**P5-ADRAW495** in [PR #197](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/197) covers [Draw A’s first Tactical missions on Core 49.5.0](../development/p5-tactical-draw-a-495.md). [2152 automated checks](evidence/2026-12-23-p5drawa495-native.json) and [both screen checks](evidence/2026-12-23-p5drawa495-visible.json) passed.

**P5-DRAW495** in [PR #196](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/196) covers [Draw B’s first Tactical missions on Core 49.5.0](../development/p5-tactical-draw-b-495.md). [2137 automated checks](evidence/2026-12-23-p5draw495-native.json) and [both screen checks](evidence/2026-12-23-p5draw495-visible.json) passed.

**P5-SKIP495** in [PR #195](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/195) covers [Skip both shooters as A on Core 49.5.0](../development/p5-end-shooting-495.md). [2118 automated checks](evidence/2026-12-23-p5skip495-native.json) and [both screen checks](evidence/2026-12-23-p5skip495-visible.json) passed.

**P5-OW495** in [PR #194](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/194) covers [Decline Fire Overwatch as B on Core 49.5.0](../development/p5-overwatch-decline-495.md). [2115 automated checks](evidence/2026-12-23-p5ow495-native.json) and [both screen checks](evidence/2026-12-23-p5ow495-visible.json) passed.

**P4-FM2-495** in [PR #193](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/193) covers [Hold the Deep Strike unit and reserve vehicle on Core 49.5.0](../development/p4-fixed-holds-495.md). [2105 automated checks](evidence/2026-12-22-p4holds495-native.json) and [both screen checks](evidence/2026-12-23-p4holds495-visible.json) passed.

**P4-FM495** in [PR #192](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/192) covers [Select Scouts and remain stationary on Core 49.5.0](../development/p4-fixed-movement-495.md). [2095 automated checks](evidence/2026-12-22-p4fm495-native.json) and [both screen checks](evidence/2026-12-22-p4fm495-visible.json) passed.

**P2-SESSION1** in [PR #191](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/191) covers [Show the complete game ID in the Session panel](../development/p2-session-id-wrap.md). [2073 automated checks](evidence/2026-12-22-p2idwrap-native.json) and [both screen checks](evidence/2026-12-22-p2idwrap-visible.json) passed.

**P4-PB495** in [PR #190](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/190) covers [Finish pre-battle actions on Core 49.5.0](../development/p4-pass-prebattle-495.md). [2083 automated checks](evidence/2026-12-22-p4pb495-native.json) and [both screen checks](evidence/2026-12-22-p4pb495-visible.json) passed.

**P4-RD495** in [PR #189](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/189) covers [Pass redeployment on Core 49.5.0](../development/p4-pass-redeployment-495.md). [2077 automated checks](evidence/2026-12-22-p4rd495-native.json) and [both screen checks](evidence/2026-12-22-p4rd495-visible.json) passed.

**P5-BS2** in [PR #188](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/188) covers [Pay for Insane Bravery on Core 49.4.0](../development/p5-bravery-payment-494.md). [2061 automated checks](evidence/2026-12-22-p5bravery2-native.json) and [both screen checks](evidence/2026-12-22-p5bravery2-visible.json) passed.

**P4-A2-495** in [PR #187](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/187) covers [Player A’s second deployment on Core 49.5.0](../development/p4-second-a-deployment-495.md). [2058 automated checks](evidence/2026-12-22-p4seconda495-native.json) and [both screen checks](evidence/2026-12-22-p4seconda495-visible.json) passed.

**P4-A495** in [PR #186](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/186) covers [Player A’s first deployment on Core 49.5.0](../development/p4-first-a-deployment-495.md). [2055 automated checks](evidence/2026-12-22-p4firsta495-native.json) and [both screen checks](evidence/2026-12-22-p4firsta495-visible.json) passed.

**P4-DEP495** in [PR #185](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/185) covers [First Scout deployment on Core 49.5.0](../development/p4-scout-deployment-495.md). [2051 automated checks](evidence/2026-12-22-p4scout495-native.json) and [both screen checks](evidence/2026-12-22-p4scout495-visible.json) passed.

**P2-RES495** in [PR #184](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/184) covers [Reserve declarations on Core 49.5.0](../development/p2-formations-495.md). [2048 automated checks](evidence/2026-12-22-p2formations495-native.json) and [both screen checks](evidence/2026-12-22-p2formations495-visible.json) passed.

**P6-PREF4** in [PR #183](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/183) covers [Export a copy of a staged Arcade profile](../development/p6-export-arcade-copy.md). [2045 automated checks](evidence/2026-12-22-p6export-native.json) and [both screen checks](evidence/2026-12-22-p6export-visible.json) passed.

**P6-PREF3** in [PR #182](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/182) covers [Import two display preferences from an Arcade JSON copy](../development/p6-arcade-preferences.md). [2041 automated checks](evidence/2026-12-22-p6import-native.json) and [both screen checks](evidence/2026-12-22-p6import-visible.json) passed.

**P5-ALLOC2** in [PR #181](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/181) covers [Deep Strike damage allocation on Core 49.4](../development/p5-deep-allocation-494.md). [2039 automated checks](evidence/2026-12-22-p5deepalloc494-native.json) and [both screen checks](evidence/2026-12-22-p5deepalloc494-visible.json) passed.

**P5-DICE2** in [PR #180](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/180) covers [Deep Strike armour saves on Core 49.4](../development/p5-deep-save-494.md). [2023 automated checks](evidence/2026-12-22-p5deepsave494-native.json) and [both screen checks](evidence/2026-12-22-p5deepsave494-visible.json) passed.

**P5-RAPID3** in [PR #179](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/179) covers [Place the Rapid Ingress vehicle on Core 49.4](../development/p5-rapid-placement-494.md). [2010 automated checks](evidence/2026-12-22-p5rapid3-native.json) and [both screen checks](evidence/2026-12-22-p5rapid3-visible.json) passed.

**P5-RAPID2** in [PR #178](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/178) covers [Pay for a Rapid Ingress vehicle on Core 49.4](../development/p5-rapid-target-494.md). [2009 automated checks](evidence/2026-12-22-p5rapid2-native.json) and [both screen checks](evidence/2026-12-22-p5rapid2-visible.json) passed.

**P5-BS1** in [PR #177](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/177) covers [Insane Bravery decline on Core 49.4](../development/p5-insane-bravery-494.md). [1995 automated checks](evidence/2026-12-22-p5bravery494-native.json) and [both screen checks](evidence/2026-12-22-p5bravery494-visible.json) passed.

**P5-RAPID1** in [PR #176](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/176) covers [Free Rapid Ingress decline on Core 49.4](../development/p5-rapid-ingress-494.md). [1974 automated checks](evidence/2026-12-22-p5rapid494-native.json) and [both screen checks](evidence/2026-12-22-p5rapid494-visible.json) passed.

**P5-RESERVE1** in [PR #175](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/175) covers [Fire with reserve units on Core 49.4](../development/p5-reserve-shooting-494.md). [1959 automated checks](evidence/2026-12-22-p5reserve494-native.json) and [both screen checks](evidence/2026-12-22-p5reserve494-visible.json) passed.

**P10-C495** in [PR #174](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/174) covers [Core 49.5.0 secondary missions](../development/p10-core495-client.md). [1941 automated checks](evidence/2026-12-22-client495-native.json) and [both screen checks](evidence/2026-12-22-client495-visible.json) passed.

**P10-R495** in [PR #173](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/173) covers [Isolated Core 49.5.0 host](../development/p10-core495-runtime.md). [1547 automated checks](evidence/2026-12-22-core495-native.json) and [default graphical check](evidence/2026-12-22-core495-visible.json) passed.

**P6-PREF2** in [PR #172](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/172) covers [Saved display and selection preferences](../development/p6-saved-preferences.md). [1891 automated checks](evidence/2026-12-22-p6save-native.json) and [both screen checks](evidence/2026-12-22-p6save-visible.json) passed.

**P6-PREF1** in [PR #171](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/171) covers [Display and selection preferences](../development/p6-display-preferences.md). [1886 automated checks](evidence/2026-12-22-p6prefs-native.json) and [both screen checks](evidence/2026-12-22-p6prefs-visible.json) passed.

**P3-ZONE2** in [PR #170](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/170) covers [Stepped deployment zones on Core 49.4](../development/p3-stepped-zones.md). [1897 automated checks](evidence/2026-12-22-p3stepped-native.json) and [both screen checks](evidence/2026-12-22-p3stepped-visible.json) passed.

**P2-PRESET2** in [PR #169](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/169) covers [Battlefield selection for Two Warlords on Core 49.4](../development/p2-warlord-fields-494.md). [1894 automated checks](evidence/2026-12-22-p2fields494-native.json) and [both screen checks](evidence/2026-12-22-p2fields494-visible.json) passed.

**P5-MATRIX4** in [PR #168](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/168) covers [Resolve both rifle attacks on Core 49.4](../development/p5-split-outcomes-494.md). The [first history check failed](evidence/2026-12-22-p5splitend494-initial-screen.json). [1878 automated checks](evidence/2026-12-22-p5splitend494-native.json) and [both screen checks](evidence/2026-12-22-p5splitend494-visible.json) passed.

**P5-ALLOC1** in [PR #167](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/167) covers [Scout damage allocation on Core 49.4](../development/p5-scout-allocation-494.md). [1866 automated checks](evidence/2026-12-22-p5alloc494-native.json) and [both screen checks](evidence/2026-12-22-p5alloc494-visible.json) passed.

**P5-DICE1** in [PR #166](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/166) covers [Round-two shooting dice on Core 49.4](../development/p5-shooting-dice-494.md). [1863 automated checks](evidence/2026-12-22-p5dice494-native.json) and [both screen checks](evidence/2026-12-22-p5dice494-visible.json) passed.

**P5-MATRIX3** in [PR #165](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/165) covers [Target resolution order after split fire on Core 49.4](../development/p5-target-order-494.md). [1860 automated checks](evidence/2026-12-22-p5resolve494-native.json) and [both screen checks](evidence/2026-12-22-p5resolve494-visible.json) passed.

**P3-OWN1** in [PR #164](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/164) covers [Player markings on placed models](../development/p3-owner-markings.md). [1844 automated checks](evidence/2026-12-22-p3owners-native.json) and [both screen checks](evidence/2026-12-22-p3owners-visible.json) passed.

**P5-MATRIX2** in [PR #163](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/163) covers [Split fire between two enemies on Core 49.4](../development/p5-split-fire-494.md). [1842 automated checks](evidence/2026-12-22-p5split494-native.json) and [both screen checks](evidence/2026-12-22-p5split494-visible.json) passed.

**P7-WATCH3** in [PR #162](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/162) covers [Delayed secondary missions on Core 49.4](../development/p7-delayed-missions-494.md). [1830 automated checks](evidence/2026-12-22-p7missions494-native.json) and [both screen checks](evidence/2026-12-22-p7missions494-visible.json) passed.

**P5-VP1** in [PR #161](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/161) covers [Public turn-end victory points on Core 49.4](../development/p5-turn-awards-494.md). [1819 automated checks](evidence/2026-12-22-p5awards494-native.json) and [both screen checks](evidence/2026-12-22-p5awards494-visible.json) passed.

**P5-MATRIX1** in [PR #160](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/160) covers [One Scout rifle against three enemy units on Core 49.4](../development/p5-scout-reply-494.md). [1817 automated checks](evidence/2026-12-22-p5matrix494-native.json) and [both screen checks](evidence/2026-12-22-p5matrix494-visible.json) passed.

**P3-SEL9** in [PR #159](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/159) covers [Placed unit names on Core 49.4](../development/p3-placed-names-494.md). [1789 automated checks](evidence/2026-12-22-p3names494-native.json) and [both screen checks](evidence/2026-12-22-p3names494-visible.json) passed.

**P2-RETURN1** in [PR #158](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/158) covers [Return to start and reopen a game on Core 49.4](../development/p2-return-start-494.md). [1785 automated checks](evidence/2026-12-22-p2return494-native.json) and [both screen checks](evidence/2026-12-22-p2return494-visible.json) passed.

**P5-HOLD1** in [PR #157](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/157) covers [Normal shooting after both reserve arrivals on Core 49.4](../development/p5-late-hold-494.md). [1765 automated checks](evidence/2026-12-22-p5latehold494-native.json) and [all four screen checks](evidence/2026-12-22-p5latehold494-visible.json) passed.

**P5-ACT2** in [PR #156](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/156) covers [Start Cleanse with a second unit available on Core 49.4](../development/p5-cleanse-start-494.md). [1752 automated checks](evidence/2026-12-22-p5cleansestart494-native.json) and [both screen checks](evidence/2026-12-22-p5cleansestart494-visible.json) passed.

**P5-ACT1** in [PR #155](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/155) covers [Fixed Cleanse before Shooting on Core 49.4](../development/p5-cleanse-494.md). [1733 automated checks](evidence/2026-12-22-p5cleanse494-native.json) and [both screen checks](evidence/2026-12-22-p5cleanse494-visible.json) passed.

**P2-PRESET1** in [PR #154](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/154) covers [Create a Two Warlords game on Core 49.4](../development/p2-warlord-preset-494.md). [1720 automated checks](evidence/2026-12-22-p2warlord494-native.json) and [both screen checks](evidence/2026-12-22-p2warlord494-visible.json) passed.

**P5-BSH2** in [PR #153](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/153) covers [B’s first Normal Scout weapon group on Core 49.4](../development/p5-b-order-494.md). [1705 automated checks](evidence/2026-12-22-p5border494-native.json) and [both screen checks](evidence/2026-12-22-p5border494-visible.json) passed.

**P5-BSH1** in [PR #152](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/152) covers [B’s Normal Scout shooting declaration on Core 49.4](../development/p5-b-shooting-494.md). [1688 automated checks](evidence/2026-12-22-p5bshoot494-native.json) and [both screen checks](evidence/2026-12-22-p5bshoot494-visible.json) passed.

**P4-FRESH4** in [PR #151](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/151) covers [Fixed mission from Create through the result on Core 49.4](../development/p4-match-494.md). [1674 automated checks](evidence/2026-12-21-p4match494-native.json) and [all six screen checks](evidence/2026-12-22-p4match494-visible.json) passed.

**P4-FRESH3** in [PR #150](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/150) covers [Both opening turns from Create a game on Core 49.4](../development/p4-fresh-round-494.md). [1665 automated checks](evidence/2026-12-21-p4round494-native.json) and [both screen checks](evidence/2026-12-21-p4round494-visible.json) passed.

**P5-HI3** in [PR #149](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/149) covers [Khârn’s interrupted Charge on Core 49.4](../development/p5-heroic-charge-494.md). [1654 automated checks](evidence/2026-12-21-p5herosingle494-native.json) and [both screen checks](evidence/2026-12-21-p5herosingle494-visible.json) passed.

**P5-CMD1** in [PR #148](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/148) covers [Command stratagem review on Core 49.4](../development/p5-command-stratagem-494.md). [1631 automated checks](evidence/2026-12-21-p5unshake494-native.json) and [both screen checks](evidence/2026-12-21-p5unshake494-visible.json) passed.

**P5-ABILITY1** in [PR #147](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/147) covers [Command ability choices on Core 49.4](../development/p5-command-ability-494.md). [1618 automated checks](evidence/2026-12-21-p5commandmode494-native.json) and [both screen checks](evidence/2026-12-21-p5commandmode494-visible.json) passed.

**P5-MSN1** in [PR #146](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/146) covers [Punishment target on Core 49.4](../development/p5-punishment-494.md). [1608 automated checks](evidence/2026-12-21-p5punishment494-native.json) and [both screen checks](evidence/2026-12-21-p5punishment494-visible.json) passed.

**P5-QTY1** in [PR #145](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/145) covers [Coterie pledge quantity on Core 49.4](../development/p5-pledge-quantity-494.md). [1600 automated checks](evidence/2026-12-21-p5pledge494-native.json) and [both screen checks](evidence/2026-12-21-p5pledge494-visible.json) passed.

**P2-TURN1** in [PR #144](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/144) covers [Battle round and active player in the HUD](../development/p2-battle-turn.md). [1593 automated checks](evidence/2026-12-21-p2turn-native.json) and [all three screen checks](evidence/2026-12-21-p2turn-visible.json) passed.

**P5-BLS3** in [PR #143](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/143) covers [One round-two Blessing for B on Core 49.4](../development/p5-blessing-choice-494.md). [1590 automated checks](evidence/2026-12-21-p5blessingchoice494-native.json) and [both screen checks](evidence/2026-12-21-p5blessingchoice494-visible.json) passed.

**P5-BLS2** in [PR #142](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/142) covers [Second player’s round-two Blessings offer on Core 49.4](../development/p5-blessings-second-494.md). [1572 automated checks](evidence/2026-12-21-p5blessingssecond494-native.json) and [both screen checks](evidence/2026-12-21-p5blessingssecond494-visible.json) passed.

**P5-BLS1** in [PR #141](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/141) covers [Round-two Blessings dice on Core 49.4](../development/p5-blessings-pool-494.md). [1556 automated checks](evidence/2026-12-21-p5blessings494-native.json) and [both screen checks](evidence/2026-12-21-p5blessings494-visible.json) passed.

**P4-FRESH2** in [PR #140](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/140) covers [A complete opening turn from Create a game on Core 49.4](../development/p4-fresh-turn-494.md). [1554 automated checks](evidence/2026-12-21-p4turn494-native.json) and [both screen checks](evidence/2026-12-21-p4turn494-visible.json) passed.

**P3-SEL8** in [PR #139](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/139) covers [Inspect individual Scout rifle bearers on Core 49.4](../development/p3-rifle-inspection.md). [1538 automated checks](evidence/2026-12-21-p3rifle-native.json) and [both screen checks](evidence/2026-12-21-p3rifle-visible.json) passed.

**P5-SKIP1** in [PR #138](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/138) covers [Units skipped at the end of Shooting on Core 49.4](../development/p5-shooting-skip-494.md). [1537 automated checks](evidence/2026-12-21-p5skip494-native.json) and [both screen checks](evidence/2026-12-21-p5skip494-visible.json) passed.

**P5-HI2** in [PR #137](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/137) covers [Into the Fray on Core 49.4](../development/p5-heroic-paid-494.md). [1529 automated checks](evidence/2026-12-21-p5heroicpaid494-native.json) and [both screen checks](evidence/2026-12-21-p5heroicpaid494-visible.json) passed.

**P4-FRESH1** in [PR #136](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/136) covers [New local game through the first Normal Move](../development/p4-fresh-match.md). [1514 automated checks](evidence/2026-12-21-p4fresh-native.json) and [both screen checks](evidence/2026-12-21-p4fresh-visible.json) passed.

**P3-SEL7** in [PR #135](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/135) covers [Inspect reserve choices from the roster and Action panel](../development/p3-reserve-focus.md). [1503 automated checks](evidence/2026-12-21-p3reservefocus-native.json) and [both screen checks](evidence/2026-12-21-p3reservefocus-visible.json) passed.

**P5-HI1** in [PR #134](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/134) covers [Heroic Intervention decline on Core 49.4](../development/p5-heroic-decline-494.md). [1502 automated checks](evidence/2026-12-21-p5heroic494-native.json) and [both screen checks](evidence/2026-12-21-p5heroic494-visible.json) passed.

**P5-SQUAD9** in [PR #133](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/133) covers [Normal Scout volley through defender resolution on Core 49.4](../development/p5-normal-volley-494.md). [1483 automated checks](evidence/2026-12-21-p5normalvolley494-native.json) and [both screen checks](evidence/2026-12-21-p5normalvolley494-visible.json) passed.

**P5-SQUAD8** in [PR #132](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/132) covers [Five Normal weapon groups on Core 49.4](../development/p5-full-order-494.md). [1466 automated checks](evidence/2026-12-21-p5fullorder494-native.json) and [both screen checks](evidence/2026-12-21-p5fullorder494-visible.json) passed.

**P4-MV7** in [PR #131](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/131) covers [Vehicle Advance on a rectangle or ellipse](../development/p4-vehicle-advance.md). [1456 automated checks](evidence/2026-12-21-p4vehicleadv-native.json) and [both screen checks](evidence/2026-12-21-p4vehicleadv-visible.json) passed.

**P4-CH4** in [PR #130](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/130) covers [Optional two-target Charge Move on Core 49.4](../development/p4-pair-decline-494.md). [1444 automated checks](evidence/2026-12-21-p4pairdecline494-native.json) and [both screen checks](evidence/2026-12-21-p4pairdecline494-visible.json) passed.

**P5-SQUAD7** in [PR #129](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/129) covers [Five eligible Scout rifles on Core 49.4](../development/p5-full-squad-494.md). [1436 automated checks](evidence/2026-12-20-p5fullsquad494-native.json) and [both screen checks](evidence/2026-12-20-p5fullsquad494-visible.json) passed.

**P5-SQUAD6** in [PR #128](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/128) covers [One eligible Scout rifle on Core 49.4](../development/p5-solo-scout-494.md). [1425 automated checks](evidence/2026-12-20-p5soloscout494-native.json) and [both screen checks](evidence/2026-12-20-p5soloscout494-visible.json) passed.

**P5-SQUAD5** in [PR #127](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/127) covers [Two or three eligible Scout rifles on Core 49.4](../development/p5-short-squad-494.md). [1412 automated checks](evidence/2026-12-20-p5shortsquad494-native.json) and [both screen checks](evidence/2026-12-20-p5shortsquad494-visible.json) passed.

**P3-SEL6** in [PR #126](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/126) covers [Inspect overlapping models on the board](../development/p3-overlap-selection.md). [1400 automated checks](evidence/2026-12-20-p3overlap-native.json) and [both screen checks](evidence/2026-12-20-p3overlap-visible.json) passed.

**P5-FI15** in [PR #125](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/125) covers [Terror of Khorne against two enemies on Core 49.4](../development/p5-fight-pair-494.md). [1399 automated checks](evidence/2026-12-20-p5fightpair494-native.json) and [both screen checks](evidence/2026-12-20-p5fightpair494-visible.json) passed.

**P5-CH7** in [PR #124](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/124) covers [Two Crushing Impact choices on Core 49.4](../development/p5-impact-pair-494.md). [1385 automated checks](evidence/2026-12-20-p5impactpair494-native.json) and [both screen checks](evidence/2026-12-20-p5impactpair494-visible.json) passed.

**P4-CH3** in [PR #123](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/123) covers [Charge Move against two targets on Core 49.4](../development/p4-charge-pair-494.md). [1372 automated checks](evidence/2026-12-20-p4chargepair494-native.json) and [both screen checks](evidence/2026-12-20-p4chargepair494-visible.json) passed.

**P5-CH6** in [PR #122](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/122) covers [Two Charge targets on Core 49.4](../development/p5-charge-pair-494.md). [1361 automated checks](evidence/2026-12-20-p5chargepair494-native.json) and [both screen checks](evidence/2026-12-20-p5chargepair494-visible.json) passed.

**P5-SQUAD4** in [PR #121](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/121) covers [Second Scout hit and the next roll on Core 49.4](../development/p5-second-hit-494.md). [1347 automated checks](evidence/2026-12-20-p5secondhit494-native.json) and [both screen checks](evidence/2026-12-20-p5secondhit494-visible.json) passed.

**P5-ASSAULT2** in [PR #120](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/120) covers [Assault Scout weapon order on Core 49.4](../development/p5-assault-order-494.md). [1330 automated checks](evidence/2026-12-20-p5assaultorder494-native.json) and [both screen checks](evidence/2026-12-20-p5assaultorder494-visible.json) passed.

**P5-ASSAULT1** in [PR #119](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/119) covers [Assault shooting after an Advance on Core 49.4](../development/p5-assault-squad-494.md). [1312 automated checks](evidence/2026-12-20-p5assault494-native.json) and [both screen checks](evidence/2026-12-20-p5assault494-visible.json) passed.

**P4-IN5** in [PR #118](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/118) covers [Strategic Reserves for ordinary squads on Core 49.4](../development/p4-reserve-squad-494.md). [1290 automated checks](evidence/2026-12-20-p4squad494-native.json) and [both screen checks](evidence/2026-12-20-p4squad494-visible.json) passed.

**P4-IN4** in [PR #117](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/117) covers [Three-model reserve arrivals on Core 49.4](../development/p4-reserve-arrivals-494.md). [1282 automated checks](evidence/2026-12-20-p4arrivals494-native.json) and [both screen checks](evidence/2026-12-20-p4arrivals494-visible.json) passed.

**P4-IN3** in [PR #116](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/116) covers [Choice of reserve arrival method on Core 49.4](../development/p4-reserve-method-494.md). [1271 automated checks](evidence/2026-12-20-p4method494-native.json) and [both screen checks](evidence/2026-12-20-p4method494-visible.json) passed.

**P5-TAC4** in [PR #115](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/115) covers [Tactical discard privacy on both Core profiles](../development/p5-tactical-privacy.md). [1254 automated checks](evidence/2026-12-20-p5privacy-native.json) and [both screen checks](evidence/2026-12-20-p5privacy-visible.json) passed.

**P5-TAC3** in [PR #114](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/114) covers [End-of-Command Tactical replacement on Core 49.4](../development/p5-mission-replace-494.md). [1253 automated checks](evidence/2026-12-20-p5replace494-native.json) and [both screen checks](evidence/2026-12-20-p5replace494-visible.json) passed.

**P5-TAC2** in [PR #113](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/113) covers [New Orders for Tactical missions on Core 49.4](../development/p5-new-orders-494.md). [1239 automated checks](evidence/2026-12-20-p5orders494-native.json) and [both screen checks](evidence/2026-12-20-p5orders494-visible.json) passed.

**P5-TAC1** in [PR #112](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/112) covers [Tactical mission draw on Core 49.4](../development/p5-tactical-draw-494.md). [1224 automated checks](evidence/2026-12-20-p5tactical494-native.json) and [both screen checks](evidence/2026-12-20-p5tactical494-visible.json) passed.

**P5-SQUAD3** in [PR #111](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/111) covers [Normal Scout hit dice on Core 49.4](../development/p5-normal-hit-494.md). [1213 automated checks](evidence/2026-12-20-p5normalhit494-native.json) and [both screen checks](evidence/2026-12-20-p5normalhit494-visible.json) passed.

**P5-SQUAD2** in [PR #110](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/110) covers [Normal Scout weapon order on Core 49.4](../development/p5-normal-order-494.md). [1201 automated checks](evidence/2026-12-20-p5normalorder494-native.json) and [both screen checks](evidence/2026-12-20-p5normalorder494-visible.json) passed.

**P5-SQUAD1** in [PR #109](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/109) covers [Normal Scout shooting on Core 49.4](../development/p5-normal-squad-494.md). [1188 automated checks](evidence/2026-12-20-p5squad494-native.json) and [both screen checks](evidence/2026-12-20-p5squad494-visible.json) passed.

**P5-SNAP8** in [PR #108](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/108) covers [Paid armour re-roll during Fire Overwatch on Core 49.4](../development/p5-overwatch-reroll-494.md). [1172 automated checks](evidence/2026-12-20-p5reroll494-native.json) and [both screen checks](evidence/2026-12-20-p5reroll494-visible.json) passed.

**P5-SNAP7** in [PR #107](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/107) covers [Scout allocation during Fire Overwatch on Core 49.4](../development/p5-overwatch-allocation-494.md). [1163 automated checks](evidence/2026-12-20-p5allocate494-native.json) and [both screen checks](evidence/2026-12-20-p5allocate494-visible.json) passed.

**P5-SNAP6** in [PR #106](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/106) covers [Keep an armour save during Fire Overwatch on Core 49.4](../development/p5-overwatch-keep-494.md). [1150 automated checks](evidence/2026-12-20-p5keep494-native.json) and [both screen checks](evidence/2026-12-20-p5keep494-visible.json) passed.

**P5-SNAP5** in [PR #105](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/105) covers [Fire Overwatch armour save details on Core 49.4](../development/p5-overwatch-armour-494.md). [1142 automated checks](evidence/2026-12-20-p5armour494-native.json) and [both screen checks](evidence/2026-12-20-p5armour494-visible.json) passed.

**P5-SNAP4** in [PR #104](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/104) covers [Short Fire Overwatch volleys on Core 49.4](../development/p5-overwatch-remaining-494.md). [1131 automated checks](evidence/2026-12-20-p5pair494-native.json) and [both screen checks](evidence/2026-12-20-p5pair494-visible.json) passed.

**P5-SNAP3** in [PR #103](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/103) covers [Fire Overwatch weapon order on Core 49.4](../development/p5-overwatch-order-494.md). [1110 automated checks](evidence/2026-12-20-p5order494-native.json) and [both screen checks](evidence/2026-12-20-p5order494-visible.json) passed.

**P5-SNAP2** in [PR #102](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/102) covers [Multiple Fire Overwatch rifles on Core 49.4](../development/p5-overwatch-volley-494.md). [1092 automated checks](evidence/2026-12-20-p5volley494-native.json) and [both screen checks](evidence/2026-12-20-p5volley494-visible.json) passed.

**P5-SNAP1** in [PR #101](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/101) covers [One Fire Overwatch rifle on Core 49.4](../development/p5-overwatch-snap-494.md). [1082 automated checks](evidence/2026-12-20-p5snap494-native.json) and [both screen checks](evidence/2026-12-20-p5snap494-visible.json) passed.

**P7-WATCH2** in [PR #100](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/100) covers [Delayed setup status on Core 49.4](../development/p7-delayed-setup-494.md). [1071 automated checks](evidence/2026-12-20-p7status494-native.json) and [both screen checks](evidence/2026-12-20-p7status494-visible.json) passed.

**P4-CH2** in [PR #99](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/99) covers [Optional Charge Move on Core 49.4](../development/p4-charge-decline-494.md). [1035 automated checks](evidence/2026-12-20-p4ch494-native.json) and [both screen checks](evidence/2026-12-20-p4ch494-visible.json) passed.

**P5-OWUSE494** in [PR #98](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/98) covers [Fire Overwatch activation on Core 49.4](../development/p5-overwatch-use-494.md). [1027 automated checks](evidence/2026-12-20-p5owuse494-native.json) and [both screen checks](evidence/2026-12-20-p5owuse494-visible.json) passed.

**P5-COUSE494** in [PR #97](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/97) covers [Counteroffensive activation on Core 49.4](../development/p5-counteroffensive-use-494.md). [1017 automated checks](evidence/2026-12-20-p5couse494-native.json) and [both screen checks](evidence/2026-12-20-p5couse494-visible.json) passed.

**P5-CO494** in [PR #96](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/96) covers [Counteroffensive decline on Core 49.4](../development/p5-counteroffensive-494.md). [1006 automated checks](evidence/2026-12-20-p5co494-native.json) and [both screen checks](evidence/2026-12-20-p5co494-visible.json) passed.

**P5-OW494** in [PR #95](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/95) covers [Fire Overwatch decline on Core 49.4](../development/p5-overwatch-494.md). [994 automated checks](evidence/2026-12-20-p5ow494-native.json) and [both screen checks](evidence/2026-12-20-p5ow494-visible.json) passed.

**P10-C494** in [PR #94](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/94) covers [Core 49.4.0 player sessions](../development/p10-core494-client.md). [982 automated checks](evidence/2026-12-20-client494-native.json) and [all three screen checks](evidence/2026-12-20-client494-visible.json) passed.

**P10-R494** in [PR #93](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/93) covers [Core 49.4.0 development host](../development/p10-core494-runtime.md). [Host and offline checks](evidence/2026-12-20-core494-native.json) and [the default game check](evidence/2026-12-20-core494-visible.json) passed.

**P6-HUD2** in [PR #92](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/92) covers [Compact Action panel](../development/p6-compact-actions.md). [941 automated checks](evidence/2026-12-20-p6compact-native.json) and [both screen checks](evidence/2026-12-20-p6compact-visible.json) passed.

**P4-BF3** in [PR #91](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/91) covers [Swift as the Wind](../development/p4-swift-as-the-wind.md). [940 automated checks](evidence/2026-12-20-p4swift-native.json) and [both screen checks](evidence/2026-12-20-p4swift-visible.json) passed.

**P4-FURY2** in [PR #90](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/90) covers [Forgefiend Surge](../development/p4-forgefiend-surge.md). [931 automated checks](evidence/2026-12-20-p4surgepath-native.json) and [both screen checks](evidence/2026-12-20-p4surgepath-visible.json) passed.

**P4-FURY1** in [PR #89](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/89) covers [Goaded to Fury](../development/p4-goaded-to-fury.md). [921 automated checks](evidence/2026-12-20-p4fury-native.json) and [both screen checks](evidence/2026-12-20-p4fury-visible.json) passed.

**P5-SH11** in [PR #88](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/88) covers [Ranger rifle](../development/p5-ranger-rifle.md). [902 automated checks](evidence/2026-12-19-p5rifle-native.json) and [both screen checks](evidence/2026-12-19-p5rifle-visible.json) passed.

**P4-BF2** in [PR #87](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/87) covers [Flitting Shadows paths](../development/p4-flitting-shadows.md). [887 automated checks](evidence/2026-12-19-p4flitting-native.json) and [both screen checks](evidence/2026-12-19-p4flitting-visible.json) passed.

**P4-BF1** in [PR #86](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/86) covers [Battle Focus](../development/p4-battle-focus.md). [870 automated checks](evidence/2026-12-19-p4focus-native.json) and [both screen checks](evidence/2026-12-19-p4focus-visible.json) passed.

**P3-OBJ1** in [PR #85](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/85) covers [Objective hover](../development/p3-objective-hover.md). [857 automated checks](evidence/2026-12-19-p3objective-native.json) and [both screen checks](evidence/2026-12-19-p3objective-visible.json) passed.

**P7-WATCH1** in [PR #84](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/84) covers [Delayed spectator status](../development/p7-delayed-status.md). [855 automated checks](evidence/2026-12-19-p7watch-native.json) and [both screen checks](evidence/2026-12-19-p7watch-visible.json) passed.

**P5-SH10** in [PR #83](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/83) covers [D3 attack count](../development/p5-d3-attack-count.md). [796 automated checks](evidence/2026-12-19-p5d3-native.json) and [both screen checks](evidence/2026-12-19-p5d3-visible.json) passed.

**P4-MV6** in [PR #82](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/82) covers [Oval Normal Move](../development/p4-oval-normal-move.md). [786 automated checks](evidence/2026-12-19-p4ovalmv-native.json) and [both screen checks](evidence/2026-12-19-p4ovalmv-visible.json) passed.

**P3-SEL5** in [PR #81](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/81) covers [Model inspector ID](../development/p3-inspector-id.md). [773 automated checks](evidence/2026-12-19-p3inspector-native.json) and [both screen checks](evidence/2026-12-19-p3inspector-visible.json) passed.

**P2-OPENB** in [PR #80](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/80) covers [Open as B](../development/p2-open-as-b.md). [773 automated checks](evidence/2026-12-19-p2openb-native.json) and [both screen checks](evidence/2026-12-19-p2openb-visible.json) passed.

**P4-DEP5** in [PR #79](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/79) covers [Oval deployment](../development/p4-oval-deployment.md). [770 automated checks](evidence/2026-12-19-p4ovaldep-native.json) and [both screen checks](evidence/2026-12-19-p4ovaldep-visible.json) passed.

**P5-SH9** in [PR #78](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/78) covers [Physical weapon copies](../development/p5-physical-weapons.md). [757 automated checks](evidence/2026-12-19-p5physical-native.json) and [both screen checks](evidence/2026-12-19-p5physical-visible.json) passed.

**P3-OVAL1** in [PR #77](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/77) covers [Oval inspection](../development/p3-oval-inspection.md). [749 automated checks](evidence/2026-12-19-p3oval-native.json) and [both screen checks](evidence/2026-12-19-p3oval-visible.json) passed.

**P5-SH8** in [PR #76](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/76) covers [Hold fire](../development/p5-hold-fire.md). [740 automated checks](evidence/2026-12-19-p5empty-native.json) and [both screen checks](evidence/2026-12-19-p5empty-visible.json) passed.

**P3-SEL4** in [PR #75](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/75) covers [Ground model identifiers](../development/p3-ground-model-ids.md). [731 automated checks](evidence/2026-12-19-p3rowid-fixed-native.json) and [both screen checks](evidence/2026-12-19-p3rowid-visible.json) passed.

**P4-DEP4** in [PR #74](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/74) covers [Rectangular deployment](../development/p4-rectangular-deployment.md). [731 automated checks](evidence/2026-12-19-p4rectdeploy-native.json) and [both screen checks](evidence/2026-12-19-p4rectdeploy-visible.json) passed.

**P4-MV5** in [PR #73](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/73) covers [Rectangular Normal Move](../development/p4-rectangular-normal-move.md). [722 automated checks](evidence/2026-12-19-p4rectmove-native.json) and [both screen checks](evidence/2026-12-19-p4rectmove-visible.json) passed.

**P3-ZONE1** in [PR #72](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/72) covers [Deployment zones](../development/p3-deployment-zones.md). [707 automated checks](evidence/2026-12-19-p3zone-native.json) and [both screen checks](evidence/2026-12-19-p3zone-visible.json) passed.

**P5-END3** in [PR #71](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/71) covers [Game completion](../development/p5-game-complete.md). [703 automated checks](evidence/2026-12-19-p5complete-native.json) and [both screen checks](evidence/2026-12-19-p5complete-visible.json) passed.

**P4-TR2** in [PR #70](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/70) covers [Ranger path](../development/p4-ranger-path.md). [692 automated checks](evidence/2026-12-19-p4rpath-native.json) and [both screen checks](evidence/2026-12-19-p4rpath-visible.json) passed.

**P4-TR1** in [PR #69](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/69) covers [Ranger reaction](../development/p4-ranger-reaction.md). [683 automated checks](evidence/2026-12-19-p4surge-native.json) and [both screen checks](evidence/2026-12-19-p4surge-visible.json) passed.

**P3-SEL3** in [PR #68](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/68) covers [Board hover](../development/p3-board-hover.md). [670 automated checks](evidence/2026-12-19-p3hover-native.json) and [both screen checks](evidence/2026-12-19-p3hover-visible.json) passed.

**P3-GRID1** in [PR #67](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/67) covers [Board grid](../development/p3-board-grid.md). [668 automated checks](evidence/2026-12-19-p3grid-native.json) and [both screen checks](evidence/2026-12-19-p3grid-visible.json) passed.

**P3-SEL2** in [PR #66](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/66) covers [Roster focus](../development/p3-roster-focus.md). [666 automated checks](evidence/2026-12-19-p3roster-native.json) and [both screen checks](evidence/2026-12-19-p3roster-visible.json) passed.

**P5-FI14** in [PR #65](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/65) covers [Frenzied Resilience](../development/p5-frenzied-resilience.md). [664 automated checks](evidence/2026-12-19-p5resilience-native.json) and [both screen checks](evidence/2026-12-19-p5resilience-visible.json) passed.

**P5-END2** in [PR #64](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/64) covers [Public CP and VP](../development/p5-public-points.md). [654 automated checks](evidence/2026-12-19-p5points-native.json) and [both screen checks](evidence/2026-12-19-p5points-visible.json) passed.

**P4-MV4** in [PR #63](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/63) covers [Desperate Escape](../development/p4-desperate-escape.md). [650 automated checks](evidence/2026-12-19-p4escape-native.json) and [both screen checks](evidence/2026-12-19-p4escape-visible.json) passed.

**P4-MV3** in [PR #62](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/62) covers [Ordered Retreat](../development/p4-ordered-retreat.md). [643 automated checks](evidence/2026-12-19-p4retreat-native.json) and [both screen checks](evidence/2026-12-19-p4retreat-visible.json) passed.

**P5-END1** in [PR #61](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/61) covers [End of turn scoring order](../development/p5-score-order.md). [622 automated checks](evidence/2026-12-19-p5order-native.json) and [both screen checks](evidence/2026-12-19-p5order-visible.json) passed.

**P5-FI13** in [PR #60](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/60) covers [Counteroffensive diagnostic](../development/p5-counteroffensive.md). [606 automated checks](evidence/2026-12-19-p5counter-native.json) and [both screen checks](evidence/2026-12-19-p5counter-visible.json) passed.

**P5-FI12** in [PR #59](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/59) covers [Paid invulnerable save](../development/p5-melee-save.md). [597 automated checks](evidence/2026-12-19-p5save-native.json) and [both screen checks](evidence/2026-12-19-p5save-visible.json) passed.

**P5-FI11** in [PR #58](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/58) covers [Return attack and ongoing Consolidation](../development/p5-return-fight.md). [585 automated checks](evidence/2026-12-19-p5return-native.json) and [both screen checks](evidence/2026-12-19-p5return-visible.json) passed.

**P4-FI2** in [PR #57](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/57) covers [Consolidate in place](../development/p4-fight-consolidate.md). [574 automated checks](evidence/2026-12-19-p4consolidate-native.json) and [both screen checks](evidence/2026-12-19-p4consolidate-visible.json) passed.

**P5-FI10** in [PR #56](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/56) covers [Defender saves and damage](../development/p5-melee-damage.md). [556 automated checks](evidence/2026-12-19-p5damage-native.json) and [both screen checks](evidence/2026-12-19-p5damage-visible.json) passed.

**P5-FI9** in [PR #55](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/55) covers [Melee wound re-roll](../development/p5-melee-reroll.md). [540 automated checks](evidence/2026-12-19-p5reroll-native.json) and [both screen checks](evidence/2026-12-19-p5reroll-visible.json) passed.

**P5-FI8** in [PR #54](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/54) covers [Hit result and wound offer](../development/p5-fight-wound.md). [524 automated checks](evidence/2026-12-19-p5wound-native.json) and [both screen checks](evidence/2026-12-19-p5wound-visible.json) passed.

**P5-FI7** in [PR #53](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/53) covers [Melee hit roll](../development/p5-melee-hit-roll.md). [510 automated checks](evidence/2026-12-19-p5hit-native.json) and [both screen checks](evidence/2026-12-19-p5hit-visible.json) passed.

**P5-FI6** in [PR #52](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/52) covers [Melee declaration](../development/p5-melee-declaration.md). [497 automated checks](evidence/2026-12-19-p5melee-native.json) and [both screen checks](evidence/2026-12-19-p5melee-visible.json) passed.

**P5-FI5** in [PR #51](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/51) covers [Selected fighter stratagem](../development/p5-selected-fighter.md). [483 automated checks](evidence/2026-12-19-p5clarity-native.json) and [both screen checks](evidence/2026-12-19-p5clarity-visible.json) passed.

**P5-FI4** in [PR #50](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/50) covers [Fight activation](../development/p5-fight-activation.md). [471 automated checks](evidence/2026-12-19-p5fighter-native.json) and [both screen checks](evidence/2026-12-19-p5fighter-visible.json) passed.

**P5-FI3** in [PR #49](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/49) covers [Fight stratagem](../development/p5-fight-stratagem.md). [459 automated checks](evidence/2026-12-19-p5hack-native.json) and [both screen checks](evidence/2026-12-19-p5hack-visible.json) passed.

**P4-FI1** in [PR #48](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/48) covers [Fight Pile In](../development/p4-fight-pile-in.md). [450 automated checks](evidence/2026-12-19-p4pile-native.json) and [both screen checks](evidence/2026-12-19-p4pile-visible.json) passed.

**P5-FI2** in [PR #47](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/47) covers [Battle-shock result](../development/p5-battle-shock-result.md). [432 automated checks](evidence/2026-12-19-p5shock-native.json) and [both screen checks](evidence/2026-12-19-p5shock-visible.json) passed.

**P5-FI1** in [PR #46](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/46) covers [Fight start ability](../development/p5-fight-start.md). [429 automated checks](evidence/2026-12-19-p5terror-native.json) and [both screen checks](evidence/2026-12-19-p5terror-visible.json) passed.

**P5-CH5** in [PR #45](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/45) covers [Crushing Impact offer](../development/p5-crushing-impact.md). [417 automated checks](evidence/2026-12-19-p5impact-native.json) and [both screen checks](evidence/2026-12-19-p5impact-visible.json) passed.

**P5-CH4** in [PR #44](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/44) covers [Missed Charge](../development/p5-charge-miss.md). [409 automated checks](evidence/2026-12-19-p5miss-native.json) and [both screen checks](evidence/2026-12-19-p5miss-visible.json) passed.

**P4-CH1** in [PR #43](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/43) covers [Charge Move](../development/p4-charge-move.md). [400 automated checks](evidence/2026-12-19-p4chmove-native.json) and [both screen checks](evidence/2026-12-19-p4chmove-visible.json) passed.

**P5-CH3** in [PR #42](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/42) covers [Charge target selection](../development/p5-charge-target.md). [390 automated checks](evidence/2026-12-19-p5target-native.json) and [both screen checks](evidence/2026-12-19-p5target-visible.json) passed.

**P5-CH2** in [PR #41](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/41) covers [Charge re-roll offer](../development/p5-charge-roll.md). [381 automated checks](evidence/2026-12-18-p5chroll-native.json) and [both screen checks](evidence/2026-12-18-p5chroll-visible.json) passed.

**P5-CH1** in [PR #40](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/40) covers [Charge unit selection](../development/p5-charge-selection.md). [372 automated checks](evidence/2026-12-18-p5charge-native.json) and [both screen checks](evidence/2026-12-18-p5charge-visible.json) passed.

**P5-SH7** in [PR #39](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/39) covers [Attack roll result](../development/p5-attack-outcome.md). [360 automated checks](evidence/2026-12-18-p5outcome-native.json) and [both screen checks](evidence/2026-12-18-p5outcome-visible.json) passed.

**P5-SH6** in [PR #38](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/38) covers [Weapon group order](../development/p5-weapon-order.md). [356 automated checks](evidence/2026-12-18-p5group-native.json) and [both screen checks](evidence/2026-12-18-p5group-visible.json) passed.

**P5-SH5** in [PR #37](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/37) covers [Two-weapon declaration](../development/p5-shooting-multiple.md). [344 automated checks](evidence/2026-12-18-p5multi-native.json) and [both screen checks](evidence/2026-12-18-p5multi-visible.json) passed.

**P5-SH4** in [PR #36](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/36) covers [Attack die selection](../development/p5-attack-die.md). [331 automated checks](evidence/2026-12-18-p5die-native.json) and [both screen checks](evidence/2026-12-18-p5die-visible.json) passed.

**P6-EXIT1** in [PR #35](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/35) covers [Viewport shutdown](../development/p6-viewport-shutdown.md). [318 automated checks](evidence/2026-12-18-p6exit-native.json) and [both screen checks](evidence/2026-12-18-p6exit-visible.json) passed.

**P5-SH3** in [PR #34](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/34) covers [Attack count re-roll](../development/p5-attack-count-reroll.md). [318 automated checks](evidence/2026-12-18-p5roll-native.json) and [both screen checks](evidence/2026-12-18-p5roll-visible.json) passed.

**P5-SH2** in [PR #33](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/33) covers [Normal shooting declaration](../development/p5-normal-declaration.md). [308 automated checks](evidence/2026-12-18-p5decl-native.json) and [both screen checks](evidence/2026-12-18-p5decl-visible.json) passed.

**P3-RECT1** in [PR #32](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/32) covers [rectangular hull inspection](../development/p3-rectangular-hulls.md). [255 automated checks](evidence/2026-12-18-p3rect-native.json) and [both screen checks](evidence/2026-12-18-p3rect-visible.json) passed.

**P4-SS1** in [PR #31](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/31) covers [Scout reserve setup](../development/p4-scout-reserve-setup.md). [252 automated checks](evidence/2026-12-18-p4ss-native.json) and [both screen checks](evidence/2026-12-18-p4ss-visible.json) passed.

**P5-SH1** in [PR #30](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/30) covers [Shooting selection](../development/p5-shooting-selection.md). [249 automated checks](evidence/2026-12-18-p5sh-native.json) and [both screen checks](evidence/2026-12-18-p5sh-visible.json) passed.

**P4-DS3** in [PR #29](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/29) covers [Combat Disembark](../development/p4-combat-disembark.md). [249 automated checks](evidence/2026-12-18-p4cd-native.json) and [both screen checks](evidence/2026-12-18-p4cd-visible.json) passed.

**P6-HUD1** in [PR #28](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/28) covers [the live battlefield HUD](../development/p6-live-hud.md). [241 automated checks](evidence/2026-12-18-p6hud-native.json) and [three graphical checks](evidence/2026-12-18-p6hud-visible.json) passed. The owner approved P6HUD-H1 for the basic interface.

**P3-SEL1** in [PR #27](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/27) covers [Movement unit focus](../development/p3-movement-focus.md). [240 automated checks](evidence/2026-12-18-p3focus-native.json) and [both screen checks](evidence/2026-12-18-p3focus-visible.json) passed.

**P4-DS2** in [PR #26](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/26) covers [ordinary Rapid Disembark](../development/p4-rapid-disembark.md). [245 automated checks](evidence/2026-12-18-p4rp-native.json) and [both screen checks](evidence/2026-12-18-p4rp-visible.json) passed.

**P4-DS1** in [PR #25](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/25) covers [ordinary Tactical Disembark](../development/p4-tactical-disembark.md). [238 automated checks](evidence/2026-12-18-p4ds-native.json) and [both screen checks](evidence/2026-12-18-p4ds-visible.json) passed.

**P4-IN2** in [PR #24](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/24) covers [one Strategic Reserves arrival](../development/p4-strategic-reserves.md). [238 automated checks](evidence/2026-12-18-p4sr-native.json) and [both screen checks](evidence/2026-12-18-p4sr-visible.json) passed.

**P4-IN1** in [PR #23](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/23) covers [ordinary Deep Strike in Movement](../development/p4-deep-strike.md). [232 automated checks](evidence/2026-12-18-p4in-native.json) and [both screen checks](evidence/2026-12-18-p4in-visible.json) passed.

**P4-RX1** in [PR #22](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/22) covers [the Fire Overwatch decline diagnostic](../development/p4-overwatch-decline.md). [227 automated checks](evidence/2026-12-18-p4rx-native.json) and [both screen checks](evidence/2026-12-18-p4rx-visible.json) passed for the diagnostic.

**P4-HOST1** in [PR #21](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/21) covers [Windows Core startup](../development/p4-host-identity.md). [Automated checks](evidence/2026-12-18-p4host-native.json) and [the standalone launch](evidence/2026-12-18-p4host-visible.json) passed.

**P4-MV2** in [PR #20](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/20) covers [one ordinary Advance](../development/p4-advance.md). [Source reviews and automated checks](evidence/2026-12-18-p4advance-native.json) and [both packaged screen checks](evidence/2026-12-18-p4advance-visible.json) passed.

**P4-MV1** in [PR #19](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/19) covers [one ordinary Normal Move](../development/p4-normal-move.md). [Source reviews and automated checks](evidence/2026-12-18-p4normal-native.json) and [both packaged screen checks](evidence/2026-12-18-p4normal-visible.json) passed.

**P4-SC2** in [PR #18](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/18) adds [Scout waypoints](../development/p4-scout-waypoints.md). [Automated checks](evidence/2026-12-18-p4via-native.json) and [both packaged screen checks](evidence/2026-12-18-p4via-visible.json) passed.

**P4-SC1** in [PR #17](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/17) covers one standard Scout move. The [Scout guide](../development/p4-scout-testing.md) includes build, input and regression commands. [341 automated checks](evidence/2026-12-18-p4scout-native.json) and [both graphical checks](evidence/2026-12-18-p4scout-visible.json) passed on Windows x64.

**P4-RD1** in [PR #16](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/16) starts at PR #15 merge `f4d7e9b`. The [redeployment guide](../development/p4-redeployment-testing.md) covers a disposable position and both player views. [Automated checks](evidence/2026-12-18-p4redeploy-native.json) and [both graphical checks](evidence/2026-12-18-p4redeploy-visible.json) passed on Windows x64.

**P4-DEP3** in [PR #15](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/15) starts at PR #14 merge `af0601a`. The [board input guide](../development/p4-board-deployment-testing.md) covers picking and confirming a ground point. [Automated checks](evidence/2026-12-18-p4board-native.json) and [both graphical checks](evidence/2026-12-18-p4board-visible.json) passed on Windows x64.

**P4-DEP2** in [PR #14](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/14) starts at PR #13 merge `c0279c3`. The [group deployment guide](../development/p4-group-deployment-testing.md) follows a fresh game through the first five-model placement. [Automated checks](evidence/2026-12-17-p4group-native.json) and [graphical checks](evidence/2026-12-17-p4group-visible.json) passed on Windows x64.

**P4-DEP1** in [PR #13](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/13) starts at PR #12 merge `657a8d3`. The [deployment guide](../development/p4-deployment-testing.md) covers the packaged workflow and disposable test game. [Automated results](evidence/2026-12-17-p4dep-native.json) and [screen results](evidence/2026-12-17-p4dep-visible.json) cover the bounded Windows increment.

**P3c adds read-only model inspection.** [PR #12](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/12) starts at PR #11 merge `79731e3`. The [P3c guide](../development/p3c-manual-testing.md) includes the packaged launch, disposable deployment and two-player checks. The [native results](evidence/2026-12-17-p3c-native.json) and [screen observations](evidence/2026-12-17-p3c-visible.json) cover the verified Windows candidate.

**P3b adopts Core 49.3.0 for the existing preview.** Branch `codex/p3b-core-49` starts at merge `674e9e1`. The [canonical plan](unreal-migration-plan.md) records the selected [upstream contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md), follow-up milestones, verification status and prepared copy. The [P3b verification guide](../development/p3b-manual-testing.md) covers preparation, building, copying, automated checks and both graphical workflows. The coordinator completed the [native checks and reviews](evidence/2026-12-17-p3b-native.json) and [both graphical checks](evidence/2026-12-17-p3b-visible.json) for [PR #11](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/11). Owner input is reserved for future first-class interface styling.

**P3a added the read-only public roster.** [PR #10](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/10) merged as `674e9e1`. Its [native results](evidence/2026-11-16-p3a-native.json), [source reviews](evidence/2026-11-16-p3a-source-reviews.json), [visible observations](evidence/2026-11-16-p3a-visible.json) and [manual guide](../development/p3a-manual-testing.md) apply to the preserved 46.0.0 preview.

**P2c adopted Core 46 for the session workflow** in [PR #9](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/9), branch `codex/p2c-core-reference-adoption`, original criteria checkpoint `c46f6ad`. It adapts exact Core main fc52 /46.0.0 for create/start, finite choices, known-ID reopen, privacy-cleared two-player handoff and exact-command reconciliation. No roster UI or later gameplay is included. Its bounded verification is complete and PR #9 merged as11280a1. Implementation/build/native/SOURCE/visible acceptance have separate checked criteria and evidence in the canonical plan. Required manual criteria and complete preparation/build/copy/Attach commands are in [P2c manual testing](../development/p2c-manual-testing.md) and mirrored in the PR body. The [source adaptation inventory](research/2026-11-16-core-46-reference.md) binds exact contracts and coverage limits; it is not runtime acceptance.

P2b / PR #8 merged as `6e76f4a44ab84eca8ae343db27631f3ccbc55d6c` after the owner reported the manual tests passed. Its prepared package and Core44.5 runtime remain separate. P2a/PR #7 is also merged. Full gameplay, remote/spectator, durability and deferred HV-01–HV-06 remain open.

P2c supporting results: [native/launch provenance](evidence/2026-11-16-p2c-core-adoption.json), [actual independent SOURCE settings/results](evidence/2026-11-16-p2c-source-reviews.json). Runtime7ee4a4f passed the package,23 Unit,4 resources and3 real workflows in each Managed/Attach mode. [P2C-V1/V2 visible results](evidence/2026-11-16-p2c-visible.json) passed in three sequential normal launches with22 private captures; no game window remains. Broader HV criteria remain deferred; preserve the recorded failed builds, first real integration failure and blocked CLI review.

P2b supporting evidence:

- [Manual testing and complete setup commands](../development/manual-testing.md), [2026-11-16 preparation/results](evidence/2026-11-16-p2b-manual-setup.json): prepared a verified complete Windows copy at a usable absolute path; four resources and three real-Core checks pass. Includes compilation/copy/Core preparation and both Attach terminals. The owner subsequently reported these manual tests passed before PR #8 merged; this does not verify the46 candidate.
- [Native/launcher results](evidence/2026-10-24-p2b-native.json): Windows Development package,19 Unit,4 resources and3 real workflows in each Managed/Attach mode passed;29 executions/26 distinct names. Initial fixture failure and its repair remain recorded.
- [Independent SOURCE reviews](evidence/2026-10-24-p2b-source-reviews.json): full finite CODE/REQ PASS at runtime source a6dbb1c, then separate fresh delta roles PASS for the launcher/documentation repair at71a6389; no GUI acceptance inferred.
- [Visible handoff and recovery](evidence/2026-10-24-p2b-visible.md), [machine-readable results](evidence/2026-10-24-p2b-visible.json): P2B-V1/V2 passed on 2026-10-25 UTC in three sequential packaged launches. Both player choices committed through Core; handoffs cleared the outgoing view, the invalid-B read showed actual HTTP401 while staying private, and a fresh ordinary Attach client recovered the same session. Field/panel input isolation and normal ownership cleanup were observed, with25 private captures retained. The initial sandbox/locked-desktop attempts remain preserved. PR #8 subsequently merged as 6e76f4a; its 44.5 evidence is not transferred to46.

P2a supporting evidence:

- [Native results](evidence/2026-10-24-p2a-native.json):45.439-second package build;16 Unit,4 resources and two real integration workflows in each Managed/Attach mode, totaling24 executions/22 names. Native request instrumentation verifies exactly two player GETs and no reopening mutation/admin request. Initial compilation and overlapping Core-start failures remain recorded.
- [Independent SOURCE reviews](evidence/2026-10-24-p2a-source-reviews.json): fresh CODE and separate requirements PASS at20600a5 within the finite affected-source scope; they do not substitute for runtime or visible results.
- [Visible known-session workflow](evidence/2026-10-24-p2a-visible.md), [machine-readable results](evidence/2026-10-24-p2a-visible.json): three sequential Attach clients retained one44.5 session across actual launches, copied/pasted its ID, reopened revisions1 and2 with local count0, committed one offered choice, refreshed hidden opposing state, and recovered from local invalid-ID rejection and real HTTP404. Board zoom/Frame board and field/panel isolation were observed; all clients/launchers exited0, with Core healthy after each client before its owner stopped it normally.

P1b supporting evidence:

- [Build and native checks](evidence/2026-10-24-p1b-native-checks.md), [machine-readable provenance](evidence/2026-10-24-p1b-native-checks.json): 83.439-second package build; eleven unit, four resource and two mode-specific integration executions, totaling 17 across four native launches/16 names. Original build/harness failures and native log diagnostics remain recorded.
- [Independent source-review record](evidence/2026-10-24-p1b-source-reviews.json): CODE and separate requirements PASS within their finite affected-source scope.
- [Visible packaged preview](evidence/2026-10-24-p1b-visible-preview.md), [machine-readable results](evidence/2026-10-24-p1b-visible-preview.json): Managed/Attach accepted one mission choice each at revision 2 and explicitly refreshed to a hidden decision; focus/F/frame/zoom/UI isolation and native Maximize/Restore framing observed. The intentional child-player-auth diagnostic displayed actual HTTP401 `authentication_required` without inventing a projection. Three normal Game/launcher exits, Config/environment/binary preservation and Core ownership were confirmed. Earlier supervisor/access-timeout failures and the ineffective corner drag remain distinct.

Completed P1a [PR #4](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/4) merged on 2026-10-24. Its [results](evidence/2026-10-24-p1a-windows-package.md), [provenance](evidence/2026-10-24-p1a-windows-package.json) and [Mermaid correction](evidence/2026-10-24-architecture-mermaid.json) retain exact earlier scopes and the then-active screen HOLD. Standing visible-test permission now applies until revoked. P1b used44.3.33. P1c adopted then-unmerged4f9 /44.5.0 in a separate runtime; P2c adopted fc52 / 46.0.0. Earlier results are not transferred. Full P1, clean-machine proof and native Linux remain open.

[PR #3](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/3) merged as `2f9e0c11cee65f531be2d4eebe8e7e29532ebf64`. [Closed history through r156](unreal-migration-plan-through-r156.md) preserves its implementation/checklists. Its bounded [manual launcher](evidence/2026-10-24-live-core-camera-visible.md), [native input](evidence/2026-10-24-live-core-native-camera-input.md) and [cancellation](evidence/2026-10-24-live-core-cancellation.md) results retain their original source/workflow limits. The earlier manual F failure has cause unestablished; P1b's observed packaged F success does not rewrite it. Packaged held-button input, real OS switching/teardown and native Linux remain untested; general gameplay remains later bounded work. P1c's latest-Core adoption is complete within its recorded boundary.

Supporting research: [historical Core 46 source delta](research/2026-11-16-core-46-reference.md); [dated Core44.5 capability inventory](research/2026-10-24-latest-core-capabilities.md), with all 89 families, 16 HTTP paths and 26 rule sections at the exact unmerged development candidate; [source-target receipt](evidence/2026-10-24-p1b-source-targets.json).

Supporting history and evidence:

- [BOOT01](evidence/2026-10-16-boot01.md)
- [E01 original boundary](evidence/2026-10-16-e01-boundary.md), [SLOW120 provenance](evidence/2026-10-17-e01-slow120-final-review-provenance.json)
- [Bounded E02 acceptance](evidence/2026-10-20-e02-bounded-acceptance.json)
- [A1G final provenance](evidence/2026-10-23-e04a-game-final-review-provenance.json)
- [Bounded P0 final acceptance](evidence/2026-10-23-e04a2-p0-final-acceptance.json)
- [Deferred canonical-roundtrip source](research/2026-10-23-e04a2-canonical-roundtrip-source-adoption.md)
- [Complete through-r146 plan](unreal-migration-plan-through-r146.md)
- [Complete through-r146 route index](README-through-r146.md)
- [Repository instructions](../../AGENTS.md)
