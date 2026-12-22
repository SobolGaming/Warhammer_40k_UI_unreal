# Unreal client migration and development plan

**Revision 652, 2026-12-22 UTC. This is the single canonical root plan. Full feature coverage is not implemented or accepted.**

This document owns scope, priorities, baselines, milestone checklists and feature-parity acceptance. Supporting research/evidence documents supply detail; they do not define a second root roadmap. The previous `unreal-development-plan.md` is a compatibility pointer only. [Closed history through r156](unreal-migration-plan-through-r156.md) preserves PR #3 and [earlier history through r146](unreal-migration-plan-through-r146.md) preserves the imported research and decisions. The [plan/evidence index](README.md) is navigation only.

**Product goal:** support all capabilities supported by the latest selected Core source, including capabilities beyond the Arcade client. Arcade parity is the initial useful milestone and reuse/reference baseline, not the feature ceiling. A useful rendering client that connects to and drives Core comes before exhaustive coverage; close small working slices, then let observed gameplay priorities guide the next slice. Do not postpone that client behind an exhaustive proof campaign.

**Current priority (2026-12-18).** Expose the selected Core’s remaining functionality through basic usable controls on the approved HUD. Prioritize real public workflows and visible results. Defer substantial visual iteration until this coverage is in place. Keep unavailable Core paths explicit and continue with independent work.

## P5-ALLOC1 — Identify the defending Scout by position and wounds

[PR #166](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/166) merged at 2026-12-22 10:28:38 UTC as `77143ba27db28e51c1f012db5c7dbd368dc24584`. Branch `codex/p5-scout-allocation-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [ ] When Core asks A to choose a defending Scout on B’s second turn, show the verified unit and each eligible model’s current position in inches and remaining wounds. Use only the public data available in A’s current view.
- [ ] Preserve Core’s order and issued model identities. Keep raw options intact. Clear captions on handoff, refresh and submission, and withhold these details for unverified contexts. Preserve earlier dedicated controls and the default profile.
- [ ] Keep a single confirmation path. Use the existing issued option and verify that both histories identify the chosen defender and any resulting damage through round three.

### Verification

- [ ] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Unreal game. Describe the actual dice and number of allocations.
- [ ] **P5-ALLOC1-V1 — Identify the defenders.** [Prepare a fresh game](../development/p5-scout-allocation-494.md#dedicated-game). Fire B’s rifle at A’s Scouts. Check all five choices for A against the roster and verify that B waits without A’s controls. Confirm the same choices return on Refresh and handoff.
- [ ] **P5-ALLOC1-V2 — Allocate one hit.** Select the first listed defender once. Check the response, damage and Movement, then [verify both histories](../development/p5-scout-allocation-494.md#p5-alloc1-v2--allocate-one-hit) against the chosen position.

Codex runs both checks using the [Windows build and play procedure](../development/p5-scout-allocation-494.md). Both block merge. Use one packaged game window at a time for up to ten minutes. A game without an allocation cannot pass these checks. Record such games separately. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64 and opt-in Core 49.4.0. Cover A’s five intact Scouts when B fires a bolt rifle in round two. No new allocation rules, model picking, spending, other targets or Linux verification.

## P5-DICE1 — Show the die and its purpose before keeping a shooting roll

[PR #165](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/165) merged at 2026-12-22 09:51:47 UTC as `e7a56bf3e6811373a3fbe182f28cb639195b5b46`. Branch `codex/p5-shooting-dice-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] For the acting player, identify a public round-two shooting roll offered for a Command Re-roll and show its purpose and current face. Read Core’s issued roll state. Never infer a result from CP or attack history.
- [x] Keep the existing options and costs. Hide the extra detail on mismatched, stale, unsupported or waiting views. Preserve the earlier dedicated dice controls and other decisions.
- [x] Check the on-screen rolls against both public player histories, including damage and final points. Cover hits, wounds and armour with synthetic controls even if the dice in the separate graphical game end the attack early.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and an Unreal game from creation to round three on a dedicated host.
- [x] **P5-DICE1-V1 — Check the first hit.** [Prepare B’s reply](../development/p5-shooting-dice-494.md#dedicated-game). Confirm one rifle. Check the first hit die before spending CP, Refresh, hand off to A and back. Check the same choice survives without exposing B’s controls while waiting.
- [x] **P5-DICE1-V2 — Check the remaining rolls.** Keep every roll. Note each die and purpose. Choose the first offered model for any allocation. Check round three, then [compare the roll list with both histories](../development/p5-shooting-dice-494.md#p5-dice1-v2--check-the-remaining-rolls) before stopping the host.

Codex runs both checks using the [Windows build and play procedure](../development/p5-shooting-dice-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64 with opt-in Core 49.4.0. Check hit, wound and armour context on a round-two Scout reply as offered by Core. Other attacks, spending CP, changes to the dice rules and Linux verification are outside this increment.

### Windows verification

[PR #166](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/166) uses runtime `c9a2a535c88402c372a175c872aca3113b5c40b7` on Windows x64 with UE 5.8.3. Review of `e5c548a` found the history report printed saves in damage allocation order. The corrected report follows the reroll offers. Regression checks include saves of 6 then 2 and 6 then 4. The damage checks retain Core’s allocation order. Review of `5d36abc` found a die could be shown from a future event. The client now requires the opportunity to immediately precede its direct request. Future, equal and stale boundaries retain only the original choices. Codex verified [all 1863 automated checks and both independent reviews](evidence/2026-12-22-p5dice494-native.json) on 2026-12-22 UTC. A held fire and skipped both arrivals. B fired one of four eligible rifles at A’s Scouts. B kept three dice. Core recorded 47 choices and no damage allocation. Both players have 5 CP and 0 VP. A's round-three Movement is unanswered. The test checked both hit dice and one wound die. Core offered no armour save in this game. The dedicated server recorded one catalog disconnect before play. The three packaged launch logs recorded 3 catalog disconnects before gameplay and none after the first POST. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,009,439,239 bytes. The executable SHA-256 is `25313302d5b766764c85368b40a38593c8603bfff86d8bb195a9c8dfba986bf9`. After the [dedicated game setup](../development/p5-shooting-dice-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5dice494\c9a2a53\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-DICE1-V1 and P5-DICE1-V2 passed](evidence/2026-12-22-p5dice494-visible.json) using Computer Use from 10:21:56 to 10:27:38 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `c9a2a53` at checkpoint `f3551c0` with a separate Core 49.4.0 host. At 1201×721 B opened round two with 14 placed models, 4 CP and 0 VP apiece. B reviewed just the rifle at (1, 17) against A’s Scouts and confirmed once. Session showed HTTP 200, accepted and committed. Refresh and a round trip through the privacy screens preserved the first hit roll of 4 at revision 378. A saw only a waiting view. B kept hits of 4 and 3 and wounds of 6 and 2. B waited while A kept the armour save of 5 on B’s turn and chose the first allocation. The inspector showed 2 of 2 wounds at (1, 39). No wounds were lost. B waited and A retained the unanswered round-three Movement choice after another handoff in each direction. Both had 5 CP and 0 VP. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 34 screenshots. No owner retest is required.

## P5-MATRIX3 — Choose which of two enemy units resolves first after split fire

[PR #164](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/164) merged at 2026-12-22 09:25:28 UTC as `e9f52877ae68c093014638fb99e91113bbdbc519`. Branch `codex/p5-target-order-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Explain B’s choice of the first enemy to resolve after the round-two split. Show the two placed units by name and count in Core’s order. Check the offer, interaction, visible models, player and sequence together. Keep both options unselected.
- [x] Let B inspect either enemy on the board without submitting or changing the current offer. Keep normal friendly-unit focus elsewhere. Discard stale controls and never show B’s actions as A.
- [x] Submit exactly one chosen option. Core selects the sole weapon group and rolls both hit dice. Do not answer the reroll. Verify both target choices across two independent games.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a separate live game choosing Deep Strike first.
- [x] **P5-MATRIX3-V1 — Inspect both targets.** [Prepare an independent split declaration](../development/p5-target-order-494.md#dedicated-game). Show each enemy, check labels and counts, refresh, hand off to A and back and compare the unchanged histories.
- [x] **P5-MATRIX3-V2 — Choose Scouts.** Submit B’s second option once. Check the accepted command and following reroll, then [verify both histories](../development/p5-target-order-494.md#p5-matrix3-v2--choose-scouts). Leave that decision unanswered.

Codex runs both checks using the [Windows build and play procedure](../development/p5-target-order-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64, opt-in Core 49.4.0. Two targets after the round-two split declaration. The checks stop at the first hit reroll. Subsequent combat, richer reroll details, other target configurations and Linux remain outside this increment.

### Windows verification

[PR #165](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/165) uses runtime `e63cf51bef711ab55e1722fc6145d7658179e907` on Windows x64 with UE 5.8.3. Review of `aabfc0b` found that deleting both the target and its option or omitting the same member from both model lists could expose an unverified generic action. The repair checks target counts, interaction candidates, board references and the independently issued unit cards. Regression cases retain valid alternative pairs and reject these damaged offers. The earlier build passed its existing tests but did not proceed to live gameplay. Codex verified [all 1860 automated checks and both independent reviews](evidence/2026-12-22-p5resolve494-native.json) on 2026-12-22 UTC. In a fresh match, Unreal chose Deep Strike first, verified A’s waiting view and returned to B’s unanswered Command Re-roll. An additional read-only check of B’s public events verified the Deep Strike target, the automatic rifle group, hit dice 1 and 5, and the first die’s connection to the reroll prompt. The Scouts check uses both histories. The three packaged launch logs recorded 3 catalog disconnects before gameplay and none after the first POST. The earlier build repeated the E02 C4701 warnings. They did not recur in the incremental rebuild. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,009,248,775 bytes. The executable SHA-256 is `079aa9f86f06e372002935c678cb70b37c4fbf5b290a40bf60efd534324acd8c`. After the [dedicated game setup](../development/p5-target-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5resolve494\e63cf51\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-MATRIX3-V1 and P5-MATRIX3-V2 passed](evidence/2026-12-22-p5resolve494-visible.json) using Computer Use from 09:49:22 to 09:50:58 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `e63cf51` at checkpoint `e4ca60b` with a separate Core 49.4.0 host. At B’s round-two Shooting choice, Show on board highlighted exactly the three Deep Strike models, then the five Scouts. The inspector agreed with each card. Refresh cleared the highlight. The privacy curtains hid the board, A waited without B’s controls and B regained both choices at revision 370. Both histories still had 44 decisions. I submitted the second option once to resolve Scouts first. Session showed one accepted and committed command with HTTP 200. After another handoff to A and back, A still waited and B retained the unanswered Command Re-roll at revision 377. Both histories confirmed decision 45, the automatic rifle at (1, 17) and two hit rolls of 6. All 14 models were undamaged and each side had 4 CP and 0 VP. The generic reroll panel did not show the die faces. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P3-OWN1 — Distinguish the players’ models on the battlefield

[PR #163](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/163) merged at 2026-12-22 09:05:34 UTC as `a1acb1a43546af60d1844795fb55f4b588269c0c`. Branch `codex/p3-owner-markings` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Distinguish A’s and B’s placed models with the existing deployment colors and one or two stripes. Explain the marks in the model inspector. Use only the visible model owner. Leave unknown owners neutral.
- [x] Keep ownership consistent through player switches and green selection. Preserve hit testing, hover, board framing and preview geometry. Clear local marks with the board.
- [x] Check that both players recognize their units in a game with two identically named vehicles. Preserve the existing Charge decision and the distinction between local focus and gameplay.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera including shape and selection coverage, Resources, Managed, Attach, default and a separate live interrupted Charge.
- [x] **P3-OWN1-V1 — Check the owner marks.** [Prepare a separate game](../development/p3-owner-markings.md#dedicated-game). Compare A’s two models with B’s vehicle at wide and compact sizes. Check the key, zoom, frame, roster, hover, picking, selection and deselection.
- [x] **P3-OWN1-V2 — Check selection and privacy.** Verify focus on Khârn, Refresh, both curtains, unchanged markings as B and A’s restored Charge choice. [Verify both histories](../development/p3-owner-markings.md#p3-own1-v2--check-selection-and-privacy) without confirming the charge.

Codex runs both checks using the [Windows build and play procedure](../development/p3-owner-markings.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64. Rendered checks cover a circular character and two identically named vehicles with Core 49.4.0. No new artwork, additional controls, owner inference for hidden models or Linux verification.

### Windows verification

[PR #164](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/164) uses runtime `7c683a1cde6d3aca19226bbe82f79df7149ecbcf` on Windows x64 with UE 5.8.3. Codex verified [all 1844 automated checks and both independent reviews](evidence/2026-12-22-p3owners-native.json) on 2026-12-22 UTC. PASS - both histories confirm one use of Into the Fray for 2 CP and one selection of Khârn. Core rolled 3 + 4 for a Charge budget of 6 inches. All three models are unchanged. A has 0 CP and B has 2 CP. B still owns Charge. Both have 0 VP. A's choice to target B's Khorne Lord of Skulls or decline is unanswered. The three packaged launch logs recorded 5 catalog disconnects before gameplay and none after the first POST. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,940,039 bytes. The executable SHA-256 is `9f4e5965eae1b5488d34a7c3a542b77c024365efb993457cca65d80ee726401a`. After the [dedicated game setup](../development/p3-owner-markings.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3owners\7c683a1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3-OWN1-V1 and P3-OWN1-V2 passed](evidence/2026-12-22-p3owners-visible.json) using Computer Use from 09:22:44 to 09:24:37 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `7c683a1` at checkpoint `8ac26f5` with a separate Core 49.4.0 host. 1 earlier game was untested because B rolled below four. Each host stopped normally before launch. At 2882 × 1668 the public roster and inspector identified all three placed models. A’s character and vehicle had one dark stripe on cyan. B’s identical vehicle had two on orange. The compact 1201 × 721 window retained the key, counts and distinct owner IDs. Zoom worked with board focus and F restored the full board. Hover, picking and roster selection agreed. Green highlights preserved stripes and clearing restored player colors. Only Khârn had a Charge offer. His highlighted name appeared once in the inspector. Refresh cleared focus. Each curtain hid the board. B saw the same public marks and could inspect the two-stripe vehicle while waiting. A regained the same unanswered offer at 0 CP, B at 2 CP and both at 0 VP with zero commands accepted by this window. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P5-MATRIX2 — Assign Scout rifles to two different enemies

[PR #162](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/162) merged at 2026-12-22 08:44:03 UTC as `cdf234fec1d7cf157424c68b2e82d44f7e15a045`. Branch `codex/p5-split-fire-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Accept A’s Hold fire when only two rifles have a shot. Show B the two legal enemy units in the second-round Scout declaration when both of A’s reserve units have arrived. Keep the vehicle and any excluded rifle and target pairs unavailable with their reasons. Use only current Core candidates.
- [x] Allow a different target per rifle. Let the player change or remove a target, inspect the bearer, review the assignments together, cancel or use explicit Hold fire. Prevent duplicate weapons, unavailable pairs and stale choices. Preserve the single-target path.
- [x] Submit exactly the reviewed assignments in issued weapon order. Check the two public histories and the two-target resolution offer. Do not choose the order automatically.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a separate live split declaration with the closer Deep Strike formation.
- [x] **P5-MATRIX2-V1 — Change targets.** [Prepare an independent game](../development/p5-split-fire-494.md#dedicated-game). Inspect the exclusions, change a rifle’s target, remove it, review two rifles and cancel. Check Refresh, handoff and both unchanged histories.
- [x] **P5-MATRIX2-V2 — Declare split fire.** Review a rifle against each eligible enemy, confirm once and check the two targets offered for resolution. Check A’s waiting view and [verify both histories](../development/p5-split-fire-494.md#p5-matrix2-v2--declare-split-fire) before stopping the host.

Codex runs both checks using the [Windows build and play procedure](../development/p5-split-fire-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64 and opt-in Core 49.4.0. B’s five Scout rifles in round two against Scouts and a Deep Strike squad, with an unavailable vehicle. Resolution order, subsequent dice, other weapons and Linux are outside this check.

### Windows verification

[PR #163](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/163) uses runtime `2378351a263f855bdc990e2e035ac8d3963a5cd2` on Windows x64 with UE 5.8.3. Codex verified [all 1842 automated checks and both independent reviews](evidence/2026-12-22-p5split494-native.json) on 2026-12-22 UTC. The native game reached 44 committed decisions. A held fire and B assigned one rifle to each eligible target. Core offered both targets for resolution. The dedicated server recorded one catalog disconnect before play. The three packaged launch logs recorded 4 catalog disconnects before gameplay and none after the first POST. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,820,231 bytes. The executable SHA-256 is `98334c55ac63abc983d9aba630c14bcffd20d2b8109c1fb82de93fea21d33831`. After the [dedicated game setup](../development/p5-split-fire-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5split494\2378351\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-MATRIX2-V1 and P5-MATRIX2-V2 passed](evidence/2026-12-22-p5split494-visible.json) using Computer Use from 09:01:24 to 09:04:42 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `2378351` at checkpoint `43e8c97` with a separate Core 49.4.0 host. B saw five rifles eligible against Deep Strike and only two against Scouts. The other Scouts entries showed one range and two visibility exclusions. All rifles were out of range of the vehicle. Show bearer identified (1, 17). Switching, clearing, cancelling Hold fire with a draft, cancelling the split review, Refresh and a handoff round trip preserved the original 43 decisions. Refresh and handoff cleared local choices. B picked (1, 15.2) for Deep Strike and then (1, 17) for Scouts. Review put both in issued rifle order. One confirmation returned HTTP 200, accepted and committed. The two target buttons appeared above the former Confirm location and still used unit IDs. All four curtains hid the game. A waited without B’s controls and B regained the unanswered order choice. Both histories agreed on 44 decisions, both assignments, 14 undamaged models, 4 CP and 0 VP each. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 45 screenshots. No owner retest is required.

## P7-WATCH3 — Let spectators read released secondary missions during setup

[PR #161](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/161) merged at 2026-12-22 08:31:46 UTC as `73fb2365a21ca6d3a7b0a974dbf6ed6487e03d1e`. Branch `codex/p7-delayed-missions-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Retain metadata-only Open and Refresh. Enable a separate read of delayed secondary missions for active setup on Core 49.4.0. Use the spectator credential only. Bind the result to the same delayed session, profile, revision and stage. Clear stale information.
- [x] Keep both players’ choices hidden before release. After release show only supported mission names and modes from this public view. Never fetch a player or administrator projection in the observer.
- [x] Exercise both disclosure states on separate disposable games. Confirm unchanged delayed views with read-only checks.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, package checks for both profiles, spectator transport checks and the dedicated Unreal observer test.
- [x] **P7-WATCH3-V1 — Check withheld missions.** [Prepare both views](../development/p7-delayed-missions-494.md#dedicated-game). Open the first in the packaged observer. Check masking, delayed status, hidden missions, Refresh and repeat. Close normally.
- [x] **P7-WATCH3-V2 — Read disclosed missions.** Open the second game in a fresh observer. Check the delayed labels against Core. Verify Refresh clears the display until explicitly read again. Close and [verify both delayed views](../development/p7-delayed-missions-494.md#p7-watch3-v2--read-disclosed-missions).

Codex runs both checks using the [Windows build and play procedure](../development/p7-delayed-missions-494.md). Both block merge. Use two sequential packaged windows for up to ten minutes each. Record UTC, tester, source, package and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64, opt-in Core 49.4.0 in local Attach mode only. Setup secondary mission status for known spectator sessions. No board, live player state, later tactical draw, scoring, remote access or Linux proof.

### Windows verification

[PR #162](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/162) uses runtime `ec82000a00573191eca4ea5fe1902820c677579e` on Windows x64 with UE 5.8.3. The first build at `428800f` failed because the test helper conflicted with Unreal’s `Projection` overload. The revised test fixture has a unique name and checks that a failed mission read cannot lower the revision on Refresh. Codex verified [all 1830 automated checks and both independent reviews](evidence/2026-12-22-p7missions494-native.json) on 2026-12-22 UTC. The native observer confirmed withheld missions at revision 8 and released missions at revision 10. The dedicated server recorded one catalog disconnect before the first command. The three packaged player launch logs recorded 3 catalog disconnects before gameplay and none after the first POST. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,445,959 bytes. The executable SHA-256 is `678e910ef9e13abea789294709270463c8c80a06175a7e3359ab42002c67de9e`. After the [dedicated game setup](../development/p7-delayed-missions-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Use the same command again after closing the first observer.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7missions494\ec82000\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P7-WATCH3-V1 and P7-WATCH3-V2 passed](evidence/2026-12-22-p7missions494-visible.json) using Computer Use from 08:42:01 to 08:43:19 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `ec82000` at checkpoint `327d8ee` with a separate Core 49.4.0 host. The first observer masked the ID and opened active setup at delayed revision 8. Two explicit reads returned the unrevealed message without either player’s choices. Refresh cleared the message. The second observer masked the ID and opened at revision 10 with only setup status. Secondary missions showed Assassination and Bring It Down for A’s Fixed choice and Tactical for B. Refresh cleared both labels. A second read restored them at revision 10. Neither observer exposed a board, player actions or private card details. Both delayed views passed read-only verification. Both games and launchers exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P5-VP1 — Show how a visible turn-end award changed the score

[PR #160](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/160) merged at 2026-12-22 08:13:09 UTC as `28c123c7d78211673b2d467a7be40eec692a5269`. Branch `codex/p5-turn-awards-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Show recent public turn-end VP awards for each player in Session. Keep Core’s running totals and separate the read-only details from Action controls.
- [x] Show only supported awards with a disclosed source for this viewer. Clear stale details on refresh, handoff and return. Keep terminal results distinct. Never reconstruct scores from board state.
- [x] Verify B’s Outmanoeuvre award and point totals in both live player views. Keep A’s current Command choices private.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a separate Heroic Intervention game.
- [x] **P5-VP1-V1 — Inspect before scoring.** Open A’s [prepared game](../development/p5-turn-awards-494.md#dedicated-game) and check 0 VP each, no awards and no command from inspection. Review and cancel the free decline.
- [x] **P5-VP1-V2 — Verify the award.** Confirm the free decline once. Inspect the single award and unchanged CP in both views. Test Refresh and handoff. [Verify both histories](../development/p5-turn-awards-494.md#p5-vp1-v2--verify-the-award) without answering A’s Blessings.

Codex runs both checks using the [Windows build and play procedure](../development/p5-turn-awards-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64 with opt-in Core 49.4.0. The live test shows B’s 4 VP for Outmanoeuvre. No private objectives, new scoring rules, spectator changes or Linux verification.

### Windows verification

[PR #161](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/161) uses runtime `e711f215e2f749da9a24c595a6f8080e34a7c1eb` on Windows x64 with UE 5.8.3. Codex verified [all 1819 automated checks and both independent reviews](evidence/2026-12-22-p5awards494-native.json) on 2026-12-22 UTC. B rolled 4 on the Charge. After A declined Heroic Intervention, both views showed one 4 VP award for B from Outmanoeuvre and 2 CP each. Only A had the round-two Blessings controls. Both histories agreed. The dedicated host logged 2 early catalog disconnects. The three packaged launch logs recorded 5 catalog disconnects before gameplay and none after the first POST. Existing E02 C4701 warning repeated. Linux remains untested. Future regression coverage should check more than three qualifying awards per player in the same game, including their order.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,204,295 bytes. The executable SHA-256 is `92943812756b29d51e96e8d0693a9053510ed51e7d305e60632d95a7ee1e087f`. After the [dedicated game setup](../development/p5-turn-awards-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5awards494\e711f21\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-VP1-V1 and P5-VP1-V2 passed](evidence/2026-12-22-p5awards494-visible.json) using Computer Use from 08:27:45 to 08:29:37 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `e711f21` at checkpoint `71bb350` with a separate Core 49.4.0 host. B’s separate Charge roll was 8. A had the Heroic Intervention response during B’s turn. Both players began with 2 CP and 0 VP. Session had no awards. Cancelling the free decline review kept A’s revision and zero accepted actions. A confirmed the free decline once. Session showed HTTP 200, accepted and committed, and exactly one round-one Outmanoeuvre award of 4 VP for B. Refresh kept a single row. Both privacy curtains hid the entire game. B waited without A’s controls and saw the same public award. A regained the original unanswered round-two Blessings choice. Both players retained 2 CP and A stayed at 0 VP. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P5-MATRIX1 — Let B fire at the only enemy in range after A’s reserve arrivals

[PR #159](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/159) merged at 2026-12-22 07:46:34 UTC as `481abb4b58929e502915452914384480a12ba4d5`. Branch `codex/p5-scout-reply-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Accept B’s second-round Normal Scout reply after A’s two arrivals and Hold fire. Bind each of 15 Core candidates to its bearer, weapon, enemy and current player view. Require a complete, consistent set and just one enemy with any legal attacks. Keep other declarations unavailable.
- [x] List all five rifles. Identify both wholly out-of-range units and the unavailable rifle against the Scouts. Allow issued legal choices or explicit Hold fire, with a separate review step and no duplicate copies. Preserve Core’s order, IDs and existing confirmation guards.
- [x] Resolve one rifle through Core’s actual dice and any model allocations. Reconcile both player views, damage, remaining models and points at A’s next Movement choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and an Unreal game from creation to round three on a dedicated host.
- [x] **P5-MATRIX1-V1 — Check targets.** [Prepare a separate game at decision 43](../development/p5-scout-reply-494.md#dedicated-game). Open as B, inspect eligible and excluded targets, review one rifle, cancel and refresh. Hand off to A and back. Verify no shot, no stale choice and no disclosure to A.
- [x] **P5-MATRIX1-V2 — Resolve one rifle.** Confirm B’s Scout rifle at (1, 17) once. Keep each roll and choose the first issued model when asked. Check both views at round three, then [verify both histories](../development/p5-scout-reply-494.md#p5-matrix1-v2--resolve-one-rifle) before stopping the host.

Codex runs both checks using the [Windows build and play procedure](../development/p5-scout-reply-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64, opt-in Core 49.4.0. Standard Fixed game with both arrivals, five Scout rifles, three enemy units and one legal target unit. No split fire, multiple eligible targets, profile switching, Tactical play, or Linux verification.

### Windows verification

[PR #160](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/160) uses runtime `0ab83708de791d98a7de72e7e4aa8900f4a7d758` on Windows x64 with UE 5.8.3. Codex verified [all 1817 automated checks and both independent reviews](evidence/2026-12-22-p5matrix494-native.json) on 2026-12-22 UTC. A held fire and skipped both arrivals. B fired one of four eligible rifles at A’s Scouts. The game reached 51 committed choices, including six kept rolls and one damage allocation. Both players had 5 CP and 0 VP. A’s round-three Movement choice remained unanswered. The dedicated server recorded 2 catalog disconnects before play. The three packaged launch logs recorded 5 catalog disconnects before gameplay and none after the first POST. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,008,036,871 bytes. The executable SHA-256 is `8229619147a78a35ac3540f2726a40d29fab8555d7ef79cab1ce71fca67fc61f`. After the [dedicated game setup](../development/p5-scout-reply-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5matrix494\0ab8370\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-MATRIX1-V1 and P5-MATRIX1-V2 passed](evidence/2026-12-22-p5matrix494-visible.json) using Computer Use from 08:07:09 to 08:12:19 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `0ab8370` at checkpoint `613ef4c` with a separate Core 49.4.0 host. B saw 14 placed models, 4 CP and 0 VP each, four eligible rifles against A’s Scouts, one excluded rifle and both arrivals out of range. Show bearer identified the model at (1, 17). Cancel returned to editing and Refresh cleared the draft. Both curtains hid the view, A waited and B returned to zero selected rifles. A repeat check of both histories confirmed the original 43 decisions. B confirmed the single reviewed rifle at (1, 17) against A’s Scouts once. Session reported HTTP 200, accepted and committed. B kept four rolls and A kept one, then chose the first issued damage recipient. The inspector showed that Scout at (1, 39) with one of two wounds left. All 14 models remained. B waited and A could choose among three units in round three with 5 CP and 0 VP each. Movement remained unanswered. The reroll controls used generic stratagem labels. Showing the die and reason for this later-round offer remains a HUD follow-up. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 48 screenshots. No owner retest is required.

## P3-SEL9 — Show unit names in the roster and model inspector

[PR #158](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/158) merged at 2026-12-22 07:29:43 UTC as `f4434093a6562f5215d93b341858293cbfd7719a`. Branch `codex/p3-placed-names-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default. The Arcade client in `../Warhammer_40k_UI_arcade` uses unit display names. Unreal’s placed roster currently identifies each unit by its owner, count and issued ID.

### Implementation

- [x] Display the current viewer’s public unit name in the placed roster, wide Intel and model inspector. Keep owner, count and exact issued identifiers. Avoid repeating the same focused name.
- [x] Require a consistent placement and membership before showing any name. Fall back to existing ID text for missing or malformed display names on valid units. Clear names when the placement expires. Keep the original army selection summary separate.
- [x] Preserve selection by exact identity, including units sharing the same name. Inspect a unit without issuing a command. Preserve the current offer, payment, missions, board and points.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and the existing interrupted Charge integration on a separate game.
- [x] **P3-SEL9-V1 — Compare units.** Open A’s [prepared game](../development/p3-placed-names-494.md#dedicated-game). Check Khârn and both Khorne Lord of Skulls entries in wide Intel and the compact Roster. Select each vehicle. Distinguish the owners and IDs on the board and in the inspector.
- [x] **P3-SEL9-V2 — Verify focus and privacy.** Inspect Khârn. Only the eligible unit should focus the offer. Refresh, hand off privately, verify B waits, then return to A. Check both player histories with no selection submitted after payment.

Codex runs both checks in one packaged window for up to ten minutes using the [build and test procedure](../development/p3-placed-names-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Windows x64, opt-in Core 49.4.0. Public placed units only. No original roster edits, new Charge commands, spectators or Linux verification.

### Windows verification

[PR #159](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/159) uses runtime `d2689851a05645aad8c48b5bfe71fbcc03811333` on Windows x64 with UE 5.8.3. Codex verified [all 1789 automated checks and both independent reviews](evidence/2026-12-22-p3names494-native.json) on 2026-12-22 UTC. PASS - both histories confirm one use of Into the Fray for 2 CP and one selection of Khârn. Core rolled 6 + 6 for a Charge budget of 6 inches. All three models are unchanged. A has 0 CP and B has 2 CP. B still owns Charge. Both have 0 VP. A's choice to target B's Khorne Lord of Skulls or decline is unanswered. The three packaged launch logs recorded 3 catalog disconnects before gameplay and none after the first POST. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,007,866,887 bytes. The executable SHA-256 is `0c7bcc467d270d62185679f0ca38246d2ddb5ee234a9334407983681acb23610`. After the [dedicated game setup](../development/p3-placed-names-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3names494\d268985\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3-SEL9-V1 and P3-SEL9-V2 passed](evidence/2026-12-22-p3names494-visible.json) using Computer Use from 07:44:04 to 07:45:39 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `d268985` at checkpoint `ab104b1` with a separate Core 49.4.0 host. The 2101×1227 side panel and 1201×723 Roster showed Khârn and both Khorne Lords of Skulls. All three had distinct issued IDs and one model each. Selecting each same-named vehicle by roster and on the board highlighted only its own token and showed the correct model ID and owner. Neither gained action focus. Khârn alone highlighted the Charge offer. His name appeared once in the inspector. Refresh cleared selection while retaining Fixed Assassination and Bring It Down. Each handoff hid the board. B saw all three public units and could inspect Khârn without gaining A’s controls. A returned with unchanged positions, offer and missions at 0 CP for A, 2 CP for B and 0 VP each. Both histories stayed unchanged after payment. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P2-RETURN1 — Return to the player menu and reopen either local game

[PR #157](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/157) merged at 2026-12-22 07:16:49 UTC as `a15a3818471bbc8857380c438a70dc13b7c9de20`. Branch `codex/p2-return-start-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Add **Return to start** to the player session controls. Explain how to reopen on the same host and how to finish or discard a draft first. Send no command on return. Keep the endpoint and profile.
- [x] Clear the board, camera state, session ID, private views, selections and drafts. Invalidate old callbacks. Block leaving with an unfinished draft, during requests or handoff, or with unresolved outcomes. Keep delayed spectators separate.
- [x] Reuse the same client window for a standard game and a separate Two Warlords game. Reopen by ID and viewer. Verify that neither game received a decision.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline, template and launcher checks, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated two-game Unreal run.
- [x] **P2-RETURN1-V1 — Return and reopen.** Create a standard game, record its ID privately and inspect A’s first choice. Return from Session. Verify a blank board and player menu with a cleared ID. Open as B and check the private waiting view. Return again.
- [x] **P2-RETURN1-V2 — Switch games.** Preview and create Two Warlords. Record its distinct ID and return. Reopen the standard game as B then A, returning through the menu each time. Check both games’ opening views and unchanged histories using the [verification commands](../development/p2-return-start-494.md#dedicated-game).

Codex runs both checks using the [Windows build and play procedure](../development/p2-return-start-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, source, executable and Core identities, UI outcomes and private evidence. No owner retest is required. Windows x64, opt-in Core 49.4.0, two unplayed games on the same local host. Completed games and blocked transitions have synthetic coverage. No server restart, midgame switch to Arcade, spectator navigation or Linux test.

### Windows verification

[PR #158](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/158) uses runtime `00c92f815a73593652154aa2877c42d636495194` on Windows x64 with UE 5.8.3. Source review found two documentation errors. The Unit command now includes the panel test in GameMode and the README uses the actual button labels. Codex verified [all 1785 automated checks and both independent reviews](evidence/2026-12-22-p2return494-native.json) on 2026-12-22 UTC. PASS - Unreal created the local game, checked both views, returned locally between two games and reopened the first game with no decisions submitted. Host logs recorded catalog disconnects before the first POST on all three packaged launch routes. None occurred during play. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,007,824,903 bytes. The executable SHA-256 is `28fa41d6996d48c5172f412dcc3b71bb12ed22256283d8ae7d1137d106b792ea`. After the [dedicated game setup](../development/p2-return-start-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p2return494\00c92f8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P2-RETURN1-V1 and P2-RETURN1-V2 passed](evidence/2026-12-22-p2return494-visible.json) using Computer Use from 07:26:06 to 07:28:57 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `00c92f8` at checkpoint `30dec43` with a separate Core 49.4.0 host. A’s standard game showed four mission choices and 14 unplaced models. Turned on the five-inch grid. Return cleared the board, grid, choices, viewer and ID while preserving the local server. Undo did not restore the ID. B reopened on the waiting view with the grid off and no access to A’s choices. Returned again and previewed Two Warlords with Fulgrim and 315 points per side. Confirmed once. A distinct ID, different terrain, two unplaced models and a fresh mission choice appeared. Returned to the first game as B and then A. B still waited. A retained the original terrain, four choices and 14 unplaced models. Both games had zero player decisions. All four viewer histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 33 screenshots. No owner retest is required.

## P5-HOLD1 — Let A’s Scouts hold fire after both round-two arrivals

[PR #156](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/156) merged at 2026-12-22 06:38:31 UTC as `e53ccfe67496dc12a48201161d76619d0f004b57`. Branch `codex/p5-late-hold-494` starts there. Continue the [fresh Fixed match](../development/p4-match-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Accept the issued round-two Normal Scout declaration for A with both reserve groups placed. Verify current viewer, active player, request, unit and weapon membership, target, points and ledger. Keep existing round-one paths covered.
- [x] Reuse the rifle editor, bearer inspection and explicit review. Confirm Hold fire once with no weapon declarations. Preserve both arriving units as available shooters.
- [x] Check both histories from creation to the 37th choice, including no attacks, unchanged health and positions of 14 models, 3 CP each and 0 VP. Do not select another shooter.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Unreal playthrough.
- [x] **P5-HOLD1-V1 — Create and deploy.** Create a fresh Fixed game and deploy the Scouts using the prescribed coordinates. Check the concealed handoffs.
- [x] **P5-HOLD1-V2 — Finish round one.** Reopen as A, perform the Normal move, leave both groups in reserve, play both opening turns and verify both histories.
- [x] **P5-HOLD1-V3 — Bring on both reserves.** Land both groups, keep the Scouts stationary and decline Overwatch as B. Verify the three shooters and both histories at choice 34.
- [x] **P5-HOLD1-V4 — Review and hold fire.** Choose Scouts and Normal, inspect legal rifles, cancel review, refresh, hand off and return. Confirm Hold fire once. Check HTTP 200 and commitment, both remaining shooters, board, points and both final histories.

Codex runs all four blocking checks in the [same live game](../development/p5-late-hold-494.md), with one packaged Windows x64 window at a time for up to ten minutes each. Record UTC, tester, source, package, Core, actions and private evidence. No owner retest is required. Attacks, later rounds and Linux remain open.

### Windows verification

[PR #157](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/157) uses runtime `b081341328d920d200eeff1c766991121ce6634a` on Windows x64 with UE 5.8.3. Codex verified [all 1765 automated checks and both independent reviews](evidence/2026-12-22-p5latehold494-native.json) on 2026-12-22 UTC. PASS - Unreal created the local game, checked both views, completed 37 gameplay choices and verified the two remaining shooters. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,007,469,575 bytes. The executable SHA-256 is `7f5a8a38d1ef684f29ca356b84c6cbcf4e9ba68fbccd603c399fd35fdee8103b`. After the [dedicated game setup](../development/p5-late-hold-494.md#dedicated-game) in the two terminals, use the following in place of the last two lines of the terminal 2 launch block. Run the launcher line again at each indicated restart.

```powershell
$exe = 'C:\SWDev\warhammer\.local\manual-client\p5latehold494\b081341\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

### Packaged screen result

[P5-HOLD1-V1 through P5-HOLD1-V4 passed](evidence/2026-12-22-p5latehold494-visible.json) using Computer Use from 06:50:17 to 07:16:03 UTC on 2026-12-22. Codex used four sequential launches of the Windows x64 copy built from `b081341` at checkpoint `6c4ee09` with a separate Core 49.4.0 host. Created a fresh Fixed match. Both players selected Assassination and Bring It Down behind separate views. Strategic Reserves added 300 of 1000 points and Deep Strike added none. Checked both zone overlays, five pink previews per squad, B’s 180° and A’s 0° facings and one confirmation each. HTTP 200, ten placed and four off-board at A’s redeploy prompt. Reopened the same session as A. Both sides completed redeploy and prebattle choices. Five Scouts moved four inches with no waypoints, both reserves stayed off-board, and each player declined Overwatch for free and skipped their own Scouts. Session confirmed the move and both turn endings with HTTP 200, accepted and committed. Both histories agreed after movement and at decisions 21 and 25. A had three choices, ten placed, four off-board and both sides had 3 CP and 0 VP. Reopened A with ten Scouts placed and four models off-board. Editing removed the vehicle marker and then the three Deep Strike markers, retaining all coordinates and facings. Confirmed each placement once, reaching 11 then 14 placed. Checked HTTP 200 and commitment for all eight A commands and B’s free Overwatch decline. Both histories reached 34 with Deep Strike, Scouts and vehicle offered in order. Reopened with all 14 models and five Scout rifles. Rifle 3 was out of range. Reviewed rifle 4 against B’s Scouts, canceled then refreshed to clear it. Handoff cleared rifle 1 with B waiting and both histories unchanged at 36. Confirmed Hold fire once with none selected. Session showed one accepted and committed HTTP 200. Only Deep Strike and the vehicle remained in that order for selection or skipping. B waited and A returned to the unanswered offer with 14 healthy models, unchanged poses, 3 CP and 0 VP each. Both histories confirmed 37 with no attacks. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 275 screenshots. No owner retest is required.

## P5-ACT2 — Start Cleanse with the Scouts and leave the vehicle available to shoot

[PR #155](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/155) merged at 2026-12-22 06:17:55 UTC as `e942720ce5a7acbc5f17149b6fdc46301eb271d4`. Branch `codex/p5-cleanse-start-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

With only A’s Scouts deployed, the Core-only Start Cleanse check returned HTTP 409. Both players kept their existing request and revision. [Core issue #881](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881) tracks this case. This check uses a separate game with A’s vehicle deployed and eligible to shoot. Keep the two outcomes separate. Starting Cleanse does not prove scoring. In a separate in-process 49.4.0 [Core check](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881#issuecomment-7937559465), starting Fixed Cleanse with the vehicle still available succeeded. Completing Shooting then returned 409 with `session_contract_rejected`. Neither player saw new events or a changed projection. The engine adapter reported a missing scoring rule. Leave Fixed Cleanse scoring open pending a Core fix.

### Implementation

- [x] Keep the original Scout-only route. Also recognize the Fixed Cleanse choice with both Scout squads deployed, A’s vehicle stationary on the board and three Deep Strike models off-board. Validate the actor, unit, objective and choices.
- [x] Select Start Cleanse once. Show the committed result and next shooter selection. Accept only Core’s issued eligible shooters. Verify that A’s vehicle is the sole offered shooter on this route.
- [x] Check one decision, one mission action started and one new request in each public history. Verify the unchanged model positions, missions, 1 CP and 0 VP each. Keep handoffs private and refresh read-only.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Cleanse game.
- [x] **P5-ACT2-V1 — Inspect the opportunity.** Verify both labels, the unit, objective, eleven placed models, three off-board, 1 CP and 0 VP each. Refresh. Hand off and verify B waits. Return to A without a submission.
- [x] **P5-ACT2-V2 — Start the action.** Use Start Cleanse once. Check HTTP 200, accepted and committed. Confirm only the vehicle is offered, Cleanse started and both histories agree. Verify another handoff and refresh without selecting anything.

Codex runs both checks in one packaged Windows x64 window for up to ten minutes using the [build and test procedure](../development/p5-cleanse-start-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Windows x64, opt-in Core 49.4.0. A starts Fixed Cleanse with Scouts at Expansion Objective 1 and has a second unit available to shoot. No vehicle shot, scoring, Tactical mission or Linux check.

### Windows verification

[PR #156](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/156) uses runtime `f47f18a612fc870fae20702495e1152c4064ccab` on Windows x64 with UE 5.8.3. Codex verified [all 1752 automated checks and both independent reviews](evidence/2026-12-22-p5cleansestart494-native.json) on 2026-12-22 UTC. PASS - both histories confirm one Cleanse start, unchanged models, 1 CP and 0 VP each, and only A's vehicle remaining to shoot. No turn-end scoring was tested. The [original Scout-only continuation](../development/p5-cleanse-494.md#automated-live-checks) passed again on a separate host with this build. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,007,303,687 bytes. The executable SHA-256 is `3d0c84486af97dee8d9fb567be238e9cdef8e1853a37c9724f3797e483b8c552`. After the [dedicated game setup](../development/p5-cleanse-start-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5cleansestart494\f47f18a\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-ACT2-V1 and P5-ACT2-V2 passed](evidence/2026-12-22-p5cleansestart494-visible.json) using Computer Use from 06:30:24 to 06:37:47 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `f47f18a` at checkpoint `62a0d72` with a separate Core 49.4.0 host. The Roster showed five Scouts per side. Inspection confirmed A’s vehicle at (7, 57), eleven placed models and three off-board. A saw Continue to shooting with Skip Cleanse and Start Cleanse with CORE Intercessor-like Infantry at Expansion Objective 1. Refresh and a private handoff to B and back preserved both choices and zero submissions. B waited. One click on Start Cleanse advanced A from revision 122 to 125. Session showed HTTP 200, accepted=true, committed=true and one accepted action. Only CORE Vehicle Monster appeared as a shooter. Show on board highlighted that model alone. After a private handoff B waited, A regained the vehicle choice and Refresh kept it unanswered. Both players retained 1 CP and 0 VP. The verifier confirmed one mission action start and unchanged positions. Scoring remains open. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 25 screenshots. No owner retest is required.

## P5-ACT1 — Show the Scout Cleanse choice and continue to Shooting

[PR #154](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/154) merged at 2026-12-22 05:51:19 UTC as `4ff35c4bfd4c10df3e47a68c01135ed4a98bd416`. Branch `codex/p5-cleanse-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

A separate Core-only game returned HTTP 409 when A tried to start Fixed Cleanse with no other unit deployed. Both players retained their previous request and revision. [Core issue #881](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881) records the reproduction. A separate game accepted Continue to shooting. In a separate in-process 49.4.0 [Core check](https://github.com/SobolGaming/Warhammer_40k_AI/issues/881#issuecomment-7937559465), starting Fixed Cleanse with the vehicle still available succeeded. Completing Shooting then returned 409 with `session_contract_rejected`. Neither player saw new events or a changed projection. The engine adapter reported a missing scoring rule. Leave Fixed Cleanse scoring open pending a Core fix. The client must not infer a score or resubmit an uncertain action.

### Implementation

- [x] Show A’s Fixed Cleanse opportunity after B declines Fire Overwatch. Identify the Scout squad and Expansion Objective 1. Keep the issued choices to continue to Shooting or start Cleanse distinct.
- [x] Verify the current player, unit, objective and issued options. Reject contradictory controls, preserve other finite offers and hide A’s controls during handoff.
- [x] Submit the issued continuation once. Verify both histories and A’s decline evidence. Keep the positions, missions, CP and VP unchanged. Stop at A’s unanswered Shooting unit choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Cleanse game.
- [x] **P5-ACT1-V1 — Inspect the opportunity.** Verify both labels, the unit, objective and unchanged 1 CP and 0 VP each. Refresh. Hand off and verify B waits. Return to A without a submission.
- [x] **P5-ACT1-V2 — Continue to Shooting.** Use Continue once. Check HTTP 200, accepted and committed. Confirm A can select a shooter, no action started and both histories agree. Verify another handoff and refresh without selecting anything.

Codex runs both checks in one packaged Windows x64 window for up to ten minutes using the [build and test procedure](../development/p5-cleanse-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Windows x64, opt-in Core 49.4.0. Fixed Cleanse for A’s Scouts at Expansion Objective 1, continuing to Shooting. Starting the action, scoring, other objectives, Tactical missions and Linux remain unverified.

### Windows verification

[PR #155](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/155) uses runtime `cec41aa86318bbe3a28dede650030d53f1c9a843` on Windows x64 with UE 5.8.3. Review of `9ec94f1` found that another friendly unit could hide both choices. The client now checks the Scout squad and issued eligible unit IDs separately from the list of units with targets. The first build repeated the older E02 C4701 warnings for Pixel and Origin. Review of `d70176f` found that the December mission pack reuses the same objective ID with different coordinates. The regression test covers both marker copies and preserves December’s issued labels. The live game uses the July pack. Codex verified [all 1733 automated checks and both independent reviews](evidence/2026-12-22-p5cleanse494-native.json) on 2026-12-22 UTC. PASS - both histories confirm A continued to shooting, no action started, positions unchanged, 1 CP and 0 VP each, and A's shooting unit unanswered. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,007,225,351 bytes. The executable SHA-256 is `454322d9a9914230f53e02bd2d76fe454c974659603ceab3cc871af9d5bf244f`. After the [dedicated game setup](../development/p5-cleanse-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5cleanse494\cec41aa\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-ACT1-V1 and P5-ACT1-V2 passed](evidence/2026-12-22-p5cleanse494-visible.json) using Computer Use from 06:15:27 to 06:17:05 UTC on 2026-12-22. The first launch failed its process ownership check before UI input. Cleanup then identified and stopped the owned game. The host stopped normally. Codex launched a fresh session using the same Windows x64 copy built from `cec41aa` at checkpoint `fce9a27` with a separate Core 49.4.0 host. A saw Continue to shooting with Skip Cleanse and Start Cleanse with CORE Intercessor-like Infantry at Expansion Objective 1. Refresh and a private handoff to B and back kept both choices with zero submissions. B saw a waiting panel and B’s own missions. One click on Continue advanced A from revision 115 to 118. Session showed HTTP 200, one accepted action and accepted=true, committed=true. After another private handoff B waited, A regained the unanswered Scout shooter choice and refresh kept the same positions, ten placed, four unplaced, 1 CP and 0 VP each. The per-view accepted counter reset on handoff. No mission action started. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 19 screenshots. No owner retest is required.

## P2-PRESET1 — Create a fresh Two Warlords game from the player menu

[PR #153](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/153) merged at 2026-12-22 05:31:21 UTC as `588e9e03f33dc9776c00baa42cf740ea5b09ad5b`. Branch `codex/p2-warlord-preset-494` starts there. Make the [Coterie pledge](../development/p5-pledge-quantity-494.md) available from a fresh match on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Add a Two Warlords preview for 49.4 players, listing forces, points, viewer and destination. Cancel locally or create once. Preserve the normal Create button, Open and spectator isolation. Reject stale controls.
- [x] Stage a separate fixed template with no game ID or seed. Check reproducibility against the selected Core and verify packaged access, corruption, missing data and fresh private randomness on each create. Keep the original canonical fixture unchanged.
- [x] Create in Unreal and play nine decisions using private handoffs and exact Core choices. Check both player histories, deployed positions and the round-one pledge. Leave the quantity unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run the template tests, offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Unreal playthrough.
- [x] **P2-PRESET1-V1 — Preview and create.** Inspect both armies and cancel with no requests. Reopen and confirm once. Record both initial views before A chooses anything. Verify the existing client presets remain separate.
- [x] **P2-PRESET1-V2 — Set up the Warlords.** Choose Fixed and no reserves for both players. Hand off privately. Deploy B then A using the [positions and step order](../development/p2-warlord-preset-494.md#p2-preset1-v2--set-up-the-warlords). Choose the pledge first and verify HTTP 200, both models and A’s unanswered pledge. Close and verify both histories.

Codex runs both checks using the [Windows build and play procedure](../development/p2-warlord-preset-494.md). Both block merge. Use one packaged game window for up to ten minutes. Record UTC, tester, candidate, package and Core identities, actions and private evidence. No owner retest is required. Custom lists, later choices and Linux remain open.

### Windows verification

[PR #154](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/154) uses runtime `f5f98c21435f6a897215e852c67e1aefb71ed0eb` on Windows x64 with UE 5.8.3. Review of `98cbb0d` found a missing sequencing notice in the history checker. The in-process Core adapter reproduced the failure after all nine decisions succeeded. The corrected checker verifies both round-start notices, including their request IDs, actor, game, type and round. A second in-process game passed for both viewers. The first build repeated the E02 C4701 warnings for Pixel and Origin. Codex verified [all 1720 automated checks and both independent reviews](evidence/2026-12-22-p2warlord494-native.json) on 2026-12-22 UTC. PASS - Unreal created the local game, checked both views, completed nine setup and sequencing choices and stopped at the unanswered pledge. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,006,862,855 bytes. The executable SHA-256 is `dec6462b9c2a45588c127d076e0d4e239707ab9dd111ae8b36c587b9fed233d1`. After the [dedicated game setup](../development/p2-warlord-preset-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p2warlord494\f5f98c2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P2-PRESET1-V1 and P2-PRESET1-V2 passed](evidence/2026-12-22-p2warlord494-visible.json) using Computer Use from 05:45:58 to 05:50:29 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `f5f98c2` at checkpoint `b3e4ab8` with a separate Core 49.4.0 host. At 1201 × 721 the preview showed Player A, Core 49.4.0, the correct host, both detachments and Fulgrim at 315 points per player. Cancel restored the ordinary Create and Open controls with zero session requests. One confirmation created one game. The read-only check captured both unplayed views before the first choice. All nine decisions returned HTTP 200. Each handoff hid the outgoing view. Both players chose Assassination and Bring It Down and completed reserves without assignments. After each pink preview, the inspector confirmed B at (40, 4.5) facing 180° and A at (4, 55.5) facing 0°. Both had 16 wounds, 0 CP and 0 VP. Choosing Pledges to the Dark Prince committed once and left the round-one Coterie pledge blank. The other sequencing option still uses a technical identifier. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 48 screenshots. No owner retest is required.

## P5-BSH2 — Choose the first rifle group for B’s Normal shooting

[PR #152](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/152) merged at 2026-12-22 04:59:40 UTC as `36374c8c04fd9bdb994f58ec15a842413883e195`. Branch `codex/p5-b-order-494` starts there. Continue from [B’s Normal declaration](../development/p5-b-shooting-494.md) with opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Distinguish B’s two declared Scout rifle groups by bearer position on B’s Shooting turn. Preserve A’s Normal fire and the separate Snap path.
- [x] Check shooter, target, request and issued groups against the current player view. Test inconsistent copies, stale controls and handoffs. Keep the order explicit.
- [x] Choose the rifle at X 1, Y 17 once. Verify both histories, first hit roll and pending reroll. Stop before accepting or spending CP. Check 2 CP and 0 VP each, ten placed Scouts and four unplaced models.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated ordering game.
- [x] **P5-BSH2-V1 — Inspect the groups.** Verify A waits, the curtain hides B’s controls, both positions match the board and refresh and handoffs preserve zero accepted actions.
- [x] **P5-BSH2-V2 — Fire one rifle first.** Verify one committed HTTP 200, B’s first hit roll, both public histories, unchanged points and B’s unanswered reroll. Check A still waits.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-b-order-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Further rolls and Linux remain open.

### Windows verification

[PR #153](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/153) uses runtime `7c91d1342cab4eb2d6b343bcb75548c9b9a6f8d4` on Windows x64 with UE 5.8.3. Review of `d348874` found two hit presentation errors. A conflicting roll could expose ordinary buttons and a different opposing unit could lose them. The client now checks all copies of the roll and the opposing squad. Tests cover both cases and verify the same hit value across refresh and handoff. The first build repeated the E02 C4701 warnings for Pixel and Origin. Review of `03fc3d0` found another unit on the board could hide B’s controls and an inconsistent actor could expose reroll controls. The parser now identifies the affected unit from Core’s offer and checks the two squads independently of other units. Codex verified [all 1705 automated checks and both independent reviews](evidence/2026-12-22-p5border494-native.json) on 2026-12-22 UTC. PASS - both histories confirm B's group at (1, 17), hits rolled 4 and 4, 2 CP and 0 VP each, and B's unanswered Command Re-roll on 4. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,006,451,377 bytes. The executable SHA-256 is `bdee80767232a594fcc82120cf53903f8c7f83589673c9b8af797b2eaa187adb`. After the [dedicated game setup](../development/p5-b-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5border494\7c91d13\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-BSH2-V1 and P5-BSH2-V2 passed](evidence/2026-12-22-p5border494-visible.json) using Computer Use from 05:28:35 to 05:30:35 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `7c91d13` at checkpoint `d275980` with a separate Core 49.4.0 host. At 1201 × 721, A waited for B in round one. The privacy curtain hid the board and choices on each handoff. B’s two rifle labels matched the two inspected models at (1, 17) and (1, 15.2). Inspection, refresh and a round trip through A preserved both groups with zero accepted actions. One click on (1, 17) produced a single accepted and committed HTTP 200. B saw a first hit die of 1, matching the first of Core’s rolls of 1 and 4. Keep die and Command Re-roll (1 CP) stayed unanswered. A waited with ten models placed, four unplaced, 2 CP and 0 VP each. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-BSH1 — Declare two Normal Scout rifles on B’s own turn

[PR #151](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/151) merged at 2026-12-22 04:39:43 UTC as `fab8997f989fdc7afb6d3360d5e7d99ca232b7b0`. Branch `codex/p5-b-shooting-494` starts there. Test [B’s Shooting phase](../development/p5-b-shooting-494.md) with opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Recognize B’s eligible Normal Scout rifles after A moved, both opponents declined Fire Overwatch, A ended Shooting and B remained stationary. Preserve A’s own Shooting and the distinct Snap path.
- [x] Allow B to select and review two distinct eligible rifles against the opposing Scout squad. Clear the selection on refresh or handoff. A waits without firing controls.
- [x] Confirm the declaration once. Verify both histories show the same two physical rifles and B’s unanswered group decision. Check 2 CP and 0 VP each, ten Scouts placed and four models unplaced.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated B Shooting game.
- [x] **P5-BSH1-V1 — Check B’s rifles.** Check both viewer headers, A waiting, B’s selection, review, cancellation, refresh and both handoffs with zero accepted actions.
- [x] **P5-BSH1-V2 — Confirm the declaration.** Verify one committed HTTP 200, both public histories, board, scores and B’s unanswered choice. Check A still waits.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-b-shooting-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Weapon group ordering, attacks and Linux remain open.

### Windows verification

[PR #152](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/152) uses runtime `92ab43e8da7935e08363a3d2922f0b0e69ee3b10` on Windows x64 with UE 5.8.3. Review of `1e6eea6` found that the helper could proceed without A’s Fire Overwatch offer. It now requires that offer in both views, submits the decline once and checks both histories. The regression test covers either or both views missing the offer. Codex verified [all 1688 automated checks and both independent reviews](evidence/2026-12-22-p5bshoot494-native.json) on 2026-12-22 UTC. PASS - both histories confirm B's two Normal rifles, 2 CP and 0 VP each, and no group selected. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,006,129,841 bytes. The executable SHA-256 is `358ed88bc2fe3ec59652b42befbb1173256644cf5292e1b3a94434d06e9813e0`. After the [dedicated game setup](../development/p5-b-shooting-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5bshoot494\92ab43e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-BSH1-V1 and P5-BSH1-V2 passed](evidence/2026-12-22-p5bshoot494-visible.json) using Computer Use from 04:56:47 to 04:58:50 UTC on 2026-12-22. Codex launched the Windows x64 copy built from `92ab43e` at checkpoint `d195647` with a separate Core 49.4.0 host. The 1201 × 721 window showed B’s turn in round one. A waited without shooting controls. B had four eligible rifles and one out of range. Inspecting the bearers at (1, 17) and (1, 15.2) highlighted different models. Selecting them in reverse order showed both positions in issued order against A’s Scouts. Cancel kept the draft editable. Refresh and a round trip through the privacy curtain cleared selections with no accepted actions. B reviewed both rifles again and confirmed once. Session showed HTTP 200, one accepted action and a committed command. Two weapon groups remained unanswered. A waited after handoff. Both views showed ten placed models, four unplaced, 2 CP and 0 VP each. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 33 screenshots. No owner retest is required.

## P4-FRESH4 — Play a five-round Fixed game from Create through the final score

[PR #150](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/150) merged at 2026-12-21 18:43:55 UTC as `c32b68f6e9f2d095016236c04c743bd2956e976b`. Branch `codex/p4-match-494` starts there. Extend the [opening round](../development/p4-fresh-round-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Play a complete Fixed game from Create using only the Unreal client's normal choices. Preserve all earlier endpoints. Have both reserve groups arrive in round two and keep all units stationary afterward. Decline optional reactions and skip attacks.
- [x] Verify the known opening, both arrivals, all later movement decisions, reactions, skipped shooters and the final choice. Record both public histories in overlapping time spans joined by each viewer's cursor. Reject missing, repeated or unexpected decisions.
- [x] Check the committed last action, all models, final result and score against Core. Confirm that refresh, handoff and reopening on the same host are read-only. Keep other game paths outside this acceptance.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Unreal playthrough.
- [x] **P4-FRESH4-V1 — Create and deploy.** Create the game, record both initial views, choose Fixed, declare reserves and deploy ten Scouts. Keep private handoffs covered.
- [x] **P4-FRESH4-V2 — Complete round one.** Reopen the live game. Play the first 25 choices through both opening turns, checking both viewers after A’s move, before B’s Movement choice and before A’s next Movement.
- [x] **P4-FRESH4-V3 — Bring on both reserves.** Confirm the vehicle and three-model group separately, inspect all 14 models and play through B’s second turn. Record both histories at the start of every turn.
- [x] **P4-FRESH4-V4 — Play rounds three and four.** Remain stationary, decline reactions for free and complete Shooting. Verify the skipped units, command points, scores and handoffs.
- [x] **P4-FRESH4-V5 — Finish the game.** Play round five. Capture both views just before the final skip. Submit it once, check the receipt and inspect both players’ final results, refresh and lack of decisions.
- [x] **P4-FRESH4-V6 — Reopen the result.** Reopen the same completed match, verify the same board and score with no new actions, close and check both histories.

Codex runs all six blocking checks in eight launches, splitting V4 between rounds and V5 between turns. Use the [same live match](../development/p4-match-494.md) in sequential packaged Windows x64 windows, one at a time, up to ten minutes each. Record UTC, tester, package, source, Core, observations and private evidence. No owner retest is required. Combat, Tactical missions and Linux remain open.

### Late-turn transport regression

On 2026-12-21 UTC, the first dedicated Windows test at `16962d5` [failed after 58 verified gameplay choices](evidence/2026-12-21-p4match494-failed.json). Core spent about 31 seconds processing A’s fourth Shooting completion. It logged HTTP 200, then reported a closed connection while writing the response. Both player views showed B’s Movement. The client could not verify the receipt. The host stopped without retrying the command. Three earlier catalog connection aborts occurred before creation.

The 120-second total request limit left Unreal’s separate activity limit at 30 seconds. Apply the same 120-second budget to mutation activity. Keep read limits, explicit reconciliation and the ten-minute limit per visible window. Allow 30 minutes for the automated game as a whole. Check a fresh game for 75 committed choices with no retransmission, including the late turns. Record intervals between command responses as a local measurement. These include projection reads and handoffs.

### Final board regression

On 2026-12-21 UTC, the next dedicated game at `1a43ee4` [failed the final board check](evidence/2026-12-21-p4match494-final-board-failed.json). All 75 gameplay commands returned HTTP 200. The check stopped before verifying the final receipt. Both Core views showed a draw with 14 healthy models in four units. The client’s inspector dropped visible wounds and membership when the stage changed from battle to complete. Keep the validated card data through completion, require matching player metadata before inspection and verify that setup, hidden cards and handoff remain protected.

### Windows verification

[PR #151](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/151) uses runtime `457c39fd7e2d5d22ffa0ff247987d19fc9df0aa4` on Windows x64 with UE 5.8.3. Review of `b929781` found that the observer could accept a changed activation order or a mismatched list of skipped shooters. The corrected observer checks the exact Movement sequence in each view, the order issued by Core and the agreement of both players’ public lists. Regression tests reject all three deviations. Review of `16962d5` passed. A lost response on choice 59 exposed the earlier activity limit described above. A new test checks the three timeout policies. Review of `1a43ee4` passed. The final-board failure led to a separate test for visible and redacted cards, the metadata check and the private handoff. Codex verified [all 1674 automated checks and both independent reviews](evidence/2026-12-21-p4match494-native.json) on 2026-12-21 UTC. PASS - Unreal created the local game, checked both views, completed 75 gameplay choices, checked the result, refreshed, handed off and reopened the match. No C4701 in this build log. Linux remains untested.

The median intervals between successful gameplay responses were 3.0, 7.5, 14.0, 24.0, 37.0 seconds for rounds one through five, in order. The first group includes setup and excludes the administrator start. The longest interval was 52 seconds. These figures include client readbacks and handoffs. All 75 choices needed just one submission each.

### Packaged run blocked before game creation

On 2026-12-21 UTC, Codex started the package from `457c39f` at checkpoint `1463320` on Windows x64 with opt-in Core 49.4.0. A Windows Security request for public-network access covered the game. The [ten-minute run ended at the time limit](evidence/2026-12-21-p4match494-blocked.json). The supervisor closed the game and stopped the local host. No UI decision was submitted. The executable and all four configuration files were unchanged. This attempt stopped before V1. V2 through V6 did not run.

- [x] **P4-FRESH4-Windows — Desktop owner, only if prompted.** If Windows Security asks whether to allow public networks to access **WarhammerClient**, choose **Cancel** and tell Codex the prompt is gone. The test connects to Core on `127.0.0.1` and needs no public-network permission. Codex will confirm that Session setup is unobstructed and record the UTC time and result here. If the prompt has already closed, the next run can proceed after confirming that Session setup is unobstructed. Codex verified unobstructed Session setup at 2026-12-22T03:47:14.048Z. All six checks passed in a fresh game. No owner gameplay test is required.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,005,955,249 bytes. The executable SHA-256 is `af5c1640c0d6631a5c84676206c4aac7c923269be9d4b6367edb5a659e92a7dd`. After the [dedicated game setup](../development/p4-match-494.md#dedicated-game) in the two terminals, use the following in place of the last two lines of the terminal 2 launch block. Run the launcher line again at each indicated restart.

```powershell
$exe = 'C:\SWDev\warhammer\.local\manual-client\p4match494\457c39f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $exe
```

### Packaged screen result

[P4-FRESH4-V1 through P4-FRESH4-V6 passed](evidence/2026-12-22-p4match494-visible.json) using Computer Use from 03:46:59 to 04:36:32 UTC on 2026-12-22. Codex used eight sequential launches of the Windows x64 copy built from `457c39f` at checkpoint `c00b006` with a separate Core 49.4.0 host. Both opening views were recorded before Fixed missions. Private handoffs covered the board. Strategic Reserves added 300 points and Deep Strike added zero. Each deployment preview showed five pink markers in the displayed zone. Core accepted both placements and A saw ten placed and four unplaced at Redeploy. Reopening restored A’s pending redeploy. Both players completed setup. A moved five Scouts four inches, kept both reserves off-board and ended Shooting. B stayed stationary and skipped one shooter too. Both free declines kept CP unchanged. Session showed HTTP 200 and commitment for the move and both skips. Both histories verified 21 then 25 choices, with three units available and 3 CP each at A’s second turn. Reopening on A restored round two. For both arrivals Edit removed the pink markers and retained every coordinate and facing. Confirming each once changed the visible counts to 11 placed / 3 unplaced and then 14 / 0. A skipped Deep Strike, Scouts and Vehicle in order. B skipped Scouts. Both free declines kept CP unchanged and every submission showed HTTP 200, accepted and committed. Both histories verified 35 then 39 decisions at 4 and 5 CP each. In rounds three and four A kept Scouts, Deep Strike and Vehicle stationary in that order, B kept Scouts stationary and neither side spent CP on Overwatch. The skip lists matched all offered shooters in order. Both histories confirmed 47, 51, 59 and 63 decisions with 6, 7, 8 and 9 CP each, all 14 models in place and 0 VP. Each submission showed one more accepted action and HTTP 200 with committed status. Both histories confirmed 71 decisions with 10 CP each and 74 before B’s final skip. Session showed a single committed HTTP 200 after that skip. B saw Game complete, Round 5, a 0–0 draw and 14 placed models without gameplay controls. Inspecting the vehicle showed (7, 57) at 0° with 12 of 12 wounds. Hand off hid the score, board and selection. A saw the same result, zero accepted actions and no old receipt. Refresh preserved A’s revision, result and board. Open as B and Refresh both preserved B’s final revision, the read-only draw, 14 models and zero accepted actions. Both histories confirmed all 75 decisions, both arrivals, 14 undamaged models, no attacks and 10 CP each. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 426 screenshots. No owner retest is required.

## P4-FRESH3 — Play both opening turns through the start of round two

[PR #149](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/149) merged at 2026-12-21 16:46:56 UTC as `db55b53bf8f67c95b9b15a4477cc0652473d3535`. Branch `codex/p4-fresh-round-494` starts there. Extend the [first turn from Create a game](../development/p4-fresh-turn-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Create the game in Unreal and complete both players’ first turns in that game. Keep all 21 earlier choices and the original test endpoint. Check B’s stationary Scouts, A’s free Overwatch decline and B’s one skipped shooter.
- [x] Verify both public histories in segments. Capture the initial state, A’s committed move, B’s first Movement choice and A’s first round-two Movement choice. Join by viewer, reject gaps and duplicates, preserve the privacy curtain and use no external mutations.
- [x] Check 25 unique decisions. Verify both five-model squads retain their positions and wounds, the four reserves stay off-board, both players have 3 CP and 0 VP and A sees the two reserve units and Scouts. Choose nothing in round two.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Unreal playthrough.
- [x] **P4-FRESH3-V1 — Create and deploy.** Create through the packaged UI. Record initial views. Choose Fixed missions, allocate both reserves and confirm each five-model deployment. Check the private handoffs and ten placed models.
- [x] **P4-FRESH3-V2 — Complete round one.** Reopen on the same host. Play A’s turn, record [both intermediate checks](../development/p4-fresh-round-494.md#p4-fresh3-v2--complete-round-one), then play B’s turn. Check HTTP 200 and commitment for both completions, verify the board, points and next choice, close normally and check both histories.

Codex runs both checks using the [Windows build and play procedure](../development/p4-fresh-round-494.md). Both block merge. Use one packaged game window at a time for up to ten minutes each. Record UTC, tester, candidate, package and Core identities, actions and private evidence. No owner retest is required. Later rounds and Linux remain open.

### Windows verification

[PR #150](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/150) uses runtime `6dc7995ab30c4a778143a34615db465727b72f1f` on Windows x64 with UE 5.8.3. Codex verified [all 1665 automated checks and both independent reviews](evidence/2026-12-21-p4round494-native.json) on 2026-12-21 UTC. PASS - Unreal created the local game, checked both views, completed 25 commands and stopped with A choosing a unit in round two. Existing E02 C4701 warning repeated. Linux remains untested.

### Packaged run blocked before game creation

On 2026-12-21 UTC, Codex started the package from `6dc7995` at checkpoint `27e8d53` on Windows x64 with opt-in Core 49.4.0. A Windows Security request for public-network access covered the game. The [ten-minute run ended at the time limit](evidence/2026-12-21-p4round494-blocked.json). The supervisor closed the game and stopped the local host. No UI decision was submitted. The executable and all four configuration files were unchanged. A second attempt ended at the ten-minute limit at 17:18 UTC with the same prompt and no game created. V1 was blocked and V2 was not run on both attempts.

- [x] **P4-FRESH3-Windows — Desktop owner, only if prompted.** If Windows Security asks whether to allow public networks to access **WarhammerClient**, choose **Cancel** and tell Codex the prompt is gone. The test connects to Core on `127.0.0.1` and needs no public-network permission. Codex will confirm that Session setup is unobstructed and record the UTC time and result here. If the prompt has already closed, the next run can proceed after confirming that Session setup is unobstructed. This blocks V1 and V2 only while the prompt covers the game. The owner confirmed dismissal. Codex verified an unobstructed game at 2026-12-21T18:29:40.595Z and both checks then passed.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,005,817,521 bytes. The executable SHA-256 is `cabf9703f0febdd38b362b9c82e4d89f3135d09369698b72fbf14eeb83673dd0`. After the [dedicated game setup](../development/p4-fresh-round-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4round494\6dc7995\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-FRESH3-V1 and P4-FRESH3-V2 passed](evidence/2026-12-21-p4round494-visible.json) using Computer Use from 18:29:09 to 18:43:08 UTC on 2026-12-21. Codex used two sequential launches of the Windows x64 copy built from `6dc7995` at checkpoint `5ade94b` with a separate Core 49.4.0 host. Created a fresh game, chose Fixed Assassination and Bring It Down for each player and reserved A’s vehicle and Deep Strike unit. Both players reviewed five pink markers before committing their deployments. The board showed ten placed and four unplaced models at A’s redeploy. Reopened as A and completed redeploys and prebattle. A’s five Scouts moved four inches. Both reserve units stayed off board. B’s Scouts remained stationary. The private view was hidden on handoffs. Each player declined Overwatch without spending CP and ended Shooting with one skipped unit. Both Session panels confirmed HTTP 200, accepted and committed. Round two opened with 3 CP and 0 VP each, A’s three Movement options and the same ten placed and four unplaced models. Both histories confirmed 25 decisions. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 164 screenshots. No owner retest is required.

## P5-HI3 — Select Khârn after Into the Fray and show the Charge roll

[PR #148](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/148) merged at 2026-12-21 14:27:46 UTC as `6b8c5965e766fe1b20280abbf35f5cb4aadee1f7`. Branch `codex/p5-heroic-charge-494` starts there. Resume [Into the Fray](../development/p5-heroic-paid-494.md) with one eligible charging unit on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Identify A’s pending selection of Khârn during B’s Charge phase. Show the paid cost, the enemy candidate and a read-only way to locate Khârn. Confirm the unit once with its issued identity. Core rolls the dice.
- [x] Verify payment, request, eligible unit and viewer. Reject changed, hidden and stale controls or repeated input. Show the roll from the matching committed command and clear it on refresh or handoff.
- [x] Check both histories from before the 2 CP payment. Expect A at 0 CP, B at 2 CP, three unchanged models and no further charge spend. Check both possible outcomes in tests and record the actual live branch. Leave A’s next decision open.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated interrupted Charge game.
- [x] **P5-HI3-V1 — Inspect the unit.** Check the interrupted turn, paid status, enemy and selection. Highlight only Khârn. Confirm no mutation on focus, refresh or private handoff. Check B waits without A’s controls.
- [x] **P5-HI3-V2 — Ask Core to roll.** Confirm once. Check both dice, capped value, accepted and committed HTTP 200, and the next request. On 4+ expect A’s target choice and 0 VP each. On 2–3 expect B’s 4 VP and A’s next-round Blessings. Check that the transient roll clears and both histories agree.

Codex runs both checks in one packaged Windows x64 window for up to ten minutes using the [build and test procedure](../development/p5-heroic-charge-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Later choices and Linux remain open.

### Windows verification

[PR #149](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/149) uses runtime `ab7edff82cd38902b86f9e3fdbddb667e20e8f4a` on Windows x64 with UE 5.8.3. The reviews of `3a68e57`, `ff40148` and `ba69a3a` led to checks for contradictory offers and hidden controls, explicit feedback when roll history is unavailable, and a distinct Into the Fray title. Dispatch tests verify zero requests for the inconsistent copies. B rolled below four during an earlier setup at 16:34:34 UTC, which remains untested. A fresh game and server supplied the result below. One rules catalog probe disconnected before the first POST. Codex verified [all 1654 automated checks and both independent reviews](evidence/2026-12-21-p5herosingle494-native.json) on 2026-12-21 UTC. PASS - both histories confirm one use of Into the Fray for 2 CP and one selection of Khârn. Core rolled 3 + 2 for a Charge budget of 5 inches. All three models are unchanged. A has 0 CP and B has 2 CP. B still owns Charge. Both have 0 VP. A's choice to target B's Khorne Lord of Skulls or decline is unanswered. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,005,777,073 bytes. The executable SHA-256 is `707f3178de74c000e5588d20882534929e66f21a3cb3bbb431d552b7682eb051`. After the [dedicated game setup](../development/p5-heroic-charge-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5herosingle494\ab7edff\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-HI3-V1 and P5-HI3-V2 passed](evidence/2026-12-21-p5herosingle494-visible.json) using Computer Use from 16:43:42 to 16:46:05 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `ab7edff` at checkpoint `4f00bef` with a separate Core 49.4.0 host. The compact HUD showed Into the Fray, B’s Charge, A acting, 2 CP already paid and B’s Lord of Skulls as the candidate. Show on board highlighted only A’s Khârn. Refresh cleared the highlight. A saw the same unit after handoff, B waited, the curtain hid the board and no action had been accepted. One Confirm Charge produced a committed HTTP 200 and one accepted action. Core rolled 5 + 1 for six inches. A retained 0 CP, B retained 2 CP, both had 0 VP and all three models stayed in place. B saw neither the roll nor A’s controls. Returning and refreshing left the target and decline choices unanswered and the roll cleared. Both live runs reached the target branch. Only synthetic tests covered the miss. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-CMD1 — Review a friendly Command stratagem before spending 1 CP

[PR #147](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/147) merged at 2026-12-21 13:54:35 UTC as `2f89e4401cf1534c5483563709e8a7057cf5ac2e`. Branch `codex/p5-command-stratagem-494` starts there. Continue from [B’s Daemonic Speed choice](../development/p5-command-ability-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Identify A’s friendly Fulgrim by issued unit identity even when both Warlords have the same name. Show the cost for Unshakeable Opponents, a free decline and a cancellable review before spending. Send the exact issued finite option once on confirmation.
- [x] Check the actor, request, target and price. Prevent a stale, hidden or inconsistent review from submitting. Test cancellation, refresh, handoff and duplicate input.
- [x] Verify both player histories, the binding to A’s Warlord, Core’s effect, unchanged models, A at 1 CP, B at 2 CP and 0 VP each. Leave Movement unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and a dedicated Command game.
- [x] **P5-CMD1-V1 — Inspect and cancel.** Open A’s Command phase. Check owner, target, price and free decline. Review and cancel, refresh, hand off to B and back. Check the privacy curtains and verify no spend or submission.
- [x] **P5-CMD1-V2 — Use the stratagem.** Review the 1 CP option. Test duplicate input with one double-click gesture on Confirm. Expect exactly one command and no Movement submission. Check HTTP 200, accepted and committed. Read both balances and verify both public histories through the unanswered Movement choice.

Codex runs both checks in one packaged Windows x64 window for up to ten minutes using the [build and test procedure](../development/p5-command-stratagem-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Later effect use and Linux remain open.

### Windows verification

[PR #148](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/148) uses runtime `e7b052c7cfb2d01e7ec88faf9b8049c73eb6a6eb` on Windows x64 with UE 5.8.3. Review of `87aaf97` found that checking only ordinary units could suppress valid choices for attached and embarked targets. Three Unreal tests also failed when a fixture changed an ID before splicing at the old offsets. The repair preserves physical target IDs and decline, verifies the target policy and fixes the fixture order. Review of `a13c4e3` identified a separate Command offer after declining. A fresh Core-only diagnostic confirmed three offers at revisions 73, 76 and 83 before Movement at 93. The last two used two-field payloads. Both players kept 2 CP. The revised client verifies both forms and requires a fresh review for each new two-choice offer on A’s Warlord. Review of `bf3aa19` passed. A negative test then reused a later revision and failed on stale input before the individual checks. Each mutation now runs with independent state. Movement buttons also consume a double-click crossing the transition. Codex verified [all 1631 automated checks and both independent reviews](evidence/2026-12-21-p5unshake494-native.json) on 2026-12-21 UTC. PASS - both histories confirm one 1 CP use for A's Fulgrim, attacker modifier permission through turn end, unchanged Warlords, A 1 CP, B 2 CP, 0 VP each and A's unanswered Movement unit choice. Existing E02 C4701 warning repeated. Linux remains untested. Multi-target Command lists keep Core’s original labels, which may repeat. Custom IDs that Core masks separately from option IDs are outside this verification.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,005,185,201 bytes. The executable SHA-256 is `83a455e0c73a3a057d4ae94f77edc9def64959ec73ef0a29b9f6860261efe62b`. After the [dedicated game setup](../development/p5-command-stratagem-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5unshake494\e7b052c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-CMD1-V1 and P5-CMD1-V2 passed](evidence/2026-12-21-p5unshake494-visible.json) using Computer Use from 14:24:56 to 14:26:56 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `e7b052c` at checkpoint `5d11908` with a separate Core 49.4.0 host. A’s inspector and action panel matched court-a:fulgrim. A cancelled the 1 CP review, refreshed a free decline review and handed off during a fresh paid review. B waited without the controls. Both curtains hid the board. Returning to A showed both options with zero accepted actions and 2 CP each. One double-click gesture on Confirm produced one more command POST. Session showed HTTP 200, accepted and committed. The new Movement button overlapped the top edge of the previous Confirm area in the compact layout. The gesture landed just below the overlap. A’s Movement decision remained unanswered, B waited, both Warlords stayed placed and A had 1 CP, B 2 CP, 0 VP each. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P5-ABILITY1 — Show the source and modes of a Command ability

[PR #146](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/146) merged at 2026-12-21 13:36:05 UTC as `1ba36b48e86381c399c532ce856e7c6dcbdc37d8`. Branch `codex/p5-command-ability-494` starts there. Continue from [A’s Punishment choice](../development/p5-punishment-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Show the source of a Command ability and the modes offered by Core. Keep the order and IDs. Distinguish B’s choice from A’s turn. Leave effect application and expiry with Core.
- [x] Check current ownership, source and mode identities. Test malformed, stale and wrong-viewer data. Retain immediate explicit submission.
- [x] Choose Daemonic Speed once as B. Verify the recorded ability, its effect, unchanged Warlords and 2 CP and 0 VP each in both histories. Stop before A responds to the following stratagem window.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Command ability game.
- [x] **P5-ABILITY1-V1 — Identify the source.** Check all three choices on B’s view. Confirm refresh, both privacy curtains, A waiting and B returning without a submission.
- [x] **P5-ABILITY1-V2 — Choose Daemonic Speed.** Submit the middle option once and inspect the committed HTTP 200 result and points. Leave A’s next stratagem offer unanswered. Verify both public histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-command-ability-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Later ability use and Linux remain open.

### Windows verification

[PR #147](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/147) uses runtime `a9574fec9a5ca5f3cd85162f95526fa65c22a086` on Windows x64 with UE 5.8.3. Codex verified [all 1618 automated checks and both independent reviews](evidence/2026-12-21-p5commandmode494-native.json) on 2026-12-21 UTC. PASS - both histories confirm B chose Daemonic Speed once, Fights First on B's Fulgrim until A's round-two Command phase, unchanged Warlords, 2 CP and 0 VP each and A's unanswered stratagem. Two rules catalog probes disconnected before the first POST. There were no later connection errors. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,004,810,929 bytes. The executable SHA-256 is `4b79eb06e705236bf64622ad674d0cb272d6581ce44c6fa7a4edc5b30010e348`. After the [dedicated game setup](../development/p5-command-ability-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5commandmode494\a9574fe\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-ABILITY1-V1 and P5-ABILITY1-V2 passed](evidence/2026-12-21-p5commandmode494-visible.json) using Computer Use from 13:50:00 to 13:53:39 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `a9574fe` at checkpoint `857b73f` with a separate Core 49.4.0 host. B saw its own Fulgrim in A’s Command phase at 1 CP and 0 VP each. The inspector confirmed B’s model at (40, 4.5) with 16 wounds. Beguiling Form, Daemonic Speed and Enthralling Hypnosis (Aura) stayed in order after Refresh and the return through both privacy curtains. A waited without those controls. Zero actions accepted. One Daemonic Speed click returned HTTP 200 and one accepted action. Session showed command_committed with accepted and committed true. B waited. After handoff A had the unanswered Unshakeable Opponents window with both Warlords placed, 2 CP and 0 VP each. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 19 screenshots. No owner retest is required.

## P5-MSN1 — Explain and submit a Punishment target in Command

[PR #145](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/145) merged at 2026-12-21 12:49:40 UTC as `624a3c413445c470c8d3c2f65f5f2c786cba5d1e`. Branch `codex/p5-punishment-494` starts there. Continue from [A’s Coterie pledge](../development/p5-pledge-quantity-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Explain A’s issued Punishment choice when B’s Fulgrim is the only fallback target. Identify the enemy using the public offer and current board. Keep submission explicit and immediate.
- [x] Validate the request, actor, mission and selection. Test inconsistent identities, stale state and handoffs. Preserve other primary choices and the default Core profile.
- [x] Verify the one submitted target in both histories. Check both Warlords, unchanged CP and VP and B’s ability choice during A’s Command phase.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Punishment game.
- [x] **P5-MSN1-V1 — Inspect the enemy.** Verify the enemy Warlord and fallback information. Check refresh, both handoffs, B’s waiting screen and A’s return with no accepted actions.
- [x] **P5-MSN1-V2 — Select the target.** Submit once, check the committed HTTP 200 result and the unchanged points. Check that B can act during A’s turn. Leave B’s three options unanswered and verify both public histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-punishment-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Other target sets and Linux remain open.

### Windows verification

[PR #146](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/146) uses runtime `01e2ba57c45fb3d12c86c3c9210da262705610e0` on Windows x64 with UE 5.8.3. Codex verified [all 1608 automated checks and both independent reviews](evidence/2026-12-21-p5punishment494-native.json) on 2026-12-21 UTC. PASS - both histories confirm A condemned B's Fulgrim once, 1 CP and 0 VP each, unchanged Warlords and B's unanswered ability choice during A's Command phase. Two rules catalog probes disconnected during startup before the first POST. No subsequent connection error was recorded. No C4701 in this build log. Linux remains untested.

Independent reviews identified five corrections before acceptance.

- `75f53a2` lost some valid choices and allowed malformed round fields. The client now preserves preferred choices, other armies and later rounds, and checks the opening round across copies.
- `3af98a9` assumed A's detachment and the order of the players. The target check now follows the public Warlord identity. An extra roster row alone cannot override the board.
- `0aa3bc6` lost July choices and could expose a button when both payloads had null choice types. The July Companion and pickup layouts keep their issued controls when their sources match.
- `f8bcd17` relied on the target label if both payloads were damaged. The public assignment and board now identify the mission independently of the label. Synthetic clicks sent no request for any of the three tested labels.
- `c14a030` could lose the choice with A in reserve. The client now distinguishes a verified Deep Strike formation from missing or inconsistent board data.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,004,430,513 bytes. The executable SHA-256 is `88c753064d6ee05597fe6aed0fd6760d24984a3db51bf9bcd19704b9dfea74f9`. After the [dedicated game setup](../development/p5-punishment-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5punishment494\01e2ba5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-MSN1-V1 and P5-MSN1-V2 passed](evidence/2026-12-21-p5punishment494-visible.json) using Computer Use from 13:32:49 to 13:35:12 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `01e2ba5` at checkpoint `d8aaf53` with a separate Core 49.4.0 host. At 1201 × 721 the Punishment panel identified B’s Fulgrim as the only fallback, explained the 0 CP cost and immediate submission, and agreed with the board inspector. Both Warlords had 16 wounds. Refresh and both private handoffs kept revision 54 and zero accepted actions. B waited without a target button. A clicked the issued enemy once. Session recorded HTTP 200, one accepted and committed action and revision 60. A waited. Through the curtain B saw round one, A’s turn and B acting, with Beguiling Form, Daemonic Speed and Enthralling Hypnosis (Aura) unanswered. Both Warlords stayed placed at 1 CP and 0 VP per player. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-QTY1 — Review and submit the opening Coterie pledge

[PR #144](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/144) merged at 2026-12-21 12:33:15 UTC as `c82df5a2e277122a3fb0026afe2904ec42f55efe`. Branch `codex/p5-pledge-quantity-494` starts there. Use opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e` for this [pledge](../development/p5-pledge-quantity-494.md). Keep 49.3.0 as default.

### Implementation

- [x] Recognize the issued mandatory quantity request for A’s Coterie in the opening round with one Fulgrim on each side. Confirm the public descriptor, actor and Warlord. Do not infer a maximum from the number of models.
- [x] Accept whole numbers from 0 to 9007199254740991. Explain the client limit for exact numbers. Support review, cancellation and explicit confirmation. Clear stale drafts on refresh and handoff, protect uncertain commands and hide the input from B.
- [x] Verify one confirmed pledge of 1 using both player histories. Check both Warlords remain at 16 wounds, 1 CP and 0 VP each and A’s unanswered Punishment choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated pledge game.
- [x] **P5-QTY1-V1 — Check entry and cancellation.** Verify invalid input, review zero and cancel. Check the largest supported amount in review, refresh, test both handoffs and verify B waits while A returns to a blank input and zero accepted actions.
- [x] **P5-QTY1-V2 — Confirm one pledge.** Pledge 1 once, check the committed HTTP 200 result, points and next actor. Verify B waits. Leave A’s Punishment choice unanswered and check both public histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-pledge-quantity-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Other quantity requests and Linux remain open.

### Windows verification

[PR #145](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/145) uses runtime `ff6fbf3ea151b0a8fd6bc891557d8c0480eaace0` on Windows x64 with UE 5.8.3. Codex verified [all 1600 automated checks and both independent reviews](evidence/2026-12-21-p5pledge494-native.json) on 2026-12-21 UTC. PASS - both player histories confirm one pledge of 1, 1 CP and 0 VP each, unchanged Warlords and A's unanswered Punishment target. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,004,127,921 bytes. The executable SHA-256 is `2b1087d47f5eec638f67c2217fe782c7cc35a16e8c21d5b3bb24a4fa05be6296`. After the [dedicated game setup](../development/p5-pledge-quantity-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5pledge494\ff6fbf3\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-QTY1-V1 and P5-QTY1-V2 passed](evidence/2026-12-21-p5pledge494-visible.json) using Computer Use from 12:45:12 to 12:48:53 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `ff6fbf3` at checkpoint `38907f4` with a separate Core 49.4.0 host. At 1201×721 Review stayed disabled for blank, -1, 1.5 and 9007199254740992. A double-click on Review showed A’s Fulgrim and 0 enemy units without submitting. Cancel cleared zero. Review showed all digits of 9007199254740991 and Refresh cleared it. A reviewed 1 and passed to B through the privacy curtain. B waited without input. A returned to a blank field, revision 46, 0 CP and 0 VP each and no accepted actions. A reviewed and confirmed 1 once. Session showed HTTP 200 and one accepted, committed action at revision 54. Both Warlords had 16 of 16 wounds in the inspector. Each player had 1 CP and 0 VP. A’s Punishment choice for the enemy Fulgrim remained unanswered and B waited. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 41 screenshots. No owner retest is required.

## P2-TURN1 — Distinguish the viewer, turn owner and acting player in battle

[PR #143](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/143) merged at 2026-12-21 11:59:46 UTC as `f257ee0ae821cc0a06cf532bb44e74340ed3118c`. Branch `codex/p2-battle-turn` starts there. Reuse the [Heroic Intervention game](../development/p5-heroic-decline-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep default 49.3.0.

### Implementation

- [x] In the player HUD show who is looking, the battle round, whose turn it is and who owns the pending decision. Use the current viewer’s own projection, including when that player is waiting. Keep player controls unchanged.
- [x] Suppress the additional information when unavailable, inconsistent or stale, including across handoff, invalidation and refresh. Preserve the existing setup and completed game presentation. Test malformed and mismatched identities.
- [x] Exercise both sides of the same round-one reaction and the next round. Verify the free decline once in both histories and leave A’s next offer unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline, launcher, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Heroic494 test.
- [x] **P2-TURN1-V1 — Read the reaction.** Check A and B see B’s turn and A’s decision during round-one Charge. Check the viewer changes behind a privacy curtain, B waits without controls and A can review. Verify compact and wide headers.
- [x] **P2-TURN1-V1b — Record mouse behavior.** During V1 compare read-only tab clicks before and after resizing. Record which controls activate, whether Enter works after a focus-only click and whether the action count stays at zero. This observation is required. Any intermittent automation issue belongs to the P6 input investigation.
- [x] **P2-TURN1-V2 — Read the round change.** Confirm A’s free decline once and verify HTTP 200 with a committed result. Check round two shows A’s turn and A acting in Command for both viewers. B waits, A’s Blessings stay unanswered and the histories agree.

Codex runs all three checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p2-battle-turn.md). All three block merge. Record UTC, tester, source, executable and Core identities, observed headers and private captures. No owner retest is required. Spectator changes and Linux remain open.

### Windows verification

[PR #144](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/144) uses runtime `cf7d998159ebea1a7919b05a764d675edd6d640f` on Windows x64 with UE 5.8.3. Review of `6794fba` found that a waiting or acting player could see a header that contradicted the reaction or Blessings request. The repair checks turn copies for both players, adds conflicting owner and round cases and initializes the round explicitly after a compiler warning. Inconsistent copies leave only the viewer name and do not change game controls. Review of `00aff98` found conflicting eligibility, missing finite opportunity validation and loss of the header when a Snap declaration names the reacting shooter. The new checks cover both viewers and allow a nested roll phase to differ from its parent. Codex verified [all 1593 automated checks and both independent reviews](evidence/2026-12-21-p2turn-native.json) on 2026-12-21 UTC. PASS - both histories confirm a free Heroic Intervention decline, unchanged models and CP, B scoring 4 VP for Outmaneuver, no Fights First, engagement or activation, and A's unanswered Blessings for both units. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,003,679,921 bytes. The executable SHA-256 is `2053a4d5bd92683acac28c62ed9172b84a241c9b8f81afc3e3e170b5aa9c3381`. After the [dedicated game setup](../development/p2-battle-turn.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p2turn\cf7d998\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P2-TURN1-V1, V1b and V2 passed](evidence/2026-12-21-p2turn-visible.json) using Computer Use from 12:29:30 to 12:32:16 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `cf7d998` at checkpoint `56303f8` with a separate Core 49.4.0 host. At 1561×924 and 1201×723 A saw R1 / TURN B / ACT A in Charge with both review options and 2 CP and 0 VP each. Both handoffs hid the board and header. B waited without controls and saw the same turn and actor at 1201×723 and 3840×2088. Refresh restored A’s choices. Direct Session clicks and clicks after settling the pointer over Session with a one-pixel scroll both opened the panel at 1561×924 and 1201×723. Action reopened on every return click. A stayed at revision 213 with zero accepted actions. Enter was unnecessary. The intermittent focus-only behavior in earlier runs did not recur here and remains open in P6. A confirmed the free decline once. The turn details cleared during sync. Session showed HTTP 200, accepted and committed once at revision 243. Both players saw R2 / TURN A / ACT A in Command, 2 CP each, A at 0 VP and B at 4 VP. A’s Blessings remained unanswered. B waited without dice or options. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 32 screenshots. No owner retest is required.

## P5-BLS3 — Use Unbridled Bloodlust during the opposing player’s turn

[PR #142](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/142) merged at 2026-12-21 11:40:06 UTC as `783b8d4b736449b83e7cd69854c53b44389a0a1c`. Branch `codex/p5-blessing-choice-494` starts there. Continue from [B’s Blessings offer](../development/p5-blessings-second-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep default 49.3.0.

### Implementation

- [x] Exercise one issued Unbridled Bloodlust choice as B while A owns the turn. Check the displayed dice and the cost against the current request. Use the exact issued option without rolling, paying or applying rules in the client.
- [x] Verify one committed selection and the resulting round-two effect for B’s Lord in both player histories. Check the two consumed dice, the target and duration, the unchanged board and wounds, 3 CP each and VP of 0 for A and 4 for B. Keep the two viewers’ histories separate.
- [x] Check handoff through to A’s Movement choice between Khârn and the Lord. Keep the waiting view clear of the other player’s controls. Do not select a mover.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run the offline tests, launcher checks, Windows builds, Unit and Camera, Resources, Managed, Attach, default and BlessingChoice494.
- [x] **P5-BLS3-V1 — Choose one Blessing.** Verify A waits and B has a nine-die pool for one unit. Match the single issued Unbridled Bloodlust dice pair, submit once and check HTTP 200 with one accepted and committed action.
- [x] **P5-BLS3-V2 — Check the turn transition.** Check B waits, hand off to A, verify the points and two Movement choices with no old dice controls and leave them unanswered. Check both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-blessing-choice-494.md). Both block merge. Record UTC, tester, source, executable and Core identities, actual dice, outcomes and private captures. No owner retest is required. Combined Blessings, applying the effect on a later roll and Linux remain open.

### Windows verification

[PR #143](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/143) uses runtime `9b385c18e15ebea603dbb63409fa5e69b37e72af` on Windows x64 with UE 5.8.3. Codex verified [all 1590 automated checks and both independent reviews](evidence/2026-12-21-p5blessingchoice494-native.json) on 2026-12-21 UTC. PASS - both histories confirm B's issued die pair and round-two Unbridled Bloodlust on B's Lord, unchanged models and wounds, 3 CP each, A 0 VP and B 4 VP, and A's unanswered Movement choice. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,003,494,065 bytes. The executable SHA-256 is `7431d9f6ab10b029ab079691355ecbdfc92d2d32b7fa974428a1fd22b99cad36`. After the [dedicated game setup](../development/p5-blessing-choice-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5blessingchoice494\9b385c1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-BLS3-V1 and P5-BLS3-V2 passed](evidence/2026-12-21-p5blessingchoice494-visible.json) using Computer Use from 11:54:53 to 11:58:30 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `9b385c1` at checkpoint `0e7c9e6` with a separate Core 49.4.0 host. At 1201×721 A waited without another player’s dice. The curtain concealed the game. B saw one affected unit on A’s turn in round two with base 8, Bloodshed 0, Idol 1 and dice 2 3 4 5 1 1 2 4 2. Unbridled Bloodlust alone displayed 2 2, matching the read-only check. Automated mouse clicks only focused several buttons, as in #141. The host command count was unchanged and the same offer was still pending before activation with Enter. Session showed one accepted and committed action, HTTP 200 and B’s revision advancing from 248 to 274. B waited after the choice. Handoff hid the view. A then saw Movement at revision 275 with Khârn and the Lord, no old dice, three models, 3 CP each, A at 0 VP and B at 4 VP. Neither unit was selected. P6 input follow-up remains open for intermittent mouse activation during automation. Check read-only controls before and after resizing and distinguish focus from activation. Never repeat an uncertain choice. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 36 screenshots. No owner retest is required.

## P5-BLS2 — Pass from No Blessing to the second player’s own dice

[PR #141](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/141) merged at 2026-12-21 11:19:24 UTC as `6a892dccb389f4381d3d6980784e5cef7ba6382f`. Branch `codex/p5-blessings-second-494` starts there. Continue from [A’s Blessings offer](../development/p5-blessings-pool-494.md) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep default 49.3.0.

### Implementation

- [x] Show a verified round-two Blessings offer for the player who can act when the opponent owns the turn. Keep the acting viewer, target units, Idol source and dice bound to the current request. Preserve the existing finite choices and generic fallback.
- [x] Let A submit No Blessing exactly once. Check the empty selection and B’s own roll in both player histories. Keep all three models, wounds, objectives, 2 CP per player and B’s 4 VP unchanged.
- [x] Check viewer isolation and stale data. Exercise the change of actor and B’s pool in a dedicated Unreal game and a separate packaged game. Leave B’s choice unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run the offline tests, launcher checks, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and BlessingsSecond494.
- [x] **P5-BLS2-V1 — Submit No Blessing.** Verify A’s pool of nine for two units. Send No Blessing once. Expect HTTP 200, one committed action and a waiting view without B’s choices.
- [x] **P5-BLS2-V2 — Inspect B’s pool.** Pass through the privacy curtain to B. Check a nine-die offer for one unit, eight base dice, one Idol and no Bloodshed spent. Compare the labels and costs against Core. Return to A, then B. Verify both histories and leave B’s offer unanswered.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-blessings-second-494.md). Both block merge. Record UTC, tester, source, executable and Core identities, observed dice, outcomes and private captures. No owner retest is required. Activating a Blessing and Linux remain open.

### Windows verification

[PR #142](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/142) uses runtime `fd9dae81d5d3e4e2a59d533de3becb119dcd034c` on Windows x64 with UE 5.8.3. Review of `c55095e` passed both source audits. Its Editor build failed with C4456 because the live test reused Dice for a cost array. The repair names that array SpentFaces and checks the full turn and actor label as suggested. The packaged comparison checks exact live costs against Core. Codex verified [all 1572 automated checks and both independent reviews](evidence/2026-12-21-p5blessingssecond494-native.json) on 2026-12-21 UTC. PASS - both histories confirm A chose No Blessing once, unchanged models, wounds and points, and B's unanswered nine-die Blessings offer on A's turn. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,003,404,465 bytes. The executable SHA-256 is `dd0f9d76aba50934f32a00023c69b9077ae9da69d9e08bd7842cdc640b580e99`. After the [dedicated game setup](../development/p5-blessings-second-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5blessingssecond494\fd9dae8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-BLS2-V1 and P5-BLS2-V2 passed](evidence/2026-12-21-p5blessingssecond494-visible.json) using Computer Use from 11:36:36 to 11:39:10 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `fd9dae8` at checkpoint `db19c40` with a separate Core 49.4.0 host. At 1201×721, A saw two units and dice 5 1 3 6 4 4 3 5 5 in round two. A chose No Blessing once and waited without dice or controls. Session showed HTTP 200, one accepted and committed action, revision 243 to 248. Both players kept 2 CP, A had 0 VP and B had 4 VP. Mouse clicks activated Open, the choice, Session, Hand off and Ready on the first attempt. The focus-only behavior observed in #141 did not recur. The curtain hid the board and offer. B saw Player A’s turn, Player B chooses, one affected unit, base 8, Bloodshed 0, Idol 1 and dice 5 5 4 6 4 5 3 6 6. All 22 options matched Core’s read-only comparison. No Blessing cost nothing. Decapitating Strikes alone used 6 6. Each other single and each first selection in a pair used 5 5. Second selections used 6 6 for Decapitating Strikes or Warp Blades and 4 4 for the others. A still waited on handback. Returning to B restored the same roll and all 22 options at 248 with three models placed. B submitted nothing. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 24 screenshots. No owner retest is required.

## P5-BLS1 — Show the Blessings pool and dice spent by each option

[PR #140](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/140) merged at 2026-12-21 10:50:33 UTC as `bd1b04612d8edb7dd39ef0b3d8d08391185cdfb7`. Branch `codex/p5-blessings-pool-494` starts there. Continue from the [free Heroic Intervention decline](../development/p5-heroic-decline-494.md) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep default 49.3.0.

### Implementation

- [x] Label the active player’s verified World Eaters round-two choice. Show the current dice, base count, Bloodshed points spent, Idol sources and number of units using the same viewer’s request. Do not compute eligibility or roll dice locally.
- [x] Annotate each issued Blessing with the actual faces referenced by Core. Keep No Blessing available. Preserve issued ordering, identities and immediate finite submission. Keep generic choices when annotations cannot be verified. Hide the details during refresh and handoff.
- [x] Exercise invalid and stale data. Verify this offer after A’s free Heroic decline in both a dedicated Unreal test and a separate packaged game. Stop without answering the Blessings choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline tests, launcher checks, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and Heroic494 with the new pool assertions.
- [x] **P5-BLS1-V1 — Read the pool.** Decline Heroic Intervention once for free. Verify HTTP 200 and commitment. Check two units, nine faces, eight base dice, zero Bloodshed and one Idol. Check the option labels and displayed dice against Core’s issued indexes. Leave all options untouched.
- [x] **P5-BLS1-V2 — Protect the choice.** Refresh. Hand off to B, check the private waiting view, then return to A. Check that the same dice and options return. Verify the two histories and leave the choice unanswered.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-blessings-pool-494.md). Both block merge. Record UTC, tester, source, executable and Core identities, observed dice and costs, and private captures. No owner retest is required. The second player's pool, applying a Blessing and Linux remain open.

### Windows verification

[PR #141](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/141) uses runtime `8a7baf9c9a653046f4b6a91be01b95600f5fb35c` on Windows x64 with UE 5.8.3. Review of `7119d0a` passed both audits. MSVC reported a possible uninitialized count. The revision initializes both counts and tests a separate double and a triple in one pair, as suggested by the reviewers. Codex verified [all 1556 automated checks and both independent reviews](evidence/2026-12-21-p5blessings494-native.json) on 2026-12-21 UTC. PASS - both histories confirm a free Heroic Intervention decline, unchanged models and CP, B scoring 4 VP for Outmaneuver, no Fights First, engagement or activation, and A's unanswered Blessings for both units. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,003,202,737 bytes. The executable SHA-256 is `8e66f5576909005372da3c717676fb14778741188b7cdeb0c6f48f1ff53d5eb1`. After the [dedicated game setup](../development/p5-blessings-pool-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5blessings494\8a7baf9\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-BLS1-V1 and P5-BLS1-V2 passed](evidence/2026-12-21-p5blessings494-visible.json) using Computer Use from 11:10:53 to 11:18:14 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `8a7baf9` at checkpoint `5dae0ee` with a separate Core 49.4.0 host. At 1201×721 A declined Heroic Intervention once for 0 CP. Session showed HTTP 200, accepted and committed, revision 213 to 243. A had 2 CP and 0 VP, B had 2 CP and 4 VP. A’s round-two panel matched the public decision for two units, base 8, Bloodshed 0, Idol 1, dice 1 6 4 5 4 2 3 2 1 and all ten options. No Blessing used no dice. Martial Excellence, Rage-fuelled Invigoration and Total Carnage each used 4 4 alone. Invigoration also used 2 2 paired with either of the others at 4 4. Unbridled Bloodlust used 1 1 alone and with each of those three at 4 4. Both ones remained legible across the line wrap. Refresh preserved the offer. The privacy screen concealed it and B saw only waiting, with three models and no dice or actions. Returning through Ready restored A’s same nine dice and ten costs at 243. No Blessing decision was submitted. Several automated mouse clicks only focused buttons in this launch. Keyboard navigation and Enter completed the check. Recheck mouse activation in the next package and track any reproducible problem under P6. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 55 screenshots. No owner retest is required.

## P4-FRESH2 — Play a full opening turn with both reserve units and no attacks

[PR #139](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/139) merged at 2026-12-21 09:54:01 UTC as `a5c9c276da70ab6ed8361a936273e05770911de7`. Branch `codex/p4-fresh-turn-494` starts there. Take the [new game](../development/p4-fresh-match.md) through [Shooting completion](../development/p5-shooting-skip-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Preserve default 49.3.0.

### Implementation

- [x] After choosing a reserve unit during Movement, show which unit and how many models will remain off the board. Require the current acting viewer's own consistent reserve and stationary action details. Preserve the issued action and clear descriptions on a new request or handoff.
- [x] Create the standard local game in Unreal. Play Fixed secondaries, reserve declarations, both deployments, redeploys and prebattle. Move the Scouts four inches, keep both reserves stationary, decline Fire Overwatch and end Shooting without attacking.
- [x] Check contradictory and stale reserve details, both player views, all actions and the two public histories. Verify no attacks, ten undamaged Scouts, four unplaced models, 2 CP and 0 VP each. Stop at B’s unanswered Movement choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run verifier and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the fresh turn through Unreal automation.
- [x] **P4-FRESH2-V1 — Create and deploy.** Use Create a game. Choose Fixed secondaries, declare both reserves and deploy five Scouts each. Check privacy through handoffs, formation and facing for each side and four unplaced models.
- [x] **P4-FRESH2-V2 — Finish the turn.** Complete redeploys and prebattle. Move A’s Scouts. Before selecting a reserve, run the [history checkpoint](../development/p4-fresh-turn-494.md#p4-fresh2-v2--finish-the-turn) in terminal 3. Check both reserve descriptions, keep both off-board, pass to B for a free decline and back to A to skip Shooting. Verify HTTP 200 and commitment, points, unchanged wounds, B’s choice and both histories.

Codex runs both checks using the [Windows build and play procedure](../development/p4-fresh-turn-494.md). Both block merge. Use one packaged game window at a time for up to ten minutes each. Record UTC, tester, candidate, package and Core identities, actual actions and private evidence. No owner retest is required. Other opening routes and Linux remain open.

### Windows verification

[PR #140](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/140) uses runtime `8bbb49fadf7bd37a3b4f8e9038005784796a57e5` on Windows x64 with UE 5.8.3. Codex verified [all 1554 automated checks and both independent reviews](evidence/2026-12-21-p4turn494-native.json) on 2026-12-21 UTC. PASS - Unreal created the local game, checked both views, completed 21 commands and stopped with B choosing the Scouts in Movement. No C4701 in this build log. Linux remains untested.

### What changed during verification

- Review of `20c346c` caught a mismatch between the move proposal and its notice. The proposal identifies the actor. The notice identifies the active player. The verifier now checks each field in its own event.
- Two automated games on `0d6d77c` stopped after 16 decisions. Ingress was also available and the client hid the reserve summary. The client now finds Remain Stationary by ID, checks any corresponding Ingress option against the same reserve and keeps Core's button order. The native test reads both summaries before submitting.
- The native playthrough passed on `42ee56e`, but the separate history check failed. Both starting cursors expired. Even a checkpoint at deployment left A with 130 events. Splitting after the Normal Move produced 80 and 78 events for A and 74 and 77 for B in another game. The verifier now checks that each viewer's two intervals join without gaps or duplicate events.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,002,878,129 bytes. The executable SHA-256 is `7beb38bc7ab1ee8bb8802d31bec61c0ef7aa63b95cb53c73b58f78edb1fbca78`. After the [dedicated game setup](../development/p4-fresh-turn-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4turn494\8bbb49f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-FRESH2-V1 and P4-FRESH2-V2 passed](evidence/2026-12-21-p4turn494-visible.json) using Computer Use from 10:34:51 to 10:49:19 UTC on 2026-12-21. Codex used two sequential launches of the Windows x64 copy built from `8bbb49f` at checkpoint `9017514` with a separate Core 49.4.0 host. At 1201×721 I created a game, chose both Fixed pairs, checked the 300/1000 reserve total and saw two sets of five pink previews inside the opposing zones. Confirming each formation once left ten placed and four off-board. Reopening at revision 37 restored both squads and A’s redeployment choice. Private handoffs hid the board and player details. After redeploy and prebattle passes, the five Scouts moved four inches toward B with 1 CP each. I saved the read-only history checkpoint, kept the three Deep Strike models and one Strategic Reserves model off-board and declined B’s Overwatch once at no cost. End Shooting listed one skipped unit. Session showed HTTP 200, accepted and committed after movement and shooting. B could highlight the five Scouts without answering Movement, with 2 CP and 0 VP each. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 153 screenshots. No owner retest is required.

## P3-SEL8 — Connect Normal rifle choices to the Scouts on the board

[PR #138](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/138) merged at 2026-12-21 09:37:49 UTC as `0004360fd38ee3653d54056009a7c966a4269f44`. Branch `codex/p3-rifle-inspection` starts there. Continue from [the five eligible rifles](../development/p5-full-squad-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Let A show a Normal Scout rifle's physical bearer on the board from its declaration row. When A clicks a current bearer, identify its row. Keep inspection independent of weapon selection, target and submission.
- [x] Use exact current model, declaration and player identities. Revoke stale controls after refresh and handoff. Test missing and contradictory references without inferring a bearer from the row number or coordinates.
- [x] Reuse the five eligible rifles and the two-rifle declaration in a real 49.4.0 game. Keep the original gameplay command intact.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated full-squad regression.
- [x] **P3-SEL8-V1 — Inspect both ways.** Check row-to-board and board-to-row identity. Inspect a different bearer with a draft. Check selection and zero submissions. Refresh, focus again and pass through both privacy curtains. Verify stale selections and A’s controls disappear for B.
- [x] **P3-SEL8-V2 — Preserve the draft.** Inspect another model with two rifles selected. Review and cancel. Recheck both choices, commit once and verify both public histories, HTTP 200, points and two unanswered groups.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p3-rifle-inspection.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Other weapons, group resolution and Linux remain open.

### Windows verification

[PR #139](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/139) uses runtime `af6e9e80c0cf3f0eecb7ef69deb7f747a8d59a7e` on Windows x64 with UE 5.8.3. Codex verified [all 1538 automated checks and both independent reviews](evidence/2026-12-21-p3rifle-native.json) on 2026-12-21 UTC. PASS - both players' histories confirm one Normal declaration with the selected two rifles, unchanged points and models, and A's unanswered weapon groups. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,002,691,761 bytes. The executable SHA-256 is `d7859d45c37e0057c427759dd2fb161ecb1a3fbb15a0fcef2a5f5af61e505d78`. After the [dedicated game setup](../development/p3-rifle-inspection.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3rifle\af6e9e8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3-SEL8-V1 and P3-SEL8-V2 passed](evidence/2026-12-21-p3rifle-visible.json) using Computer Use from 09:49:52 to 09:53:04 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `af6e9e8` at checkpoint `ebe8a8a` with a separate Core 49.4.0 host. At 1201 × 721 all five rifles were selectable. Show bearer on row 2 selected the Scout at (1, 39). Clicking the adjacent token identified row 3 at (1, 40.8). Inspecting row 1 left row 3 selected for firing. Refresh cleared both. With a new draft and focus, B waited behind a private handoff without A’s controls. A returned with zero selected and zero accepted. Inspecting (1, 37.2) left only (1, 40.8) and (1, 39) selected. Review showed two distinct copies and Cancel preserved them. Confirm appeared under the prior Review position. Double-clicking Review left it open with no submission. One separate confirmation gave HTTP 200, accepted and committed at revision 128. Both players had 1 CP and 0 VP. Only the two chosen groups were offered, left unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P5-SKIP1 — Show which units will skip Shooting before ending the phase

[PR #137](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/137) merged at 2026-12-21 09:17:32 UTC as `0712efc4cc15397e5819fadf31580aabdb6cc3fe`. Branch `codex/p5-shooting-skip-494` starts there. Continue from [selecting a shooter](../development/p5-shooting-selection.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Explain the immediate end-of-Shooting option. Show how many units will skip Shooting and identify each of them using the issued list. Keep the Core option order and the separate shooter focus.
- [x] Match the current candidate and skipped identities without guessing from the board. Test duplicate, missing and unrelated units. Preserve 49.3.0 and reject stale submissions.
- [x] Use Core 49.4.0 after B declines Overwatch. Complete A’s Shooting once without firing. Check both public histories for the skipped Scout, unchanged models and VP, CP and the next decision.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and dedicated Shooting completion.
- [x] **P5-SKIP1-V1 — Inspect the skipped unit.** Check the count and identity against A’s shooter. Focus without submitting. Refresh and verify both private handoffs. Confirm B waits and A returns with no accepted actions.
- [x] **P5-SKIP1-V2 — Finish Shooting.** End Shooting once and check HTTP 200 and a committed action. Verify B’s Movement choice, points, models and both public histories. Leave Movement unanswered.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-shooting-skip-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Multiple shooters in the same live game and Linux remain open.

### Windows verification

[PR #138](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/138) uses runtime `bcfe2e9706d5521e1a08e503ab7c9c2f05a9e00e` on Windows x64 with UE 5.8.3. Review of `5991814` found a path that could submit completion through the wrong decision type. The client now identifies the option before routing, discards choices for the wrong decision type and tests the submission guard after a refresh. Codex verified [all 1537 automated checks and both independent reviews](evidence/2026-12-21-p5skip494-native.json) on 2026-12-21 UTC. PASS - both histories confirm one skipped Scout unit, no attacks, unchanged models and VP, 2 CP each and B's unanswered Movement selection. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,002,557,617 bytes. The executable SHA-256 is `456ba02fc048078545b61e22249ae8cf9534eb926c95fc465b43236796e49eed`. After the [dedicated game setup](../development/p5-shooting-skip-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5skip494\bcfe2e9\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SKIP1-V1 and P5-SKIP1-V2 passed](evidence/2026-12-21-p5skip494-visible.json) using Computer Use from 09:35:24 to 09:36:59 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `bcfe2e9` at checkpoint `09338d9` with a separate Core 49.4.0 host. At 1201 × 721 the end-of-phase button named the same army-alpha:scout-redeploy-unit as the shooter and indicated one skipped unit. Show on board highlighted all five Scouts, and refresh cleared the highlight. Both privacy curtains worked. B waited, and A returned to revision 111 with zero accepted actions and both options intact. A ended Shooting once. Session showed HTTP 200, accepted and committed at revision 164. A waited and B had one five-model Movement choice. The HUD showed 2 CP and 0 VP each, ten models placed and four unplaced. B’s choice remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P5-HI2 — Review and spend 2 CP for Into the Fray with Khârn

[PR #136](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/136) merged at 2026-12-21 08:37:17 UTC as `c74aab0b46e48b2862c7319885b41252c936a538`. Branch `codex/p5-heroic-paid-494` starts there. Continue from [the free Heroic Intervention response](../development/p5-heroic-decline-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Preserve A’s free decline. Offer a separate paid Heroic Intervention review for Khârn the Betrayer with Into the Fray in the prepared three-model game. Show the 1 CP base cost and 1 CP supplement. Keep B as turn owner.
- [x] Bind the paid proposal to the current actor, rule, timing, friendly unit and effect. Check the current request, board and cards. Invalidate stale reviews after refresh or handoff and guard uncertain outcomes. Leave legality, spending and charge resolution to Core.
- [x] Verify one paid use, A at 0 CP and B at 2 CP. Check both public histories, unchanged models, wounds and points scored and A’s unanswered selection of the charging unit before any further roll.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated paid intervention game.
- [x] **P5-HI2-V1 — Compare both reviews.** Inspect and cancel free and paid reviews. Double-click Review decline at 1201 × 721. Verify zero accepted actions and that the free confirmation is separate from the original click. Verify refresh clears confirmation. Hand off with privacy in both directions and check B waits. Return to A with zero accepted actions.
- [x] **P5-HI2-V2 — Use Into the Fray.** Confirm the 2 CP use once. Check the receipt, balances and A’s only charging-unit choice. Verify B waits, leave Khârn unanswered and check both public histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-heroic-paid-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Further charge decisions and Linux remain open.

### Initial packaged check

On 2026-12-21 UTC, Codex completed 1,529 Windows checks and both paid-reaction screen checks at `586a43d` (launch checkpoint `eaf812b`). Both histories agreed. The compact layout placed the free confirmation directly under the original click. No unintended submission was observed. The revised controls keep Cancel in the original review slot and consume double-clicks. Repeat all acceptance checks for the changed source.

### Windows verification

[PR #137](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/137) uses runtime `94c39d4e5255c38271cbfd2778a9576a6c55de27` on Windows x64 with UE 5.8.3. Review of `293930e` found two incorrect expectations in IntoTheFray494. The original run had 288 passes and one failure. The corrected test checks that a stale battlefield request or malformed candidates prevent both responses. Paid-only targeting errors continue to allow a decline. Codex verified [all 1529 automated checks and both independent reviews](evidence/2026-12-21-p5heroicpaid494-native.json) on 2026-12-21 UTC. PASS - both histories confirm one Into the Fray use on Khârn, A at 0 CP, B at 2 CP, unchanged models and VP and A's unanswered charging-unit choice before rolling. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,002,418,865 bytes. The executable SHA-256 is `aa174bdf9cd14f6306e0ca27b65737a448915e924602c048d8724483ee17bd62`. After the [dedicated game setup](../development/p5-heroic-paid-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5heroicpaid494\94c39d4\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-HI2-V1 and P5-HI2-V2 passed](evidence/2026-12-21-p5heroicpaid494-visible.json) using Computer Use from 09:14:09 to 09:16:35 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `94c39d4` at checkpoint `146659b` with a separate Core 49.4.0 host. At 1201 × 721 a double-click on Review decline opened the free review and left the pointer on Cancel, clear of Confirm. Both free and paid reviews could be canceled. Refresh and handoff cleared the paid review. B waited and A returned through the privacy curtain to both choices at revision 213 with zero accepted actions. One confirmation for Khârn produced HTTP 200 and one accepted and committed action at revision 221. The HUD showed A at 0 CP, B at 2 CP, 0 VP each and three models in place. Only Khârn was offered to charge. B waited and that selection stayed unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 23 screenshots. No owner retest is required.

## P4-FRESH1 — Guide a fresh local game through setup and the first Normal Move

[PR #135](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/135) merged at 2026-12-21 08:01:41 UTC as `ea596090a15160c7b5c5249479f839bbcb2d0ee4`. Branch `codex/p4-fresh-match` starts there. Connect the existing [squad deployment](../development/p4-group-deployment-testing.md) and [Normal Move](../development/p4-normal-move.md) controls in one ordinary game on default Core **49.3.0** at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Preserve opt-in 49.4.0.

### Implementation

- [x] Add short instructions for secondaries, reserve declarations, deployment, redeployment and prebattle. Explain private handoffs without exposing hidden choices or inferring who acts. Show reserve figures only from a complete, consistent offer for the acting viewer. Preserve issued choices and explicit confirmation.
- [x] Create the ordinary game in Unreal. Follow the public session through both Fixed choices, two reserve declarations, two five-model deployments and completion of redeployment and prebattle. Make one Normal Move. Do not prepare this position with a script.
- [x] Exercise malformed and wrong-viewer data. Check handoff cleanup, both player views, all ten poses and four unplaced reserve members. Stop at A’s two outstanding Movement choices.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run verifier and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and an uninterrupted new game through Movement using Unreal automation.
- [x] **P4-FRESH1-V1 — Create and deploy.** Start at Create a game. Check the instructions and privacy through Fixed secondary choices and Strategic Reserves then Deep Strike. Place B’s five Scouts and A’s five Scouts, with review and confirmation. Verify both units and four unplaced models.
- [x] **P4-FRESH1-V2 — Reach Movement.** Complete redeploy and prebattle for A and B. Move A’s Scouts four inches along X. Check HTTP 200 and commitment, the new poses, B unchanged, 1 CP each, and A’s two unanswered reserve choices. B sees the move and waits. Verify both histories with player reads only.

Codex runs both checks using the [Windows build and play procedure](../development/p4-fresh-match.md). Both block merge. Use one packaged game window at a time for up to ten minutes each. Keep the dedicated server running if a handoff between windows is needed. Record UTC, tester, candidate, package and Core identities, actual actions and private evidence. No owner retest is required. Other opening routes and Linux remain open.

### Windows verification

[PR #136](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/136) uses runtime `cdf5be6f371a845a65cf459ab20c9f5bd764d7ab` on Windows x64 with UE 5.8.3. Review of `9481df2` found that inconsistent reserve costs could display. The first SetupReserveFigures run also failed because an opponent’s masked formation suppressed valid amounts. The fix checks component sums, cargo, limits and Deep Strike, accepts explicit opponent redaction and checks the displayed values in a live game. Review of `a03733f` also identified masked opposing rows in the history checker and inconsistent sources or cargo in reserve data. The checker now compares the physical roster separately and verifies masking for both viewers. The HUD omits amounts on unsupported rows. Codex verified [all 1514 automated checks and both independent reviews](evidence/2026-12-21-p4fresh-native.json) on 2026-12-21 UTC. PASS - Unreal created the local game, checked both views, completed 15 commands and 9 handoffs and stopped with A choosing between two reserves. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,002,018,993 bytes. The executable SHA-256 is `b8f643a5eac74bd24aa3b60b27a38b00d73e62152983c38db6cc6b500dcf41f5`. After the [dedicated game setup](../development/p4-fresh-match.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4fresh\cdf5be6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-FRESH1-V1 and P4-FRESH1-V2 passed](evidence/2026-12-21-p4fresh-visible.json) using Computer Use from 08:23:07 to 08:36:24 UTC on 2026-12-21. Codex used two sequential launches of the Windows x64 copy built from `cdf5be6` at checkpoint `7dfa82b` with a separate Core 49.3.0 host. From Create a game, both players chose Fixed with Assassination and Bring It Down behind private handoffs. A saw Strategic Reserves add 300 points and Deep Strike add zero against the 1,000 point limit. Both choices committed. Both five-Scout previews appeared within the outlined zones and placement progressed from zero to five to ten placed with four unplaced. Opening the same game as A restored revision 37 and both formations. A then B completed redeploys and prebattle actions with matching instructions and private handoffs. A selected the placed Scouts and reviewed all five destinations four inches along X before a single confirmation. Session showed HTTP 200, accepted and committed at revision 89 with 1 CP each. Only the two reserve units remained for A. After handoff B saw the moved Scouts, B’s unchanged squad and a waiting panel without A’s controls. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 136 screenshots. No owner retest is required.

## P3-SEL7 — Inspect offered reserves without placing models

[PR #134](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/134) merged at 2026-12-21 07:35:29 UTC as `85f1413a56313e0a9132a74889943c29292bc738`. Branch `codex/p3-reserve-focus` starts there. Extend [roster focus](../development/p3-roster-focus.md) with a separate list for the current player’s issued reserve choices. Run the default **49.3.0** game at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep 49.4.0 opt-in.

### Implementation

- [x] Show the current actor’s verified reserve choices in issued order with unit identity and count. Provide local inspection from the roster and Action. No invented position, arrival method or eligibility.
- [x] Switching to a reserve clears board selection and tint. Keep actual submission separate. Reject stale rows, hidden or invalid members and other viewers. Clear focus on refresh and handoff.
- [x] Test both reserves in a disposable game. Verify no submission on inspection. Select the placed Scouts explicitly once and confirm both projections still match the original board.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and FocusSession.
- [x] **P3-SEL7-V1 — Inspect reserves.** In compact and wide layouts, inspect both reserve units and a placed squad. Check the same focus in both panels, no reserve token, no retained tint and no accepted action. Refresh to clear.
- [x] **P3-SEL7-V2 — Privacy and explicit action.** Hand off to B and back. Check viewer isolation, then submit only the placed squad. Verify HTTP 200, one committed action, three available movement actions and the original poses through both views.

Codex runs both checks in one packaged Windows x64 game for up to ten minutes with the [build and test procedure](../development/p3-reserve-focus.md). Both block merge. Record UTC, tester, source, package and Core revisions, actual observations and the private capture index. No owner retest is required. Transport inspection and Linux verification remain open.

### Windows verification

[PR #135](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/135) uses runtime `fc48fb699f382c1fb583eed3447715761500ae5b` on Windows x64 with UE 5.8.3. Review of `7ac7c2a` found that relying on the Movement offer and battlefield alone could leave a hidden member inspectable. The reserve row now requires consistent visible cards with no redaction. Review of `3049d4d` found that the synthetic session had no connection metadata. UnitProjection failed with the other 284 tests passing. The test now supplies the session identity. Inspection also rejects a competing claim inside an invalid member list. Codex verified [all 1503 automated checks and both independent reviews](evidence/2026-12-21-p3reservefocus-native.json) on 2026-12-21 UTC. PASS – both views show the original zones, all fourteen models unchanged and A's three movement actions No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,001,716,401 bytes. The executable SHA-256 is `f565a85fab505ad9503e9203c60eb3c99ac685669171b994959a46588f683d34`. After the [dedicated game setup](../development/p3-reserve-focus.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3reservefocus\fc48fb6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3-SEL7-V1 and P3-SEL7-V2 passed](evidence/2026-12-21-p3reservefocus-visible.json) using Computer Use from 07:55:15 to 08:00:22 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `fc48fb6` at checkpoint `87ff044` with a separate Core 49.3.0 host. At 1201×721 and 3840×2088, inspecting A’s five placed Scouts highlighted their tokens. Selecting the three Deep Strike models or the single strategic reserve synchronized the lists and inspector, removed the tint and left the camera and board unchanged. Empty ground and Refresh cleared focus. A stayed at revision 80 with zero accepted actions. Both privacy curtains cleared selection. B could inspect a placed Scout at (3, 3) without A’s reserve controls. Back as A, I previewed the five Scouts and submitted their unit once. Session showed HTTP 200, command_committed, accepted and committed true, revision 83 and one accepted action. Advance, Normal Move and Remain Stationary remained unanswered. Both public views passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 32 screenshots. No owner retest is required.

## P5-HI1 — Review and decline Heroic Intervention at the end of Charge

[PR #133](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/133) merged at 2026-12-21 06:53:23 UTC as `85f15d10d37bc9f4006452d29ccadf99c7bb4e9b`. Branch `codex/p5-heroic-decline-494` starts there. Continue from [the two-target decline](../development/p4-pair-decline-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Recognize A’s Heroic Intervention reaction at the end of B’s Charge and identify its base cost. Let A review and confirm the free decline only. Preserve Overwatch and Counter-offensive. Keep paid modes unavailable here.
- [x] Check the actor, window, unbound target and proposal, catalog rule, timing and copies. Reject stale, mandatory and contradictory offers. Revoke pending confirmations during refresh and handoff.
- [x] Verify one decline, both public histories, unchanged poses, wounds and CP, A at 0 VP and B at 4 VP from a single end-of-turn Outmaneuver award, the absence of a Fights First benefit and A’s unanswered round-two Blessings offer.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Heroic Intervention game.
- [x] **P5-HI1-V1 — Inspect and cancel.** Check A’s reaction, review the free decline and cancel. Review again and refresh. Check privacy on both handoffs, B waiting and A with zero accepted actions.
- [x] **P5-HI1-V2 — Decline once.** Confirm once as A. Check one committed action, HTTP 200, both players at 2 CP, A at 0 VP, B at 4 VP, and the next Blessings offer. Pass to B and verify the waiting view. Leave Blessings unanswered. Verify both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-heroic-decline-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Paid modes and Linux remain open.

### Correction from the first live game

The live test on `65cedb4` failed after the single accepted decline. It expected unchanged VP at the next decision. Both histories showed that advancing through Fight awards B 4 VP for controlling one non-home objective under Outmaneuver. No model moved or lost wounds. Require the public award and its objective-control evidence in each view, plus B’s scoring checkpoint. The free decline itself spends no CP. Keep that game closed and rerun from a fresh setup. The original criteria are at `4febd22`.

### Windows verification

[PR #134](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/134) uses runtime `7f29650baec3bdaaab80929c3cf170ee4638e59e` on Windows x64 with UE 5.8.3. Review of `bbec122` found that Heroic could open against a stale battlefield interaction. The client now requires matching request, selection and option references, with each disagreement covered independently. Review of `e5e11be` found that an earlier objective-control record could be counted again. Verification now checks all three boundaries for distinct records in each player’s history. Codex verified [all 1502 automated checks and both independent reviews](evidence/2026-12-21-p5heroic494-native.json) on 2026-12-21 UTC. PASS - both histories confirm a free Heroic Intervention decline, unchanged models and CP, B scoring 4 VP for Outmaneuver, no Fights First, engagement or activation, and A's unanswered Blessings for both units. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,001,441,969 bytes. The executable SHA-256 is `e915433c39e7f9f64c03d90d319476cb4bd84c38bc30a85aa553b5fa5dd00e6d`. After the [dedicated game setup](../development/p5-heroic-decline-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5heroic494\7f29650\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-HI1-V1 and P5-HI1-V2 passed](evidence/2026-12-21-p5heroic494-visible.json) using Computer Use from 07:31:44 to 07:34:27 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `7f29650` at checkpoint `751af8b` with a separate Core 49.4.0 host. At revision 213 A saw Heroic Intervention in Charge, the base cost of 1 CP, a free decline and no paid control. Cancel and refresh cleared review. Both curtains hid the board. B waited and A returned at the same revision with zero accepted actions. Both had 2 CP and 0 VP. A confirmed once. Session showed HTTP 200, one accepted action and command_committed with accepted and committed both true at revision 243. Command offered A No Blessing and other round-two options. Both viewers saw three models, 2 CP each, A at 0 VP and B at 4 VP. B waited without A’s controls. No Blessings choice was submitted. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P5-SQUAD9 — Play a two-rifle Scout volley through the next phase

[PR #132](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/132) merged at 2026-12-21 06:16:00 UTC as `578559ce15e92a77fb73526fef1a461467864166`. Branch `codex/p5-normal-volley-494` starts there. Extend [Normal weapon order](../development/p5-normal-order-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Carry one two-rifle Normal Scout volley through both weapons and all intervening decisions. Keep dice explicitly. Follow Core’s issued actors, rolls, save windows, eligible defenders, wounds and removals without predicting results or choosing for a player.
- [x] Show enough information for the defender to identify the save or model decision. Keep the issuing viewer, request and option paired. Clear old controls under refresh and handoff. Preserve existing attacks and the separate Movement Overwatch route.
- [x] Verify the entire sequence with a single fresh game in Unreal automation and separately in the standalone client. Compare both public histories and the new turn, including issued decisions, damage and remaining models. Record which branches the dice actually exercised.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run verifier and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated volley automation.
- [x] **P5-SQUAD9-V1 — Choose a group.** Verify the two rifles and zero accepted actions after refresh and private handoff. Fire (1, 39) once. Check the receipt, first hit and 1 CP each.
- [x] **P5-SQUAD9-V2 — Finish the volley.** Keep the offered dice and respond to any issued defender choices through both groups. Check privacy, both histories, models, points and B’s next Movement offer. Leave it unanswered.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-normal-volley-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Paid re-rolls, mixed profiles and Linux remain separate.

### Windows verification

[PR #133](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/133) uses runtime `8aa6c93b01da3fdf03dc8566898048edb8344b7f` on Windows x64 with UE 5.8.3.

All three earlier revisions passed the Windows checks through Managed, Attach and default launch. None advanced to a live volley.

- At `30a17a8` the code review found that conflicting units or phases could expose unverified allocation buttons. The requirements review passed. The client now checks the firing model and the recipients against the board.
- At `2274701` both reviews caught a regression that hid return fire with an unrelated weapon. The dispatcher now preserves that workflow when the sequences agree.
- At `c142941` the code review identified conflicting attack IDs and a valid return-fire save that could lose its controls. The requirements review passed. The client cross-checks the sequence, attack and save reason and keeps the original actions for corroborated return fire.

Codex verified [all 1483 automated checks and both independent reviews](evidence/2026-12-21-p5normalvolley494-native.json) on 2026-12-21 UTC. Both public histories agreed. The first rifle rolled 1 and 2 to hit. The second rolled 6 and 3 to hit, 1 and 6 to wound and 5 to save. B chose one model. Both sides kept all seven dice. No model lost wounds. B reached Movement with 2 CP each and unchanged VP. The next choice remained unanswered. Two catalog probes disconnected before the first POST. There were no later server errors. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,001,201,841 bytes. The executable SHA-256 is `375f806c9bbfa157699a8b05f63c4acee6fcb641ccd1240cffa63c92e2cb487e`. After the [dedicated game setup](../development/p5-normal-volley-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5normalvolley494\8aa6c93\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD9-V1 and P5-SQUAD9-V2 passed](evidence/2026-12-21-p5normalvolley494-visible.json) using Computer Use from 06:47:13 to 06:52:28 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `8aa6c93` at checkpoint `a6a2537` with a separate Core 49.4.0 host. A saw the two Normal rifles at (1, 39) and (1, 40.8), two attacks each, with 1 CP per player. Refresh and both handoffs preserved the choices and zero accepted actions. The privacy curtain hid the board and B waited without actions. One click on (1, 39) returned HTTP 200. Session showed one accepted, committed command and A saw hit die 6. The first rifle rolled 6 and 1 to hit and 6 to wound. B kept armour die 3 and chose (1, 13.4) from five positions. The inspector showed one wound remaining there. The second rifle rolled 4 and 3 to hit and 1 and 6 to wound. B kept armour die 6 and Core allocated automatically. All nine dice were kept across eleven commands with private handoffs. B reached Movement with five surviving Scouts, the same model at 1 of 2 wounds, 2 CP and 0 VP each. Movement remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 39 screenshots. No owner retest is required.

## P5-SQUAD8 — Choose the first of five Normal Scout weapon groups

[PR #131](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/131) merged at 2026-12-21 05:54:42 UTC as `b5fa558fb9c94258d52040ba017e952f686f09ae`. Branch `codex/p5-full-order-494` starts there. Extend [Normal weapon order](../development/p5-normal-order-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Present A’s five separate Normal Scout rifle groups by physical position, attack count and separate visibility and range counts. Preserve the two to four group routes, Assault, Snap and other earlier workflows.
- [x] Follow the current request and issued order. Keep the actual weapon, bearer, target, pool and option together across permutations. Withhold ambiguous or damaged five-rifle choices without inferring a target or changing the attack rules.
- [x] In a fresh game prepare all five declarations, submit the rifle at (1, 39) once in Unreal and independently verify both public histories through the first hit offer.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated five-group test.
- [x] **P5-SQUAD8-V1 — Identify the rifles.** Check all five positions, attack, visibility and range counts. Refresh. Check privacy on both handoffs, no controls for B, all five choices for A and zero accepted actions.
- [x] **P5-SQUAD8-V2 — Fire one rifle.** Choose (1, 39) once. Check one committed action, HTTP 200, 1 CP each and A's first hit roll. Leave the next decision unanswered and check both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-full-order-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Further groups and Linux remain open.

### Windows verification

[PR #132](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/132) uses runtime `319a2c630db3e7a99c75f55a84d86538d0f4a393` on Windows x64 with UE 5.8.3. Review of `3f40053` found that distinct bearers could share a displayed position and leave two identical buttons. Both auditors requested changes. The original build passed its offline, Unit, Camera and Resources checks. The launch runner stopped on its clean-source check during the repair. This revision requires five distinct displayed positions and tests exact collisions, rounding and recovery. Codex verified [all 1466 automated checks and both independent reviews](evidence/2026-12-21-p5fullorder494-native.json) on 2026-12-21 UTC. PASS - both histories confirm five Normal rifles, one group chosen at (1, 39), hits rolled 6 and 1, 1 CP each and A's unanswered Command Re-roll on 6. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,001,034,417 bytes. The executable SHA-256 is `788e1c44412a9ce4dfa6b421ad436dfd40b5a12ab4d6657bac49dda449127ff1`. After the [dedicated game setup](../development/p5-full-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5fullorder494\319a2c6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD8-V1 and P5-SQUAD8-V2 passed](evidence/2026-12-21-p5fullorder494-visible.json) using Computer Use from 06:13:25 to 06:15:14 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `319a2c6` at checkpoint `57f6a23` with a separate Core 49.4.0 host. A saw five distinct Normal bolt rifles with two attacks each. Visible and in-range counts matched all five expected positions. Refresh and both privacy curtains worked. B waited without rifle controls and A regained all five choices with zero accepted actions. One click at (1, 39) gave HTTP 200 and one accepted, committed action. Both sides had 1 CP. A saw attack 1, hit die 1, Keep die and Command Re-roll for 1 CP. I left the offer unanswered. Core rolled 1 and 2. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P4-MV7 — Advance a vehicle on a rectangular or elliptical support

[PR #130](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/130) merged at 2026-12-21 03:08:06 UTC as `cecc0ca4405d06a777ae3eb1001e829bf774aabb`. Branch `codex/p4-vehicle-advance` starts there. Extend [ordinary Advance](../development/p4-advance.md) on default Core **49.3.0** at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep 49.4.0 opt-in.

### Implementation

- [x] Show one direct ground Advance for either a single centered rectangle or a single centered ellipse. Display Core’s settled D6 bonus, shape and dimensions, including local rotation for the ellipse. Show the destination separately from the starting pose.
- [x] Bind the board, support, actor, movement action, request, placed start and roll. Keep path review and explicit confirmation. No extra waypoints, grants, modifiers, re-rolled dice, split units or attachments. Count acceptance only on a matching game and a newer committed player revision. Preserve Normal Move and circular Advance.
- [x] Verify invalid and stale forms synthetically. Submit one path per shape in separate disposable games. Check both histories, the settled roll, new pose, unchanged opponent and B’s next unit choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the two real Advance workflows.
- [x] **P4-MV7-V1 — Rectangular vehicle.** As A check the bonus, shape and starting pose. Review and cancel a direct path, hand off privately and return. Confirm once to (21.5, 57.4) at 0°. Check HTTP 200, one committed action, both poses, B's unanswered Movement choice, 2 CP each and both histories.
- [x] **P4-MV7-V2 — Elliptical vehicle.** Repeat in a fresh game with an ellipse and endpoint (17.5, 58) at 0°. Check local rotation, unchanged roll and the same handoff and history evidence.

Codex runs both checks in separate packaged Windows x64 game windows, one at a time for up to ten minutes each, using the [build and test procedure](../development/p4-vehicle-advance.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Linux remains untested.

### Windows verification

[PR #131](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/131) uses runtime `49241b5f6b751eb01bd9db6dbb698afadd55334a` on Windows x64 with UE 5.8.3. Both independent reviews passed on `efbd9fc`. The follow-up test covers a mismatched game and an unchanged revision, verifies exact command retention on reconciliation and checks that a repeated success counts once. The earlier unbound ellipse test now states why the Advance is refused.

Both reviews also passed on `8bfef43`. In the first real game Unreal confirmed the rectangular Advance, but the history check failed. A separate game confirmed that the verifier had omitted Core’s entry into B’s Movement phase. The corrected verifier requires exactly one matching entry before the unit choice, with new regression tests on both shapes and both player views.

Codex verified [all 1456 automated checks and both independent reviews](evidence/2026-12-21-p4vehicleadv-native.json) on 2026-12-21 UTC. On Core 49.3.0 one rectangular and one elliptical vehicle each submitted a single Advance in separate games. In both, the two player histories agreed on the roll, pose and unchanged opponent through B’s unanswered Movement choice. The rectangle host logged two closed catalog connections and the ellipse host logged one, all before the first POST. All game requests returned HTTP 200 or 201. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,983,217 bytes. The executable SHA-256 is `258b92c25928b92c092bbc852df9e3e04237bd6f0a34fd4f21d4650d3da9fa6f`. After the [dedicated game setup](../development/p4-vehicle-advance.md#dedicated-game) for the chosen shape, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4vehicleadv\49241b5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-MV7-V1 and P4-MV7-V2 passed](evidence/2026-12-21-p4vehicleadv-visible.json) using Computer Use in two separate runs from 05:46:57 to 05:53:51 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `49241b5` at checkpoint `8e7e6a6` with separate Core 49.3.0 hosts. V1 showed the 7.5 × 5 inch rectangle at (10, 57.4), facing 0°. Refresh retained the +3 inch bonus. The straight path preview cleared on cancel. The handoff hid A’s view. B could only wait. A returned with no draft and zero accepted actions. One confirmation returned HTTP 200 with one committed acceptance. The inspector showed (21.5, 57.4) at 0° for A and (40, 57.4) at 180° for B. Both players had 2 CP. B's first Movement choice stayed unanswered. V2 showed the 4.724 × 3.622 inch ellipse at (11.5, 58) with 0° facing and local rotation. The +2 inch bonus held through refresh, straight preview, cancellation and private handoffs. B had no editor. A returned with zero accepted actions and a clear draft. One confirmation returned HTTP 200 with one committed acceptance. Inspection showed A at (17.5, 58) facing 0° with 0° local rotation and B at (40, 57.4) facing 180°. B’s first Movement choice remained open with 2 CP each. Both histories passed in each game. Both launches closed normally. The hosts survived the clients and stopped normally. The linked evidence indexes the private reports and 65 screenshots. No owner retest is required.

## P4-CH4 — Decline an optional Charge Move with two reachable enemies

[PR #129](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/129) merged at 2026-12-20 22:31:49 UTC as `cb83e9e58ff51019891a0957099a86dbc8db285c`. Branch `codex/p4-pair-decline-494` starts there. Extend [the two-target path editor](../development/p4-charge-pair-494.md) with [the separate decline review](../development/p4-charge-decline-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Corrected continuation

The initial dedicated test at `7ec1f7d` and a fresh diagnostic game both **failed** the expected jump to round-two Blessings. In the diagnostic, both histories showed one recorded decision, a declined Charge Move and an end-of-Charge reaction for A. Unlike the earlier two-vehicle game, A has a nearby character. Core offers Heroic Intervention before Charge can end. Stop there without spending CP or answering it. Check the decline record for the absence of a movement or Fights First grant. Inspecting the later Fight registry and reaching Blessings require resolving the separate reaction and remain open. No command was retried.

### Implementation

- [x] When the existing ground vehicle path editor has two reachable enemies and no required target, let either acting player review staying in place after committing one or both. Keep path editing and the original single-target decline available. Distinguish cancelling a review from submitting a decline.
- [x] Bind review to the current game, viewer, selection, roll, proposal and board. Reject mandatory targets, stale or contradictory evidence and conflicting drafts. Use Core’s empty decline payload with no movement witness.
- [x] Verify one confirmed decline after committing both. Check both public histories, unchanged poses and points, no movement or Fights First effect in the decline and A’s unanswered Heroic Intervention offer.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated two-target decline test on Core 49.4.0.
- [x] **P4-CH4-V1 — Inspect and cancel.** Open B’s prepared game. Check both targets and the limit. Review decline, cancel and refresh. Pass to A and back. Verify the draft cleared with zero accepted actions.
- [x] **P4-CH4-V2 — Decline once.** Review again and confirm once. Check HTTP 200, one committed action, the unmoved charger and 2 CP each. B waits in Charge. Pass to A and check the unsupported stratagem target proposal. Leave Heroic Intervention unanswered. Verify both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p4-pair-decline-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Mandatory moves, flight, larger squads and Linux remain open.


### Windows verification

[PR #130](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/130) uses runtime `da33de494b07ba2e68edd73842c948cdb4651f37` on Windows x64 with UE 5.8.3. Review of `7ec1f7d` passed both source audits. The two failed continuation checks above led to the revised criteria at `199887c` and updated tests. Codex verified [all 1444 automated checks and both independent reviews](evidence/2026-12-21-p4pairdecline494-native.json) on 2026-12-21 UTC. PASS - both histories confirm one decline, unchanged models, wounds, CP and VP, no Fights First grant on the decline and A's unanswered Heroic Intervention choice. A supplemental offline replay accepted different viewer aliases and rejected inconsistent catalog names. It is separate from the automated total. No C4701 in this build log. Linux remains untested.

### Packaged run blocked before session entry

On 2026-12-21 UTC, Codex started the package from `da33de4` at checkpoint `9ff224c` on Windows x64 with opt-in Core 49.4.0. A Windows Security request for public-network access covered the game. The [ten-minute run ended at the time limit](evidence/2026-12-21-p4pairdecline494-blocked.json). The supervisor closed the game and stopped the local host. No UI decision was submitted. The executable and all four configuration files were unchanged. V1 was blocked and V2 was not run on that attempt.

- [x] **P4-CH4-Windows — Desktop owner, only if prompted.** At the verified launch below, check that the prompt names WarhammerClient and choose **Cancel**. The test connects to Core on `127.0.0.1` and needs no public-network permission. Confirm that Session setup is unobstructed. Record the UTC time and result here. A prompt that clears on its own also permits the test to proceed. This blocks V1 and V2 only while the prompt covers the game. The owner dismissed the Windows prompt. Codex verified an unobstructed game at 2026-12-21T03:05:03.994Z and both checks then passed.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,744,625 bytes. The executable SHA-256 is `be4fc8da5ac6a9b56e4776d52e55a4ae960cfd5f806d32aeb236e6788a00f6a7`. After the [dedicated game setup](../development/p4-pair-decline-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4pairdecline494\da33de4\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-CH4-V1 and P4-CH4-V2 passed](evidence/2026-12-21-p4pairdecline494-visible.json) using Computer Use from 03:04:54 to 03:07:01 UTC on 2026-12-21. Codex launched the Windows x64 copy built from `da33de4` at checkpoint `f2ee2ea` with a separate Core 49.4.0 host. B’s Charge Move displayed both targets and the rolled 8-inch limit (4 + 4). The review explained that B would stay in place without Fights First from the charge. Cancel, Refresh and a private handoff to A and back each cleared confirmation. A waited and B returned at revision 208 with zero actions accepted. One confirmation brought B to revision 212 with one accepted action, HTTP 200 and a committed receipt. The roster inspector showed B’s Lord at (29.500, 57.460), facing 180°, with all 24 wounds. Both players retained 2 CP and 0 VP. B waited in Charge. After handoff A saw the unsupported `submit_stratagem_target_proposal` notice. The test left Heroic Intervention open. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 24 screenshots. No owner retest is required.

## P5-SQUAD7 — Declare Normal fire with all five Scout rifles eligible

[PR #128](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/128) merged at 2026-12-20 22:07:51 UTC as `d72163fd3fca893d8ff905ad6110a529edaf2fd1`. Branch `codex/p5-full-squad-494` starts there. Extend [Normal shooting](../development/p5-solo-scout-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Let A declare Normal shooting when all five Scout rifles are eligible. Keep all five physical copies visible and individually selectable. Preserve one to four eligible rifles, Assault, Snap and other shooting paths.
- [x] Offer every nonempty subset and explicit Hold Fire for all five rifles. Honor Core’s order, current request, viewer, model, weapon, profile, target and line of sight. Reject stale, malformed and contradictory offers. No inferred firing choice.
- [x] Verify all 31 nonempty subsets and Hold fire synthetically. In a fresh game with five available rifles, review and submit two of them once. Verify both histories, the individual weapons and the unanswered group choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Normal declaration test on Core 49.4.0.
- [x] **P5-SQUAD7-V1 — Inspect and revise.** Open A's prepared game. Check all five eligible rifles. Select all five, review and cancel. Toggle and refresh. Pass to B and back. Review holding fire, cancel and check zero accepted actions.
- [x] **P5-SQUAD7-V2 — Confirm two rifles.** Select the indicated rifles in reverse order. Review, cancel and review again. Confirm once. Check one committed action, HTTP 200, 1 CP each, both groups and the two histories. Leave the group choice open.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-full-squad-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Five-group detail, other reasons and Linux remain open.


### Windows verification

[PR #129](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/129) uses runtime `c1c19a5c7a8a1c90c2f6fa0a632edc3d2e194acb` on Windows x64 with UE 5.8.3. Codex verified [all 1436 automated checks and both independent reviews](evidence/2026-12-20-p5fullsquad494-native.json) on 2026-12-20 UTC. PASS - both players' histories confirm one Normal declaration with the selected two rifles, unchanged points and models, and A's unanswered weapon groups. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,567,985 bytes. The executable SHA-256 is `f263f45cd2c9bd651bfcc84cd1e938d3a0717caf5f416c62a8b89e621d8802ec`. After the [dedicated game setup](../development/p5-full-squad-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5fullsquad494\c1c19a5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD7-V1 and P5-SQUAD7-V2 passed](evidence/2026-12-20-p5fullsquad494-visible.json) using Computer Use in two separate runs from 22:18:57 to 22:31:02 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `c1c19a5` at checkpoint `87b8370` with separate Core 49.4.0 hosts. In the first game clicks focused buttons without activating them, so I used Space to activate them. The cause is unresolved. Direct clicks worked throughout a fresh game with the same executable. In both games A reviewed five distinct rifle positions and copies, cancelled, toggled a rifle off and on and refreshed to zero selected. Both privacy curtains worked. B waited and A returned with zero selected. Cancelling Hold fire left zero accepted. In each game A chose (1, 40.8) then (1, 39). The review preserved Core’s order and distinct copies. Cancel preserved both selections. One confirmation per game produced HTTP 200, accepted and committed true, one accepted action, 1 CP each and two unanswered groups at revision 128. Both histories passed in each game. Both launches closed normally. The hosts survived the clients and stopped normally. The linked evidence indexes the private reports and 118 screenshots. No owner retest is required.

## P5-SQUAD6 — Choose whether to fire the only eligible Scout rifle

[PR #127](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/127) merged at 2026-12-20 21:48:49 UTC as `cae08ebac7434475cf8367172a004dec4f781940`. Branch `codex/p5-solo-scout-494` starts there. Extend [Normal Scout declarations](../development/p5-short-squad-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Let A decide whether to fire when just one of five Scout rifles is eligible. Show its position, the four out-of-range bearers and an explicit Hold fire alternative. Start with no selection. Preserve other single-model workflows, multi-rifle declarations, Snap and Assault.
- [x] Require an explicit selection, review and confirmation. Use the current viewer, request, physical bearer, rifle, target and visibility evidence. Reject implicit fire, invalid or stale selections, conflicting choices and offers with no eligible rifle.
- [x] Verify the automatic target and weapon group, both hit dice and A’s opening Command Re-roll on the first attack through both public histories in a fresh game. Send no re-roll decision.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated one-rifle test on Core 49.4.0.
- [x] **P5-SQUAD6-V1 — Inspect and revise.** Open A’s game. Check one unselected rifle and four exclusions. Toggle, refresh and pass to B and back. Review Hold fire, cancel and check zero accepted actions.
- [x] **P5-SQUAD6-V2 — Confirm one rifle.** Select the sole eligible bearer. Review, cancel and review again. Confirm once. Check HTTP 200, one committed action, 1 CP each and A’s first hit re-roll offer. Verify both histories. Leave that offer unanswered.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-solo-scout-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. All five eligible, mixed weapons, other exclusions and Linux remain open.


### Windows verification

[PR #128](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/128) uses runtime `cb14ef1472304bf836541cca0ce677ec537bd95c` on Windows x64 with UE 5.8.3. Review of `b5d628f` passed in both roles, but the Editor and Game links failed with LNK2019. The shared Scout helper no longer matched the four-argument declaration in the receipt tests. The repair restores that entry point and checks a lone rifle in the final inventory slot. Review of `5be74ea` found the same stale review that failed the last-slot check in Unreal. The corrected test cancels the old Hold fire review first. The verifier also compares the public weapon rules across viewers. Codex verified [all 1425 automated checks and both independent reviews](evidence/2026-12-20-p5soloscout494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one rifle at (1, 40.8), automatic target and weapon group, hit dice 4 and 3, 1 CP each and A's unanswered Command Re-roll on 4. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,538,289 bytes. The executable SHA-256 is `1c41a509e7014fc6232c73e1f9350e78037885d88024928c5b97213fe4a3a58d`. After the [dedicated game setup](../development/p5-solo-scout-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5soloscout494\cb14ef1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD6-V1 and P5-SQUAD6-V2 passed](evidence/2026-12-20-p5soloscout494-visible.json) using Computer Use from 22:04:51 to 22:06:59 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `cb14ef1` at checkpoint `92e45b5` with a separate Core 49.4.0 host. At revision 122 A saw rifle 1 at (1, 40.8) unchecked, four out of range at Y 42.6 and 44.4, and a disabled Review selected (0). A toggled on, off and on. Refresh cleared the choice. Both handoffs hid the board, B waited and A returned with the rifle unchecked. The Hold fire review said no weapons would fire. Cancel left zero accepted actions. Both reviews showed the same Normal rifle and opposing Scout squad. Cancel preserved the selection. One confirmation returned HTTP 200 and one accepted, committed action at revision 133. The HUD showed attack 1 with a 4, Keep die and Command Re-roll (1 CP). Both players retained 1 CP. The two public histories recorded separate hit dice of 4 and 4, with the first 4 still awaiting a decision as displayed. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 26 screenshots. No owner retest is required.

## P5-SQUAD5 — Declare Normal fire when two or three Scout rifles are eligible

[PR #126](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/126) merged at 2026-12-20 21:33:34 UTC as `b8a2a6021ae93c1e2ebdfdfdce8329057efe3fd5`. Branch `codex/p5-short-squad-494` starts there. Extend [Normal shooting](../development/p5-normal-squad-494.md) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Let A declare Normal shooting when two or three of five Scout rifles are eligible. Keep all physical copies visible and distinguish out-of-range bearers. Preserve four eligible rifles, Assault, Snap and other shooting paths.
- [x] Offer every nonempty subset and explicit Hold Fire for the new counts. Honor Core’s order, current request, viewer, model, weapon, profile, target and line of sight. Reject stale, malformed and contradictory offers. No inferred firing choice.
- [x] Verify the new counts synthetically. In a fresh game with three available rifles, review and submit two of them once. Verify both histories, the individual weapons and the unanswered group choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, both Windows builds, Unit and Camera, Resources, Managed, Attach, default and the dedicated Normal declaration test on Core 49.4.0.
- [x] **P5-SQUAD5-V1 — Inspect and revise.** Open A's prepared game. Check three eligible and two out-of-range rifles. Toggle and refresh. Pass to B and back. Review holding fire, cancel and check zero accepted actions.
- [x] **P5-SQUAD5-V2 — Confirm two rifles.** Select the indicated rifles in reverse order. Review, cancel and review again. Confirm once. Check one committed action, HTTP 200, 1 CP each, both groups and the two histories. Leave the group choice open.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-short-squad-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core, observations and private capture index. No owner retest is required. Single, all five, other reasons and Linux remain open.


### Windows verification

[PR #127](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/127) uses runtime `51aa65a9b249d25b7fc5cd2d4311de8bfe2f693e` on Windows x64 with UE 5.8.3. Codex verified [all 1412 automated checks and both independent reviews](evidence/2026-12-20-p5shortsquad494-native.json) on 2026-12-20 UTC. PASS - both players' histories confirm one Normal declaration with the selected two rifles, unchanged points and models, and A's unanswered weapon groups. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,426,161 bytes. The executable SHA-256 is `7a2549a009f2c7af19b378ba88aaa802ea260f822ba37bece229c4ef2c1c5d73`. After the [dedicated game setup](../development/p5-short-squad-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5shortsquad494\51aa65a\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD5-V1 and P5-SQUAD5-V2 passed](evidence/2026-12-20-p5shortsquad494-visible.json) using Computer Use from 21:45:27 to 21:48:02 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `51aa65a` at checkpoint `43450b1` with a separate Core 49.4.0 host. At 1201 × 721, A had three selectable rifles and two out of range at Y 42.6. Toggling the fourth copy changed the selected count. Refresh cleared it. The privacy curtains hid both handoffs, B waited and A returned with no selection. Cancelling Hold fire left zero accepted at revision 122. A selected (1, 40.8) then (1, 39). The review showed both distinct physical copies in inventory order and cancel kept the pair. One confirmation after a second review produced HTTP 200 and one committed acceptance at revision 128. Both players kept 1 CP and 0 VP. The two pending groups each showed two attacks and five visible targets, with four and two in range respectively in inventory order. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 28 screenshots. No owner retest is required.

## P3-SEL6 — Cycle through overlapping models with repeated clicks

[PR #125](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/125) merged at 2026-12-20 21:20:03 UTC as `b95e3f7978191d4a321ab74075a84df59be8f532`. Branch `codex/p3-overlap-selection` starts there. Close the overlap part of [P3](#p3--complete-battlefield-presentation-picking-and-selection). Follow the repeated-click behavior of Arcade in `../Warhammer_40k_UI_arcade/src/warhammer40k_arcade_ui/state/selection.py`. Use the default Core **49.3.0** at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` for the screen check.

### Implementation

- [x] Keep nearest-hit picking on the first click and on hover. Identify overlapping tokens under the pointer and show the count and how to cycle. A hover alone cannot change the selected model.
- [x] On another primary click over the same ordered model IDs, advance through all hits and wrap to the first. Use ray entry and case-sensitive ID order. Preserve the inspector, UI and active ground targeting.
- [x] Clear the cycle when the clicked group, selection route, viewer, session or projection changes. Keep selection local. No gameplay command may be sent.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline, launcher, Windows builds, Unit and Camera including overlap and reset tests, Resources, Managed, Attach and default profile tests.
- [x] **P3-SEL6-V1 — Inspect an overlap.** Open the prepared deployment as A. Zoom toward B’s models. Hover over two overlapping tokens and verify the hint. Click three times and record the first, second and first again by ID or position. Check that hovering alone preserves selection.
- [x] **P3-SEL6-V2 — Reset selection.** Click empty ground and return to the overlap. Confirm the first model is selected again. Refresh and verify zero accepted actions. Close and verify that both players’ revisions and projection hashes are unchanged.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p3-overlap-selection.md). Both block merge. Record UTC, tester, exact source and executable hashes, Core, observations and private capture index. No owner retest is required. Physical groups and Linux remain open.


### Windows verification

[PR #126](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/126) uses runtime `e9b3ad56df2f17522d98663b3f80f68c9c2f8c40` on Windows x64 with UE 5.8.3. Codex verified [all 1400 automated checks and both independent reviews](evidence/2026-12-20-p3overlap-native.json) on 2026-12-20 UTC. The two synthetic overlap tests exercise cycling, nearest hover, selection order and resets. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,374,449 bytes. The executable SHA-256 is `82b9d3788246b65f1eb1b6b72eb861ee9e548fe1b25db22bff78dccd63f6e55c`. After the [dedicated game setup](../development/p3-overlap-selection.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3overlap\e9b3ad5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3-SEL6-V1 and P3-SEL6-V2 passed](evidence/2026-12-20-p3overlap-visible.json) using Computer Use from 21:28:38 to 21:32:48 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e9b3ad5` at checkpoint `9283a48` with a separate Core 49.3.0 host. After three zoom steps the overlap at window pixel (1456, 221) showed “2 models here. Click again to cycle.” The inspector cycled from B’s Scout 005 at (4.8, 4.8) to 004 at (4.8, 3) and back to 005. Hovering over 003 at (3, 6.6) after the first click left 005 selected. An empty-board click cleared selection. The next click selected 005 again. Refresh cleared it with five placed, nine unplaced, revision 26, zero accepted and HTTP 200. Both viewer revisions and projection hashes remained unchanged. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 22 screenshots. No owner retest is required.

## P5-FI15 — Choose either Terror of Khorne target and show the Battle-shock result

[PR #124](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/124) merged at 2026-12-20 20:55:46 UTC as `379be0f520ca7e60d8c1cd457ac4d635aa56548c`. Branch `codex/p5-fight-pair-494` starts there. Continue [P5-CH7](#p5-ch7--distinguish-two-crushing-impact-targets-and-decline-for-free) on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Show B’s optional Terror of Khorne at the start of Fight with two enemies, the charging source, the −1 Battle-shock modifier and the choice to skip. Bind each issued option to its enemy even if the buttons are reordered. Preserve the single-target and unrelated routes.
- [x] Check the authenticated player, active turn, request, game, revision, both target mappings and the nested effects. Block contradictory pairs. Require a committed visible advance and preserve the exact original command if uncertain.
- [x] Read the chosen enemy, dice, modifier, final total, Leadership and result from the matching public history. Keep absent or contradictory history explicit. Check both targets and decline synthetically. In a fresh game choose A’s Lord once as B. Leave A’s reciprocal ability unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run the offline and launcher suites, both Windows builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and dedicated two-target Fight checks with both public histories.
- [x] **P5-FI15-V1 — Inspect both enemies.** Open as A and check that A waits. Pass through the privacy curtain to B. Check the source, ability, both enemy IDs, modifier and skip. Refresh and confirm zero submissions.
- [x] **P5-FI15-V2 — Check Battle-shock.** Choose A’s Lord of Skulls once. Check HTTP 200, a committed receipt, both dice and the result for the selected unit. Compare with the public history. Confirm A’s next choice and unchanged points. Close without submitting another command.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-fight-pair-494.md). Both block merge. Record UTC, tester, exact source and executable hashes, Core, observations and private capture index. No owner retest is required. Linux remains untested.


### Windows verification

[PR #125](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/125) uses runtime `737c4cf44d7450f04f41879515273e502a6e07f5` on Windows x64 with UE 5.8.3. Review of `8a749c1` found that a squad could lose its choices and stripped payloads could enable generic buttons. Both are now guarded by the issued IDs and current rules-unit membership. The first native run passed 270 of 271 tests. TargetPairReceipts494 reused the live request ID as its stale control. It now chooses a different ID. Added controls for missing history and a contradictory game envelope. Review of `1da63bf` passed both roles and the 271 native tests. The Code reviewer identified a way that reversing the mappings could hide a result. Each target now retains the common window ID, with a reversed-order regression. The missing-range test supplies a synthetic callback. Codex verified [all 1399 automated checks and both independent reviews](evidence/2026-12-20-p5fightpair494-native.json) on 2026-12-20 UTC. PASS - both histories confirm B selected A's Lord of Skulls once. Unchanged models, wounds, objectives, CP and VP. A's Terror of Khorne remains unanswered. Battle-shock {"dice": [4, 2], "leadership": 6, "modifier": -1, "passed": false, "total": 5} No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 1,000,266,417 bytes. The executable SHA-256 is `90dfa647b5ef9b0f8a9b97b20541bccaa605ac45aa635039167ed3e952574ee7`. After the [dedicated game setup](../development/p5-fight-pair-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5fightpair494\737c4cf\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-FI15-V1 and P5-FI15-V2 passed](evidence/2026-12-20-p5fightpair494-visible.json) using Computer Use from 21:17:25 to 21:19:13 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `737c4cf` at checkpoint `16f84ac` with a separate Core 49.4.0 host. At 1201×721 A waited. After the privacy curtain B saw Terror of Khorne from B’s Lord of Skulls, the −1 modifier, distinct Khârn and enemy Lord buttons and the option to skip. Refresh kept B at revision 222 and zero accepted actions. Selecting A’s Lord once showed HTTP 200, one accepted and committed action, revision 231 and a failed Battle-shock test for that Lord. The display and both histories agreed on 3 + 1 − 1 = 3 against Leadership 6. Each player retained 2 CP and 0 VP. A saw only the reciprocal offer after handoff. It remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-CH7 — Distinguish two Crushing Impact targets and decline for free

[PR #123](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/123) merged at 2026-12-20 20:27:36 UTC as `ffe6b7572049c38ffd81305c57f04d6314678bbd`. Branch `codex/p5-impact-pair-494` starts there. Continue [P4-CH3](#p4-ch3--move-one-charging-vehicle-toward-two-targets) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Distinguish two identically named Crushing Impact choices after one vehicle completes a Charge Move. Show the friendly unit, model, each enemy, the base cost of 1 CP and a free decline. Map by issued IDs, including reordered choices. Preserve the single-target and unrelated stratagem routes.
- [x] Bind the current game, request, active viewer, revision, trigger, source, model, targets, option copies and decline. Keep contradictory supported offers unavailable. Require an accepted command to commit in the same game and advance the visible revision. Retain the original command when uncertain.
- [x] Check both paid choices synthetically. In a disposable game B declines once. Verify both public histories, models, health and points. Confirm the transition to Fight. Leave the next decision unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and the dedicated Crushing Impact decline on 49.4.0.
- [x] **P5-CH7-V1 — Inspect the two choices.** Open as A, verify that A waits and pass to B through the privacy curtain. Check the charging vehicle and model, both target IDs, the 1 CP choices and free decline. Refresh and check zero submissions.
- [x] **P5-CH7-V2 — Decline for free.** Decline once. Check one committed HTTP 200 action, unchanged CP and VP, the transition to Fight and no leftover Crushing Impact controls. Leave the next decision unanswered, close and compare both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-impact-pair-494.md). Both block merge. Record UTC, tester, exact source and executable hashes, Core, observations and private capture index. No owner retest is required. Linux remains untested.


### Windows verification

[PR #124](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/124) uses runtime `805967e66494a4d98ceacc154cff4c4d6d194e9d` on Windows x64 with UE 5.8.3. Review of `4b47297` found that omitting the decline in both lists could expose two identical paid buttons. The repaired client blocks this, including a missing candidate list. The receipt tests rotate all three rows and verify each original ID. Review of `aeba1b7` identified contradictory health data. The final controls require positive visible wounds on the source and at least one model in each target. They exercise injured survivors and uncommitted receipts. Codex verified [all 1385 automated checks and both independent reviews](evidence/2026-12-20-p5impactpair494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one free Crushing Impact decline by B, unchanged models, wounds, objectives, CP and VP, and B's unanswered Terror of Khorne against either enemy or decline. The reviewers also suggested a separate regression for two different friendly sources. That route keeps its generic controls and is outside this one-model test. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,967,921 bytes. The executable SHA-256 is `6a05595df0fc010e8c3a874e3d2d4796ef7f31133f5b3cb233c44f9785267479`. After the [dedicated game setup](../development/p5-impact-pair-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5impactpair494\805967e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-CH7-V1 and P5-CH7-V2 passed](evidence/2026-12-20-p5impactpair494-visible.json) using Computer Use from 20:51:04 to 20:54:52 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `805967e` at checkpoint `815a42d` with a separate Core 49.4.0 host. A saw the waiting view. After the privacy handoff B saw the charging Lord and its model, Khârn and the opposing Lord as Enemy 1 and 2 with distinct 1 CP actions, plus a free decline at 1200×720. Refresh kept revision 212 and zero accepted actions. One free decline advanced to Fight at revision 222 with one accepted action, HTTP 200 and accepted=true, committed=true. Both players still had 2 CP and 0 VP. B saw both generic target choices and the skip. No Fight action was sent. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 12 screenshots. No owner retest is required.

## P4-CH3 — Move one charging vehicle toward two targets

[PR #122](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/122) merged at 2026-12-20 20:06:44 UTC as `48c94112863366d976314e6dd239840555b1a5fd`. Branch `codex/p4-charge-pair-494` starts there. Continue [P5-CH6](#p5-ch6--choose-one-or-both-of-two-reachable-charge-targets) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Let one ground vehicle edit a Charge Move after committing one or both of two enemies. Bind each selected ID and both reachable IDs, distances, roll, budget, player, selection, board and proposal copies. Preserve single-enemy behavior. Leave mandatory commitments, flight and larger sets unsupported.
- [x] Show all committed targets and move limit in the editor and review. Preserve the original target order in one path submission. Confirm explicitly. Cancel, stale drafts and handoff must never submit. Retain the exact command on uncertain outcomes. Require a committed same-game advance.
- [x] Check both public histories for one vehicle moving toward both chosen enemies, with unchanged CP, VP and wounds. Verify the resulting engagement and stop at the next unanswered stratagem request. Cover an individual target from this set synthetically.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and the dedicated two-target Charge Move on 49.4.0.
- [x] **P4-CH3-V1 — Review both targets.** Open as A, check that A waits, then pass to B. Verify both targets and the rolled limit. Enter the endpoint and review. Inspect the preview, cancel and check zero accepted actions.
- [x] **P4-CH3-V2 — Confirm the move.** Review the same path again and confirm once. Check one committed HTTP 200 action, the vehicle’s new position, unchanged points and the next stratagem window. Leave it unanswered. Close and compare both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p4-charge-pair-494.md). Both block merge. Record UTC, tester, source and executable hashes, Core identity, observations and private screenshots. No owner retest is required. Linux remains untested.


### Windows verification

[PR #123](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/123) uses runtime `2b63197c929d2b0cb5cfb3d2468ccc473aa012e4` on Windows x64 with UE 5.8.3. Codex verified [all 1372 automated checks and both independent reviews](evidence/2026-12-20-p4chargepair494-native.json) on 2026-12-20 UTC. The dedicated game rolled 11 (5 + 6). B moved 3.25 inches. A's Khârn the Betrayer is 0.91 in away and A's Khorne Lord of Skulls is 0.50 in away. A has 2 CP and 0 VP. B has 2 CP and 0 VP. B gained Fights First until end of turn. B's two 1 CP Crushing Impact choices and decline remain unanswered. Two early catalog reads closed during server startup. Both histories and the subsequent server health check passed. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,688,881 bytes. The executable SHA-256 is `7a4d26afcbb0fe2f0a445f2c1aab05ef108d8ff14db81b40228bf04010fb7f8a`. After the [dedicated game setup](../development/p4-charge-pair-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4chargepair494\2b63197\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-CH3-V1 and P4-CH3-V2 passed](evidence/2026-12-20-p4chargepair494-visible.json) using Computer Use from 20:21:59 to 20:26:45 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `2b63197` at checkpoint `210dad7` with a separate Core 49.4.0 host. A had no move controls. After the privacy handoff B saw both targets and the prepared 8.00 in limit. The pink destination at (26.25, 57.46) and 180 degrees cleared on cancel. Refresh retained (29.50, 57.46), both targets and zero accepted actions. B reviewed again and confirmed once. Session showed HTTP 200, one accepted action and a committed receipt. The inspector placed B’s Lord at (26.250, 57.460, 0). Each player retained 2 CP and 0 VP. The two identically labelled Crushing Impact buttons and decline stayed unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 28 screenshots. No owner retest is required.

## P5-CH6 — Choose one or both of two reachable Charge targets

[PR #121](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/121) merged at 2026-12-20 19:35:40 UTC as `93cf8f87476ec0b2b63c4decbe546a5222b2fe79`. Branch `codex/p5-charge-pair-494` starts there. Extend [P5-CH3](#p5-ch3--select-a-charge-target) for Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default.

### Implementation

- [x] Show the charging unit, settled roll, movement limit and both enemy IDs with their issued distances. Identify each single target, both together and the choice to decline. Bind by issued option ID even if rows change order. Keep one-target and constrained or larger lists working as before.
- [x] Check the two-target context, roll, membership, labels, choices and decline across the public copies. Prevent submission on contradictory supported offers. Bind to the authenticated actor, game, revision and request. Require a committed same-game advance and keep the original command for uncertain outcomes.
- [x] In a fresh disposable game B selects both targets once. Verify both public histories and the matching move request, unchanged units, VP and CP. Do not choose a path or submit the move. Multi-target path editing remains separate.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and the dedicated target selection on 49.4.0.
- [x] **P5-CH6-V1 — Inspect the choices.** Open as A and verify no target controls. Pass to B and check the charging unit, roll, movement limit, both distances, two individual choices, both targets and decline against preparation. Refresh and verify no submission.
- [x] **P5-CH6-V2 — Select both.** Choose both targets once. Check a single committed HTTP 200 action, unchanged points and no leftover target buttons. Check that the move stays unanswered and multi-target movement is unavailable. Close and verify the two targets in both histories.

Codex runs both checks in one packaged Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-charge-pair-494.md). Both block merge. Record the UTC date, tester, exact source, Core and package identities, outcomes and private capture index. No owner retest is required. Linux remains untested.


### Windows verification

[PR #122](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/122) uses runtime `4b0e8c5359e258431058b6c8d434192f5cd37b6e` on Windows x64 with UE 5.8.3. Both reviewers identified a truncated list that could bypass validation in `12899b6`. Codex added checks for conflicting lists and regression cases for mandatory choices, then fixed three more findings in `0c4f0ad` covering the roll bound, historical target lists and casualties alongside surviving models. The final version also checks the selected option by ID if buttons are reordered. Review of `2afb269` found invalid modifier records could leave controls enabled. The client now checks the records and applied IDs while Core resolves their effects. Changed budgets or reachability on reissued pairs remain outside this proof. Codex verified [all 1361 automated checks and both independent reviews](evidence/2026-12-20-p5chargepair494-native.json) on 2026-12-20 UTC. PASS - both views confirm one target pair, unchanged models and points, and an unanswered Charge Move. The dedicated game rolled 1 and 4. Both 3.96 and 3.75 inch gaps fit the 5 inch limit. Both players retained 2 CP and 0 VP. Two early rules catalog GET connections closed while the server was writing responses. The subsequent live command and both history checks completed. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,465,137 bytes. The executable SHA-256 is `bcfd52bc3c12d5d66f326dd340fcdf47cc8456942029f250a07773934aed0aeb`. After the [dedicated game setup](../development/p5-charge-pair-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5chargepair494\4b0e8c5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-CH6-V1 and P5-CH6-V2 passed](evidence/2026-12-20-p5chargepair494-visible.json) using Computer Use from 20:04:05 to 20:05:51 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `4b0e8c5` at checkpoint `49c718e` with a separate Core 49.4.0 host. A waited with three placed models and no target controls. After the privacy curtain B saw the Lord of Skulls charging, a roll of 8 (3 + 5) with an 8.00 inch limit, Khârn at 3.96 inches and A’s Lord at 3.75 inches. Scrolling exposed both individual choices, Both targets and Decline Charge Move. Refresh kept the same four choices at B’s revision 204 with zero accepted actions. One click on Both targets cleared the buttons while syncing. At revision 208, Session showed one HTTP 200 acceptance with command_committed, accepted=true and committed=true. Each player retained 2 CP and 0 VP. Action showed the unsupported movement offer without target buttons. No move was submitted. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-SQUAD4 — Keep the second Scout hit and identify the next die

[PR #120](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/120) merged at 2026-12-20 19:21:35 UTC as `aad028fbebf7751e9dc85a2e14963760d659c19d`. Branch `codex/p5-second-hit-494` starts there. Continue [P5-SQUAD3](#p5-squad3--keep-the-first-normal-scout-hit-die) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. A’s Scout at (1,39) fired two shots and kept the first hit die. Core now asks about the second. Keep 49.3.0 as default.

### Implementation

- [x] Show a Scout wound die with its original attack number, face, free Keep die and issued re-roll cost. Distinguish it from the hit die even on identical faces. Check the rifle, context, original die and both offered actions. Keep unrelated rolls, Snap and Fight intact.
- [x] Bind the selection to the current player, game, request and revision. Require a committed same-game advance. Preserve rejection and uncertain-command reconciliation. Never manufacture a new roll or submit the following choice.
- [x] Decline once on attack two. Check both histories for the second original hit step, any critical hit and the next offer. After a success, check the wound rolls in attack order. If both shots miss, verify Core’s automatic switch to the remaining rifle and both new hit dice. Require unchanged models, VP and 1 CP each. Cover both paths synthetically and record which occurred live.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live second-die decline on 49.4.0.
- [x] **P5-SQUAD4-V1 — Inspect attack two.** Open as A. Match the prepared second hit, both choices and cost. Refresh and pass to B and back. Verify B waits and no choice is submitted.
- [x] **P5-SQUAD4-V2 — Keep the second die.** Select Keep die once. Check one committed HTTP 200 action, 1 CP each and the next wound or hit offer. Leave it unanswered. Close and compare the roll type, attack and face with both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-second-hit-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.


### Windows verification

[PR #121](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/121) uses runtime `606727b1bcaf0e5ef7a16ee75f40d4f3e0986df1` on Windows x64 with UE 5.8.3. Codex verified [all 1347 automated checks and both independent reviews](evidence/2026-12-20-p5secondhit494-native.json) on 2026-12-20 UTC. PASS - both histories confirm 1 (miss) and 3 (hit), 1 CP each. A left the chosen rifle's attack 2 wound die 3 unanswered. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,146,673 bytes. The executable SHA-256 is `fd525bb8f1e34f1456eefe082403572af9b8e230923166c3b6e3d39aedfbef8a`. After the [dedicated game setup](../development/p5-second-hit-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5secondhit494\606727b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD4-V1 and P5-SQUAD4-V2 passed](evidence/2026-12-20-p5secondhit494-visible.json) using Computer Use from 19:33:28 to 19:34:45 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `606727b` at checkpoint `e3bda65` with a separate Core 49.4.0 host. The prepared hits were 6 and 4. At revision 137 A saw attack two’s hit die 4, free Keep die and Command Re-roll for 1 CP. Refresh and handoff through both privacy curtains preserved the choice with zero accepted actions. B waited without dice controls. A kept 4 once. Session showed one accepted and committed HTTP 200 action at revision 143 with 1 CP and 0 VP each. Both hits succeeded, including the first critical hit. Action changed to attack one’s wound die 4 and the next offer stayed unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-ASSAULT2 — Choose the first Assault Scout rifle to resolve

[PR #119](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/119) merged at 2026-12-20 19:05:37 UTC as `568f339ce2f452f890163880d12d089b6cd82006`. Branch `codex/p5-assault-order-494` starts there. A’s four-inch Advance, B’s Fire Overwatch decline and A’s two-rifle Assault declaration leave a choice between two opaque group IDs on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Let A choose by position. Keep 49.3.0 as default.

### Implementation

- [x] Identify two to four Assault Scout groups on A’s turn with 1 CP each. Bind every group to its own physical rifle, bearer, pool, target and signature. Require a consistent Assault type and the matching targeting rule on each group. Show position in inches, attacks and separate visible and in-range counts. Preserve option order even if the pool order differs.
- [x] Send only the current issued choice. Reject malformed groups, stale choices and wrong viewers. Check for a committed same-game advance. Keep explicit rejection and uncertain-command reconciliation. Preserve existing Normal, Snap and other finite choices.
- [x] Verify both histories through both hit dice for A’s chosen rifle and the resulting unanswered Command Re-roll offer. Confirm the chosen rifle, unchanged CP, victory points and models, and no further submissions.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live group selection on 49.4.0.
- [x] **P5-ASSAULT2-V1 — Identify the rifles.** Open as A. Check both positions and their counts. Refresh and pass to B and back. Verify B waits and no choice is submitted.
- [x] **P5-ASSAULT2-V2 — Fire one rifle.** Choose X 1, Y 39 once. Check HTTP 200, committed and accepted, one action, 1 CP each and the new offer for A. Leave it unanswered. Close and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-assault-order-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. Two groups are exercised live. Three and four use synthetic controls. No owner retest is required. Linux remains untested.


### Windows verification

[PR #120](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/120) uses runtime `e87893bf8da4c6c7d21544f3ab60c8a3b63409a8` on Windows x64 with UE 5.8.3. Codex verified [all 1330 automated checks and both independent reviews](evidence/2026-12-20-p5assaultorder494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one Assault group at (1, 39), hits rolled 6 and 3, 1 CP each and A's unanswered Command Re-roll on 6. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,087,793 bytes. The executable SHA-256 is `01553d54bda4042533b8d9c2fd41d42ecf2a8b7aacd7484b02a8ff6067d4343f`. After the [dedicated game setup](../development/p5-assault-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5assaultorder494\e87893b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-ASSAULT2-V1 and P5-ASSAULT2-V2 passed](evidence/2026-12-20-p5assaultorder494-visible.json) using Computer Use from 19:17:09 to 19:20:47 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e87893b` at checkpoint `d9403e5` with a separate Core 49.4.0 host. At revision 131 A saw two Assault rifles with two attacks and five visible targets each. The Scout at (1,40.8) had two in range and (1,39) had four. Refresh and handoff preserved both with zero accepted actions. B saw a waiting message without controls. A chose (1,39) once. The client showed HTTP 200, one accepted and committed action, revision 135, 1 CP and 0 VP each. Core rolled 4 and 5. A saw attack one’s hit die of 4 and left the offer unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-ASSAULT1 — Declare Assault shooting with multiple Scouts

[PR #118](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/118) merged at 2026-12-20 18:50:59 UTC as `91407b182939d9b17ea90742e34370d0f7dbd6e5`. Branch `codex/p5-assault-squad-494` starts there. On Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, A advances four inches, B declines Fire Overwatch and A chooses Assault shooting against B’s squad. This Scout case is separate from [the unresolved Ranger timeout](https://github.com/SobolGaming/Warhammer_40k_AI/issues/875). Keep 49.3.0 as default.

### Implementation

- [x] Bind five physical bolt rifles to five A Scouts and one opposing squad using the issued inventory, model and target IDs. Keep range and visibility independent. Show the bearer position for each eligible copy and the reason for the unavailable fifth rifle.
- [x] Allow any nonempty subset of the four eligible rifles. Preserve explicit Hold fire review, cancel and refresh. Require the issued Assault type on the proposal and each eligible candidate. Guard current game, viewer, request, revision and physical selections. Send one confirmed Assault declaration in issued order. Require committed same-game advance and preserve rejection and uncertain outcome handling.
- [x] Check both public histories through the first unanswered group request for the selected pair. Check Core’s Assault rule on the accepted pools. Confirm both players retain 1 CP and that neither rifle fires before the choice. Preserve existing Normal and Snap routes. Keep the group choice on the generic finite controls.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live two-rifle declaration on 49.4.0.
- [x] **P5-ASSAULT1-V1 — Inspect and revise.** Open as A. Verify four available positions and one out of range. Exercise a toggle, refresh, handoff to B and back, review holding fire and cancel. Verify no submissions.
- [x] **P5-ASSAULT1-V2 — Confirm two rifles.** Choose the Scouts at X 1, Y 40.8 and X 1, Y 39. Review, cancel and review again. Confirm once. Verify one committed HTTP 200 action and A’s next choice with two groups. Leave it unanswered. Close and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-assault-squad-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. Only the two-rifle declaration is exercised live. Hold fire, single and larger selections have separate controls. No owner retest is required. Linux remains untested.



### Windows verification

[PR #119](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/119) uses runtime `5d8655e1cca7a76d2b4b7b0cb57f6a633a685d31` on Windows x64 with UE 5.8.3. Codex verified [all 1312 automated checks and both independent reviews](evidence/2026-12-20-p5assault494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one Assault declaration, two Scout rifles, unchanged CP and A's unanswered groups. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 999,036,081 bytes. The executable SHA-256 is `afc4f921559b94af85fee0e7fff74e3383acc7a66dc47fd8f191a8fedb9570bf`. After the [dedicated game setup](../development/p5-assault-squad-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5assault494\5d8655e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-ASSAULT1-V1 and P5-ASSAULT1-V2 passed](evidence/2026-12-20-p5assault494-visible.json) using Computer Use from 19:02:24 to 19:04:52 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `5d8655e` at checkpoint `23bbfd0` with a separate Core 49.4.0 host. A saw four selectable rifles and one out of range at (1,42.6). A toggled (2.8,39) on, off and on. Refresh cleared the draft. The screen hid both handoffs, B waited without controls, and A cancelled the Hold fire review with zero actions accepted. A selected (1,40.8) then (1,39). Both reviews listed the same distinct Assault rifles in issued order against B. Cancel preserved the pair. One confirmation produced a committed HTTP 200 receipt at revision 131 with one action accepted, 1 CP and 0 VP each. A left the two weapon group IDs unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 28 screenshots. No owner retest is required.

## P4-IN5 — Place a squad offered only Strategic Reserves

[PR #117](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/117) merged at 2026-12-20 18:32:40 UTC as `558044aced146fbb85ed54eb87ca13f172c62a3d`. Start `codex/p4-reserve-squad-494` from that merge. On optional Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, support an ordinary round-two Ingress proposal for a single unit of two to five circular models when the only method is Strategic Reserves.

### Implementation

- [x] Validate the authenticated delivery, both proposal copies, public interaction and ordered reserve members. Present the direct position editor with Strategic Reserves identified. Do not offer a Deep Strike selector or infer placement legality. Preserve existing single models, dual-method offers, prebattle setup, Deep Strike and the default 49.3.0 behavior.
- [x] Bind review and confirmation to the same offer. Preserve the exact issued model order and chosen poses, clear stale drafts and isolate viewers. Exercise stale, malformed and uncertain outcomes without resubmission.
- [x] Verify one five-model arrival via Unreal in each fresh disposable game. Check one committed receipt, both player histories, five new poses, eleven unchanged models and unchanged balances. Stop at A’s next unit choice.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run the verifier and launcher suites, both Windows builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and a live squad arrival.
- [x] **P4-IN5-V1 — Review the squad.** Open as A. Verify five placed and eleven unplaced and a five-row Strategic Reserves editor with no method selector. Enter (2,56), (4,56), (6,56), (2,58), (4,58) in inches in order with facing 0°. Review all five positions, check the preview and zero accepted actions.
- [x] **P4-IN5-V2 — Confirm once.** Confirm the reviewed placement once. Verify HTTP 200, one accepted action, the committed receipt, ten placed and six unplaced. Pass to B, verify the private handoff and B’s board without A’s controls. Leave the next request unanswered. Close and check both histories.

Codex runs both graphical checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p4-reserve-squad-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #118](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/118) uses runtime `7ccc0b2ad1f9bd4491e96b2d53684a53d7a58c2e` on Windows x64 with UE 5.8.3. Codex verified [all 1290 automated checks and both independent reviews](evidence/2026-12-20-p4squad494-native.json) on 2026-12-20 UTC. The native run placed the five models in order with no method selection and one committed POST. PASS - both histories confirm one arrival, eleven unchanged models, unchanged CP and VP and A's unanswered choice of Scouts or Deep Strike Unit. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,977,713 bytes. The executable SHA-256 is `0bf147bc9a73ec419a7d2e7e38f187c0f33832e974b73aa2dc280aebbf1bd5b7`. After the [dedicated game setup](../development/p4-reserve-squad-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4squad494\7ccc0b2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-IN5-V1 and P4-IN5-V2 passed](evidence/2026-12-20-p4squad494-visible.json) using Computer Use from 18:46:05 to 18:49:59 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `7ccc0b2` at checkpoint `a3d8bc3` with a separate Core 49.4.0 host. A saw a direct five-row Strategic Reserves editor in Movement. The review showed (2,56), (4,56), (6,56), (2,58) and (4,58) at zero facing, five pink markers, five placed models and zero accepted actions. A confirmed once. Session showed HTTP 200 and one accepted, committed action at revision 222. Ten models were placed, six unplaced and both players kept 3 CP and 0 VP. After the privacy screen B saw the same formation and waited without A’s unit selection controls. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 46 screenshots. No owner retest is required.

## P4-IN4 — Place a group from Strategic Reserves

[PR #116](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/116) merged at 2026-12-20 18:14:10 UTC as `4aaee979763fe5131aceb675c7b04bcce46687fe`. Branch `codex/p4-reserve-arrivals-494` starts there. Verify submission of the P4-IN3 choice on opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The default remains 49.3.0.

### Implementation

- [x] Extend the round-two three-model fixture through one committed arrival. Use separate fresh games for Deep Strike and Strategic Reserves. Review each method and send exactly one placement per game from Unreal. Preserve the issued Strategic Reserves proposal and model order. Never retry an uncertain submission.
- [x] Check both player histories for the issued method, receipt, model identities and positions, all 11 unaffected models and public balances. Verify that the next Movement choice remains unanswered. Exercise changed or missing evidence synthetically.
- [x] Test both methods through the native client and Strategic Reserves through the packaged UI. Use A’s offered unit only. Do not change the other placement workflows or expand into later actions.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and both live arrivals.
- [x] **P4-IN4-V1 — Review the group.** Open as A. Check five placed and nine unplaced, then select Strategic Reserves. Enter (2,56), (4,56), (6,56) in inches with facing 0° in order. Review, edit, verify the retained method and fields and review again. Check the preview and zero accepted actions.
- [x] **P4-IN4-V2 — Confirm once.** Submit the reviewed placement once. Check HTTP 200, one accepted action, eight placed and six unplaced and the next pending choice. Check the receipt, pass to B and verify that B sees the group without A’s controls. Close and verify both histories.

Codex runs both graphical checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p4-reserve-arrivals-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #117](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/117) uses runtime `499b086fd629467981d6cea4a060ddaad83e226c` on Windows x64 with UE 5.8.3. Both reviews of `3b0106e` caught a test that required an internal field removed by Core’s public adapter. The corrected verifier rejects that field and checks the method on the recorded answer, arrival and every transition. No placement ran on the earlier build. Codex verified [all 1282 automated checks and both independent reviews](evidence/2026-12-20-p4arrivals494-native.json) on 2026-12-20 UTC. Deep Strike and Strategic Reserves each completed in a separate game. PASS - both histories confirm one arrival, eleven unchanged models, unchanged CP and VP and A's unanswered choice of Scouts or Deep Strike Unit. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,914,737 bytes. The executable SHA-256 is `7be2251fcca08f97747c765d56515790adf9d0c77dca20b5bd76e6031b23708b`. After the [dedicated game setup](../development/p4-reserve-arrivals-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4arrivals494\499b086\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-IN4-V1 and P4-IN4-V2 passed](evidence/2026-12-20-p4arrivals494-visible.json) using Computer Use from 18:29:13 to 18:31:53 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `499b086` at checkpoint `94af219` with a separate Core 49.4.0 host. A chose Strategic Reserves at five placed and nine unplaced. Review showed three pink models at (2,56), (4,56) and (6,56), all facing 0°. Edit preserved the method and all nine values. A second review still showed zero accepted actions. One confirmation returned HTTP 200 and one accepted, committed action. The board showed eight placed and six unplaced. A left the choice of infantry or Deep Strike unit unanswered. Handoff hid the board, then B saw the arrivals and a waiting view without controls. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 38 screenshots. No owner retest is required.

## P4-IN3 — Choose a reserve arrival method

[PR #115](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/115) merged at 2026-12-20 17:59:01 UTC as `073f3c67e521a6f5fcdf6c83daa6171a40b5c06e`. Branch `codex/p4-reserve-method-494` starts there. On opt-in Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, a disposable game confirmed a three-model unit in Strategic Reserves was offered both Deep Strike and Strategic Reserves during the second Movement phase. The client currently expects a single method. Keep 49.3.0 as default.

### Implementation

- [x] Accept the two issued methods on an ordinary round-two Strategic Reserves request for one group of 2–5 supported circular models. Require matching source, offer, descriptor, board and members. Keep prior single-method paths and the default profile unchanged.
- [x] Require an explicit method before editing. Changing method clears draft positions, review and picks. Bind review and submission to that method and delivery while preserving the original reserve and proposal kinds. Exercise both encodings, malformed and stale offers and receipt recovery synthetically.
- [x] Open a real three-model offer. Exercise selection, editing, refresh and handoff. Verify no attempted POST in native automation and no new events in either player history. Stop before arrival submission. Live placement and subsequent actions are separate milestones.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and the 49.4.0 live offer check.
- [x] **P4-IN3-V1 — Choose a method.** Open as A, check both arrival choices with no default. Choose Deep Strike, edit a model and switch to Strategic Reserves. Verify that the three models remain in reserve and the previous coordinates are gone.
- [x] **P4-IN3-V2 — Start fresh.** Refresh and check that the method clears. Pass to B and back. Verify B cannot act and A again has the two methods and zero accepted actions. Close without committing an arrival and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p4-reserve-method-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #116](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/116) uses runtime `118f6e387534a94cdfb746d651ecfd716888de62` on Windows x64 with UE 5.8.3. A separate proposed follow-up diagnostic was rejected by automatic approval review before execution because it would have submitted placements. No arrival was sent. Codex verified [all 1271 automated checks and both independent reviews](evidence/2026-12-20-p4method494-native.json) on 2026-12-20 UTC. PASS - both player histories are unchanged. A still has both arrival methods and all three models in reserve. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,823,601 bytes. The executable SHA-256 is `9de81516fe4006a91a255a572a7c0a6fe8b6ebe5b153dee1e9beee9cfdf6b8e7`. After the [dedicated game setup](../development/p4-reserve-method-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4method494\118f6e3\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-IN3-V1 and P4-IN3-V2 passed](evidence/2026-12-20-p4method494-visible.json) using Computer Use from 18:09:17 to 18:13:19 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `118f6e3` at checkpoint `4c99dbf` with a separate Core 49.4.0 host. A chose Deep Strike, entered 15 in the first X field and switched to Strategic Reserves. All three rows cleared, with five models placed, nine unplaced and zero actions accepted. Refresh cleared the method. B saw a waiting view without controls. Back with A, both methods were available again, with no selection or draft, revision 219, HTTP 200 and zero actions accepted. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P5-TAC4 — Protect private choices when discarding missions

[PR #114](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/114) merged at 2026-12-20 17:46:33 UTC as `8c7a375f6f1dd7620276b4a71edad46fc1fde7d2`. Branch `codex/p5-tactical-privacy` starts there. A synthetic adapter comparison on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e` and default **49.3.0** at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` confirmed that a selection absent from an opponent’s card view survived in discard and replacement events. [Core #877](https://github.com/SobolGaming/Warhammer_40k_AI/issues/877) tracks this. Both pins stay unchanged. [The same synthetic comparison](https://github.com/SobolGaming/Warhammer_40k_AI/issues/877#issuecomment-7891556275) also reproduced the issue in the plural discard event. The Windows screen check may prepare up to six independent fresh games to find a protected card before opening one game window.

### Implementation

- [x] On both profiles disable New Orders, replacement and single or multiple discard options that would expose an owner-only selection. Block uncertain targets. Explain the unavailable control without displaying a selection. Leave free choices, known public targets and unrelated actions intact.
- [x] Exercise synthetic hands, reordered options, missing data, mixed discard sets and direct attempts to submit disabled options. Reevaluate on a fresh projection. Do not store selection details in UI state.
- [x] Verify a real free New Orders decline on 49.4.0, both player histories and the separate replacement offer. Never send a paid choice or discard during this check. Private hands depend on the random draw. Identify which cases were synthetic.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline, launcher, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live New Orders decline.
- [x] **P5-TAC4-V1 — Check the hand.** Open as A, check both targets and the free choice. Check that any protected option explains why it is unavailable. Refresh, hand off to B and return. B sees Fixed missions without A’s controls.
- [x] **P5-TAC4-V2 — Keep both.** Keep both missions once. Check the committed HTTP 200 receipt, one accepted action, the same hand and 1 CP and 0 VP each. Confirm the same restrictions on the separate pending replacement. Close and verify both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-tactical-privacy.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested. Other clients can still trigger the Core bug. An all-private discard-only offer can remain blocked until Core fixes its projection.

### Windows verification

[PR #115](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/115) uses runtime `e5895c791182a9074ee576f1fcee3b4a49f61d77` on Windows x64 with UE 5.8.3. Codex verified [all 1254 automated checks and both independent reviews](evidence/2026-12-20-p5privacy-native.json) on 2026-12-20 UTC. PASS - both histories confirm one free New Orders decline, unchanged models, cards, 1 CP and 0 VP each, and A's pending replacement. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,480,561 bytes. The executable SHA-256 is `330c3e8e60ec54db30a0fdbe3c4da7310e7a86cfc1324b22c11853d2b683c03d`. After the [dedicated game setup](../development/p5-tactical-privacy.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5privacy\e5895c7\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-TAC4-V1 and P5-TAC4-V2 passed](evidence/2026-12-20-p5privacy-visible.json) using Computer Use from 17:56:39 to 17:57:59 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e5895c7` at checkpoint `668261b` with a separate Core 49.4.0 host. The first fresh hand included A Tempting Target and Beacon. At 1201×721 the free option and the public target were enabled. Replace Beacon was dimmed with a privacy explanation and no unit details. Refresh and A → B → A preserved that result at zero accepted actions. B saw Fixed missions and waited without controls. A chose Keep both missions once. Session showed both cards, HTTP 200 and one accepted, committed command with 1 CP and 0 VP each. End of Command still protected Beacon and left the other choices available. No paid action was sent. Burden of Trust, ordinary discards and the default profile’s privacy cases were synthetic. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-TAC3 — Keep Tactical missions into Movement

[PR #113](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/113) merged at 2026-12-20 17:34:39 UTC as `ad7f86518428094959b69d8de579e938c0963808`. Branch `codex/p5-mission-replace-494` starts there. On **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, distinguish the Event Companion end-of-Command replacement from New Orders. Keep 49.3.0 as default.

**Paid redraws remain unverified.** A synthetic check on Core 49.4.0 showed that a selection hidden in the opponent’s card view was present in the opponent’s discard and replacement event projections. See [Core #877](https://github.com/SobolGaming/Warhammer_40k_AI/issues/877). Use disposable local games and the free choice only. Before accepting either paid path, verify owner-only choices stay private across current state, events and both player histories, and verify any required setup on the newly drawn card.

### Implementation

- [x] Show each issued card title and the cost of replacing that card. Explain that keeping both is free. Check the active hand, viewer, game, phase, source, request and visible revision. Keep New Orders separate and preserve unrelated options.
- [x] Test stale controls, issued free and paid option IDs, guarded receipt handling and the switch from New Orders. A button must act only on the current decision.
- [x] Keep A’s two missions once in the real client and verify both histories through A’s first Movement unit choice. Check B’s Fixed missions and unchanged points and models. Paid replacement and Movement commands are separate work.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live replacement decline on 49.4.0.
- [x] **P5-TAC3-V1 — Check the replacement.** Open as A. Check both card names, the 1 CP cost and the free choice. Refresh and pass to B and back. Check B’s Fixed missions and that only A can act.
- [x] **P5-TAC3-V2 — Enter Movement.** Keep both cards once. Check the committed HTTP 200 receipt, one accepted action, the same hand and 1 CP and 0 VP each. Leave the first unit choice unanswered. Close and compare both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-mission-replace-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #114](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/114) uses runtime `2bf981416e29c4d016ae6f97a9845bb51b3cc6e9` on Windows x64 with UE 5.8.3. Codex verified [all 1253 automated checks and both independent reviews](evidence/2026-12-20-p5replace494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one free Tactical replacement decline, unchanged models, cards, 1 CP and 0 VP each, and A's pending Movement choice. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,398,641 bytes. The executable SHA-256 is `9931b4a50421dfed8b94466a1de14d67f6d53c30830001757404f6b4d7c5a245`. After the [dedicated game setup](../development/p5-mission-replace-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5replace494\2bf9814\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-TAC3-V1 and P5-TAC3-V2 passed](evidence/2026-12-20-p5replace494-visible.json) using Computer Use from 17:44:16 to 17:45:46 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `2bf9814` at checkpoint `d2e54f4` with a separate Core 49.4.0 host. At 1201×721 A saw End of Command, free Keep both missions and separate replacement offers for Beacon and Display of Might at 1 CP apiece. Refresh and A → B → A left zero accepted actions. B waited with Fixed missions and no replacement buttons. A chose Keep both missions once. HTTP 200 and one accepted action led to Movement with 1 CP and 0 VP each. Session confirmed both active titles and a committed receipt. Action still offered one deployed unit and two reserve units. No Movement choice was submitted. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-TAC2 — Identify New Orders targets and keep both cards

[PR #112](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/112) merged at 2026-12-20 17:09:20 UTC as `2f2ff8e1ed63f6a56019e54f2ec9ba8f482e79bb`. Branch `codex/p5-new-orders-494` starts there. On **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, show which Tactical mission each New Orders option would discard in Command. Keep 49.3.0 as default.

### Implementation

- [x] Replace the two identical New Orders labels with the issued card titles and 1 CP base cost. Distinguish the free choice to keep both. Bind the controls to the actor, game, request, visible revision, window and offered targets. Preserve other choices.
- [x] Prove that a stale offer cannot dispatch. Exercise both target mappings, the free choice and guarded receipt handling with synthetic tests. Core owns the costs and cards.
- [x] Decline once as A and compare both player histories. Keep the two active cards, B’s Fixed missions, 1 CP and 0 VP each and unchanged models. Stop at the separate end-of-Command replacement. Paid use, replacement and scoring are separate work.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live New Orders decline on 49.4.0.
- [x] **P5-TAC2-V1 — Identify both targets.** Open as A. Compare each 1 CP action with the two active card titles and check the free choice. Refresh and pass to B and back. Check B’s Fixed missions and that only A can act.
- [x] **P5-TAC2-V2 — Keep the cards.** Choose Keep both missions once. Check the committed HTTP 200 receipt, one accepted action, both titles and unchanged balances. Verify the separate replacement offer and leave it unanswered. Close and compare both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-new-orders-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #113](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/113) uses runtime `ce57bf348be764202043e29eb94099026954166c` on Windows x64 with UE 5.8.3. Early setup diagnostics exposed different ordering of legal IDs and displayed controls, and three full-strength units in the Battle-shock inventory despite zero required tests. Tests now check these separately. A diagnostic also stopped on a changed projection after a decline. Core builds B’s result references from visible events, which exclude A’s mandatory shuffle. A synthetic regression covers a reissued reference for that replacement card only. Eight follow-up random draws did not trigger the mandatory shuffle, so the earlier mismatch remains unexplained. Codex verified [all 1239 automated checks and both independent reviews](evidence/2026-12-20-p5orders494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one free New Orders decline, unchanged models, cards, 1 CP and 0 VP each, and A's pending replacement. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 998,095,537 bytes. The executable SHA-256 is `624c691522e14699b17cbafbbe5ef17c3fedfab60e517ab1f935d03ac64abf23`. After the [dedicated game setup](../development/p5-new-orders-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5orders494\ce57bf3\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

**Paid redraws remain unverified.** A synthetic check on Core 49.4.0 showed that a selection hidden in the opponent’s card view was present in the opponent’s discard and replacement event projections. See [Core #877](https://github.com/SobolGaming/Warhammer_40k_AI/issues/877). Use disposable local games and the free choice only. Before accepting either paid path, verify owner-only choices stay private across current state, events and both player histories, and verify any required setup on the newly drawn card.

### Packaged screen result

[P5-TAC2-V1 and P5-TAC2-V2 passed](evidence/2026-12-20-p5orders494-visible.json) using Computer Use from 17:28:48 to 17:32:38 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `ce57bf3` at checkpoint `f1fd59b` with a separate Core 49.4.0 host. At 1201×721 A saw New Orders, Keep both missions and separate 1 CP replacements for Burden of Trust and Overwhelming Force. Refresh and A → B → A preserved both choices at zero accepted actions. B saw Fixed missions and waited without controls. A chose Keep both missions once. HTTP 200, one accepted and committed command, both full titles in Session, 1 CP and 0 VP each. Action returned to the separate unanswered replacement. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P5-TAC1 — Draw Tactical missions and check the active cards

[PR #111](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/111) merged at 2026-12-20 16:55:58 UTC as `8f839decbeed5de6ea5721442e3c8c284ce5a3a8`. Branch `codex/p5-tactical-draw-494` starts there. In Command on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, give the current player the draw count and the names of their active Tactical missions. Keep 49.3.0 as default.

### Implementation

- [x] Show the issued draw count to the acting player and bind the action to the current game, viewer, request and revision. Preserve Fixed missions and unrelated choices.
- [x] List the current viewer’s revealed active Tactical cards in the HUD with full names in Session. Keep hidden data and selection details out of the list. Clear the list on handoff and stale views.
- [x] Draw two cards once as A. Check the receipt and both histories. Keep B’s two Fixed cards, CP, VP and models unchanged. Leave the next decision unanswered. Card effects, replacement and scoring are separate work.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live two-card draw on 49.4.0.
- [x] **P5-TAC1-V1 — Check the draw.** Open as A. Verify the count and balances. Refresh and hand off to B. Check B’s Fixed missions, no draw button and no A hand. Return to A with no accepted actions.
- [x] **P5-TAC1-V2 — Draw once.** Submit the draw. Check two active titles, 1 CP and 0 VP each, one accepted and committed HTTP 200 action and full names in Session. Leave the next decision unanswered. Verify B still sees Fixed missions and A’s hand returns on handoff. Close and compare the titles with both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-tactical-draw-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, actual results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #112](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/112) uses runtime `c8832b997aabcd25d0f955d74c3c9ee701581f15` on Windows x64 with UE 5.8.3. Codex verified [all 1224 automated checks and both independent reviews](evidence/2026-12-20-p5tactical494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one draw. A holds A Grievous Blow and Cleanse. Unchanged 1 CP and 0 VP each. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 997,761,713 bytes. The executable SHA-256 is `3b8f0afa9e6c57ca283460ca4bb6867a07297bc9859edd24f9c205973c843f6b`. After the [dedicated game setup](../development/p5-tactical-draw-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5tactical494\c8832b9\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-TAC1-V1 and P5-TAC1-V2 passed](evidence/2026-12-20-p5tactical494-visible.json) using Computer Use from 17:06:32 to 17:08:36 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `c8832b9` at checkpoint `720206d` with a separate Core 49.4.0 host. A saw Draw 2 Tactical missions in Command, 1 CP and 0 VP each. Refresh and two private handoffs preserved A’s offer at revision 68 with zero accepted actions. B saw the Fixed missions Assassination and Bring It Down and waited without a draw action. A drew once. The header and Session listed Behind Enemy Lines and Engage on All Fronts. Session showed a committed HTTP 200 receipt, one accepted action and revision 71. Both players kept 1 CP and 0 VP. B’s view showed Fixed missions and hid A’s next choice. Both titles returned on handoff to A. The Keep or Shuffle decision stayed unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 18 screenshots. No owner retest is required.

## P5-SQUAD3 — Keep the first Normal Scout hit die

[PR #110](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/110) merged at 2026-12-20 16:17:45 UTC as `8fd77b5fd1eed8df9e560957296b11a0248cef04`. Branch `codex/p5-normal-hit-494` starts there. In Normal shooting on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, Core rolls both attacks before opening a Command Re-roll on the first die. Show which attack the choice affects even when both dice are equal. Keep 49.3.0 as default.

### Implementation

- [x] For A’s Scout bolt rifle, show the current attack number, hit die, free Keep die and issued Command Re-roll cost. Validate the current roll, opportunity, target and both issued actions. Preserve Fight, Overwatch and other finite decisions.
- [x] Bind a choice to the current player, game, request and revision. Check the receipt, prevent duplicate submission after rejection and retain the same command for reconciliation on uncertain results.
- [x] Keep the first die once. Verify both players’ histories through the recorded hit step and the second original die’s unanswered offer. Verify 1 CP each, unchanged models and VP, and no new die or second submission.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live first-die decline on 49.4.0.
- [x] **P5-SQUAD3-V1 — Inspect attack one.** Open as A. Match the first prepared face and verify both choices and price. Refresh and pass to B and back. Verify B waits and no choice is submitted.
- [x] **P5-SQUAD3-V2 — Keep the first die.** Choose Keep die once. Check one committed HTTP 200 action, 1 CP each and attack two with the second prepared face. Leave it unanswered. Close and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-normal-hit-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. Paid and stale choices use synthetic controls. No owner retest is required. Linux remains untested.
### Windows verification

[PR #111](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/111) uses runtime `619aad4c66f96791523d7320469211f6b121437f` on Windows x64 with UE 5.8.3. Review of `50f701b` found that missing details or a missing model card could leave ordinary actions enabled. The repaired reader recognizes the hit from the issued options and board records, then requires complete details before enabling either action. New regression checks cover both cases. Review of `d2311be` found that an attached six-model squad could lose the two ordinary controls. Regression tests now distinguish a larger consistent formation from incomplete model cards and check the timing descriptor. Review of `670ef60` identified a joined formation that could remove the ordinary controls. The new tests exercise a separate component with a shared rules unit and a missing display card. Both reviews of `f2058a4` passed. Review of `05b531d` caught a false positive in the split test. It was still reading an invalid die. The revised tests isolate that die, check both indices against the physical successor and reject an unrelated origin or inconsistent membership. Codex verified [all 1213 automated checks and both independent reviews](evidence/2026-12-20-p5normalhit494-native.json) on 2026-12-20 UTC. PASS - both histories confirm A kept hit die 2, 1 CP each and the unanswered offer on die 4. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 997,503,153 bytes. The executable SHA-256 is `21a9181cb9ad34d891c9b81106bad170cc9d39cfe08172e28689ad9059116de9`. After the [dedicated game setup](../development/p5-normal-hit-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5normalhit494\619aad4\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD3-V1 and P5-SQUAD3-V2 passed](evidence/2026-12-20-p5normalhit494-visible.json) using Computer Use from 16:53:34 to 16:55:02 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `619aad4` at checkpoint `db88db8` with a separate Core 49.4.0 host. In Shooting, A saw the first prepared face of 1 for attack one, Keep die and Command Re-roll (1 CP). Refresh and two private handoffs preserved revision 132 for A with zero accepted actions. B waited without dice controls. A chose Keep die once. Session showed one accepted action at revision 136 with HTTP 200 and a committed receipt. Both players retained 1 CP and 0 VP. Attack two showed the second prepared face of 3 and remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-SQUAD2 — Choose the first Normal Scout rifle to resolve

[PR #109](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/109) merged at 2026-12-20 15:29:59 UTC as `6da1998e30bef5dfe09fbf86c4a3f6fc7284e18e`. Branch `codex/p5-normal-order-494` starts there. A’s four-inch move, B’s Fire Overwatch decline and A’s two-rifle declaration leave a choice between two opaque group IDs on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Let A choose by position. Keep 49.3.0 as default.

### Implementation

- [x] Identify two to four Normal Scout groups on A’s turn with 1 CP each. Bind every group to its own physical rifle, bearer, pool, target and signature. Show position in inches, attacks and separate visible and in-range counts. Preserve option order even if the pool order differs.
- [x] Send only the current issued choice. Reject malformed groups, stale choices and wrong viewers. Check for a committed same-game advance. Keep explicit rejection and uncertain-command reconciliation. Preserve existing Normal, Snap and other finite choices.
- [x] Verify both histories through both hit dice for A’s chosen rifle and the resulting unanswered Command Re-roll offer. Confirm the chosen rifle, unchanged CP, victory points and models, and no further submissions.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live group selection on 49.4.0.
- [x] **P5-SQUAD2-V1 — Identify the rifles.** Open as A. Check both positions and their counts. Refresh and pass to B and back. Verify B waits and no choice is submitted.
- [x] **P5-SQUAD2-V2 — Fire one rifle.** Choose X 1, Y 39 once. Check HTTP 200, committed and accepted, one action, 1 CP each and the new offer for A. Leave it unanswered. Close and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-normal-order-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. Two groups are exercised live. Three and four use synthetic controls. No owner retest is required. Linux remains untested.
### Windows verification

[PR #110](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/110) uses runtime `065b0ffee7c01995474e5b8a2f8a2eff30bc4170` on Windows x64 with UE 5.8.3. The initial requirements review of `8edbfd5` found that a paid hit re-roll could hide the remaining rifles. The repair preserves generic choices after a recorded spend. Synthetic controls cover the later choice, missing debit, later round and unrelated target. A second review of `fbd959b` found a conflict with Assault after Advance. The new tests distinguish coherent Assault from a missing rule or a mixed offer. Review of `e5b0fc1` found that an attached game could still contain the fifth rifle after one of five resolved. Synthetic controls verify the retained pool index with two or four choices left. The same review found that one choice could cover multiple bearers. The tests now preserve the original button for a combined group and reject duplicate rifles and inconsistent totals. Both reviews of `7f95dd5` identified a valid three-attack rifle with Rapid Fire 1. The revised reader displays Core’s count per rifle. Tests mix two and three attacks, with and without cover, and reject inconsistent counts. Review of `ba7dd8d` identified an alternate deployment. The dedicated test stopped at the review gate before submitting a choice on that revision. Normal rifle choices now depend only on the two participating squads. Tests place an extra A vehicle and verify the ordinary controls after a Scout casualty with or without a retained pose. Both reviews of `23cd4a9` found that A can shoot second in round one. Tests preserve the ordinary controls for two recorded Command phases and reject unexplained balances. Codex verified [all 1201 automated checks and both independent reviews](evidence/2026-12-20-p5normalorder494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one group at (1, 39), hits rolled 6 and 6, 1 CP each and A's unanswered Command Re-roll on 6. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 997,279,409 bytes. The executable SHA-256 is `2fd54b8755c72da241093f50dd724a196169537407b6b034e42e7e87fbd6780f`. After the [dedicated game setup](../development/p5-normal-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5normalorder494\065b0ff\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD2-V1 and P5-SQUAD2-V2 passed](evidence/2026-12-20-p5normalorder494-visible.json) using Computer Use from 16:15:08 to 16:16:53 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `065b0ff` at checkpoint `8745d1b` with a separate Core 49.4.0 host. At revision 128 A saw two attacks and five visible targets per rifle. X 1, Y 39 showed four in range and X 1, Y 40.8 showed two. Refresh preserved both. The privacy curtain hid each view, B waited without controls, and A returned with zero accepted actions. A chose X 1, Y 39 once. Session showed one accepted, committed HTTP 200 command at revision 132. Both players retained 1 CP and 0 VP. Core rolled 4 and 4. A left the first Command Re-roll unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-SQUAD1 — Declare Normal shooting with multiple Scouts

[PR #108](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/108) merged at 2026-12-20 15:05:48 UTC as `ec647f5505a2e7ff5fd68a8d85e8113a6ede8b1d`. Branch `codex/p5-normal-squad-494` starts there. On Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, A moves four inches, B declines Fire Overwatch, then A chooses Normal shooting against B’s squad. A disposable probe returned the declaration in 7.54 seconds and accepted two rifles in 4.64 seconds. This Scout case is separate from [the unresolved Ranger timeout](https://github.com/SobolGaming/Warhammer_40k_AI/issues/875). Keep 49.3.0 as default.

### Implementation

- [x] Bind five physical bolt rifles to five A Scouts and one opposing squad using the issued inventory, model and target IDs. Keep range and visibility independent. Show the bearer position for each eligible copy and the reason for the unavailable fifth rifle.
- [x] Allow any nonempty subset of the four eligible rifles. Preserve explicit Hold fire review, cancel and refresh. Guard current game, viewer, request, revision and physical selections. Send one confirmed Normal declaration in issued order. Require committed same-game advance and preserve rejection and uncertain outcome handling.
- [x] Check both public histories through the first unanswered group request for the selected pair. Confirm both players retain 1 CP and that neither rifle fires before the choice. Preserve existing Normal and Snap routes.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live two-rifle declaration on 49.4.0.
- [x] **P5-SQUAD1-V1 — Inspect and revise.** Open as A. Verify four available positions and one out of range. Exercise a toggle, refresh, handoff to B and back, review holding fire and cancel. Verify no submissions.
- [x] **P5-SQUAD1-V2 — Confirm two rifles.** Choose the Scouts at X 1, Y 40.8 and X 1, Y 39. Review, cancel and review again. Confirm once. Verify one committed HTTP 200 action and A’s next choice with two groups. Leave it unanswered. Close and check both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-normal-squad-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. Only the two-rifle declaration is exercised live. Hold fire, single and larger selections have separate controls. No owner retest is required. Linux remains untested.

### Windows verification

[PR #109](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/109) uses runtime `1aa96baba86a5986a12651ba6ea16e8f99a6f5f7` on Windows x64 with UE 5.8.3. Codex verified [all 1188 automated checks and both independent reviews](evidence/2026-12-20-p5squad494-native.json) on 2026-12-20 UTC. PASS - both histories confirm one Normal declaration, two Scout rifles, unchanged CP and A's unanswered groups. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 996,967,089 bytes. The executable SHA-256 is `01228ce2502fb2281cefcf0eea9240af7914f935d9e174382efb764bfe9ff71d`. After the [dedicated game setup](../development/p5-normal-squad-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5squad494\1aa96ba\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SQUAD1-V1 and P5-SQUAD1-V2 passed](evidence/2026-12-20-p5squad494-visible.json) using Computer Use from 15:26:31 to 15:28:58 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `1aa96ba` at checkpoint `4a00591` with a separate Core 49.4.0 host. At 1201 × 721 A saw four selectable rifles and the out-of-range rifle at X 1, Y 42.60. Toggling the Scout at X 2.80, Y 39 on, off and on followed by Refresh cleared the draft. Both privacy curtains worked and B waited without submission controls. Cancelling Hold fire left zero acceptances at A’s revision 122. A chose Y 40.80 then Y 39 at X 1. The review showed two distinct Normal copies against B in issued order. Cancel preserved the pair. After reviewing again, one confirmation produced HTTP 200, accepted and committed, revision 128 and one accepted action. Both players retained 1 CP. A left the two group IDs unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 28 screenshots. No owner retest is required.

## P5-SNAP8 — Re-roll one armour save during Fire Overwatch

[PR #107](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/107) merged at 2026-12-20 14:45:36 UTC as `dee9bbb43728e0ec9d1deb2d5d583e53f48463ec`. Branch `codex/p5-overwatch-reroll-494` starts there. On Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, let A spend 1 CP on the original armour die in B’s two-rifle Overwatch. Stop before allocating the attack. Keep 49.3.0 as default.

### Implementation

- [x] Submit the current issued paid option once as A. Guard the player, request, game and revision. Clear choices on dispatch. Require a committed same-game advance. Retain uncertain outcomes for explicit reconciliation and prevent replay of a known rejection.
- [x] Show the replacement die, even if it has the same value, and the five Scout positions. Bind the roll and payments to public evidence. Disable inconsistent offers in the supported path. Preserve the kept die, unrelated finite choices and existing Fight saves.
- [x] Check both public histories through the new model request. Verify the one paid choice, one replacement, unchanged B payment, A’s debit to 0 CP and no damage or model choice. Use one original die for the live proof. Cover equal faces, mismatched identities and unrelated offers in controls.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live paid save on 49.4.0.
- [x] **P5-SNAP8-V1 — Check the offer.** Open as A. Compare the original die to the prepared value, confirm 1 CP and the two choices. Refresh. Pass to B and back. B waits and A’s choices return with no submissions.
- [x] **P5-SNAP8-V2 — Pay once.** Choose Command Re-roll once. Check HTTP 200, one committed action, 0 CP for each player, the replacement die and five Scout positions. Leave the model request unanswered. Close and compare both histories with the screen.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-reroll-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #108](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/108) uses runtime `d0822d6ec3834dafece84648708461b7b616bfbe` on Windows x64 with UE 5.8.3. Codex verified [all 1172 automated checks and both independent reviews](evidence/2026-12-20-p5reroll494-native.json) on 2026-12-20 UTC. A separate live diagnostic confirmed a re-roll from 4 to 6 on the automatic second rifle. The first attempt to start the dedicated Unreal check stopped because the local harness script was missing. No game opened for that check. Codex generated the script and ran it against the unchanged candidate. PASS - both histories confirm one payment by A. Armour die 2 re-rolled to 1. Both players have 0 CP. A's five Scout choices are unanswered. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 996,732,081 bytes. The executable SHA-256 is `e631e4ca625b260cf2e1a5d1faf7051266ca8804d44c004c98ad8d869f0e9ef2`. After the [dedicated game setup](../development/p5-overwatch-reroll-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5reroll494\d0822d6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP8-V1 and P5-SNAP8-V2 passed](evidence/2026-12-20-p5reroll494-visible.json) using Computer Use from 15:03:26 to 15:05:01 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `d0822d6` at checkpoint `d444886` with a separate Core 49.4.0 host. A saw the prepared 1, the free Keep die choice and Command Re-roll for 1 CP. Refresh and both privacy curtains preserved the offer at revision 140 without submission. B saw only the waiting view. A clicked Command Re-roll once. The footer and Session panel showed one accepted and committed action, HTTP 200 and revision 149. Each player had 0 CP. The HUD displayed the change from 1 to 6 and all five Scout positions. A left the model choice unanswered. Equal faces were checked in synthetic tests. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-SNAP7 — Choose a defending Scout by position

[PR #106](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/106) merged at 2026-12-20 14:11:07 UTC as `050f20cb9adc28b581a88aabcfa6682da061b455`. Branch `codex/p5-overwatch-allocation-494` starts there. On Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, help A identify which Scout receives the attack after keeping one armour die during B’s two-rifle Overwatch. A model choice precedes the result of the save. Keep 49.3.0 as default.

### Implementation

- [x] Present the kept die and five offered Scouts by current board position. Match each offered model ID, unit, owner and board data without relying on order. Preserve unrelated finite choices. Disable inconsistent offers within the supported path.
- [x] Submit one current issued option as A. Clear the controls on dispatch. Require the same game and a committed success with visible advance. Retain an uncertain command for explicit reconciliation only. Block replay of a known rejection. Let Core determine whether the model loses a wound.
- [x] Check both public histories from the prepared offer to the next request, including the chosen model, save and damage, unchanged points and any further rolls from the automatic second rifle. Cover different results in controls and identify which occurred live. Leave the next request unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and one live allocation on 49.4.0.
- [x] **P5-SNAP7-V1 — Identify the Scout.** Open as A, compare the displayed die to preparation, and check all five position labels. Refresh. Pass to B and back. Confirm B waits, A’s choices return and no command was sent.
- [x] **P5-SNAP7-V2 — Allocate once.** Select the Scout at X 1, Y 39 once. Check HTTP 200, one committed action, unchanged command points and the next Core decision. Close without further play and compare the result with both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-allocation-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #107](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/107) uses runtime `641ec8b01bf2e770f099f864598141a88cd3965f` on Windows x64 with UE 5.8.3. Codex verified [all 1163 automated checks and both independent reviews](evidence/2026-12-20-p5allocate494-native.json) on 2026-12-20 UTC. An early diagnostic incorrectly looked for a changed request before selection. It stopped without submitting a model. A fresh diagnostic compared the unchanged request and verified a failed save with one wound remaining. Seven valid games reached other outcomes. The eighth supplied a single die. After A selected the Scout at X 1, Y 39, both viewer histories confirmed the result. PASS - both histories confirm one selection. Scout (1, 39), armour die 4 saved, 2 wounds remain. A has 1 CP, B has 0. A's next armour re-roll offer (die 1) is unanswered. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 996,563,633 bytes. The executable SHA-256 is `35ddf18b9cb02ede69a5e4e6d987c2f1ffd9ac5de3f20ee60f937008cdd8fd7e`. After the [dedicated game setup](../development/p5-overwatch-allocation-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5allocate494\641ec8b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP7-V1 and P5-SNAP7-V2 passed](evidence/2026-12-20-p5allocate494-visible.json) using Computer Use from 14:43:09 to 14:44:48 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `641ec8b` at checkpoint `226c4e6` with a separate Core 49.4.0 host. A saw the prepared die of 5 and all five Scout positions together in the compact window. Refresh and handoff restored A’s original choices at revision 137 with no submissions. The curtains hid each private view and B could only wait. One click at X 1.00, Y 39.00 advanced A to revision 156. The footer and Session showed one accepted and committed action with HTTP 200. A kept 1 CP and B stayed at 0. The Scout saved and retained both wounds. A’s Choose a shooter request remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-SNAP6 — Keep the original armour die in Fire Overwatch

[PR #105](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/105) merged at 2026-12-20 13:48:38 UTC as `72f72e344df5d6aa29f11aa1ae14cf3ff06774c0`. Branch `codex/p5-overwatch-keep-494` starts there. On Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`, let A decline the first armour re-roll after B fires during Movement. Keep 49.3.0 as default.

### Implementation

- [x] Label the decline with its meaning and the paid alternative with its price. Keep the immediate interaction and issued option IDs. Bind A’s response to the current verified offer, viewer, game and revision. Clear the previous controls while sending.
- [x] Require a matching committed success with a visible advance. Keep an uncertain command for explicit reconciliation only. Do not replay a known rejection. Refresh from Core without awarding a save or applying damage locally.
- [x] Verify both public histories through the new request after one decline. Check the kept die and unchanged points, board and paid Overwatch record. Distinguish a second already-rolled save from a damage allocation request. Cover both in controls. Only claim live results for outcomes actually seen. Leave the next request unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, the default launch and the live decline on 49.4.0.
- [x] **P5-SNAP6-V1 — Keep the die.** Open as A. Match the armour die to the preparation output. Check both choices. Click the decline once. Check HTTP 200, one committed action and a new decision with A at 1 CP and B at 0.
- [x] **P5-SNAP6-V2 — Inspect the next decision.** Check A’s new save opportunity or allocation choice without answering it. Refresh and verify it persists. Hand off to B and back to A. Check B waits and A gets the same new decision. Close normally and verify both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-keep-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #106](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/106) uses runtime `e84123f7b52a8556f95ea6f8332fd540cfb0cc0a` on Windows x64 with UE 5.8.3. Codex verified [all 1150 automated checks and both independent reviews](evidence/2026-12-20-p5keep494-native.json) on 2026-12-20 UTC. After A kept the die, both viewer histories confirmed the result. PASS - both histories confirm one decline. Armour die 6 kept. A has 1 CP, B has 0. A's model selection is unanswered. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 996,244,145 bytes. The executable SHA-256 is `aaa27d6bbd62ab9a70aae5a9995893a684fc69236cd1b8ebee8070e30ce5752f`. After the [dedicated game setup](../development/p5-overwatch-keep-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5keep494\e84123f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP6-V1 and P5-SNAP6-V2 passed](evidence/2026-12-20-p5keep494-visible.json) using Computer Use from 14:08:12 to 14:10:12 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e84123f` at checkpoint `2a5105a` with a separate Core 49.4.0 host. A saw the prepared armour die of 3 and both immediate actions, Keep die and Command Re-roll (1 CP). I clicked Keep die once. Both buttons cleared. The Session tab confirmed HTTP 200 and one accepted and committed action. A retained 1 CP and B had 0. Core asked A to select a model. The five choices used long model IDs. Refresh retained the request, the curtains hid both views and B saw only the waiting message. A returned to the same unanswered selection. Both live runs reached model selection. The second-die branch has synthetic coverage only. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 17 screenshots. No owner retest is required.

## P5-SNAP5 — Inspect a Command Re-roll on an armour save

[PR #104](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/104) merged at 2026-12-20 13:19:53 UTC as `78fe6f83d8bd97da93217e587890dc1d97d62cb9`. Branch `codex/p5-overwatch-armour-494` starts there. The first [Overwatch weapon order](../development/p5-overwatch-order-494.md) screen test reached A’s Command Re-roll after B fired. A saw “Choose an option” and two immediate buttons with no die or cost. Show what A is deciding on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Keep 49.3.0 as default. Preserve the existing Fight save.

### Implementation

- [x] Identify A’s current armour save in response to B’s paid Scout Overwatch. Keep the active Movement phase distinct from the Shooting source. Check the offered actor, target, die and 1 CP cost. Disable inconsistent offers in this path and keep B waiting.
- [x] Show the unit and die, the price of Command Re-roll and what declining does. Preserve the issued choices and immediate submission semantics. Clear private details during refresh and handoff. No new response or outcome handling.
- [x] Verify both histories up to the save offer. Use fresh secure randomness for each game. A valid alternative outcome may use another fresh game within the cap. Stop on any error. Verify that inspection leaves the same decision and histories intact.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach, default launch and live 49.4.0 inspection. Exercise the two-rifle regression separately.
- [x] **P5-SNAP5-V1 — Read the save.** In the dedicated game open as A. Match the displayed armour die to the preparation result. Check A’s defending Scout unit, Overwatch, 1 CP price, decline explanation and both response buttons. Refresh and verify the same die and zero accepted actions.
- [x] **P5-SNAP5-V2 — Check the private handoff.** Pass to B. Check the private curtain and B’s waiting view without A’s actions. Return to A and check the original die, actions and points. Leave the offer unanswered. Close normally and verify both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-armour-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #105](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/105) uses runtime `9e2085907bbdf4080f0e2615391acf4c0f3d08ba` on Windows x64 with UE 5.8.3. Codex verified [all 1142 automated checks and both independent reviews](evidence/2026-12-20-p5armour494-native.json) on 2026-12-20 UTC. Both initial reviewers found that the first version could suppress unrelated armour saves. The correction preserves ordinary buttons for other turns and squads and adds regressions for different shooters and defenders. The two-rifle regression and the armour inspection ran separately. The Unreal report and both histories agreed on armour die 5. Refresh and handoff left the offer unanswered. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 996,143,281 bytes. The executable SHA-256 is `0c8b23ee03bfa42f1049962220a50d26ca8611798fa173a9af99882eb11272d7`. After the [dedicated game setup](../development/p5-overwatch-armour-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5armour494\9e20859\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP5-V1 and P5-SNAP5-V2 passed](evidence/2026-12-20-p5armour494-visible.json) using Computer Use from 13:46:29 to 13:47:49 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `9e20859` at checkpoint `085af15` with a separate Core 49.4.0 host. At 1201 × 721, A saw Fire Overwatch during Movement, the defending Scout unit, armour die 3 as prepared, the 1 CP re-roll price and the explanation that declining keeps the die. Both immediate actions were visible. Refresh kept the offer and zero accepted actions. Each private curtain hid the board and both actions. B saw a waiting message without A’s die or controls. A returned to the same die and options with 1 CP against B’s 0. Neither action was used. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 10 screenshots. No owner retest is required.

## P5-SNAP4 — Choose among two or three remaining rifles

[PR #103](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/103) merged at 2026-12-20 13:00:14 UTC as `4ed6ecf1927117b82e8cc987ae71f0a77474832a`. Branch `codex/p5-overwatch-remaining-494` starts there. Continue [Fire Overwatch weapon order](../development/p5-overwatch-order-494.md) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. B can receive a shorter list after another rifle fires or when declaring fewer rifles. Keep 49.3.0 as default and preserve ordinary Normal shooting.

### Implementation

- [x] Extend B’s paid Movement reaction to two or three groups. Keep Core’s option identities and original pool indices, including gaps. Verify each bearer and weapon, independent visibility and range counts, CP debit and target. Keep A waiting. Reject malformed offers and never create a one-rifle choice.
- [x] Show the current count and position of each bearer. Explain that Core handles the final rifle automatically if play continues. Keep submissions immediate and single. Retain receipt, refresh, private handoff and stale command guards.
- [x] Verify the two players’ histories in separate games with two and three rifles. Distinguish a new player request, a defender interruption and Core’s automatic last selection. Match that selection to the unchosen option and its own rolls. Stop before the next player decision.

### Verification

- [x] Obtain fresh CODE and requirements reviews. Run offline, launcher, Editor and Game builds, Unit and Camera, packaged Resources, Managed, Attach and default checks. Exercise the two-, three- and four-group workflows with separate 49.4.0 games. Include sparse pool indices and interrupted and automatic resolution in synthetic controls.
- [x] **P5-SNAP4-V1 — Check a pair.** Open as B in the dedicated two-rifle game. Verify positions X 1, Y 17 and X 1, Y 15.20, both showing two attacks. Check the final-rifle explanation. Refresh without submitting. Hand off privately to A, confirm A waits, then return to B.
- [x] **P5-SNAP4-V2 — Submit once.** Use the button for X 1, Y 17 once. Verify one HTTP 200 acceptance, A at 1 CP and B at 0, and no remaining B controls for the pair. Hand off to A. Check the defender offer or Shooting unit choice. Leave it unanswered. Verify both histories on close.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-remaining-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #104](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/104) uses runtime `1ac90aba786779eac6c7029662a9830ce61411fa` on Windows x64 with UE 5.8.3. Codex verified [all 1131 automated checks and both independent reviews](evidence/2026-12-20-p5pair494-native.json) on 2026-12-20 UTC. Separate games confirmed four-, three- and two-rifle choices on Core 49.4.0. An initial negative test exposed an unhandled missing die specification. The verifier now rejects incomplete rolls explicitly. The histories distinguish Core’s automatic selections from player input. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,851,953 bytes. The executable SHA-256 is `bb09b0fb330a4e44f4b307bd21a252509d98634641bb38fa88e4d6141b6f9b28`. After the [dedicated game setup](../development/p5-overwatch-remaining-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5pair494\1ac90ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP4-V1 and P5-SNAP4-V2 passed](evidence/2026-12-20-p5pair494-visible.json) using Computer Use from 13:16:57 to 13:18:30 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `1ac90ab` at checkpoint `5ee4cbc` with a separate Core 49.4.0 host. At 1201 × 721 B saw two rifles at X 1 with Y 15.20 and 17, two attacks each, five visible and respectively two and four in range. The panel explained the automatic last rifle. Refresh and a private handoff through A’s waiting view left B’s revision at 114 with zero accepted actions. One click at X 1, Y 17 advanced B to Shooting at revision 139 with HTTP 200 and one acceptance. A retained 1 CP and B had 0. Core automatically handled the last rifle. B waited with no rifle controls. A saw Choose a shooter at revision 146 and left it unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P5-SNAP3 — Choose the first rifle to resolve during Fire Overwatch

[PR #102](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/102) merged at 2026-12-20 12:21:38 UTC as `f4de3acb4c9fcbb61a11d6c23f7377524a46ad62`. Branch `codex/p5-overwatch-order-494` starts there. Continue [the four-rifle declaration](../development/p5-overwatch-volley-494.md) on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The first live declaration returned groups in pool order 1, 0, 2, 3, each labelled with a group identifier. Show which Scout will fire. Keep 49.3.0 as default and preserve ordinary Normal weapon choices.

### Implementation

- [x] Bind the four groups to B’s paid Overwatch and A’s target in Movement. Verify the finite Shooting request, per-group contribution, unique pool, bearer and weapon. Use each option’s own evidence even when options are reordered. Keep A waiting. Disable malformed four-group Snap requests.
- [x] Name the shooter, target, mode and weapon. Label each choice by position and show attack count, visible count and in-range count separately. Make immediate submission clear. Preserve the original option ID. Guard stale controls, duplicate commands and uncertain results.
- [x] Confirm the first choice through a committed same-game receipt on B’s newer revision. Check both histories for the selected group, two hit rolls on the chosen pool and the next request. Leave the three remaining groups or a defender interruption unanswered. Extend the synthetic verifier to include the complete group signature and display metadata.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and default workflows. Use separate fresh games for the Normal group, the four-rifle Snap declaration and B’s first Snap group choice.
- [x] **P5-SNAP3-V1 — Inspect the four groups.** Open as B after the four-rifle declaration. Verify four distinct positions with two attacks each, the shooter, target and separate visibility and range counts. Refresh and check that no selection was sent. Hand off privately to A, verify A waits, then return to B.
- [x] **P5-SNAP3-V2 — Resolve one group.** Choose the bearer at X 1, Y 17 with five visible and four in range. Press its submit control once. Check one HTTP 200 acceptance, no second payment, an updated request and no stale four-group controls. Hand off to A. Leave the next decision unanswered and verify both histories after closing.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-order-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #103](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/103) uses runtime `d500eccaeb219628a40e6afe9d5cdfa97c866585` on Windows x64 with UE 5.8.3. Codex verified [all 1110 automated checks and both independent reviews](evidence/2026-12-20-p5order494-native.json) on 2026-12-20 UTC. The default 49.3.0 Normal weapon order and 49.4.0 four-rifle Snap declaration passed in their own games. Both histories confirmed the selected group and two hit rolls on the intended rifle. The next request was left unanswered. No C4701 in this build log. Both reviewers requested fixes on `29f4ccc`. The client now rejects mismatched decision types and incomplete weapon signatures before enabling submission. Review of `2f0a194` added checks for stale board interaction and extra fields in Snap requests, options and descriptors. Two early setup checks stopped before group selection. Two rifles carried a benefit-of-cover rule. The client and verifier now accept that per-rifle distinction and still reject unrelated additions. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,757,233 bytes. The executable SHA-256 is `50720ba1f1e133e9f42eeae96c59d35e4e23f6d2d22190c4032562a2e6edd479`. After the [dedicated game setup](../development/p5-overwatch-order-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5order494\d500ecc\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP3-V1 and P5-SNAP3-V2 passed](evidence/2026-12-20-p5order494-visible.json) using Computer Use from 12:56:38 to 12:58:37 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `d500ecc` at checkpoint `62b62c6` with a separate Core 49.4.0 host. At 1201 × 721 B saw the shooter, target and four distinct two-attack rifle positions. Scrolling showed visible and in-range counts of 5/2, 5/4, 2/4 and 3/2 in that order. Refresh and the private handoff through A’s waiting view returned B to revision 114 with zero accepted actions. The second button selected X 1, Y 17. One click advanced B to revision 129 with HTTP 200, one acceptance, A at 1 CP and B at 0. B waited with no rifle controls. After handoff A saw Decline Stratagem Window and Command Re-roll at revision 136. Both options were left unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 15 screenshots. No owner retest is required.

## P5-SNAP2 — Choose multiple rifles for Fire Overwatch

[PR #101](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/101) merged at 2026-12-20 12:02:19 UTC as `773b6975e711f81951cb8a06fa2abdf98139a110`. Branch `codex/p5-overwatch-volley-494` starts there. Extend [the single-rifle declaration](../development/p5-overwatch-snap-494.md) for the same two Scout squads on Core **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Allow B to toggle any nonempty subset of the four offered rifles. A separate disposable game confirmed that all four lead to four attack pools and B’s choice of weapon group. Stop before answering that choice. Keep 49.3.0 as default and leave the [Normal Ranger timing issue](https://github.com/SobolGaming/Warhammer_40k_AI/issues/875) separate.

### Implementation

- [x] Preserve the paid reaction, issued target and per-copy checks. Show the selected count, allow independent toggles and review only the chosen bearers, positions and weapon copies. Support cancellation. Clear stale controls on refresh, handoff and dispatch.
- [x] Require one to four distinct eligible rifles. Send one declaration in the order Core supplied with the issued visibility key. Reject no selection, Hold fire, duplicate indices and unavailable copies. Keep single-rifle Snap and ordinary Normal behavior.
- [x] Verify the same-game committed receipt and both viewer histories. For all four rifles, verify four matching attack pools, automatic target selection, no further CP spend, B’s unanswered group request and A waiting. Do not select a group or retry a command.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline and launcher tests, Windows Editor and Game builds, Unit and Camera including every nonempty subset, Resources, Managed, Attach and default checks. Use separate fresh games for the Normal Ranger rifle, one Snap rifle and four Snap rifles.
- [x] **P5-SNAP2-V1 — Toggle and cancel.** Open as B. Check zero selected, one unavailable and no Hold fire. Select two eligible rifles, remove one and check the count. Add it back and review only the pair. Cancel with zero acceptances. Review again, hand off to A and back and check that selections and confirmation are cleared.
- [x] **P5-SNAP2-V2 — Submit a volley.** Select the four eligible rifles and review all four positions, copies and the same target. Confirm once. Check one HTTP 200 acceptance, A at 1 CP and B at 0, and four options for B. Hand off to A, verify A waits and leave the choice unanswered. Close normally and verify both histories.

Codex runs both checks in one Windows x64 game window for up to ten minutes using the [build and test procedure](../development/p5-overwatch-volley-494.md). Both block merge. Record UTC time, tester, source, Core and executable identities, observed results and private captures. No owner retest is required. Linux remains untested.

### Windows verification

[PR #102](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/102) uses runtime `221c43468e2d777abf60e178e3d6d8bcac74c8af` on Windows x64 with UE 5.8.3. Codex verified [all 1092 automated checks and both independent reviews](evidence/2026-12-20-p5volley494-native.json) on 2026-12-20 UTC. The default 49.3.0 Ranger Normal declaration and 49.4.0 single Snap rifle passed in their own games. Both histories confirmed the four-rifle Snap declaration, four pools and B’s pending group choice. The next request was left unanswered. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,496,625 bytes. The executable SHA-256 is `0d906cca59d08c57ae3f4775871d4ef28e4c60f1730acae8dff3460f8e1e2be0`. After the [dedicated game setup](../development/p5-overwatch-volley-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5volley494\221c434\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP2-V1 and P5-SNAP2-V2 passed](evidence/2026-12-20-p5volley494-visible.json) using Computer Use from 12:17:16 to 12:20:11 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `221c434` at checkpoint `f752a3b` with a separate Core 49.4.0 host. B saw zero selected, one unavailable rifle, disabled empty review and no Hold fire. The count followed 1, 2, 1 and 2. Review showed only the selected pair against A. Cancel left zero acceptances. The private handoffs hid the board, A waited and B returned without selection or confirmation. B chose copies 4, 2, 1 and 5. Review showed all four positions and distinct copies in Core order. One confirmation advanced B from revision 107 to 114 with one HTTP 200 acceptance. A retained 1 CP and B 0. B saw four group buttons with Core’s raw identifiers. A waited at revision 121 with no group controls. All four choices remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 32 screenshots. No owner retest is required.

## P5-SNAP1 — Fire one Scout rifle during Fire Overwatch

[PR #100](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/100) merged at 2026-12-20 11:39:35 UTC as `2630f8197fb4492fb0014bde92ed8c4e3e461556`. Branch `codex/p5-overwatch-snap-494` starts there. Continue [B’s paid Fire Overwatch](../development/p5-overwatch-use-494.md) on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Support one of the four eligible Scout rifles against A during Movement. The preparatory live check saw four offered Snap choices, one out of range and one accepted rifle declaration leading to A’s Shooting choice after two misses. Core rolls can change that outcome. Exclude multi-rifle declarations, empty answers, further decisions and other reactions. Keep 49.3.0 as default.

### Implementation

- [x] Bind the 49.4.0 Movement request to the verified actor, paid reaction, target, issued weapon copies and visibility evidence. Keep the ordinary Normal declaration, its existing limits and hold-fire path intact.
- [x] Show all five bearers with positions and the unavailable reason. Let B choose one offered rifle and change the selection. Review the specific copy, target and Snap Shooting mode. Cancel locally and clear stale reviews on refresh, private handoff or dispatch. Prevent empty and multiple selections.
- [x] Send a single confirmed declaration with the issued source, rifle and visibility key. Check a committed same-game receipt with a newer B revision. Preserve uncertainty without automatic retry. Verify the accepted declaration and attack pool in each player’s public history and leave the following decision unanswered.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run offline fixtures, launcher controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and default player workflows. Recheck the 49.3.0 Normal Ranger rifle and 49.4.0 paid Fire Overwatch activation. Exercise B’s Snap declaration in a fresh game.
- [x] **P5-SNAP1-V1 — Select and cancel.** Open as B. Check four eligible rifles, the unavailable fifth copy, no hold-fire control, A at 1 CP and B at 0. Select a different eligible rifle then the Scout at X 1, Y 17. Review the single rifle and target. Cancel with zero acceptances. Review again, hand off to A and back and check that B must start a fresh review.
- [x] **P5-SNAP1-V2 — Fire once.** Choose the rifle at X 1, Y 17 again. Review and confirm once. Check one HTTP 200 acceptance, no stale controls and the next decision or waiting state. Switch privately to A to inspect the other view. Leave any new decision unanswered and verify both histories.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate in a single game window for up to ten minutes. Follow the [build, launch and verification procedure](../development/p5-overwatch-snap-494.md). Record UTC time, tester, source, Core identity, executable hash, actual results and private captures. No owner verification is required. Linux remains untested.

### Windows verification

[PR #101](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/101) uses runtime `e813d64e69204f9e93bb1d853280bb893326d93e` on Windows x64 with UE 5.8.3. Codex verified [all 1082 automated checks and both independent reviews](evidence/2026-12-20-p5snap494-native.json) on 2026-12-20 UTC. The default 49.3.0 Ranger Normal declaration and 49.4.0 paid activation passed in their own games. Both histories confirmed the single Snap declaration and one attack pool. The next request was left unanswered. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,456,177 bytes. The executable SHA-256 is `d1872bf6ababe28f281d58d6291527c72ee7020b6dc79c0fb5f6a050ce0c1be2`. After the [dedicated game setup](../development/p5-overwatch-snap-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5snap494\e813d64\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-SNAP1-V1 and P5-SNAP1-V2 passed](evidence/2026-12-20-p5snap494-visible.json) using Computer Use from 11:58:31 to 12:00:58 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e813d64` at checkpoint `436ea42` with a separate Core 49.4.0 host. B saw four selectable rifles, one out of range and no Hold fire. Selecting the Scout at (1, 17) replaced (1, 15.2). Review showed one Snap copy and A’s squad. Cancel left zero acceptances. Private handoffs hid the board, A waited and B returned with a cleared selection and review. B selected (1, 17) again and confirmed once. HTTP 200 advanced B from revision 107 to 129 with one acceptance, A at 1 CP and B at 0. B waited without the old controls and A saw Choose a shooter at revision 136. That choice remained unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 24 screenshots. No owner retest is required.

## P7-WATCH2 — Delayed setup status on Core 49.4

[PR #99](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/99) merged at 2026-12-20 11:21:49 UTC as `34a5a7b6995fbec775c9a775c635d66d9ed1bb2a`. Branch `codex/p7-delayed-setup-494` starts there. Verify the [Core #870 fix](https://github.com/SobolGaming/Warhammer_40k_AI/issues/870) for setup on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. Then let a spectator check a known session’s delayed setup status through Windows Attach. Keep the existing [49.3.0 observer](../development/p7-delayed-status.md) and default profile. Exclude board and event display, tactical draws, scoring, remote access, player changes and Managed spectator launches.

The separate [two-Ranger shooting diagnostic](https://github.com/SobolGaming/Warhammer_40k_AI/issues/875#issuecomment-7885554218) received no HTTP headers in 120.01 seconds on 49.4.0. The command outcome is unknown. No retry was attempted. Keep the second rifle deferred and proceed with the independent spectator work.

### Implementation

- [x] Test the setup reveal with A choosing first and with B choosing first in fresh games. Compare each player’s and the delayed spectator’s independent snapshots and histories through reserves. Reject premature disclosure, leaks on later reads or retroactive history changes. End before deployment.
- [x] After the setup proof passes, support read-only delayed metadata for created and active setup on the exact 49.4.0 pair. Reject mixed identities, regressions and unsupported states. Keep credentials isolated, IDs masked and player controls absent. Retain the 49.3.0 observer and both player profiles.

### Verification

- [x] Obtain independent CODE and requirements reviews. Run fixture and launcher controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and default player regressions. Verify the disclosure proof, both native observer profiles, connection failure privacy and normal host shutdown.
- [x] **P7-WATCH2-V1 — Open.** In a compact window check the delayed, read-only mode. Enter the prepared active ID, check masking and open. Match the setup status and revision to the delayed viewer. Check that private choices, orders, handoff and board controls are absent.
- [x] **P7-WATCH2-V2 — Refresh and exit.** Refresh once. Verify unchanged status and revision, no player controls and no mission data. Close normally. Compare both player snapshots and the delayed status with the baselines for both games. Confirm the separately owned host survives until stopped by its owner.

Codex runs both merge-blocking checks on the Windows x64 Development package with one visible game for up to ten minutes. Follow the [preparation, build and launch instructions](../development/p7-delayed-setup-494.md). Record UTC time, tester, source, executable hash, exact Core, observations and private capture location. No owner verification is required. Linux remains untested.

### Windows verification

[PR #100](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/100) uses runtime `a01509029223c8d964688778498c12a8f72f1c5a` on Windows x64 with UE 5.8.3. Codex verified [all 1071 automated checks and both independent reviews](evidence/2026-12-20-p7status494-native.json) on 2026-12-20 UTC. Core 49.4.0 passed both secondary choice orders at `1e5a9f7` before client support was enabled. Review found an active setup could appear to return to created. The client now rejects that transition even after failed reads. The final run repeated both orders with extra pre-reveal checks for the other player. The counts include the two final disclosure games, two native observer profiles and both simulated connection failures with log inspection. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 995,030,193 bytes. The executable SHA-256 is `74b9dacc418d701760dd174069c3423f4a6031019f622e09e9d06f1efa609747`. After the [dedicated game setup](../development/p7-delayed-setup-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7status494\a015090\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

The initial supervisor check omitted the version and stopped before launch because the 49.3.0 default rejected the 49.4.0 checkout. The host stopped normally. Codex retained that blocked attempt and used fresh games with the correct explicit supervisor version. The client and package were unchanged.

[P7-WATCH2-V1 and P7-WATCH2-V2 passed](evidence/2026-12-20-p7status494-visible.json) using Computer Use from 11:37:35 to 11:38:21 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `a015090` at checkpoint `c1a0517` with a separate Core 49.4.0 host. At 1201 × 721 the read-only delayed spectator screen masked the supplied ID. Open showed active setup at spectator revision 8, matching the preparation receipt. Refresh kept revision 8 with no board, cards, player details, orders or handoff controls. Close exited the game. Neither private session ID appeared in the game log. Both players’ projections and the delayed metadata matched each game’s baseline. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 6 screenshots. No owner retest is required.

## P4-CH2 — Decline an optional Charge Move

[PR #98](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/98) merged at 2026-12-20 10:57:40 UTC as `390a24ff1737386c081101da7b6555a9c14a5311`. Branch `codex/p4-charge-decline-494` starts there. Test the [Core #867 fix](https://github.com/SobolGaming/Warhammer_40k_AI/issues/867) on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e` in the two-vehicle game. Let B decline an explicitly optional [Charge Move](../development/p4-charge-move.md) after choosing A as the target. Keep the ordinary path editor on both profiles. Exclude mandatory moves, multiple targets, other reactions and submitting the next decision.

### Implementation

- [x] Offer the separate decline only for the exact 49.4.0 request with no required target, the selected enemy, both public models, B as actor and a current viewer revision. Preserve the restriction on 49.3.0.
- [x] Review the unit, target and consequence. Cancel locally and allow a path instead. Invalidate stale controls on refresh, handoff or dispatch. Confirm once with the issued identities and no path witness. Check the receipt. Retain the command on uncertainty.
- [x] Check both viewer histories for one decline, no move, no Fights First from the charge and an unanswered round-two Blessings choice for A. Verify unchanged models, wounds and CP.

### Verification

- [x] Obtain fresh CODE and requirements reviews. Run fixture and launcher controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach, default version, the regular 49.3.0 Charge Move and the dedicated 49.4.0 Charge Move test.
- [x] **P4-CH2-V1 — Inspect and cancel.** Open as B. Inspect the target and move limit. Review declining, check the consequence, then cancel. Verify the original path editor, zero acceptances, two vehicles and 2 CP each. Hand off privately to A and back and check the pending confirmation is gone.
- [x] **P4-CH2-V2 — Decline once.** Review and confirm the decline once. Wait for HTTP 200 and one acceptance. Verify B waits with no old controls, the vehicles have stayed in place and both players have 2 CP. Hand off to A. Inspect the new Blessings decision without answering it. Verify both histories and normal host cleanup.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate, one visible game for up to ten minutes. Follow the [build, launch and verification procedure](../development/p4-charge-decline-494.md). Record the time, tester, source, Core identity, executable hash, results and private captures. No owner judgment is required. Linux remains untested.

### Windows verification

[PR #99](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/99) uses runtime `bbf60946bfadbedb87dc0fc4703a58a55e2efe2b` on Windows x64 with UE 5.8.3. Codex verified [all 1035 automated checks and both independent reviews](evidence/2026-12-20-p4ch494-native.json) on 2026-12-20 UTC. Both initial reviews suggested aligning the synthetic path label with Core. The fixture now checks both published labels and rejects mismatches. A fresh 49.3.0 game confirmed the existing Charge path. The 49.4.0 live test verified B’s optional Charge Move decline. Both players’ histories showed no move and no Fights First from this charge. A’s round-two Blessings decision was left unanswered. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 994,988,721 bytes. The executable SHA-256 is `667e41c504c33f85e676068d27764338f6b5e63c18f673babe37ca62d20c6b61`. After the [dedicated game setup](../development/p4-charge-decline-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4ch494\bbf6094\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4-CH2-V1 and P4-CH2-V2 passed](evidence/2026-12-20-p4ch494-visible.json) using Computer Use from 11:18:22 to 11:20:31 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `bbf6094` at checkpoint `cd78887` with a separate Core 49.4.0 host. At 1201 × 721, B’s path editor showed the charging vehicle, A’s committed target and a 7.00-inch limit. Review explained staying in place without Fights First. Cancel restored the editor at zero acceptances. Both handoffs hid the board. A waited and B returned with no pending confirmation. B reviewed again and confirmed once. HTTP 200 and one acceptance led to Command with B waiting. The inspector showed both vehicles still in place with 24 of 24 wounds and the HUD showed 2 CP each. The private handoff opened A’s Blessings options, including No Blessing, with none selected. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-OWUSE494 — Review and use Fire Overwatch

[PR #97](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/97) merged at 2026-12-20 10:32:31 UTC as `4c8211c6fee5996f2ff89968635610e984f1c2f7`. Branch `codex/p5-overwatch-use-494` starts there. On **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e` let B propose a visible friendly Scout unit for [Fire Overwatch](../development/p5-overwatch-494.md) at the end of A’s Movement. Keep decline available. Exclude multiple shooter choices, other costs, submitting the resulting shooting declaration, other reactions and changing the default version.

### Implementation

- [x] Show B the proposed shooter and 1 CP cost for the two Scout squads. The offer does not list eligible shooters. Use B’s visible rules unit identity and explicitly leave legality to Core. Require the verified profile, matching catalog and context, B’s current player revision and balance of 1 CP. Preserve the earlier diagnostic.
- [x] Review and cancel locally. Confirm once against Core’s original offer. Invalidate old controls on refresh, handoff or dispatch. Check the game and advanced viewer revision on acceptance. Preserve the exact command on uncertainty.
- [x] Verify one accepted proposal, debit and use in each public history. Check the out-of-phase shooting request belongs to B, the models stay in place, B has 0 CP left and A keeps 1 CP.

### Verification

- [x] Obtain fresh CODE and requirements reviews. Run fixtures and launcher tests, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach, default version, the 49.4 Fire Overwatch decline, a paid Counteroffensive regression and the dedicated paid Fire Overwatch workflow.
- [x] **P5-OWUSE494-V1 — Review without spending.** Open as B. Inspect the proposed shooter, Core validation notice and cost. Review and cancel. Check unchanged balances and acceptance count. Hand off privately to A. Check A cannot use B’s controls. Return to B and check confirmation requires another review.
- [x] **P5-OWUSE494-V2 — Confirm once.** Review again, confirm once and wait for HTTP 200 and one acceptance. Verify B has 0 CP and A has 1. Check both squads remain, the reaction is gone and B has a new declaration request. Leave it unanswered. Verify both histories and normal host cleanup.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate, one visible game for up to ten minutes. Follow the [build, launch and verification procedure](../development/p5-overwatch-use-494.md). Record the time, tester, source, Core identity, executable hash, results and private captures. No owner judgment is required. Linux remains untested.

### Windows verification

[PR #98](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/98) uses runtime `acf2df25636ee8014cfd89bd00e0f93e456df5a2` on Windows x64 with UE 5.8.3. Codex verified [all 1027 automated checks and both independent reviews](evidence/2026-12-20-p5owuse494-native.json) on 2026-12-20 UTC. The Unreal test verified one confirmed use of Fire Overwatch. Both viewers saw one spend and use and the subsequent request. A separate 49.4.0 decline left both balances intact. One Counteroffensive setup ended before the offer when B rolled 2 for the Charge. That game remains untested. A fresh game verified the shared code with a paid Counteroffensive. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 994,694,833 bytes. The executable SHA-256 is `4701e9cdab072688b1248e2235062d295a211ffb19cf8a8be89b7171e6400d93`. After the [dedicated game setup](../development/p5-overwatch-use-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5owuse494\acf2df2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-OWUSE494-V1 and P5-OWUSE494-V2 passed](evidence/2026-12-20-p5owuse494-visible.json) using Computer Use from 10:54:53 to 10:56:33 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `acf2df2` at checkpoint `2f50f47` with a separate Core 49.4.0 host. At 1201 × 721, B saw the proposed Scout squad, 1 CP cost and notice that Core checks eligibility. Cancel restored both choices at revision 98 with one CP each and zero acceptances. A second review cleared on handoff. Both privacy screens concealed the game. A could only wait. B needed a fresh review. B confirmed once. HTTP 200 and one acceptance advanced B’s revision to 107. A kept 1 CP and B had 0. Ten models remained placed and four unplaced. The inspector identified models from both squads. The reaction controls disappeared and the HUD reported the pending shooting declaration during Movement. It remained read-only and unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 17 screenshots. No owner retest is required.

## P5-COUSE494 — Review and use Counteroffensive

[PR #96](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/96) merged at 2026-12-20 09:18:46 UTC as `aaa5b8664d2d1a7961c5bcb83b0c115c6117465e`. Branch `codex/p5-counteroffensive-use-494` starts there. On **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e` add a deliberate paid response to the [two-vehicle Fight offer](../development/p5-counteroffensive-494.md). Keep declining available. Exclude different costs, alternative targets, submitting the resulting melee declaration, other reactions and changing the default version.

### Implementation

- [x] On A’s current issued response to B’s completed Fight activation, show the sole eligible Lord of Skulls and the 2 CP cost. Restrict the paid choice to the verified Core profile, visible target, catalog, matching context, A’s balance of 2 CP and current player revision. Keep the earlier diagnostic separate.
- [x] Require review and explicit confirmation. Cancel without a command. Invalidate old controls on a new projection, handoff or dispatch. Bind the unit to Core’s original proposal, send one command, check the game and advanced viewer revision on acceptance and preserve the exact command on uncertainty.
- [x] Verify both public histories independently for one accepted proposal, one spend and one use, A’s interrupt activation and the next melee declaration. A has 0 CP left and B keeps 2. Neither model moves or suffers additional wounds.

### Verification

- [x] Obtain fresh CODE and requirements reviews. Run fixtures and launcher tests, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach, default version, the 49.4 decline regression and the dedicated paid response workflow.
- [x] **P5-COUSE494-V1 — Review without spending.** Open as A. Inspect the eligible unit and price. Review and cancel, then verify no CP or acceptance changed. Hand off privately and check B cannot see A’s controls. Return to A and check confirmation requires another review.
- [x] **P5-COUSE494-V2 — Confirm once.** Review again, confirm one use, and wait for HTTP 200 and one acceptance. Verify A has 0 CP and B has 2. Check both vehicles remain, the old choice is gone and Core requests the next declaration. Leave it unanswered. Verify both histories and normal host cleanup.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate, one visible game for up to ten minutes. Follow the [build, launch and verification procedure](../development/p5-counteroffensive-use-494.md). Record the time, tester, source, Core identity, executable hash, results and private captures. No owner judgment is required. Linux remains untested.

### Windows verification

[PR #97](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/97) uses runtime `76f1ae69ce51254b0142fc0bfd7a58d31ffed84d` on Windows x64 with UE 5.8.3. Codex verified [all 1017 automated checks and both independent reviews](evidence/2026-12-20-p5couse494-native.json) on 2026-12-20 UTC. The first candidate `5ffbb53` failed on opening the live offer before sending a command. It equated the viewer’s catalog record with the public rule source. The client now uses Core’s viewer-scoped record ID and separately verifies the rule source. Tests reject raw or malformed IDs, wrong source, balance, descriptor and policy. The repaired Unreal test verified one confirmed Counteroffensive. Both viewers saw one spend and use and the subsequent request. A separate 49.4.0 decline left both balances intact. No C4701 in this build log. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 994,537,649 bytes. The executable SHA-256 is `893d2d9ae516bab45a0d1b384b1ce7dd975114bb19fc0f78aac165ab783dbab4`. After the [dedicated game setup](../development/p5-counteroffensive-use-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5couse494\76f1ae6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-COUSE494-V1 and P5-COUSE494-V2 passed](evidence/2026-12-20-p5couse494-visible.json) using Computer Use from 10:28:50 to 10:31:13 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `76f1ae6` at checkpoint `7bd3c37` with a separate Core 49.4.0 host. At 1201 × 721, A saw both vehicles, B’s Fight phase, the eligible Lord and the 2 CP cost. Cancel restored both actions at revision 461 with zero acceptances and 2 CP each. Handing off during a second review hid the board and session. B could only wait. Returning privately to A restored the original choice without confirmation. A reviewed again and confirmed once. The controls cleared during dispatch. HTTP 200 and one acceptance advanced A’s revision to 469. A had 0 CP and B retained 2. The inspector showed 18 of 24 wounds for A and 24 of 24 for B. The new melee declaration offered Strike and Sweep. Neither was selected. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-CO494 — Decline Counteroffensive and return to Fight

[PR #95](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/95) merged at 2026-12-20 08:34:03 UTC as `8ee4d86a3ad486e07a964adf376ded37425f60cd`. Branch `codex/p5-counteroffensive-494` starts there. Exercise [Core’s fix for #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868) on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The existing 49.3.0 [diagnostic result](../development/p5-counteroffensive.md) stays tied to the old pin. Exclude accepting a target, other reactions, Charge, spectators and default promotion. On 2026-12-20 [Core main at 155da9e](https://github.com/SobolGaming/Warhammer_40k_AI/commit/155da9edf6ee77b64ec2a54c3256bfd7633f7c0c) was one commit ahead. It touched the Cavalcade comparison, fixture, performance assessment and policy test only. Keep the verified runtime pin.

### Implementation

- [x] Offer a normal decline only to the current responder at the reviewed Fight window after the enemy unit has fought. Show the eligible unit and published CP cost. Require both updated 49.4.0 schema references, the original binding identifiers, a declinable proposal and an exact game, actor, request and revision. Keep other or malformed requests read-only.
- [x] Send one existing single-key decline on deliberate input. Retire only after a matched acceptance for the verified game with a newer player revision, then refresh the current viewer. Preserve the original command and HTTP diagnostic on uncertainty. Hide stale controls and retain the 49.3.0 diagnostic behavior.
- [x] Prepare a disposable two-player game and verify both independent public histories for exactly one decline, no use or CP spend, unchanged positions and wounds and A’s unanswered Remaining Combats choice.

### Verification

- [x] Obtain fresh CODE and requirements reviews, run fixture and launcher checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed and Attach. Run the dedicated live 49.4.0 decline test and verify both players. Retain coverage for the earlier diagnostic.
- [x] **P5-CO494-V1 — Inspect the offer.** Open as A after B’s Sweep. Check B remains active, A sees one ordinary decline, an eligible unit and the 2 CP cost. Refresh, hand off privately to B and verify B waits. Return to A and check the offer persists without an HTTP error forecast.
- [x] **P5-CO494-V2 — Decline once.** Decline once as A. Expect HTTP 200 and one acceptance. Check both sides keep 2 CP, vehicle poses and wounds stay fixed and the decline disappears. Leave A’s next Fight activation unanswered. Verify both histories and normal host cleanup.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate, one visible game for up to ten minutes. Follow the [prerequisites, complete build, copy, launch and evidence procedure](../development/p5-counteroffensive-494.md). Record UTC date, tester, source, Core identity, executable hash, results and private evidence. No owner judgment is required. Linux remains untested.

### Windows verification

[PR #96](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/96) uses runtime `861dfeb9e331f48644a773db512dd5dc92afa1ec` on Windows x64 with UE 5.8.3. Codex verified [all 1006 automated checks and both independent reviews](evidence/2026-12-20-p5co494-native.json) on 2026-12-20 UTC. An earlier rehearsal failed the event check during setup, before the decline. A single cursor could outlive [Core’s retention window](https://github.com/SobolGaming/Warhammer_40k_AI/blob/743670faed17002c2dfbb846c682e4aa34f8c23e/src/warhammer40k_core/adapters/server_sync.py#L230-L244). The reason code was unavailable. The revised verifier joins consecutive segments from each player throughout the Sweep. The Unreal test verified A’s Counteroffensive decline on 49.4.0 and both players’ subsequent views. The first 49.3.0 preparation ended with A destroyed before any offer. That game is untested. The separate 49.3.0 diagnostic on a fresh game reproduced HTTP 400 with the original decision unchanged. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 994,275,505 bytes. The executable SHA-256 is `aaadadbf5ee36377acc6986a3d0ea1f9b2337ab87e9fe7a0cc08b1f2afde8632`. After the [dedicated game setup](../development/p5-counteroffensive-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5co494\861dfeb\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-CO494-V1 and P5-CO494-V2 passed](evidence/2026-12-20-p5co494-visible.json) using Computer Use from 09:15:45 to 09:17:34 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `861dfeb` at checkpoint `61201f5` with a separate Core 49.4.0 host. A saw B’s Fight phase, the sole eligible Lord of Skulls, the 2 CP cost and one ordinary decline without a 49.3 warning. Refresh and both private handoffs preserved the offer at A’s revision 448 with zero acceptances. Both handoff screens hid the board. B could only wait. One decline cleared the controls while awaiting Core. HTTP 200, one acceptance and revision 454 followed. The inspector showed unchanged positions and wounds, with A at 14 of 24 and B at 24 of 24. Both retained 2 CP. A’s Remaining Combats choice highlighted the correct model and stayed unanswered. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P5-OW494 — Decline Fire Overwatch and continue to Shooting

[PR #94](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/94) merged at 2026-12-20 08:08:58 UTC as `3227d7e3efd6bc97048b123324998e9114ce13ce`. Branch `codex/p5-overwatch-494` starts there. Exercise [Core’s fix for #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868) on **49.4.0** at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The existing 49.3.0 [diagnostic result](../development/p4-overwatch-decline.md) stays tied to the old pin. Exclude accepting a target, Counteroffensive, Charge, spectators and default promotion.

### Implementation

- [x] Offer a normal decline only to the current responder at the reviewed end-of-Movement window. Require both updated 49.4.0 schema references, the original binding identifiers, a declinable proposal and an exact game, actor, request and revision. Keep other or malformed requests read-only.
- [x] Send one existing single-key decline on deliberate input. Retire only after a matched acceptance, then refresh the current viewer. Preserve the original command and HTTP diagnostic on uncertainty. Hide stale controls and retain the 49.3.0 diagnostic behavior.
- [x] Prepare a disposable two-player game and verify both independent public histories for exactly one decline, no use or CP spend, unchanged models and A’s unanswered Shooting choice.

### Verification

- [x] Obtain fresh CODE and requirements reviews, run fixture and launcher checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed and Attach. Run the dedicated live 49.4.0 decline test and verify both players. Retain coverage for the earlier diagnostic.
- [x] **P5-OW494-V1 — Inspect the offer.** Open the prepared game as A and verify ten placed and four unplaced models. Hand off through the blank privacy screen. Check B sees one ordinary decline, refresh and verify the offer persists without a 49.3.0 error forecast.
- [x] **P5-OW494-V2 — Decline once.** Click once as B. Expect HTTP 200, one new acceptance, no CP change, no moved models and no repeat action. Hand back privately to A and check the Shooting unit choice. Leave it unanswered. Verify both public histories and normal server cleanup.

Codex runs both merge-blocking checks on the Windows x64 packaged candidate, one visible game for up to ten minutes. Follow the [prerequisites, complete build, copy, launch and evidence procedure](../development/p5-overwatch-494.md). Record UTC date, tester, source, Core identity, executable hash, results and private evidence. No owner judgment is required. Linux remains untested.

### Windows verification

[PR #95](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/95) uses runtime `fd362e6689697ade75d4bb4d1b8e84e0b5c512e6` on Windows x64 with UE 5.8.3. Codex verified [all 994 automated checks and both independent reviews](evidence/2026-12-20-p5ow494-native.json) on 2026-12-20 UTC. A pre-implementation API rehearsal accepted the decline, but both histories lacked the extra proximity event expected by the draft verifier. That check failed. A fresh session verified the nine actual public events for both players after correction. Review found that a wrong game ID or unchanged player revision could count as a decline. The repaired build rejects both receipts, keeps the exact command and accepts a matching larger advance. A second review caught retirement on a recorded rejection. An intermediate Unit run failed to open its synthetic game. Scoped test credentials fixed that setup. A matched HTTP 422 now shows the rejection, retains the command and blocks retry and refresh. Close and reopen the session to inspect the current decision. The Unreal test verified B’s decline on 49.4.0 and both players’ subsequent views. The separate 49.3.0 diagnostic reproduced HTTP 400 with the original decision unchanged. Existing E02 C4701 warning repeated. Linux remains untested.

### Verified Windows copy

The whole Windows x64 Development package has 50 files and 994,149,041 bytes. The executable SHA-256 is `98ff2796f17ad5221834336fc057a9784a0e4786ae55ec87740a44d33c4f0d7f`. After the [dedicated game setup](../development/p5-overwatch-494.md#dedicated-game) in the two terminals, substitute this command for the final two lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5ow494\fd362e6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5-OW494-V1 and P5-OW494-V2 passed](evidence/2026-12-20-p5ow494-visible.json) using Computer Use from 08:31:54 to 08:32:59 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `fd362e6` at checkpoint `f7fa330` with a separate Core 49.4.0 host. A waited in Movement with ten placed and four unplaced models. The privacy screen hid the board and session. B saw a single Decline Fire Overwatch button, no error prediction and a clear notice that target selection was unavailable. Refresh kept B at revision 95 with zero acceptances. One click returned HTTP 200 and one acceptance. B waited in Shooting at revision 104. Each player kept 1 CP, model positions stayed fixed and the decline disappeared. After the second privacy screen A saw the five-model CORE Intercessor-like Infantry and Complete Shooting Phase at revision 111. Neither was selected. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P10-C494 — Choose an exact Core build for player sessions

[PR #93](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/93) merged at 2026-12-20 07:51:44 UTC as `d15ea3d136956b6dd8e78c01388f1ee4888a5f25`. Branch `codex/p10-core494-client` starts there. Extend the [host profiles](../development/p10-core494-runtime.md) to player sessions. Use [49.4.0 at 743670f](https://github.com/SobolGaming/Warhammer_40k_AI/commit/743670faed17002c2dfbb846c682e4aa34f8c23e) explicitly. Omission keeps 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep earlier proof executables and sessions bound to their original versions.

### Implementation

- [x] Forward explicit 49.4.0 selection through the Windows interactive and package-test launchers and the Python launcher. Preserve legacy invocations. Reject invalid or repeated native selectors before traffic. Leave delayed spectator on 49.3.0 Attach only.
- [x] Bind each native session to one version and build pair. Enforce it on creation, player metadata across handoff and reopen, command receipts and reconciliation. Fail closed on malformed, mixed or unexpected identities. Retain the original command on uncertainty and prevent duplicate submission.
- [x] Reuse the identical creation fixture with fresh private randomness. Keep 49.3.0 diagnostic declines isolated. Leave 49.4.0 parameterized stratagem targets read-only pending dedicated adaptation. Exclude new gameplay, remote hosting and default promotion.

### Verification

- [x] Run fresh CODE and requirements reviews, launcher and fixture controls, Windows Editor and Game builds, Unit and Camera including cross-version and selector failures, copied resources, 49.4.0 Managed and Attach create/reopen/handoff workflows and a default 49.3.0 regression.
- [x] **P10-C494-V1 — Managed 49.4.0.** Create a fresh game, inspect the public roster and first option, submit one fixed choice, refresh and hand off privately. Verify B can act and the owned server closes normally.
- [x] **P10-C494-V2 — Attach 49.4.0.** Create on a separate server, hand off before answering and verify B cannot submit for A. Hand back, refresh, verify A’s original choice, close and check that the server survives until its owner stops it.
- [x] **P10-C494-V3 — Default 49.3.0.** Omit the version argument. Create once, verify the first decision and successful refresh without answering, then close. Confirm the original build and normal cleanup.

Codex runs the three merge-blocking graphical checks in separate Windows x64 packaged launches, one at a time for up to ten minutes each. Use the [full prerequisites, compile, copy, launch and evidence instructions](../development/p10-core494-client.md). Record UTC date, tester, exact package and Core identities, visible outcomes and private reports. No new visual decision or owner-only step is required. Linux remains untested.

### Windows verification

[PR #94](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/94) uses runtime `61246ab3832208229779933dca17f47a0b64b186` on Windows x64 with UE 5.8.3. Codex verified [all 982 automated checks and both independent reviews](evidence/2026-12-20-client494-native.json) on 2026-12-20 UTC. The first reviews passed at `91f5ac4`. After those reviews the Python launcher gained a guard against repeated version arguments and the startup notes were clarified. The new candidate was rebuilt and reviewed again. Both 49.4.0 launch modes and default 49.3.0 passed creation, reopen and handoff. Linux remains untested. Track two existing limitations for P7 recovery. The receipt check could compare the returned game ID in addition to the command, session, viewer and build. The projection used after a repeated deployment HTTP 422 has no version fields and cannot independently attest the service build.

### Verified Windows copy

The whole Development package has 50 files and 994,003,633 bytes. The executable SHA-256 is `665185fe1e2ffb16dad883bf582a9f40855c48f7a07ecc70a40d3303e9a5cf71`. On this machine the [verified launch commands](../development/p10-core494-client.md#verified-windows-copy) below use the actual copied executable.

**V1** Managed 49.4.0

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.4.0 -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

**V2** Attach 49.4.0 with the separate server already running

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.4.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

**V3** Managed default

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\client494\61246ab\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged result

Codex verified [all three graphical checks](evidence/2026-12-20-client494-visible.json) on 2026-12-20 UTC with Computer Use, Windows x64 runtime `61246ab` and launch checkpoint `5b9fba8`. The evidence records each run, its Core build, timings, package hash, private reports and 19 screenshots.

- **V1** On 49.4.0 Managed, A inspected the public armies and 14 unplaced models and chose Assassination and Bring It Down once. A’s revision advanced from 9 to 11 with HTTP 200 and one acceptance. Refresh preserved the selection and the hidden pending decision. Handoff hid the previous screen. B saw four choices and no disclosure of A’s selection.
- **V2** On 49.4.0 Attach, A handed off without acting. Both privacy screens hid the session. B waited without submission controls. Returning to A and refreshing restored the same four choices at A’s revision 9 with zero acceptances.
- **V3** With no selector the owned host ran 49.3.0. A created once and refreshed. HTTP 200, revision 9, all four secondary choices and zero accepted decisions persisted.

All three games and launchers exited normally. The attached host stayed healthy after client exit. All servers stopped normally via their own receipts. No owner retest is required.

## P10-R494 — Prepare Core 49.4.0 separately

[PR #92](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/92) merged at 2026-12-20 07:46:08 UTC as `b6b3f7b1417a113fbe0b54a7ae3a5d62d515aea3`. Branch `codex/p10-core494-runtime` starts there. The [Core 49.4.0 comparison and test guide](../development/p10-core494-runtime.md) covers eight commits after 49.3.0. Pin the next integration target at [`743670f`](https://github.com/SobolGaming/Warhammer_40k_AI/commit/743670faed17002c2dfbb846c682e4aa34f8c23e). Keep client sessions, packages and all existing proofs on their original builds.

### Implementation

- [x] Add 49.4.0 only to the explicit Windows preparation and standalone development server profiles, with a separate checkout, runtime, install receipt and verified build. Leave the sibling untouched.
- [x] Preserve defaults, earlier proof profiles and the client launchers. Reject 49.4.0 delayed spectators. Attach checks catalog access and cannot attest a running server’s build.
- [x] Record contract and capability changes. Keep client adaptation, game actions and delayed reveal checks in subsequent PRs.

### Verification

- [x] Obtain fresh independent CODE and requirements reviews on the frozen implementation. Run launcher, credential, runtime profile, package guard, stop, spectator and Python controls including unsupported client selections and wrong provenance.
- [x] Prepare and verify the 3,512-resource Python 3.14 installation, clean source and unchanged reference. Check Managed readiness, non-owning Attach, survival and normal owner shutdown.
- [x] **P10-R494-V1 — Check the existing default.** Codex runs one packaged Windows x64 game for up to ten minutes on the new scripts with the unchanged PR #92 executable from `3699249`. Follow the [full setup, command and evidence steps](../development/p10-core494-runtime.md#p10-r494-v1--check-the-existing-default) below the host checks. Omit the version switch. Click Create a game once, let startup finish, verify the first issued player choice, close and check the owned 49.3.0 receipt. This blocks merge and requires no owner design review. It covers only the default path.

### Ordered follow-ups

1. **P10-C494** adds explicit player selection to both launchers, package tests and the native client. Bind creation, metadata, command receipts and recovery to one exact pair, reject mixed identities and retain 49.3.0 as the default. Verify both directions and reuse the identical creation bytes with a fresh private seed.
2. **P5** verifies the corrected stratagem descriptor, decline and target submission in separate increments, then the optional Charge Move decline. Reproduce each fix against the selected runtime before retiring its UI restriction. Preserve the earlier HTTP 400 results. Retest [the Normal shooting timeout](https://github.com/SobolGaming/Warhammer_40k_AI/issues/875) separately before enabling a second Ranger rifle. Two independent 49.3.0 games exceeded 120 s and 300 s. The latter received no headers. Both outcomes are unknown and neither command was retried.
3. **P7** verifies delayed secondary visibility independently before broadening spectator support. **P10** tracks the new faction content and public choices in the linked comparison. Change the default only after reviewing affected client paths and retaining exact-version access to historical sessions. Linux execution remains deferred until a native machine is available.

### Windows verification

[PR #93](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/93) used scripts at `f5716be9435f27af74b24d50906bc0d53fb51689` with 49.4.0 at `743670faed17002c2dfbb846c682e4aa34f8c23e`. The first preparation stopped at the path guard because the default Python path traversed a junction. The guide now resolves the physical interpreter path. With that correction Codex verified the installed Python 3.14 package, source identity, Managed readiness, Attach health and non-ownership, host survival and normal owner shutdown on 2026-12-20 UTC. [All 744 offline checks and both source reviews passed](evidence/2026-12-20-core494-native.json). Client gameplay on 49.4.0 remains pending.

### Packaged result

[P10-R494-V1 passed](evidence/2026-12-20-core494-visible.json). Codex used Computer Use at 07:50:14–07:51:00 UTC on 2026-12-20, script checkpoint `a67cb96`, unchanged Windows x64 Game `3699249` (SHA-256 `7abc9e81126e13e92bc82ee9b5be35938b6ce33a9a6bf85d245dddf38d31a2a8`) and default Core 49.3.0 at `c343c5b`. One click created the game. A saw four secondary mission choices, the public rosters and 14 unplaced models. Refresh retained revision 9, HTTP 200 and zero accepted choices. The first decision stayed unanswered. The game, launcher and owned server exited normally. The evidence links the private records and 5 captures. No owner retest is required.

## P6-HUD2 — Keep the Action panel stable during path review

[PR #91](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/91) merged at 2026-12-20 07:24:04 UTC as `92303c796375b03c3fff129ca5ee5ee5fe4d3abe`. Branch `codex/p6-compact-actions` starts there. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. [P4-FURY2](#p4-fury2--move-the-forgefiend-toward-the-selected-surge-target) exposed a layout problem. Returning from a long review to a shorter editor at 1201 × 721 could move the Review button under a stationary pointer.

### Implementation

- [x] Reserve the Action panel’s scrollbar width when content fits. Preserve the active scrolling behavior and the approved HUD design. Leave other panels unchanged.
- [x] Verify consistent layout width as content switches between fitting and overflowing. Keep panel wheel events separate from camera zoom.
- [x] Preserve the separation between reviewing, editing and explicitly confirming the path. Keep session, submission and Core handling unchanged.

### Verification

- [x] Run fresh CODE and requirements reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated `Warhammer.LiveCore.Shooting.FurySurgeSession` test.
- [x] **P6-HUD2-V1 — Keep Review draft stable after editing.** Open the prepared session in a 1201 × 721 window. Hand off to B, choose the Rangers and enter the straight Surge. Review and scroll to Edit draft. Check the board camera stays put. After editing, sample at least three idle frames over several seconds to compare wrapping, scrollbar and button position. Verify one click restores the same preview without resizing or submitting.
- [x] **P6-HUD2-V2 — Confirm without resizing.** Scroll to Confirm Surge and submit once. Expect HTTP 200, two total acceptances and one moved Forgefiend at the reviewed pose. Check for no preview, five stationary Rangers, A at 2 CP and B at 1 CP. Leave B’s Movement choice unanswered, hand back privately and verify A cannot act.

Codex runs both merge-blocking checks in one visible packaged Windows x64 game for up to ten minutes. Follow [the complete setup, launch and verification procedure](../development/p6-compact-actions.md) and record the UTC date, tester, source, package, Core, results and private captures. No new design decision or owner retest is required.

### Windows checks on 2026-12-20

[PR #92](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/92) uses runtime `3699249737c38c35e0d01cd0cfd48c3871d4d876` on Windows x64 with UE 5.8.3 and Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. Codex verified the copied package and [all 941 automated checks and both source reviews](evidence/2026-12-20-p6compact-native.json).  PASS - both players confirm B's target, one 5-inch Surge and B's unanswered Movement choice. Other resolutions, accessibility settings, unrelated panels and Linux remain unverified in this slice.

### Verified Windows copy

The Windows x64 Development Game built from `3699249` has 50 files (993,906,865 bytes). The nested executable SHA-256 is `7abc9e81126e13e92bc82ee9b5be35938b6ce33a9a6bf85d245dddf38d31a2a8`. On this workstation, start Core and prepare a fresh disposable game using the [two-terminal setup](../development/p6-compact-actions.md#dedicated-game). Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6compact\3699249\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P6-HUD2-V1 and P6-HUD2-V2 passed](evidence/2026-12-20-p6compact-visible.json) using Computer Use from 07:42:25 to 07:45:10 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `3699249` at checkpoint `e8e082a` with a separate Core 49.3.0 host. At 1201 × 721, A waited and B refreshed the five-inch Surge offer. B chose the Rangers once. At B revision 158 and one acceptance, the editor retained X 36, Y 58 and facing 180° after Edit draft. Three stationary-pointer captures over 7.6 seconds showed the same wrapping, scrollbar and Review draft position near (98, 645). One click restored the same pink preview without submitting. Panel scrolling including at the lower limit left the board camera unchanged. Without resizing, B confirmed once and saw HTTP 200, revision 214, two acceptances, A at 2 CP and B at 1 CP. Inspection showed the Forgefiend at (36, 58, 0) facing 180° after one five-inch move. The preview cleared and the five Rangers stayed put. B left the sole Movement choice unanswered. The private handoff hid the session and A could only wait. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P4-BF3 — Move five Rangers under Swift as the Wind

[PR #90](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/90) merged at 2026-12-20 07:09:26 UTC as `8d7ad3a7299dbb596a61dd1c730a1993998271c7`. Branch `codex/p4-swift-as-the-wind` starts there. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Extend [Battle Focus](../development/p4-battle-focus.md) to a Normal Move with the second grant. Leave Advance, other unit configurations, maximum distance and the Overwatch response outside this milestone.

### Implementation

- [x] Let A choose Swift for one Battle Focus token and see the 2-inch bonus through phase end. Keep Flitting Shadows distinct. Require the current actor, issued grant, original movement action, board and five eligible Ranger models. Withhold contradictory offers.
- [x] Support five direct paths. Review and edit the endpoints together, then explicitly confirm one Normal Move. Clear stale drafts on refresh, handoff or submission. Core resolves legality and movement.
- [x] Check each player’s history for the Swift selection, token cost, time-limited effect, five paths, stationary Forgefiend, unchanged CP and VP and B’s unbound Fire Overwatch offer.

### Verification

- [x] Run independent CODE and requirements reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated `Warhammer.LiveCore.Shooting.SwiftSession` test.
- [x] **P4SWIFT-V1 — Choose Swift as the Wind.** Open as A and check both grants and decline, prices, effects and unchanged options after refresh. Verify B cannot act after private handoff. Return to A and select Swift once. Expect HTTP 200, one acceptance, unchanged poses and the five Ranger rows with the bonus.
- [x] **P4SWIFT-V2 — Review the five paths.** Add 0.25 inch to each Ranger’s X and preserve Y and facing. Review, edit and review again. Confirm once. Expect HTTP 200, two total acceptances and only the five Rangers moved. Inspect a moved Ranger. Check A waits, each side has 1 CP and 0 VP and the preview clears. Pass privately to B and leave Fire Overwatch unanswered.

Codex runs both required checks on the frozen Windows x64 package in one visible game for up to ten minutes. Follow [the build, Core setup, launch and endpoint instructions](../development/p4-swift-as-the-wind.md). Record UTC date, tester, source, package, Core, private captures and results before merge. No owner decision is required.

### Windows checks on 2026-12-20

[PR #91](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/91) uses runtime `fa7595732923f1a6be82494d3f539e07d71b8dad` on Windows x64 with UE 5.8.3 and Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. Codex verified the copied package and [all 940 automated checks and both source reviews](evidence/2026-12-20-p4swift-native.json). The reproduction guide now expects 204 Unit and Camera tests, including the two new Swift cases. The test runner checked the actual set of names. PASS - both histories confirm one Swift token, five Ranger paths and B's unanswered Fire Overwatch. Advance, other unit configurations, maximum movement distance, resolving Fire Overwatch and Linux remain unverified.

### Verified Windows copy

The Windows x64 Development Game built from `fa75957` has 50 files (993,842,865 bytes). The nested executable SHA-256 is `de2d35397aff4ca096010f41856ebc101ff152763c4b569595c9a756331b6d2a`. On this workstation, start Core and prepare a fresh disposable game using the [two-terminal setup](../development/p4-swift-as-the-wind.md#dedicated-game). Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4swift\fa75957\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4SWIFT-V1 and P4SWIFT-V2 passed](evidence/2026-12-20-p4swift-visible.json) using Computer Use from 07:19:10 to 07:23:10 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `fa75957` at checkpoint `b671764` with a separate Core 49.3.0 host. At revision 74 A saw both grants, the one-token cost and decline. Refresh kept revision 74 and zero acceptances. The curtain hid the board and B could not act. After handing back to A, one Swift selection gave HTTP 200 and one acceptance at revision 78, five path rows, a 2-inch bonus through phase end and no Flitting Shadows effect or waypoint controls. Positions and balances were unchanged. All five endpoints added 0.25 inch to X, preserving Y and facing. The five pink markers cleared on Edit, the entries remained and review restored the preview. One confirmation gave HTTP 200 and two acceptances at A’s revision 85. The preview cleared, the Forgefiend stayed put, and inspection showed the first Ranger at (3.75, 58). Each player kept 1 CP and 0 VP. A waited while B’s private view showed Fire Overwatch with the existing target and decline limitations. No response was sent. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 45 screenshots. No owner retest is required.

## P4-FURY2 — Move the Forgefiend toward the selected Surge target

[PR #89](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/89) merged at 2026-12-20 06:50:39 UTC as `03097a0b1d28f2aebfa4703a58cb42a0bb087337`. Branch `codex/p4-forgefiend-surge` starts there. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Start after [Goaded to Fury](../development/p4-goaded-to-fury.md) costs B 1 CP. Limit this increment to one oval Forgefiend moving directly toward A’s five Rangers. Other Surge sources, multiple targets or moving models, waypoints and the following Movement action stay out of scope.

### Implementation

- [x] Keep B’s target selection separate from the path submission. Bind the path to Core’s issued choice, actor, model, board, target, allowance and current request. Withhold inconsistent offers and preserve other movement workflows.
- [x] Show the starting pose and target. Let B enter and review one direct destination and facing, edit the advisory preview and explicitly confirm one `surge_move`. Clear stale drafts and picks on refresh, handoff and submission. Core alone validates the path.
- [x] Verify both player histories, the two decisions, the moved Forgefiend, five stationary Rangers, unchanged wounds and VP, both CP gains and B’s unanswered `select_movement_unit` through the public API.

### Verification

- [x] Run both independent source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated `Warhammer.LiveCore.Shooting.FurySurgeSession` test.
- [x] **P4SURGEPATH-V1 — Choose the Rangers.** Open as A and check that A waits without controls. Hand off privately to B. Refresh and verify the Ranger target, 1–6 inch allowance and B’s 0 CP. Choose the target once. Expect HTTP 200, one acceptance, no movement and the oval editor at X 41, Y 58, facing 180°.
- [x] **P4SURGEPATH-V2 — Review and confirm the Surge.** Enter X 41 minus the rolled distance, Y 58 and facing 180°. Review, edit and review again. Confirm once. Check HTTP 200, two total acceptances, only the Forgefiend moved, no preview, A at 2 CP and B at 1 CP. Leave B’s sole Forgefiend choice in Movement unanswered. Hand back privately and check A has no controls.

Codex runs the frozen branch candidate in one visible packaged Windows x64 game for up to ten minutes. Follow [the complete build, Core preparation and launch procedure](../development/p4-forgefiend-surge.md) and record the UTC date, tester, source, package, Core, results and private captures. Both screen checks block merge. No owner decision is required.

### Windows checks on 2026-12-20

[PR #90](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/90) uses runtime `91f84f5c9f775d48dca386d14d07e830ffb91f9f` on Windows x64 with UE 5.8.3 and Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. Codex verified the copied package and [all 931 automated checks and both source reviews](evidence/2026-12-20-p4surgepath-native.json).  PASS - both players confirm B's target, one 3-inch Surge and B's unanswered Movement choice. Tied targets, other units, flight, waypoints, further Movement actions and Linux remain unverified.

### Verified Windows copy

The Windows x64 Development Game built from `91f84f5` has 50 files (993,764,529 bytes). The nested executable SHA-256 is `a37488035b5f18ca05b06d17bb9a7913e7a742261fee3b1dcd4da5d039d52065`. On this workstation, start Core and prepare a fresh disposable game using the [two-terminal setup](../development/p4-forgefiend-surge.md#dedicated-game). Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4surgepath\91f84f5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4SURGEPATH-V1 and P4SURGEPATH-V2 passed](evidence/2026-12-20-p4surgepath-visible.json) using Computer Use from 07:05:11 to 07:08:02 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `91f84f5` at checkpoint `392f623` with a separate Core 49.3.0 host. A had no response controls and the handoff hid the board. Refresh kept B’s 5-inch offer toward the Rangers at revision 147 with zero acceptances, A at 1 CP and B at 0 CP. Selecting the target once returned HTTP 200 at revision 150 with one acceptance, unchanged models and balances, and a direct oval editor starting at (41, 58) facing 180°. No Stay or waypoint controls appeared. The preview showed a straight path and a pink oval at (36, 58) facing 180° beside the unmoved model. Editing cleared the preview and kept the fields. At a 1201 × 721 window the Review button shifted vertically after editing and two clicks missed it. Resizing to 1177 × 709 stabilized the panel for the second review. Track the compact layout under P6. One confirmation returned HTTP 200 at B’s revision 206 with two acceptances. The preview cleared. Inspection confirmed the reviewed pose and 12 of 12 wounds. The five Rangers stayed put. B left the sole Forgefiend Movement choice unanswered with A at 2 CP and B at 1 CP. After the privacy curtain A saw the same board and balances without B’s controls. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 32 screenshots. No owner retest is required.

## P4-FURY1 — Pay for Goaded to Fury and show the next Surge choice

[PR #88](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/88) merged at 2026-12-19 20:12:51 UTC as `c921641c477e39a8247b6f0a5354eb645f23c72c`. Branch `codex/p4-goaded-to-fury` starts there. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Expose B’s paid reaction after [A’s Ranger rifle](../development/p5-ranger-rifle.md) fires at the Forgefiend. Keep the new presentation to this five-Ranger and one-Forgefiend case and preserve unrelated choices. Stop before selecting a Surge target or submitting a path.

### Implementation

- [x] Bind the Goaded to Fury offer to B, the affected unit, the shooting context, the legal actions and the quoted command point cost. Keep the choice private to the actor. Withhold unsupported or inconsistent offers.
- [x] Show B the price and both issued choices. Submit one original choice, use Core’s command point ledger and display the next decision’s Surge distance and target.
- [x] Clear stale state on refresh, payment and handoff. Verify both players’ histories, the debit and unchanged positions through the public API.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live payment check. Verify the successor and stop before moving.
- [x] **P4FURY-V1 — Inspect B’s reaction.** Open as A and check that A cannot pay. Hand off privately. Check B’s unit, 1 CP price and both options through Refresh.
- [x] **P4FURY-V2 — Pay once and inspect the offer.** Check HTTP 200, one acceptance, a newer revision, one debit and the next Surge distance and target. Leave the decision unanswered. Hand back privately and confirm A cannot act.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-goaded-to-fury.md). One visible game at a time for up to ten minutes. Both screen checks block merge. No owner decision is required.

### Windows checks on 2026-12-20

[PR #89](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/89) uses runtime `e8ab9cd0051a48cf44261b46f6b3130f0f5092dd` on Windows x64 with UE 5.8.3 and Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. Codex verified the copied package and [all 921 automated checks and both source reviews](evidence/2026-12-20-p4fury-native.json). Early attempts stopped before payment on optional attacker reactions and an absent event alias. Review repairs covered broken membership, contradictory shooting history, a mismatched grant recipient and an incomplete option list. One managed startup was blocked by an active diagnostic host. The unchanged package passed in isolation and the final build passed again. Additional checks bind each reaction to the same attack sequence in that viewer’s history and require the reviewed grant and matching unit and model cards. PASS - both players confirm one 1 CP spend, six unchanged models and an unanswered 1-inch Surge. Decline, target selection, movement, alternative participants and Linux remain unverified in this milestone.

### Verified Windows copy

The Windows x64 Development Game built from `e8ab9cd` has 50 files (993,546,417 bytes). The nested executable SHA-256 is `ce31a036b617adab7b19db5f188283bf701b77d662363c65c6a806cca2caf139`. On this workstation, start Core and prepare a fresh disposable game using the [two-terminal setup](../development/p4-goaded-to-fury.md#dedicated-game). Use this absolute command in place of the final two launcher lines in terminal 2. Launch once.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4fury\e8ab9cd\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4FURY-V1 and P4FURY-V2 passed](evidence/2026-12-20-p4fury-visible.json) using Computer Use from 06:46:49 to 06:49:44 UTC on 2026-12-20. Codex launched the Windows x64 copy built from `e8ab9cd` at checkpoint `ccbf0c6` with a separate Core 49.3.0 host. At revision 123 A could see the board but had no response controls. The private handoff hid the board. B saw the Rangers shooter, Forgefiend target, 1 CP price and separate decline and payment buttons. Refresh kept both players at 1 CP with zero accepted actions. One payment cleared the controls while syncing. HTTP 200 at revision 130 showed one accepted action, A at 1 CP and B at 0 CP. All six models stayed put, including the Forgefiend at (41, 58). Core offered a 5-inch Surge towards the Rangers. B left it unanswered and A had no response controls after the private handoff. Both public histories passed verification. The game and launcher exited normally. The host survived the client and stopped normally. The linked evidence indexes the private reports and 17 screenshots. No owner retest is required.

## P5-SH11 — Declare one Ranger long rifle

[PR #87](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/87) merged at 2026-12-19 19:53:32 UTC as `79a615b245d73a432bd1c1c4288b92e7ce693641`. [PR #88](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/88) starts there on `codex/p5-ranger-rifle`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` and the [Flitting Shadows](../development/p4-flitting-shadows.md) sequence in a fresh game. One Ranger now has a clear firing lane. A diagnostic on this placement returned Normal shooting in under nine seconds. The older 120-second timeout on a different board remains unresolved. This slice ends at the initial hit re-roll offer. Multiple eligible squad weapons, additional target units, resolving the attack and Surge remain separate.

### Implementation

- [x] Present ten physical weapons for a five-Ranger unit when Core offers exactly one eligible long rifle against one Forgefiend. Distinguish the models and identify the nine unavailable weapons. Preserve the existing single-model declarations and holding fire.
- [x] Review the shooter, exact weapon copy, Normal mode and target. Invalidate stale reviews, including after Refresh or handoff. Submit one reviewed declaration using Core’s shooter, profile and target. Never calculate eligibility, hits or damage locally.
- [x] Check both player histories, the declaration and attack pool, unchanged model rows and CP, and A’s following unanswered Command Re-roll offer.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live declaration test.
- [x] **P5RIFLE-V1 — Inspect the Ranger weapons.** Check the one eligible rifle, nine out-of-range weapons, the shooter and target. Cancel both the shot and hold-fire reviews without submitting. Refresh and hand off privately to B and back. B must have no declaration controls.
- [x] **P5RIFLE-V2 — Declare one rifle.** Review the same rifle again and confirm once. Check HTTP 200, one acceptance, a newer revision and the unanswered hit re-roll offer. Verify both histories, all six poses and CP.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p5-ranger-rifle.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

On `fb50218` Core accepted the shot but the verifier expected the candidate’s zero modifier on the resulting attack. Core applies Heavy during declaration for this short move (`shooting_declaration_validation.py` and `shooting_targeting.py`). The corrected verifier checks the exact modifier record. The client now also names the supported Ranger case on unsupported offers. Codex verified runtime `ea77181759603017b551ab5cab282b60a5276b21` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [902 checks and both source reviews](evidence/2026-12-19-p5rifle-native.json) passed. The incremental build repeated C4701 in E02WorldInputTests.cpp. The earlier build also warned in E02WorldProofGameMode.cpp. No change to E02 in this PR. Both histories confirmed one Ranger long rifle against the Forgefiend, the +1 Heavy modifier from Core, unchanged model rows and CP and A’s unanswered hit re-roll offer. The dedicated host exited normally in 2.88 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Multiple eligible squad weapons, other target units, attack resolution and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `ea77181` has 50 files (993,169,073 bytes). The nested executable SHA-256 is `9fd5668ad830921525f2b4af19359573ad99b74134a6bc80ddc86251153abb3d`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-ranger-rifle.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5rifle\ea77181\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5RIFLE-V1 and P5RIFLE-V2 passed](evidence/2026-12-19-p5rifle-visible.json) using Computer Use from 20:09:20 to 20:11:42 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `ea77181` at checkpoint `47aef28` with a separate Core 49.3.0 host. In the compact window I checked the five model IDs, one eligible long rifle against the Forgefiend and nine out-of-range weapons. Cancelling both reviews and refreshing kept revision 102 with zero acceptances. The privacy curtain hid both handoffs and B had no shooting controls. After returning to A I confirmed the same Ranger, Normal mode, target and weapon copy. One click on Confirm shot cleared the controls during synchronization. HTTP 200 at revision 112 showed one acceptance, 1 CP and 0 VP per player. I left Command Re-roll and Decline Stratagem Window unanswered. Both histories identified the offer as the hit roll. The game and launcher exited normally. Both histories confirmed the one Ranger rifle, unchanged poses and CP. The host survived the client and stopped normally. The linked evidence indexes the private reports and 23 screenshots. No owner retest is required.

## P4-BF2 — Move five Rangers under Flitting Shadows

[PR #86](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/86) merged at 2026-12-19 19:31:41 UTC as `bb6d597a15d3c618d18071698f69bcf54b0aec4d`. [PR #87](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/87) starts there on `codex/p4-flitting-shadows`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue from the [Battle Focus choice](../development/p4-battle-focus.md). End at the shooting unit choice. A separate diagnostic reached that choice and selected A’s Rangers, then timed out waiting 120 seconds for the Normal shooting command. Its outcome is unknown. Do not retry that command. Further shooting, other grants and Surge need separate evidence.

### Implementation

- [x] Open the existing path editor for a matching Flitting Shadows Normal Move for five Rangers. Bind it to the original action and current request, player, grant, unit and board. Keep Swift as the Wind and mismatched grants unavailable for path editing.
- [x] Edit five individual direct paths and review them together. Discard stale drafts. Send only Core’s required path fields without copying any grant into the submission.
- [x] Check each player’s history, the new Ranger positions, the unchanged opposing model and the next shooting unit choice. Core owns legality, ordering and spend.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live path test.
- [x] **P4FLITTING-V1 — Review granted movement.** Confirm Flitting Shadows, five models, Refresh and the private handoff to B and back. B must have no path controls.
- [x] **P4FLITTING-V2 — Move all five Rangers.** Move each Ranger 0.25 inches along positive X. Review all paths, submit once and check HTTP 200, one acceptance, a newer revision and A’s Outcast Ambush offer. Decline that separate offer once. Check HTTP 200, two total acceptances and a further revision. Leave A’s shooting unit choice unanswered. Verify both histories and all six poses.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-flitting-shadows.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The recovery control in `f62894b` chose an unplaced reserve, leaving its board unchanged. The repaired test explicitly rotates a placed opponent and checks that the board digest changes before exercising recovery. Codex verified runtime `537c426e077d7e99f12019f707862c3fe86598a6` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [887 checks and both source reviews](evidence/2026-12-19-p4flitting-native.json) passed. No C4701 warnings in this incremental build. The earlier full build warned in unchanged E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. Both histories confirmed one move with five paths, a separate Outcast Ambush decline, the unchanged opposing model and A’s pending shooting choice. The dedicated host exited normally in 2.31 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Swift as the Wind paths, other grants, further shooting and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `537c426` has 50 files (992,912,561 bytes). The nested executable SHA-256 is `6cf24ef2ef73d93349dac8af6ea04ed8600e95f608e3d206543c52abb4d7e25b`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-flitting-shadows.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4flitting\537c426\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4FLITTING-V1 and P4FLITTING-V2 passed](evidence/2026-12-19-p4flitting-visible.json) using Computer Use from 19:49:28 to 19:52:32 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `537c426` at checkpoint `0c1e8c4` with a separate Core 49.3.0 host. At revision 78 A saw the five-model Flitting Shadows editor with zero acceptances after Refresh. Both handoffs hid the board and B had no path controls. I entered the five destinations at X +0.25 inches with Y and facing unchanged, reviewed each row and saw five pink previews. One confirmation cleared the draft and showed HTTP 200 at revision 90 with one acceptance and Outcast Ambush available. I declined that window once. HTTP 200 at revision 93 showed two total acceptances and A’s unanswered choice of the Rangers or completing Shooting. Both players kept 1 CP and 0 VP. The game and launcher exited normally. Both histories confirmed the five Ranger paths and the unchanged opposing model. The host survived the client and stopped normally. The linked evidence indexes the private reports and 42 screenshots. No owner retest is required.

## P4-BF1 — Choose a Battle Focus grant for the Rangers

[PR #85](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/85) merged at 2026-12-19 19:02:12 UTC as `79cb09bb6250c49a9e4dd93d26a809820676650b`. [PR #86](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/86) starts there on `codex/p4-battle-focus`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. A two-Forgefiend diagnostic stopped at Fire Overwatch before Shooting. [Core #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868) tracks the parameterized stratagem gap. Use the public Battle Focus route for A’s Rangers. Scope ends at the path request. Subsequent movement, shooting, Surge and other grant uses need separate checks.

### Implementation

- [x] Bind the offered Normal Move grants to the current actor, unit, phase and original action. Preserve both issued grants and the decline choice. Hide mismatched details and prevent stale submission.
- [x] Show the quoted Battle Focus token cost and effects for Flitting Shadows and Swift as the Wind. Use Core’s choices. Keep unsupported paths unavailable.
- [x] Refresh and hand off without carrying choices over to a different player. Check both player histories, the one selected grant and the five original positions after submission.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated grant check. Verify the selected grant in the successor request.
- [x] **P4FOCUS-V1 — Inspect the Battle Focus choices.** Check both named grants, token cost and effects and the decline option as A. Refresh and hand off privately to B and back. Check B cannot respond.
- [x] **P4FOCUS-V2 — Choose Flitting Shadows.** Confirm one acceptance, HTTP 200 and a newer revision leading to a path for the same five Rangers. Verify unchanged positions. Leave the path unanswered.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-battle-focus.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Source review of `d61457a` found that conflicting action copies could leave raw buttons active and that other Aeldari units could lose valid choices. The repaired reader checks the action and every grant copy before preserving other units’ finite controls. Controls cover matching and mixed Advance and Fall Back, other units, stale replay and restored Normal Move. Review of `12ee2dc` then found that ten Rangers, flight and a leader’s optional refund roll needed the existing finite controls. Synthetic cases now check all three, including conflicting copies. Review of `ea5b96f` found an attached formation could still lose its choices. The client now matches the rules unit to the individual component cards using each model’s public links. A synthetic Wayleaper and bodyguard exercise the combined choice and both stale links. Codex verified runtime `98a72104ba1af8650a35f2d81b980ec0e046835b` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [870 checks and both source reviews](evidence/2026-12-19-p4focus-native.json) passed. No C4701 warnings in this incremental build. E02 remains unchanged. A chose Flitting Shadows once. Both histories confirmed the pending path and unchanged positions. The dedicated host exited normally in 2.17 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Swift as the Wind and decline submissions, moving the Rangers, other grants and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `98a7210` has 50 files (992,691,889 bytes). The nested executable SHA-256 is `3228c82d1e10b0d525993c49338aa2c02058c414c005769b7c0f3e64d66d115f`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-battle-focus.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4focus\98a7210\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4FOCUS-V1 and P4FOCUS-V2 passed](evidence/2026-12-19-p4focus-visible.json) using Computer Use from 19:29:28 to 19:30:36 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `98a7210` at checkpoint `897a318` with a separate Core 49.3.0 host. At 1201×721 A saw the Rangers’ Normal Move, one token for either grant, the Fire Overwatch restriction through turn end, two extra inches through phase end for Swift as the Wind and the decline option. The roster confirmed five Rangers and one opposing Forgefiend. Refresh retained revision 74 and zero acceptances. The curtain concealed both handoffs and B saw no response controls. Returning to A restored all three choices. One click on Flitting Shadows cleared the controls while syncing. A’s revision advanced from 74 to 78, HTTP 200 with one acceptance. Core requested the matching Ranger paths. Both histories confirmed one token spent and all six positions unchanged. The paths remained unanswered. The game and launcher exited normally. Both histories verified a single grant and no movement. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P3-OBJ1 — Inspect objective markers on hover

[PR #84](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/84) merged at 2026-12-19 18:49:01 UTC as `9e3df379a1be77571052f5a763e4073f0b18b50f`. [PR #85](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/85) starts there on `codex/p3-objective-hover`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Extend the public marker layer with the role already used by Arcade. Reuse the hover card. Leave objective control, range overlays, scoring, placement and terrain queries separate.

### Implementation

- [x] Preserve the public objective identity, role, position and diameter. Validate the data. Avoid inferring control or scoring.
- [x] Identify a visible gold marker under the cursor. Preserve model priority, selection and board input. Keep the card local and clear stale details across refresh, handoff and HUD entry.
- [x] Check distinct central markers on both views of the oval fixture and leave the pending Movement choice unanswered.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live oval inspection test. Check both public views for unchanged models and decisions.
- [x] **P3OBJECTIVE-V1 — Inspect two markers.** Compare both central IDs, roles, coordinates and diameters with the public layout. Keep the Forgefiend highlighted and verify that the card clears on HUD entry.
- [x] **P3OBJECTIVE-V2 — Verify viewer isolation.** Refresh, hand off privately to B and inspect an objective and a model. Return to A with the same choice, same revision and zero accepted commands.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p3-objective-hover.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `2d7067ad5839a896cdb833895cdb043164eb5e22` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [857 checks and both source reviews](evidence/2026-12-19-p3objective-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Both players inspected the central objective markers. The original Movement request and public poses stayed unchanged. The dedicated host exited normally in 1.09 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. The live fixture covers one tournament layout. Native Linux remains untested.

### Verified Windows copy

The tested Windows x64 Development Game at `2d7067a` has 50 files (992,267,441 bytes). The nested executable SHA-256 is `19b4a6f76f5c7117c3f6ed8882fb0512c7550f8a7559834d41d2498383276b64`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-objective-hover.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3objective\2d7067a\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3OBJECTIVE-V1 and P3OBJECTIVE-V2 passed](evidence/2026-12-19-p3objective-visible.json) using Computer Use from 18:57:18 to 19:00:48 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `2d7067a` at checkpoint `f05e01d` with a separate Core 49.3.0 host. Player A, compact 1201x721. Focused Forgefiend and opened Roster. Upper central-south at (20.300,24.250,0) and lower central-north at (23.700,35.750,0) showed complete marker IDs, central role and 1.575 in diameter. Roster and inspector retained Forgefiend selection. Entering HUD cleared hover and Refresh cleared selection at revision 71. Private handoff concealed board. Waiting B inspected both central markers then Lord of Skulls at (40,57.4,0) belonging to B. Handed back behind curtain to A's original Movement choice with no card or selection, rev 71 / accepted 0 / HTTP 200. Both views and models unchanged at shutdown. The game and launcher exited normally. Both views confirmed the original revision, unchanged decision and both poses. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P7-WATCH1 — Watch delayed session status without player controls

[PR #83](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/83) merged at 2026-12-19 18:28:19 UTC as `6bdf4a6a1f0c7c0d084c7d3cb39989d95db0467f`. [PR #84](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/84) starts there on `codex/p7-delayed-status`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Only watch delayed metadata for a known ID on the trusted local reference server. [Core #870](https://github.com/SobolGaming/Warhammer_40k_AI/issues/870) tracks secondary mission visibility for a full spectator view. Source review raised a question about handling unbound viewers. No live disclosure is claimed. Leave board access, networking, player reconnect and persistence separate.

### Implementation

- [x] Add a Windows Attach launch mode for Core 49.3.0. Probe the catalog using the registered spectator role, isolate the child from player and administrator credentials and restore the parent environment. Preserve ordinary launch behavior.
- [x] Open only a known session as a delayed spectator. Request metadata alone. Check the session, game, build, scope, permission flags, delay, status and viewer revision. Keep all player HUD, command and handoff paths out of the observer.
- [x] Display delayed session state, stage and viewer revision. Clear stale details on refresh, failure and shutdown. Reject stale responses and mismatched roles. Leave private data and arbitrary server text out of the display.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated native check for delayed created and active states in setup. Check both player views and delayed metadata remain unchanged.
- [x] **P7WATCH-V1 — Open delayed status.** Check the compact packaged client, delay label, masked entry, active setup and the spectator revision. Check no player or gameplay controls.
- [x] **P7WATCH-V2 — Refresh and close.** Check the original revision after Refresh and continued absence of gameplay controls. Close, verify both sessions and check that the attached host survived.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p7-delayed-status.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both reviewers of `32bd924` found that UE can log full session URLs during connection failures. Follow-up review of `1bc0cd1` found a potential proxy route despite using a local endpoint. Both spectator launch paths enforce Unreal’s direct loopback setting before dispatch. No live disclosure was observed. Code review of `b1b2163` prompted regression checks for active snapshots after invalid and unsupported actions. The observer accepts those public states without displaying messages or payloads. The dedicated observer now caps HTTP logs at errors through shutdown. A real refused connection with synthetic values left neither identifier nor credential in the log or test report. Codex verified runtime `487cade491210e88b1febe6f20db2d30facd0cb1` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [855 checks and both source reviews](evidence/2026-12-19-p7watch-native.json) passed. The first build emitted existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The incremental builds passed without those warnings. The observer read delayed created and active setup states in separate games and refreshed both. Each viewer kept its original revision. The dedicated host exited normally in 0.70 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Local development Attach only. No spectator board, remote host, persistence or Linux verification.

### Verified Windows copy

The tested Windows x64 Development Game at `487cade` has 50 files (992,161,457 bytes). The nested executable SHA-256 is `c650fbb1490c4870dcd467a34d1e9f71aaaa9b16a55de99d1060cc8bd04bc674`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p7-delayed-status.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -DelayedSpectator -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p7watch\487cade\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P7WATCH-V1 and P7WATCH-V2 passed](evidence/2026-12-19-p7watch-visible.json) using Computer Use from 18:47:20 to 18:48:01 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `487cade` at checkpoint `3ba6c78` with a separate Core 49.3.0 host. At 1201 × 721 the observer labeled the view read-only and one visible boundary behind. Open was disabled until entry, which masked the ID. Opening showed active, setup and spectator revision 8 as expected. There were no player, board, order, handoff or mission details. Refresh preserved revision 8. The maximized view also showed only session status, stage and spectator revision with Refresh and Close. Clicking Close ended the client. Both delayed snapshots and player views were unchanged. The game and launcher exited normally. The setup verifier checked both games after the observer closed. The host survived the client and stopped normally. The linked evidence indexes the private reports and 7 screenshots. No owner retest is required.

## P5-SH10 — Read the first D3 attack count at the re-roll window

[PR #82](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/82) merged at 2026-12-19 18:11:47 UTC as `9360a32c0f96411463b9a55f526438a4a89bebb1`. [PR #83](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/83) starts there on `codex/p5-d3-attack-count`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. P5-SH9 ended with two generic choices. Give the acting player the missing die and price before deciding. Stop before choosing either option. Leave expenditure, replacements and later pools for separate checks.

### Implementation

- [x] Recognize the initial single unmodified D3 attack count from a matching Shooting opportunity. Bind the actor, affected shooter, game, roll, scope and offered choices. Withhold extra detail for inconsistent data.
- [x] Show the affected unit, die face, pending total and quoted cost to the actor. Preserve 2D6 presentation and the original controls. Keep the number of attacks distinct from the pending roll.
- [x] Clear the roll while refreshing or handing off. Verify the initial pool corresponds to the first of the two declared cannons through public history.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live check. Check the two original histories, unchanged projections and unanswered decision.
- [x] **P5D3-V1 — Inspect the first attack count.** Open as A. Check the Forgefiend, D3 face, total, 1 CP offer and both choices through Refresh. Compare with Core.
- [x] **P5D3-V2 — Check the handoff.** Verify the two privacy curtains, B waiting without A’s panel and the original roll on return to A. Leave both options untouched. Check zero acceptances.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p5-d3-attack-count.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Source review of `ef9709b` found that D3 details could appear with a missing or conflicting session game ID or a zero window revision. The repaired reader requires the exact game and the original revision 1, with controls for both mismatches and both original choices intact. Codex verified runtime `7ced130bbd8b5be3be18428bce5e35ac7662a5dc` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [796 checks and both source reviews](evidence/2026-12-19-p5d3-native.json) passed. The incremental build succeeded without C4701 warnings. E02 remains unchanged. A saw the first single D3 and issued 1 CP price through refresh and a round trip to B. Both histories stayed unchanged. The dedicated host exited normally in 1.50 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Spending or declining, further pools, subsequent die and result variants and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `7ced130` has 50 files (991,531,185 bytes). The nested executable SHA-256 is `4e54ae1f1747de4d2f65beeca7e48f1a9c47c29da9e2a852d6906447d813ab2d`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-d3-attack-count.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5d3\7ced130\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5D3-V1 and P5D3-V2 passed](evidence/2026-12-19-p5d3-visible.json) using Computer Use from 18:26:00 to 18:27:38 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `7ced130` at checkpoint `57a56b5` with a separate Core 49.3.0 host. At 1201 × 721 A saw the Forgefiend’s D3 face 1, pending total 1, offered cost 1 CP and both original choices at revision 110. Refresh preserved those values and zero acceptances. The independent Core check confirmed the same die, total and price. Both handoff curtains hid the roll and board. B saw a waiting message with no roll controls. Returning to A restored the unanswered offer at revision 110. Both players still had 1 CP and 0 VP with no submissions. The game and launcher exited normally. Both views retained the original roll and request. The host survived the client and stopped normally. The linked evidence indexes the private reports and 10 screenshots. No owner retest is required.

## P4-MV6 — Review and submit a Normal Move for one model on an ellipse

[PR #81](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/81) merged at 2026-12-19 18:00:46 UTC as `ec91eb08dc0f093c0ff050842be071da4e99277a`. [PR #82](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/82) starts there on `codex/p4-oval-normal-move`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Limit this extension to one placed, centered oval model on a direct ground path with an ordinary Normal Move. Leave oval Advance, multi-model hulls, special grants, arrivals, flight and waypoints separate.

### Implementation

- [x] Bind the issued path request, game and viewer, ordinary unit membership, oval support, current board and start pose. Keep unsupported forms read-only and reject stale drafts.
- [x] Show the dimensions and start, review the oval destination and path, and allow edits without submission. Keep existing circular and rectangular editors intact.
- [x] Confirm one witness with the original start and entered destination. Check Core’s authoritative move and stop at the next shooting unit selection.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live test. Check the accepted path and both projected vehicles in each player’s view.
- [x] **P4OVALMV-V1 — Review the oval destination.** Open as A, refresh, verify private handoff and B’s waiting view, then return. Review X 17.5, Y 58, facing 0°, edit and review again. Check the pink ellipse, amber path and zero submissions.
- [x] **P4OVALMV-V2 — Submit the path once.** Confirm once. Check HTTP 200, one acceptance, newer revision, a cleared preview, A’s moved vehicle and unchanged B. Check the next decision, verify both players and close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-oval-normal-move.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `59a7b8acd4bbfd2f315b19a8d6d2ff390621557b` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [786 checks and both source reviews](evidence/2026-12-19-p4ovalmv-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A moved a single oval vehicle along X by 6 inches with one Normal Move. Both players retained B’s original pose and saw the next shooting decision. The dedicated host exited normally in 1.38 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Other movement variants for oval models, multi-model oval moves, waypoints on oval models and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `59a7b8a` has 50 files (991,427,249 bytes). The nested executable SHA-256 is `a2827f9bfc1a7ef61ef44dd4e419791c2f68c50a41ec36790e6485c17d1bf3ba`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-oval-normal-move.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4ovalmv\59a7b8a\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4OVALMV-V1 and P4OVALMV-V2 passed](evidence/2026-12-19-p4ovalmv-visible.json) using Computer Use from 18:08:58 to 18:11:05 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `59a7b8a` at checkpoint `c90d938` with a separate Core 49.3.0 host. At revision 80 A refreshed and handed off privately to B, who had no path controls. On return A reviewed the 4.724 × 3.622 inch ellipse from (11.5, 58) to (17.5, 58), facing 0°. Edit cleared the pink oval and amber path, retained the fields and allowed a second review with zero acceptances. In the 1201 × 721 window A scrolled to Confirm Normal Move and pressed it once. Core returned HTTP 200 and one acceptance at revision 90. The preview cleared and A could choose the Forgefiend or end Shooting. Both viewers saw the new position. B waited without A’s controls and inspected the unchanged rectangle at (40, 57.4), facing 180°. The game and launcher exited normally. Both views confirmed the new pose and Shooting selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 27 screenshots. No owner retest is required.

## P3-SEL5 — Show the full model identifier in the inspector

[PR #80](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/80) merged at 2026-12-19 17:46:01 UTC as `3f432ededc1dfd42b58940ef89b0c8171a102d94`. [PR #81](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/81) starts there on `codex/p3-inspector-id`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Resolve the clipped model ID observed in [P3-OVAL1](evidence/2026-12-19-p3oval-visible.json). Limit this change to the inspector text. Preserve the approved HUD.

### Implementation

- [x] Allow long unbroken identifiers to wrap within the available inspector width. Preserve the exact model ID, owner, pose, support and wounds.
- [x] Keep roster and board selection, scroll access, refresh and handoff intact. Leave A’s Movement choice unanswered.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live oval inspection test. Check both public views for unchanged models and decisions.
- [x] **P3INSPECTOR-V1 — Read both model IDs.** Check both complete identifiers in the compact inspector. Compare with the issued IDs. Confirm zero accepted commands.
- [x] **P3INSPECTOR-V2 — Read the same IDs in the sidebar.** Hand off to B privately. Maximize and read both full identifiers, details and poses. Verify refresh, handback and the unchanged choice.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p3-inspector-id.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `e663f7a03c499811803bc29cdc8ae65d6b1c58d4` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [773 checks and both source reviews](evidence/2026-12-19-p3inspector-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Both players inspected the two placed vehicles. The original Movement request and public poses stayed unchanged. The dedicated host exited normally in 1.12 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. The live fixture covers two issued identifiers. Native Linux remains untested.

### Verified Windows copy

The tested Windows x64 Development Game at `e663f7a` has 50 files (991,419,569 bytes). The nested executable SHA-256 is `f122541cfdce412fa5c26a7c4da646e3261356b525877e177659dbba898a5fbc`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-inspector-id.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3inspector\e663f7a\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3INSPECTOR-V1 and P3INSPECTOR-V2 passed](evidence/2026-12-19-p3inspector-visible.json) using Computer Use from 17:53:19 to 18:00:07 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `e663f7a` at checkpoint `d3e807b` with a separate Core 49.3.0 host. In the compact 1201 × 721 window A could read both IDs through the final 001. Both matched hover. Scrolling showed the owners, poses, supports and wounds. Neither selection submitted a command. B saw no action for A. At 3840 × 2088 the board pick and roster pick showed the same full IDs wrapped in the sidebar with positions (11.5, 58, 0) and (40, 57.4, 0) facing 0° and 180°. Refresh cleared the selection. A returned through the privacy screen to the original Forgefiend choice at revision 71. A second game checked scrolling in the maximized sidebar for both models. The game and launcher exited normally on both runs. Both views confirmed the original revision, unchanged decision and both poses. The host survived the client and stopped normally. The linked evidence indexes the private reports and 34 screenshots. No owner retest is required.

## P2-OPENB — Open an existing local session directly as Player B

[PR #79](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/79) merged at 2026-12-19 17:35:54 UTC as `ac65853554d1475f8fe3c4c7f576c566a46ee4ed`. [PR #80](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/80) starts there on `codex/p2-open-as-b`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use the two existing local player identities. Core’s development host uses known session IDs. It does not offer discovery, seat claims, new principal registration or durable recovery. Defer the delayed spectator role, remote networking and persistence.

### Implementation

- [x] Allow an explicit open as Player B using a known session ID. Preserve creation and existing open behavior as A. A missing ID must not trigger an open.
- [x] Limit the client’s initial session reads to B. Keep authentication, viewer checks and pending-command guards. Do not display A’s private state or fall back to A after a failed B open.
- [x] Keep refresh and the privacy curtain working for both players. Leave A’s first Movement choice unanswered. Keep the launcher’s separate administrator catalog check unchanged.

### Verification

- [x] Run both source reviews, offline checks, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the direct B test. Check the client’s initial reads, fresh B projection, private handoffs, original per-viewer revisions and zero accepted commands. Test invalid identities and credentials.
- [x] **P2OPENB-V1 — Open as B.** Check the controls with an empty ID, enter the prepared ID and open directly as B. Check the waiting state, two models, refresh, unchanged revision and zero acceptances.
- [x] **P2OPENB-V2 — Hand off and return.** Verify private handoff to A, A’s sole Forgefiend Movement choice, private return to B and unchanged waiting state. Leave the choice unanswered.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p2-open-as-b.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `f817a331668b576080469c8bca76b8578c204f58` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [773 checks and both source reviews](evidence/2026-12-19-p2openb-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. The client opened the existing game directly as B, refreshed and handed off to A and back. The original Movement request and public poses stayed unchanged. The dedicated host exited normally in 1.14 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Direct opening uses existing development credentials. Spectating, remote participation, persistence and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `f817a33` has 50 files (991,419,057 bytes). The nested executable SHA-256 is `a7c4cbb774b79face75d31cd4a2c35d05038034433ce9060b2e92f4e26a9ad4f`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p2-open-as-b.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p2openb\f817a33\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P2OPENB-V1 and P2OPENB-V2 passed](evidence/2026-12-19-p2openb-visible.json) using Computer Use from 17:43:54 to 17:45:15 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `f817a33` at checkpoint `c2e27df` with a separate Core 49.3.0 host. At 1201×721 the form presented Create a game, Open existing session and Open as B. Opening as B with an empty ID kept the client offline and displayed the ID requirements. Entering the prepared ID opened directly as B. Both models were visible with a waiting message, HTTP 200, revision 71 and zero accepted commands before and after Refresh. Both privacy curtains hid the board and controls. A saw only the Forgefiend Movement choice. It was left unanswered. B returned to the waiting screen without A’s controls at revision 71 with zero accepted commands. Both original views and the decision were unchanged. The game and launcher exited normally. Both views confirmed the original revision, unchanged decision and both poses. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P4-DEP5 — Deploy one vehicle on an elliptical support

[PR #78](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/78) merged at 2026-12-19 17:24:43 UTC as `406dd339a0bee4777a29dde3b05bf8ce9f51a3ae`. [PR #79](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/79) starts there on `codex/p4-oval-deployment`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Start at the defender’s first ordinary deployment proposal. Support one centered ellipse. Leave redeploy, reserves, attachments, split or mixed units and subsequent setup separate.

### Implementation

- [x] Bind the authenticated deployment request to the current game, actor, mission, board, unit, exact model and public support. Withhold the editor on unsupported or inconsistent shapes and reject stale reviews.
- [x] Show dimensions and a rotated elliptical preview. Preserve unplaced state through review, edits and cancellation. Keep existing circular and rectangular placement and movement behavior intact.
- [x] Submit one ordinary ground placement with the supplied identities and reviewed pose. Stop at the next player’s deployment choice.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live check. Check both players’ placement histories, authoritative vehicle pose and next unit choice.
- [x] **P4OVALDEP-V1 — Review the elliptical placement.** Verify A waiting, private handoff, B’s rotated preview, refresh, a second preview and cancellation without acceptance. Review the actual destination at X 40, Y 57.4 and facing 180°.
- [x] **P4OVALDEP-V2 — Place the vehicle once.** Confirm once. Check HTTP 200, one acceptance, a newer revision and cleared preview. Verify B’s position and A’s sole remaining deployment option. Check both views and close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-oval-deployment.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `795c07cfaf288181b093b1e70084032cf4d29c35` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [770 checks and both source reviews](evidence/2026-12-19-p4ovaldep-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B placed one Forgefiend on an oval base at X 40, Y 57.4, facing 180°. Both players saw A’s next deployment selection and A’s vehicle stayed unplaced. The dedicated host exited normally in 0.87 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Other placement variants for elliptical models, mixed groups and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `795c07c` has 50 files (991,247,537 bytes). The nested executable SHA-256 is `e6c41129ea8613007916e5bf50dbb55bc5907c4c889a44d5326f9a97116a1ba4`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-oval-deployment.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4ovaldep\795c07c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4OVALDEP-V1 and P4OVALDEP-V2 passed](evidence/2026-12-19-p4ovaldep-visible.json) using Computer Use from 17:31:43 to 17:35:07 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `795c07c` at checkpoint `bcef903` with a separate Core 49.3.0 host. At 1201×721 A waited with two unplaced vehicles. After private handoff and Refresh, B saw one 4.724 × 3.622 inch ellipse with blank X and Y. A pink preview at (22, 30, 90°) cleared on Refresh. Comparing 0° and 90° at the same point showed the expected change of orientation. Edit removed the preview and Cancel cleared the draft. The new review showed (40, 57.4, 180°), revision 19 and zero acceptances. One Confirm deployment cleared the preview and returned HTTP 200, revision 23 and one acceptance. The board showed one blue vehicle and one still unplaced. B’s inspector showed X 40, Y 57.4, Z 0 and facing 180°. After the privacy curtain, A saw that same pose and only the Lord of Skulls deployment choice. Left it unanswered. The game and launcher exited normally. Both views confirmed the new pose and deployment selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 41 screenshots. No owner retest is required.

## P5-SH9 — Select individual copies of three Normal shooting weapons

[PR #77](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/77) merged at 2026-12-19 17:10:07 UTC as `30fb1543f8a3d9dbaec1e1b7b7c0f3b08569ae30`. [PR #78](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/78) starts there on `codex/p5-physical-weapons`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Extend the one-model, one-target Normal declaration to three eligible weapons. Keep additional attackers, targets, selections and dice editors separate.

### Implementation

- [x] Distinguish same-name weapons by their inventory position and exact copy ID. Preserve the existing eligible and unavailable rows. Keep ordinary review disabled without a selection and retain the explicit hold-fire option.
- [x] Keep selected weapons through review and cancellation. Discard them on refresh, handoff or submission. Reject duplicate, stale or mismatched bindings.
- [x] Send the exact selected copies once in original inventory order. Omit all unselected weapons. Stop at Core’s next decision.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live three-cannon test. Check both public histories.
- [x] **P5PHYSICAL-V1 — Choose identical weapons individually.** At compact size choose 3 then 1. Review 1 and 3, cancel and inspect the retained selection. Refresh. Check private handoff and zero acceptances.
- [x] **P5PHYSICAL-V2 — Submit copies one and three.** Maximize. Choose 3 then 1 and review the two copies in inventory order. Confirm once. Check HTTP 200, one acceptance and a newer revision. Leave the first re-roll choice unanswered.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p5-physical-weapons.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `e66f5855eff4ca916f60a1c9dea7d3fee72b9ba9` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [757 checks and both source reviews](evidence/2026-12-19-p5physical-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A selected the third and first copies. Both players saw the first and third weapons, in inventory order, and the next attack-count re-roll offer. The dedicated host exited normally in 1.61 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Additional models, targets, firing deck selections and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `e66f585` has 50 files (991,072,433 bytes). The nested executable SHA-256 is `1dacb9f69294caf0cf962d3ae61a4c99efce8b6c494eff4210af241ac56a4f1a`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-physical-weapons.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5physical\e66f585\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5PHYSICAL-V1 and P5PHYSICAL-V2 passed](evidence/2026-12-19-p5physical-visible.json) using Computer Use from 17:20:32 to 17:23:53 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `e66f585` at checkpoint `b280876` with a separate Core 49.3.0 host. At 1201×721 Player A saw three unchecked numbered Ectoplasma cannons, disabled Review selected (0) and a separate Hold fire route. Choosing 3 then 1 showed counts 1 and 2. Review identified A’s Forgefiend, B’s Khorne Lord of Skulls and only Normal 1 then 3. Cancel retained those two, Refresh cleared them. Private curtains protected both handoffs. B could only wait. A returned with none checked at revision 99, zero acceptances. At 3840×2088 choosing 3 then 1 again showed only Normal 1 and 3 in review. One Confirm shooting returned HTTP 200, revision 110, one acceptance, both tokens still placed. Left A’s Command Re-roll window unanswered. Both histories confirmed the selected copies, two attack pools and one gathered group at the first D3 offer. The game and launcher exited normally. Both views confirmed the two selected copies, two pools and the next attack-count re-roll offer. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P3-OVAL1 — Inspect placed elliptical supports on the board

[PR #76](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/76) merged at 2026-12-19 16:54:44 UTC as `a0ef50f339255036aa12c31acedc17dc42d9af56`. [PR #77](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/77) starts there on `codex/p3-oval-inspection`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Inspect a placed Forgefiend with an elliptical support alongside a Lord of Skulls with a rectangular support. Defer placement and movement editing for elliptical models.

### Implementation

- [x] Read a centered ellipse from the public model row with validated dimensions and rotation. Keep invalid or unsupported shapes out of editing. Preserve circles and rectangles.
- [x] Show the scaled and oriented support. Use the rotated ellipse for pointer inspection and selection. Show its dimensions in inches.
- [x] Preserve viewer isolation. Leave the first Movement choice and all other commands unanswered.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and dedicated live inspection. Verify the unchanged decision, revision and both player views.
- [x] **P3OVAL-V1 — Inspect the Forgefiend.** Open as A in a compact window. Inspect both models and their supports. Zoom in. Check the long axis and a point just outside the ellipse within its enclosing rectangle. Refresh and confirm zero acceptances.
- [x] **P3OVAL-V2 — Check both views without submitting.** Verify private handoff, maximize as B, inspect the same model and verify B cannot act for A. Return to A and check the original Movement choice is still pending. Close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p3-oval-inspection.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Requirements review of `edd2b0d` found that the parser accepted a malformed oval with length below width. The repair rejects that input without replacing the previous board. Equal axes and rectangles wider than their length remain valid. Codex verified runtime `b949ac1ceb69d597339c639ddd9f182758087095` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [749 checks and both source reviews](evidence/2026-12-19-p3oval-native.json) passed. No C4701 warnings in this incremental build. The earlier full build reported existing E02 warnings for Pixel and Origin. E02 remains unchanged. Both players inspected the two placed vehicles. The original Movement request and public poses stayed unchanged. The dedicated host exited normally in 1.41 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Ellipse placement, moves, additional support shapes and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `b949ac1` has 50 files (990,892,209 bytes). The nested executable SHA-256 is `c34575295c62d2a0c7c4ad3ff0b985afe5d71e350efa2708fcba78896a6c1e11`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-oval-inspection.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3oval\b949ac1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3OVAL-V1 and P3OVAL-V2 passed](evidence/2026-12-19-p3oval-visible.json) using Computer Use from 17:06:58 to 17:09:23 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `b949ac1` at checkpoint `02191eb` with a separate Core 49.3.0 host. At 1201 × 721 A could inspect the Forgefiend at (11.5, 58) with a 4.724 × 3.622 inch oval and zero facing and local rotation. Movement and roster highlights agreed. After zoom, hover and click picked it at (919, 530) inside the long rim. At (917, 519) near the enclosing box corner the hover disappeared and a click cleared selection. B’s Lord of Skulls remained a 7.5 × 5 inch rectangle at (40, 57.4) facing 180°. Refresh cleared selection at revision 71 with no acceptances. Private handoff hid both models. In the maximized window B inspected the same oval and its 12 of 12 wounds while waiting without A’s controls. After returning privately, A still had the sole Forgefiend Movement choice at revision 71, zero acceptances and no selection. Closed without answering. The maximized inspector clipped the end of the long model ID. Compact inspection and hover showed it in full. Track wrapping separately under P3. The game and launcher exited normally. Both views confirmed the original revision, unchanged decision and both poses. The host survived the client and stopped normally. The linked evidence indexes the private reports and 25 screenshots. No owner retest is required.

## P5-SH8 — Let a selected shooter declare no attacks

[PR #75](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/75) merged at 2026-12-19 16:40:17 UTC as `da34c1ac18bab4403511ea4c0c0f02b2ef470461`. [PR #76](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/76) starts there on `codex/p5-hold-fire`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Cover the explicit empty declaration for the existing Normal shooting editor. Keep targetless selected weapons, automatic completion, different shooting types and multiple targets separate.

### Implementation

- [x] Give the acting player a separate review and confirmation for holding fire. Show the selected shooter and explain that no weapon will fire. Cancelling restores the player’s choices.
- [x] Keep normal review disabled for an empty selection. Invalidate the hold review on refresh, handoff and submission. Reject mixed or stale submissions.
- [x] Submit the issued Normal declaration with an empty list exactly once. Preserve the source references, player and visibility data. Leave the first new choice unanswered.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live game. Verify both histories, the exact empty declaration, no attacks and the new choice.
- [x] **P5EMPTY-V1 — Review a choice to hold fire.** Verify the ordinary empty selection is disabled, cancel back to a selected weapon, refresh a new hold review, check B cannot act and return as A. Check zero acceptances.
- [x] **P5EMPTY-V2 — Confirm once.** Check HTTP 200, one acceptance, a newer revision, unchanged models and no dice. Verify both players and stop at the next decision.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p5-hold-fire.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `0df93810a0afff8a8ab48fca631f2c6ee9a18c12` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [740 checks and both source reviews](evidence/2026-12-19-p5empty-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A chose to hold fire. Both players saw the empty declaration, unchanged vehicles and B’s next Movement choice. The dedicated host exited normally in 2.15 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. This game covered one shooter with two available weapons and a single target. Selected copies without targets, additional shooting types and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `0df9381` has 50 files (990,652,081 bytes). The nested executable SHA-256 is `02ebfbc8baef68a18b70eb7fd1d2f8deb2e4791d1152392255737845cd32280d`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-hold-fire.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5empty\0df9381\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5EMPTY-V1 and P5EMPTY-V2 passed](evidence/2026-12-19-p5empty-visible.json) using Computer Use from 16:52:07 to 16:53:58 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `0df9381` at checkpoint `024fd7e` with a separate Core 49.3.0 host. At 1201 × 721 A saw the Ichor cannon and Skullhurler with ordinary review disabled. Selecting the Skullhurler enabled it. Cancelling the separate hold review restored that selection. Refresh cleared the next review and selections. Handoff from another hold review hid the board. B could only wait. A returned to a clean editor at revision 99 with zero acceptances. The final review named the shooter, warned that no weapons would fire and showed no target or shot. Confirm hold fire once returned HTTP 200 with one acceptance at A revision 154. A waited. The inspector showed both vehicles at 24 of 24 wounds and Y 57.4, A at X 6.6 facing 0°, B at X 40 facing 180°. Private handoff showed B’s sole Khorne Lord of Skulls Movement choice at B revision 153. Left it unanswered. Both histories confirmed the empty declaration without attacks or dice. Alt+F4 closed the game normally. The game and launcher exited normally. Both views confirmed no attacks and the next Movement choice. The host survived the client and stopped normally. The linked evidence indexes the private reports and 23 screenshots. No owner retest is required.

## P3-SEL4 — Keep model identifiers readable in placement and path rows

[PR #74](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/74) merged at 2026-12-19 16:06:52 UTC as `6dcc55471f38f047bb5216c299638d71fb9edf6b`. [PR #75](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/75) starts there on `codex/p3-ground-model-ids`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. P4-TR2 needed row numbers and start poses because the end of long model IDs could disappear in the action panel. Address this identification problem in the shared ground editor. Keep existing game behavior, camera and HUD layout elsewhere.

### Implementation

- [x] Show the entire issued model ID in each editing and review row, including unbroken text and the numeric suffix. Keep row numbers and pick controls easy to distinguish.
- [x] Preserve the model order, start pose, editable fields, draft lifetime, wire identities and viewer isolation. Leave Core authority and the other panels unchanged.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated Ranger path check including recovery from an invalid move.
- [x] **P3ROWID-V1 — Read five full model IDs.** Open as A, hand off privately to B and refresh. In the compact editor check the full IDs, suffixes and row numbers of all five Rangers. Match starts and enter the five destinations in the linked procedure.
- [x] **P3ROWID-V2 — Check the reviewed identities and submit.** Double-click Review and check that nothing was sent. Check the full IDs and destinations in review and wide view. Edit and verify retention. Review again and confirm once. Check HTTP 200, one acceptance, cleared review and A’s next selection after private handoff. Verify both histories and close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p3-ground-model-ids.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Failed first screen check on 2026-12-19

[731 automated checks](evidence/2026-12-19-p3rowid-native.json) passed on `7f56b3a`. [P3ROWID-V2 failed](evidence/2026-12-19-p3rowid-failed.json) on that package. Double-clicking Review at the bottom of the compact five-row editor submitted the move. Both views confirmed the one accepted change from revision 88 to 91. No second command was issued. The earlier spacing change alone was insufficient. The repair separates the buttons horizontally and consumes double clicks on the rebuilt Edit and Confirm controls. The results below use a new build and a fresh game.

### Windows checks on 2026-12-19

Codex verified runtime `912938815536e9084fcc9c0b4a8f60e194f6c44f` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [731 checks and both source reviews](evidence/2026-12-19-p3rowid-fixed-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B recovered from one rejected path and submitted a quarter-inch ground move for five Rangers in A’s Movement phase. Both player histories confirmed all five paths and A’s next unit selection. The dedicated host exited normally in 2.63 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Larger squads, waypoints, other triggers and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `9129388` has 50 files (990,487,729 bytes). The nested executable SHA-256 is `88af4fdda9825471c114bc4cb15dd479ff6fc2a4bf0c55effd12cbea19622f00`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-ground-model-ids.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3rowid\9129388\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3ROWID-V1 and P3ROWID-V2 passed](evidence/2026-12-19-p3rowid-visible.json) using Computer Use from 16:35:27 to 16:39:24 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `9129388` at checkpoint `f1af2f3` with a separate Core 49.3.0 host. A saw 15 models and waited. After private handoff and refresh B had a 4-inch allowance. The compact editor showed the full IDs with suffixes 001 to 005 below the row numbers and Pick end buttons. Each destination increased X by 0.25 inches with Y unchanged and facing 180°. Double-clicking Review left the preview open at revision 88 with zero acceptances. Confirm was on the right and fully readable after scrolling. All five IDs and destinations matched in compact and maximized review. Five short amber paths appeared on the pink markers. Edit preserved all five rows. After review a single separate confirmation returned HTTP 200 and one acceptance at revision 91. B waited. Private handoff to A showed only the untouched second Ranger squad, highlighted without submission. The game and launcher exited normally. Both player histories confirmed the five moves, ten unchanged poses and A’s next unit selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 46 screenshots. No owner retest is required.

## P4-DEP4 — Deploy one rectangular vehicle during setup

[PR #73](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/73) merged at 2026-12-19 15:40:35 UTC as `82576c609cd4b65d3a6d0a65ea7310e6ed5474b4`. [PR #74](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/74) starts there on `codex/p4-rectangular-deployment`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Start at the defender’s first ordinary deployment proposal. Support one centered rectangle. Leave redeploy, reserves, attachments, split or mixed units and subsequent setup separate.

### Implementation

- [x] Bind the authenticated deployment request to the current game, actor, mission, board, unit, exact model and public support. Withhold the editor on unsupported or inconsistent shapes and reject stale reviews.
- [x] Show dimensions and a rotated rectangular preview. Preserve unplaced state through review, edits and cancellation. Keep existing circular placement and movement behavior intact.
- [x] Submit one ordinary ground placement with the supplied identities and reviewed pose. Stop at the next player’s deployment choice.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live check. Check both players’ placement histories, authoritative vehicle pose and next unit choice.
- [x] **P4RECTDEPLOY-V1 — Review the rectangular placement.** Verify A waiting, private handoff, B’s refresh, a rotated preview and cancellation without acceptance. Review the actual destination at X 40, Y 57.4 and facing 180°.
- [x] **P4RECTDEPLOY-V2 — Place the vehicle once.** Confirm once. Check HTTP 200, one acceptance, a newer revision and cleared preview. Verify B’s position and A’s sole remaining deployment option. Check both views and close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-rectangular-deployment.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Requirements review of `5f8ebe2` found that a contradictory battlefield could still open the editor. The repair compares the public battlefield ID and dimensions and checks the mission and board zone vertices. It adds negative controls for each mismatch. Code review of `af86ec2` found that clockwise mission polygons change vertex order in Core’s projection. Added the corresponding reversal and tests covering both directions and zero area. Requirements review of `341b593` led to checks for zones beyond the board and missing actor zones. Proposed placement legality stays with Core. Codex verified runtime `1d39175d7a72d055c764e1a46967f8231bccc167` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [731 checks and both source reviews](evidence/2026-12-19-p4rectdeploy-native.json) passed. Earlier builds reported C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The final incremental build reported no such warnings. E02 is unchanged. B placed one rectangular vehicle at X 40, Y 57.4, facing 180°. Both players saw A’s next deployment selection and A’s vehicle stayed unplaced. The dedicated host exited normally in 0.88 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Zones with cutouts, other placement variants for rectangular models, mixed groups and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `1d39175` has 50 files (990,461,617 bytes). The nested executable SHA-256 is `4c1256c44878ad1039b35b83e2c3087965c385c8187d5f7cb7350be7ea087d96`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-rectangular-deployment.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rectdeploy\1d39175\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RECTDEPLOY-V1 and P4RECTDEPLOY-V2 passed](evidence/2026-12-19-p4rectdeploy-visible.json) using Computer Use from 16:03:03 to 16:06:05 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `1d39175` at checkpoint `eab359a` with a separate Core 49.3.0 host. At revision 19 A waited with two unplaced vehicles. The private handoff hid the board. B refreshed, saw a 7.5 × 5 inch support with no start pose and reviewed a rotated pink rectangle at X 22, Y 30, facing 90°. Edit retained the values and cleared the preview. Cancel reset the inputs. B reviewed X 40, Y 57.4, facing 180° with zero accepted actions. Confirm once returned HTTP 200 and one acceptance at revision 23. The preview became a placed token. Both inspectors showed B at X 40, Y 57.4, Z 0, facing 180°. After private handoff A could select only its unplaced vehicle. That decision remained unanswered. The game and launcher exited normally. Both views confirmed the new pose and deployment selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 30 screenshots. No owner retest is required.

## P4-MV5 — Review and submit a Normal Move for one rectangular model

[PR #72](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/72) merged at 2026-12-19 15:23:15 UTC as `367dd9c3cb80a33ffffc79e987325345d75d41e5`. [PR #73](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/73) starts there on `codex/p4-rectangular-normal-move`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Limit this extension to one placed, centered rectangular model on a direct ground path with an ordinary Normal Move. Leave rectangular Advance, multi-model hulls, special grants, arrivals, flight and waypoints separate.

### Implementation

- [x] Bind the issued path request, game and viewer, ordinary unit membership, rectangular support, current board and start pose. Keep unsupported forms read-only and reject stale drafts.
- [x] Show the dimensions and start, review the rectangular destination and path, and allow edits without submission. Keep existing circular unit editors intact.
- [x] Confirm one witness with the original start and entered destination. Check Core’s authoritative move and stop at the next shooting unit selection.

### Verification

- [x] Run both source reviews, offline controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live test. Check the accepted path and both projected vehicles in each player’s view.
- [x] **P4RECTMOVE-V1 — Review the rectangular destination.** Open as A, refresh, verify private handoff and B’s waiting view, then return. Review X 21.5, Y 57.4, facing 0°, edit and review again. Check the pink rectangle, amber path and zero submissions.
- [x] **P4RECTMOVE-V2 — Submit the path once.** Confirm once. Check HTTP 200, one acceptance, newer revision, a cleared preview, A’s moved vehicle and unchanged B. Check the next decision, verify both players and close.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-rectangular-normal-move.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Initial Python diagnostic compared a pre-move snapshot to current metadata after submission and failed that comparison. Pairing each snapshot with its original metadata confirmed both ten-event histories. The dedicated test prepares and checks each snapshot at the time it is read. Requirements review of `e4a3b25` identified missing checks for the outer game ID, board request, selected actor and both movement grant lists. Added the checks and covered mismatches, omissions, mixed groups and multiple rectangular models. Codex verified runtime `b7d45c499d57e78293446b0a69f3f54ad44c2415` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [722 checks and both source reviews](evidence/2026-12-19-p4rectmove-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A moved a single rectangular vehicle along X by 11.5 inches with one Normal Move. Both players retained B’s original pose and saw the next shooting decision. The dedicated host exited normally in 1.37 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Other movement variants for rectangular models, multi-model rectangular moves, waypoints on rectangular models and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `b7d45c4` has 50 files (990,264,497 bytes). The nested executable SHA-256 is `e023cc89ae0e8b0576963dfa6dc85eb47346681378b1b71fbead6aaa4afc3fd2`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-rectangular-normal-move.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rectmove\b7d45c4\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RECTMOVE-V1 and P4RECTMOVE-V2 passed](evidence/2026-12-19-p4rectmove-visible.json) using Computer Use from 15:37:40 to 15:39:50 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `b7d45c4` at checkpoint `b56b37a` with a separate Core 49.3.0 host. A refreshed at revision 80 with two vehicles, one 7.5 × 5 inch Normal Move and no waypoints. Private handoff hid the board and B had no editor. A reviewed X 21.5, Y 57.4, facing 0° from X 10 at the same Y and facing. Edit cleared the preview and retained the inputs. A second review showed the pink rectangle and amber line from the original vehicle, still at zero acceptances. The thin path was clearest when maximized. Confirm once returned HTTP 200 at revision 90 with one acceptance and Choose a shooter. The preview cleared. Both inspectors showed A at X 21.5, Y 57.4 and facing 0°. After private handoff B also checked its own X 40, Y 57.4, facing 180°. Shooting remained unanswered. The game and launcher exited normally. Both views confirmed the new pose and Shooting selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 27 screenshots. No owner retest is required.

## P3-ZONE1 — Show rectangular deployment zones on the board

[PR #71](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/71) merged at 2026-12-19 15:12:28 UTC as `451690112c38fc029195e32ce55a9599a7d3d494`. [PR #72](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/72) starts there on `codex/p3-deployment-zones`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. This slice adds optional player outlines for a single axis-aligned rectangle per side. Leave cutouts, multi-part and rotated zones, deployment legality and saved preferences separate.

### Implementation

- [x] Read both owners and their public zone polygons from the current player’s board. Reject malformed or unsupported geometry as a pair without blocking ordinary play.
- [x] Add an independent Session toggle and player key. Draw non-colliding outlines in world coordinates. Preserve the grid, camera, model selection and supplied commands.
- [x] Default to off and clear stale outlines on refresh, handoff, new state or teardown.

### Verification

- [x] Run both source reviews, offline and geometry controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated Movement game. Check both players’ zone shapes and unchanged models before and after one explicit selection.
- [x] **P3ZONE-V1 — Inspect both boundaries.** Check off by default, ownership, footprint, grid coexistence, unchanged picking and coordinates, then refresh. Expect no outlines, no revision change and zero acceptances.
- [x] **P3ZONE-V2 — Check privacy and submit once.** Verify a private handoff and B’s independent wide view, then hand back to A. Submit only the placed squad. Verify HTTP 200, one acceptance, reset and unchanged models. Stop before choosing movement, verify both views and close.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p3-deployment-zones.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `272d75ff17b847569d1fa9acd3bac990c158122a` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [707 checks and both source reviews](evidence/2026-12-19-p3zone-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Both public deployment zones and model inspection passed on the first Movement board. One explicit selection opened A’s movement actions. Both player views confirmed all fourteen model records were unchanged. The dedicated host exited normally in 1.22 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Cutouts, complex zones and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `272d75f` has 50 files (990,198,961 bytes). The nested executable SHA-256 is `168e67596af38b0955809f7b72afdae46e8b9c85f6b7977ba17ebf9830f053f7`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-deployment-zones.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3zone\272d75f\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3ZONE-V1 and P3ZONE-V2 passed](evidence/2026-12-19-p3zone-visible.json) using Computer Use from 15:19:51 to 15:22:29 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `272d75f` at checkpoint `cad8285` with a separate Core 49.3.0 host. At compact size A enabled the cyan and orange boundaries with the 5-inch grid. The outlines matched the player key and opposite full-width ends. Re-picking the same infantry model ending in 003 returned X 2, Y 53.6, Z 0. Hiding the outlines kept the grid. Refresh cleared both at revision 80 with zero acceptances. Both handoffs hid the board. B had no submission controls and no inherited overlay. Enabling the outlines on the maximized board kept A cyan and B orange. A returned with the overlay off, enabled it and selected the placed squad once. HTTP 200 advanced A from revision 80 to 83 with one acceptance. The outlines cleared, ten placed and four unplaced models remained and all three movement actions were available. The game and launcher exited normally. Both player views confirmed the unchanged models and A’s three actions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P5-END3 — Show Core’s final scores and reopen a completed battle

[PR #70](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/70) merged at 2026-12-19 14:36:38 UTC as `1f9944da6547b85facf51f74c12d5c9d43bfec5d`. [PR #71](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/71) starts there on `codex/p5-game-complete`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Limit this slice to viewing a two-player game that reaches `game_complete` through normal play on a running server. Leave other terminal reasons, service restarts and score breakdowns separate.

### Implementation

- [x] Bind Core’s terminal metadata to the correct player projection, game, revision and round. Reject incomplete or inconsistent pairs and clear old results during transitions.
- [x] Show the supplied final VP and winner or draw in the basic HUD. Keep the final outcome distinct from running balances. Never calculate a result locally.
- [x] Open the completed session, refresh it and hand off privately without offering gameplay commands.

### Verification

- [x] Run both source reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live check. Verify completed metadata and projections for both players before and after read-only access.
- [x] **P5COMPLETE-V1 — Read final scores.** Open as A, compare the outcome and scores with Core, then refresh at the same revision. Check zero local acceptances and no action controls.
- [x] **P5COMPLETE-V2 — Check the other player’s result.** Check handoff privacy and B’s matching read-only result. Close and verify both views and shutdown.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p5-game-complete.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Review of `345ef3f` found that final scores could disagree with the audit at the same projection hash. Added checks against each player’s audited final VP and raw ledger balance. Tests cover mismatched values, missing records and valid scoring caps. Codex verified runtime `9581078910fb4721d3b6efe0ff98bd14901761d4` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [703 checks and both source reviews](evidence/2026-12-19-p5complete-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Both authenticated players received the same completed battle result after five rounds. Opening, refreshing and handing off left the revision, event cursors and player views unchanged. The dedicated host exited normally in 5.48 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. A 0 VP, B 0 VP. Draw. Completion between reads, failed metadata immediately after a final command, other terminal reasons, persistence, remote services and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `9581078` has 50 files (989,973,169 bytes). The nested executable SHA-256 is `9f44d326d70341c2bc8edc639aa01dd5ab4acd35cea768ca435a42c11758dc45`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-game-complete.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5complete\9581078\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5COMPLETE-V1 and P5COMPLETE-V2 passed](evidence/2026-12-19-p5complete-visible.json) using Computer Use from 15:10:34 to 15:11:38 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `9581078` at checkpoint `ef4084d` with a separate Core 49.3.0 host. A opened the completed game at round 5. The header and action panel matched Core’s draw at 0 VP each. Refresh retained revision 794, HTTP 200 and zero acceptances. The two placed models stayed visible for inspection without action controls. The handoff hid both board and result. B saw the same read-only draw with no prior selection. B’s own revision stayed at 794 with zero acceptances after refresh. The game and launcher exited normally. Both views confirmed the unchanged completed result. The host survived the client and stopped normally. The linked evidence indexes the private reports and 10 screenshots. No owner retest is required.

## P4-TR2 — Review and submit the Rangers’ triggered ground move

[PR #69](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/69) merged at 2026-12-19 14:08:23 UTC as `7c4085f95f539007d6ef582368cf3f45031afd2d`. [PR #70](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/70) starts there on `codex/p4-ranger-path`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Start after selecting Path of the Outcast. Limit the editor to ordinary placed Ranger squads of one to five members using direct ground paths. Leave flight, waypoints, larger units and other abilities separate.

### Implementation

- [x] Open a ground editor only for the reacting viewer’s verified Ranger proposal. Preserve the issued allowance, start poses, membership, source aliases and current board through review.
- [x] Review and edit each destination without mutation. Invalidate stale reviews. Retain a read-only summary if the path falls outside editor support.
- [x] Submit the supplied `surge_move` proposal and action with a model path for every member. Omit the mode carried by Core’s nested descriptor. Stop when A can choose the untouched squad.

### Verification

- [x] Run both source reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live path. Check both player histories, all five paths, unchanged other poses and CP, and the next action.
- [x] **P4RPATH-V1 — Prepare five ground paths.** Check A waiting, handoff privacy, B’s allowance and refresh. Translate each model 0.25 inches along X. Review, edit and review again. Check preview and zero acceptances.
- [x] **P4RPATH-V2 — Confirm the reaction move.** Confirm once. Check HTTP 200, one acceptance, newer revision and no remaining preview. Hand back to A and verify only the untouched squad is offered. Close and verify both views and shutdown.

Codex runs the packaged Windows x64 checks using [the full procedure and coordinates](../development/p4-ranger-path.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Review of `93f4291` found that a recorded rejection could hide the new path editor. Added independent validation of the original selection and rejected result aliases and tested recovery with a new request. Review of `9ce3405` found that short paths could disappear under their destinations. Raised the Ranger preview lines above those markers. Codex verified runtime `f3277575866ac9188af87a71f60656c4802efb83` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [692 checks and both source reviews](evidence/2026-12-19-p4rpath-native.json) passed. The Windows build emitted an existing C4701 warning about Pixel in E02WorldInputTests.cpp. No change to E02 in this PR. The setup helper exercised one recorded HTTP 422 for an overlong path, checked both replacement requests with independent result aliases, and verified no pose or CP changed. B submitted a quarter-inch ground move for five Rangers in A’s Movement phase. Both player histories confirmed all five paths and A’s next unit selection. The dedicated host exited normally in 2.59 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Larger squads, waypoints, other triggers and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `f327757` has 50 files (989,692,593 bytes). The nested executable SHA-256 is `cecddbeeda94f5e73264d9c4c65ee29b392164b4422328d3ca7b79740a607669`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-ranger-path.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rpath\f327757\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RPATH-V1 and P4RPATH-V2 passed](evidence/2026-12-19-p4rpath-visible.json) using Computer Use from 14:31:37 to 14:35:45 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `f327757` at checkpoint `9b5d259` with a separate Core 49.3.0 host. A waited with 15 placed models. A private handoff revealed B’s five Rangers and their six-inch allowance. Refresh stayed at revision 88 with zero acceptances. I entered five quarter-inch X moves without changing facing. At full size I saw five amber segments above the pink endpoints. Edit removed the preview and retained all coordinates. A second review restored the preview without submitting. One confirmation returned HTTP 200 and advanced B to revision 91 with one acceptance. The preview cleared and B waited. After private handoff, Show on board identified only A’s untouched Rangers squad 2. I left that choice open. Both players retained 1 CP and 0 VP. The game and launcher exited normally. Both player histories confirmed the five moves, ten unchanged poses and A’s next unit selection. The host survived the client and stopped normally. The linked evidence indexes the private reports and 49 screenshots. No owner retest is required.

## P4-TR1 — Choose the Ranger reaction during the opposing Movement phase

[PR #68](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/68) merged at 2026-12-19 13:42:46 UTC as `0c56ebbce9e379c54ba61570919a1a8d98be2d3e`. [PR #69](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/69) starts there on `codex/p4-ranger-reaction`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Cover Path of the Outcast after a Normal Move with one eligible Ranger unit. Core calls the following proposal `surge_move` and specifies normal movement in the nested descriptor. Leave editing and sending the path for P4-TR2. Other triggers and a full tournament roster remain separate.

### Implementation

- [x] Read the current viewer’s optional Ranger reaction, including source, timing, eligible squad, supplied allowance and the two exact options. Keep the turn owner distinct from the reacting player.
- [x] Show B the offered choice and decline actions. Send only the chosen option once. Preserve ordinary finite decisions and reject stale or malformed Ranger requests.
- [x] Show the pending path, unit and Core distance read-only. Do not fabricate a path, assume a roll, decide eligibility or give A controls for B.

### Verification

- [x] Run both source reviews, controls for wrong viewers and malformed payloads, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live reaction. Verify the recorded option, requested path and selected unit in both viewer histories. Core omits the internal scope event from that feed.
- [x] **P4SURGE-V1 — Check the reaction.** Open as A and check the 15 Rangers with no action for A. Hand off privately to B. Verify B’s unit, distance, choose and decline actions. Refresh without changing the revision or submitting.
- [x] **P4SURGE-V2 — Select once and stop at the path.** Choose the Rangers once. Check HTTP 200, one acceptance, newer revision and the same unit and allowance with no path controls. Verify A cannot act, all positions and CP remain unchanged and both processes exit normally.

Codex runs the packaged Windows x64 checks using [the full procedure](../development/p4-ranger-reaction.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both reviews of `a94d484` found that a casualty hid the controls and a mistyped request could leave generic choices enabled. Review of `ef44289` also identified missing source IDs, unrelated split units and other valid move endings. Added regression checks and repeated verification. That intermediate Managed run failed at CORE_START during a separate diagnostic. Its isolated rerun passed. Codex verified runtime `6715ad477948855444ebb34d4205754bc4e21415` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [683 checks and both source reviews](evidence/2026-12-19-p4surge-native.json) passed. The incremental Windows build succeeded without C4701 warnings. The first candidate emitted existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. B selected Path of the Outcast once in A’s Movement phase. Both histories confirmed the same reaction in their own viewer scope, 15 unchanged models, unchanged command point ledgers and an unanswered path. An earlier HTTP probe expected an internal scope event. The corrected probe and the verifier check the three player-visible events. The dedicated host exited normally in 3.30 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Submitting the path, live decline, reverse roles, other trigger variants and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `6715ad4` has 50 files (989,561,009 bytes). The nested executable SHA-256 is `952cae10ce0e42c025a7c9cf107f590efdc52114f4e81400826781b3ad93cbb4`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-ranger-reaction.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4surge\6715ad4\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4SURGE-V1 and P4SURGE-V2 passed](evidence/2026-12-19-p4surge-visible.json) using Computer Use from 14:05:30 to 14:07:35 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `6715ad4` at checkpoint `0415da3` with a separate Core 49.3.0 host. At 1201 × 721 A saw 15 placed Rangers and no action. The privacy screen hid the game. B saw Path of the Outcast for rangers-b:rangers-1 with a one-inch Normal Move. Refresh retained the choose and decline buttons and the allowance at revision 85 with zero acceptances. One click on Choose Rangers cleared the controls during synchronization. HTTP 200 and one acceptance at revision 88 opened the same squad’s read-only one-inch path. Both players retained 1 CP and 0 VP. Handing back privately left A waiting at revision 88 with zero inherited acceptances. The game and launcher exited normally. Both player histories confirmed a single choice with all fifteen models unchanged. The host survived the client and stopped normally. The linked evidence indexes the private reports and 12 screenshots. No owner retest is required.

## P3-SEL3 — Inspect a placed model by pointing at it without changing selection

[PR #67](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/67) merged at 2026-12-19 13:32:10 UTC as `95032361550522f096c2f186ae80e18b6386e6f9`. [PR #68](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/68) starts there on `codex/p3-board-hover`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Keep overlap cycling, attached units, new shapes and persistent preferences separate.

### Implementation

- [x] Use the current viewer’s placed models and the existing camera-aware picker. Show the pointed model’s identity, owner and position in Core inches.
- [x] Keep pointing independent of selection, camera input, command submission and action focus. Use the existing compact and wide HUD.
- [x] Clear transient information when the pointer leaves the board, while dragging and on focus loss, invalidation, handoff or teardown.

### Verification

- [x] Run both reviews, pointer and lifetime tests, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated Movement game through the first unit selection. Check both views and the unchanged models.
- [x] **P3HOVER-V1 — Inspect without selecting.** Test A and B in a compact window. Compare a temporary readout with a different selected model. Check empty ground and panel clearing, no acceptance and no revision change on refresh.
- [x] **P3HOVER-V2 — Switch viewers and submit once.** Hand off privately to B. Test pointing in a wide window and check that B has no action. Hand back and submit only the placed unit. Verify HTTP 200, one acceptance, the original model positions, the three actions and normal shutdown.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p3-board-hover.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `7fa82113520c7dbbd5e872c8e872a1fa126c807b` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [670 checks and both source reviews](evidence/2026-12-19-p3hover-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Transient inspection and picking controls passed on the first Movement board. One explicit selection opened A’s movement actions. Both player views confirmed all fourteen model records were unchanged. The dedicated host exited normally in 1.12 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Hover omits IDs longer than 256 characters although projection accepts up to 4096. Attachments, split units and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `7fa8211` has 50 files (989,235,377 bytes). The nested executable SHA-256 is `fa764d25810429899350a42bcdb8a31fa33d900c137c67de0dd050c8ce78de73`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-board-hover.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3hover\7fa8211\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3HOVER-V1 and P3HOVER-V2 passed](evidence/2026-12-19-p3hover-visible.json) using Computer Use from 13:39:40 to 13:41:43 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `7fa8211` at checkpoint `a17d524` with a separate Core 49.3.0 host. In the 1201 × 721 window pointing without clicking identified A’s model 004 at (3.8, 50, 0) inches. Clear ground hid the readout. Clicking selected 004. Pointing to B’s model 001 showed player B at (3, 3, 0) while A’s model remained selected. Moving over the panel cleared only the readout. Refresh cleared selection at revision 80, zero acceptances. Both handoffs hid the board and inspector. B waited at revision 73 with no submit control or inherited selection. Hovering in the maximized window showed B’s 001 and the same position. Returning to A gave a clear inspector. One explicit infantry selection produced HTTP 200, revision 83 and one acceptance, with Advance, Normal Move and Remain Stationary unanswered. The game and launcher exited normally. Both player views confirmed the unchanged models and A’s three actions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 21 screenshots. No owner retest is required.

## P3-GRID1 — Add a toggleable world grid without snapping

[PR #66](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/66) merged at 2026-12-19 13:21:12 UTC as `336e4f54fcc87813a080537a62ddacc1765eb1a3`. [PR #67](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/67) starts there on `codex/p3-board-grid`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. This increment covers CAP18 on the existing board with local Session controls. Persistent preferences, custom colors and other measurements remain separate.

### Implementation

- [x] Start with the grid off. Allow 1-inch or 5-inch spacing in Session. Use the public board bounds, the live inches-to-centimeters transform and batched geometry.
- [x] Keep the grid advisory. It cannot alter model picking, movement coordinates, placement, camera controls or command submission. Hide it at unreadable scales and clear on refresh, handoff or teardown.
- [x] Keep the existing HUD and original game options accessible in compact and wide views.

### Verification

- [x] Run independent reviews, geometry and picking controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated first Movement game. Check both views and the unchanged board after one explicit selection.
- [x] **P3GRID-V1 — Compare grid spacing.** Open as A, check the off default, both spacings, camera zoom, model selection and the same displayed coordinates. Turn off and back on. Refresh. Expect no grid, no revision change and zero acceptances.
- [x] **P3GRID-V2 — Check isolation and submit once.** Hand off with the grid enabled. Verify a private transition, a clear board and B’s independent wide view. Return to A, enable the grid, submit only the placed unit and verify HTTP 200, one acceptance, reset and unchanged models. Close before moving and confirm both views and cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p3-board-grid.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `d2e94dd8593a9cd948fff4ccd1ad4d70a72b1810` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [668 checks and both source reviews](evidence/2026-12-19-p3grid-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Grid geometry and model inspection passed on the first Movement board. One explicit selection opened A’s movement actions. Both player views confirmed all fourteen model records were unchanged. The dedicated host exited normally in 1.13 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Grid preferences, snapping and Linux verification are outside this check.

### Verified Windows copy

The tested Windows x64 Development Game at `d2e94dd` has 50 files (988,912,817 bytes). The nested executable SHA-256 is `31d84ec0933796ccb8759243b401b7d37509af4eb6d8997a8565d67e6c08d6f2`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-board-grid.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3grid\d2e94dd\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3GRID-V1 and P3GRID-V2 passed](evidence/2026-12-19-p3grid-visible.json) using Computer Use from 13:28:28 to 13:31:24 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `d2e94dd` at checkpoint `69a2ecc` with a separate Core 49.3.0 host. At 1201 × 721 A started at revision 80 with the grid off. Both spacings stayed inside the board and left terrain and models visible. Zooming out hid the one-inch grid with an explanation. Zooming in brought it back. After framing, B’s first model still picked at (3, 3, 0) inches. Switching off and on kept the selection. Refresh cleared it and the grid without advancing or accepting any action. Both handoffs used the privacy screen and cleared the grid and selection. B had no action at revision 73. In the maximized view B enabled five-inch spacing and picked the same model. Some thin lines varied in contrast across the board. A returned to a clear view, enabled one-inch spacing and submitted just the infantry selection. HTTP 200, revision 83 and one acceptance appeared with a cleared grid and three unanswered movement choices. The game and launcher exited normally. Both player views confirmed the unchanged models and A’s three actions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 32 screenshots. No owner retest is required.

## P3-SEL2 — Inspect placed units from the roster and the board

[PR #65](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/65) merged at 2026-12-19 12:48:36 UTC as `a8530663cb7a6bbdd1746b419a35f2cba7444996`. [PR #66](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/66) starts there on `codex/p3-roster-focus`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Reuse the [Movement focus](../development/p3-movement-focus.md) scenario to check two ordinary placed squads. Overlap cycling, hover, attached units and physical groups remain separate.

### Implementation

- [x] Add a list of visible placed units in the Roster tab and wide inspector. Keep the original army disclosure separate. Use exact public owner, unit and model identities. Exclude unplaced models. Suppress the optional list if identity or membership is ambiguous.
- [x] Inspect from each list and show which row contains the selection from the board or Action tab. Preserve a selected member where possible. Only focus an action when Core supplied that unit as an option.
- [x] Keep local inspection free of commands. Clear it on refresh, viewer changes and submission. Reject stale rows.

### Verification

- [x] Run independent reviews, negative controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live first Movement game. Verify grouping, member selection, refresh, handoff and agreement with both player views.
- [x] **P3ROSTER-V1 — Find both units.** At compact size check both placed squads, original roster and absence of reserve controls. Inspect A, check Action focus, select from the board and inspect B. Refresh with unchanged revision and zero acceptances.
- [x] **P3ROSTER-V2 — Hand off and select once.** Check the hidden transition, B’s inspection without A’s controls and the wide list. Return as A. Confirm no inherited focus. Inspect and explicitly submit the placed unit once. Expect HTTP 200, one acceptance, no selection and three movement actions. Close before choosing one, verify both views and confirm cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p3-roster-focus.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The optional list now compares complete model and unit IDs on the battlefield and both public displays, including after a casualty. Synthetic tests cover conflicting reserve and rules membership, case changes, malformed identifiers and arrival states. They verify that ambiguous groups disappear while the board stays usable. The evidence preserves the six earlier candidates, their review findings and the C2664 build failure at `3684014`.

Codex verified runtime `238d42ba409c670337f60c49c3e07b52ea56bb2f` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [666 checks and both source reviews](evidence/2026-12-19-p3roster-native.json) passed. The initial build emitted the existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The final incremental build succeeded without those warnings. Both squads were available for inspection. One explicit selection opened A’s movement actions. Both player views confirmed all fourteen model records were unchanged. The dedicated host exited normally in 1.42 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Attachments, split units and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `238d42b` has 50 files (988,469,425 bytes). The nested executable SHA-256 is `726db7f16d04e7e7cdf704e83452e85b0a038a963a8ec27e43fb56fc4ad48f7d`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-roster-focus.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3roster\238d42b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3ROSTER-V1 and P3ROSTER-V2 passed](evidence/2026-12-19-p3roster-visible.json) using Computer Use from 13:17:44 to 13:20:29 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `238d42b` at checkpoint `7f1569d` with a separate Core 49.3.0 host. At 1201 × 721 the roster listed two squads of five above the original public selections. The four reserve models had no board controls. A’s row highlighted all five members and the corresponding Action choice. Clicks on B and A changed the roster focus. Inspecting A again retained member 004. B’s row cleared A’s highlight. Refresh cleared the selection at A’s revision 80 with zero acceptances. Both handoffs hid the private view and cleared the selection. B could inspect A but had no action at revision 73. Selecting B in the maximized right sidebar updated both lists and the highlighted model. A returned to revision 80 with no selection. A’s one explicit infantry submission produced HTTP 200, one acceptance and revision 83. Normal Move, Advance and Remain Stationary were left unanswered. The selection cleared. The game and launcher exited normally. Both player views confirmed the unchanged models and A’s three actions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 31 screenshots. No owner retest is required.

## P5-FI14 — Inspect and use Frenzied Resilience after Sweep

[PR #64](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/64) merged at 2026-12-19 12:33:55 UTC as `9641bd92cec5932cc2c70d8037dc514f86463d3a`. [PR #65](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/65) starts there on `codex/p5-frenzied-resilience`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. This increment covers one defending vehicle in the existing two-vehicle Fight. Later damage, other stratagem windows and further attack choices remain separate.

### Implementation

- [x] Identify A’s current Frenzied Resilience window following B’s Sweep. Show the attacker, friendly target, timing and base cost with both issued choices. Leave the generic actions intact if a custom summary cannot be verified.
- [x] Reuse the current finite submission and reconciliation path. Clear the summary on refresh, handoff and submission. Read the debit and next hit offer from Core. Do not compute the effect in Unreal.
- [x] Prepare a fresh two-vehicle game, stop at the defensive choice and independently check the public results for each viewer after use.

### Verification

- [x] Run independent reviews, negative controls, Windows Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live game. Check actor, target, timing, catalog, option identity, refresh, one accepted choice, one 2 CP debit, unchanged VP, poses and wounds and the first hit offer.
- [x] **P5RESILIENCE-V1 — Check the defender’s offer.** In a compact window inspect A’s offer, cost and target, refresh and verify no acceptance. Hand off privately, check that B waits without A’s actions and return to A.
- [x] **P5RESILIENCE-V2 — Use Frenzied Resilience.** Choose the paid action once. Check HTTP 200, one acceptance and the public balances. Hand off to B, maximize, inspect the first hit die and leave it unanswered. Verify both histories and normal cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-frenzied-resilience.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `cbf20baa56791f49a995824c775d888026e1cf97` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [664 checks and both source reviews](evidence/2026-12-19-p5resilience-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A paid 2 CP for Frenzied Resilience after B’s Sweep. Both public histories confirmed one debit from 2 CP to 0 for A. B stayed at 2 CP. A kept 4 VP and B kept 0 VP. B’s first hit die was 4 and Command Re-roll stayed unanswered. The dedicated host exited normally in 3.10 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Later attack resolution, actual damage reduction and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `cbf20ba` has 50 files (988,170,929 bytes). The nested executable SHA-256 is `fe48ff41e68148e5ce0734c9283f6b084085c79ed635dcd7f2eff54e4168d783`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-frenzied-resilience.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5resilience\cbf20ba\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5RESILIENCE-V1 and P5RESILIENCE-V2 passed](evidence/2026-12-19-p5resilience-visible.json) using Computer Use from 12:46:16 to 12:47:52 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `cbf20ba` at checkpoint `87c2fe2` with a separate Core 49.3.0 host. In the compact window A inspected both vehicles, the attacker, target, phase, 2 CP base cost and both actions. Refresh kept A’s revision at 240 with no acceptance. B waited without A’s controls and the private return restored A’s offer. Each handoff hid the board and scores. A chose Frenzied Resilience once. The pending state cleared the summary and balances. HTTP 200 and one acceptance left A waiting with 0 CP and 4 VP. B retained 2 CP and 0 VP. Both vehicles remained. B saw the first hit die of 4 with both choices and no inherited acceptance in compact and maximized views. Command Re-roll remained unanswered. The game and launcher exited normally. Both histories confirmed one paid defense. The host survived the client and stopped normally. The linked evidence indexes the private reports and 17 screenshots. No owner retest is required.

## P5-END2 — Show both players’ public command and victory points

[PR #63](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/63) merged at 2026-12-19 11:49:24 UTC as `3eb4179aff74ec81c02f030cf0399a4dcabfb4aa`. [PR #64](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/64) starts there on `codex/p5-public-points`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use the [mission order](../development/p5-score-order.md) game for a live score change. This PR covers the two public balances per player. Detailed transactions, scoring rules, history and HUD redesign remain separate.

### Implementation

- [x] Read the two players’ CP and VP from the current viewer’s public ledgers. Accept genuine zero values. Leave missing, ambiguous or malformed balances unavailable. Never reconstruct totals from choices, transaction history or private information.
- [x] Show both players’ totals on the live HUD without obscuring the phase, mission or action controls. Clear stale information during refresh, failed reads and handoff. Do not change scoring commands or gameplay rules.
- [x] Extend the existing scoring workflow to check both views before and after an award and to report the public amounts for comparison.

### Verification

- [x] Run independent source reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live test. Check invalid balances, visibility, refresh, CP and VP consistency across players, award timing and cleanup.
- [x] **P5POINTS-V1 — Compare public balances.** Open as A in a compact window. Compare A and B CP and VP with preparation. Check privacy, hand off to B and refresh. Confirm the same four values and both ordering choices.
- [x] **P5POINTS-V2 — Check the awarded points.** Choose Bring It Down first once. Check HTTP 200, one acceptance, B’s VP change, unchanged CP and A’s VP, and the new decision. Hand off to A, check the hidden transition and compare both players’ totals in the wide HUD. Leave Blessings unanswered, close, check both public histories and confirm cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-public-points.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both initial source reviews passed and flagged a standalone verification gap. A new regression reproduced a zero-point award being accepted. The corrected verifier at `3fff833` requires B’s VP to increase. Only Python checks changed after the Windows build.

Codex verified runtime `2a007d87679ff2dbd01b331ec5556ecabc76cd16` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [654 checks and both source reviews](evidence/2026-12-19-p5points-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B chose Bring It Down first. Both public histories confirmed B went from 0 to 8 VP, including 4 for Bring It Down. A remained at 4 VP. A had 2 CP and B had 1 CP throughout. Round two Blessings was left unanswered. The dedicated host exited normally in 4.72 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. One earlier preparation stopped before the live test. A survived the attack. This route did not reach the required scoring choice. Each owned server stopped normally. Other mission pairs, transaction history and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `2a007d8` has 50 files (987,993,777 bytes). The nested executable SHA-256 is `8f31525782cc2ef91f867e2d7bf0d2514ab6935c4ce7ef581798c1b92f683905`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-public-points.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5points\2a007d8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5POINTS-V1 and P5POINTS-V2 passed](evidence/2026-12-19-p5points-visible.json) using Computer Use from 12:31:33 to 12:33:06 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `2a007d8` at checkpoint `205c429` with a separate Core 49.3.0 host. In the compact window both players saw A at 2 CP and 4 VP and B at 1 CP and 0 VP. A waited without controls. B’s surviving vehicle had 24 wounds at X 29.25, Y 57.46, facing 180 degrees. Refresh preserved the scores and both mission choices at zero acceptances. 4 earlier preparations stopped before any window opened. A survived in all four games, so Core did not issue the required scoring choice. Each owned server stopped normally. B chose Bring It Down first once. Scores disappeared while updating. HTTP 200 and one acceptance brought B to 8 VP with all other totals unchanged. Both privacy screens hid the board and all scores. A saw the updated balances, no inherited acceptance and a readable phase, mission and controls at compact and maximized sizes. B’s round two Blessings stayed unanswered. The game and launcher exited normally. Both histories confirmed the selected order. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P4-MV4 — Review one Desperate Escape and inspect the outcome

[PR #62](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/62) merged at 2026-12-19 11:19:03 UTC as `74abcb88ed8e04b5c190f6a802b28426c822f5b2`. [PR #63](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/63) starts there on `codex/p4-desperate-escape`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Use the [Ordered Retreat](../development/p4-ordered-retreat.md) setup. The same engaged vehicle now chooses the other issued Fall Back mode.

### Implementation

- [x] Enable Desperate Escape for the supported single vehicle. Keep the exact option, active player, mode, proposal, board and mover bound to each decision. Retain Ordered Retreat and Remain Stationary. Keep unfamiliar variants unavailable.
- [x] Explain the hazard and possible Battle-shock before confirmation. Support review, edit and refresh of one direct path. Keep the two Fall Back choices distinct through preview and submission. Do not simulate dice, apply damage or choose any subsequent action locally.
- [x] Submit exactly one reviewed path and show the resulting board, wounds and next request or wait. Stop at the first follow-up. Defer multi-model movement, corrected paths, follow-up editors and other rule variants.

### Verification

- [x] Run independent source reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live test. Check the public histories independently for both players, including mode, hazard roll, actual damage, movement, following decision and shutdown. Record which outcomes occurred.
- [x] **P4ESCAPE-V1 — Review Desperate Escape.** Open as A and inspect both vehicles. Select the issued Desperate Escape once. Review a one-inch destination, edit it to two inches, review again and refresh without committing. Check the warning, preview and cleared confirmation.
- [x] **P4ESCAPE-V2 — Confirm once.** Review the two-inch path again and confirm it once. Check HTTP 200 and two acceptances including the initial selection. Compare both vehicle poses and wounds before and after the privacy handoff to B. Leave the next choice unanswered and verify both histories and cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-desperate-escape.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `76076d1455bcbf882033c639ce220e85143399d2` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [650 checks and both source reviews](evidence/2026-12-19-p4escape-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A selected Desperate Escape and submitted one path. A moved from X 21.5 to 19.5. Both histories and refreshed poses agreed. The Hazard Roll was 6 and A lost no wounds. A kept 23 and B kept 16. A passed Battle-shock on 3 and 6. Core advanced to B’s Movement and credited both players in B’s Command phase. The dedicated host exited normally in 4.48 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Single vehicle path only. The failed roll damage packet and failed Battle-shock were separate synthetic checks in this automated run. Multi-model moves, follow-up actions and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `76076d1` has 50 files (987,878,577 bytes). The nested executable SHA-256 is `d361808e257de8f98a6d510f6e7bd02cde09952aca69904b7520a9eebf8e95da`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-desperate-escape.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4escape\76076d1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4ESCAPE-V1 and P4ESCAPE-V2 passed](evidence/2026-12-19-p4escape-visible.json) using Computer Use from 11:45:21 to 11:48:31 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `76076d1` at checkpoint `b21fb65` with a separate Core 49.3.0 host. A inspected both vehicles at X 21.5 and 29.25, Y 57.46, facing 0° and 180°. Both Fall Back choices and Remain Stationary were available. The HUD warned of mortal wounds and Battle-shock before selection and again in the editor. A selected Desperate Escape once, reviewed X 20.5 and edited it to 19.5. The pink destination moved without waypoints or Stay controls. Refresh cleared the preview and confirmation at one acceptance. One earlier preparation stopped before any window opened. The Charge Roll of 2 could not reach the required 2.25-inch gap. No command was retried. Each owned server stopped normally. A reviewed X 19.5, Y 57.46, facing 0° again and confirmed once. Core returned HTTP 200 and A waited at two acceptances. Both histories confirmed a Hazard Roll of 2, three mortal wounds and a failed Battle-shock test on 2 and 3. Both views showed A at X 19.5 with 18 wounds, down from 21. B kept 22 wounds at X 29.25. The privacy screen hid the game. B had zero inherited acceptances and one unanswered unit choice. The game and launcher exited normally. Both histories verified the Desperate Escape. The host survived the client and stopped normally. The linked evidence indexes the private reports and 37 screenshots. No owner retest is required.

## P4-MV3 — Review and submit one Ordered Retreat after the return Fight

[PR #61](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/61) merged at 2026-12-19 10:54:09 UTC as `59be34a7b3f9cb244632349a905a4f891fd14837`. [PR #62](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/62) starts there on `codex/p4-ordered-retreat`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue the [return Fight](../development/p5-return-fight.md) route with both vehicles alive into A’s next Movement phase. This route uses Sweep for both vehicles. A spends 2 CP on Frenzied Resilience before the blocked Counteroffensive can arise.

### Implementation

- [x] Keep Core’s labels and order for A’s offered actions. Enable Ordered Retreat only for the supported single-vehicle context. Preserve existing movement actions. Leave other Fall Back modes unavailable.
- [x] Bind the path to the new proposal, selected mode, actor, single model and refreshed public board. Support numeric entry, explicit review, editing and confirmation. Clear a stale review on refresh or handoff. Keep previews advisory and preserve the issued movement and Fall Back modes separately.
- [x] Submit the reviewed path once. Show the returned board and next request. Stop there. Leave Desperate Escape, multi-model movement, waypoints and follow-up decisions outside this PR.

### Verification

- [x] Run independent source reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live test. Verify both public histories, start and end poses, unchanged wounds, both CP gains during B’s Command phase, B’s Movement unit offer and exit.
- [x] **P4RETREAT-V1 — Review the issued retreat.** Open as A, check both posed vehicles, select Ordered Retreat and verify one acceptance. Review the first destination, edit it and refresh. Check the old confirmation disappears without moving either vehicle.
- [x] **P4RETREAT-V2 — Confirm once.** Review the two-inch path and confirm it once. Check HTTP 200, two acceptances including selection, updated poses and A waiting for B in Movement. Hand off to B and compare the board and unit selection. Leave it unanswered, close, verify both histories and check cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-ordered-retreat.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both reviews of `349864d` requested changes. Selection and the editor now require the same single disclosed army. Both player histories must show the two Command point gains before the Command step and phase completion. The regression tests cover absent or ambiguous rosters and reordered credits.

Codex verified runtime `cf3bf920a9f0bcf1b548bdb6a4d34a041ae9e9ff` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [643 checks and both source reviews](evidence/2026-12-19-p4retreat-native.json) passed. The initial build emitted the existing E02 C4701 warnings. The final incremental build reported no C4701 warning. E02 was unchanged. A selected Ordered Retreat and submitted one path. A moved from X 21.5 to 19.5. Both histories and refreshed poses agreed. A stayed at 22 wounds and B at 20. Core advanced to B’s Movement and credited both players in B’s Command phase. The dedicated host exited normally in 4.55 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Single vehicle path only. Other Fall Back modes, follow-up actions and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `cf3bf92` has 50 files (987,802,801 bytes). The nested executable SHA-256 is `7e48eb1658482cd80e9c2101a5774e6f3557c18c62437025376ae4d2da3a31ac`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-ordered-retreat.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4retreat\cf3bf92\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RETREAT-V1 and P4RETREAT-V2 passed](evidence/2026-12-19-p4retreat-visible.json) using Computer Use from 11:14:28 to 11:18:06 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `cf3bf92` at checkpoint `171a40d` with a separate Core 49.3.0 host. A inspected both vehicles at X 21.5 and 29.25, Y 57.46, facing 0° and 180°. Desperate Escape was disabled and Remain Stationary was available. Selecting Ordered Retreat once opened a direct path without waypoint or Stay controls. Editing X 20.5 to 19.5 moved the pink preview. Refresh cleared the destination and confirmation at one acceptance with neither vehicle moved. A reviewed X 19.5, Y 57.46, facing 0° again and confirmed once. The compact panel scrolled to the confirmation button. Core returned HTTP 200 and A waited at two acceptances. A moved two inches and B stayed at X 29.25. Both views agreed on the board and remaining wounds of 20 for A and 22 for B. The handoff hid the private view. B had zero inherited acceptances and one Movement unit available. Inspecting it highlighted the matching action without submitting. The game and launcher exited normally. Both histories verified the ordered retreat. The host survived the client and stopped normally. The linked evidence indexes the private reports and 41 screenshots. No owner retest is required.

## P5-END1 — Choose the end of turn mission order

[PR #60](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/60) merged at 2026-12-19 10:11:37 UTC as `9747344a535fd39da2823e9141abec1b60641190`. [PR #61](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/61) starts there on `codex/p5-score-order`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue from [the Consolidate check](../development/p4-fight-consolidate.md) after A’s vehicle is destroyed. Core still reports Fight while it asks B for mission order.

### Implementation

- [x] Show readable names for the two public mandatory choices, Outmanoeuvre and fixed Bring It Down. Keep the issued order, exact viewer identities and original finite option IDs. Distinguish choosing the next mission from awarding points.
- [x] Only B can act on this offer. Reject inconsistent timing, owner, participants and options. Invalidate old controls on refresh and handoff. Preserve unrelated sequencing.
- [x] Choose Bring It Down first, read the resulting board and stop at the next decision. Leave other mission pairs, scoring summaries, further commands and local score calculations outside this change.

### Verification

- [x] Run independent reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live test. Check the selected order against both public histories, mission events, next request, surviving vehicle and normal shutdown.
- [x] **P5ORDER-V1 — Check the mission choices.** Open as A and verify the wait, hand off privately to B, inspect the two named choices and refresh. Verify the board and zero acceptances.
- [x] **P5ORDER-V2 — Choose Bring It Down first.** Submit once. Check HTTP 200, one acceptance, the new decision and no stale scoring options. Hand off to A, inspect the corresponding view, close and compare with both histories. Leave the next decision unanswered.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-score-order.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both initial reviewers found a shared timing signal could block ordinary end-of-turn choices. At `a8e4aac` scoring options could also survive an unrelated timing context. The replacement checks mission references and adds regression cases for both. A separate exploratory script queried an earlier revision after the choice and failed its history check. The tracked verifier collects that evidence before the selection.

At `fb57673` both fresh reviewers still found a conflict with delayed mission Actions such as Cleanse. At `57ecc32` review caught a valid continuation, two accepted setup spellings and a mismatched participant round. At `2d69f6f` the requirements review passed, but CODE found a missing July pack and a partial option list could still cause problems. The replacement checks pack consistency and the published inventories. July coverage is synthetic. Live runs use December.

Codex verified runtime `814855cd979274e1fb8b58a26400e4cc1ff8d766` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [622 checks and both source reviews](evidence/2026-12-19-p5order-native.json) passed. The initial build emitted existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No such warnings appeared in the incremental rebuild. E02 is unchanged. B chose Bring It Down first. Both public histories confirmed the order and the new decision. Core recorded 4 VP for Bring It Down and 8 total for B. B’s round-two Blessings remained unanswered. Neither vehicle state nor command points changed during ordering. The dedicated host exited normally in 4.82 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. The larger-menu fallback has no direct regression test. Other mission pairs, scoring summaries and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `814855c` has 50 files (987,520,689 bytes). The nested executable SHA-256 is `276da11f16d367029b1026987b56751b0aa3a85c3b6803d902cc87b54d0ed613`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-score-order.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5order\814855c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5ORDER-V1 and P5ORDER-V2 passed](evidence/2026-12-19-p5order-visible.json) using Computer Use from 10:52:00 to 10:53:21 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `814855c` at checkpoint `0e4b6bd` with a separate Core 49.3.0 host. A waited with only B’s vehicle on the board. After a private handoff B saw the two named missions in Fight. Outmanoeuvre first and Bring It Down first remained available after refresh with zero acceptances. One earlier preparation stopped before any window opened. A survived and the mission order was unavailable. Each owned server stopped normally. Choosing Bring It Down first once hid the controls during submission. B saw HTTP 200, one acceptance and fresh Command phase choices. The surviving model kept 24 wounds at X 29.25, Y 57.46, facing 180°. A saw the privacy screen then waited with zero local acceptances. Both histories reported 4 VP for Bring It Down and 8 total for B. The next decision remained unanswered. The game and launcher exited normally. Both histories confirmed the selected order. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P5-FI13 — Show the Counteroffensive offer and its blocked decline

[PR #59](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/59) merged at 2026-12-19 09:40:58 UTC as `e4baa1cf8fa342f9e6f6dabd042c7d6777281d95`. [PR #60](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/60) starts there on `codex/p5-counteroffensive`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue from [the final save](../development/p5-melee-damage.md) when A survives and has enough CP for Counteroffensive. Check the [Core #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868) limitation in a disposable game.

### Implementation

- [x] Bind the issued Fight reaction to B’s completed activation, A’s single eligible vehicle and the 2 CP catalog record. Show only the authorized player the diagnostic control and warn before submission. Preserve Fire Overwatch.
- [x] Allow one explicit diagnostic decline with the documented public payload. Show the actual status, code and path. Prevent duplicate responses and false acceptance. Never guess a positive payload or advance Fight locally.
- [x] Stop at the unanswered reaction. A successful decline, targeting, spending CP and resuming Fight require separate Core support and verification.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live test. Verify a single rejection in Unreal, unchanged player histories, CP, positions and health, the same pending offer and normal cleanup.
- [x] **P5COUNTER-V1 — Check the optional reaction.** Check the eligible A vehicle, cost, warning and active player B. Refresh and hand off to B. Confirm B waits. Hand back to A with no submissions.
- [x] **P5COUNTER-V2 — Observe the failed decline.** Decline once as A. Verify HTTP 400 `canonical_schema_invalid` at `$.submission`, zero acceptances and no retry. Close, verify both public histories and check cleanup. Record any other outcome separately.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-counteroffensive.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `a694ca22ac646f9eec10e46ea5da3056cd9de252` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [606 checks and both source reviews](evidence/2026-12-19-p5counter-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A survived with 8 of 24 wounds and had 2 CP available. B retained 24 wounds. A made one diagnostic decline attempt. Core returned HTTP 400 canonical_schema_invalid at $.submission. Both public histories, health, positions, CP and the open reaction remained unchanged. The dedicated host exited normally in 4.57 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. One earlier preparation stopped before the live test. A was destroyed before a Counteroffensive offer. Each owned server stopped normally. One diagnostic rejection only. Positive targeting, a successful decline, resumption of the parent and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `a694ca2` has 50 files (987,203,249 bytes). The nested executable SHA-256 is `df477170c4d280884b312936e4cfb951d4b9ed265835168e7a04354bd8c95e61`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-counteroffensive.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5counter\a694ca2\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5COUNTER-V1 and P5COUNTER-V2 passed](evidence/2026-12-19-p5counter-visible.json) using Computer Use from 10:07:07 to 10:10:36 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `a694ca2` at checkpoint `505bd2d` with a separate Core 49.3.0 host. A saw Counteroffensive for 2 CP in B’s Fight phase, A’s only eligible vehicle and a warning that the diagnostic decline would fail. Both vehicles had 24 wounds. Refresh and both private handoffs preserved the offer with no acceptance. B could only wait. One earlier preparation stopped before any window opened. A was destroyed before a Counteroffensive offer. Each owned server stopped normally. One decline produced HTTP 400 canonical_schema_invalid at $.submission. The panel showed Command unresolved, zero acceptances, the last verified board and paused inspection. There was no repeat control or automatic retry. At 1201 by 721 the footer clipped the final instruction to close the game. The complete error was readable in the action panel and maximizing showed the full footer. The game and launcher exited normally. Both histories remained unchanged and the reaction stayed pending. The host survived the client and stopped normally. The linked evidence indexes the private reports and 17 screenshots. No owner retest is required.

## P5-FI12 — Show the defender’s paid invulnerable save result

[PR #58](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/58) merged at 2026-12-19 09:10:06 UTC as `9e85b808bef129b73d430d7d3ca136a147d2c0a8`. [PR #59](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/59) starts there on `codex/p5-melee-save`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [the paid hit route](../development/p5-return-fight.md) from A’s first save and reuse the [single-die result](../development/p5-melee-reroll.md) display pattern.

### Implementation

- [x] On A’s issued first invulnerable save against B’s Strike, submit the paid Command Re-roll exactly once and show the original face, replacement, Core success or failure and CP spent. Never infer the outcome from a die threshold.
- [x] Match the paid result to the issued decision, die, save and new projection in one bounded viewer history read. Suppress ambiguous results and paid dice superseded by earlier lethal damage and clear on refresh or private handoff.
- [x] Stop at the next decision. Record survival or destruction as observed. Leave other save kinds, multi-model allocation and answering the next request outside this change.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live test. Verify both histories, CP ledgers, post-save health, next decision and normal exits.
- [x] **P5SAVE-V1 — Pay for the first save.** Check A’s face, defender, cost and B’s active turn. Refresh without a submission. Pay once, verify HTTP 200, one acceptance, the replacement and Core result.
- [x] **P5SAVE-V2 — Clear the result.** Check the next request and resulting board. Refresh and hand off to B. Verify no stale result or duplicate submission. Close and compare both histories and cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-melee-save.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The first review led to a visible turn label, separate per-player identity checks and validation of the selected save option and Core verdict. A second review caught missing public evidence for a destroyed model and inconsistent reasons for rolls of one. Both repairs have regression coverage. The mortal wound count is also initialized.

Codex verified runtime `929eef5aa8d45d0736bd40d4b85e620ee8902dba` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [597 checks and both source reviews](evidence/2026-12-19-p5save-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. The native client reported A’s paid re-roll from 1 to 2, a failed save costing 1 CP. Both histories agreed. A had zero wounds, B had 24 and B’s Consolidate remained pending. The dedicated host exited normally in 3.21 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. The first setup stopped before the Unreal test with expected decision_requested. That failure remains separate. A fresh game used the same verifier with a local event-type diagnostic on mismatches. One paid save, no other save types, multi-model allocation or Linux coverage.

### Verified Windows copy

The tested Windows x64 Development Game at `929eef5` has 50 files (986,986,161 bytes). The nested executable SHA-256 is `0bcc3a2784e7f4c7e85f8d3a4a0cbc1d8b89cc5e040bed3aebbc53fd6fc8697b`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-melee-save.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5save\929eef5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5SAVE-V1 and P5SAVE-V2 passed](evidence/2026-12-19-p5save-visible.json) using Computer Use from 09:37:44 to 09:40:02 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `929eef5` at checkpoint `a35e1c6` with a separate Core 49.3.0 host. Player A saw the defender, B’s turn, the first invulnerable save of 4 and the 1 CP price. Both vehicles started at 24 wounds. Refresh kept the offer with zero acceptances. One Command Re-roll produced HTTP 200, one acceptance and a failed save from 4 to 3 for 1 CP. A could choose a fighter in Remaining Combats. A’s vehicle had 8 of 24 wounds and B’s had 24. Refresh cleared the result and retained the decision. The handoff hid the board. B saw a wait, zero local acceptances, no save result and the same wounds. No further action was submitted. The game and launcher exited normally. Both histories verified the paid save and resulting decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 20 screenshots. No owner retest is required.

## P5-FI11 — Return the attack and finish the Fight with both vehicles in play

[PR #57](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/57) merged at 2026-12-19 08:52:40 UTC as `ba9cff230204393021434d09fa53d156837edb1e`. [PR #58](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/58) starts there on `codex/p5-return-fight`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue from the alternative [defender survival](../development/p5-melee-damage.md) outcome. Reuse [melee review](../development/p5-melee-declaration.md) and [Consolidate in place](../development/p4-fight-consolidate.md).

### Implementation

- [x] Allow A’s normal Remaining Combats activation while B remains active. Bind the engaged pair and issued fighter to the current player. Keep the board preview separate from submission. A’s attack must target B and use the actual effective attacks from the chosen Strike or Sweep profile.
- [x] Support a reviewed Stay during ongoing Consolidation for B and then A when both vehicles survive. Reject stale or mixed requests, prior actors and movement payload additions. Core owns damage, round progression and the next choice.
- [x] Cover one return Strike with both vehicles surviving through the next Command phase. Leave more fighters, a consolidation path, extra attacks and the next Command answer out of scope.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live test. Prepare the paid hit and save route. Check both histories, four accepted commands, model health, CP ledgers and normal exits.
- [x] **P5RETURN-V1 — Return the attack.** Verify A’s activation in B’s turn. Preview, refresh and select once. Inspect the effective profiles and target, review and confirm Strike once. Verify A waits and both models remain.
- [x] **P5RETURN-V2 — Stay with both vehicles.** Hand off to B and confirm Stay. Hand back to A and confirm Stay. Check unchanged poses and four acceptances across both histories. Leave the new Command request unanswered, close and verify both histories and cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-return-fight.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `660652e6c93867ce2bd8767148bf207692f1aea2` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [585 checks and both source reviews](evidence/2026-12-19-p5return-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. In B’s turn A activated and declared Strike into B. A had 16 of 24 wounds. B fell from 24 to 8. Core offered 7 Strike or 19 Sweep attacks and accepted all 7 Strike attacks. B then A stayed in place. Both histories verified the four commands and the next round. The dedicated host exited normally in 3.81 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Two single-model vehicles. No paid user save action, objective path or Linux coverage.

### Verified Windows copy

The tested Windows x64 Development Game at `660652e` has 50 files (986,465,969 bytes). The nested executable SHA-256 is `6906b9b5b1b188b543cd6fa80556ac7b93126a7671eb8a4e8b9666967b4ad071`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-return-fight.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5return\660652e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5RETURN-V1 and P5RETURN-V2 passed](evidence/2026-12-19-p5return-visible.json) using Computer Use from 09:06:08 to 09:09:21 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `660652e` at checkpoint `1f7f20a` with a separate Core 49.3.0 host. The HUD named B’s turn and A’s Remaining Combats activation. A had 8 of 24 wounds and B had 24. Preview highlighted A and refresh cleared it without submitting. After one activation, A saw 7 Strike and 19 Sweep attacks targeting B. A reviewed and confirmed the seven Strike attacks. A then waited with two acceptances and both vehicles at 8 wounds. B reviewed and confirmed Stay during Ongoing Consolidation. After the second private handoff A did the same. Each fresh player view showed one acceptance with HTTP 200. The inspectors still showed A at (21.50, 57.46) and B at (29.25, 57.46). Round two opened in Command with A’s Blessings unanswered. The game and launcher exited normally. Both histories verified the four commands and the next round. The host survived the client and stopped normally. The linked evidence indexes the private reports and 31 screenshots. No owner retest is required.

## P4-FI2 — Review staying in place during Consolidate after destroying the defender

[PR #56](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/56) merged at 2026-12-19 08:00:21 UTC as `9147cb086d9b1214132675d5bab078e0143d7b9b`. [PR #57](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/57) starts there on `codex/p4-fight-consolidate`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [the last save](../development/p5-melee-damage.md) through the first Consolidate after a defender is destroyed. Reuse [Pile In review](../development/p4-fight-pile-in.md) and the public movement offer.

### Implementation

- [x] Bind B’s surviving model and the current objective layout to Core’s Consolidate offer. Check A’s destruction without assuming that an old pose proves a live model. Offer an explicit choice to stay. Do not show coordinate, waypoint or objective editors for this choice.
- [x] Support review, edit, cancel and refresh. Reject stale reviews, mismatched units and injected movement details. Send only the five issued identity fields on explicit confirmation. Core decides the new round, active player and pending choice.
- [x] Stop before the next command. Leave ongoing combat with a surviving opponent, movement during Consolidate and multi-model formations for separate evidence.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the dedicated live test. Verify one command, both player histories, poses and ledgers, the resulting phase and normal exits.
- [x] **P4CONSOLIDATE-V1 — Review staying in place.** Check A waits with only B on the board. Hand off to B. Inspect Consolidate. Review, edit, review again and cancel. Review again and refresh. Verify zero submissions and cleared review.
- [x] **P4CONSOLIDATE-V2 — Confirm staying in place.** Review and confirm once. Verify HTTP 200, one acceptance, no movement, the same sole survivor and a new decision after Fight completes. Check either B’s end-turn scoring order while the phase label remains Fight, or the new Command choice. Hand off to A, compare both views, close and check cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-fight-consolidate.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Both initial reviewers found that the native test at `983418c` could accept a missing survivor or no new decision. The requirements review requested changes. At `9c38d3c` the compiler warning was fixed and both source reviews passed. One preparation stopped because A survived. A second game failed the new Command-only assertion. Core recorded Fight completion and requested the order of end-turn scoring while the projection still showed Fight. The revised test requires the same survivor and a fresh request. The verifier checks Fight completion, both objective boundaries and the specific two mission participants before accepting that outcome.

Codex verified runtime `9de91c8255cc3d2a6b6ed994f47b28f1c0e7680d` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [574 checks and both source reviews](evidence/2026-12-19-p4consolidate-native.json) passed. No C4701 warning appeared in the repaired package build log. B reviewed, edited, cancelled and refreshed before confirming Stay once. Both histories verified Fight completion and unchanged positions. Core offered B the end-turn order for primary scoring and Bring It Down, with the projection still labelled Fight. The dedicated host exited normally in 4.18 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. 3 earlier preparations stopped before the live test. A survived in each case, leaving no sole-survivor Stay to test. Each owned server stopped normally. Single survivor. No tested path to an objective, ongoing combat, multi-model units or Linux.

### Verified Windows copy

The tested Windows x64 Development Game at `9de91c8` has 50 files (986,201,265 bytes). The nested executable SHA-256 is `b8ab4446f4a058616406e2ba0bfc9fb37ef2322e0c498794a835f89699ff2c6c`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-fight-consolidate.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4consolidate\9de91c8\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4CONSOLIDATE-V1 and P4CONSOLIDATE-V2 passed](evidence/2026-12-19-p4consolidate-visible.json) using Computer Use from 08:50:11 to 08:51:50 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `9de91c8` at checkpoint `d4d90a3` with a separate Core 49.3.0 host. A waited with B’s single surviving vehicle in place. After private handoff B saw Objective Consolidation with a 3 inch limit and no path or objective editors. Edit, cancel and refresh each cleared the review with zero accepted actions. B confirmed Stay once. Updating hid the controls, then HTTP 200 and one acceptance appeared. The header still showed Fight while Core asked B to order primary scoring and Bring It Down. Both player histories confirmed Fight had completed. The scoring request stayed unanswered. Its two long Core labels need clearer names in a separate scoring milestone. Both inspectors showed B at (29.25, 57.46), facing 180 degrees with 24 of 24 wounds, and A waited after handoff. The game and launcher exited normally. Both histories verified Stay and Fight completion. The host survived the client and stopped normally. The linked evidence indexes the private reports and 24 screenshots. No owner retest is required.

## P5-FI10 — Finish the defender’s saves and inspect remaining wounds

[PR #55](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/55) merged at 2026-12-19 07:36:24 UTC as `ee4dec706cb1d438b66894dc7a9042bc274aa57f`. [PR #56](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/56) starts there on `codex/p5-melee-damage`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [the invulnerable saves](../development/p5-melee-reroll.md) through [Core’s grouped resolution](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/attack_sequence_grouped_allocation.py) and inspect the [public model display](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/adapters/projection.py#L875).

### Implementation

- [x] Show remaining and starting wounds in the model inspector on matching visible placed battle tokens. Omit uncertain values including setup, hidden, unplaced and removed rows. Clear inspection on refresh and handoff. Never resolve a save or apply damage locally.
- [x] Use a dedicated test route where both players decline Terror of Khorne so a failed Battle-shock test cannot suppress A’s stratagems. Preserve the older scenarios. Keep A’s earlier dice using issued options. Open on A’s last saving throw against B’s Strike. Decline once, verify the actual damage or destruction and stop at the next issued request. A surviving defender and a destroyed defender may lead to different decisions. Record the path reached in each game.
- [x] Leave a paid save re-roll, an answer to the next decision, return attacks and Consolidation for separate slices. Only the specific routes observed in real games count as live evidence.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and one live last-save decline. Replace the synthetic non-save in the P5-FI9 regression test with Core’s actual no-save allocation type. Check both histories, ledgers, visible models and normal exits. The preceding live game exceeded the five-second shutdown grace once. Allow the dedicated server owner to request up to 15 seconds for the longer test. Verify the existing five-second default, three-second cleanup and ownership checks remain intact. A forced exit still fails.
- [x] **P5DAMAGE-V1 — Keep the defender’s last die.** A inspects its vehicle and checks the last offer and price. Refresh without acceptance. Decline once. Verify HTTP 200, one acceptance, cleared save details and the next Core state.
- [x] **P5DAMAGE-V2 — Check the remaining models.** Inspect every surviving vehicle from A and B across a private handoff. Compare visible model counts, removals and wounds with both player histories. Close without advancing the next request and verify normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-melee-damage.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The first native game kept A’s last save of 6. Both players saw A at 16 of 24 wounds and B at 24 of 24 with A’s stratagem target request pending. This earlier result is separate from the final count. [Core issue #868](https://github.com/SobolGaming/Warhammer_40k_AI/issues/868) tracks the parameterized target mismatch. Fire Overwatch returned HTTP 400 in P4-RX1. The impact on Counter-offensive comes from source inspection. Neither run answered the next decision.

Both initial reviews of `7149290` found that the collateral test expected a D3. The pinned vehicle has Deadly Demise D6+2. The verifier at `8d5a6cde7f943e777f0a8692386f88ad507629d6` now binds the roll state, source, target and application amount to the six-sided die with its modifier. The new regression rejects the obsolete D3 form. Only the two Python verification files changed. The Windows build, launcher, Unit, Camera, Resources and Managed results apply to the unchanged client. Both source reviews, all verifier tests, Attach and the dedicated live test ran again.

Codex verified runtime `7149290c207f164314a97d682eaa15cd7567e448` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [556 checks and both source reviews](evidence/2026-12-19-p5damage-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A refreshed and declined the last save once. Both histories and the inspector confirmed the visible models and their remaining wounds after handoff. In this game A kept a 2, was destroyed and disappeared from the board. B remained at 24 of 24 wounds. Both views reported one placed and one unplaced model. The next request was B’s movement proposal. The dedicated host exited normally in 4.34 seconds with the explicit 15-second shutdown grace. Managed checks used the unchanged five-second default. Single Strike group against a vehicle. The D6+2 collateral path has synthetic coverage only. Paid save re-rolls, subsequent choices and Linux remain outside the test.

### Verified Windows copy

The tested Windows x64 Development Game at `7149290` has 50 files (986,010,801 bytes). The nested executable SHA-256 is `6e68dc62930296b951517c031756c9a2f1f6003d12b5c1686780dc5f3ac68550`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-melee-damage.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5damage\7149290\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5DAMAGE-V1 and P5DAMAGE-V2 passed](evidence/2026-12-19-p5damage-visible.json) using Computer Use from 07:57:28 to 07:59:33 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `7149290` at checkpoint `c0cdd13` with a separate Core 49.3.0 host. A saw the last invulnerable save of 4 and a 1 CP offer. Both vehicles started at 24 of 24 wounds. Refresh cleared the inspection and preserved the die at revision 307 with zero submissions. One decline reached HTTP 200 with one acceptance at revision 321. The old save controls cleared. Core requested a stratagem target and the client identified that editor as unsupported. A and B both saw two placed vehicles after the private handoff cleared inspection. Scrolling the compact inspector showed A at 8 of 24 wounds and B at 24 of 24. A remained at (21.5, 57.46) facing 0° and B at (29.25, 57.46) facing 180°. B waited for A. The new decision remained pending. The game and launcher exited normally. Both histories verified the final save decline and the displayed model state. The host survived the client and stopped normally. The linked evidence indexes the private reports and 22 screenshots. No owner retest is required.

## P5-FI9 — Spend a command point on the first melee wound die and show the result

[PR #54](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/54) merged at 2026-12-19 07:11:31 UTC as `a8ab4f5da99739a04e47c11540f97d629bbbd315`. [PR #55](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/55) starts there on `codex/p5-melee-reroll`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [the first wound offer](../development/p5-fight-wound.md) through the [single-die replacement](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2228) and [A’s first saving throw](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/command_reroll_windows.py).

### Implementation

- [x] Submit B’s issued Command Re-roll once on a single melee wound die. For that paid replacement followed by A’s grouped invulnerable saves, show B’s original face, replacement, Core outcome and CP spent. Read at most one exact page of B’s history. Suppress missing or ambiguous outcomes. Display no unoffered rolls.
- [x] Show the defender, invulnerable save die, offered cost and issued choices only to A after handoff. B remains the active player during A’s save. Clear the previous result at the privacy screen. Keep unsupported offers generic.
- [x] Verify the seven-hit Strike route through the first save opportunity, stopping before A answers it. Games without a save offer cannot satisfy this check. Further saves, damage, the next activation and Consolidation need separate evidence.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and one live paid re-roll. Add the P5-FI8 review follow-up comparing a four-event hit receipt with the unchanged six-event minimum on other choices. Verify replacement identity, both histories and CP ledgers, the new offer and normal exits.
- [x] **P5REROLL-V1 — Pay for one wound re-roll.** A waits. Hand off to B. Check the prepared face and price, refresh without a submission and select Command Re-roll once. Verify one HTTP 200 acceptance, the original and replacement faces, result and cost. B now waits.
- [x] **P5REROLL-V2 — Check the defender’s save.** Hand off to A. Check the invulnerable save die and offered price for the defender. Check both choices, no stale outcome and refresh without submission. Close without answering the save. Verify both histories, roll identities, prices and exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-melee-reroll.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The initial game at `f22fdac` showed B’s 5 replaced by 1 and A’s first save of 5. Both histories agreed but the dedicated Core host exceeded the default five-second grace. The supervisor forced its exit and confirmed cleanup. This attempt failed normal shutdown.

Codex verified runtime `f22fdac8c7bb7a53fdb2208e3527d92ed2ed9f46` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [540 checks and both source reviews](evidence/2026-12-19-p5reroll-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited and B refreshed the first wound offer. B spent 1 CP once, with the original and replacement face and result verified against Core. B waited for A. The private handoff showed A’s first invulnerable save. Both histories and ledgers verified. In the fresh game B rolled 1 then 2. Core reported the replacement failed and A saw a first save of 2 for the group. The separate host stopped in 4.21 seconds. The earlier five-second cleanup failure remains a failure. The repeat game exited normally within the same budget. One paid B wound re-roll through an A invulnerable save offer. The negative roll control uses a synthetic unsupported type. The P5-FI10 follow-up will use Core’s actual no-save allocation type. No save answer, damage or Linux test.

### Verified Windows copy

The tested Windows x64 Development Game at `f22fdac` has 50 files (985,957,553 bytes). The nested executable SHA-256 is `9a1033ef5e500cccde04e6b5aae914824778b8da5d654cd36a45d5bbe9bef899`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-melee-reroll.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5reroll\f22fdac\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5REROLL-V1 and P5REROLL-V2 passed](evidence/2026-12-19-p5reroll-visible.json) using Computer Use from 07:34:05 to 07:35:37 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `f22fdac` at checkpoint `bee759a` with a separate Core 49.3.0 host. A waited. After a private handoff B saw the wound die of 2 and offered price of 1 CP. Refresh kept the same offer and zero acceptances. One Command Re-roll submission cleared the controls while pending. B advanced from revision 290 to 301 with one HTTP 200 acceptance and saw the 2 replaced by 1, failed wound and 1 CP spent above the wait. The private handoff cleared B’s result. A saw its defender and the first invulnerable save die of 1 with both choices at a quoted 1 CP. Refresh restored that same pending offer at A’s revision 302 with zero acceptances. No save was submitted. The game and launcher exited normally. Both histories verified the wound replacement and the defender’s pending save. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-FI8 — Show the recorded melee hit result and the first wound die

[PR #53](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/53) merged at 2026-12-19 06:55:12 UTC as `efeeeaff55b1f2ee3671258a0b179f0a316211a7`. [PR #54](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/54) starts there on `codex/p5-fight-wound`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow [the Strike hit rolls](../development/p5-melee-hit-roll.md) through Core’s [recorded hit and wound steps](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/attack_sequence_hit_wound.py).

### Implementation

- [x] After B declines a hit re-roll, show the previous hit face and Core’s recorded hit, miss or critical hit separately from the next offered die. Use at most one bounded event read on the same viewer, exact request and committed revision range. Support a four-event hit transition without changing the earlier readers’ lower bounds.
- [x] Support the initial single D6 wound window for the same scenario. Show the unit, die, quoted CP price and both issued choices. Clear the previous result on refresh or handoff. Omit unmatched results and leave unsupported choices generic.
- [x] Exercise the last of seven Strike hit rolls. Decline once and stop at B’s first wound roll. Do not submit a wound answer, calculate roll success or change authoritative outcomes. An all-miss game cannot demonstrate a wound offer.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live decline. Check both histories, the preceding dice and the current wound offer. Confirm normal exits.
- [x] **P5WOUND-V1 — Keep the last hit die.** A waits. Hand off to B. Match the hit die and price to the prepared game. Refresh without a submission. Decline once. Verify HTTP 200, one acceptance and the recorded result of the previous hit.
- [x] **P5WOUND-V2 — Distinguish the wound die.** Check the first wound die, fighter, price and choices against Core. Refresh to clear the hit result without losing the pending wound offer. Close without answering it, verify both histories and check cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-fight-wound.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `aa5b72d9b338de42cede2f0c19e2e882ebc34d01` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [524 checks and both source reviews](evidence/2026-12-19-p5wound-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited. B inspected the seventh hit die and declined once. The client and history verifier agreed on a critical hit with a 6 and the first wound die of 4 at 1 CP. Refresh cleared the past result and left that offer pending. Both histories verified the declaration, hit rolls and wound offer. Single weapon and two-model first-round game. The four-event case has synthetic event coverage. A direct paired receipt test is a nonblocking follow-up for P5-FI9. Spending CP, resolving wound rolls, saves, damage and Linux are unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `aa5b72d` has 50 files (985,659,057 bytes). The nested executable SHA-256 is `731096aff5c58606978536ed6e6e544a65ec31ab620869fa2d81df5a24aab3ca`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-fight-wound.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5wound\aa5b72d\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5WOUND-V1 and P5WOUND-V2 passed](evidence/2026-12-19-p5wound-visible.json) using Computer Use from 07:08:57 to 07:10:44 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `aa5b72d` at checkpoint `6e31208` with a separate Core 49.3.0 host. At 1201×721 A waited. The privacy screen handed control to B. B saw hit die 2 and the prepared price of 1 CP. Refresh kept that offer at revision 281 with no acceptance. One decline cleared the controls while updating. Core accepted once at HTTP 200, revision 289. The HUD showed the previous die 2 as a miss. Below the previous hit, the new melee wound offer showed B’s fighter, die 4, 1 CP and both choices. Refresh cleared the previous result and kept the wound offer with one acceptance. Both viewer histories matched the miss and the first wound die. No wound choice was submitted. The game and launcher exited normally. Both histories verified the last hit result and the new wound offer. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P5-FI7 — Show the current Fight hit die and keep it through Command Re-roll

[PR #52](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/52) merged at 2026-12-19 06:39:31 UTC as `59445df3dcbf9bd3b788a3b8152383884f1f0a2c`. [PR #53](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/53) starts there on `codex/p5-melee-hit-roll`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [B’s confirmed Strike declaration](../development/p5-melee-declaration.md) through the first [Command Re-roll window](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2228). When Core first offers Frenzied Resilience, the preparation helper verifies and declines it as A with A’s current request and revision. The tested interaction always starts at B’s first hit die.

### Implementation

- [x] Show B’s affected fighter, the single hit die in the current window and the offered CP price. Match the precise roll type to the catalog class. Validate the original and current faces, owner, timing, interaction and action copies. Keep other offers generic. Do not display hidden rolls or decide hit success.
- [x] Preserve the issued options. Clear stale roll details and refresh the offer without submitting. Preserve the separate attack-count and Charge 2D6 windows.
- [x] Decline one re-roll and stop at the second hit die. Keep distinct windows separate even when the faces match. Spending CP, replacement dice, wound rolls, saves and damage are outside this check.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera tests, Resources, Managed, Attach and a live decline. Check both histories against the first two recorded rolls, unchanged CP and vehicles, and normal exits.
- [x] **P5HIT-V1 — Inspect the offered hit die.** A waits. Privately hand off to B. Inspect the fighter, die face, CP cost and both choices against the issued offer. Refresh with no acceptance.
- [x] **P5HIT-V2 — Keep the die.** Decline once. Check HTTP 200 and one acceptance. Verify a separate offer for the second roll without stale details. Close without another command and check both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-melee-hit-roll.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `1e31ea99400cab7e286b4ef5fcb64cc2cf390c4a` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [510 checks and both source reviews](evidence/2026-12-19-p5hit-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited. B inspected the first hit roll and its 1 CP price. Refresh returned the same offer. A single committed HTTP 200 decline reached a new hit offer. Both histories confirmed two distinct dice, unchanged positions and CP. The native values matched the verifier, from a first roll of 1 to a second roll of 5. First Fight hit die on the two-model board. Spending CP, replacement dice, wounds, saves, damage and Linux are unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `1e31ea9` has 50 files (985,304,241 bytes). The nested executable SHA-256 is `265a7cad883232a647fcfb56933f6e01e40afc9b2636bb34e500bb6464344046`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-melee-hit-roll.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5hit\1e31ea9\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5HIT-V1 and P5HIT-V2 passed](evidence/2026-12-19-p5hit-visible.json) using Computer Use from 06:53:20 to 06:54:29 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `1e31ea9` at checkpoint `910f1fb` with a separate Core 49.3.0 host. At 1201×721 A waited. The privacy screen led to B’s Melee hit roll with the correct fighter, hit die 4 and 1 CP cost matching preparation. Both choices were present. Refresh kept that offer at revision 256 with zero acceptances. One decline cleared the die and both choices during the update. HTTP 200 and one acceptance appeared at revision 260 with the next hit die of 5, matching the verifier. B left both new choices untouched. The game and launcher exited normally. Both histories verified the two hit roll identities, unchanged CP and models and the decline. The host survived the client and stopped normally. The linked evidence indexes the private reports and 10 screenshots. No owner retest is required.

## P5-FI6 — Choose and review one melee profile against one engaged enemy

[PR #51](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/51) merged at 2026-12-19 06:19:09 UTC as `93730de034f952fd17669b44ad0ff0bc51e540e5`. [PR #52](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/52) starts there on `codex/p5-melee-declaration`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [B’s decline for the selected fighter](../development/p5-selected-fighter.md) through one [melee declaration](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/schemas/proposal-payload.schema.json#L1474).

### Observed variation

A second disposable game on the pinned Core stopped before any dice at a defensive window for A. The first game went directly to B’s Command Re-roll. Preserve the original Strike check and the first hit verification for the direct route. Also verify the four-event alternative against the accepted declaration, attack sequence, A’s target and both viewer histories. Neither route authorizes a second command.

### Implementation

- [x] Support B’s first round melee offer with one placed fighter, one engaged enemy, two fixed profiles on one physical weapon and no selections for abilities or extra attacks. Verify the actor, projection, proposal copies, interaction, models, targets and issued profile bindings. Keep unsupported offers read-only.
- [x] Start with no choice. Let B review a single profile, edit the draft and confirm explicitly. Show the effective attack count from Core. Clear stale selection on refresh, handoff and dispatch. Do not calculate attacks or outcomes.
- [x] Confirm Strike once with all 7 attacks assigned to the offered enemy. Preserve the activation and proposal IDs. Stop at the first stratagem prompt. Core can give A a defensive choice before B’s Command Re-roll. Do not answer either prompt. Exclude split allocations, multiple weapons, extra choices and all subsequent answers.

### Verification

- [x] Run two independent source reviews, offline controls, Editor and Game builds, Unit and Camera tests, Resources, Managed, Attach and one live confirmation. Check both players’ histories, original activation, submitted allocation and resulting decision, and normal cleanup.
- [x] **P5MELEE-V1 — Choose a melee profile.** A waits. Hand off to B. Confirm the fighter and target. Check Strike has 7 and Sweep has 19 attacks. Review Sweep, edit the selection and refresh. Check no draft, no acceptance and no default selection.
- [x] **P5MELEE-V2 — Send the reviewed declaration.** Select Strike and review 7 attacks on A. Confirm once. Expect HTTP 200 and one acceptance. Verify the old controls clear. Expect B’s Command Re-roll after the hit rolls or B waiting for A’s defensive choice. In the latter case hand off to A and verify Frenzied Resilience. Close without another command and verify both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-melee-declaration.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The initial build of `085244a` passed through Managed. The updated verifier replayed both players’ recorded histories on each route, including the defender prompt. Both independent reviews and all checks ran again on the expanded candidate.

The first Managed attempt on the updated source stopped at CORE_START before client launch while the diagnostic still owned a server. It passed on the same verified copy after the diagnostic stopped normally. The failed run is retained separately.

Codex verified runtime `3ad8a1272411cc494cc9b6baf3c1e8a33845c0c4` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [497 checks and both source reviews](evidence/2026-12-19-p5melee-native.json) passed. The first build showed the existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. E02 was unchanged. A waited. B inspected Strike and Sweep. A refreshed offer rejected the previous review and an empty profile selection. One committed HTTP 200 declared Strike. Both histories confirmed one physical weapon, all 7 attacks allocated to A, unchanged models and CP and A’s Frenzied Resilience opportunity. B waited without the ability to submit for A. One placed model per side, one physical weapon, two fixed profiles and one engaged target. Multiple weapons, split allocations, additional attack/ability choices, subsequent answers and Linux are unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `3ad8a12` has 50 files (985,160,369 bytes). The nested executable SHA-256 is `1d318ed5984d75659493f915c88de3aa75b896161f25fb132c3e5b27ec1e8643`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-melee-declaration.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5melee\3ad8a12\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5MELEE-V1 and P5MELEE-V2 passed](evidence/2026-12-19-p5melee-visible.json) using Computer Use from 06:35:47 to 06:38:34 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `3ad8a12` at checkpoint `0d8311a` with a separate Core 49.3.0 host. At 1201×721, A waited. After the privacy screen B saw its fighter, A as the target, Strike with seven attacks and Sweep with 19. Review was disabled until selection. Review showed Sweep alone against A. Edit kept the selection, switching to Strike changed review to seven and Refresh cleared the review and selection at revision 240 with zero submissions. B chose and reviewed Strike again. One Confirm melee click removed both choices during the update. Core accepted once at HTTP 200 and B waited at revision 244. The private handoff to A showed Decline and Frenzied Resilience at revision 245. Neither was submitted. The game and launcher exited normally. Both histories verified the declaration, unchanged CP and models and the resulting stratagem window. The host survived the client and stopped normally. The linked evidence indexes the private reports and 22 screenshots. No owner retest is required.

## P5-FI5 — Inspect Apoplectic Clarity for the selected fighter

[PR #50](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/50) merged at 2026-12-19 06:06:00 UTC as `2ab05ec327ee2998612983845aeb21988c6a866b`. [PR #51](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/51) starts there on `codex/p5-selected-fighter`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Continue [B’s normal Fight activation](../development/p5-fight-activation.md) through the [selected fighter’s optional stratagem window](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/fight.py).

### Implementation

- [x] Show the selected unit, base cost of 1 CP and permission to ignore any or all BS, WS, Hit and Wound modifiers when attacking this phase. Bind the summary to the activation, visible target, current viewer, trigger and catalog effect in the round-one game.
- [x] Preserve the issued choices and keep unfamiliar offers generic. Clear stale details. Leave modifier choices and application to Core.
- [x] Decline once. Stop at B’s melee declaration. Spending CP, applying modifiers and subsequent answers remain outside this check.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live decline. Check both viewer histories, the earlier activation, CP, next decision and normal cleanup.
- [x] **P5CLARITY-V1 — Inspect Apoplectic Clarity.** A waits. Hand off to B. Check the friendly unit, 1 CP cost, optional modifier effect and two choices. Refresh and verify the unchanged offer with zero acceptances.
- [x] **P5CLARITY-V2 — Decline for the selected fighter.** Decline once. Expect HTTP 200, one acceptance, unchanged CP and vehicles and B’s new melee declaration request with no old summary. Close without another submission and check both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-selected-fighter.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The first Editor build of `dd9dbcf` failed with C2664 on an Unreal JSON key comparison. The corrected source uses a case-sensitive string view. Both independent reviews and all checks were repeated.

Codex verified runtime `af7e0206b48bd3fc94d1a8afface8c9e2bfccf31` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [483 checks and both source reviews](evidence/2026-12-19-p5clarity-native.json) passed. The incremental rebuild completed without C++ warnings. Earlier C4701 warnings in the unchanged E02 code remain outside this PR. A waited. B inspected and refreshed the selected fighter’s stratagem offer. One committed HTTP 200 declined it. Both histories showed unchanged CP and vehicles and the new melee declaration for that activation. One decline for the selected fighter in the two-model game. Spending CP, applying modifiers, declaring attacks and Linux are unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `af7e020` has 50 files (984,821,937 bytes). The nested executable SHA-256 is `812e7d4bef9bf4f19e4711f498b93b5a97bcca09cea1fc6858afbd43416cd1cb`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-selected-fighter.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5clarity\af7e020\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5CLARITY-V1 and P5CLARITY-V2 passed](evidence/2026-12-19-p5clarity-visible.json) using Computer Use from 06:17:32 to 06:18:14 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `af7e020` at checkpoint `a43dd6f` with a separate Core 49.3.0 host. A waited and handoff hid the board. B saw Apoplectic Clarity, the friendly fighter, base cost 1 CP, permission to ignore any or all BS, WS, Hit and Wound modifiers when attacking this phase, and two choices. Refresh retained the offer with zero acceptances. One decline cleared the action panel while Core updated. B advanced from revision 236 to 240 with HTTP 200 and one acceptance. The new submit_melee_declaration request displayed its unsupported editor message. No additional answer was sent. The game and launcher exited normally. Both histories verified the decline, unchanged CP and models and the new melee declaration. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P5-FI4 — Focus and select the first fighter

[PR #49](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/49) merged at 2026-12-19 05:53:57 UTC as `4426696bc5e2e1cf65a3f8a488af2611a0de68b7`. [PR #50](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/50) starts there on `codex/p5-fight-activation`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow [the Fight stratagem decline](../development/p5-fight-stratagem.md) to [Core’s activation selection](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/fight.py).

### Implementation

- [x] Show the Fights First band and the single normal activation for B in round one after the Fight stratagem decline. Match the request, eligibility and physical member through the current B projection. Leave unknown offers generic.
- [x] Enable **Show on board** and model-to-row focus. Keep them local. Clear focus when refreshing, submitting or switching viewers. Use the option ID from Core separately from the unit’s identity.
- [x] Submit one normal activation. Stop at B’s Apoplectic Clarity window. Other Fight variants, the next stratagem answer and melee declaration remain separate.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live activation. Verify both viewer histories, the activation, CP, the next decision and normal cleanup.
- [x] **P5FIGHTER-V1 — Find B’s fighter.** A waits. Hand off to B. Check the normal Fights First choice, focus its vehicle, refresh and click the vehicle. Check both directions of highlighting with zero acceptances.
- [x] **P5FIGHTER-V2 — Select the normal activation.** Submit once. Expect HTTP 200, one acceptance, unchanged CP and positions and the new Apoplectic Clarity prompt. Close without answering it and verify both histories and exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-fight-activation.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `37be868c9e1cf3b1a1129fffb0f9458f3dd666dc` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [471 checks and both source reviews](evidence/2026-12-19-p5fighter-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited. After handoff B’s only normal activation had bidirectional focus. Refresh cleared the controls and returned the same request. One committed HTTP 200 selected B’s fighter. Both histories showed unchanged CP and vehicles and the new Apoplectic Clarity window. First normal Fights First activation on the two-model board. Pass, other ordering bands, multiple units, the stratagem response, melee declarations and Linux are unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `37be868` has 50 files (984,696,497 bytes). The nested executable SHA-256 is `418ce652bd3e1601cafb50630be58521f884faed5550c8f7f674e18de7ff38fc`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-fight-activation.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5fighter\37be868\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5FIGHTER-V1 and P5FIGHTER-V2 passed](evidence/2026-12-19-p5fighter-visible.json) using Computer Use from 06:04:14 to 06:05:15 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `37be868` at checkpoint `1735be8` with a separate Core 49.3.0 host. A waited. Handoff hid the board. B saw one normal Fights First activation. Show on board highlighted B’s left vehicle, row and inspector. Refresh cleared focus. Clicking the same vehicle restored the row highlight at zero acceptances. Submit now cleared the previous controls and highlight. B advanced from revision 232 to 236 with HTTP 200, one acceptance and the new Apoplectic Clarity and decline choices. No further answer was sent. The game and launcher exited normally. Both histories verified the selected unit, unchanged CP and models and the new stratagem window. The host survived the client and stopped normally. The linked evidence indexes the private reports and 14 screenshots. No owner retest is required.

## P5-FI3 — Inspect Hack and Slash before choosing a fighter

[PR #48](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/48) merged at 2026-12-19 05:41:57 UTC as `375304e0fef685120afedef82386c7301368c3f0`. [PR #49](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/49) starts there on `codex/p5-fight-stratagem`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow [the two Pile In choices](../development/p4-fight-pile-in.md) to [Core’s Fight stratagem window](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/fight.py#L2379).

### Implementation

- [x] Show B the issued friendly unit, 1 CP base cost and melee AP improvement for this phase. Preserve Core’s choices. Keep other valid offers generic and clear stale details. Include the Pile In limits in the adjacent unsupported movement message flagged in #48.
- [x] Bind the first round’s Fights First window to the current player, turn, visible models, timing, target and catalog effect. Leave eligibility and spending to Core.
- [x] Decline once using the current option. Stop at B’s pending normal Fight activation. Spending CP, selecting a fighter and declaring melee attacks remain outside this check.

### Verification

- [x] Run independent source and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live decline. Verify both histories, active unit, CP and clean shutdown.
- [x] **P5HACK-V1 — Inspect Hack and Slash.** Open as A and wait. Hand off to B. Inspect target, base cost, effect and choices, then refresh. Expect the same offer with zero acceptances.
- [x] **P5HACK-V2 — Decline before selecting a fighter.** Decline once. Expect HTTP 200, one acceptance, unchanged CP and positions, and B’s normal Fight activation without the earlier summary. Close without activating and verify both player histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-fight-stratagem.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `dc6d82777b12ab44c20e14d0a420550e8402910a` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [459 checks and both source reviews](evidence/2026-12-19-p5hack-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B inspected the friendly target and base cost. Refresh returned the same choices. B declined once with a committed HTTP 200. Both histories confirmed the decline and pending normal Fight activation without changes to vehicles or CP. Only the initial two-vehicle decline. Spending CP on Hack and Slash, selecting a fighter, other windows and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `dc6d827` has 50 files (984,521,905 bytes). The nested executable SHA-256 is `ee85e6131963baa93574f531fb0cf9f72cb742cfa14593c37e850be0db9b45f0`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-fight-stratagem.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5hack\dc6d827\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5HACK-V1 and P5HACK-V2 passed](evidence/2026-12-19-p5hack-visible.json) using Computer Use from 05:52:06 to 05:52:56 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `dc6d827` at checkpoint `e14f901` with a separate Core 49.3.0 host. A waited with no private controls. After handoff B saw Fights First, the friendly unit, 1 CP base cost, melee AP improvement for this Fight phase and both issued choices. Refresh preserved revision 228 and zero acceptances. B declined once. The summary and buttons cleared while updating. HTTP 200 and one acceptance advanced B to revision 232 with one normal Fight activation. The fighter remained unselected. The game and launcher exited normally. Both viewer histories confirmed the decline, unchanged vehicles and CP, and one normal Fight activation for B. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P4-FI1 — Review Pile In movement and staying in place

[PR #47](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/47) merged at 2026-12-19 05:24:43 UTC as `8587835b83e03f18d68d0be7810a29d23be66a4d`. [PR #48](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/48) starts there on `codex/p4-fight-pile-in`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [Fight start example](../development/p5-battle-shock-result.md) with A declining. Consult [Core’s Fight movement fields](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/schemas/proposal-payload.schema.json#L1059) and [Pile In validation](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/fight_pile_in_validation.py).

### Implementation

- [x] Support a 3-inch Pile In for one placed ground model and one opposing model in the two-vehicle game. Use the current viewer’s actor, revision, unit, enemy and exact board. Active player and decision actor can differ.
- [x] Review one direct path with the authoritative start pose and one destination. Provide a separate reviewed choice to stay in place with neither witness nor target list. Cancel and Edit do not submit. Require fresh review after any change.
- [x] Verify B moves a quarter inch toward A. Hand off for A’s choice to stay. Stop at B’s Hack and Slash stratagem window. Further actions, multiple models, waypoints and Consolidate remain outside this proof.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and both live answers. Verify both viewer histories, movement, CP, the next decision and normal cleanup.
- [x] **P4PILE-V1 — Review B’s Pile In.** A waits. Hand off to B, check the target and limit, review (29.25, 57.46) facing 180, cancel and refresh with zero acceptances. Review again and confirm once. Expect HTTP 200 and a wait for A.
- [x] **P4PILE-V2 — Stay in place as A.** Hand off. Check B as target, review staying, cancel and review again. Confirm once and stop before the next action. Verify HTTP 200, both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-fight-pile-in.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `633c241dee7a16ba9f3f7772fd08b9704220072f` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [450 checks and both source reviews](evidence/2026-12-19-p4pile-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B reviewed a quarter-inch Pile In, cancelled and refreshed before confirming one direct path. A reviewed staying in place, edited, reviewed again and confirmed. Both HTTP 200 results committed once. Both histories verified the path and target, the separate five-field Stay, unchanged A and CP, and B’s Hack and Slash window. Two single-model units with the standard limit. Waypoints, additional members, other variants, Consolidate and Linux are unverified. The unsupported movement message still omits Pile In limits. Update the wording with the next Fight HUD change.

### Verified Windows copy

The tested Windows x64 Development Game at `633c241` has 50 files (984,279,217 bytes). The nested executable SHA-256 is `ff232dfd10be835549b530a6b1bb54373c028eac913fa903d48e8354f7948c60`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-fight-pile-in.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4pile\633c241\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4PILE-V1 and P4PILE-V2 passed](evidence/2026-12-19-p4pile-visible.json) using Computer Use from 05:39:16 to 05:41:14 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `633c241` at checkpoint `fd85299` with a separate Core 49.3.0 host. A waited behind a separate viewer boundary. B saw the 3-inch limit, A as enemy, and a start at (29.5, 57.46) facing 180°. The pink preview and destination (29.25, 57.46) cleared on Cancel. Refresh kept revision 219 with zero acceptances. After a new review B confirmed once. HTTP 200 and one acceptance at revision 223 left B waiting. After private handoff, A saw B as enemy and reviewed staying with no preview. Cancel returned to editing at revision 224 with zero acceptances. A reviewed again and confirmed once. HTTP 200 and one acceptance at revision 229 left A waiting for B. The game and launcher exited normally. Both viewer histories verified the path, A’s unchanged pose, CP and B’s next stratagem choice. The host survived the client and stopped normally. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P5-FI2 — Read the Battle-shock result

[PR #46](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/46) merged at 2026-12-19 05:13:25 UTC as `cb085ccd8088480677365d952e7795f1af438856`. [PR #47](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/47) starts there on `codex/p5-battle-shock-result`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Extend [Fight start](../development/p5-fight-start.md) using the public [Battle-shock resolution](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/catalog_selected_target_battle_shock.py).

### Implementation

- [x] Show B the result of selecting A’s vehicle with Terror of Khorne during B’s first Fight phase. Display the enemy unit, two dice, -1 modifier, total, Leadership and Core’s pass or fail above the waiting message. Do not re-roll or submit another command.
- [x] Use one bounded history read for the accepted selection. Bind both cursors, viewer, revision interval, request, response, modifier, roll, outcome and A’s next choice. On absent, incomplete or conflicting history keep the accepted command and omit the result. Clear it on refresh, handoff and invalidation.
- [x] Stop at A’s reciprocal offer. Exclude persistent history, other Battle-shock sources, special modifiers and submitting A’s choice. Reuse the Fight start helper and integration test, with result checks added.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live selection. Check both outcomes synthetically, malformed and stale history, both real viewer histories, unchanged poses and CP, and process cleanup.
- [x] **P5SHOCK-V1 — Read the recorded test.** Open as A, hand off to B and select A’s vehicle once. Check one acceptance, HTTP 200 and the result above the wait. Compare the displayed unit, dice, modifier, total, Leadership and outcome to Core.
- [x] **P5SHOCK-V2 — Clear the result.** Refresh as B without a new submission. Check the result disappears. Hand off to A, confirm the reciprocal offer without the old result, then close without submitting. Verify both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-battle-shock-result.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `afefbcadc8c395ff085c5e9bf1f465848c238fb3` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [432 checks and both source reviews](evidence/2026-12-19-p5shock-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. B selected A’s vehicle once. The native client and both histories agreed on 2 + 4 - 1 = 5, a failed test against Leadership 6. Refresh cleared the result. Handoff showed A’s own ability. Both histories verified the recorded test and unchanged poses and CP. B’s fresh round-one selection in a two-vehicle game. Persistent history, other Battle-shock sources, A’s submission and Linux are unverified. The new Fight controls test malformed and stale history. They do not simulate a failed history GET or a callback after shutdown.

### Verified Windows copy

The tested Windows x64 Development Game at `afefbca` has 50 files (983,971,505 bytes). The nested executable SHA-256 is `c6ce56b24b2a990c2bc36690fbe1452f8a9252e405092337095204e5757389f7`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-battle-shock-result.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5shock\afefbca\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5SHOCK-V1 and P5SHOCK-V2 passed](evidence/2026-12-19-p5shock-visible.json) using Computer Use from 05:22:59 to 05:23:59 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `afefbca` at checkpoint `b48da3a` with a separate Core 49.3.0 host. A saw no previous result. After a private handoff B selected A’s vehicle once at revision 204. Above the wait, the HUD showed a failed Battle-shock test on A’s unit with 2 + 1 - 1 = 2 against Leadership 6. One acceptance and HTTP 200 were visible at revision 213. Both histories confirmed every value. The result disappeared during refresh and stayed cleared when B returned to revision 213 with one acceptance. After handoff A saw the reciprocal choice against B at revision 214, with no prior result and no commands issued by A. The game and launcher exited normally. Both viewer histories confirmed the displayed result, unchanged vehicles and CP and A’s pending decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 12 screenshots. No owner retest is required.

## P5-FI1 — Show a Fight start ability for both players

[PR #45](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/45) merged at 2026-12-19 04:54:44 UTC as `975918c5b9c13ce1c9c7acca9419e2a619370143`. [PR #46](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/46) starts there on `codex/p5-fight-start`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [Crushing Impact decline](../development/p5-crushing-impact.md) sets up this choice. See Core’s [catalog options](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/catalog_selected_target_decisions.py) and [Battle-shock resolution](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/catalog_selected_target_battle_shock.py).

A separate diagnostic reached A’s reciprocal offer after B’s selection. An exploratory attempt to continue past that boundary returned HTTP 409. The helper sent B’s revision for A’s command. In this game A’s starting revision was 205 and B’s was 204. Any follow-up must read A’s current request and revision together. This attempt supplies no evidence for a subsequent Fight action.

### Implementation

- [x] Explain the optional Terror of Khorne choice for the acting viewer at Fight start. Show the source unit, one offered enemy and the forced Battle-shock test with its -1 modifier. Respect the decision actor even when the active player differs.
- [x] Require a consistent turn, catalog, model-free unit binding, offered selection and effect. Keep both original immediate actions and fall back to the original buttons on unfamiliar finite offers. Clear the summary on submit, refresh and handoff.
- [x] Let B select A’s vehicle once in the two-vehicle game. Leave the roll and outcome to Core. Stop at A’s reciprocal choice. Result presentation, further actions and additional abilities need separate evidence.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live selection. Check both histories for the issued selection, Battle-shock roll and outcome, unchanged poses and CP, A’s pending choice and cleanup.
- [x] **P5TERROR-V1 — Inspect the Fight ability.** Check that A waits without B’s details. Hand off to B. Check the ability, source, enemy, -1 modifier and both choices. Refresh with zero acceptances.
- [x] **P5TERROR-V2 — Select A and hand off.** B selects A once. Check HTTP 200, one acceptance and a wait without the old offer. Hand off to A and confirm A’s own offer targeting B. Leave it untouched. Close and verify both histories and normal exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-fight-start.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

The first candidate `cdbebcf` could label conditional effects as guaranteed tests and accepted a decimal modifier. The revision checks the exact integer token, unconditional effect, timing, target and hook. New tests verify the original buttons survive when these details disagree. A separate follow-up diagnostic using A’s own revision also resolved the earlier HTTP 409 and reached B’s Pile In. It does not count toward the HUD proof.

Codex verified runtime `83429096054f6f7614b94eb08027f08dc76c29ec` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [429 checks and both source reviews](evidence/2026-12-19-p5terror-native.json) passed. Existing C4701 warning for Origin in E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited during Fight. B refreshed and selected A’s vehicle once. HTTP 200 and a single accepted action preceded a wait for A. The handoff revealed A’s own offer targeting B. Both histories confirmed the forced Battle-shock test at -1, the roll and its resolution, unchanged vehicles and CP, and A’s pending decision. One selection and a reciprocal offer in the two-vehicle game. Presenting the result, acting on A’s offer, movement and Linux need separate verification.

### Verified Windows copy

The tested Windows x64 Development Game at `8342909` has 50 files (983,717,041 bytes). The nested executable SHA-256 is `d334c579159a1864edb46b17a37c6aef71f5493db6ba2d08a3438b8f8a8a78b8`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-fight-start.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5terror\8342909\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5TERROR-V1 and P5TERROR-V2 passed](evidence/2026-12-19-p5terror-visible.json) using Computer Use from 05:11:47 to 05:12:40 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `8342909` at checkpoint `12e9582` with a separate Core 49.3.0 host. A saw a waiting message at revision 205. A private handoff revealed B’s Terror of Khorne offer, source, enemy, the -1 Battle-shock modifier and both immediate actions. Refresh left B at revision 204 with no acceptances. B selected A once. The summary and buttons disappeared during the update. B then waited with HTTP 200 and one acceptance at revision 213. After a private handoff, A saw the source and enemy reversed at revision 214 with both choices intact. Neither was submitted. The game and launcher exited normally. Both viewer histories confirmed the selection, Battle-shock resolution, unchanged poses and CP and the pending reciprocal decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 12 screenshots. No owner retest is required.

## P5-CH5 — Inspect Crushing Impact after a Charge

[PR #44](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/44) merged at 2026-12-19 04:42:26 UTC as `46946fbfea137e83d547c3b14afeca56bc4178b1`. [PR #45](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/45) starts there on `codex/p5-crushing-impact`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [Charge Move proof](../development/p4-charge-move.md) reaches this decision. See the [Core timing candidate builder](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/stratagem_timing_candidates.py).

### Implementation

- [x] Explain one ordinary post-Charge Crushing Impact offer for the actor. Show the issued source unit, model, enemy and base CP cost. Preserve both original finite commands and their immediate submission semantics. Core owns legality and the actual cost.
- [x] Require the correct viewer, trigger, catalog, binding, effect selection and one matching placed model per side. Keep unfamiliar finite options usable without the summary. Invalidate the details on submission, refresh or handoff.
- [x] Verify one decline in the two-vehicle game through B’s Terror of Khorne request. Stop at that decision. Spending CP, damage, additional bindings and Fight actions require separate proof.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live decline. Verify both viewer histories, unchanged poses and CP, Charge completion, the Fight request and cleanup.
- [x] **P5IMPACT-V1 — Inspect Crushing Impact.** A waits without B’s controls. Hand off to B. Check the source model and unit, A’s target, base 1 CP and both choices. Refresh and check the same offer with zero acceptances.
- [x] **P5IMPACT-V2 — Decline and enter Fight.** Submit Decline Stratagem Window once. Expect HTTP 200, one acceptance and B’s Fight choices. Leave those untouched. Close and check both histories and normal process exits.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-crushing-impact.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Codex verified runtime `781243e474dd662e75cc6e204e5d11bde39fd80e` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [417 checks and both source reviews](evidence/2026-12-19-p5impact-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A waited during Charge. B saw the charging unit, model, enemy and base cost of 1 CP. One HTTP 200 decline closed the window. Both histories confirmed unchanged vehicles and CP, the end of Charge and B’s pending Terror of Khorne choice. One post-Charge decline in a two-vehicle game. Paying for Crushing Impact, damage, other bindings, submitting a Fight action and Linux are outside this proof.

### Verified Windows copy

The tested Windows x64 Development Game at `781243e` has 50 files (983,454,385 bytes). The nested executable SHA-256 is `34e99c94bace655a32aaf8700de76e6b63166534615d51b34d40b7317c383914`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-crushing-impact.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5impact\781243e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5IMPACT-V1 and P5IMPACT-V2 passed](evidence/2026-12-19-p5impact-visible.json) using Computer Use from 04:53:01 to 04:53:59 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `781243e` at checkpoint `ae96c44` with a separate Core 49.3.0 host. A saw Charge and a waiting message without B’s controls. A private handoff exposed B’s Crushing Impact offer. The 1201 × 721 window showed B’s unit and model, A’s enemy unit, base 1 CP and both original choices. Refresh kept revision 194 with zero accepted actions. B selected Decline Stratagem Window once. The summary and commands cleared during the update. Fight appeared at revision 204 with HTTP 200 and one acceptance. The options to pass or select A’s vehicle were left untouched. The game and launcher exited normally. Both viewer histories confirmed the decline, unchanged poses and CP and the pending Terror of Khorne decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P5-CH4 — Explain a missed Charge

[PR #43](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/43) merged at 2026-12-19 04:21:28 UTC as `b1ecf6762316998f20ef72d6e4b2d83980e5642a`. [PR #44](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/44) starts there on `codex/p5-charge-miss`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See the [Charge roll contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3068) and [resolution events](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/charge_roll_flow.py#L310-L325).

### Related Core gap

- [ ] **P4-CH2 — Decline an optional move after choosing a target.** Blocked by [Core #867](https://github.com/SobolGaming/Warhammer_40k_AI/issues/867). A Windows HTTP check on 2026-12-19 submitted the six documented fields with empty targets and no witness once. Core 49.3.0 returned HTTP 400 `canonical_schema_invalid`. Both revisions, pending requests, proposals, vehicle poses and CP ledgers stayed unchanged. The host stopped normally. The [schema](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/schemas/proposal-payload.schema.json#L1048) requires a witness that the [engine forbids](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/charge.py#L372). The error did not name the rejected field. Retest the issued optional move once on a compatible pin before adding a separate review and confirmation. Require one recorded decline, unchanged poses and no Fights First grant. This is separate from declining a re-roll or declining target selection.

### Implementation

- [x] After the actor declines the first Charge re-roll, show both settled dice, the total, the charger and Core's no-move result above the waiting state for the next player. Use the existing two-vehicle game with an initial roll below 11. Stop at B’s Movement decision.
- [x] Require a single accepted submission and matching viewer, game, revision, decision, result, original roll and resolved events. Read only the bounded public event range for that command. Hide stale or incomplete outcomes, preserve the known acceptance and usable projection on history failure, and clear the outcome on refresh or handoff.
- [x] Check both viewer histories and poses. Distinguish the next turn’s CP gains from a spend. No re-roll replacement, reachable-target result, move, Fight or general history browser in this change.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live short Charge. Verify both histories and cleanup.
- [x] **P5MISS-V1 — Inspect the short roll.** Open as A, check both faces and total. Refresh, hand off privately to B and back. Expect the same offer, zero accepted commands and no controls for B.
- [x] **P5MISS-V2 — Keep the dice and inspect the outcome.** Decline once. Expect HTTP 200, one acceptance, the original dice and a clear missed Charge message while A waits. Refresh to clear the result and hand off to B. Check Movement, then close. Verify both histories, unchanged vehicles and normal CP gains.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-charge-miss.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Reviews of `e9d0bf8` found that the client could request more events than the command produced, accept incomplete copies of a result, and use a different test variable from the guide. The repair limits the read to the receipt’s visible event count, checks the source IDs, roll trace, budget and phase completion, and aligns the test instructions. A further review of `c97ddd1` found that the footer could still show a missed Charge during refresh. The live check now requires a neutral refresh message immediately.

Codex verified runtime `e319e785570a5a7a8b413b7c2112835397f02d20` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [409 checks and both source reviews](evidence/2026-12-19-p5miss-native.json) passed. No C++ warning found in the final packaging log. Earlier full rebuild reported existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. A’s short roll survived refresh and handoff. B had no Charge controls. A declined the re-roll once, received one accepted HTTP 200 and saw both original faces, the charger and no move while waiting. Refresh cleared the result. B had the next Movement decision. Both histories confirmed the roll, unchanged vehicles, no spend and two command phase gains. One initial unmodified ground Charge in the two-vehicle game. No replacement roll result, multiple chargers, move decline, Fight controls or Linux proof.

### Verified Windows copy

The tested Windows x64 Development Game at `e319e78` has 50 files (983,268,017 bytes). The nested executable SHA-256 is `18b0cbb1a6ad3a9c1257c2d5a5abc74d1696d890aea9f17a7426a5cd3e4c9c20`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-charge-miss.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5miss\e319e78\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5MISS-V1 and P5MISS-V2 passed](evidence/2026-12-19-p5miss-visible.json) using Computer Use from 04:40:40 to 04:41:43 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `e319e78` at checkpoint `cfbc86e` with a separate Core 49.3.0 host. A saw 4 + 2 for a pending total of 6 and the one CP re-roll. Refresh preserved revision 106 with zero acceptances. B waited without the roll or either button. A's offer returned unchanged after private handoff. A declined once. HTTP 200, one acceptance and revision 154 accompanied the original dice and sum, A’s charger and “No Charge Move possible” above the waiting state. A capture during refresh showed a neutral syncing footer and no result. The result remained cleared after refresh. After handoff B saw the Movement choice for one Khorne Lord of Skulls. No further command was sent. The game and launcher exited normally. Both player histories confirmed the missed Charge, unchanged poses and normal CP gains without a spend. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P4-CH1 — Make a ground Charge Move

[PR #42](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/42) merged at 2026-12-19 03:58:23 UTC as `ec98f8fc034cf44c773f69be2de8847254924c6a`. [PR #43](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/43) starts there on `codex/p4-charge-move`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [Phase 15B contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3180) and [proposal flow](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/charge_proposal_flow.py#L192).

### Implementation

- [x] Use the existing path editor for one placed model, one already committed enemy and a standard ground Charge in the actor’s Charge phase. Show the target and issued limit. Preview the vehicle using its rectangular support and edited facing. Bind the current proposal, roll, unit, player and board. Keep unsupported proposals explicit.
- [x] Keep review and local cancellation separate from submission. Send only the current committed target and public path with the exact issued identifiers. Leave legality, movement and subsequent decisions to Core.
- [x] Prepare a two-vehicle game using public commands. Confirm a single path as B and stop at the next decision. No-move submissions, mandatory or multiple targets, reactive charges, multi-model movement and Fight remain separate.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live Charge Move. Check both histories, poses and cleanup.
- [x] **P4CHMOVE-V1 — Review the path.** Open as A, check waiting and hand off privately to B. Verify the target, limit and start. Review (29.5, 57.46) at 180 degrees. Cancel and refresh. Expect the same offer and no submission.
- [x] **P4CHMOVE-V2 — Complete the move.** Review again. Confirm once. Check HTTP 200, one acceptance and a new request. Close and verify both histories, the recorded path, authoritative poses and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-charge-move.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Review of `6491cb7` found that same-revision recovery compared only model rows. The repaired version also binds the displayed terrain, objectives and bounds to the draft. A regression changes the bounds with an otherwise identical offer. Review of `10c4542` found the short route hidden under the token and a boolean coordinate ambiguity in the verifier. The preview now raises Charge segments and waypoints above both footprints. The verifier rejects booleans in every copy of the path. That build's separate live preparation rolled a natural 2 and stopped before the move.

Codex verified runtime `94b256cadf27bf6d696f3ba7e200ee7a4bf069b1` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [400 checks and both source reviews](evidence/2026-12-19-p4chmove-native.json) passed. Existing C4701 warning for Pixel in E02WorldInputTests.cpp in the packaging log. No change to E02 in this PR. A waited without movement controls. B reviewed and cancelled the path before refreshing. One HTTP 200 accepted commitment moved B from (31.25, 57.46) to (29.5, 57.46), facing 180 degrees. Both histories verified one displacement, target engagement, Fights First and the pending stratagem. A’s pose and both CP ledgers were unchanged. One reachable and committed target. One ordinary single-vehicle path in the Disruption game. Optional no-move submissions, required or multiple targets, reactive movement, Flight, multi-model Charge, Fight and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `94b256c` has 50 files (983,036,593 bytes). The nested executable SHA-256 is `972b01c26fadac8c1baccf549266ecea11e2e73ce0f05ed9fe27bb751ffd2d41`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-charge-move.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4chmove\94b256c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4CHMOVE-V1 and P4CHMOVE-V2 passed](evidence/2026-12-19-p4chmove-visible.json) using Computer Use from 04:18:41 to 04:20:40 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `94b256c` at checkpoint `8e037b3` with a separate Core 49.3.0 host. A saw only a waiting message. After private handoff B saw the committed A vehicle and the correct 8-inch limit. The inspector showed (31.25, 57.46) at 180 degrees. Review showed (29.5, 57.46) at 180 degrees and a pink rectangular footprint. The short amber line was faint at compact size and distinct above the preview when maximized. Cancel and refresh restored the same offer at B revision 190 with zero acceptances. B reviewed the path again and confirmed once. Core returned HTTP 200, one acceptance and revision 194. The inspector showed B at (29.5, 57.46). The preview cleared and the Crushing Impact and Decline Stratagem Window choices appeared. Neither was submitted. The game and launcher exited normally. Both histories confirmed the path, engagement, Fights First and unchanged CP ledgers. The host survived the client and stopped normally. The linked evidence indexes the private reports and 30 screenshots. No owner retest is required.

## P5-CH3 — Select a Charge target

[PR #41](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/41) merged at 2026-12-18 23:29:42 UTC as `3b41728dd90dc86f35fdd7ceffa6ea157214bbf7`. [PR #42](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/42) starts there on `codex/p5-charge-target`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See [the public decision contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3046) and [target selection](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/charge_target_continuation.py#L121-L182).

### Implementation

- [x] Show the charging unit, final roll, current movement limit and Core distance to one reachable target. Keep the issued target and decline options distinct. Preserve labels and IDs. Never calculate or infer target legality.
- [x] Require the same active player, game, roll context, target identity and matching payload copies. Other requests keep their generic choices. Withhold the controls from the other player and clear the summary with the projection.
- [x] Prepare a close two-vehicle game through public commands. Send one offered target choice as B. Stop at the resulting Charge movement request. Charge movement, reactions, multiple targets and later Fight decisions are separate.

### Verification

- [x] Run independent code and requirements reviews, offline controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live Charge target submission. Check both event histories and cleanup.
- [x] **P5TARGET-V1 — Read the target choice.** Open as A. Verify waiting, then hand off privately to B. Confirm the correct charger, roll, limit, distance and two choices. Refresh and verify that the offer survives with no submission.
- [x] **P5TARGET-V2 — Commit one target.** Choose A’s vehicle once. Check HTTP 200, one acceptance and the next request. Send no move. Close the game and verify the committed target, the next decision, unchanged poses and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-charge-target.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-19

Source review of `6b62066` found that missing dice or dice from another player could produce the target summary. The repair checks the original roll ID, roll type, player, specification, settled faces and total, including a whole-roll replacement. A second review of `9198eec` led to comparing the modifier lists and linking the target action to the preceding roll in the live verifier. Inconsistent input keeps the issued options without a summary.

Codex verified runtime `c855047c61705858e0f596d450550aeb053caa8f` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [390 checks and both source reviews](evidence/2026-12-19-p5target-native.json) passed. Existing C4701 warning for Origin in E02WorldProofGameMode.cpp. No change to E02 in this PR. In Disruption layout 3 B received one target 2.25 inches away and a separate decline. B’s summary survived refresh and a round trip through A, who had no target controls. One HTTP 200 accepted and committed choice led to the Charge Move request. Both viewer histories confirmed the target and movement authority with no pose or CP changes. One ordinary ground Charge with an available target. Earlier setup experiments received HTTP 409 with an unavailable disposition and HTTP 422 for B’s Normal Move. The Disruption diagnostic confirmed enemy_engagement_range_transit_forbidden for the 1.3-inch gap. This test uses a larger gap. Multiple targets, mandatory or replaced targets, path editing, reactions, Fight and Linux execution remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `c855047` has 50 files (982,847,665 bytes). The nested executable SHA-256 is `3cb204ddfc910fd11d936b72442353186aa91369804a4a58fcde31a6c68ad084`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-charge-target.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5target\c855047\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5TARGET-V1 and P5TARGET-V2 passed](evidence/2026-12-19-p5target-visible.json) using Computer Use from 03:56:41 to 03:57:40 UTC on 2026-12-19. Codex launched the Windows x64 copy built from `c855047` at checkpoint `e2ddf11` with a separate Core 49.3.0 host. Player A saw only the waiting panel. The privacy screen hid the board. B’s vehicle had a roll of 4, a 4.00-inch limit and A’s vehicle 2.25 inches away, matching the receipt. Both target and decline were available before and after refresh with zero acceptances. Choosing A’s vehicle once changed B’s revision from 186 to 190 with HTTP 200 and one acceptance. The target controls disappeared and the movement request was explicitly unsupported. No move was sent. The game and launcher exited normally. The verifier compared both event histories, the selected target, unchanged poses and CP ledgers. The host survived the client and stopped normally. The linked evidence indexes the private reports and 9 screenshots. No owner retest is required.

## P5-CH2 — Read the Charge roll and re-roll both dice

[PR #40](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/40) merged at 2026-12-18 23:18:33 UTC as `fc26fdbc90cdccfe6dc29bc26646d667cee6337f`. [PR #41](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/41) starts there on `codex/p5-charge-roll`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See [Core’s Charge re-roll tests](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/unit/test_charge_rerolls.py), [the resolution flow](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/charge_roll_flow.py#L270-L345) and [Charge unit selection](../development/p5-charge-selection.md).

### Implementation

- [x] On A’s initial unmodified 2D6 Charge offer, show the unit, both ordered faces, pending total and Core’s CP cost. Explain that using Command Re-roll replaces both dice together. Keep both issued options and preserve the separate shooting and die-choice flows.
- [x] Match the trigger, current player, window and legal actions. Other viewers cannot submit or see this summary. Unsupported shapes keep the generic finite presentation. Clear the summary when the projection changes.
- [x] Prepare from Charge unit selection. Use Command Re-roll once. Verify the spend and both dice using Core records. Accept the resulting decision without choosing a target, moving, or predicting reach in the client. Outcome presentation, Charge targeting and movement are separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a real Charge re-roll against Core. Check both viewer histories, CP transactions and host cleanup.
- [x] **P5CHROLL-V1 — Inspect the Charge roll.** Open A’s prepared game. Read both faces, their sum, one CP and the replacement explanation. Refresh, then hand off privately to B and back. Expect B to wait and A to retain the original offer with zero accepted commands.
- [x] **P5CHROLL-V2 — Replace both dice.** Choose Command Re-roll once. Check HTTP 200, one acceptance and a fresh request without the old summary. Do not send a second command. Close the game. Verify both histories, the original faces, replacement of both dice, one CP spend and normal shutdown.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-charge-roll.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required.

### Windows checks on 2026-12-18

Codex verified runtime `a4185f65e1a569d8c5dd6e9b0f0965ffcf2bd1d9` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [381 checks and both source reviews](evidence/2026-12-18-p5chroll-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A’s two dice and issued one CP price persisted through refresh and private handoff. B could not submit. One Command Re-roll received HTTP 200 and an accepted commitment. Both histories verified the single spend, replacement of both dice, the resolved roll and subsequent CP transactions. The client exposed the next request without an intermediate die choice. One initial ground Charge roll in the two-vehicle game. The new action panel describes the offer. Charge outcome presentation, targets, movement, Fight, later re-rolls and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `a4185f6` has 50 files (982,615,729 bytes). The nested executable SHA-256 is `07e0b58000131191eff5ccfba851d859a5727cd9caaaede690f2418db7ac7131`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-charge-roll.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5chroll\a4185f6\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5CHROLL-V1 and P5CHROLL-V2 passed](evidence/2026-12-18-p5chroll-visible.json) using Computer Use from 23:27:51 to 23:28:51 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `a4185f6` at checkpoint `ab788be` with a separate Core 49.3.0 host. A’s vehicle showed 6 + 3 for a pending 9, one CP and a clear explanation that Command Re-roll replaces both dice. Both histories confirmed the faces. Refresh and private handoff preserved A’s choices and zero acceptances. B saw only a waiting message. A clicked Command Re-roll once. HTTP 200 and one acceptance. The offer cleared without a die-selection prompt and A waited for B’s Movement decision. Both histories, CP records and the pair of replacement dice verified. One viewport drain marker was logged. The game and launcher exited normally. The verifier compared both histories, the original faces, the replacement and CP transactions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P5-CH1 — Choose a charging unit

[PR #39](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/39) merged at 2026-12-18 23:03:50 UTC as `676d7e1035d3bb509d0b75fac1e96a85277a070f`. [PR #40](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/40) starts there on `codex/p5-charge-selection`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See [Charge decisions](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3039-L3051), the [Charge roll flow](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/charge_roll_flow.py#L76-L136) and [vehicle inspection](../development/p3-rectangular-hulls.md).

### Implementation

- [x] Present an ordinary Charge unit selection with a separate completion option. Bind simple ground units to the same viewer’s live board membership. Preserve Core IDs, labels and order. Keep flight, modifier variants and interrupted requests on the generic finite path.
- [x] Support local preview from the option and board without submitting. Clear focus on refresh and private handoff. Only the actor has submission controls.
- [x] Prepare a two-vehicle game through public commands, move A normally and skip Shooting. Submit one issued unit. Stop at the Charge Command Re-roll offer. The roll summary, grants, target choice, Charge Move and Fight remain separate. This fixture does not resolve the Overwatch gap.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live Charge unit selection. Verify both viewer histories, unchanged poses and host cleanup.
- [x] **P5CHARGE-V1 — Preview the charger.** Open as A. Check the unit and completion choices. Use Show on board, inspect the hull, refresh, then select the same unit on the board. Hand off privately to B and back. Check that B has no controls and A has both choices and zero accepted commands.
- [x] **P5CHARGE-V2 — Select the charging unit.** Submit A’s vehicle once. Check HTTP 200, one acceptance and the stratagem choices. Leave the offer pending. Close and verify one selection, the initial Charge roll, no movement during selection, both histories and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-charge-selection.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `339751263e7320fc75de13a98201f7d0928c741c` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [372 checks and both source reviews](evidence/2026-12-18-p5charge-native.json) passed. The first review found that flight variants disabled unrelated ground previews and a mismatched action could pass verification. The revised client checks completion IDs with exact case, keeps ordinary ground units selectable beside flight variants and tests the legal action against the specific roll. The initial build warned about Round and the existing E02 Pixel and Origin variables. Initializing Round removed the new warning. The final incremental build still reports C4701 for Origin in E02WorldProofGameMode.cpp. No E02 change. A’s charger and the completion option survived refresh and a private handoff. Only the charger mapped to a board model and only A had options. One unit choice was accepted. Both histories linked the selection to the initial Charge roll and the pending Command Re-roll offer. Models and CP ledgers stayed unchanged during selection. One ordinary ground unit after a Normal Move. Mixed choices were tested synthetically. The existing parser still rejects option IDs differing only in case. No Charge re-roll decision, charge target selection, Charge Move, Fight, Overwatch fix or Linux proof.

### Verified Windows copy

The tested Windows x64 Development Game at `3397512` has 50 files (982,507,697 bytes). The nested executable SHA-256 is `598aab9fe745a7e75efa20e0aaa91f6ad774deaaba19f5dce751680428d185a1`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-charge-selection.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5charge\3397512\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5CHARGE-V1 and P5CHARGE-V2 passed](evidence/2026-12-18-p5charge-visible.json) using Computer Use from 23:16:49 to 23:17:45 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `3397512` at checkpoint `aa546ec` with a separate Core 49.3.0 host. A saw Complete Charge Phase and one vehicle. Show on board highlighted its hull, unit and inspector. Refresh cleared focus. A board click selected the same unit. Both privacy covers worked, B could only wait and A returned to both choices with zero accepted commands. One Submit now on the vehicle returned HTTP 200 and one acceptance. Core replaced unit selection with Decline Stratagem Window and Command Re-roll. The offer was left pending. One viewport drain marker was logged. The game and launcher exited normally. The verifier checked both histories, unchanged poses and CP ledgers. The host survived the client and stopped normally. The linked evidence indexes the private reports and 13 screenshots. No owner retest is required.

## P5-SH7 — Show the result of a re-rolled attack die

[PR #38](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/38) merged at 2026-12-18 22:47:54 UTC as `3008979769521958b9e6ff69c8f7f10cc9eb8344`. [PR #39](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/39) starts there on `codex/p5-attack-outcome`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See the public [command checkpoint](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/adapters/session_protocol.py#L123-L152), [viewer event pages](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/adapters/server_sync.py#L188-L224) and [roll contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2586-L2606).

### Implementation

- [x] After the supported private die choice, show its position, original face, replacement, roll total and the separate gathered attack count returned by Core. Support a single gathered row at pool zero. Leave the next decision independent. Clear the summary on refresh, handoff, another action or shutdown.
- [x] Read at most one bounded event page as the same player after a validated committed acceptance and a matching projection. Check viewer, request, selected position, roll, cursor bounds, revisions, projection hash and next decision before displaying the result. Never derive a modifier, expose raw events in the HUD or request administrator history.
- [x] On incomplete, stale or failed history omit the annotation and keep the authoritative next decision and command outcome intact. Never replay the command for a failed read. Broader battle history, wound and damage summaries and additional pools remain separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live private die selection. Check both viewer histories, CP and host cleanup.
- [x] **P5OUTCOME-V1 — Read the attack count.** Open as A. Note both faces privately. Pick Die 2 once. Expect HTTP 200, one acceptance, the next decision, original and replacement face, updated roll total and separate attack count. A same-face result is valid. Compare the result with Core’s recorded count.
- [x] **P5OUTCOME-V2 — Clear the result.** Hand off to B and back to A, then refresh. The prior result must remain absent. Do not select another action. Close and verify both histories, one replacement, the reported count and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-attack-outcome.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

CODE review requested changes to `fc341a8`. Matching copies of a replacement roll could omit its specification. The revised reader and verifier require the same player’s attack re-roll, a nonblank ID and one unmodified D6. New tests alter all copies together. The first review and test reports remain separate.

Codex verified runtime `aa600c07321a33a9e44fda341ed4507e893e94ba` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [360 checks and both source reviews](evidence/2026-12-18-p5outcome-native.json) passed. The initial build repeated the existing E02 warnings C4701 for Pixel and Origin. The final incremental build logged no C4701 warnings. This PR does not change E02. The native client submitted Die 2 once and checked its original face, replacement, total and gathered attack count. A refresh and private handoff cleared the result. Both histories confirmed the replacement, unchanged first die and the single attack pool with no additional CP spend. Offline controls included same-face replacement, a missing history credential, stale and malformed history. One two-die attack re-roll with a single gathered entry at pool zero. The client copies the attack count from Core. Other pools, full combat history, network failure injection against a real service and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `aa600c0` has 50 files (982,191,281 bytes). The nested executable SHA-256 is `abaf9d20d14f51e25ce0ea69a537d91858e4fc79c8eab550672af09b0db68969`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-attack-outcome.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5outcome\aa600c0\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5OUTCOME-V1 and P5OUTCOME-V2 passed](evidence/2026-12-18-p5outcome-visible.json) using Computer Use from 23:01:24 to 23:02:59 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `aa600c0` at checkpoint `c38e818` with a separate Core 49.3.0 host. A opened the private 3 + 2 roll and clicked Die 2 once. HTTP 200 and one acceptance. The HUD reported Die 2 from 2 to 6, roll total 9 and 12 attacks, exactly matching the verified records. Both privacy covers hid the result. B saw its own stratagem choices, A returned to waiting and Refresh did not restore the old outcome. Both player histories verified. Normal close, one drain marker and no forced shutdown. The game and launcher exited normally. The verifier checked both histories and the displayed values. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P5-SH6 — Choose which weapon resolves first

[PR #37](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/37) merged at 2026-12-18 22:35:59 UTC as `363cd972536c528e49bec860cefbd9d329af9630`. [PR #38](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/38) starts there on `codex/p5-weapon-order`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. See the [group selection contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2586-L2606) and [two-group example](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/rules/section10/test_random_attack_count_reroll.py#L24-L50).

### Implementation

- [x] Show the shooter, target and two readable weapon choices on A’s finite weapon group request after the two-weapon declaration. Derive presentation names from distinct standard profile identifiers. Do not show zero as a final attack count.
- [x] Require one model per side, a consistent Normal shooting context and one distinct pending weapon contribution per group. Preserve original IDs and option order. Leave unfamiliar shapes on the existing finite route. Clear annotations on invalidation, refresh and handoff. B must have no resolution controls.
- [x] Verify selecting the Skullhurler once records the exact issued group and opens its 2D6 attack-count opportunity in both viewer histories with no CP spent. Stop there. Additional groups, split fire, melee, profiles and attack results remain separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live weapon group selection. Verify both viewer histories and host cleanup.
- [x] **P5GROUP-V1 — Read the weapon order choices.** Open the prepared game as A. Check the shooter, target and two named weapons with no final count. Refresh. Hand off to B and back. Check that B sees only a waiting message and A sees the same options with zero accepted commands.
- [x] **P5GROUP-V2 — Resolve the Skullhurler first.** Choose Resolve Skullhurler once. Check HTTP 200, one acceptance and replacement of both buttons with a two-die attack-count choice. Leave that choice pending. Close and verify the selection and attack-count roll for both viewers and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-weapon-order.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `f06b1d1f24c0432c43be17899f8a8f27644458b4` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [356 checks and both source reviews](evidence/2026-12-18-p5group-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A retained both named weapon choices through refresh and a private handoff. B saw no controls. A submitted one freshly issued Skullhurler group ID. Both viewer histories linked the recorded choice to that weapon’s 2D6 attack roll and the pending Command Re-roll offer with unchanged CP. Two single-weapon groups against one enemy. Labels are formatted from standard profile IDs. Split targets, additional groups, melee resolution, attack results and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `f06b1d1` has 50 files (981,824,177 bytes). The nested executable SHA-256 is `664c4a79694e1663ad435bd2da923d0e03d32dd97173c5a4d03863afdc6188bd`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-weapon-order.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5group\f06b1d1\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5GROUP-V1 and P5GROUP-V2 passed](evidence/2026-12-18-p5group-visible.json) using Computer Use from 22:46:15 to 22:47:12 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `f06b1d1` at checkpoint `f1b195c` with a separate Core 49.3.0 host. A saw the shooter and target with Resolve Ichor cannon and Resolve Skullhurler. No final attack count appeared. The same choices survived refresh and a private handoff to B and back with zero acceptances. B saw a waiting message without controls. A chose Resolve Skullhurler once. Revision 105 advanced to 109, HTTP 200 and accepted 1. Both weapon choices cleared. The HUD showed 4 and 2, pending total 6 and the 1 CP re-roll offer. That offer was left untouched. The game and launcher exited normally. The verifier checked both histories and CP ledgers. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P5-SH5 — Review and declare two Normal weapons

[PR #36](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/36) merged at 2026-12-18 22:22:18 UTC as `568813013b4b12bee89e59e1c32a8793dd88b303`. [PR #37](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/37) starts there on `codex/p5-shooting-multiple`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [declaration contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2555-L2606), [vehicle equipment example](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/factions/world_eaters/unit/test_vehicle_variant_admission.py#L103-L136) and [two-group test](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/rules/section10/test_random_attack_count_reroll.py#L24-L50).

### Implementation

- [x] Extend the current single-model, one-target Normal editor to two legal physical weapons. Keep one candidate and one fixed profile per copy. Retain the original single legal weapon path, including unavailable reasons. Do not infer new targets or legal options.
- [x] Start the two-weapon draft empty. Allow either or both, with clear selection status. Require a nonempty review, allow cancellation back to editing and explicitly confirm once. Reject stale offers, duplicates, unavailable or invalid indices. Serialize in Core offer order. Clear drafts on refresh and handoff.
- [x] Use the public A-only Ichor plus Skullhurler equipment variant. Verify both accepted pools, the automatic target decision and two pending groups before rolling attack counts. Group selection, split fire, profile selection, Firing Deck and other declaration forms stay separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live two-weapon declaration. Verify both viewer histories and host cleanup.
- [x] **P5MULTI-V1 — Review individual weapons.** Open the prepared game as A. Check disabled empty review. Review just the first, cancel, then just the second and cancel. Select both, review and refresh to clear. Select one, hand off to B and back. Check B has no controls and A has an empty draft and zero accepted commands.
- [x] **P5MULTI-V2 — Confirm both weapons.** Select both in reverse order. Review the ordered pair once each with shooter and target. Confirm once. Expect HTTP 200, one acceptance and the pending weapon group choice. Select neither. Close and verify both players, the two pools and groups, no early attack-count roll and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-shooting-multiple.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `44c1e01a45c9ecc311613d85238bee45aa20cdca` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [344 checks and both source reviews](evidence/2026-12-18-p5multi-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. The native client checked opposing view isolation and refused implicit, empty, repeated, stale and out-of-range choices. One declaration selected both weapons in reverse order. Each viewer’s history recorded the two rows in offer order, two accepted pools, automatic target selection and two distinct pending groups before the attack-count rolls. One or two legal Normal weapons with fixed profiles on one model facing a single enemy model. Split fire, additional profiles, Firing Deck, group resolution and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `44c1e01` has 50 files (981,600,945 bytes). The nested executable SHA-256 is `d27ce8d331381a343756bfe6cfa439e780e8a813c6397cc81c9ecdde6817d9c8`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-shooting-multiple.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5multi\44c1e01\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5MULTI-V1 and P5MULTI-V2 passed](evidence/2026-12-18-p5multi-visible.json) using Computer Use from 22:33:40 to 22:35:06 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `44c1e01` at checkpoint `66ae399` with a separate Core 49.3.0 host. The empty review was disabled. A reviewed Ichor cannon alone, cancelled, then reviewed Skullhurler alone and cancelled. Refresh cleared the combined review. B saw only a waiting message behind the handoff. A returned to zero choices and zero acceptances. A clicked Skullhurler then Ichor cannon. Review listed Ichor cannon then Skullhurler once each, with shooter and target. One confirmation advanced revision 99 to 105, HTTP 200, accepted 1. The two group buttons remained untouched. Both players’ histories verified one declaration, two matching pools and two pending groups before any attack-count roll. The game and launcher exited normally. The verifier checked both histories, pools and the pending two-group decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 24 screenshots. No owner retest is required.

## P5-SH4 — Choose one attack die

[PR #35](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/35) merged at 2026-12-18 22:12:15 UTC as `a97eaa615c6e608042f12714b8c4e855bf0a03ec`. [PR #36](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/36) starts there on `codex/p5-attack-die`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [attack count contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2596-L2606) and [two-die resolution test](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/rules/section10/test_random_attack_count_reroll.py#L252-L329).

### Implementation

- [x] Identify the acting player’s private finite two-die attack count decision using Core’s current roll, Command Re-roll use and permission. Bind each option through its issued selection index. Display both faces with one-based positions, including equal faces and reversed option order. Keep the original option IDs.
- [x] Keep ordinary finite behavior for unsupported shapes and withhold private details for B. Clear the die details on refresh, dispatch, handoff and changed decisions. Submit only the selected option.
- [x] Confirm one replacement of the second die without another CP spend. Check both viewer histories and the gathered attacks including the fixture’s Rapid Fire 3 bonus. Core applies the [pending bonus](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/ranged_attack_count_gathering.py#L273-L277) after the roll. Only the verifier expects that number. Stop at the next Core decision. Leave other roll classes, an event history panel and subsequent decisions separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and the live selection test. Check both views and owned host cleanup.
- [x] **P5DIE-V1 — Inspect the two dice.** Open as A. Check both positions, faces and zero accepted commands. Refresh, verify the same roll and hand off privately to B. Check that the request is hidden and the dice and options are absent. Return privately to A.
- [x] **P5DIE-V2 — Replace the second die.** Choose Die 2 once. Wait for HTTP 200 and one acceptance. Verify the picker clears. Do not submit another action. Close and check the replacement, unchanged first die, gathered attacks, both viewer histories, no second spend and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-attack-die.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `f672042c70c6bbedb0e428d046faa3e5a6497b57` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [331 checks and both source reviews](evidence/2026-12-18-p5die-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A’s two options retained their exact positions across refresh and a private round trip. B saw a hidden request. The client submitted the second die once. The verifier compared both histories and the next decision, checked the replacement against the unaltered first die and the single gathered attack count including the fixture’s Rapid Fire 3, and reconciled CP transactions without another spend. Only a private two-die attack-count choice following Command Re-roll in the vehicle duel. Other shapes retain their ordinary finite options. No later controls, combat log or Linux verification.

### Verified Windows copy

The tested Windows x64 Development Game at `f672042` has 50 files (981,409,457 bytes). The nested executable SHA-256 is `ef6486622b538e0d79833ed56cc8fa3d68ad8ff3e7570cbd088b051d4d15ebc2`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-attack-die.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5die\f672042\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5DIE-V1 and P5DIE-V2 passed](evidence/2026-12-18-p5die-visible.json) using Computer Use from 22:20:23 to 22:21:36 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `f672042` at checkpoint `27ec855` with a separate Core 49.3.0 host. At revision 115 A saw 6 + 5 and the corresponding Die 1 and Die 2 controls. Refresh preserved both faces. The private handoff to B revealed only a hidden request. Returning restored both buttons. A clicked Die 2 once. HTTP 200, one acceptance at revision 169. The controls cleared and A saw a waiting message for the other player. No additional command was sent. The verifier checked die 1 remained unchanged, one replacement, the gathered count and no extra CP spend. The game and launcher exited normally. The verifier checked both viewer histories, gathered count and CP transactions. The host survived the client and stopped normally. The linked evidence indexes the private reports and 11 screenshots. No owner retest is required.

## P6-EXIT1 — Drain pending Slate draws on game window close

[PR #34](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/34) merged at 2026-12-18 21:58:42 UTC as `20a36a4d39f2b642d29e357d8dd049fe7b7499f7`. [PR #35](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/35) starts there on `codex/p6-viewport-shutdown`. The [first P5-SH3 run](evidence/2026-12-18-p5roll-visible.json) crashed during Alt+F4 in UE 5.8. Its render thread released a scene viewport whose destruction requires the game thread. The same build later exited cleanly. Address this intermittent risk before continuing shooting. Use the existing Core 49.3.0 fixture.

### Implementation

- [x] On close of the attached live game viewport, drain queued Slate draws on the game thread while the engine still owns that viewport. Record a single non-sensitive completion message. Keep normal frame rendering and engine window handling intact.
- [x] Detach from the original viewport on shutdown. Avoid retaining the scene or viewport. Handle unavailable Slate or renderer safely. Leave the engine, Core, game decisions and launcher unchanged.
- [x] Reuse the P5-SH3 attack-count scenario. Confirm two independent clean closures on the same package, each after private handoff back to the unselected dice. This addresses the observed close path only.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and live Command Re-roll regression. Verify host cleanup.
- [x] **P6EXIT-V1 — Close after handoff.** Open the prepared game as A, refresh and hand off to B and back. Spend one CP, check two choices, B’s hidden view and A’s restored options. Press Alt+F4. Check exactly one drain message, no crash, zero game and launcher exits, both player histories, no re-rolled die and normal host cleanup.
- [x] **P6EXIT-V2 — Repeat on a fresh host.** Repeat V1 with a fresh session and host on the same package. Require all the same checks independently. Preserve both results.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p6-viewport-shutdown.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `777a7f014f815f02a673f764d9bb024a7c165121` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [318 checks and both source reviews](evidence/2026-12-18-p6exit-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. The live regression checked the Command Re-roll spend and A’s pending two-die request, B’s private-view boundary and host cleanup. The attached game exit itself needs packaged graphical verification. This mitigation covers the attached live game viewport in UE 5.8. It does not address forced termination or early startup. Linux remains untested.

### Verified Windows copy

The tested Windows x64 Development Game at `777a7f0` has 50 files (981,202,609 bytes). The nested executable SHA-256 is `6bfe63986012cbec2af853fc40b9c819dbbcdd55862c521824bbf830bab89433`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p6-viewport-shutdown.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch per fresh host. Repeat with the same binary for V2.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6exit\777a7f0\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P6EXIT-V1 and P6EXIT-V2 passed](evidence/2026-12-18-p6exit-visible.json) using Computer Use from 22:07:30 to 22:11:34 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `777a7f0` at checkpoint `815adcd` with a separate Core 49.3.0 host. After a refresh and return to A with 1 + 4, Core accepted Command Re-roll once. B saw a hidden decision. A returned to two choices and closed with Alt+F4 before choosing a die. The same package reopened at compact size on a new host. A saw 1 + 1 before and after refresh and handoff. After one acceptance B saw a hidden decision. A returned to both options and closed with Alt+F4 without choosing either. Both verifiers confirmed the spend and pending choice. The game and launcher exited normally in both runs. Each log contained exactly one close-time drain marker. Both hosts survived their clients and stopped normally. These checks demonstrate the mitigation ran twice. A rare shutdown race could still recur. The linked evidence indexes the private reports and 29 screenshots. No owner retest is required.

## P5-SH3 — Read the attack roll and spend a Command Re-roll

[PR #33](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/33) merged at 2026-12-18 21:32:51 UTC as `7bac83ba14be12de78e7997af609739b41d97139`. [PR #34](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/34) starts there on `codex/p5-attack-count-reroll`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [stratagem contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2228) and [two-die example](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/tests/rules/section10/test_random_attack_count_reroll.py#L177-L254). Core issues a finite opportunity after rolling for the Skullhurler’s attack count. A public host probe verified that the next request belongs privately to A.

### Implementation

- [x] At the current player’s first in-phase two-die attack-count opportunity, display the affected unit, Core’s two die values and pending total, and the cost of Command Re-roll. Join the trigger to the matching option and legal action. Withhold the extra details on ambiguous or inconsistent input, for a different actor or on a hidden request.
- [x] Keep the existing immediate, issued finite choices. Preserve refresh and private handoff. Discard all roll context on invalidation, dispatch or viewer changes. Distinguish the pending total from the eventual attack count. Leave calculation and spending to Core.
- [x] Accept Command Re-roll once on a disposable game. Check one CP spent, the two pending die choices for A, a hidden decision for B and no completed re-roll. Stop before selecting a die. Other roll classes, decline outcomes and further attack resolution remain separate.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live Command Re-roll test. Verify both views, events and owned host cleanup.
- [x] **P5ROLL-V1 — Read the attack roll.** Open as A. Check both dice, pending attack total, vehicle, 1 CP cost, both options and zero accepted commands. Refresh and check that the same roll returns. Hand off to B, check no roll panel or submission control and return privately to A.
- [x] **P5ROLL-V2 — Spend one command point.** Choose Command Re-roll once. Expect HTTP 200, one acceptance and two die choices. Hand off to B and check for a hidden request with no choices. Return to A and verify the choices remain. Choose neither. Close and verify the spend, pending reroll, both players and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-attack-count-reroll.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `f615c59672e2b58e4a2b21bed4fb8237b8d121c5` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [318 checks and both source reviews](evidence/2026-12-18-p5roll-native.json) passed. Initial review called for checking the pass controller and catalog identity and handling zero-cost offers. The revised client verifies both choices and shows Core’s offered price, which can be modified later. Zero cost was tested synthetically. The first build reported existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The incremental build of this revision did not repeat them. No change to E02 in this PR. A saw the two dice, pending total and offered price. Refresh and handoff preserved A’s roll. B saw no control or roll panel. The client sent one issued finite option. The verifier matched the decision, spend and stratagem in both event histories. A’s balance fell by one CP. Only A received the pending die request. No die was selected. One initial 2D6 attack-count opportunity in the vehicle duel. Other rolls keep ordinary options. No re-roll execution, later outcomes or Linux verification.

### Verified Windows copy

The tested Windows x64 Development Game at `f615c59` has 50 files (981,184,689 bytes). The nested executable SHA-256 is `52accb78fab1b152e5c11346734e9fda9e2f817bcde1bb751f26e6c530375199`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-attack-count-reroll.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5roll\f615c59\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

The first attempt reached both handoffs and the correct choices, then crashed on Alt+F4. UE 5.8 asserted IsInGameThread in FSceneViewport destruction from the Slate render thread. Game exit 3, launcher exit 1. The owned server stopped without force. Post-game verification did not run. The evidence retains those 16 captures, exit codes, log and stop record. The following independent repeat used the same binary with a new session. The shutdown race remains open for a dedicated follow-up.

[P5ROLL-V1 and P5ROLL-V2 passed](evidence/2026-12-18-p5roll-visible.json) using Computer Use from 21:55:07 to 21:57:55 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `f615c59` at checkpoint `aaf744f` with a separate Core 49.3.0 host. A saw 2 + 3, pending total 5 and the offered price of 1 CP at revision 110. Refresh and a private round trip preserved it. B saw waiting with no controls. A submitted Command Re-roll once. HTTP 200, accepted 1 at revision 115, with two die choices. B saw a hidden decision at revision 113. Returning to A restored both options. Neither was selected. The game and launcher exited normally. The verifier checked both player views, the spend and the pending private decision. The host survived the client and stopped normally. The linked evidence indexes the private reports and 19 screenshots. No owner retest is required.

## P5-SH2 — Declare one Normal shot

[PR #32](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/32) merged at 2026-12-18 21:05:12 UTC as `ef1b8f629f6a387d4501c126b31aa06aa2abc576`. [PR #33](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/33) starts there on `codex/p5-normal-declaration`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [declaration contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2549-L2573). A disposable public probe stopped at an intervening optional stratagem. In a fresh game the helper declined the offered stratagem, selected Normal, then submitted one legal declaration. Core accepted one matching attack pool and issued a new stratagem decision.

### Implementation

- [x] Read the current player’s in-phase Normal weapon allocation request for one placed attacking model with one opposing single-model target. Bind the exact weapon copies and profiles, legal candidate, target, source decision and visibility key from the current projection. Withhold unsupported or inconsistent variants. Use Core’s legality and reasons.
- [x] Show legal and unavailable weapons separately. Review one eligible weapon against its target, allow cancellation and require a separate confirmation. Prevent stale or cross-viewer actions on refresh, handoff or dispatch. Submit only issued identifiers on the ordinary player command route.
- [x] Verify one accepted declaration and one matching attack pool with the next finite decision. Stop there. Defer choosing among multiple legal targets or shots, multiple models, Firing Deck, grants and nested abilities, Overwatch and subsequent attack resolution.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live declaration test. Check both player views and owned host cleanup.
- [x] **P5DECL-V1 — Review without sending.** Open as A. Check two vehicle tokens and zero accepted commands. Verify the out-of-range weapon is unavailable. Review the Skullhurler against B and cancel. Review and refresh to clear the draft. Hand off privately to B, check no submission control, then return to A. No command should have been sent.
- [x] **P5DECL-V2 — Confirm one declaration.** Review again and confirm once. Expect HTTP 200, one acceptance and a finite two-option stratagem request for A. Submit nothing else. Close and verify both players, one matching attack pool and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-normal-declaration.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `c481398a456a3448d8d9974797286a5d4e0c2b04` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [308 checks and both source reviews](evidence/2026-12-18-p5decl-native.json) passed. The first verifier rejected the extra events for Core’s automatic choices. It now verifies those events and the roll. Review of the first candidate found an unchecked line-of-sight witness. The corrected candidate binds Core’s visibility record to the current observer and target and rejects conflicting evidence. A further review prompted checks for nested visibility flags and a gap-free sequence between the player revisions. The first build also reported existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The final incremental package log contained no C4701 warnings. E02 is unchanged. A’s refreshed offer replaced the old one. B had no submission controls. On return A confirmed once and Core accepted one Skullhurler declaration with a matching attack pool. Core automatically selected the target and weapon group, rolled the attack count and offered a two-option stratagem decision. Both player projections and the event delta were checked. One disposable non-strict vehicle roster per player, one legal Normal row. No general allocation matrix, attack resolution beyond the next decision, production roster creation or Linux verification.

### Verified Windows copy

The tested Windows x64 Development Game at `c481398` has 50 files (980,896,433 bytes). The nested executable SHA-256 is `91c4e53677be22f75e3f162e8a36c6b695f973802aa4c84bf2b5945046d35567`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-normal-declaration.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5decl\c481398\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5DECL-V1 and P5DECL-V2 passed](evidence/2026-12-18-p5decl-visible.json) using Computer Use from 21:30:45 to 21:32:03 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `c481398` at checkpoint `b6f4ed5` with a separate Core 49.3.0 host. At revision 99, Player A saw two placed vehicles, a Normal Skullhurler shot against B and the out-of-range Gorestorm cannon. Cancel, refresh during review and private handoff during review all returned A to the initial offer with zero accepted commands. Both handoff screens hid the board. B had no submission control. A reviewed again and confirmed once. The controls cleared while syncing. Revision 110 showed HTTP 200, one acceptance and the choice between declining the stratagem and Command Re-roll. Neither was submitted. The game and launcher exited normally. Both player views and the single matching attack pool were verified. The host survived the client and stopped normally. The linked evidence indexes the private reports and 18 screenshots. No owner retest is required.

## P3-RECT1 — Inspect rectangular vehicle hulls

[PR #31](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/31) merged at 2026-12-18 20:39:51 UTC as `972268bd9d9254f7c90376bf52d7e9854dfcd60e`. [PR #32](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/32) starts there on `codex/p3-rectangular-hulls`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Follow the [coordinate contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/coordinate-system.md#L27-L43). The public development host reached a Normal shooting declaration with two rectangular vehicles, two weapon candidates and one legal target. No attack was sent. P5-SH2 can use this route for a separate declaration milestone. The ordinary Fire Overwatch gap remains open.

### Implementation

- [x] Read centered, placed rectangle supports with positive full dimensions, rotation, null radius and no vertices. Reject malformed or unsupported placed shapes atomically. Preserve existing circular tokens and keep rectangular movers and carriers out of circular drafts.
- [x] Share orientation and scale between display and picking. Respect both rotations and the reflected Y axis. Check raised and angled hits, misses, nearest selection and ties. Inspect dimensions, identity, pose and owner without claiming rules legality.
- [x] Verify two deployed hulls and shooter focus against both players’ views of one disposable development game. Stop before selecting the shooter. Exclude vehicle movement, placement, attacks, production roster changes and mesh artwork.

### Verification

- [x] Obtain independent code and requirements reviews. Run offline and verifier controls, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live inspection test. Verify unchanged player views and owned host cleanup.
- [x] **P3RECT-V1 — Inspect both vehicles.** Open as A. Inspect two rectangular supports, each 7.5 × 5 inches. The inspector must distinguish these dimensions from the rules measurement footprint. Verify A at (6.6, 57.4) facing 0° and B at (40, 57.4) facing 180°. Only A can focus a shooter choice. Clear with an empty click. Do not submit.
- [x] **P3RECT-V2 — Check focus and privacy.** Focus A from the list, check the board and inspector, refresh and verify focus clears with zero accepted. Hand off privately to B. Inspect A and verify no control to submit A’s choice. Close, check both players’ views and stop the host.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p3-rectangular-hulls.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these functional checks.

### Windows checks on 2026-12-18

Codex verified runtime `6bebf7b723b98200a780f61f1fa7fc80fac0b289` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [255 checks and both source reviews](evidence/2026-12-18-p3rect-native.json) passed. The earlier code review required complete validation for circles and a separate label for support dimensions. The first live run stopped when the source changed. On the corrected candidate an initial Managed run failed during Core startup while another server was launching. An isolated rerun passed with the same binary. Live inspection then caught a shooter focus error when Core listed phase completion first. The final candidate binds completion by ID at any position. All checks were repeated. The linked record preserves these attempts. The previous build reported existing C4701 warnings in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. The final incremental package log did not repeat them. No change to E02 in this PR. Both vehicles were inspected from each viewer’s projection. Raised corner picks hit each 7.5 by 5 inch support and rays outside missed. Only A could focus the shooter. Refresh and private handoff retained the offer without a submission. Both full projections were unchanged. One disposable non-strict vehicle roster per player. The displayed support is provisional and independent of the rules measurement footprint. No rectangular placement, movement, combat, production roster creation or Linux verification.

### Verified Windows copy

The tested Windows x64 Development Game at `6bebf7b` has 50 files (980,400,817 bytes). The nested executable SHA-256 is `77c8463db1f7f80ad0f91ab93ae7c7f7e556b98ad1a32955ed01f798d63f047d`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-rectangular-hulls.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3rect\6bebf7b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3RECT-V1 and P3RECT-V2 passed](evidence/2026-12-18-p3rect-visible.json) using Computer Use from 21:03:27 to 21:04:28 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `6bebf7b` at checkpoint `6c9948e` with a separate Core 49.3.0 host. Both blue rectangles appeared with two placed and zero unplaced. The inspector showed each owner, A at (6.6, 57.4) facing 0° and B at (40, 57.4) facing 180°, each with a 7.5 × 5 inch rectangular support. Only A’s vehicle highlighted the shooter card. Clicking empty space cleared the selection. The list showed completion first. Show on board highlighted A’s vehicle and the inspector. Refresh cleared both with zero acceptances. Handoff hid the board. B could inspect A’s vehicle without receiving any submission controls. The game and launcher exited normally. Both player projections, requests and revisions were unchanged. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

## P4-SS1 — Scout reserve setup before battle

[PR #30](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/30) merged at 2026-12-18 20:23:40 UTC as `60eeff76cc378dd03434298e5049e333d11afce0`. [PR #31](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/31) starts there on `codex/p4-scout-reserve-setup`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [prebattle placement contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3321-L3343) defines this placement independently of Scout movement and ordinary second-round arrivals. A disposable public probe successfully set up five Scouts from Strategic Reserves.

### Implementation

- [x] Recognize A’s own standard `submit_scout_reserve_setup` during prebattle. Require the exact ordinary Scout rule, action, context, member order and reserve state for a single unattached squad of up to five models. Reject unsupported groups, incorrect membership, mismatched offers and placed starts.
- [x] Use a labeled ground placement draft for every member with advisory previews, edit, cancellation and explicit confirmation. Preserve request, viewer and model identities. Submit a prebattle placement with no path or invented starting position. Keep redeployment, Scout movement and battle arrivals separate.
- [x] Verify the five assigned positions and B’s next prebattle choices through both players’ views. Preserve all thirteen other model rows. Leave additional sources, groups, rejected variants and later decisions for separate work.

### Verification

- [x] Obtain independent code and requirements reviews and run launcher, verifier, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live placement test. Check both player views and host cleanup.
- [x] **P4SS-V1 — Select and edit.** Start as A with ten placed and eight unplaced. Choose Scout reserve setup. Verify a five-row placement editor with no path controls, an incomplete review stays local and cancellation clears edits. No placement has been accepted.
- [x] **P4SS-V2 — Place the squad.** In row order enter (6,50), (6,51.8), (6,53.6), (7.8,50), (7.8,51.8), all facing zero. Review five pink markers, edit and review again. Confirm once. Check HTTP 200, two accepted actions including selection, fifteen placed and three unplaced. Hand off to B and verify Scout Move and Complete without submitting. Close and check both players and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-scout-reserve-setup.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these basic controls.

### Windows checks on 2026-12-18

Codex verified runtime `824b2119b7d420f71b024101ec32a85d4dc05f25` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [252 checks and both source reviews](evidence/2026-12-18-p4ss-native.json) passed. The final build reported existing warning C4701 in E02WorldProofGameMode.cpp. The initial build also reported it in E02WorldInputTests.cpp. No E02 changes. A selected Scout reserve setup and submitted five ground poses in the issued order. Core accepted both commands. Both players saw the five arrivals alongside the original ten deployed models and the three remaining reserves. B received Scout Move and Complete. No further action was submitted. Single ordinary five-model Scout reserve unit on a disposable roster. Does not establish special sources, attached units, rejected placement variants, subsequent play or Linux.

### Verified Windows copy

The tested Windows x64 Development Game at `824b211` has 50 files (980,311,729 bytes). The nested executable SHA-256 is `43695a45dc3f2ecbc32f27066a689e586f510dc89b67fbf47178eb89bdd5daf9`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-scout-reserve-setup.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4ss\824b211\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4SS-V1 and P4SS-V2 passed](evidence/2026-12-18-p4ss-visible.json) using Computer Use from 20:36:50 to 20:39:06 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `824b211` at checkpoint `f4ba175` with a separate Core 49.3.0 host. A opened on ten placed and eight unplaced, chose Scout Reserve Setup and saw one acceptance and five rows without waypoints. Reviewing with only the first X filled flagged the missing Y locally. Cancel cleared X without changing the board or acceptance count. Review showed five pink markers next to the deployed squad. Edit removed the markers and retained the coordinates. Reviewing again and confirming once returned HTTP 200, two acceptances and fifteen placed with three unplaced. Handoff hid the board. B saw Scout Move and Complete Pre-battle Actions. No further command was sent. The game and launcher exited normally. Both player views confirmed all five arrivals at the assigned poses and thirteen unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 44 screenshots. No owner retest is required.

## P5-SH1 — Select a shooter and a shooting type

[PR #29](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/29) merged at 2026-12-18 20:11:21 UTC as `8bb0729bb66b935747e0b1858095b2ed372f46af`. [PR #30](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/30) starts there on `codex/p5-shooting-selection`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [public contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L7663) defines completion without attacks. Two public probes placed B’s sole unit in reserve. A selected its five Scouts, chose Normal and reached B’s Movement. This independent route leaves P4-RX2 and ordinary Shooting against a deployed defender open.

### Implementation

- [x] Give the active player a Shooting unit choice with local two-way board focus for ordinary placed units. Match the offered unit ID to the same authenticated snapshot. Check exact ownership and physical and rules identities. Ignore labels for identity. Withhold focus for unsupported, inconsistent or attached rows and phase completion. Preserve finite choices and their order.
- [x] Explain the separate shooter and type submissions. Clear local focus on refresh, viewer change and request replacement. Keep the other player’s view read-only. Never infer availability, attacks, targets or phase progress.
- [x] Verify a fresh game with both public player views and their event records. Submit the Scout unit and Normal once each. Verify completion without attacks, twelve unchanged models and B’s Movement. Stop there. Declarations, allocation, damage, other variants and a full combat turn are separate work.

### Verification

- [x] Obtain separate code and requirements reviews and run launcher, verifier, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a live selection test. Check both projections and event histories.
- [x] **P5SH-V1 — Identify the shooter.** Open the disposable game as A. Check five placed and seven unplaced. Use Show on board, then inspect a Scout. Check the five highlighted models and the corresponding unit card. Phase completion has no focus button. Refresh and verify that focus clears with zero acceptances.
- [x] **P5SH-V2 — Choose Normal.** Hand off to B and verify no submission controls. Return to A. Explicitly submit the Scout unit, check one acceptance and the Normal choice, then submit Normal. Verify two acceptances, HTTP 200 and B’s Movement. Close the game and check both players’ recorded choices, completion without attacks, unchanged models and server cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p5-shooting-selection.md). One visible game at a time for up to ten minutes. Both required screen checks passed. No owner decision is required for these basic controls.

### Windows checks on 2026-12-18

Codex verified runtime `4c812c9f051168fda9ae0511209aeb480c8c8dd3` and test helper `e3800a437ea8fdd65907ae008ed48971db8ef6b9` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [249 checks and both source reviews](evidence/2026-12-18-p5sh-native.json) passed. Only the Python verifier and its tests changed after compilation. Both reviews cover the corrected helper and the same runtime. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A focused the five placed Scouts, refreshed, handed off to B and returned to the same request. A selected the unit and then Normal. Core accepted both commands and advanced to B’s Movement. The two authenticated player histories confirmed exactly those two choices, completion without attacks and all twelve unchanged models. The disposable roster places B’s only unit in reserve. No claims for attack declarations, damage, ordinary Overwatch progression, other shooter variants or Linux.

### Verified Windows copy

The tested Windows x64 Development Game at `4c812c9` has 50 files (980,156,593 bytes). The nested executable SHA-256 is `79541247519568f0866e4a5ad3f8e10f40488024bd645a0428eb5b1ae3eb58a3`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p5-shooting-selection.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p5sh\4c812c9\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P5SH-V1 and P5SH-V2 passed](evidence/2026-12-18-p5sh-visible.json) using Computer Use from 20:21:36 to 20:22:48 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `4c812c9` at checkpoint `25d93c7` with a separate Core 49.3.0 host. Show on board highlighted all five infantry in green and marked the unit card. Selecting another Scout changed the inspector from model 001 to 003. Refresh cleared the highlight and selecting model 004 highlighted the unit again. The completion option had no focus control. No action was accepted during inspection. The handoff hid the board and B could not submit A’s choices. On returning to A, the unit submission produced one acceptance and a separate Normal Shooting choice. Normal returned HTTP 200 and two acceptances, followed by a wait for the other player. A final handoff confirmed B’s Movement choice for three models in reserve. No further command was sent. The game and launcher exited normally. Both player histories confirmed the two decisions and completion without attacks. Both views retained the original twelve model rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 19 screenshots. No owner retest is required.

### Next coverage

Keep the ordinary Overwatch dependency visible. A separate first attack declaration still needs an eligible shooter, a real target and an accepted public path through Movement. Continue in parallel with the remaining reachable placement families, including Scout reserve setup.

## P4-DS3 — Explicit Combat Disembark

[PR #28](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/28) merged at 2026-12-18 19:52:03 UTC as `f3c82725dd912451d32ec97b71fce60619b3e710`. [PR #29](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/29) starts there on `codex/p4-combat-disembark`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [public contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2368) allows a mode from the explicit list. [Core checks Tactical feasibility](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/movement_placement_proposals.py#L199-L252) before admitting Combat.

### Implementation

- [x] Let A choose Combat only on the supported single-passenger Tactical and Combat pair. Default to the issued mode. Preserve Rapid, the exact transport, empty overrides, passenger identity and complete pose. Never choose by distance.
- [x] Bind the choice to the draft and review. Label confirmation with the reviewed mode. Prevent stale controls, clear the draft on cancellation, changed context or viewer, and keep unresolved requests locked.
- [x] Show the actual HTTP 422 error without claiming a receipt. Only an explicit reconciliation of the retained command and a validated matching offer can restore editing in this case. Keep an accepted Combat landing, hazards, additional cargo shapes and other modes open.

### Verification

- [x] Obtain independent code and requirements reviews. Run launcher, verifier, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a dedicated live rejection and recovery test. Verify both player projections.
- [x] **P4CD-V1 — Choose and review.** Open the disposable placement as A. Toggle modes, cancel, and check Tactical returns. Enter (10.5, 57) facing zero, select Combat, review, edit and review again. Verify the mode, retained coordinates, pink advisory marker, six unchanged tokens and no acceptance.
- [x] **P4CD-V2 — Reconcile and recover.** Confirm Combat once. Verify HTTP 422 and `combat_disembark_tactical_available` with unresolved controls. Reconcile once. Only after the same offer returns, explicitly select Tactical, review and confirm once. Check HTTP 200, one acceptance, seven placed, Normal Move and Advance, both player views and host cleanup.

Codex runs all functional checks on the Windows x64 packaged Game using [the full procedure](../development/p4-combat-disembark.md). One visible window at a time, up to ten minutes each. Both required screen checks passed. The basic controls reuse the approved HUD and require no owner decision.

### Windows checks on 2026-12-18

Codex verified runtime `06bff00165b7aa2a3288b9e1f26db2f559b481b4` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [249 checks and both source reviews](evidence/2026-12-18-p4cd-native.json) passed. The corrected build reported the existing warning C4701 in E02WorldInputTests.cpp. The earlier build also reported it in E02WorldProofGameMode.cpp. This PR leaves E02 unchanged. In a fresh game Core rejected Combat at (10.5, 57) with HTTP 422 and combat_disembark_tactical_available. No receipt was present. The native client blocked new placement and handoff. One explicit reconciliation returned to the same offer and unchanged revision. Tactical then succeeded at the same position with one acceptance. Core offered Normal Move and Advance. Both players saw the passenger in place and six unchanged models. One passenger on the non-strict development host. Successful Combat landings, hazards, additional cargo and Linux remain unverified.

### Verified Windows copy

The tested Windows x64 Development Game at `06bff00` has 50 files (980,023,985 bytes). The nested executable SHA-256 is `4696ffe9d3dc528b52e0075d6b3bce7314cd14b4d20943394bafde2af49e4878`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-combat-disembark.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4cd\06bff00\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4CD-V1 and P4CD-V2 passed](evidence/2026-12-18-p4cd-visible.json) using Computer Use from 20:06:41 to 20:08:20 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `06bff00` at checkpoint `24d1e1d` with a separate Core 49.3.0 host. The game showed six placed models and one unplaced. Tactical was the default and returned after cancelling Combat. Switching with a pose preserved (10.5, 57) facing zero. Review displayed Confirm Combat Disembark and one pink preview beside the carrier. Edit removed it and review restored it with revision 76 and zero acceptances. Confirm Combat returned HTTP 422 proposal_invalid with combat_disembark_tactical_available. Refresh, handoff and new actions were unavailable. Scrolling the error panel exposed Reconcile unknown command. One reconciliation restored Combat with the same pose at revision 76 and explicitly reported no receipt. After switching to Tactical and scrolling the action panel, review and Confirm Tactical Disembark produced HTTP 200, revision 79, one acceptance, seven placed models and Advance and Normal Move choices. The game and launcher exited normally. Both player views confirmed the passenger at its assigned position and six other unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 25 screenshots. No owner retest is required.

### Next coverage

Continue with reachable Core workflows. P4-RX2 still needs an accepted public reaction. Two disposable games used a different roster and reached B’s Fire Overwatch after A’s vehicle remained stationary. A bare target binding returned HTTP 422. Wrapping it under `proposal` in the other game returned HTTP 400. These are separate diagnostic observations. Neither establishes acceptance, nor are these runs part of P4-DS3’s totals.

## P6-HUD1 — First live battlefield HUD

[PR #27](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/27) merged at 2026-12-18 18:23:00 UTC as `20dff81ad34b4744d7db0e870656c2bd6adb8bc6`. [PR #28](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/28) starts there on `codex/p6-live-hud`. Keep Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The compact preview puts the session form above every action and scales text down to fit. Use the [Arcade HUD reference](https://github.com/SobolGaming/Warhammer_40k_UI_arcade/blob/5088c1c49dcaff29eb59fb64b3063d30214dde73/docs/preferences/default.yaml#L65-L80) for the placement of player information around the battlefield. This increment introduces the first live visual direction using existing viewer data.

### Implementation

- [x] Keep a usable disconnected session form beside the board. In a game, prioritize the viewer, phase, mission, current action and selected model. Keep session details, handoff, refresh, errors, recovery and public rosters reachable. Hide all prior game details during handoff.
- [x] Reserve a central camera surface. Keep panel input separate from board gestures. Use readable text at compact and large window sizes, distinct local focus and command controls, and scrolling for long content. Keep existing previews and editors reachable. Preserve the exact Core-issued options, explicit submission, unknown-command handling and existing selection clearing.
- [x] Limit this increment to one built-in live layout and existing board behavior. Profile conversion, editable layouts, an alternate preset, exports, expanded projections, new gameplay and Linux verification remain separate.

### Verification

- [x] Obtain separate code and requirements source reviews. Run launcher, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and native Movement tests. Include responsive layout checks.
- [x] **P6HUD-V1 — Read and navigate.** Open a prepared Movement game using the packaged client. Check the disconnected form, phase, viewer, board framing, roster, model readout and unit choices at compact and larger sizes. Exercise panel scrolling, board zoom and framing, inspect one squad and verify the highlight. Check unchanged revision and zero accepted actions.
- [x] **P6HUD-V2 — Change viewers and act.** Pass control to B. Verify the curtain and absence of A’s private data and submission controls. Return to A and submit only the placed unit. Verify HTTP 200, one acceptance, A’s three issued actions and unchanged models for both viewers. Close normally and verify host cleanup.
- [x] **P6HUD-V3 — Failed handoff.** Launch again with only B’s disposable credential invalid in the child. Check HTTP 401 on the curtain, retry once, and verify that both failures keep the previous game hidden. Close and compare both players’ models and choices again before stopping the host.
- [x] **P6HUD-H1 — Owner visual direction approved.** Inspect the verified compact and large captures linked below. Judge text size, contrast, panel density, clarity of the highlighted unit and space for the board. Approve this direction or describe the specific adjustments needed. No commands or functional retesting required. Record the decision against the tested build before merge.

Both initial source reviews of `c4f78b7` requested changes. The curtain concealed the failure after a rejected handoff and the layout test omitted the inspector and help band. The repair at `6e29b27` passed both source reviews. Follow-up checks cover clearing a stale status before a local retry or projection dispatch and keeping long highlighted names inside the scrollable inspector. The [complete Windows procedure](../development/p6-live-hud.md) covers build, preparation, test steps and cleanup. Codex runs the functional checks with one visible Windows x64 Development Game at a time for at most ten minutes per run. The owner reviews visual style only. Keep raw captures and credentials private.

### Windows checks on 2026-12-18

Codex verified the standalone package and Editor for runtime `d47772891c008f192f080f4e5d02c9a56fc8a66b` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [241 checks and both source reviews](evidence/2026-12-18-p6hud-native.json) passed. The build emitted existing C4701 warnings for Pixel in E02WorldInputTests.cpp line 273 and Origin in E02WorldProofGameMode.cpp line 544. This PR leaves the E02 code unchanged. Responsive layout, compact camera bounds, and privacy-safe handoff failure and retry messages are covered by the native tests. On a dedicated session, local focus, refresh, player handoff and explicit unit selection passed. Both player views were checked for exact issued choices and unchanged positions. These checks used one built-in layout and disposable local games. The LIVE footer indicates an attached session. It can still appear alongside an explicit failure after an ordinary refresh. Profile import, additional layouts and exports, Linux and owner style judgment remain separate.

### Verified Windows copy

The tested Windows x64 Development Game at `d477728` has 50 files (979,968,177 bytes). The nested executable SHA-256 is `4809587efe7a830771ef607806e22604ce117c8222ee4d33e8fcc51becdb1c96`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p6-live-hud.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use this command for V1 and V2 in one window. For V3, use the separate failure test block with the saved executable path.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p6hud\d477728\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen results on 2026-12-18 UTC

Codex ran [three graphical checks](evidence/2026-12-18-p6hud-visible.json) on Windows x64 using launch checkpoint `7dc97c12372d81adb20ff74918b3426a053c358a`, runtime `d47772891c008f192f080f4e5d02c9a56fc8a66b` and the verified copy above against the same local Core 49.3.0. The private evidence index is `.local/development/p6hud-visible-captures/index.json` with 58 captures.

- **P6HUD-V1 passed.** A opened the prepared Movement game from the session form. Compact and maximized views showed the full board, player, phase, fixed missions and three choices. At this desktop scale the inspector sat below the board at 1201 × 721 and 1600 × 946, then moved to the right with the public roster at 3840 × 2088. Dimensions include the title bar. Scrolling the roster and inspector left the camera still. The wheel zoomed over the board and F restored framing. Show on board and model picking each highlighted the same five infantry. A stayed at revision 80 with zero accepted actions.
- **P6HUD-V2 passed.** The opaque handoff screen hid the prior view in each direction. B saw revision 73 with no highlight or submission controls. A returned to a clean view. One explicit infantry selection gave HTTP 200, revision 83, one acceptance and the Advance, Normal Move and Remain Stationary choices. All fourteen model records stayed unchanged for both players.
- **P6HUD-V3 passed.** The next launch reopened A at revision 83. With an invalid B credential scoped to that launcher, Ready and one Retry both showed HTTP 401 and an access-denied message. The screen disclosed no previous board, session, roster or actions. Both views still matched after exit.

The first V3 attempt stopped before the game opened. The test supervisor requested the new launcher’s executable path too early. It closed that launcher and retained the failure. After adding a bounded wait for the same identity check, Codex repeated V1–V3 against a new host. A separate copy matching all 50 archived files verified the intermediate window size and a single selection in a fresh session.

All four game windows closed normally. The service remained available after each exit. Codex checked both player projections after each game and stopped all three owned hosts without force. No credentials or game IDs are published.

### Owner review for P6HUD-H1

Open these two local files at native size on the test workstation. They show the same placed unit in the tested build. No new session, build or gameplay test is needed.

- Compact (1201 × 721) — `C:\SWDev\warhammer\Warhammer_40k_UI_unreal\.local\development\p6hud-visible-captures\37-compact-approval.jpg`
- Wide (3840 × 2088) — `C:\SWDev\warhammer\Warhammer_40k_UI_unreal\.local\development\p6hud-visible-captures\36-wide-approval.jpg`

Judge how easily you can read the labels, distinguish the highlighted squad and tell the preview from the submit button. Check whether the contrast, spacing and board area feel right. Reply with approval for **P6HUD-H1** or name the changes you want. The raw captures stay on the workstation.

**Approved by the owner on 2026-12-18 UTC** for runtime `d477728` at PR head `1dc052b`. The owner accepts this direction as a working baseline for basic Core controls and intends to revisit visual design after coverage. No further verification is outstanding for this increment.

## P3-SEL1 — Find the offered Movement unit on the board

[PR #26](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/26) merged at 2026-12-18 18:11:23 UTC as `219d45726b8ade4ccd2b122fa8edd5daed36c11c`. [PR #27](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/27) starts there on `codex/p3-movement-focus`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [public unit options](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/movement_validation.py#L493-L514) disclose the unit, components, members and location. Players should be able to locate a squad without deciphering model identifiers.

### Implementation

- [x] For the active participant’s finite Movement unit choice, display Core’s unit label, location and count for verified ordinary battlefield, embarked and reserve units. Match exact option identities and projected public membership. Do not infer a join from display strings, prefixes or roster selections. Preserve existing finite actions when optional detail cannot be verified.
- [x] Inspect a member to highlight its unit and indicate the matching row. Provide a local control to highlight the same placed models from the list. Preserve individual inspection and explicit submission. Never invent a position for an unplaced unit. Clear local focus on empty board input, refresh, dispatch and handoff. Keep all other decisions and viewers free of these controls.
- [x] Retain the current preview styling. Full roster synchronization, component groups, overlap cycling and original HUD styling remain separate.

### Verification

- [x] Obtain distinct code and requirements reviews. Run launcher, Editor and Game builds, Unit and Camera, Resources, Managed, Attach and a native check on Core. Cover malformed and ambiguous joins, viewer teardown and stale input. Check local focus emits no command and explicit submission opens A’s movement actions.
- [x] **P3FOCUS-V1 — Find the same unit both ways.** Open a fresh prepared game. Check the placed squad and the two reserve units. Use the list to highlight only A’s five placed models. Clear on empty ground, then inspect one squad member. Check the corresponding row and the whole squad. Inspect an opponent and verify the squad highlight clears. Refresh and check the same revision and zero accepted actions.
- [x] **P3FOCUS-V2 — Hand off and submit.** Focus the squad again, hand off, verify the curtain and check that B sees neither A’s focus nor A’s controls. Return to A, confirm a clean view, then submit the placed squad once. Check the next actions, the changed revision and an unchanged board for both players. Close the game and stop the server.

Both required graphical criteria passed. Codex performed the [complete Windows procedure](../development/p3-movement-focus.md) using Computer Use with one standalone Windows x64 Development Game on this candidate for at most ten minutes. Record tester, UTC time, revisions, observations, private evidence and cleanup. No owner style decision. Linux remains untested.

### Windows checks on 2026-12-18

Codex verified runtime `7d782aaeb80cade56549c37d079b0dfa8599ae95` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [240 checks and both source reviews](evidence/2026-12-18-p3focus-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. Core issued a five-model battlefield unit and two reserve units with three and one members. Local inspection and list lookup mapped the five placed models and ignored opponents and reserve positions. Refresh preserved the initial revision. Handoff cleared the controls and the board, B had no options, and A returned to the same choice. One explicit submission opened Normal Move, Advance and Remain Stationary. Both players had the same fourteen model rows as before. The native check exercises the projection and local focus functions. The graphical checks cover the widgets and token colors separately. Full roster links, attached units, overlap cycling and Linux remain open.

### Verified Windows copy

The tested Windows x64 Development Game at `7d782aa` has 50 files (979,328,689 bytes). The nested executable SHA-256 is `311ab0f4b3f50d0b2c7ea43e9fbc4ea1c351003c765908a5ed6d753ff483b8a1`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p3-movement-focus.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3focus\7d782aa\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P3FOCUS-V1 and P3FOCUS-V2 passed](evidence/2026-12-18-p3focus-visible.json) using Computer Use from 18:21:00 to 18:22:15 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `7d782aa` at checkpoint `744f32d` with a separate Core 49.3.0 host. A saw one battlefield unit of five and reserve units of three and one. Show on board highlighted only the five infantry and indicated the matching row. Empty ground cleared it. Inspecting another member restored the squad and showed its individual pose. Inspecting an opponent cleared squad focus. Refresh cleared the inspector with the original revision and zero accepted actions. The curtain hid the highlighted unit and choices. B saw ten placed and four unplaced with no highlight or A controls. A returned through a second curtain to clean choices. A single explicit infantry submission advanced the revision, returned HTTP 200 and one accepted action, and offered Advance, Normal Move and Remain Stationary. The game and launcher exited normally. Both player views confirmed the fourteen unchanged models and A’s next Movement action choices. The host survived the client and stopped normally. The linked evidence indexes the private reports and 16 screenshots. No owner retest is required.

### Next increment

- [x] **P6-HUD1** passed functional verification and [owner review](#owner-review-for-p6hud-h1) for the first live HUD.

## P4-DS2 — Rapid Disembark after a Normal Move

[PR #25](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/25) merged at 2026-12-18 17:57:42 UTC as `c7c3daeef831592c82b480951f5c39b627bad05c`. [PR #26](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/26) starts there on `codex/p4-rapid-disembark`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [public contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L1199-L1213) closes this activation on a successful Rapid Disembark.

### Implementation

- [x] Open one ordinary first-round Rapid Disembark for one embarked circular model after its single-model carrier completes a Normal Move. Accept only the issued rapid mode, singleton mode list, matching movement status and empty overrides. Keep Tactical separate. Retain the existing authenticated scope, matching proposal, interaction, passenger, carrier and freshness checks.
- [x] Display the exact mode and carrier. Review and confirm only the passenger pose through the existing advisory editor. Send the nine-field placement with the current mode and transport status. Surface the recorded rejection reason, block stale controls and require explicit fresh selections. Never infer a follow-up action.
- [x] Exercise a separate disposable game with a transport moving from (7,57) to (5,57), its passenger, a Deep Strike unit in reserve and B’s five infantry. Keep the shipped creation fixture unchanged. Verify the passenger, nine other unchanged rows and the next unit selection for both players. Keep the Tactical route reproducible.

### Verification

- [x] Obtain separate code and requirements source reviews. Run launch checks, Editor and Game builds, Unit and Camera suites, copied Resources and Managed and Attach workflows. Exercise a real recorded rejection at (15,57), reselect passenger and action, complete a fresh Rapid Disembark at (8.5,57) and verify both player snapshots. Cover wrong modes, stale offers and Tactical regression.
- [x] **P4RP-V1 — Review a passenger draft.** Open the prepared session as A. Check six placed, four unplaced, a single blank Rapid Disembark row and no path controls. Inspect the transport at (5,57). Pick a point and cancel. Verify clear fields and an unchanged board.
- [x] **P4RP-V2 — Complete the activation.** Enter X 8.5, Y 57, facing 0. Review a pink marker, edit, check the retained values and review again. Confirm once. Verify HTTP 200, seven placed and three unplaced, with only the remaining Deep Strike unit offered to A. Inspect the passenger on both sides of the privacy curtain. Verify B cannot act for A. Close normally, compare both views and stop the server.

Both required graphical criteria passed. Codex performed the [complete Windows procedure](../development/p4-rapid-disembark.md) using Computer Use with one standalone Windows x64 Development Game on this candidate for at most ten minutes. Record tester, UTC time, revisions, observations, private evidence and cleanup. No owner style decision. Linux remains untested. Ingress transports, other transport actions, grants, attached units and Fire Overwatch resolution remain separate.

### Windows checks on 2026-12-18

Codex verified runtime `0100a85b0254bd8324e0268b81f684f3281dbb61` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [245 checks and both source reviews](evidence/2026-12-18-p4rp-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. In a fresh game the transport moved from (7,57) to (5,57). Core rejected (15,57) with a recorded HTTP 422 proposal_invalid and disembark_distance. Both stale attempts were blocked. After passenger and action reselection Core accepted (8.5,57) facing 0. Both players saw the passenger, nine unchanged rows and only A’s Deep Strike unit left for selection. The separate stationary transport regression also passed, including its rejection and the successful placement at (10.5,57) before Normal Move and Advance. Test-only non-strict starting cargo. Other modes, grants, attached groups, reaction resolution and Linux execution remain separate.

### Verified Windows copy

The tested Windows x64 Development Game at `0100a85` has 50 files (978,898,609 bytes). The nested executable SHA-256 is `613753f3f8edd5e9bc482d8ca5beb1a492b8dde18001b007b05914ea2efee632`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-rapid-disembark.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rp\0100a85\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RP-V1 and P4RP-V2 passed](evidence/2026-12-18-p4rp-visible.json) using Computer Use from 18:08:59 to 18:10:39 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `0100a85` at checkpoint `ad6a81c` with a separate Core 49.3.0 host. A saw six placed and four unplaced models, a single blank Rapid row, no path controls and the carrier at (5,57) facing zero. Picking filled X and Y and left facing blank. Cancelling cleared the draft without placing a token. A reviewed the pink passenger at (8.5,57) facing zero, edited without losing values, saw the marker vanish and reviewed again. One confirmation returned HTTP 200, seven placed, three unplaced and only the Deep Strike unit offered. A inspected the passenger. The handoff curtain hid the board and controls. B inspected the same position with no access to A’s choices. The game and launcher exited normally. Both player views confirmed the passenger at its assigned position and nine other unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 23 screenshots. No owner retest is required.

### Next increment

- [x] **[P3-SEL1](#p3-sel1--find-the-offered-movement-unit-on-the-board)** linked Movement unit choices to their visible models using the public option membership. The existing [Normal Move guide](../development/p4-normal-move.md) still asks testers to recognize part of an identifier. Verify that a player can find the right unit through the board or the choice list before submitting.

## P4-DS1 — Tactical Disembark from a stationary transport

[PR #24](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/24) merged at 2026-12-18 17:42:13 UTC as `accaa4292310489b6077d4432b273a55e6f0d65f`. [PR #25](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/25) starts there on `codex/p4-tactical-disembark`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. The [public contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L1199-L1213) keeps the same passenger active when ordinary Tactical Disembark succeeds.

### Implementation

- [x] Support one round-one Tactical Disembark for an unattached single circular model aboard one distinct unmoved transport. Match both proposal copies, authenticated viewer and game, active turn, single interaction variant, exact passenger and carrier rows and unmodified context. Bind the carrier and its pose to draft freshness. Reject mismatched cargo, ambiguous membership, stale data, other modes and overrides.
- [x] Label Tactical Disembark explicitly. Use the advisory ground editor, board picker, cancel, review and explicit confirmation. Submit only the generic placement, issued transport, tactical mode, movement status and empty overrides. Core alone judges legality. Report a recorded rejection with its supplied reason and require fresh unit and action selection. Preserve uncertain-command handling.
- [x] Use a disposable public HTTP game with a starting cargo manifest in the existing non-strict development profile. Keep the shipped creation fixture untouched. Independently compare the placed passenger and six unchanged models for both players. Stop at the passenger’s Normal Move and Advance offers.

### Verification

- [x] Obtain separate code and requirements source reviews. Run launcher checks, Editor and Game builds, Unit and Camera suites, copied Resources, Managed and Attach workflows, and a live native test. Verify unsupported and stale inputs, a recorded distance rejection at (15,57), explicit reselection, a fresh successful placement at (10.5,57) and both player projections.
- [x] **P4DS-V1 — Draft without moving.** Open the prepared game as A. Verify six placed and one unplaced model, one blank Tactical Disembark row and no path controls. Inspect the transport at (7,57). Pick a point and cancel. Confirm no passenger token appeared and the fields cleared.
- [x] **P4DS-V2 — Place and hand off.** Enter X 10.5, Y 57, facing 0. Review the pink passenger marker, edit, check retained fields and review again. Confirm once. Check HTTP 200, seven placed, none unplaced and A’s two follow-up choices. Inspect the passenger and hand off. Check the privacy curtain and B’s board without A’s controls. Close normally, verify both snapshots and stop the server.

Both required graphical criteria passed. Codex performed the [complete Windows procedure](../development/p4-tactical-disembark.md) using Computer Use with one standalone Windows x64 Development Game on this candidate for at most ten minutes. Record tester, UTC time, revisions, observations, private evidence and cleanup. No owner style decision. Linux remains untested. Strict army construction, other modes, attached groups, post-disembark movement and Fire Overwatch resolution remain separate.

### Windows checks on 2026-12-18

Codex verified runtime `429e50cf93f4c99c28a44138b9caa65c1030d624` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [238 checks and both source reviews](evidence/2026-12-18-p4ds-native.json) passed. The build at bb05c0f failed with C2039. UE 5.8 uses a shared string for the map key. Checking an FStringView fixed compilation. The affected source was reviewed again. The initial build also reported existing C4701 warnings in two unchanged E02 files. The initial requirements review requested the key fix. The initial code review missed it. Both passed on the repair. A opened a first-round Tactical Disembark offer. Core recorded HTTP 422 proposal_invalid with disembark_distance at (15,57). The original six tokens stayed in place and the passenger remained unplaced. Stale placement controls failed before and after explicit passenger and action reselection. Core accepted (10.5,57) facing 0 on the new offer. Both players saw the passenger there, six unchanged models and only Normal Move and Advance for that passenger. Test-only non-strict starting cargo in an isolated session. Other disembark modes, strict muster, post-disembark movement, the blocked Overwatch response and Linux execution remain separate.

### Verified Windows copy

The tested Windows x64 Development Game at `429e50c` has 50 files (978,860,209 bytes). The nested executable SHA-256 is `f9066685d45ad9a8582a37e5d0bc10936e8191416d36aad10a98c320997c59ed`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-tactical-disembark.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4ds\429e50c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4DS-V1 and P4DS-V2 passed](evidence/2026-12-18-p4ds-visible.json) using Computer Use from 17:55:16 to 17:57:00 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `429e50c` at checkpoint `720163d` with a separate Core 49.3.0 host. Player A saw six placed and one unplaced, one blank Tactical Disembark row, no path controls and the transport at (7,57). Picking filled X and Y. Cancel cleared the fields without placing a model. A reviewed the pink marker at (10.5,57) facing 0. Editing removed it and retained the values. A reviewed again and confirmed once. HTTP 200 showed seven placed and none unplaced, with Advance and Normal Move offered. The handoff hid the board and private controls. B inspected the same passenger and could not act for A. The game and launcher exited normally. Both player views confirmed the passenger at its assigned position and six other unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 23 screenshots. No owner retest is required.

### Next placement

- [x] **[P4-DS2](#p4-ds2--rapid-disembark-after-a-normal-move)** covered one ordinary Rapid Disembark after a transport’s Normal Move. Stop at the next unit selection and keep other modes separate.

## P4-IN2 — Strategic Reserves during the second Movement phase

[PR #23](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/23) merged at 2026-12-18 16:39:12 UTC as `07193741ca86738200609c5bd08f7fc4d43cba18`. [PR #24](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/24) starts there on `codex/p4-strategic-reserves`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`. Require the issued single method and leave edge and enemy-distance checks to Core.

### Implementation

- [x] Support ordinary round-two Strategic Reserves Ingress for one unattached single-model unit with a circular base in reserve, verified using the vehicle. Match both proposal copies, the authenticated player and game, active turn, interaction and physical inventory. Keep Deep Strike distinct. Reject mixed methods, incorrect reserve rows, transport passengers and large-model exceptions.
- [x] Use the existing advisory ground editor. Confirm one reviewed placement in the issued generic form without extra fields. Display supplied reasons on a recorded rejection and require explicit unit and action reselection for a new attempt. Keep the older controls stale.
- [x] Use the P4-IN1 test-only roster variant with A’s Deep Strike unit still off the board. Compare the vehicle’s identity and pose and eleven unchanged model rows independently for both players.

### Verification

- [x] Obtain independent code and requirements source reviews. Run launch checks, Editor and Game builds, Unit and Camera suites, copied Resources, Managed and Attach workflows and live Unreal tests. Cover malformed, stale and wrong-method inputs, one recorded rejection, unit reselection, corrected vehicle arrival and Deep Strike regression coverage in the Unit suite.
- [x] **P4SR-V1 — Advisory placement.** Open the prepared game as A. Check five placed and seven unplaced models, a single blank Strategic Reserves row and no path controls. Pick a point, cancel and confirm that no new token appeared and no fields were retained.
- [x] **P4SR-V2 — Confirm arrival.** Enter X 7, Y 57, facing 0. Review the advisory marker, edit and review again. Confirm once, check HTTP 200, six placed and six unplaced, inspect the arrived vehicle and check A’s remaining movement choices. Verify the privacy curtain and B’s view. Close normally and verify both snapshots and server shutdown.

Both required graphical criteria passed. Codex performed the [complete Windows procedure](../development/p4-strategic-reserves.md) using Computer Use with one standalone Windows x64 Development Game on this candidate for at most ten minutes. Record tester, UTC time, revisions, observations, private evidence and cleanup. No owner style decision. Linux remains untested. Other arrival rounds, disembarkation, stratagem placement, explicit exceptions and Fire Overwatch resolution remain separate.

### Windows checks on 2026-12-18

Codex verified runtime `937464e9123acce55961e385a1a3363c918a24b8` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [238 checks and both source reviews](evidence/2026-12-18-p4sr-native.json) passed. Existing warnings C4701 in E02WorldInputTests.cpp and E02WorldProofGameMode.cpp. No change to E02 in this PR. A opened an ordinary round-two Strategic Reserves offer for one vehicle. Core recorded HTTP 422 proposal_invalid with strategic_reserves_edge_distance at (7,55). The board stayed unchanged. Both stale control attempts were refused. Explicit unit and Ingress reselection produced a fresh offer. Core accepted (7,57) facing 0. Both players saw the same vehicle there, eleven unchanged models and the two remaining unit choices for A. The disposable variant uses a different unplaced B roster. The reaction in a canonical game remains blocked. Large-model exceptions, attached groups, other rounds and Linux execution are untested in this increment.

### Verified Windows copy

The tested Windows x64 Development Game at `937464e` has 50 files (978,866,865 bytes). The nested executable SHA-256 is `755f68ef407dd183cfa5310a2218928c644b78f4525c1142d903c35b9739bf25`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-strategic-reserves.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4sr\937464e\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4SR-V1 and P4SR-V2 passed](evidence/2026-12-18-p4sr-visible.json) using Computer Use from 17:39:38 to 17:41:11 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `937464e` at checkpoint `92433ce` with a separate Core 49.3.0 host. Player A saw five placed and seven unplaced models, one blank vehicle row and no path controls. A board pick filled X and Y. Cancel cleared the fields and left five tokens. Review showed one pink marker. Edit removed it and kept all values. After a second review and one confirmation, HTTP 200 left six placed, six unplaced and two choices for A. Both players inspected the same vehicle at X 7, Y 57, Z 0 and facing 0 degrees. The curtain hid the board and B could not act for A. The game and launcher exited normally. Both player views confirmed the vehicle at its assigned position and eleven other unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 22 screenshots. No owner retest is required.

### Next placement

- [x] **[P4-DS1](#p4-ds1--tactical-disembark-from-a-stationary-transport)** covered ordinary Tactical Disembark from an unmoved transport through the next offered action, subject to a public setup recipe. Keep other modes and post-arrival movement separate.

## P4-IN1 — Deep Strike during the second Movement phase

[PR #22](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/22) merged at 2026-12-18 16:19:48 UTC as `bedbb331b1afcd6ba1d6926472ae9e6b4ac0e8b6`. [PR #23](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/23) starts there on `codex/p4-deep-strike`. Use Core 49.3.0 at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` throughout. The [public contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L6929) distinguishes a recorded failed arrival from an unsuccessful transport.

### Implementation

- [x] Support the ordinary round-two Movement Ingress proposal for one unplaced Deep Strike unit. Verify the decision, authenticated viewer, active player, game, proposal copies, offered method, interaction, reserve context and exact physical model membership. Reject ambiguous, stale, unsupported or mismatched requests.
- [x] Use the existing editable ground draft in Core order, including optional board input, explicit facing, review markers, edit, cancel and confirm. Send only the offered generic placement form. Core determines success. Clear the editor on a changed request, refresh and handoff. Preserve uncertainty handling.
- [x] Prepare an isolated game through public HTTP with B selecting only a Deep Strike unit in reserve. Leave the client creation fixture intact. Independently verify three ordered arrivals and the nine other unchanged models for both players. Keep private IDs, seeds and credentials out of evidence.

### Verification

- [x] Obtain independent implementation and requirements source reviews. Run launcher controls, Editor and Game builds, Unit and Camera suites, copied Resources, Managed and Attach workflows and a live native round-trip. Cover negative offers, invalid input, stale dispatch and the recorded rejection route.
- [x] **P4IN-V1 — Review before arrival.** As A open the prepared game. Verify five placed and seven unplaced models. Check three empty Deep Strike rows in request order. Pick an advisory point, then cancel. Check no placed model moved and no point was retained. Hand off through the curtain to B, check the absent editor and return to A.
- [x] **P4IN-V2 — Confirm arrival.** Enter (2,56), (4,56), (6,56) in order at facing 0. Review three advisory positions, edit and review again. Confirm once, check HTTP 200, eight placed and four unplaced, and A’s next unit choices. Inspect an arrival. Hand off, check the other player’s view, close normally and verify both snapshots and server shutdown.

Both required graphical criteria passed. Codex performed the [complete Windows procedure](../development/p4-deep-strike.md) using Computer Use with one standalone Windows x64 Development Game on this candidate for at most ten minutes. Record the tester, UTC time, revisions, observations, private evidence location and cleanup. No owner style decision. Linux remains untested. Strategic Reserves, attached units, stratagem placement, other rounds and resolving Fire Overwatch are separate work.

### Windows checks on 2026-12-18

Codex verified runtime `61fb83734a6f49f00d0ee8a31ba7175f5893322e` on Windows x64 against Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [232 checks and both source reviews](evidence/2026-12-18-p4in-native.json) passed. Both reviewers identified a gap in B’s original position check. Verifier `11b0a3d` now rejects swapped poses and substituted model identities. No client code changed in that repair. The build retained compiler warnings about potentially uninitialized variables in two existing E02 files. A opened an ordinary round-two Deep Strike for three reserve models. An overlapping placement returned committed HTTP 422 proposal_invalid with end_on_model_overlap. Core returned to unit selection with five original tokens. Both obsolete control attempts were refused. Explicit unit and Ingress reselection produced a fresh request. Core accepted the ordered poses at (2,56), (4,56), (6,56), facing zero. Both player reads confirmed those coordinates, nine unchanged non-arriving rows and the two remaining choices. The disposable variant uses a different unplaced B roster. The reaction in a canonical game remains blocked. Strategic reserves, attached groups, other rounds and Linux execution are untested in this increment.

### Verified Windows copy

The tested Windows x64 Development Game at `61fb837` has 50 files (978,793,649 bytes). The nested executable SHA-256 is `401fbdf935610fad47d1f099e5169a661ce681d2dbbaa20f3f1868eecf858d61`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-deep-strike.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4in\61fb837\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4IN-V1 and P4IN-V2 passed](evidence/2026-12-18-p4in-visible.json) using Computer Use from 16:33:43 to 16:38:04 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `61fb837` at checkpoint `8f75597` with a separate Core 49.3.0 host. A saw five placed and seven in reserve. A board pick filled the first row. Cancel cleared all rows. The privacy curtain hid the board. B had no editor. Returning to A restored three blank rows. Review showed three pink markers. Edit removed them and retained all values. After a second review and one confirmation, HTTP 200 left eight placed, four unplaced and two movement choices. On both sides of the handoff Codex inspected all three arrivals at X 2, 4 and 6, Y 56, Z 0 and facing 0 degrees. B could inspect but could not act. The game and launcher exited normally. Both player views confirmed every arrival at its assigned position and nine other unchanged rows. The host survived the client and stopped normally. The linked evidence indexes the private reports and 45 screenshots. No owner retest is required.

### Next placement

- [x] **[P4-IN2](#p4-in2--strategic-reserves-during-the-second-movement-phase)** covered one ordinary Strategic Reserves arrival in a separate branch and PR. Preserve the Deep Strike method and keep large-model exceptions, transports and attached formations separate.

## P4-RX1 — Optional Fire Overwatch at the end of Movement

[PR #21](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/21) merged at 2026-12-18 15:47:36 UTC as `cacd87b23c237e7aabbd7186fb648ea927e9c96f`. [PR #22](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/22) starts there on `codex/p4-overwatch-decline`. This increment exposes the first optional reaction and the [Core 49.3.0 HTTP limitation](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2222) in disposable development games. Target selection, successful decline and resuming the parent phase are separate work. The pinned server rejects the documented decline before recording an outcome.

### Implementation

- [x] Recognize an explicitly declinable, parameterized Fire Overwatch at the end of Movement for the authenticated responding player. Match both proposal copies, actor, request, game, round, phase, timing, active player and option. Reject unsupported, ambiguous, stale or malformed offers. Keep hidden and other-player decisions non-actionable.
- [x] Explain the known limitation before submission. Provide an explicit diagnostic decline only for the responder. Use the documented payload and current viewer revision. Preserve the exact original command on an unbound error. Disable reconciliation for the known decline schema error. Never submit automatically or advance the board locally.
- [x] Prepare a disposable canonical game using public commands only. Check both views independently after the diagnostic, including revisions, hashes, board and still-pending reaction. Keep private evidence out of Git.

### Verification

- [x] Obtain separate source and requirements reviews. Run positive and negative parser and command controls, Windows Editor and packaged Game builds, launcher, Unit, Camera, resource, Managed and Attach checks.
- [x] **P4RX-V1 — Response ownership.** Open the prepared game as A. Check the ten models and four reserves with no response action. Hand off through the privacy curtain. As B check the named reaction, explicit limitation and diagnostic action. Refresh and check the same offer.
- [x] **P4RX-V2 — Rejected decline.** Submit the diagnostic decline once. Expect HTTP 400 `canonical_schema_invalid`, no accepted action, no further submission, the same ten visible tokens with inspection paused and a retained unresolved command. Do not replay the request. Close normally, verify both player views and stop the separate host.

Both required graphical criteria passed. Codex used Computer Use on Windows x64 with one standalone Development Game window for at most ten minutes. Follow the [two-terminal setup and test steps](../development/p4-overwatch-decline.md) on this candidate with Core 49.3.0. Record tester, UTC, exact revisions, observations, private evidence and cleanup. No owner style choice. Linux is untested.

### Windows checks on 2026-12-18

Codex verified runtime `99956a53837f068eeaf696e56313a5e66573301e` on Windows x64 with Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0. [227 checks and both source reviews](evidence/2026-12-18-p4rx-native.json) passed. The live test inspected both players after one HTTP 400 `canonical_schema_invalid` at `$.submission`. The command stayed unresolved, replay stayed disabled and both projections were unchanged. The automated test expects the failure. P4-RX2 remains open.

The first Editor build failed on a duplicate test constant in a shared compilation unit. After that fix both independent reviewers requested changes. The final parser checks the catalog timing and exact two-field trigger. The client also distinguishes the known schema failure from a lost reply. A second review required matching the game to authenticated metadata and checking the complete option and target type. A third review found that disabling inspection also hid the model tokens. The tested revision separates those decisions and checks the rendered session, viewer and projection version before retaining the tokens. The evidence preserves all four earlier results.

### Verified Windows copy

The tested Windows x64 Development Game at `99956a5` has 50 files (978,559,153 bytes). The nested executable SHA-256 is `5e6406868ea1046b33aa4c41fa88d3b2bffe0445c5e62c45adf5bf8af9764c96`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-overwatch-decline.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4rx\99956a5\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen result

[P4RX-V1 and P4RX-V2 passed](evidence/2026-12-18-p4rx-visible.json) using Computer Use from 16:18:05 to 16:18:59 UTC on 2026-12-18. Codex launched the Windows x64 copy built from `99956a5` at checkpoint `ed35493` with a separate Core 49.3.0 host. A saw ten placed models and four reserves with no response action. Handoff hid the board and player details. B saw the Fire Overwatch warning and diagnostic action, including after refresh. One explicit decline returned HTTP 400 canonical_schema_invalid at $.submission with zero actions accepted. All ten tokens remained visible in place. Clicking one left inspection paused. No handoff, replay or new decision was available. The launcher and game exited normally. The host survived the client and stopped without force after both player snapshots matched. Private receipts and 10 captures are indexed in the evidence. No owner retest is required.

### Separate follow-up

- [ ] **P4-RX2** needs Core to accept the decline before verifying no CP spent, no effect and a resumed parent. The diagnostic leaves this unchecked.
- [x] **[P4-IN1](#p4-in1--deep-strike-during-the-second-movement-phase)** completed independently. In a separate HTTP probe on 2026-12-18, B took the existing Deep Strike selection as its only unit and placed it in reserve. With no placed defender, both players completed round one and Core offered A round-two Ingress. A second public HTTP probe placed the three Deep Strike models at (2,56), (4,56) and (6,56). Both views agreed, all nine other models were unchanged and A had another movement unit choice. Keep the canonical client fixture intact. Prove placement in the Unreal client separately.

## P4-HOST1 — Windows Core startup reliability

[PR #20](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/20) merged at 2026-12-18 15:39:06 UTC as `4c026997ab5da19a2fdad75e1c1fb30e52e15800`. Branch `codex/p4-host-identity` starts there for [PR #21](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/21). In PRs #19 and #20, the first managed server after an Attach run twice failed while reading the launcher executable before the initial receipt existed. A fresh launch succeeded. This change covers that observation only. Keep Core 49.3.0, launcher paths, receipt format, existing gameplay and process ownership boundaries.

### Implementation

- [x] Briefly wait for a missing executable observation on the retained live process. Share the existing readiness deadline, limit retries and preserve the original process identity. Never launch a replacement or accept an unverified executable.
- [x] Reject ended processes, mismatched executables and persistent absence. Preserve cleanup and the original error. Leave Attach and Linux behavior unchanged.

### Verification

- [x] Obtain independent source and requirements reviews. Exercise immediate, delayed and missing observations, early exit, unexpected failure and wrong identity with deterministic controls. Rerun launcher and package regressions.
- [x] Start and stop a real pinned development server repeatedly, including immediately after an Attach package check. Check exact process and interpreter ownership, health, server survival on Attach, and shutdown after each launch. Reuse the verified PR #20 Windows package only after confirming unchanged client sources and package hashes.
- [x] **P4H-V1 — Managed standalone launch.** Use the prepared game, connect and create a fresh session. Confirm the authenticated A view, board, setup choices and HTTP 200, then close normally. Check for a clean launcher exit and owned host shutdown.

The required screen check passed. Codex used Computer Use with one visible Windows x64 Development Game window for up to ten minutes. No owner design review is needed. See the [Windows startup guide](../development/p4-host-identity.md). Record UTC, source, tester, package, Core, actions, private evidence references and cleanup. Native Linux remains deferred.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -Port 19159 -CoreVersion 49.3.0 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4advance\340286c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Windows verification

[Independent SOURCE reviews and 223 distinct automated checks](evidence/2026-12-18-p4host-native.json) passed at `455204e7f3df1a93873d06a3ddb4380698e876ed`. The six package workflows ran twice, giving 229 passes. The [launcher](../../scripts/Start-CoreDevelopmentServer.ps1) now checks the same process up to 20 times with waits of at most 25 ms within readiness. The offline tests included delayed module availability, missing path, Win32 partial copy, denied access, wrong executable, exit and deadline.

No Game or Editor inputs changed from `340286c`. Initial inventory verification stopped before launch because Unreal had generated three settings files and one log. The corrected verifier permitted only generated settings and logs in addition to the original 50 matching files. Four real managed hosts passed the identity, health and shutdown checks across two Attach-to-Managed cycles. Both separate hosts survived Attach and all four stopped without force. The transient observation was reproduced with inert processes. No claim that Windows delayed an observation in these real runs.

### Packaged screen result

[P4H-V1 passed](evidence/2026-12-18-p4host-visible.json) using Computer Use on Windows x64 from 15:45 to 15:46 UTC on 2026-12-18. At checkpoint `50d85d9` the launcher from `455204e` opened the verified `340286c` game with Managed Core 49.3.0. One click created the session. Player A saw HTTP 200, the board, 14 unplaced models and four secondary mission choices. No option was submitted. Alt+F4 closed the game. Both processes returned zero, and the owned server stopped without force. The linked evidence identifies both private captures and the receipt. No owner retest is required.

## P4-MV2 — One ordinary Advance

[PR #19](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/19) merged at 2026-12-18 15:18:51 UTC as `345b90a9c4762c2820fdec31cb6dcf6f964f4743`. Branch `codex/p4-advance` starts there for [PR #20](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/20). Keep [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L4648-L4695). This increment covers the first placed unit’s ordinary Advance through the next unit choice. Special movement grants, roll modifiers, overrides, rerolls, attachments and splits remain separate.

### Implementation

- [x] Require an issued Advance for the active viewer with matching round, unit, phase, source and ordinary settled roll. Bind the complete context including the roll to the offer. Leave unsupported variants uneditable.
- [x] Display Core’s settled Advance bonus in inches during editing and review. Keep the same ground editor, starts, waypoints, review, cancellation and explicit confirmation. Core owns the roll, movement allowance and legality.
- [x] Submit only the movement identity, mode and ordered path witness. Keep pending inputs private and clear them on a changed offer or handoff. Preserve Normal Move, Scout and placement.

### Verification

- [x] Obtain independent source and requirements reviews. Build Windows Editor and Game, cook, compare the copied package and run automated regressions including changed roll and malformed context cases.
- [x] On a real game select Advance. Reject an overlong detour via (16,50) with committed HTTP 422. Verify a fresh request, unchanged starts and unchanged roll, then submit the shorter route with the same ends. Check both viewers and reserves without assuming a die value.
- [x] **P4A-V1 — Select and edit.** Open the prepared session in the packaged game. Select A’s placed unit then Advance. Check the five starts and settled bonus. Pick a waypoint and cancel. Verify the unit stayed put, fields cleared and the bonus stayed the same.
- [x] **P4A-V2 — Review and advance.** Enter a waypoint and the five destinations. Check the bonus, ordered paths and originals in review. Edit and review again, then confirm once. Verify the moved unit, vacated start, refresh and handoff. Check that B sees the same board without A’s controls. Verify both projections and server ownership.

Both screen checks passed. No owner retest is required. Codex used Computer Use on Windows x64, one Development Game window for up to ten minutes. See the [Advance verification guide](../development/p4-advance.md). Record tester, UTC, source, package, Core, actions, results, private evidence references and cleanup. No new styling decision. Linux remains deferred.

### Windows automation

[Independent source reviews and 218 checks](evidence/2026-12-18-p4advance-native.json) passed for `340286c29d0fac1a7b1e9bbdee76eb18748ead19`. Coverage includes 139 offline cases, 63 Unit and Camera tests, four packaged resources, three Managed and three Attach workflows and six live games. Both Windows targets built and all 50 copied files matched. At `7a5ac5e`, requirements review found missing whitespace guards and the first Managed startup failed before launch. A retry passed. The revised candidate rejects blank IDs and reasons, adds paired-copy tests and has fresh reviews. The first live server also failed before session creation when Windows returned no launcher module. A fresh host succeeded. The [architecture](../../architecture.md#ordinary-advance) covers the roll and request binding.

Core recorded HTTP 422 for a detour via (16,50). The replacement request carried the same bonus and full roll record. The previous request was blocked locally. The same five endpoints with the first path via (3,50.1) and (5,50.1) succeeded. Both viewers saw the same moves, B’s original unit and four unplaced reserves.

### Verified Windows copy

The tested Windows x64 Development Game at `340286c` has 50 files (978,214,065 bytes). The nested executable SHA-256 is `cb96d366ea0b908bf42e6b670b25f11b16cbedca02a458f3417560d7f4ba0a13`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-advance.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4advance\340286c\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen results

Codex used Computer Use on Windows x64 with Core 49.3.0 on 2026-12-18 from 15:34 to 15:37 UTC. [P4A-V1 and P4A-V2 passed](evidence/2026-12-18-p4advance-visible.json) at `87e2d61` on the unchanged `340286c` package. The record references 49 private captures and the launch and server receipts.

Core rolled a one-inch bonus. Cancelling the picked waypoint kept that bonus and left the unit in place. Review showed the same bonus, ordered waypoint at (5,50.1), paths and five endpoints. Edit removed the preview and preserved inputs. One confirmation returned HTTP 200. After refresh and private handoff both viewers saw the first model at (5.85,50.143) facing zero. A had only two reserve choices and B had no submission controls. Both Core views matched all five endpoints. The game closed normally and the attached host survived verification before owned shutdown.

### Deferred dependencies that do not block this PR

An independent HTTP probe after the P4-MV2 stopping point found a Core 49.3.0 blocker. In two fresh reference games, A chose Remain Stationary for the placed infantry and both reserves. B then received `submit_stratagem_target_proposal` with `payload.declinable` true. The [documented decline](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2222) returned HTTP 400 `canonical_schema_invalid` at `$.submission`. The [shared HTTP payload schema](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/schemas/proposal-payload.schema.json#L5-L48) omits this decline. The same alternative is absent from the schema inspected at upstream `80cb5c5`. Only the pinned runtime was exercised. The Core checkout is unchanged.

- [x] **[P4-RX1 — Reaction diagnostic](#p4-rx1--optional-fire-overwatch-at-the-end-of-movement).** Handle the optional reaction for the acting viewer. Preserve the explicit HTTP error and an unchanged board on the affected contract. Leave the successful decline, parent resumption and round-two reserve arrival checks open until proven through public commands. Never advance a pending request locally.
- [x] **[P4-HOST1 — Windows startup](#p4-host1--windows-core-startup-reliability).** Before the next session milestone, handle a temporarily unavailable process module on the retained launcher. Reproduce the missing observation without a process restart. Check bounded failure, unchanged ownership and packaged startup. This issue occurred before session creation in both PR #19 and PR #20.

## P4-MV1 — One ordinary Normal Move

[PR #18](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/18) merged at 2026-12-18 14:59:08 UTC as `2f05cf4cd9e7d25e49e6702040a4d732c8fa3ae0`. Branch `codex/p4-normal-move` starts there for [PR #19](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/19). Use [Core 49.3.0 movement proposals](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L4648-L4695). This increment runs from A’s first Movement phase unit choice through the next unit choice. Advance, Fall Back, reinforcements, grants, attachments, split units and other movement variants remain separate.

### Implementation

- [x] Accept only a current ordinary Normal Move for the active viewer. Bind the issued proposal, round, source choice and spatial context. Use the projection’s placed physical members for one standard unit with one to five circular ground models.
- [x] Reuse typed and board-picked destinations and up to eight intermediate poses per model. Show starts, ordered paths and facings. Keep review, edit, cancellation and explicit confirmation. Preserve all placement and Scout flows.
- [x] Submit the ordered witness with the issued movement identity. Core owns legality and any committed rejection. Discard drafts for replaced requests and retain edits only on a verified identical offer.

### Verification

- [x] Obtain independent code and requirements reviews. Build Windows Editor and Game, cook, verify the whole copy and run automated regressions. Include offer and payload guards, full recovered waypoint comparisons and the placement rejection test carried from PR #18.
- [x] In a disposable game choose A’s placed unit then Normal Move. Test an illegal detour, committed HTTP 422 and fresh request. Submit a corrected path and verify both views, opponent and reserves.
- [x] **P4M-V1 — Select and edit.** Start the packaged game and open the prepared session. Choose A’s placed Scout unit, then Normal Move. Check the five starts and ground editor, pick a waypoint and cancel. Verify no move and a clean editor on return.
- [x] **P4M-V2 — Review and move.** Enter one waypoint, pick or type all five destinations and review the paths. Edit, check retained values and cleared markers, review and confirm once. Inspect the moved unit and empty start, refresh and hand off. Verify B sees the same result without A’s controls. Check both projections and host cleanup.

Both required graphical checks passed. No owner retest is required. Optional reproduction uses Computer Use, one Windows x64 Development Game window for up to ten minutes. No visual design decision is required. See [build, launch and expected observations](../development/p4-normal-move.md). Keep sessions and screenshots private. Record UTC, tester, source and package identity, Core, results, private evidence paths and cleanup. Linux remains deferred.

### Windows automation

[Independent reviews and 214 checks](evidence/2026-12-18-p4normal-native.json) passed for `6b94b599ac97c5c90549a7ea8980c92a0f4a5967`. Coverage includes 139 offline checks, 60 Unit and Camera tests, four packaged resources, three Managed and three Attach workflows and five live games. Windows Editor and Game built and all 50 copied files matched. The first build at `d3b466c` failed on an implicit UE JSON key conversion. Copying the key by length and pointer resolved it. The first live host failed at process identity lookup before any session began. The startup wrapper requested shutdown. A new server passed a fresh port check and hosted the five live tests. The [architecture](../../architecture.md#ordinary-normal-move) now describes the battle path.

Core recorded HTTP 422 for a detour via (12,50), kept all starts, and issued a fresh request. The client blocked the stale offer. The same five endpoints with the first path via (3,50.1) and (5,50.1) succeeded. Both views matched. A retained only the two reserve choices. B could inspect the board without submitting A’s choices.

## Verified Windows copy

The tested Windows x64 Development Game at `6b94b59` has 50 files (978,067,633 bytes). The nested executable SHA-256 is `3fd4d024247ec99d7fcfdacddf9c574af580febf401f875fd2f487541863bb0a`. No rebuild is needed here. Start the server and prepare a fresh session using the [two-terminal setup](../development/p4-normal-move.md#dedicated-game). The absolute command below replaces only the **last two lines** of terminal 2’s preparation block on this workstation. Use one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4normal\6b94b59\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen results

Codex used Computer Use on Windows x64 with Core 49.3.0 on 2026-12-18 from 15:14 to 15:17 UTC. [P4M-V1 and P4M-V2 passed](evidence/2026-12-18-p4normal-visible.json) at `4fc5abf` on the unchanged `6b94b59` package. The record references 52 private captures and the launch and server receipts.

The placed unit’s button read **CORE Intercessor-like Infantry**. Normal Move showed five starts. Picking filled only the waypoint. Cancelling cleared the fields without changing the board. Review showed the waypoint at (5,50.1), all paths and five endpoints. Edit cleared markers and preserved inputs. After one confirmation both viewers inspected the first model at (5.85,50.143) facing zero. A retained two reserve choices. B could see the result without A’s controls. Both Core views matched the five destinations, original opponent and four reserves. The game closed normally and the attached host survived verification before owned shutdown.

## P4-SC2 — Scout waypoints

[PR #17](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/17) merged at 2026-12-18 14:39:48 UTC as `1f1abaa10aa567bfe961b8581fa5848bf5480d46`. Branch `codex/p4-scout-waypoints` starts there for [PR #18](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/18). Keep [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3345-L3364) and the P4-SC1 membership limits. This increment ends at the other player’s next prebattle choices. Ordinary Movement phase actions follow separately.

### Implementation

- [x] Support zero to eight ordered intermediate ground poses per Scout model. This is an editor limit. Keep straight paths, destination fields, full original poses and submitted facings. Placement and redeployment must reject intermediate poses.
- [x] Add, remove, type or board-pick a waypoint without losing other edits. Show ordered poses and advisory paths at review. Clear all preview geometry on edit, cancellation, refresh or handoff. Retain edits only for the verified same offer after recovery.
- [x] Send the exact ordered paths on explicit confirmation. Keep distance, collisions and legality in Core.

### Verification

- [x] Obtain separate code and requirements reviews. Build Windows Editor and standalone Game, cook, compare the copied package and run automated checks including picking, invalid input, order, recovery and retained placement flows.
- [x] On a disposable Core game reject a detour with unchanged endpoints, reconcile the original command, then commit a corrected multi-segment path. Verify both player views, opponent and reserves.
- [x] **P4W-V1 — Editing and privacy.** Choose Scout for A. Add a waypoint, pick it on the board, remove it and verify the destination is separate. Arm another waypoint and hand off. Check the curtain, no editor for B and a clean editor for A.
- [x] **P4W-V2 — Path preview and submission.** Enter one intermediate pose, pick or type the five destinations, check the ordered review and path markers. Edit, verify marker removal and retained fields, review again and confirm once. Verify the original clears, B sees the same result and both choices, then close and verify both projections and host ownership.

Both required screen checks passed. No owner retest is required. Optional reproduction uses Computer Use, one Windows x64 Development Game window for up to ten minutes. No visual design decision is required. Use the [build, launch, input and recovery guide](../development/p4-scout-waypoints.md) with the branch’s own full package. Keep IDs, logs and screenshots private. Record tester, UTC, source and package identity, Core, actions, observations, evidence paths and cleanup.

### Windows checks

The [source reviews and 210 automated checks](evidence/2026-12-18-p4via-native.json) passed for `65d7fce0d6e9c1d8565f20b14119c0c3a3551abe`. Both Windows targets built. All 50 copied files matched. The total comprises 139 offline cases, 57 Unit and Camera tests, four package resources, three workflows each for Managed and Attach, and four live sessions. The first Scout path via (12,50) returned HTTP 422. Reconciliation preserved the exact offer. With destinations unchanged, the path via (3,50.1) and (5,50.1) succeeded. Both players saw the new poses.

The initial build at `e07490b` failed because two Slate callbacks inferred an enum for an integer argument. Explicit integer arguments fixed the build. The two previous E02 C4701 warnings remain. The next movement change should compare every recovered waypoint field and isolate the non-Scout draft rejection assertion. Both placement encoders already have separate negative tests.

## Verified Windows copy

No rebuild is needed here. The tested Windows x64 Development Game at `65d7fce` has 50 files (977,895,601 bytes). The nested executable SHA-256 is `0e01677d5dd18dc628235762253b1dc765f4d4c67982feb6f843a8f52b38c42d`. Start the server and prepare the game using the [two-terminal setup](../development/p4-scout-waypoints.md#dedicated-game). The absolute command can replace the **last two lines** of terminal 2’s preparation block on this workstation. Use only one launch.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4via\65d7fce\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen results

Codex used Computer Use on Windows x64 with Core 49.3.0 on 2026-12-18 from 14:52 to 14:57 UTC. [P4W-V1 and P4W-V2 passed](evidence/2026-12-18-p4via-visible.json) at `297f6b7` with the unchanged `65d7fce` package. The record references 61 private captures and the launch and server receipts.

Picking filled only the waypoint. Handoff cleared the armed editor. Review showed five pink endpoints and amber paths. The model at (3.8,50) can obscure the marker at (4,50.1). The ordered text remained readable. Editing the waypoint to (5,50.1) exposed the marker. After restoring it, one confirmation returned HTTP 200. Both views showed the first model at (6.1,50.143) facing zero, all five reviewed destinations, the original opponent and four reserves. B retained both choices. The game closed normally and the attached server survived verification before owned shutdown. Linux remains untested.

## P4-SC1 — One straight Scout move

[PR #16](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/16) merged as `24b4e0a47d33a08cdec8c6f82eb3e1f425026d9a` at 2026-12-18 14:01:40 UTC. Branch `codex/p4-scout-move` for [PR #17](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/17) starts at that merge. Use [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3345-L3364) at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`.

**Stop after the first ordinary Scout move and the next player's prebattle choices.** Support one unsplit, unattached ground unit of one to five placed, centered circular models. Leave transports, reserves, intermediate waypoints, other movement kinds and Linux acceptance open.

### Implementation

- [x] Bind the standard `submit_scout_move` offer to the current viewer, revision, action, rule, issued distance, proposal context, ordered members and original poses. Block stale, mixed and unsupported offers.
- [x] Show the issued distance, each starting pose and a typed or board-picked destination. Review straight ground paths with pink endpoints and inspectable original models. Support edit, cancel and privacy-cleared handoff.
- [x] Confirm once using a public `ScoutMoveProposal` and a two-pose `PathWitness` entry per member, including unchanged models. Preserve full starts and facings. Core alone validates movement. Reconcile the original rejected command and verify the unchanged offer before restoring edits.

### Verification

- [x] Independent code and requirements reviews. Build Windows x64 Editor and standalone Game, cook, compare the entire copied package, run offline, Unit, Camera, packaged resources, Managed and Attach tests.
- [x] Run live single and group placement, redeployment and Scout tests. Verify HTTP 422 lock, explicit recovery, unchanged starts, one corrected group, both player views, unchanged opposing models and four unplaced reserves.
- [x] **P4S-V1 — Scout editing and privacy.** Open the prepared game as A. Inspect A's scout at (2,50). Choose Scout Move, check the six-inch offer and five starts. Pick a destination, cancel, then pick again and arm another row. Hand off to B. Check the curtain, no A editor for B and clean fields with no armed row on return.
- [x] **P4S-V2 — Review and movement.** Pick near (6,50), type the other four destinations from the guide, all facing zero. Review five pink endpoints, inspect the original, edit and review again. Confirm once. Inspect the moved scout and empty start, refresh and hand off to B. Verify B's choices and both views. Close normally and check server ownership.

Both required screen checks passed. For an optional repeat, use a single Windows x64 standalone Development Game window for up to ten minutes. Follow the [build, copy, dedicated server and input guide](../development/p4-scout-testing.md). With terminal 1 running Core on port 19159, use PowerShell 7 in the Unreal repository root in terminal 2.

```powershell
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_scout.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4scout-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

Record tester, UTC, frozen source, binary and Core identities, observations, private evidence location and cleanup. Keep captures, IDs, logs and receipts private. No owner style decision is required.

### Initial verification

The first candidate `e767c58` passed the offline controls. The Windows build failed when Unreal compiled two existing JSON field helpers together. A source audit also found a missing Python import for the disposable receipt name. The repair distinguishes the test helper, initializes the parsed start vector explicitly and restores the import. Keep the failed build and review separate from the next candidate.

### Windows build and regression results

[Independent code and requirements reviews and 341 automated cases](evidence/2026-12-18-p4scout-native.json) passed on `6a13823ee1d366dc8c4db2de10232c8ca2f2effe`. Both Windows targets built. The copied Development Game matched the archive across all 50 files. The total comprises 139 offline checks, 56 Unit and Camera cases, 132 historical E01 boundary cases, four resource checks, three workflows per Core mode and four live sessions.

The first boundary invocation omitted its fixture root. After supplying it, Unreal passed the 132 expanded cases but the supervisor timed out waiting for owned descendants. The isolated repeat checked all 132 and exited normally. The build still reports C4701 warnings at two unchanged E02 sites. Start labels use 15 significant digits, so retyping them can lose precision. The submitted starting poses retain their full values.

Single, group and redeployment regressions passed. An over-budget fifth Scout path returned HTTP 422. Explicit reconciliation verified the original offer and unchanged starts. The corrected four-inch move updated all five scouts. Both player views agreed, with B’s models and all four reserves unchanged and B offered the next choices.

After the dedicated server and fresh game are ready, the following command can replace the final two lines of terminal 2’s setup block on this workstation. Run just one copy. Enter the printed ID and choose **Open existing session**.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4scout\6a13823\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Packaged screen results

**P4S-V1 and P4S-V2 passed. No owner retest is required.** Codex used Computer Use on 2026-12-18 from 14:18 to 14:22 UTC. The [screen record](evidence/2026-12-18-p4scout-visible.json) binds launch checkpoint `23f814a07f8f6b5de01238dac2f338dcc17e20c1` to the packaged Windows game from `6a13823` and the pinned Core 49.3.0. The game ran for 264 seconds. The 54 private captures are under `.local/development/p4scout-visible-captures/`.

- **P4S-V1** — A saw all five starts and the six-inch offer. Picking and cancelling affected only the draft. Handing off with row two armed hid the board and removed the editor. A returned to blank destinations with no active pick.
- **P4S-V2** — A picked (5.850,50.143) and typed the other four endpoints. Review showed five pink markers alongside ten actual models. Scout 001 remained inspectable at (2,50,0). Edit kept the values and removed the markers. One confirmation moved all five. The old start was empty. After refresh and handoff B saw 001 at (5.850,50.143,0), facing 0°, and both next choices. We stopped before either choice.

The launcher and game exited normally. Both Core views confirmed the positions, unchanged opposing models and four unplaced reserves. The attached server stayed healthy until the test owner stopped it without force. Linux and broader P4 acceptance remain open.

## P4-RD1 — Redeploy one placed unit

[PR #15](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/15) merged at 2026-12-18 04:37:38 UTC as `f4d7e9bb39ffd93e462e784d6bdec1b0e10f1ab0`. Branch `codex/p4-redeployment` for [PR #16](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/16) starts at that merge. Keep [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3311-L3343) at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`.

**Stop after one Core-issued redeployment and the next player's prebattle choices.** Support the standard redeploy rule for one unsplit, unattached unit of one to five already placed centered circular models on the ground. Defer Scout movement, reserve arrivals, other placement families, formation tools and Linux acceptance.

### Implementation

- [x] Bind the redeploy editor to the current player, revision, request, exact prebattle action, source rule, context and ordered membership. Require current placed poses. Reject incomplete, stale, mixed-family, attached, split or unsupported offers without falling through to immediate submission.
- [x] Distinguish redeployment in the editor and confirmation. Reuse typed input and board picking. Keep original models inspectable and the pink draft separate during review. Clear private drafts and picks on handoff.
- [x] Send all reviewed replacements once via the public prebattle placement command. Preserve ordinary deployment. Restore a rejected draft only after explicit reconciliation and verification of the unchanged offer including original poses. Core alone checks legality and updates positions.

### Verification

- [x] Independent CODE and requirements reviews of the frozen source. Build Windows x64 Editor and standalone Game. Cook and compare the entire package. Run offline, Unit and Camera, packaged resources, Managed and Attach checks.
- [x] Run both ordinary deployment regressions and one real redeployment from a fresh public setup recipe. Verify 422 recovery, no partial move, same five model identities at new poses, four reserves, unchanged opposing models and both player projections.
- [x] **P4R-V1 — Original positions and privacy.** Open the disposable game as A. Inspect B's original scout at (3,3). Hand off to B, select the offered scout redeployment and pick a point. Arm another row and hand off. Check the curtain, no editor for A, then fresh fields and no active pick for B.
- [x] **P4R-V2 — Replacement and inspection.** Pick near (40,8) and type the remaining four positions from the guide, facing 180°. Review, inspect the original, edit and review again. Check ten placed and four unplaced. Confirm once, inspect the new first position, check the old position is empty, refresh and hand off to A. Verify A's prebattle choices and both views. Close normally, verify the attached host survived and stop the dedicated server.

Both required screen checks passed. The steps below reproduce them. Codex uses Computer Use with one Windows x64 packaged Development Game for up to ten minutes. Follow the [build, dedicated Core setup, session preparation and input guide](../development/p4-redeployment-testing.md) on this branch. In PowerShell 7 from the repository root with the dedicated server on port 19159, prepare and launch a fresh test game as follows.

```powershell
$ErrorActionPreference = 'Stop'
& ./scripts/Start-CoreDevelopmentServer.ps1 -Mode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' | Select-Object status
$receiptPath = & ./.local/core-49.3.0/Scripts/python.exe -I -B ./tests/migration/prepare_p4_redeployment.py
if ($LASTEXITCODE -ne 0) { throw 'Preparation failed.' }
(Get-Content -LiteralPath $receiptPath -Raw | ConvertFrom-Json).session_id
$taskExe = (Get-Content -LiteralPath './.local/p4redeploy-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

Record tester, UTC, source, binary and Core identities, observed results, private evidence location and cleanup. Keep the disposable ID, logs, receipts and captures private. No owner styling decision is required.

### First candidate

The Windows package built at `add5297`. Offline controls passed, but the native suite had 51 passes and two failures, Redeploy.Offer and Redeploy.Envelope. The reader expected 20 fields where the pinned request has 21. Independent source reviews requested changes. The repair uses the full 21-field request and tests rejection of an extra key. The two-view verifier now requires three deep strike models and one strategic reserve model with no poses. The original failures stand.

### Windows package and automated results

[Independent source reviews and automated verification](evidence/2026-12-18-p4redeploy-native.json) passed for `5b507dcf11a4b2b56082eefe14fc2a6c067ef156`. Windows Editor and standalone Game built, cooked and passed the package comparison. The final run passed 205 checks including 139 offline, 53 Unit and Camera, four packaged resources, three workflows each in Managed and Attach, two ordinary placement regressions and one redeployment workflow.

The live redeployment test submitted an off-board final member. HTTP 422 locked further actions. Explicit reconciliation recovered the same offer and original positions. One corrected confirmation moved the five issued scouts. Both projections showed A's unchanged scouts and four reserves with no poses. A received the next prebattle choices.

The first attempt to start the dedicated Attach host failed in `Start-CoreDevelopmentServer.ps1` at line 70 while reading the process executable. After Attach passed in a fresh shell, the next dedicated host failed at the same line before running the live regressions. Both ports were clear before each retry. Running the live suite in its own fresh PowerShell process succeeded. The intermittent failure remains unresolved. The first build also reported two C4701 warnings in unchanged E02 proof files.

After preparing the disposable game in terminal 2, this command launches the verified copy without rebuilding or setting an executable variable. Enter the private ID in the client and choose **Open existing session**.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4redeploy\5b507dc\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

### Screen results

Codex completed [both Windows x64 screen checks](evidence/2026-12-18-p4redeploy-visible.json) with Computer Use on 2026-12-18 UTC. Launch checkpoint `eb81616dbfb2c9f0e57d730e57323d56e207122a` used the standalone Game from `5b507dc` and the pinned Core 49.3.0 in Attach mode. The run took 332 seconds. The record includes the binary hash and paths to the 63 private captures and verification receipts.

- **P4R-V1 passed.** A inspected B’s first scout at (3,3,0). Picking for B filled one row. Handoff with row two armed hid the board and cleared the draft and pending pick. A had no editor. B returned to five empty coordinate pairs.
- **P4R-V2 passed.** The first pick was (39.961,8.081). Five pink proposals left the originals inspectable. Edit preserved all entries. One confirmation replaced the five scouts. The old location was empty. Both players saw the new position at Z zero, facing 180°. Both projections matched the five replacements, unchanged opposing scouts and four unplaced reserves. A received the prebattle choices. No Scout move was submitted.

The launcher and game exited normally. The attached host stayed healthy for verification and its owner stopped it without force. All 50 package files still matched. No owner retest or style decision remains for this increment. Linux remains untested.

## P4-DEP3 — Pick deployment coordinates on the board

[PR #14](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/14) merged from `42c22761bc33302293ce20ac52d2a542e43c7d6c` as `af0601a842bf37bdcef89ba6dfbdb5fd0dc57b21` at 2026-12-18 02:20:42 UTC. Branch `codex/p4-board-deployment` for [PR #15](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/15) starts at that merge. Retain [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3269) at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`.

**Stop at optional board input for the existing ordinary deployment editor.** One deliberate click supplies one row’s X and Y at Z zero. Preserve numeric editing and the existing one-to-five-model limit. Defer drag placement, formation tools, automatic facing, other geometry, legality overlays, terrain height, new commands, movement and Linux acceptance.

### Implementation

- [x] Bind an explicit Pick X/Y control to the issued model and current viewer, request, revision and projection. Show which row is active. A valid point replaces only that X/Y pair at 0.001-inch precision and ends picking. Preserve facing, all other input and the existing Tab order.
- [x] Deproject through the current camera and viewport geometry. Invert the display transform on the ground plane with board centre, Y direction and units intact. Reject invalid rays and outside hits without clamping. Retain normal unarmed inspection, camera and UI input. Never turn a drag into a point.
- [x] Keep picks local. Clear targeting on Escape, cancel, review, focus loss, session change and teardown. Never expose a prior viewer’s draft. Require the existing complete review and explicit confirmation before Core receives any deployment.

### Verification

- [x] Independent CODE and requirements audits of frozen source. Cover transform and bounds, camera changes, stale targets, row isolation, one-shot consumption and preservation of typed values in native tests.
- [x] Build Windows x64 Editor and standalone Game, cook and compare the complete copy. Run offline controls, native Unit and Camera, packaged resources and Managed and Attach, then both real deployment regressions including HTTP 422 recovery.
- [x] **P4B-V1 — Input and privacy.** Start a fresh game, select fixed Assassination and Bring It Down as A and B, complete reserves as A, then choose B’s scout unit. On the empty board check a specific row, off-board click, drag, Escape, arm again, click, one-shot behaviour, typed facing, neighbour preservation and cancellation. Hand off with a pick active. Check A has no B editor and B returns to an empty, inactive draft.
- [x] **P4B-V2 — Review through handoff.** Use a board pick near (3,3) for the first scout. Fill the other rows at (3,4.8), (3,6.6), (4.8,3), (4.8,4.8), all facing 180°. Check the first picked value survives review and edit. Check zero placed before confirmation. Confirm once, inspect the accepted first scout against the reviewed coordinates, refresh and hand off to A. Check five placed, nine unplaced, next choices and normal inspection. Close normally and verify managed Core shutdown.

Both required graphical checks passed. The steps below reproduce them. The Codex coordinator uses one packaged Windows x64 Development Game window at a time for up to ten minutes with this exact Core. Follow the [preparation, build, copy, launch and input guide](../development/p4-board-deployment-testing.md). From the repository root in PowerShell 7 after preparation run the following.

```powershell
$taskExe = (Get-Content -LiteralPath './.local/p4board-client-executable.txt' -Raw -ErrorAction Stop).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable $taskExe
```

Record tester, UTC, frozen revision and binary, Core identity, observations, cleanup and private evidence paths. Keep sessions and captures private. No owner styling decision is required.

### Windows build and live Core

The prepared copy on this workstation can be launched from any PowerShell 7 session without rebuilding or setting variables.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4board\bc91918\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

[Source and native verification](evidence/2026-12-18-p4board-native.json) passed for `bc9191815bd2770d8253cc0a70c0bc3195017ea7`. Two independent source reviewers checked the frozen implementation and requirements. Windows Editor and Game built successfully. The cook and full package comparison passed, along with 201 automated checks. All 139 offline controls, 50 native Unit and Camera tests, four packaged resource checks and three packaged Core workflows in each of Managed and Attach passed. The single-model regression and the fresh-game group test both passed against real Core. The six new tests cover board conversion, camera motion, row selection, stale state and input preservation. Live tests use the existing numeric submission path and cover rejection, reconciliation and both player views. Two compiler warnings in unchanged E02 proof files remain documented in the build record.

### Screen results

**P4B-V1 and P4B-V2 passed. No owner retest is required.** On 2026-12-18 UTC, Codex used Computer Use to run the packaged game from checkpoint `81ad7bac462c7411653455972c69158c8cf31b40` against managed Core 49.3.0. The [screen verification record](evidence/2026-12-18-p4board-visible.json) identifies the tested binary, launch receipt and 80 private captures. The game ran for 464.54 seconds within the ten-minute limit. The game and launcher exited with code zero and the owned server stopped normally.

- **P4B-V1** passed with a row-two pick. Off-board clicks and drags left the picker active without changing the draft. Escape ended picking. One valid click after rearming filled only X/Y and preserved the typed 125° facing and row one’s X of 11.25. Cancel cleared the draft. Handoff hid the board and returned B to fresh rows with no active pick.
- **P4B-V2** passed with one point picked and four typed. Review showed five pink markers and zero placed. Edit preserved the values. One confirmation produced five placed and nine unplaced. After refresh and handoff, both viewers could inspect B’s first scout at the reviewed (2.760, 3.028, 0) inches facing 180°. A saw three next choices. Testing stopped before A submitted another deployment.

## P4-DEP2 — Deploy one small unit

[PR #13](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/13) merged from `a25a7e83925cb3331bfd87b77fcd47a25d9abd11` as `c0279c3181ec0300f4a28f61922d71e4ccad7fe9` at 2026-12-17 23:31:31 UTC. Branch `codex/p4-group-deployment` for [PR #14](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/14) starts at that merge. Keep [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3269) at `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1`.

**Stop after the first five-model deployment from a fresh game.** Support ordinary ground deployment of one unattached, unsplit unit with one to five centered circular bases. Five covers the largest unit in this opening fixture. It is a preview limit. Defer larger groups, attachments, other shapes, split successors, formation generation, board-click editing, further placement families, movement and Linux acceptance.

### Implementation

- [x] Bind all and only the issued models, in request order, to the current player, army, physical unit and proposal. Reject incomplete, duplicate, extra, stale or unsupported membership. Preserve individual radii, IDs, poses, context and viewer revision.
- [x] Provide per-model X/Y inches and facing input at ground level. Reject malformed or incomplete input before review. Preview the whole draft separately from authoritative tokens, counts, picking and camera bounds. Edit or cancel locally. Clear old controls and markers on invalidation or handoff.
- [x] Confirm the full group in one public command. No partial submission, local legality or guessed positions. Preserve exact-command reconciliation, restore all rows only on the verified unchanged offer and retain the single-model workflow.

### Verification

- [x] Fresh independent CODE and requirements audits of frozen runtime source. Test group membership and order, draft lifetime, invalid input, stale offers, duplicates and precise serialization.
- [x] Build Windows x64 Editor and Game, cook and verify the complete package copy. Run offline controls, native Unit and Camera, resources, Managed and Attach regressions and the real one-model and group tests. Verify an invalid group, explicit recovery and all five authoritative placements for both players.
- [x] **P4G-V1 — Fresh game, privacy and input.** Create a game as A. Choose fixed Assassination and Bring It Down. Hand off to B and choose the same pair. Return to A and complete reserve declarations. Hand off to B and deploy the scout unit. Check five rows and no placed models. Try an incomplete draft, cancel it and check a partially filled draft clears through handoff and return. A must have no B editor.
- [x] **P4G-V2 — One group, one result.** In issued order enter (3,3), (3,4.8), (3,6.6), (4.8,3), (4.8,45), all facing 180°. Review five advisory markers, verify no model can be selected, edit and review again. Confirm once. Expect HTTP 422 and locked mutation controls. Explicitly reconcile, check all five original rows, change only the final Y to 4.8 and review. Confirm once. Inspect a placed scout, refresh and hand over to A. Expect five placed, nine unplaced and the next deployment choice. Close normally and verify owned Core cleanup.

Both required graphical checks passed. The following steps reproduce them. The Codex coordinator uses the frozen Windows x64 Development Game, the exact Core above and [complete preparation, build, copy, launch and input instructions](../development/p4-group-deployment-testing.md). After preparation, launch in PowerShell 7 from the repository root.

```powershell
$taskExe = (Get-Content -LiteralPath './.local/p4group-client-executable.txt' -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable $taskExe
```

Use one owned game window at a time for at most ten minutes each. Record UTC, tester, source, executable hash, server identity, observations, cleanup and private evidence paths. Do not publish sessions or screenshots. No owner styling decision is needed.

### Windows build and live Core

The prepared copy on this workstation can be launched from any PowerShell 7 session without rebuilding or setting variables.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion 49.3.0 -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p4group\b27f835\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

[Source and native verification](evidence/2026-12-17-p4group-native.json) passed for `b27f8350dbbd4bafea69c8479d563d190f3c8a0e`. Two independent source reviewers checked the frozen implementation and requirements. Windows Editor and Game built and the cook and full package comparison passed. All 139 offline controls, 44 native Unit and Camera tests, four packaged resource checks and three packaged Core workflows in each of Managed and Attach passed. The single-model regression and the fresh-game group test both passed against real Core. After the invalid group returned HTTP 422, explicit reconciliation found the original offer with zero placed. Correcting only the last Y placed all five with the issued identities, radii, positions and facings in both player views.

### Screen results

**P4G-V1 and P4G-V2 passed. No owner retest is required.** The Codex coordinator used Computer Use on Windows x64 at launch checkpoint `9ffce955076dae5c3e8e662829e800dce281d423` on 2026-12-17 UTC. The [screen record](evidence/2026-12-17-p4group-visible.json) identifies the runtime, launcher, Core build, executable hash, private report and 79 private captures. One packaged game ran for 289 seconds.

- **P4G-V1** passed from a new game. The first row flagged its missing Y without a placement. Cancel cleared it. Handoff hid the partial draft. A could not access B’s editor, and B returned to fresh rows.
- **P4G-V2** passed with all 15 inputs. Clicking a preview left zero models selected. Edit retained the values. HTTP 422 `proposal_invalid` locked new actions without supplying a detailed cause. Reconciliation restored all five rows at the same revision. Changing the fifth Y from 45 to 4.8 and confirming once placed the group. Both players saw five placed and nine unplaced, with the fifth scout at (4.8, 4.8, 0) facing 180°. A saw three next choices. The game, launcher and managed Core closed normally.

The live client can now deploy the first ordinary unit from a fresh game. The rest of setup, wider placement, movement, visual design and Linux verification remain open.

## P4-DEP1 — Deploy one model

[PR #12](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/12) merged from `954ba774f2c8c6b3c432cdc2eacf2170b4432005` as `657a8d3273a74f3a663c44bdd443810594a54f6c` on 2026-12-17 at 17:26:11 UTC. Branch `codex/p4-deployment` for [PR #13](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/13) starts at that merge. Keep [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3269) and the Windows x64 Development Game.

**Stop at ordinary ground deployment for one unattached, unsplit, circular model.** The existing P3c setup helper supplies the earlier grouped placement on a fresh test game. Grouped deployment, other shapes, split or attached units, board-click editing, terrain heights, movement including P4a, other decision families, new endpoints and Linux acceptance stay open. This does not enable end-to-end setup from an empty game.

### Implementation

- [x] Recognize only the current player's visible `submit_deployment_placement` request. Cross-check the issued proposal, actor, rules unit, component, model and public army. Never parse identity prefixes or offer the parameterized placeholder as a finite option.
- [x] Edit X/Y inches and facing degrees at Z zero. Reject malformed numeric input. Review a distinct local marker without affecting picking, counts or camera bounds. Allow editing and cancellation. Only explicit confirmation sends one player command through the public v3 route using the reviewed identity, context, pose and viewer revision. Only a refreshed Core projection can place the model.
- [x] Clear stale controls and previews on invalidation, refresh and handoff. Report actual HTTP errors and missing diagnostics. A bare 422 has no receipt. For this pinned operation only, after explicit identical-command reconciliation returns `422 proposal_invalid`, require an authenticated read proving the same revision and identical pending proposal before restoring edits. Keep ambiguity locked and retain the command otherwise. Never auto-retry or claim a journal receipt from that error.

### Verification

- [x] Freeze the source and run fresh independent CODE and requirements reviews. Test unsupported and stale offers, payload identity, numeric input, draft lifecycle, duplicate prevention and uncertain outcomes.
- [x] Build Windows Editor and Game, cook, package and copy the whole archive. Run Unit, Camera, resources, Managed and Attach regressions plus offline launcher checks. Check a new deployment through real Core and verify both final player projections.
- [x] **P4D-V1 — Draft and privacy.** In the prepared game, open as A and select the offered strategic reserve unit for ordinary deployment. Try malformed input, review (7,57,0°), edit and cancel. Check that only the local marker changes, with five placed and nine unplaced. Review again and hand off. Check the curtain clears the board and editor, B cannot submit A's request, and returning to A requires a fresh draft.
- [x] **P4D-V2 — Reject, recover and place.** Review (20,10,0°) and confirm once. Expect HTTP 422, no new token and no edit or duplicate action while uncertain. Explicitly reconcile the retained command. Check the unchanged offer and restored values, then edit to (7,57,0°), review and confirm once. Check six placed, eight unplaced, inspect the new token and refresh. Close normally. Verify both player views, attached host health and owned shutdown.

Both required graphical checks passed. To reproduce them, follow the steps above on the frozen Windows build with Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` using the [full preparation, compilation, copy, session and launch commands](../development/p4-deployment-testing.md). After preparing the disposable session, run from the repository root in PowerShell 7.

```powershell
$taskExe = (Get-Content -LiteralPath './.local/p4dep-client-executable.txt' -Raw).Trim()
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion 49.3.0 -Endpoint 'http://127.0.0.1:19159/' -ClientExecutable $taskExe
```

Limit each owned game window to ten minutes, one at a time. Record tester, UTC, candidate, executable hash, host identity, results, private evidence locations and cleanup. No owner style decision is required.

**[Automated verification and source reviews](evidence/2026-12-17-p4dep-native.json)** passed for `d2c656504ed01a91e7a2e56fe5730c21c5e3e816` on 2026-12-17 UTC. Criteria froze at `17aa56a`. Fresh CODE and requirements reviewers passed the repaired source. The coordinator built both Windows targets, cooked and packaged the game, and verified a 50-file copy by hash. All 139 offline cases, 41 Unit and Camera tests, four resource checks, three Managed and three Attach workflows, and the opt-in Unreal deployment test passed. The last test recovered from the actual HTTP 422 and committed the corrected pose. A read-only verifier checked both players. Run each managed host separately.

The first review caught an incorrect acceptance message after Refresh. The repair also rejects a proposal omitting another visible member. An intermediate build at `9bf967f` failed on a UE JSON key type. A later Managed attempt stopped before client launch while another owned test host was active. The record preserves both failures and the successful reruns.

**[P4D-V1 and P4D-V2 passed](evidence/2026-12-17-p4dep-visible.json)** on 2026-12-17 UTC. The Codex coordinator ran the standalone Windows x64 client at launch checkpoint `447d57f` using runtime source `d2c6565` and the same pinned Core. The executable SHA-256 was `0d11878da30f32063ca91a968c57f2e91e07ee355438e66556d9367c127342dd`. The 42 private captures are under `.local/development/p4dep-visible-captures/`.

- **P4D-V1** covered malformed input, review, selection isolation, edit, cancel and handoff in both directions. The pink preview never counted as a placed model. The other player saw no editor and the returning player had a blank draft.
- **P4D-V2** showed HTTP 422 `proposal_invalid` and the missing-detail notice. Explicit reconciliation restored the entered pose at A's unchanged revision 29. A single corrected confirmation advanced A to revision 33. The new token could be inspected and survived refresh. Both player projections confirmed six placed and eight undeployed, with the new model at (7,57,0) facing 0°. The game and launcher exited normally. The attached service stayed healthy until its separate owner stopped it.

**P4-DEP1 is complete. No owner retest is required.** That revision needed a prepared position for the opening five-model unit. P4-DEP2 now handles it from a fresh game. The broader P4 placement and movement checklists remain open.

## P3c — Inspect placed models

[PR #11](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/11) merged at head `988d6d46ad3e265f1c2eab8131a9c37fad1122d9` as `79731e324a0c576d0a6668f9520aa9e54cfbd36e` at 2026-12-17 04:57:51 UTC. Branch `codex/p3c-model-inspection` for [PR #12](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/12) starts there. Keep Core `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0 and the existing packaged Windows x64 preview.

**Stop at read-only inspection of one viewer-visible circular model token.** The player can see how many supplied models are unplaced, click a placed token, see it highlighted with its issued ID, owner and position in Core inches, and clear the selection. This PR excludes deployment or movement controls, physical roster joins, additional shapes, hover, cycling, multi-selection, new endpoints, interface redesign and Linux acceptance. The test helper may prepare a disposable position using the existing public development service.

### Implementation

- [x] Validate model identity and placement from the authenticated projection. Count supplied non-placed states without inventing a location or inferring undisclosed rows.
- [x] Use the current viewport and camera to pick the nearest displayed circular token. Keep selection and highlight local. A subsequent empty click clears it. Panel input, camera gestures, dragging and cancelled clicks must never select or submit.
- [x] Clear selection on invalidation, refresh, handoff, viewer replacement and teardown. Show only current, source-backed inspection details. Preserve the public roster and finite-choice interfaces.

### Verification

#### Prepared workstation copy

No build is needed here. The verified copy from `855b2ba72c01ebd6066decc2bc4779065c5a740b` has 50 files (976,740,017 bytes). Its executable SHA-256 is `ae863bb3d5988f54c9b5e6479db5d651ef53a07ce8c5ec940e326f33c14498a9`. Use the following Managed command from a fresh PowerShell 7 shell. The Attach recipe in the guide uses the same executable via the saved path.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion '49.3.0' -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3c\855b2ba\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

The coordinator performs these Windows checks against the frozen P3c source and exact Core above. Both required graphical criteria passed. Use the [preparation, build, copy, launch and test instructions](../development/p3c-manual-testing.md). Launch one standalone window at a time for at most ten minutes. Record the tester, UTC, commits, executable hash, actual observations, ownership and private evidence paths. Keep session IDs, credentials and seeds private.

- [x] Build Windows Editor and Development Game. Run focused native geometry, disclosure, invalidation, gesture and no-request checks, packaged resources and both real Core workflows. Obtain independent code and requirements reviews.
- [x] **P3C-V1 — Undeployed setup.** Run the Managed command. Create, inspect the unplaced summary, click an objective and empty ground, zoom and use the panel. Verify no selection or acceptance. Refresh, hand off through an empty curtain, check B’s current state and close. Confirm owned shutdown.
- [x] **P3C-V2 — Placed models.** Start the guide’s dedicated local server, prepare a disposable position and run Attach. Open the prepared ID. Inspect two different placed tokens, verifying the highlighted token, supplied details, coordinates and unchanged revision and accepted count. Check zoom, panel isolation, drag rejection, empty-click clearing and repicking after a camera change. Refresh and hand off with a selection, checking clearing and viewer privacy. Confirm no gameplay mutation, normal exit and separate server survival before its owner stops it.

**Native and independent checks passed.** [Results and first attempts](evidence/2026-12-17-p3c-native.json) cover 139 offline checks, 32 native unit tests, three camera tests, four packaged resources and three real Core workflows per mode. Both reviewers identified that the initial implementation hid tokens after a successful read with a retained rejection. Repaired source `855b2ba` uses typed projection availability. The recovery regression and fresh code and requirements reviews passed. Two separate server starts following Managed testing failed before launching an Attach client when Windows could not supply the process executable path. A fresh PowerShell Attach run passed and its host stopped normally. Keep the intermittent process identity issue separate from model inspection.

**Graphical verification passed.** The coordinator ran two sequential standalone Windows games at checkpoint `1c47f6860501d61c871874366574c326b09c5ff3` on 2026-12-17 UTC. [Screen observations, process receipts and private capture locations](evidence/2026-12-17-p3c-visible.json) cover both cases.

- **P3C-V1** showed 14 unplaced models and no tokens. Objective and empty-board clicks selected nothing. Panel scrolling and F preserved the zoomed view. Refresh retained zero accepted actions. Handoff cleared the screen and B saw a clean view. Managed stopped normally.
- **P3C-V2** showed five placed and nine unplaced models. All five tokens reported the expected owner, ID and coordinates. Only one turned green. Dragging and panel input preserved the selection. Zoom, repicking and F framing worked. Empty clicks, refresh and handoff cleared the inspection. B started with no selection. Both players’ revisions and projection hashes matched their pre-inspection values after the game closed. The attached server stayed healthy until its owner stopped it.

**P3c is complete within this scope. No owner retest or style decision is required.** Deployment was performed by a test helper. Player-directed placement, movement and the broader P3 checklist remain open.

## P3b — Adopt Core 49.3.0 for the existing preview

[PR #10](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/10) merged at head `941b5f74787ac60296da03af5b7111836e70b49c` as `674e9e11b7a9448ba73070e6425615e98af5ba75` on 2026-12-17 at 02:19:24 UTC. GitHub reported a clean merge with no checks configured. Branch `codex/p3b-core-49` starts there for [PR #11](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/11).

This increment moves the existing Windows preview from 46.0.0 to upstream main `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` (49.3.0). Stop after verifying creation, a finite choice, refresh, the public roster, handoff, failed authentication and reopening. New decision editors, battlefield picking, save conversion, redesigned screens and Linux acceptance stay separate. Preserve previous installations and exact-core sessions.

### Implementation

- [x] Verify the installed runtime against the selected manifest, 3,480 resources and exact source. Default both launchers, preparation and package tests to 49.3.0. Keep explicit 46.0.0 and 44.x profiles for their matching clients.
- [x] Stage the exact authenticated v6 creation example with numerical identity and a fresh private random seed. Enforce v47 metadata and outcome schemas, exact external contract and build for creation, reads and receipts. Preserve historical proof behavior, viewer aliases, privacy and unknown-command safeguards.
- [x] Record contract drift, new milestone obligations and reproducible commands. Keep the [intentionally fixed example build](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/README.md#L101-L104) as a negative test. Use the runtime manifest for live acceptance.

### Verification

For the verified local copy from `caef2931a7bfebb47dd52fef8f932a8c4d8fd3fb`, run this command in a fresh PowerShell 7 shell. No build is needed on this workstation. The complete copy contains 50 files (976,482,993 bytes), and the executable SHA256 is `999158e1bcdb91b0999cb149b9c4fb854005a4d39d670cfebd11026291a6ef50`.

```powershell
& 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal\scripts\Start-Client.ps1' -CoreMode Managed -CoreVersion '49.3.0' -Port 19158 -ClientExecutable 'C:\SWDev\warhammer\.local\manual-client\p3b\caef293\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
```

Required for this PR on Windows x64. The coordinator performs the following checks. The [complete guide](../development/p3b-manual-testing.md) provides preparation, compilation, copying, exact launch commands and ordered observations for both cases. Record the tested source, executable hash, installed Core identity, tester, UTC times and private logs or captures. Exclude real IDs, seeds and credentials from published evidence.

- [x] Verify profile isolation and launcher regressions, Windows Editor and packaged Game build, unit and resource suites, and real Managed and Attach workflows. Cover stale builds, wrong schema families, private RNG replacement and numerical policy. Record errors and cleanup.
- [x] Obtain separate independent code and requirements reviews for the frozen candidate and verify the docs and PR instructions.
- [x] **P3B-V1 — Managed creation and handoff.** After the preceding source and native checks, run the guide’s Managed command with one packaged window for up to ten minutes. Create as A, inspect the roster, zoom and focus the panel, then scroll and press F. Check that the board stays still. Submit a setup choice and refresh. Hand off through an empty privacy screen, confirm B’s permitted roster and choices, choose and refresh, then hand back. Close normally and verify owned Core shutdown.
- [x] **P3B-V2 — Attach and recover.** Use the guide’s two terminals and a separately owned host. Create, choose and privately copy the ID. Hand off with invalid B credentials and verify the actual HTTP 401 and absence of A’s data. Close and confirm host health. In a fresh ordinary client paste and open that ID, verify A’s result and local count zero, then hand off to B. Close and check health before the host owner stops it. Allow ten minutes per window, one at a time.

**Native and source checks passed.** [Results and review limits](evidence/2026-12-17-p3b-native.json) bind runtime source `caef2931a7bfebb47dd52fef8f932a8c4d8fd3fb` to the installed 49.3.0 build. The 129.884-second Editor and Game package build, 28 unit tests, four packaged resource checks and three real workflows in each mode passed. Managed stopped normally. Attach remained healthy until the separate owner stopped it. The six PowerShell suites passed 114 checks and Python passed 25 after correcting two Windows test path comparisons. Independent code and requirements reviewers passed the bounded source. The Windows launcher test now exercises explicit 46.0.0 forwarding, and the guide includes the separate Attach test command. Always point Attach at a verified host. Catalog health alone cannot establish server identity before a create request.

**Both graphical checks passed on Windows x64.** The coordinator ran the standalone Game three times at checkpoint `ae95813573d1ed7e7dd012e45f2d74ce6f4cd0cc` on 2026-12-17 UTC. [Visible results and private evidence locations](evidence/2026-12-17-p3b-visible.json) cover 35 captures and all three supervisor reports.

- **P3B-V1** preserved board framing through panel input, displayed both players’ permitted roster data and restored A’s fixed choice after B chose Tactical. Each handoff cleared the outgoing view. Resize, Maximize and Restore kept the board and controls usable. Closing the client stopped its owned server.
- **P3B-V2** showed HTTP 401 `authentication_required` on the privacy screen. A fresh client reopened the same session with A’s choice intact and zero local acceptances. B then connected successfully with the correct disclosure. The server stayed healthy after both exits and its owner stopped it normally.

P3b verification is complete. No owner retest or style decision is required. Native Linux, clean-machine execution and physical held-button switching and teardown remain unverified.

### Contract changes and follow-up work

The [upstream migrations](https://github.com/SobolGaming/Warhammer_40k_AI/tree/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/migrations) span three major versions and 176 commits since the last pin. The [adapter contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md) and [family catalogue](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/examples/decisions/family-coverage.json) govern the following work.

- **47** added explicit numerical identity to creation and state. Authenticated creation uses v6, while direct creation uses v5. Metadata, command result and outcome use v47 even on 49.3.0. Projection v10, GameView v14, request v6, command envelope v3 and error v2 remain in use. No new service route is required. Invalidate old geometry hashes because they bind numerical identity. Use only viewer-issued aliases for line-of-sight and timing windows. Private reroll details, resume tokens and Primary markers must stay out of player views.
- **48** activated whole-path movement budgeting. P3/P4 retain original binary poses, waypoints and facings. [Core rounds the complete path once](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/DISTANCE_PRECISION.md) to 0.001 inch with half ticks rounded up. Do not snap points, round segments or apply this rule to contact, range or terrain.
- **49 through 49.3** changed Primary scoring lifecycle and expanded the decision catalogue. Family rows rose from 90 to 96, interaction examples from 100 to 106 and parameterized payload kinds from 24 to 26. HTTP remains at 16 paths and 22 component schemas. Of 96 rows, 80 are finite, 15 parameterized and one non-submittable. Only four have live-scenario examples. All six additions have envelope examples only.

These follow-ups are outside P3b. The P3c checklist above owns the first of them.

- [x] **P3c — Inspect battlefield entities.** The first read-only circular-token workflow and explicit unplaced counts passed on Windows as recorded above. Broader P3 work stays open.
- [ ] **P4a — Movement budgets and ingress.** Preserve the original witness and any `ingress_placement_kind` through intermediate stratagem decisions. Exercise a multi-segment boundary case against Core and show its returned budget separately from raw measurements.
- [ ] **P5a — New decision controls.** Present offered `select_battle_shock_rule_option`, `select_shooting_completion_option`, `select_model_destroyed_rule_option` and `select_reactive_transport_disembark` with exact viewer identities. For `submit_dice_reroll_components` send `dice_reroll_components` with sorted unique eligible indices (empty declines). For `submit_faction_rule_battle_round_quantity` use the descriptor variant `battle_round_quantity` but send the full `submit_faction_rule_battle_round_quantity` submission kind and an integer from the offered domain. Verify decline, bounds, stale requests, denial and recovery through actual public sessions. Quantity now has a family. Roster construction still lacks one.
- [ ] **P5b / P8 — Primary scoring and recovery.** Consume visible structured progress and events. Distinguish `action_deferred` with pending action IDs from `battle_end_deferred` awaiting scoring without IDs. Neither means a score or a new decision. Test replay v39-primary-boundaries and persistence v40-contract49 on their matching executor. Preserve original saves, journals and authority profiles.
- [ ] **P10 — Content coverage.** Reconcile updated faction and support profiles with player-redacted views and representative games. Verify each newly exposed choice and automatic result separately before marking faction coverage complete.

## Completed bounded increment: P3a read-only public roster summary

Branch `codex/p3a-public-roster`, based on PR #9 merge `11280a1130bca250a0d8938066e4e12df94b1cea` (2026-11-16T23:02:46Z), exact head `a7d6b705ff7a9d6585007d641635a175ec52093a`. PR #9 merged through normal MERGEABLE/CLEAN gates at its expected head; no remote CI checks were reported. Existing P2c results retain their identities.

Finite deliverable: show the **existing typed, viewer-scoped public army-roster subset** in a readable, read-only section of the live panel. Keep exact Core `fc52e9166ff6380b606269ce362f4f1cbc6a2835` /46.0.0 and its prepared runtime. Display supplied army/player/faction/detachment/unit-selection identities, optional Warlord and Enhancement physical-bearer references, and disclosed attachment/starting-cargo declarations. Identify the current viewer's army without inferring private membership. These are original roster selections, not current formations, remaining strength, positions or gameplay legality. IDs remain IDs; no fabricated friendly names, catalog joins, points totals or private configuration.

No roster editing, battlefield picking/highlighting, physical-instance joins, new decision editor, new HTTP route, rule calculation, Core upgrade, styling redesign or Linux acceptance belongs in this PR. The panel uses existing scrolling and camera/UI ownership. A later first-class interface can replace this preview presentation; owner involvement is for visual style preference, not routine functional pass/fail testing.

Initial candidate7c5e556 passed the48.219-second Windows Editor/Game package,28 Unit,4 resources and3 real Managed workflows. The first separate Attach host startup failed before any client at `Get-OwnedIdentity` (`MainModule.FileName` unavailable); raw host logs/shutdown marker remain private. A separate retry passed all3 Attach workflows, authenticated health and normal separate-owner stop. Both CLI SOURCE roles were infrastructure-BLOCKED before file reads; their reports remain preserved. A fresh CODE fallback passed7c SOURCE within its documented behavioral read-only limits. Source inspection then added explicit panel focus for read-only background/roster clicks; the changed candidate needs its own affected build/review/input checks before visible acceptance. No failed attempt is relabelled PASS.

**Current native result:** source `ae423d02a723bae1f408e83420bafed3d4048cae` passed a33.302-second Windows Editor/Game build/cook/package,28 Unit,4 resources and3 real workflows per Managed/Attach mode:38 native executions/35 distinct names. Complete copy50 files/976,478,897 bytes; executable `87d62f0920b4daf2c7b42b3eeb5fa3e4a09135f70a150ae39058de501c7ff441`. Managed stopped normally and Attach remained authenticated/healthy until its separate owner stopped normally. The second initial Attach startup also hit the existing `MainModule.FileName` identity failure before any client; its separate retry passed. [Exact native results and preserved failures](evidence/2026-11-16-p3a-native.json). SOURCE and rendered acceptance remain separate. The [manual guide](../development/p3a-manual-testing.md#prepared-workstation-command) gives the actual verified absolute launch command.

**Current SOURCE result:** fresh distinct CODE and REQ roles passed runtimeae423d0; the requested normative documentation addendum passed after an explicit Unit command was added and mirrored in PR #10. Both roles verified18 inputs/372,891 bytes. Their fallback read-only restrictions were behavioral in a workspace-write/auto_review host, following preserved CLI reader blocks; [actual controls/reports](evidence/2026-11-16-p3a-source-reviews.json). The first documentation addendum remains BLOCKED history. The exact new manual Unit block then actually passed all28 tests under an owned180-second runner (15.363 seconds, normal exit); this is additional executed reproduction, not a source-review claim. Their subsequent actual rendered results are recorded below.

Original implementation criteria (freeze before code):

- [x] Add a pure read-only presentation builder over the existing roster DTO; no Core/HTTP/catalog access. Preserve all issued IDs and one-based bearer indices. Distinguish unavailable inventory, available-empty inventory, absent Warlord, undisclosed declarations and disclosed-empty declarations.
- [x] Add the live public-roster section after the current action controls, with wrapped labels, explicit selection/history limits and normal panel scrolling. Rebuild or clear it on every session change, including invalidation without a new projection version, handoff, failed read and detach. No outgoing private data survives the curtain.
- [x] Keep the existing actual Core create/choice/refresh, reopen, handoff, UNKNOWN reconciliation and HTTP diagnostics unchanged. Roster presentation and scrolling send no mutation or extra read; no selections or actions are added to roster text.
- [x] Update README, architecture, this canonical plan and complete fresh-shell [P3a reproduction instructions](../development/p3a-manual-testing.md); mirror the identified manual criteria/actions in the new PR body. Keep the existing prepared P2c package intact.

Required verification (implementation alone is not acceptance):

- [x] Focused native tests establish exact identifiers/bearers, all disclosure/empty states, current-viewer labeling and clearing on busy/handoff/error/detach; retain atomic parser and zero-request handoff/reopen controls. Real integration checks confirm current46 roster presentation before/after choices and viewer changes without extra requests.
- [x] Build affected Windows Editor/Game package, verify complete outside-checkout copy and runtime resources, run Unit/resources and real Managed/Attach workflows. Record exact source/package/Core, actual counts/results, errors and owned/attached cleanup. Preserve failed attempts.
- [x] Fresh independent CODE and different REQ SOURCE roles pass the frozen affected source/direct interfaces. Record actual reviewer controls/limits separately from runtime results.
- [x] **P3A-V1 — Rendered roster, scrolling and normal handoff (Windows x64, coordinator using supported computer use; blocks this PR).** After build/native/SOURCE pass, use the guide's complete Managed command for one owned window up to ten minutes. Create, inspect the current-viewer and other public roster labels/IDs and disclosure notices, scroll through the complete section and back to the action controls. Zoom the board first; panel wheel/F must not move the board. Submit one offered setup choice and Refresh; confirm roster/result stay source-backed. Hand off, verify all outgoing roster text absent before Ready, enter the other player and inspect only their permitted disclosure, then hand back. Check readable wrapping at the initial size and normal Maximize/Restore if supported. Close normally and verify owned Core stops. Record tester/UTC, source/executable hash/Core, actual observations and private captures/logs.
- [x] **P3A-V2 — Rendered failed handoff and reopen (same capability/prerequisites; blocks this PR).** Follow the complete two-terminal Attach instructions. In an invalid-player-b diagnostic client create/choose/copy ID privately, hand off/Ready and observe actual HTTP401 with no outgoing roster. Close and verify separate host survives. Fresh ordinary client pastes/opens that same session, displays player-a's public roster with fresh local count0 and successfully hands to player-b; no automatic create or gameplay action is allowed during reads/handoff. Close normally; authenticated host health checks must pass before its owner stops it. Native instrumentation proves request counts; pixels alone do not.

**Actual rendered result:** [P3A-V1/V2 observations, identities and private-evidence hashes](evidence/2026-11-16-p3a-visible.json) passed on2026-11-16 through supported Sky computer use, launch checkpointfb06a43 / unchanged runtimeae423d0 / executable87d62f09 / exact fc52 Core46. Three sequential normal Game launches lasted132.249,71.100 and69.052 seconds. Actual overflow scrolling exposed the complete roster; own/current-viewer versus other public labels and disclosed-empty versus undisclosed formations followed each viewer. Read-only roster click took focus from the zoomed board; F/panel wheel did not change its framing. Busy choice/Refresh snapshots removed roster rows and validated snapshots restored them. Managed A fixed9→11, B Tactical9→13, handback A14/local0 passed both empty curtains. Native Maximize/Restore captures3840×2088 and2882×1668 retained wrapped text and board framing. Attach showed actual HTTP401 `authentication_required` / “A valid bearer credential is required.” with no outgoing roster; a fresh ordinary client actually pasted/opened the same A11/local0 session and handed to B9/local0 with current permitted disclosure. No own A choice remained on reopen, so its known result was retained. All clients/launchers exited0; binary/Config/environment stayed unchanged, Managed stopped normally, Attach survived until its separate owner stopped normally, and no game window remains.41 private captures/logs/receipts remain untracked. A private-supervisor missing-port invocation failed before any client and is preserved separately; its unavailable before-snapshot is not a Config-mutation claim. A redundant sandboxed final health request failed socket access; an authorized retry confirmed health before owner stop.

**P3a is complete within this finite Windows roster-summary boundary. PR #10 merged at its verified head on 2026-12-17 UTC.** Functional verification was performed by the coordinator. No owner-only retest or styling decision is required for this preview. Full P3, physical joins/picking, gameplay editors and first-class interface styling remain later bounded work; deferred HV criteria stay unchecked.

The coordinator performs all available functional, automated and graphical checks under standing authorization. Do not ask the owner to repeat functional checks that the agent can perform. Record tool/host limitations honestly; native Linux and clean-host/physical-input criteria remain deferred unchecked HV work, not transferred PASS. No owner-only visual-style decision is introduced by this bounded use of the existing preview style. If a later first-class interface introduces such a choice, document it separately from functional acceptance.

## Completed bounded increment: P2c Core 46 boundary adoption

Branch: `codex/p2c-core-reference-adoption`, from PR #8 merge `6e76f4a44ab84eca8ae343db27631f3ccbc55d6c` (2026-11-16T22:04:23Z), exact head `f2b1f9706a29247f38a8a589fc88afc23dc5ac9a`. The owner reported the manual tests passed and authorized that merge. GitHub reported MERGEABLE/CLEAN; the normal merge used the exact expected head, without bypass. Existing P2b evidence retains its original identities and limits.

**New reference target:** Core `main` at **`fc52e9166ff6380b606269ce362f4f1cbc6a2835` / Contract 46.0.0**, committed 2026-11-16T21:18:27Z and fetched without changing the sibling checkout. Its verified runtime-tree build hash is `ae914a56833e43a3bbf086730b354c7a18673ccc15ca93e4b474347b95380f19`, with3256 resources. The checked criteria and exact evidence below establish adoption only for P2c's finite workflow. Keep the existing44.5 and44.3 installations, packages and exact-core sessions separate. The Arcade parity reference remains `../Warhammer_40k_UI_arcade`; the rules authority remains `../Warhammer_40k_AI`, whose checked-out HEAD is still5f509/44.3.33, not the new target.

Finite deliverable: adapt the **existing** native Windows development create/start → one offered setup choice → refresh, known-ID reopen and local two-player handoff to this exact46 target. Do not add roster UI or new gameplay editors in this PR. Core46 changes viewer aliases, visible-event revision counters and private RNG configuration; a version-string bump alone is incompatible. Use matching public contracts/producers and record material changes before claiming adoption. Linux execution remains UNTESTED; the optional Linux authority/numerical-policy backend is not acceptance of native Linux or a replacement for the existing default development server.

The [source-backed46 delta](research/2026-11-16-core-46-reference.md) binds exact matching contracts/producers. Material roadmap changes:90 known family rows (one new finite `select_move_completion_effect`),100 conformance cases, unchanged13 interaction kinds/16 HTTP paths, and a new diagnostic union. P2 must preserve viewer aliases/revisions and supplied error diagnostics before later editors. P4 must handle newly advertised move-completion choices through the same public decision route. P3/P4 preserve unrounded `battlefield-coordinate-v1` data: the milli-inch foundation is inactive and authorizes no client snapping or new tolerance. P5/P10 must present source-current mission cap scope (`player_turn` versus `battle_round`), geometry evidence and catalog/faction changes through Core outputs; an old field name is not a client rules implementation. P7/P8 must account for opaque viewer cursors, private RNG/persistence/replay authority and optional registered Linux execution profiles; do not silently migrate saves or claim production/Linux equivalence. General family coverage and these later workflows remain unchecked.

**Preparation result:** a separate exact46 installed runtime verified the expected build and3256 resources on2026-11-16; reference HEAD/status stayed unchanged. Private receipt: `.local/development/core-prepare/20261116T221203Z-fc20e2bad8e34cf2a969386b2f12a38d/result.json`. The earlier alias-path refusal and sandbox clone failure remain failures; the successful run used the physical Python3.14.5 directory and normal authorized execution. No client/native/rendered acceptance follows from installation.

The first Windows package build at `e9a495eb852d97f9fcaf77eac5cce142d438f220` failed because the random-result enum needs the explicit installed `PlatformCryptoTypes.h` definition, rather than its forward declaration. Retained private output: `.local/packages/20261116T221542Z-c76b0651/package-result.json` and UBT logs. The include repair and exact-byte attribute for the new committed reference fixtures are separate source changes; affected build, native tests and fresh independent reviews must pass before rendered acceptance. The direct Python HTTP smoke verified46 schemas, null activity and actual player counters9→11 and9→13; it is not Unreal integration or visible acceptance.

The repaired310fabe build compiled the affected code and linked Game, but failed Editor linking: the response file contained only `PlatformCrypto.lib`, while `CreateRandomBytes` is exported by `PlatformCryptoContext`. Retain `.local/packages/20261116T221818Z-fcd3f7cd/package-result.json`. The module now declares that direct private dependency; successful Game linking alone did not satisfy the affected Editor/Game package gate. Fresh build/reviews follow the new candidate.

Candidate `3cea474ed6db06f1bd92a6799fb44519cc8b4797` passed the23.216-second Windows Editor/Game package build,22 Unit and4 packaged resource tests. Its first real Managed run failed all three workflows at the initial player projection: an old nested v5 decision-request gate rejected Core46's v6 request. Retain `.local/testpackage/20261116T222129Z-2e60c69377894b3cac60a6443f979cb6/result.json`; owned Core stopped normally, environment/Config were restored. Both fresh independent CODE and REQ SOURCE reviewers identified this P1 mismatch. The repair adopts v6 and adds `Core46.SelectedPublicExample`, parsing the **whole unchanged** selected46 GameView instead of relabeling only historical outer fields. Existing synthetic controls stay explicitly labelled. Affected build/native/integration and fresh reviews remain required for the repaired candidate; the earlier Unit/resource passes did not establish compatibility.

The first independent CLI SOURCE attempt was BLOCKED before reading files: its configured read-only sandbox could not start a local reader (`registered Core launch requires an installed app`). A parallel REQ wrapper also stopped before launch on a temporary exclusive prompt-file lock. Private packet `3cea474-20261116T222011Z-9fe70386` retains the CLI blocked report. Fresh distinct subagents with no inherited history reviewed the equivalent new frozen packet `3cea474-20261116T222206Z-2a80feb7`; their read-only/no-escalation/no-memory behavior is instruction-enforced within the workspace-write host, not an independently enforced read-only CLI sandbox. Actual report settings/limits must be published; do not turn the infrastructure block into a CLI PASS.

The first f37b703 rebuild failed compiling the new regression only: its `MakeShared` envelope is already a `TSharedRef`, so calling `ToSharedRef()` is invalid. Retain `.local/packages/20261116T222455Z-c67a7d9d/package-result.json`. The test now passes that reference directly to `Serialize`; production behavior is unchanged by this compile repair. At that checkpoint, native and source acceptance still required actual results for the repaired test; those later results are recorded below.

**Current non-visible result:** runtime source `7ee4a4fac6f3cb04aa1f255135000036f270d77b` passed the32.102-second Windows Editor/Game package build,23 Unit,4 resource and3 real workflows in each Managed/Attach mode:33 native executions/30 distinct names. The whole outside-checkout copy has50 files/976,189,105 bytes; its executable SHA256 is `133d18325ac773e960401645b09b5bb2eca15c3d3247e09d9bc6abffe9c283e8`. Managed stopped normally; Attach stayed healthy until its separate owner stopped normally. Config and environment were restored. [Native/launch provenance](evidence/2026-11-16-p2c-core-adoption.json) preserves actual limits and failures. Fresh distinct CODE and REQ roles passed finite SOURCE for7ee after refreshing their own originalf37 contexts for the two-line test repair; [actual review controls/results](evidence/2026-11-16-p2c-source-reviews.json) distinguish the instruction-enforced fallback from the blocked CLI. These non-visible results are separate from the subsequently observed P2C-V1/V2 below. The [manual guide](../development/p2c-manual-testing.md#prepared-workstation-command) supplies the actual prepared absolute command and complete fresh-shell reproduction.

Original implementation criteria (freeze before code changes):

- [x] Prepare a separate clean exact-source46 Python runtime, verify installed build/resources and launch selection, and preserve sibling HEAD/worktree and older runtimes. New source defaults select46 explicitly; old packages require their explicit older `-CoreVersion`. Installed identity verified as recorded above; launcher checks are separate from the real workflow tests.
- [x] Adapt strict create/metadata/projection/receipt identities to46 without weakening session/viewer/command/error checks or changing historical E01/E02 proof modes. Handle null player activity timestamps and preserve viewer-issued request/option/entity aliases unchanged.
- [x] Treat player revisions as returned visible-event counts: no local +1 rule and no comparison between administrator or different players' counters. Keep monotonic checks within one viewer, take the new viewer's metadata minimum at handoff, and preserve exact retained-command reconciliation/UNKNOWN protection.
- [x] Supply fresh private RNG configuration through the privileged create path using secure randomness, without deriving it from a public ID or publishing generated seeds. Stage only documented public example/template data. Preserve actual HTTP diagnostics, viewer clearing and Core-only rules authority.
- [x] Update README, architecture, launch/preparation instructions and this canonical plan for the selected target, material API/rule/exposure changes and explicit remaining gaps. Keep scope finite; public roster presentation, further decision families, production hosting, remote/spectator UI and persistence are later slices.

Required verification (implementation is distinct from acceptance):

- [x] Focused native tests cover46 identity/alias round trips, null activity, multi-event and unchanged visible revisions, rejection of regressions within a viewer, independent handoff counters, retained command identity and seed handling. Preserve wrong-viewer/privacy/UNKNOWN/create/reopen controls.
- [x] Build the affected Windows Development Game package; verify the full outside-checkout copy and runtime data; run existing real create/choice/refresh, reopen and two-player handoff workflows in Managed and Attach against exact46. Record actual returned per-viewer counters and original offered IDs privately, command/request counts, explicit errors and owned/attached cleanup. Old44.5 compatibility is an explicit retained profile, not a claim the new client supports old wire schemas.
- [x] Fresh independent CODE and separate requirements SOURCE reviews pass the frozen changed source/direct contracts. Publish actual settings, candidate, results and limitations; preserve failed attempts.
- [x] **P2C-V1 — Current46 packaged two-player workflow (Windows x64; human or supported computer use; blocks this PR's workflow acceptance).** After passing affected build/native/SOURCE checks, use the complete compilation/preparation/copy instructions in [the P2c manual guide](../development/p2c-manual-testing.md). Launch one owned window for at most ten minutes with the Managed command there. Create as player-a, choose one offered mission, Refresh, Hand off and inspect an empty privacy display before Ready. Enter player-b, make their offered choice, hand back and verify only the current viewer's permitted data. Record returned counters without expecting the same counter across players or +1 per choice. Check board framing, UI-focused typing/wheel/F, readable status and normal close/owned Core stop. Record tester/UTC, exact source/package/Core identities and private screenshots/logs; never publish real session IDs or seeds.
- [x] **P2C-V2 — Current46 reopen, failure and Attach ownership (same capability/prerequisites; blocks this PR's workflow acceptance).** Use the two-terminal Attach commands in that guide. Create, copy the session ID privately and close; confirm the separate Core survives. In a fresh client open that ID, confirm current player projection/local action count0 and make one offered choice if available. A separate invalid-player-b diagnostic must show the actual HTTP401 while the handoff screen stays empty; restore the client credential and reopen normally. Verify no automatic creation/retry and normal client close leaves Core healthy before its owner stops it. Transport/native tests establish zero mutation during reads/handoff; pixels alone do not. Record the same exact identities/evidence as V1.

**Actual visible result:** [sanitized observations, identities and private-evidence hashes](evidence/2026-11-16-p2c-visible.json). On2026-11-16 the coordinator used supported Sky computer use on native Windows x64 at launch checkpoint18718eb, unchanged runtime7ee4a4f/executable133d1832, exact46 Core. Three sequential ordinary launches lasted153.242,74.069 and69.089 seconds. Managed player-a committed a fixed choice9→11; Refresh retained its own mission and hidden opposing decision. Wheel zoom worked; field-focusedF/panelwheel kept zoom unchanged and Frame board restored fit. The privacy screen cleared the outgoing display before Ready; player-b opened its independent9/local0 without player-a's mission, committed Tactical13 and refreshed. Handback cleared again, then player-a showed its own mission at14/local0. The invalid-B Attach client displayed actual HTTP401 `authentication_required` / “A valid bearer credential is required.” with the outgoing view still absent. A fresh ordinary client pasted the actual copied ID, reopened the same player-a11/local0 session and handed to player-b9 successfully. Player-a had no current own offered choice on reopening, so its known fixed result was retained. All clients/launchers exited0 normally; Config/binary/environment stayed unchanged, Managed stopped its host, and both Attach clients left Core healthy until the separate owner stopped it normally.22 private captures and raw logs/receipts remain private; no game window remains. Native controls supply zero-mutation/request-count and unsafe-state proofs. No physical-input/OS-switch, resizing, clean-host/Linux or complete-gameplay claim is added.

**P2c implementation, non-visible/SOURCE checks and required visible verification are complete within this finite boundary; PR #9 merged as `11280a1130bca250a0d8938066e4e12df94b1cea`.** Its scope stopped here. A later separate bounded milestone may add the read-only public roster summary; do not extend this adoption PR into that UI, specialized editors or further Core upgrades.

P2C-V1/V2 may be performed by the agent under standing visible-test authorization. They are not new permission gates. Broader physical-input/OS-switch/clean-host/Linux HV criteria remain deferred and unchecked. The owner subsequently authorized PR #9 merging and the next separate bounded P3a milestone.

## Completed bounded increment: P2b local two-player handoff

Branch: `codex/p2b-local-player-handoff`, [PR #8](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/8), from verified PR #7 merge `f490bf05a99f0621e59e4cba16a429d22aa6c825` (2026-10-24T20:19:59Z), exact head `8e1246725577b7d68c9685e832dd87f227aadb8e`. This PR is limited to the two existing development principals on one selected Core session. Core remains exact `4f9bef0df2fb974d1285232a1009b8781926361d` /44.5.0; no runtime upgrade or sibling edit is included.

Finite deliverable: let player-a select an offered secondary mission, explicitly hide the current viewer's display for handoff, then let player-b click Ready to read their own projection and make their offered choice. Support handing back through the same privacy-cleared path. Handoff itself sends no mutation or lifecycle request. Only the selected player's credential authenticates metadata/projection/commands, and every returned viewer must match the fixed expected player. This is local development convenience on a trusted workstation; the privacy screen is not account authentication or protection against a person who can inspect the process.

Scope excludes session listing/new-principal joining, remote/spectator UI, arbitrary viewer/role entry, general decision editors, complete setup/battle progression, persistence and recovery of an uncertain command after restart. Existing creation/reopen remains player-a by default. Preserve earlier evidence and the old44.3 preview; full P2 and deferred HV-01–HV-06 stay open.

Implementation:

- [x] Verify PR #7/main and start a separate bounded branch; preserve its completed evidence and record the actual merge.
- [x] Bind protocol/session reads, outcomes, decision actor and own-mission display to explicit supported player-a/player-b identities; reject wrong viewer/scope atomically without administrator fallback.
- [x] Add two-phase handoff: Begin clears old viewer state, credentials, board actors, rosters, decisions/options, mission/outcome/error text and camera capture; Ready reads only the target player's metadata/projection. Block busy/UNKNOWN/pending-command switching and stale callbacks; keep failed target reads private and retryable.
- [x] Supply separate player-b development credentials through existing native launch routes with override validation, redaction and environment restoration; retain current Managed/Attach ownership and Linux seams.
- [x] Add clear Hand off/Ready controls and target/viewer/local-count labels; update README, architecture and the PR body with the actual workflow, limits and manual instructions.

Verification:

- [x] Run focused protocol/state/launcher regressions for wrong viewer/credential, malformed identity, all unsafe handoff states, empty privacy state, stale callbacks and failed-read retry. Observe zero HTTP at Begin, exactly player metadata/projection GETs at Ready, and no create/start/admin/mutation during handoff.
- [x] Build the affected Windows Development package, check Unit/resources and real Core a-choice → hide → b-read/choice → hide → a-read in Managed and Attach modes. Record exact source/package/Core, original IDs/revisions, per-viewer privacy and normal owned/attached cleanup. Existing create/reopen checks remain regressions.
- [x] Obtain fresh independent CODE and separate requirements SOURCE reviews of the frozen candidate, publish actual results/limits, and commit/push/verify every coherent checkpoint. Full finite CODE/REQ passed at runtime source a6dbb1c; fresh distinct CODE/REQ passed the narrow launcher/documentation delta at71a6389 (selected blobs unchanged froma1d9013). SOURCE/native results do not satisfy the visible criteria below.

**Actual non-visible results:** [native/launcher provenance](evidence/2026-10-24-p2b-native.json), [independent SOURCE records](evidence/2026-10-24-p2b-source-reviews.json). Runtime source `a6dbb1ca4ca34be2aaeef767286a9738145a439a` passed the35.506-second Windows Development Game package build,19 Unit,4 resource and three real Core workflows in each mode:29 executions/26 distinct names across four native launches. Attach remained HTTP200 after client exit and its separate owner stopped it normally; Managed stopped normally. CODE and separate REQ passed their finite source scope. The original18/19 Unit failure and CODE request for changes remain preserved; the synthetic receipt fixture was repaired without weakening production validation. A later launcher-only absolute-anchor fix and architecture wording correction at `a1d9013b62336997b838c21c3e4860e20cd9cb7e` passed12 credential controls. Fresh CODE and separate REQ DELTA SOURCE reviews both passed at document checkpoint `71a6389467b6a33a9d3f1083cdf7fcb308330151`, covering only the three changed launcher/documentation files and narrow direct interfaces; their selected blobs remain identical to a1d9013. No C++ or Config changed after a6dbb1c. Required P2B-V1/V2 visible results are recorded separately below.

**Upstream observation, not adoption:** at `2026-10-24T23:57:15.4684816Z`, [Core PR #591](https://github.com/SobolGaming/Warhammer_40k_AI/pull/591) remained OPEN and its head was `c86a37fa95dff95347cf3f7a9c6b14178fd8acde`. P2b retains exact selected Core `4f9bef0df2fb974d1285232a1009b8781926361d` /44.5.0. The [source evidence](evidence/2026-10-24-p2b-source-reviews.json) binds this dated observation and the independent review scopes; a newer upstream head requires a separate adoption review. This does not upgrade the runtime or relabel prior evidence.

### Manual-test setup correction, 2026-11-16

The owner reported a missing source-relative executable and an unset `$taskExe`. The [complete manual-testing guide](../development/manual-testing.md) now defines every path and shell variable, supplies the actual prepared workstation command, includes the full compilation/whole-folder-copy recipe and explains Core preparation and both Attach terminals. This is a documentation/environment follow-up within P2b, with no runtime source changes. The preserved package (50 files / 975,978,105 bytes) was verified and copied to `C:\SWDev\warhammer\.local\manual-client\p2b\Windows`. Four resource and three real-Core checks passed on that copy; its owned test Core stopped normally. [Preparation and exact results](evidence/2026-11-16-p2b-manual-setup.json) record the current scope. Compilation was not rerun because runtime inputs still match the tested package; no new visible or owner-run result is claimed. The checked October criteria below retain their original evidence.

### Required P2b manual verification

These criteria **block this PR's user-workflow acceptance** and passed for the recorded October candidate below. A human or supported computer use may repeat them under the standing visible-test authorization. Use the complete [manual-testing guide](../development/manual-testing.md) for the prepared workstation command, compilation/copy instructions and two-terminal Attach test. The nested executable path is inside a packaged Windows folder, not this repository; `$taskExe` must be assigned in each shell that uses it. Before launching, record the exact frozen source, complete outside-checkout executable SHA256 and selected4f9/44.5 Core build/resources. Prerequisites: passing affected build/native/SOURCE checks, native Windows x64 and a fresh disposable session. One owned game window at a time, at most ten minutes per launch; retain private screenshots/logs and no real session IDs/credentials in tracked evidence. This full block defines the prepared path:

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = 'C:\SWDev\warhammer\.local\manual-client\p2b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
& ./scripts/Start-Client.ps1 -CoreMode Managed -CoreVersion '44.5.0' -Port 19128 -ClientExecutable $taskExe
```

- [x] **P2B-V1 — Two-player workflow and privacy screen.** (1) In a normal Managed launch, Connect/create as player-a; submit one offered mission and Refresh. Record revision, viewer, own mission and hidden opposing decision privately. (2) Click Hand off; before Ready, confirm the old board, mission, offered controls, roster/receipt/error and session-ID field are cleared, the target is player-b, and nothing automatically reveals the next view. (3) Click Ready; confirm same session, unchanged revision, viewer player-b, fresh local count0, only their own offered decision and no player-a private mission. Submit one player-b option and Refresh; confirm Core's actual committed outcome/revision. (4) Hand back, inspect the empty screen again, click Ready as player-a, and confirm only player-a's permitted mission/projection, no player-b private details and local count0. (5) Close normally and confirm Managed stops only its owned host. Native transport checks supply no-mutation/request-count assertions; pixels alone are insufficient.
- [x] **P2B-V2 — Read failure, UI isolation and Attach cleanup.** (1) Launch with a separately owned selected Core in Attach mode, using the approved child-only invalid player-b credential diagnostic (never publish credential values). Create/choose as player-a, then Hand off and Ready. Expect the actual HTTP401/code/message and a still-empty privacy display, with old board/options/missions/receipts absent and no automatic new session. Close normally and confirm the attached host survives. (2) Relaunch with ordinary credentials against that same retained host, open the known ID as player-a and perform handoff/Ready to player-b successfully. Confirm panel clicks, scrolling and focused-field F stay with UI, readable target/viewer/status text and no camera action while the display is hidden. (3) Close normally; confirm the attached service remains healthy before its separate owner stops it. Busy/UNKNOWN/pending switch denial and stale callback rejection are independently required native controls; do not manufacture an uncertain live command solely for a screenshot.

For each checked result publish tester, UTC date, exact identities, ordered actions/actual observations, private evidence locations and limitations. Failed/blocked/not-run boxes remain unchecked. Physical RMB/MMB, actual OS switching/teardown, clean-host Windows and native Linux remain deferred HV criteria, not silently passed by this slice.

For P2B-V2, first start Core on port 19129 in terminal 1 using the complete [two-terminal instructions](../development/manual-testing.md#p2b-v2-failed-read-and-recovery-with-attach). In terminal 2 only, run this full block with a deliberately invalid, nonsecret player-b value. The existing Core process keeps its ordinary credentials. After closing that client, the `finally` restores the client shell and the next command opens the second Attach client with ordinary credentials against the same endpoint/session. Record/copy the session ID privately before handing off in the first client.

```powershell
Set-Location -LiteralPath 'C:\SWDev\warhammer\Warhammer_40k_UI_unreal'
$taskExe = 'C:\SWDev\warhammer\.local\manual-client\p2b\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
$taskSavedPlayerB = [Environment]::GetEnvironmentVariable('WH_CORE_PLAYER_B_TOKEN', 'Process')
try {
    $env:WH_CORE_PLAYER_B_TOKEN = 'diagnostic-invalid-player-b'
    & ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion '44.5.0' -Endpoint 'http://127.0.0.1:19129/' -ClientExecutable $taskExe
} finally {
    [Environment]::SetEnvironmentVariable('WH_CORE_PLAYER_B_TOKEN', $taskSavedPlayerB, 'Process')
}
& ./scripts/Start-Client.ps1 -CoreMode Attach -CoreVersion '44.5.0' -Endpoint 'http://127.0.0.1:19129/' -ClientExecutable $taskExe
```

**Actual visible result:** [observed workflow and preserved blocked history](evidence/2026-10-24-p2b-visible.md), [identities and private evidence hashes](evidence/2026-10-24-p2b-visible.json). On 2026-10-25 UTC the coordinator used supported Sky computer use on native Windows x64 at launch checkpoint `f8470c387e2b16abfdf89e8cc34f6615ead10bf3`, unchanged runtime source a6dbb1c/launcher delta a1d9013, executable SHA256 `95e6b03a53292e353458a554696e0351e71caab96c6804744bbff8fc3dd501b2` and exact selected4f9/44.5 Core. Three sequential launches passed within their ten-minute budgets. Managed player-a chose a fixed mission at revision2, the empty privacy screen held until Ready, player-b entered that same revision with local count0 and only their own choices, then committed Tactical at revision3. Handing back cleared the view again and restored only player-a's own mission with local count0. The invalid-B Attach client showed actual HTTP401 `authentication_required` / "A valid bearer credential is required." while the old view stayed absent. A fresh ordinary Attach client pasted the copied ID, reopened that same revision2 session and successfully handed to player-b. Field-focused F and panel wheel kept a zoomed board unchanged; hidden-screen click/wheel/F kept the curtain visible until Ready. Panel content fit the observed window, so no overflow-scroll layout claim is made. All clients/launchers exited0 normally, with Config/binary/environment value comparisons preserved. Managed stopped its owned Core; both Attach clients left the shared Core healthy before its separate owner stopped it normally. No test Game remained. Native checks supply transport counts and unsafe-state guards; screenshots alone do not establish internal HTTP or hidden camera state. The initial sandbox failure and locked-desktop attempt retain their original failed/blocked status.

**P2b implementation and verification are complete within this finite boundary; PR #8 merged normally as `6e76f4a44ab84eca8ae343db27631f3ccbc55d6c` on 2026-11-16T22:04:23Z, after the owner's manual-pass report.** No required P2b manual gate remains. Its manual commands select44.5 explicitly as the next client adopts46. Broader HV-01–HV-06, native Linux, clean-machine Windows, physical held-button/OS switching, new principals, remote/spectator workflows, durable recovery and general gameplay editors remain future work.

## Completed bounded increment: P2a reopen an existing active session

Branch: `codex/p2a-reopen-session`, [PR #7](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/7), from verified PR #6 merge `dbe186ff99a5369fd8e8dcf0b82ddd0b1f1bcfbd` (2026-10-24T19:57:28Z), exact head `c1b3035f38eccdbad7dd8659585793bf6bfaf0c0`. The owner authorized normal-gates merge and continuation when no manual P1c gate remained. The manual-verification checklist and durable AGENTS rule were committed before merging. GitHub reported MERGEABLE/CLEAN with no remote checks/formal reviews. P1c has no outstanding human-only gate within its finite scope.

Finite deliverable: reopen one known **active** session on the existing selected44.5 service as the existing authenticated **player-a**, through player metadata/projection GETs. Add an existing-session ID field/Open control and make the displayed session ID copyable. Opening must not create/start/reset a session or submit a gameplay command. Current session, busy and UNKNOWN/pending-command guards remain intact. Keep creation's strict administrator/revision0 parser separate from existing-session metadata validation.

This is a known-ID read/reattach feature, not session listing, a new join/principal authorization flow, local handoff, remote/spectator support or durable recovery. General decision editors/roster rendering remain later slices. The in-memory development host must stay alive: cross-client reopen uses **Attach** against a separately owned Core; closing Managed stops Core and loses its sessions. Reopening does not recover a lost uncertain-command envelope after client restart.

Implementation:

- [x] Merge PR #6 at its verified head and create a separate next-milestone branch.
- [x] Add exact selected-Core, requested-session, active lifecycle, player-a scope and nonnegative-revision metadata validation. Validate endpoint/session ID before credential access/HTTP; reject path/query/escape/whitespace and dot-segment IDs.
- [x] Add guarded player-only read/open state flow, clear derived state before a fresh read and require the resulting projection revision to meet the metadata minimum. Preserve unknown command reconciliation and reject in-process session replacement.
- [x] Add usable known-ID/Open controls, copyable current ID and a clearly local accepted-action count; update README/architecture with supported workflow and in-memory limits.

Verification:

- [x] Run focused protocol and request controls: wrong Core/schema/session/scope/lifecycle, malformed revision/ID, atomic failures, zero requests for invalid input and zero POST/start/gameplay mutation while opening; retain current busy/attached/UNKNOWN/stopped protections.
- [x] Build the affected Windows Development Game package, run Unit/resources and real Core create with object A → shut down A → open same ID in fresh object B within one native process → one offered choice → authoritative refresh. Check unchanged authoritative revision during opening, exact viewer/request, zero local accepted actions on entry and correct Managed/Attach cleanup. Repeat the retained create workflow as a regression. [Actual native results](evidence/2026-10-24-p2a-native.json):16 Unit,4 resources and2 real workflows in each mode passed (24 executions/22 names). The first failed build and overlapping startup failure remain failures. The separate-process GUI proof is recorded below.
- [x] Obtain fresh independent CODE and separate requirements SOURCE reviews, publish exact source/runtime results/limits, and commit/push checkpoints. Both fresh roles passed at20600a5 in their finite SOURCE scope; [review records](evidence/2026-10-24-p2a-source-reviews.json) preserve both candidates. Actual P2A-V1/V2 results are separate from those SOURCE reviews.

Manual/visible verification required for this PR (human **or** supported computer use under standing authorization; these two criteria were required for P2a user-workflow acceptance):

- [x] **P2A-V1 — Reopen through the actual controls.** Prerequisites: exact copied P2a package outside the checkout and separately owned selected44.5 Core on a dedicated loopback port; use `Start-Client.ps1 -CoreMode Attach -Endpoint <that loopback URL> -ClientExecutable $taskExe`. (1) In one client window, Connect/create and copy the displayed session ID; record its revision/offered setup decision privately, then close normally without stopping Core. (2) Launch a fresh client, paste that ID and press Open existing session. Confirm same session/revision/viewer, readable board/options and local accepted-action count0, with no new/start command. (3) Submit one offered mission option, Refresh, verify authoritative revision advance/known outcome, close normally and confirm the separately owned host survives before its owner stops it. Record source/package/Core/platform, tester/time and private captures/logs. Native transport instrumentation supplies the zero-mutation assertion; appearance alone is insufficient.
- [x] **P2A-V2 — Input isolation and real read failure.** With a fresh client and the same retained host, (1) focus the ID field, type/edit an invalid path-style ID and press Open; expect validation before any HTTP, no session/board/options, and field typing/F/wheel must stay with UI rather than camera navigation. (2) Enter a syntactically valid nonexistent ID; expect actual HTTP404/code/message, no invented board/options or automatic creation. (3) Correct the field to a known active ID and reopen successfully; confirm usable focus/scroll/layout and normal Attach cleanup. Keep real session IDs/credentials out of tracked evidence. Use at most one owned game window and a ten-minute launch budget.

**Actual visible result:** [P2a packaged workflow](evidence/2026-10-24-p2a-visible.md), [identities/private evidence hashes](evidence/2026-10-24-p2a-visible.json). On 2026-10-24 the coordinator used supported Sky computer use on native Windows x64 with source/package20600a5, executable SHA256 `14c955951ad7dcd0d833f994251c485e14a0275d0dce5de803f160a18a71a521` and exact4f9/44.5 Core. Three sequential ordinary Attach launches passed: actual ID copy/paste across processes restored revision1/player-a/local0; one offered mission committed at revision2/local1; explicit Refresh kept opposing choices hidden. A fresh client rejected a path-style ID, displayed actual HTTP404 `session_not_found`, then reopened the corrected ID at revision2/local0. Field-focused F and panel wheel preserved board zoom; Frame board restored framing. All clients/launchers exited0 normally, attached Core survived each and its separate owner stopped it normally. Fourteen private captures and raw logs/results are retained. No physical held-button, OS-switch/teardown, clean-machine or Linux claim is added.

**P2a implementation and verification are complete within this finite boundary; PR #7 merged normally as `f490bf05a99f0621e59e4cba16a429d22aa6c825` on 2026-10-24T20:19:59Z.** No manual P2a gate remains. Stop this PR's feature scope here; broader P2 and the later milestones remain open. The next separate slice should bring an actual second-player/local-handoff workflow forward only through the selected public Core API, with its own bounded criteria and viewer-isolation checks.

The deferred HV-01–HV-06 checks below retain their broader P1/P3/P8 scope and do not become owner-only blockers for P2a. Required physical-input and native-host capabilities remain explicit.

## Closed P1c Core 44.5 adoption

Branch: `codex/p1c-core-44-5-adoption`, [PR #6](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/6), from verified PR #5 merge `062863c1a13b6fb5597ec360b1e2f4510f5a0860` (2026-10-24T18:43:15Z). The owner authorized that normal-gates merge and a separate next-milestone PR. GitHub reported MERGEABLE/CLEAN before merging, with no remote checks/formal reviews; retained independent local reviews and actual bounded results remain scoped to P1b.

This PR adopts exact Core `4f9bef0df2fb974d1285232a1009b8781926361d`, contract44.5.0, from `codex/static-successor48` / [Core PR #591](https://github.com/SobolGaming/Warhammer_40k_AI/pull/591). A fresh fetch on 2026-10-24 confirmed this selection, upstream PR still OPEN/unmerged and main/reference checkout still clean at5f509. Runtime build ID ends `0443ce4bc405aad1737ec9a396948775010df933bd75144f6ab9ff54152118ba`, resource count3130. The [source-delta inventory](research/2026-10-24-latest-core-capabilities.md) supplies the adaptation inputs. This is an explicit development-source adoption, not a release/Core-merge claim.

Finite deliverable: separately prepared source/runtime, explicit identity and canonical-input adaptation, optional viewer-scoped public-roster DTO support, and the existing real create → finite setup choice → authoritative refresh workflow. Retain the exact44.3.33 preview/environment and historical evidence. General roster editing, session joining/hotseat, deployment/movement/attack editors, all89 family proofs, production hosting and Linux execution remain later slices. Coherency selection belongs to the P4 entity editor; do not invent a mutation route or local casualty rule.

Implementation:

- [x] Merge PR #5 at its verified head and start a separate branch from the exact merge.
- [x] Fetch/freeze the selected Core branch/SHA/contract/unmerged status without changing the reference checkout.
- [x] Prepare a separate exact-source Python runtime, canonical data and explicit launch selection; preserve the old runtime/preview. Exact installed44.5 build/3130 resources verified; explicit44.3 profile still reaches READY/normal STOP and its copied preview hash is unchanged.
- [x] Adapt selected client identity/resources and optional public-roster projection, retaining viewer disclosure and physical IDs. The narrow typed DTO keeps original selection/bearer IDs and nullable attachment/cargo disclosure; points/options/composition/roster rendering and physical-instance joins remain later work. Native checks and independent review are separate below.

Verification:

- [x] Run focused launcher/projection/identity/malformed-field/viewer-disclosure controls and build the affected native client. The [actual results](evidence/2026-10-24-p1c-core-adoption.md) record12 Unit +4 resources +Managed/Attach real integration,18 executions/17 names; native input and source bindings remain explicit.
- [x] Run actual44.5 create → offered setup action → refresh in Managed and Attach modes; record runtime/input identities and owned/attached cleanup. One offered setup choice committed before authoritative refresh; Managed stopped normally, attached host remained HTTP200 then its separate owner stopped it.
- [x] Obtain independent CODE and separate requirements reviews, publish results/limits and close this finite PR scope. Fresh CODE and separate REQ both passed at `a31f64f5247c382a74ffd89ad45d4094308956de` after the preparation-job repair and exact roster-producer supplement. The [review record](evidence/2026-10-24-p1c-source-reviews.json) retains both rounds. The full repaired preparation recipe also passed from exact copied scripts in a short isolated root; its deeper Git path-limit failure remains recorded.

**P1c is complete within this finite boundary; PR #6 merged normally as `dbe186ff99a5369fd8e8dcf0b82ddd0b1f1bcfbd`**, after exact-head MERGEABLE/CLEAN inspection with no remote CI checks/formal GitHub reviews reported. Stop implementation scope here. The native build uses cc494c3, final preparation/source review uses a31f64f, and subsequent commits publish documentation/evidence with unchanged runtime inputs. No new rendered44.5, Linux, full-battle or roster-editor claim is made. The next implementation slice is the thin P2 public session/decision shell in a separate branch/PR.

## Outstanding visible and human verification

**These are deferred full-P1/P3/P8 criteria, not P1c/PR #6 merge blockers.** P1c changed protocol/runtime inputs and made no new rendered, physical-input, clean-machine or Linux acceptance claim. A routine PR review opportunity does not require another owner approval. Each future bounded slice must identify which criteria apply to it and add its own manual checks when it changes a user workflow.

For every checked result record the tester (human or agent), UTC date, source commit, package/executable SHA256, exact Core SHA/build, platform/host, actions, expected versus actual result and private evidence location. Link the public sanitized result from this plan. Keep failed, blocked and not-run boxes unchecked. Use a fresh disposable session; never publish credentials or real session IDs. Perform visible tests under the existing applicable authorization, one owned game window at a time, normally limited to ten minutes. A criterion needing physical input or a separate native host must wait for that capability; do not replace it with injected events or syntax checks.

Common Windows prerequisites: build using [README](../../README.md#build-a-windows-standalone-development-package), copy the complete runnable folder outside the source checkout, prepare the exact matching Core using [startup instructions](../development/core-startup.md), then set `$taskExe` to the copied nested executable. These commands are for the current selected44.5 profile; retained44.3 packages require explicit matching profile selection.

```powershell
$taskExe = 'C:\path\to\Windows\WarhammerClient\Binaries\Win64\WarhammerClient.exe'
& ./scripts/Start-Client.ps1 -CoreMode Managed -ClientExecutable $taskExe
```

For Attach, first run the matching foreground Core using the startup guide, then use `-CoreMode Attach -Endpoint 'http://127.0.0.1:8765/'` instead. Closing an attached client must leave that separately owned service alive.

- [ ] **HV-01 — Current packaged rendering and setup workflow (P1; human or supported computer use).** Launch the selected package with the common command. (1) Connect/create; confirm readable text/materials, complete board framing and accurate keyboard-focus guidance. (2) Submit one offered secondary-mission option, then Refresh; confirm an accepted/committed outcome and authoritative revision without opposing private options. (3) Check wheel zoom, board-focused F, Frame board and panel keyboard/wheel isolation. (4) Close normally; verify owned Core stops, while an Attach service survives. Earlier44.3 visible evidence cannot check a current44.5 box.
- [ ] **HV-02 — Physical held-button gestures (P1/P3; real RMB/MMB input).** After connecting, (1) hold RMB and move to orbit, then release over the board; repeat MMB to pan. (2) Repeat release outside the board and over the panel. (3) Confirm motion stops, fresh gestures work, panel controls retain input, and navigation causes no Core action submission. Requires physical input or a supported API with actual held RMB/MMB; left-only drag or injected reducer events do not qualify.
- [ ] **HV-03 — Actual OS switching during a drag (P1/P3; physical operator or supported actual switching/input API).** With an ordinary approved application available, (1) hold RMB and begin orbiting; switch to that app, release there, then return. (2) Repeat for MMB. (3) Move the mouse without a button and start a fresh gesture; expect no continued motion/jump, no stuck capture and normal new input. Delivered application-deactivation events are not this test.
- [ ] **HV-04 — Actual teardown during a drag (P1/P3; actual held input and normal close).** (1) Begin a held camera gesture, close the client normally (for example Alt+F4), then release the button. (2) Confirm normal client exit without crash/stuck input and owned Managed Core cleanup. (3) Repeat with a separately owned Attach host and confirm it survives. Record each mode separately; do not terminate unrelated processes to simulate success.
- [ ] **HV-05 — Windows without Unreal installed (P8; separate suitable host/operator).** On a Windows x64 host without an Editor installation, (1) follow documented native prerequisites and transfer the complete package plus separately prepared matching Core. (2) Run Managed/Attach startup, create → offered action → refresh, an actual HTTP error and the applicable camera/UI checks. (3) Confirm normal exit/ownership cleanup and retained configuration. Do not uninstall this workstation's Unreal to simulate a clean host; record absent prerequisites or installation failures explicitly.
- [ ] **HV-06 — Native Linux graphics/package workflow (P8; Linux x86-64 host, matching native UE/Core and graphics access).** After arranging the host, (1) follow [native setup/build instructions](../../README.md#linux-native-prerequisites-and-editor-build--untested), establish and record a native Game packaging recipe, and build/copy the complete native bundle. (2) Run foreground Core and the Python Attach launcher, then perform real create/action/refresh, rendering/input and actual-error checks. (3) Close the client and verify Attach leaves Core alive before its operator stops it. Record exact native toolchain/GPU/runtime and diagnostics; Windows, Git Bash or parser tests cannot satisfy this box.

## Closed P1b Windows packaged interactive preview

Branch: `codex/p1-playable-preview`, [PR #5](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/5), from verified PR #4 merge `7ba2c1179416efc6d992d49540aeb165631cb697`. PR #4 merged normally on 2026-10-24 with no protection bypass; GitHub reported no remote checks or formal reviews, while its recorded independent local reviews and bounded checks passed within their stated scopes.

P1b implementation and bounded runtime verification passed at source **`388b4fda24ad3bbdb5b5d92c799de9a2c2a71cee`**. The [native results](evidence/2026-10-24-p1b-native-checks.md), [independent source reviews](evidence/2026-10-24-p1b-source-reviews.json) and [visible results](evidence/2026-10-24-p1b-visible-preview.md) preserve actual identities, failures and limits. Closing evidence was committed/pushed at `7a16b50112d35e459bdcf01052624809da696deb` and PR #5 was marked ready for review. This closes its implementation scope, not full P1 or a playable battle. Keep later P1c/gameplay changes in a separate branch/PR.

**Visible testing is permitted until the owner revokes it**, replacing the previous screen HOLD. Use the computer-use skill for Windows input, one owned game window at a time, bounded launches and exact owned Core cleanup. Record actual manual F/camera/UI outcomes; historical failures remain failures. Do not invent unsupported held-button automation or claim Linux/clean-machine verification.

Implementation:

- [x] Merge PR #4 after verifying its exact head/gates; create this separate P1 branch from the merged base.
- [x] Fetch Core main and its newer development branch without moving or editing the reference checkout; record source targets separately from the tested runtime below.
- [x] Update this roadmap and supporting source inventory for latest-Core capabilities beyond Arcade, preserving the fast playable path and separate implementation/verification checkboxes.
- [x] Show actual board keyboard-focus guidance and label option buttons as immediate Core submissions. Native/rendered verification remains separate below.
- [x] Explain no pending, hidden, visible-but-unsupported and actionable decisions using typed viewer-scoped presentation state; preserve Core authority, command identity and public request/option IDs. Focused regressions and review results are recorded below.
- [x] Build/package the affected Windows client and document a usable preview launch. Game/Editor build, cook/stage/archive passed in 83.44 seconds; the complete initial 50-file copy outside the checkout matched all declared hashes. Runtime-created Saved files are separate. This preview remains player-a and one offered setup action; session joining/handoff and general gameplay editors are subsequent bounded work.

Verification:

- [x] Run focused projection/presentation regressions, the affected native build and packaged resource/Core checks. Eleven unit tests, four resource tests and the real integration test in each Managed/Attach mode passed: 17 test executions, 16 distinct names, four native launches. The original private validator's expected-nine mismatch is preserved; the same successful eleven-test report was revalidated without another execution. Preserve the earlier sandbox-blocked build and the native packaged report-template diagnostic.
- [x] Use the actual packaged manual launcher outside the checkout for Managed and Attach workflows: connect/create → offered mission submission → accepted/committed result → authoritative refresh; readable board/fonts/materials, wheel, Frame button/F, UI isolation, actual HTTP error and normal close. Managed fixed missions and Attach Tactical each reached revision2/one accepted player action and a correctly explained hidden pending decision. A separate invalid-player-credential diagnostic displayed actual HTTP401/`authentication_required`, with no invented projection. F used the supported key-input API with observed board focus; native Maximize/Restore framing passed at the observed window sizes. The initial corner-drag resize attempt changed no size and is not a resize PASS.
- [x] Verify the owned Managed host stops and the attached service survives; preserve configuration and report actual input/tool limitations. All three completed visible workflows exited Game/launcher0 with Config4, parent environment and binary unchanged, normal owned Core cleanup and no remaining Game window. The earlier receipt-observer failure and app-access approval timeout remain failed runs. Real held RMB/MMB, OS switching, clean-machine delivery and Linux stay open wherever not observed.
- [x] Publish final evidence/documentation, commit/push/exact-ref-verify the closing checkpoint and mark this one bounded PR ready for review. PR #5 merged normally as `062863c1a13b6fb5597ec360b1e2f4510f5a0860` on 2026-10-24T18:43:15Z after MERGEABLE/CLEAN inspection, with no remote CI checks reported. Fresh independent CODE and different requirements SOURCE reviews both passed at388b4fd within their finite scope; runtime verification is recorded separately. PR merge is a separate normal-gates action, not an implied extension into P1c.

Stop this PR at the interactive-preview boundary. Core44.5 runtime adoption, hotseat/join, deployment/movement/attack editors, full latest-Core feature coverage and Linux execution are not additions to this PR. P1c/P2–P10 below own those next slices.

## Closed P1a: Windows standalone package, non-visible checks

Branch: `codex/p1-windows-standalone`, based on merged PR #3 / main `2f9e0c11cee65f531be2d4eebe8e7e29532ebf64`. [PR #4](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/4) owns this finite deliverable; do not roll later gameplay or remaining P1 acceptance into it. The owner's additional architecture-guide request is included as supporting documentation for this deployment change.

During P1a the owner was using the desktop and visible work was on HOLD; its checks were non-visible only. The new permission above supersedes that hold for current work. Historical run permissions/results are not relabelled. P1a included no Core/Arcade edits or new host implementation.

Implementation:

- [x] Consolidate the reviewed full roadmap into this original migration-plan path; retain historical evidence and a pointer from the former development-plan path. Record the owner's confirmed Arcade baseline.
- [x] Stage pinned canonical session-create runtime data independently of the source-test tree, retaining checksum validation and explicit missing/corrupt-data failure.
- [x] Cook the startup map and dynamically loaded Cube/Cylinder/material; provide a reproducible Windows Development Game build/cook/stage/package command with ignored output and bounded process supervision.
- [x] Add explicit packaged-executable selection to both launchers while preserving Editor mode, Core identity, process-only credentials and managed/attached cleanup.
- [x] Document package contents, first build versus launch and retained runtime/Core prerequisites.
- [x] Add a source-grounded root architecture guide with useful Mermaid diagrams, source links, implemented/planned distinctions and a durable same-change maintenance rule in AGENTS.md.

Implementation above is separate from runtime acceptance. Final focused checks passed 19 Python launcher tests, 14 PowerShell launcher cases, 32 inert path/function-wiring controls, 28 offline Core-startup controls, ten offline Core-stop controls and three real hidden-CLI Job cases. The inert checks launch no client/Core/GUI; the Job controls launch only owned hidden Python processes. Native results and independent review dispositions are recorded separately below.

Initial package attempt at `8f8c010` failed in 4.19 seconds before compilation/cooking because the ordinary and historical proof Editor targets were ambiguous. Preserve that failure. `DefaultEngine.ini` explicitly selects the ordinary Game/Editor targets; the following successful attempt validated that repair. No visible testing was performed.

Package creation at `9233bb6` succeeded in 199.16 seconds (36 Game/Editor build actions, 144.25 seconds), validating the target-default repair. The runnable folder contains 50 files / 975,120,505 bytes. At `43bb097`, a second build completed in 26.20 seconds and returned exactly one result object, repairing two incidental PowerShell task-result objects. An exact 50-file copy outside this checkout passed four resource/data checks and one real-Core create/action/refresh test in each Managed and Attach mode: six executions / five distinct names. The attached service remained HTTP200 after client exit; its separate owner then stopped it. These runs preserve two native startup warnings and one missing HTML-report-template error per run; structured JSON reports were generated with zero per-test warnings/errors. They establish no visible rendering or clean-machine result.

Both independent source reviews at `43bb097` requested repairs before acceptance: endpoint validation before credential transmission, receipt-independent failed-start cleanup, build descendants after parent exit, restoration of caller credentials, and enforcement of the outside-checkout test boundary. Preserve those verdicts. Later checks/reviews below cover the repairs; the runtime-data loader itself had no actionable finding. Installed UE's `bUsesSlate=true` default was supplied as a finite source excerpt for font-staging review.

The repaired Core-startup controls passed 24 offline AST/inert-process cases. Three real hidden-CLI job controls passed, including a parent that exited with live descendants followed by confirmed empty-job cleanup. An actual runner invocation against an inside-checkout path failed at INPUTS before client/Core startup, as intended, and restored its environment. The initial job-test attempt failed a test-only output-inheritance assumption; explicit child stdout/stderr inheritance repaired that test before the three-case PASS. No Core, Unreal or GUI was launched by these job controls.

At `71f5ced`, the job-owned package build succeeded in 25.23 seconds, returned one result and confirmed an empty job without forced termination. A fresh 50-file outside copy passed the same six non-visible test executions. CODE returned BLOCKED and REQ returned CHANGES_REQUESTED: both found shutdown-marker failure could bypass ordinary owned Core cleanup, and extended Windows path namespaces could bypass the external-copy guard. These were repaired within P1a. Additional finite direct Core/Windows interfaces completed the source packet; unchanged camera behavior and future unchecked Linux packaging instructions remain outside this affected P1a review. The Linux guide documents Python installation and Editor startup, not a native Game package recipe.

The second repair preserves the existing process identity checks, attempts stopping every verified process independently of marker/persistence/other-process failures, and marks STOPPED only after confirmed exit. Ten offline stop controls passed. The runner rejects unsupported namespace/short-name aliases before normalization; 32 focused path/wiring controls passed. Both repairs received affected native checks and fresh source review. Game/Config/Content inputs have not changed since the successful package build.

All six affected native executions passed at `2cad5f4`. Its full source reviews both requested changes: CODE found a case-sensitive Managed-port comparison, and both roles found the startup guide still described the old shutdown budgets. The final narrow repair at `f725e75` uses the same case-insensitive mode comparison as parameter dispatch, extends controls to Managed/lowercase/mixed-case inputs, and documents the implemented 5+3-second wait budgets. Fresh independent CODE and separate requirements closing reviews both returned PASS for that affected correction and direct interfaces. Unchanged native/package behavior is covered by the retained `2cad5f4` results; no new native run is claimed for the case-only guard repair.

**P1a is complete within this boundary; [PR #4](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/4) merged as `7ba2c1179416efc6d992d49540aeb165631cb697`.** The [result summary](evidence/2026-10-24-p1a-windows-package.md) and [machine-readable provenance](evidence/2026-10-24-p1a-windows-package.json) retain every source-review disposition, the failed initial build, later native results and remaining limits. The owner-reported Mermaid grammar error was reproduced with Mermaid 11.12.0; its one-line correction at `3ca8b21` passed actual parsing of both diagrams without a visible browser. [Parser evidence](evidence/2026-10-24-architecture-mermaid.json). Full P1 remains open below.

Non-visible verification and PR exit criteria:

- [x] Windows Game build/cook/stage succeeds and the runnable folder exists. Actual asset/data loading is verified separately below; this is not a portable single executable or a runtime PASS.
- [x] Execute an owned packaged binary outside the source checkout using NullRHI/RenderOffScreen; check intended map/GameMode, runtime data/assets and a real selected-Core create/action/refresh workflow, with normal bounded exit and unchanged Config. Six final test executions / five distinct names; Managed and Attach ownership verified.
- [x] Exercise missing/corrupt runtime-data failure and focused launcher regressions; preserve actual failures before repairs. Actual in-checkout and namespace rejection controls ran before any client/Core launch.
- [x] Complete fresh independent CODE and different requirements review for affected source, record exact results/limits, commit/push/exact-ref-verify and publish the bounded PR. Full assessments and focused closing correction reviews retain their actual separate scopes and dispositions.

**Stop this PR at these criteria.** Actual visible packaged-client controls/rendering, a Windows host without Unreal installed, native Linux, Python runtime bundling, production distribution and new gameplay/profile/viewer/recovery features are out of this PR. They remain separate P1/P2–P9 work. A headless result cannot close their acceptance boxes.

## Baselines and settled decisions

| Project | Identity, role and direct references |
|---|---|
| `Warhammer_40k_UI_unreal` | This C++ first presentation client: [runtime module](../../Source/WarhammerClient), [Game target](../../Source/WarhammerClient.Target.cs), [launch/build guide](../../README.md), [repository instructions](../../AGENTS.md). |
| `Warhammer_40k_UI_arcade` | Python UI parity baseline at **`5088c1c49dcaff29eb59fb64b3063d30214dde73`**: [README](../../../Warhammer_40k_UI_arcade/README.md), [source](../../../Warhammer_40k_UI_arcade/src/warhammer40k_arcade_ui), [tests](../../../Warhammer_40k_UI_arcade/tests), [UI configuration](../../../Warhammer_40k_UI_arcade/docs/ui-configuration.md), [HUD customization](../../../Warhammer_40k_UI_arcade/docs/hud-customization.md). Its supported Core pin is `fc12fa214642f1b1f2a31b56be7323b7d76dbebc`, Contract **44.1.0**. |
| Preserved tested Core checkout | `Warhammer_40k_AI` reference checkout and preserved P1b runtime remain at **`5f509724da25a2f6ded0c2739a8e7c84bdf59c91`**, Contract **44.3.33**: [checked-out adapter contract](../../../Warhammer_40k_AI/docs/ADAPTER_DECISION_CONTRACT.md), [development host](../../../Warhammer_40k_AI/scripts/run_phase18m_reference_server.py), [startup guide](../development/core-startup.md). It was main when observed2026-10-24; fetching new refs does not change this working checkout. |
| Preserved P1c/P2a/P2b runtime | **`4f9bef0df2fb974d1285232a1009b8781926361d` /44.5.0**, originally adopted from then-unmerged Core PR #591. [Exact historical contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/4f9bef0df2fb974d1285232a1009b8781926361d/docs/ADAPTER_DECISION_CONTRACT.md). These completed native/visible results and exact-core sessions stay bound to their original source; dated OPEN/unmerged observations above are historical. |
| Current P3b Core target | `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` / 49.3.0 from upstream main on 2026-12-17 UTC. [Build manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/_engine_build_manifest.json) lists `c139c8bdc39f37182b4576e6ea98460087b13c38b18527e4be47be538956e75f` and 3,480 resources. |
| Preserved P2c/P3a runtime | **`fc52e9166ff6380b606269ce362f4f1cbc6a2835` /46.0.0**, fetched from **main** on2026-11-16; commit time2026-11-16T21:18:27Z. [Matching adapter contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/fc52e9166ff6380b606269ce362f4f1cbc6a2835/docs/ADAPTER_DECISION_CONTRACT.md), [material delta](research/2026-11-16-core-46-reference.md). Separate installed build suffix `ae914a56833e43a3bbf086730b354c7a18673ccc15ca93e4b474347b95380f19`,3256 resources. P2c's checklist above owns adoption acceptance; selection/preparation do not transfer old client evidence. |

The owner explicitly confirmed on 2026-10-24 that the Python UI baseline is `Warhammer_40k_UI_arcade`; `_python` was a naming mistake. The later direction makes all latest-Core-supported capabilities the ultimate target. Preserve exact tested identities and historical evidence while explicitly staging each newer source/runtime adoption. Fetching refs is permitted; editing/resetting the shared Core checkout or silently substituting an untested runtime is not.

- Python Core alone owns rules, legality and authoritative state. Unreal owns presentation, drafts and collection of player intent through public APIs.
- Support Windows x64 and Linux x86-64. Windows work proceeds now; native Linux build/render/package remains **UNTESTED** until its host is arranged. Linux plumbing or Windows success never closes Linux acceptance.
- Support managed launch of the existing development Core and attachment to an already running service. Document checked-out source and pinned package installation; a UI launcher is not a replacement Core host.
- Local play, remote participants and spectators are required target product modes. The existing local player-a slice does not satisfy all three.
- Preserve preferences/HUD profiles and originals. Sessions remain bound to their exact compatible Core; no midgame switching back to Arcade or cross-Core session conversion is required.
- Personal/internal delivery comes first. External distribution, production host operation and artwork/runtime redistribution clearance are separate later decisions.
- Existing private-source/API review consent and ordinary checkpoint workflow apply. PR #3/#4/#5/#6 are merged; P2a/PR #7 has completed its fixed implementation/verification scope and every coherent checkpoint is committed, pushed and exactly verified. Full latest-Core coverage remains future work.

## What exists today

The Windows x64 Development client runs in the Editor or as a packaged game. [Choose an exact runtime](../development/p10-core494-client.md) before launch. Managed starts a local development host. Attach leaves an existing host running. Players can create a local game as A, reopen an existing game as A or B and hand off through the privacy screen.

| Starting point | Verified Windows workflow | Boundary |
|---|---|---|
| [Create a game, default 49.3.0](../development/p4-fresh-match.md) | Both players choose Fixed missions. A declares reserves. Both deploy five Scouts. Reopen on the same host, complete prebattle and move A’s Scouts. | The next decision still belongs to A. Reopening requires the original live server. |
| [Create a game on 49.4.0](../development/p4-match-494.md) | A and B played five Fixed rounds, brought in both reserve groups and reopened the 0–0 result on the same host. | Both players skipped attacks. Full games with combat and scoring still need coverage. |
| [Two Warlords on 49.4.0](../development/p2-warlord-preset-494.md) | Preview or cancel locally, then confirm a fresh game as A. Choose Fixed missions, skip reserves and deploy both Warlords through the opening pledge prompt. | This preset uses two fixed armies. The test leaves A’s pledge quantity unanswered. |
| [Inspect units](../development/p3-roster-focus.md) | Use board, roster and Movement choices to focus models. Inspect [off-board reserves](../development/p3-reserve-focus.md) and [overlapping models](../development/p3-overlap-selection.md). | Exposure follows each viewer’s projection. Physical components and less common footprints still need coverage. |
| [Choose a shooter on 49.4.0](../development/p5-normal-volley-494.md) | A two-rifle Normal volley covers attacks, defence, allocation, wounds and B’s Movement offer. [Fire Overwatch](../development/p5-overwatch-use-494.md) also has its own game. | These are separate prepared scenarios. Multi-profile, borrowed weapons and broader assignments remain open. |
| [Charge and react on 49.4.0](../development/p5-heroic-paid-494.md) | A can [decline](../development/p5-heroic-decline-494.md) or pay 2 CP for Into the Fray with Khârn in B’s Charge phase. | The paid test stops before the interrupted charge. [Return Fight](../development/p5-return-fight.md) is a separate workflow. |
| [Observe setup](../development/p7-delayed-setup-494.md) or [read a final result](../development/p5-game-complete.md) | Read-only delayed setup status on 49.4.0 and reopening an already completed 49.3.0 game. | The delayed view lacks the full board. Reopening requires the same live host. |

The [evidence index](README.md) records other supported variants and exact revisions. Configurable HUD and profile compatibility, remote participants, durable recovery, clean-machine delivery and native Linux remain open. Profile roundtrip source at `0719125` remains deferred, unreviewed and unexecuted.

## Parity ledger and completion rules

Use the source-backed [CAP01–CAP36 checklist](research/2026-10-16-capability-checklist.md), its catalogue/preferences/HUD tables as the initial UI/product requirements index. Extend it with the latest selected Core's complete public decision/data/service and automatic rule/content obligations. [Parity/data characterization](research/2026-10-16-parity-and-data.md) and the [44.3.33 adaptation review](research/2026-10-16-contract-44-3-33-adaptation.md) remain historical inputs. Their **97 Core44.1 conformance cases are inventory/parser characterization, not completed gameplay or a limit on target features**.

For each family/variant and Core capability, maintain a row containing: stable ID; exact Core SHA/path/symbol and source/test; preserve/redesign/new/unsupported disposition; public entry/contract/request/variant; reachable setup recipe or explicit exposure gap; separate Unreal implementation/verification states; representative accepted/rejected/stale/cancel outcomes; viewer/platform coverage and remaining Core dependency. Track public editors, public data/services, automatic rule/content consumers and CAP01–36 product behavior separately. A registered/envelope-only family, loadable army or unchanged support-matrix artifact is not proof of a reachable supported battle. Do not recreate missing Core rules in Unreal.

The [44.5 capability inventory](research/2026-10-24-latest-core-capabilities.md) and [46 reference delta](research/2026-11-16-core-46-reference.md) are historical baselines. The family counts are 87 at Arcade 44.1, 88 at 44.3.33, 89 at 44.5, 90 at 46 and 96 at 49.3. See the P3b changes above and the [selected contract manifest](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/manifest.json). The 26 parameterized payload kinds include 21 indexed proposals and five special payloads. Catalogue presence alone does not establish a playable workflow.

Every milestone has separate implementation and verification checklists. Before marking one accepted, build the affected target, run focused regressions and applicable real-Core workflows, obtain fresh independent CODE and different requirements review, record exact identities and limits, then commit/push and verify the GitHub ref. Keep scope proportionate; exhaustive historical 727-recipe or transitive SDK certification is not a prerequisite to ordinary feature work. Completion requires working user flows, not merely parsers, test names or raw JSON submission screens.

## Ordered milestones

**Fast playable lane:** P1b gives the owner the packaged interactive preview now. P1c explicitly adopts the selected newer Core with a small real workflow. Then take a thin P2 session/join/local-handoff slice and enough P3/P4 picking, placement and one movement workflow to make the next game interaction usable. Complete the other variants, viewer modes, HUD and rule/content coverage incrementally. Whole-milestone exhaustive certification is not a serial gate before this lane; each bounded PR still needs working behavior, focused checks and honest remaining gaps.

### P0 — Closed camera increment (PR #3 merged)

Implementation:

- [x] Extend the existing native camera regression for cancellation during held RMB orbit/MMB pan, retaining existing camera/F/UI checks and owned-process cleanup. The Windows Editor build passed; source review and visible verification are recorded separately below.
- [x] Establish this forward roadmap and preserve the narrower migration/evidence records.

Verification:

- [x] Build and independently review the cancellation source and affected supervisor repair; execute the bounded visible run at `76297e2`. One test passed 386 assertions, including ten cancellation cases. The process exited 0 in 23.898 seconds; all four Config files stayed unchanged and no game window remained. [Results and review dispositions](evidence/2026-10-24-live-core-cancellation.md).
- [x] Preserve the earlier manual F failure separately from the passed native F route. Eight cases cover actual Escape/focus/capture/resize operations; the two application-deactivation cases cover deliberately delivered events only. Real OS app switching and teardown remain unverified.
- [x] Record this increment's closing implementation, verification and review dispositions for the owner's authorized PR #3 merge. [PR #3](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/3) merged on 2026-10-24 as `2f9e0c11cee65f531be2d4eebe8e7e29532ebf64`; this milestone does not close P1–P9.

### P1 — Deliver a standalone internal client early

Implementation:

- [x] Build the existing `WarhammerClient` Game target and create a repeatable Windows Development build/cook/stage/package command. Keep the Editor development route available. P1a source-review repairs remain under the bounded increment above.
- [x] Make the canonical session-create JSON explicit runtime data through [LiveCoreRuntimeData](../../Source/WarhammerClient/Private/LiveCore/LiveCoreRuntimeData.cpp), consumed by [LiveCoreSession.cpp](../../Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp). Retain its selected-Core identity/checksum and avoid an accidental source-test-tree dependency.
- [x] Include the configured startup map/GameMode and dynamically loaded Cube, Cylinder and material in [GameMode](../../Source/WarhammerClient/Private/WarhammerClientGameMode.cpp). Resource checks cover byte availability; rendered fonts/shaders and fresh-machine prerequisites remain open verification.
- [x] Extend [Windows launcher](../../scripts/Start-Client.ps1) and [manual Python launcher](../../scripts/Start-Client.py) to select the packaged executable while preserving endpoint, credentials, managed/attached ownership and shutdown behavior. The Python Core remains separately installed/checked out for this internal milestone.
- [ ] Document first build separately from routine launch and refresh the pinned-runtime/package instructions; lay out matching native Linux packaging commands without claiming execution.

Verification:

- [ ] Launch the current client from its runnable folder outside the source checkout, without using UnrealEditor as the game process. Verify startup, resources, real Core creation/action/refresh, HTTP errors, camera/UI controls and normal close.
- [ ] Verify managed versus attached Core cleanup, missing runtime data/config/credentials and incompatible Core behavior. Record the first real packaged-client result; earlier parser/caller staging is not a substitute.
- [ ] Repeat on a Windows host without an editor installation before claiming portable/clean-machine delivery. Native Linux execution remains open until P8; packaging is a runnable folder, not a promise of a single self-contained file or a bundled Python installer.

### P1c — Explicit latest-Core adoption, before broad coverage

This follows the P1b preview and can overlap the P2 shell foundation. It is a separate bounded increment, not an automatic pin change in P1b.

Implementation:

- [x] Freeze the adoption target's exact branch/SHA/contract, including whether its upstream PR is still unmerged. Review source/schema/identity/redaction deltas against the current runtime; overlapping envelope versions do not establish compatibility.
- [x] Prepare a separate runtime and canonical input from the selected source without editing the reference checkout or replacing the working 44.3.33 environment. Update client expected identity/resources only with an explicit adaptation.
- [x] Add the new public army-roster projection and coherency-choice semantics to the appropriate DTO/editor backlog, preserving actual disclosure and physical bearer/model IDs. Do not infer new mutation routes from projection fields.
- [x] Keep the previous exact-Core preview available while upgrading; never relabel its session or test evidence as a newer-Core result.

Verification:

- [x] Build the adapted client and run a representative real create → offered action → refresh workflow against the exact new runtime, plus focused identity, malformed/new-field and viewer-disclosure controls. See the [P1c native results](evidence/2026-10-24-p1c-core-adoption.md); this records the already performed checks, not a rerun.
- [ ] Record reachable new-family workflows as their editors land, or a concrete Core/public-service exposure gap. Do not require all89 families or all internal rules before accepting the narrow adoption slice. **Deferred to P4 editor slices:** P1c adds no family editor or fabricated start/mutation route. `select_coherency_casualty` preserves the offered physical model and per-casualty/final `completes_boundary` distinction; Core supplies legal offers and validates/applies removal. `select_source_reposition` retains its exact request/context. This is an acknowledged editor/workflow gap, not a claimed Core defect or a P1c runtime-adoption gate.
- [x] Independently review affected changes, publish exact source/runtime/input identities and actual limits, and commit/push checkpoints. Full latest-Core coverage remains P2–P10 work.

### P2 — General public session and decision application shell

[P2-OPENB](#p2-openb--open-an-existing-local-session-directly-as-player-b) verified opening a known local session as B without first opening as A.

Implementation:

- [ ] Replace player-a-only assumptions with explicit session, principal/viewer, actor and turn-owner identity. Introduce typed, viewer-scoped application state and public session/start/reset/join recipes as supported by Core.
- [ ] Adapt supported request/outcome/projection families to the selected Core target: retain completed44.3/44.5 history, retain P2c/P3a on 46, adopt 49.3 through P3b. Add a descriptor/variant dispatcher for finite, nested, ordered, confirmation, dice, quantity, entity-selection and parameterized flows; keep unsupported/terminal states explicit. Track all 96 current family rows and semantic variants, not only Arcade's supported subset; quantity has a submitted family and roster construction remains an exposure gap.
- [ ] Build the first session selection/join and local two-player handoff slice early, using public service/principal APIs and strict cache clearing. General remote/spectator operations and durable recovery remain P7 work; do not block one usable local progression behind all P7 variants.
- [ ] Preserve original IDs, typed JSON-safe payloads, revision/event cursors and catalog/build/schema/content identity. Serialize mutations and discard obsolete async callbacks by session/viewer/generation.
- [ ] Retain the exact uncertain command envelope/ID, reconcile it before another mutation and show actual HTTP status/messages. Add safe lifecycle handling for uncertain session creation; never blindly retry with new IDs.

Verification:

- [ ] Exercise representative real public sessions plus every supported request/variant as its editor lands. Check wrong Core/schema/revision, malformed/unknown descriptors, stale IDs, rejection, delayed/duplicate/lost replies, projection drift and viewer change.
- [ ] Demonstrate that a rejection is distinct from unknown completion and that commands cannot double-submit. Exposed snapshot invariance alone is not zero-HTTP-attempt proof.

### P3 — Complete battlefield presentation, picking and selection

[P3-SEL1](#p3-sel1--find-the-offered-movement-unit-on-the-board) verified unit focus from the board and the Movement choices. [P3-SEL2](#p3-sel2--inspect-placed-units-from-the-roster-and-the-board) verified both roster surfaces for ordinary squads. [P3-GRID1](#p3-grid1--add-a-toggleable-world-grid-without-snapping) verified the optional one-inch and five-inch grid. [P3-SEL3](#p3-sel3--inspect-a-placed-model-by-pointing-at-it-without-changing-selection) verified hover inspection. [P3-SEL4](#p3-sel4--keep-model-identifiers-readable-in-placement-and-path-rows) verified the full issued IDs in the ground editor. [P3-OVAL1](#p3-oval1--inspect-placed-elliptical-supports-on-the-board) verified viewing and selecting a placed ellipse. [P3-SEL5](#p3-sel5--show-the-full-model-identifier-in-the-inspector) verified the long model IDs on the oval and rectangular vehicles in both layouts. [P3-OBJ1](#p3-obj1--inspect-objective-markers-on-hover) verified public objective hover on two central markers. [P3-ZONE1](#p3-zone1--show-rectangular-deployment-zones-on-the-board) verified both public rectangular deployment outlines and their interaction with the grid. [P3-SEL6](#p3-sel6--cycle-through-overlapping-models-with-repeated-clicks) verifies local overlap cycling on placed tokens. Component groups remain open.

Implementation:

- [ ] Expand typed projection geometry: board bounds/origin, deployment zones/cutouts, objectives/linked terrain, area/feature types, facing, actual nonzero Z and supported circular/rectangular/elliptical/capsule/polygon bases.
- [ ] Consume latest-Core public army-roster disclosure and physical bearer joins as available in the adopted contract. Preserve per-viewer attachment/cargo reveal rules; show supported army/content status without claiming a complete playable faction from loadable data alone.
- [ ] Keep display meshes, support surfaces, measurement shapes and authoritative footprints distinct. Make Core inches ↔ Unreal centimeters/handedness conversion explicit and invertible. Never invent undeployed poses or new elevation/gravity rules.
- [ ] Add camera-aware picking, overlap cycling, unit/model/physical-component aliases, hover/selection and synchronized world/roster/Current Action focus, including collapsed/hidden panels and stale viewer teardown.
- [ ] Add advisory paths/waypoints/ghosts/targets/ranges, Core-supplied measurements, readable annotations, optional nonsnapping grid, stable icons and minimal visual fallbacks. Support shallow tokens and ordinary meshes with the same IDs and query semantics.

Verification:

- [ ] Compare semantic geometry and intended selection across camera angles, asymmetric/elevated/overlapping entities, hidden UI and mesh substitutions. Test malformed/missing geometry separately from missing optional art.
- [ ] Verify input ownership, click/drag thresholds, release outside the viewport and cancellation; prove local camera/hover/selection/grid changes cause no gameplay submissions using appropriate instrumentation.

### P4 — Play setup, placement and movement through Core

[P4-DEP1](#p4-dep1--deploy-one-model) verified a single-model deployment. [P4-DEP2](#p4-dep2--deploy-one-small-unit) verified the first five-model unit from a fresh game through the next player’s deployment choices. [P4-DEP3](#p4-dep3--pick-deployment-coordinates-on-the-board) verified optional board input through both player views. [P4-DEP4](#p4-dep4--deploy-one-rectangular-vehicle-during-setup) verified the first rectangular deployment through the opponent’s unit selection. [P4-DEP5](#p4-dep5--deploy-one-vehicle-on-an-elliptical-support) verified the first deployment on an ellipse through the opponent’s unit selection. [P4-RD1](#p4-rd1--redeploy-one-placed-unit) verified standard redeployment of a five-model unit through the next prebattle choice. [P4-SC1](#p4-sc1--one-straight-scout-move) verified a straight five-model Scout move through the other player’s prebattle choices. [P4-SC2](#p4-sc2--scout-waypoints) verified ordered intermediate poses and both player views. [P4-MV1](#p4-mv1--one-ordinary-normal-move) verified a Normal Move through the next unit choice and a recorded rejection with a replacement request. [P4-MV2](#p4-mv2--one-ordinary-advance) verified Advance with an unchanged bonus after a recorded rejection. [P4-RX1](#p4-rx1--optional-fire-overwatch-at-the-end-of-movement) verified the blocked end-of-Movement reaction. [P4-IN1](#p4-in1--deep-strike-during-the-second-movement-phase) verified one Deep Strike arrival including reselection after a recorded rejection. [P4-IN2](#p4-in2--strategic-reserves-during-the-second-movement-phase) verified an ordinary Strategic Reserves vehicle arrival and recovery after a recorded edge rejection. [P4-DS1](#p4-ds1--tactical-disembark-from-a-stationary-transport) verified Tactical Disembark and recovery after a recorded distance rejection. [P4-DS2](#p4-ds2--rapid-disembark-after-a-normal-move) verified Rapid Disembark after a Normal Move through the next unit selection. [P4-DS3](#p4-ds3--explicit-combat-disembark) verified Combat selection, explicit HTTP 422 reconciliation and Tactical recovery. [P4-SS1](#p4-ss1--scout-reserve-setup-before-battle) verified standard Scout reserve setup from an ordinary prebattle choice. [P4-CH1](#p4-ch1--make-a-ground-charge-move) verified one committed ground Charge Move through a post-move stratagem. [P4-FI1](#p4-fi1--review-pile-in-movement-and-staying-in-place) verified a direct Pile In and an explicit choice to stay in place. [P4-FI2](#p4-fi2--review-staying-in-place-during-consolidate-after-destroying-the-defender) verified that the surviving attacker could stay during Consolidate. [P4-MV3](#p4-mv3--review-and-submit-one-ordered-retreat-after-the-return-fight) verified a single Ordered Retreat. [P4-MV4](#p4-mv4--review-one-desperate-escape-and-inspect-the-outcome) verified one Desperate Escape. [P4-TR1](#p4-tr1--choose-the-ranger-reaction-during-the-opposing-movement-phase) verified an optional triggered Ranger reaction. [P4-TR2](#p4-tr2--review-and-submit-the-rangers-triggered-ground-move) verified the five-model triggered path. [P4-MV5](#p4-mv5--review-and-submit-a-normal-move-for-one-rectangular-model) verified a single rectangular Normal Move. [P4-MV6](#p4-mv6--review-and-submit-a-normal-move-for-one-model-on-an-ellipse) verified a Normal Move for a single model on an ellipse. [P4-CH2](#p4-ch2--decline-an-optional-charge-move) verified declining an optional Charge Move after selecting one target on Core 49.4.0. [P4-MV7](#p4-mv7--advance-a-vehicle-on-a-rectangular-or-elliptical-support) adds direct Advances for single rectangular and elliptical vehicles. The broader setup, placement and movement criteria remain open.

Implementation:

- [ ] Migrate supported setup/prebattle choices and all ten supported model-placement kinds: deployment, redeploy, reinforcement, deep strike, strategic reserves, disembark, scout-reserve setup, materialization, healing revival and return on death.
- [ ] Migrate all eight movement kinds: normal move, advance, fall back, surge, charge, pile in, consolidate and Scout. [P4-BF1](#p4-bf1--choose-a-battle-focus-grant-for-the-rangers) verified choosing Flitting Shadows before a Normal Move. [P4-BF2](#p4-bf2--move-five-rangers-under-flitting-shadows) verified five direct paths under that grant. [P5-SH11](#p5-sh11--declare-one-ranger-long-rifle) verified one eligible long rifle from the five-Ranger squad. Preserve emitted physical membership, subset/group assignments, no-move/committed-target and setup envelopes.
- [ ] Provide usable entity/pose/path editors with endpoints, waypoints, readiness, review, explicit confirmation and cancellation; submit public `PathWitness`/proposal forms and preserve request/context/variant identity.
- [ ] Add actual Core-offered coherency casualty selection and source-reposition choices when the adopted contract emits them; refresh authoritative casualties/placement rather than choosing casualties, resolving drift or imposing legality locally.

Verification:

- [ ] Record a real reachable start recipe and accepted authoritative before/after state for each supported family, then execute its variant ledger. Cover attached/physical membership, unchanged paths, unsupported variants, stale requests and viewer changes.
- [ ] Separately verify invalid same-context retry/draft retention versus changed-context draft teardown. Do not replace deployment/movement with a private Core mutation or fabricated start state.

### P5 — Complete remaining supported interactions and progression

[P4-RX1](#p4-rx1--optional-fire-overwatch-at-the-end-of-movement) verifies ownership and failure reporting for one optional reaction. Core 49.3.0 still rejects the documented decline at the HTTP boundary. P4-RX2 and the full targeting workspace remain open. [P5-SH1](#p5-sh1--select-a-shooter-and-a-shooting-type) verified shooter focus and Normal shooting with no targets through B’s Movement. [P5-SKIP1](#p5-skip1--show-which-units-will-skip-shooting-before-ending-the-phase) verifies explicit completion and a skipped unit on 49.4.0. [P5-SH2](#p5-sh2--declare-one-normal-shot) through [P5-SH7](#p5-sh7--show-the-result-of-a-re-rolled-attack-die) verified one or two Normal weapons against one enemy, group order and an attack-count re-roll through its recorded result. [P5-SH8](#p5-sh8--let-a-selected-shooter-declare-no-attacks) verified an explicit empty declaration and the transition to B’s Movement. [P5-SH9](#p5-sh9--select-individual-copies-of-three-normal-shooting-weapons) verified selecting two of three identical weapons. [P5-SH10](#p5-sh10--read-the-first-d3-attack-count-at-the-re-roll-window) verified the first D3 offer after declaring two cannons. [P5-CH1](#p5-ch1--choose-a-charging-unit) verified Charge unit selection through the first re-roll offer. [P5-CH2](#p5-ch2--read-the-charge-roll-and-re-roll-both-dice) verified the initial Command Re-roll and [P5-CH3](#p5-ch3--select-a-charge-target) verified one target through the resulting move request. These are separate two-vehicle scenarios. P4-CH1 covered one Charge path. [P5-CH4](#p5-ch4--explain-a-missed-charge) verified a missed Charge after declining the re-roll. [P5-CH5](#p5-ch5--inspect-crushing-impact-after-a-charge) verified one Crushing Impact decline and the transition to Fight. [P5-FI1](#p5-fi1--show-a-fight-start-ability-for-both-players) verified one Fight start ability and the reciprocal handoff. [P5-FI2](#p5-fi2--read-the-battle-shock-result) verified the recorded Battle-shock result. [P5-FI3](#p5-fi3--inspect-hack-and-slash-before-choosing-a-fighter) verified the first Fight stratagem decline through the activation prompt. [P5-FI4](#p5-fi4--focus-and-select-the-first-fighter) verified the first normal Fight activation through Apoplectic Clarity. [P5-FI5](#p5-fi5--inspect-apoplectic-clarity-for-the-selected-fighter) verified declining it through B’s melee declaration. [P5-FI6](#p5-fi6--choose-and-review-one-melee-profile-against-one-engaged-enemy) verified one melee profile choice through the next stratagem window. [P5-FI7](#p5-fi7--show-the-current-fight-hit-die-and-keep-it-through-command-re-roll) verified the first hit die decline through the next hit offer. [P5-FI8](#p5-fi8--show-the-recorded-melee-hit-result-and-the-first-wound-die) verified the recorded hit result through the first wound offer. [P5-FI9](#p5-fi9--spend-a-command-point-on-the-first-melee-wound-die-and-show-the-result) verified the wound re-roll through the first invulnerable save offer. [P5-FI10](#p5-fi10--finish-the-defenders-saves-and-inspect-remaining-wounds) verified the final save decline and the resulting model state. [P5-FI11](#p5-fi11--return-the-attack-and-finish-the-fight-with-both-vehicles-in-play) verified a return attack through the next round with both vehicles still in play. [P5-FI12](#p5-fi12--show-the-defenders-paid-invulnerable-save-result) verified the paid invulnerable save result. [P5-FI13](#p5-fi13--show-the-counteroffensive-offer-and-its-blocked-decline) verified the Counteroffensive offer and unresolved HTTP 400 decline. [P5-END1](#p5-end1--choose-the-end-of-turn-mission-order) verified one turn-end mission order and the transition into round two. [P5-END2](#p5-end2--show-both-players-public-command-and-victory-points) verified both public balances across scoring and handoff. [P5-END3](#p5-end3--show-cores-final-scores-and-reopen-a-completed-battle) verified read-only access to a completed game and Core’s final VP for both players. [P5-FI14](#p5-fi14--inspect-and-use-frenzied-resilience-after-sweep) verified a paid defense through the first Sweep hit. On Core 49.4.0, [Fire Overwatch](../development/p5-overwatch-use-494.md) and [Counteroffensive](../development/p5-counteroffensive-use-494.md) now support the reviewed declines and paid activations. [P4-CH2](#p4-ch2--decline-an-optional-charge-move) covers one optional Charge Move decline. [P5-CH6](#p5-ch6--choose-one-or-both-of-two-reachable-charge-targets) verifies a choice of both Charge targets on Core 49.4.0. [P4-CH3](#p4-ch3--move-one-charging-vehicle-toward-two-targets) verifies a path with both enemies committed. [P4-CH4](#p4-ch4--decline-an-optional-charge-move-with-two-reachable-enemies) verifies declining the optional move. [P5-HI1](#p5-hi1--review-and-decline-heroic-intervention-at-the-end-of-charge) follows A’s free reaction decline through the Fight registry and round-two Blessings. [P5-HI2](#p5-hi2--review-and-spend-2-cp-for-into-the-fray-with-khârn) covers the separate 2 CP proposal and the interruption before A selects a charging unit. [P5-CH7](#p5-ch7--distinguish-two-crushing-impact-targets-and-decline-for-free) covers the resulting two Crushing Impact options through a free decline. [P5-FI15](#p5-fi15--choose-either-terror-of-khorne-target-and-show-the-battle-shock-result) verifies the ensuing Fight ability against one of two enemies. Missed replacement rolls, additional no-move cases and further Fight actions need their own evidence. [P5-SNAP1](#p5-snap1--fire-one-scout-rifle-during-fire-overwatch) covers one Snap rifle after the paid reaction. [P5-SNAP2](#p5-snap2--choose-multiple-rifles-for-fire-overwatch) covers a choice of up to four Snap rifles through B’s first group request. [P5-SNAP3](#p5-snap3--choose-the-first-rifle-to-resolve-during-fire-overwatch) covers the first group selection through the next request. [P5-SNAP4](#p5-snap4--choose-among-two-or-three-remaining-rifles) covers two and three groups. [P5-SNAP5](#p5-snap5--inspect-a-command-re-roll-on-an-armour-save) presents the armour save offer. [P5-SNAP6](#p5-snap6--keep-the-original-armour-die-in-fire-overwatch) verifies A’s first decline. [P5-SNAP7](#p5-snap7--choose-a-defending-scout-by-position) covers one model allocation. [P5-SNAP8](#p5-snap8--re-roll-one-armour-save-during-fire-overwatch) verifies one paid re-roll. Further allocation and multi-save coverage remain open. [P5-SQUAD1](#p5-squad1--declare-normal-shooting-with-multiple-scouts) covers a two-rifle Normal declaration through A’s first weapon group request after B declines Fire Overwatch. [P5-SQUAD2](#p5-squad2--choose-the-first-normal-scout-rifle-to-resolve) covers the group selection through A’s first hit re-roll offer. [P5-SQUAD3](#p5-squad3--keep-the-first-normal-scout-hit-die) verifies the first decline and identifies the second hit die. [P5-TAC1](#p5-tac1--draw-tactical-missions-and-check-the-active-cards) covers the first Tactical draw in Command and the viewer’s active mission titles. [P5-TAC2](#p5-tac2--identify-new-orders-targets-and-keep-both-cards) identifies the New Orders targets and verifies a free decline. [P5-TAC3](#p5-tac3--keep-tactical-missions-into-movement) verifies the separate replacement decline through Movement entry. [P5-TAC4](#p5-tac4--protect-private-choices-when-discarding-missions) guards Tactical discards on both profiles. [P4-IN3](#p4-in3--choose-a-reserve-arrival-method) adds the choice of arrival method before group placement. [P4-IN4](#p4-in4--place-a-group-from-strategic-reserves) verifies both live methods for three models. [P4-IN5](#p4-in5--place-a-squad-offered-only-strategic-reserves) covers groups with only Strategic Reserves available. [P5-ASSAULT1](#p5-assault1--declare-assault-shooting-with-multiple-scouts) covers Assault declarations after an Advance. [P5-ASSAULT2](#p5-assault2--choose-the-first-assault-scout-rifle-to-resolve) verifies A’s group choice through the first hit re-roll offer. [P5-SQUAD4](#p5-squad4--keep-the-second-scout-hit-and-identify-the-next-die) follows the second Normal hit into the next die. [P5-SQUAD5](#p5-squad5--declare-normal-fire-when-two-or-three-scout-rifles-are-eligible) extends Normal declarations to two and three eligible rifles. [P5-SQUAD6](#p5-squad6--choose-whether-to-fire-the-only-eligible-scout-rifle) adds an explicit choice when only one rifle can fire. [P5-SQUAD7](#p5-squad7--declare-normal-fire-with-all-five-scout-rifles-eligible) covers all five eligible. [P5-SQUAD8](#p5-squad8--choose-the-first-of-five-normal-scout-weapon-groups) covers choosing the first group after declaring all five rifles. [P5-SQUAD9](#p5-squad9--play-a-two-rifle-scout-volley-through-the-next-phase) follows two Normal rifles through the end of Shooting.

Implementation:

- [ ] Deliver the three implemented assignment workspaces: shooting declaration, melee declaration and stratagem target binding. Preserve duplicate physical weapon copies, shared/multiple profiles, borrowed/Firing Deck sources, nullable/empty/targetless choices and permitted decline payloads.
- [ ] Complete supported finite/dice/quantity/entity/confirmation/opportunity/reaction flows, source disambiguation, phase/current-action explanations, scrollable roster and synchronized HUD/world action controls.
- [ ] Traverse supported setup → prebattle → movement → shooting and dedicated charge/fight workflows through public Core requests; surface terminal/unsupported/unreachable states honestly.
- [ ] Cover source-current Action/secondary completion, sequencing and attack model-versus-unit completion changes even where family names are unchanged. Display permitted outcomes/events and retain internal completion evidence redaction.
- [ ] Extend beyond Arcade where Core supports it: Cult Ambush/placement variants, melee allocation/split/extra attacks and pre-session roster/mustering inputs. Use the public `PlayerArmyList`/`ArmyMusterRequest` path where the selected host exposes it; otherwise record the Core service dependency, not a fabricated `roster_construction` request or client rules implementation.

Verification:

- [ ] Check each supported family/variant through user-operable controls, real-Core outcomes and negative/stale/cancel cases. Parser conformance or synthetic charge/fight fixtures do not prove an entire reachable battle.
- [ ] Preserve baseline highlight-then-confirm versus direct context-action semantics. Keep roster selection local; validate new roster/mustering inputs through the supported Core path and distinguish supported pre-session APIs from absent service/editor routes.

### P6 — Preserve profiles, adaptive HUD, preview and diagnostics

[P6-HUD1](#p6-hud1--first-live-battlefield-hud) verifies a first built-in layout in the packaged game. The owner approved this direction for initial Core coverage. Profile compatibility and preview work remain open.

Start shared presentation/view-model and composition interfaces alongside P2/P3; do not wait until all gameplay is complete to design profile compatibility.

Implementation:

- [ ] Map every preference field/default/path/error from the capability catalogue, including recognized inactive fields and extensions. Preserve original files, relative/builtin/default/explicit paths, input bindings and intentional inactive semantics; export atomically without silent loss.
- [ ] Implement the accepted HUD widget/attribute/data-reference schema using one normalized composition model and renderer for live UI and preview. Preserve `compass_ring`/`command_bench`, fixed dimensions, visibility/collapse, overflow/scroll/chips and accepted layout/theme/density controls.
- [ ] Add required proportional/min/max/narrow-window reflow, reachable drawers, keyboard navigation, text scaling and high contrast. Port baseline icon identifiers with approved minimal art and visible fallback.
- [ ] Implement whole/subtree preview and headless image+metadata export using the same renderer. Keep production versus synthetic preview inputs explicit.
- [ ] Preserve implemented diagnostic off/summary/payload/render-trace behavior, category/include/exclude/config controls, bounded truncation/rotation and crash bundles with credential/viewer redaction. Ordinary invalid actions are not crashes.

Verification:

- [ ] Begin with a bounded representative preference/HUD corpus, then close every supported field/widget/attribute and import/export/reimport route. Compare semantic state and rendered layout; successful YAML parsing is insufficient.
[P6-HUD2](#p6-hud2--keep-the-action-panel-stable-during-path-review) owns the compact Action panel stability check from P4-FURY2, including the 1201 × 721 idle captures and confirmation after editing.
- [ ] Cover long labels, narrow/high-DPI windows, overflow, stale/unknown fields, malformed files, active/inactive/extension preservation and safe recovery. Keep viewer-private data out of previews, traces and crash output.
- [ ] Review and test any reused deferred profile code before product integration. Historical 727 recipes remain a coverage inventory until materialized and executed, not a blanket gate before ordinary feature progress.

### P7 — Required viewer modes, reconnect and exact-Core continuity

[P7-WATCH1](#p7-watch1--watch-delayed-session-status-without-player-controls) verified local delayed metadata. [P7-WATCH2](#p7-watch2--delayed-setup-status-on-core-494) verified both secondary selection orders and read-only setup status on Core 49.4.0. A full delayed board, tactical draw, scoring, remote connections and recovery remain open. [Core #870](https://github.com/SobolGaming/Warhammer_40k_AI/issues/870) tracks full public projection coverage.

Implementation:

- [ ] Implement local player handoff plus explicit remote participant/spectator connection, session selection/join and authorization UI, using separately supported Core service capabilities. Spectators observe permitted public state and cannot submit player actions.
- [ ] Partition projections, requests, event cursors, drafts, selection, display caches and async callbacks by authenticated viewer. Clear old data on failed refresh, viewer/session switches and permission changes.
- [ ] Implement reconnect/recovery and exact-Core saved-session handling only through supported Core APIs. Keep compatible runtime routing, originals/backups, one-writer ownership and clear mismatch/corruption errors.

Verification:

- [ ] Prove player/actor/turn-owner distinctions, private versus public projection boundaries, spectator restrictions, cross-view stale callback rejection and no hidden opponent-data leakage.
- [ ] Inject response loss/reconnect, restart and permission changes; demonstrate exact-command reconciliation and supported persistence/recovery behavior. Current in-memory UI reconciliation and the development host do not prove durability.
- [ ] Track missing Core authentication, remote-service or persistence support as explicit external Core issues. The UI must not implement a new authority/host, claim unsupported save/resume, or invent cross-Core/midgame client conversion.

### P8 — Native Linux, performance, release and cutover

Implementation:

- [ ] Arrange a native Linux x86-64 machine, matching Unreal toolchain/runtime and rendered GPU host; build/cook/package the same client. Keep Windows bundles usable throughout development.
- [ ] Add reproducible package manifests/CI and clean-machine setup/launch documentation for both platforms, pinned dependency/runtime identity and declared asset provenance. Address intended distribution prerequisites before external release.
- [ ] Define matched baseline/Unreal workloads and hardware early; measure frame time, input latency, startup, memory and large-board/HUD behavior. Separate Core/transport delay from rendering cost and agree budgets from measurements rather than invented PASS numbers.

Verification:

- [ ] Run real packaged-client/Core action, camera/UI and cleanup/error workflows on Windows and native Linux, outside the source/editor environment. Source portability and Windows Git Bash syntax checks do not count as Linux execution.
- [ ] Close practical performance/accessibility/reliability findings and all required parity-ledger variants. Record any agreed intentional difference or remaining waiver explicitly.
- [ ] Approve a default-client switch only after the required feature/platform evidence is complete. Preserve separate profiles/session stores and rollback to compatible exact-Core client bundles; retiring Arcade is a separate decision.

### P9 — Retained presentation-reuse extension

- [ ] After P3/P6 interfaces stabilize, demonstrate shared safe tabletop presentation/composition in a separate synthetic observation host: resolved/ambiguous/stale/lost/duplicate IDs and manual correction, with explicit intent still using current Core requests.
- [ ] Label this CAP34 extension as new work beyond Python UI parity. Production computer vision/projector calibration, detailed miniature libraries/rigs/paid art and new rules/physics are outside parity prerequisites (CAP35–36).

### P10 — Source-current Core coverage beyond the Arcade milestone

This is the long-term target ledger, not a gate ahead of P1b or the thin gameplay lane. Bring an individual requirement forward when it enables the next useful interaction; do not wait for P9 to start Core extensions.

Implementation:

- [ ] Maintain the complete selected-Core public family/variant inventory, public data/service inventory and rule/content consumer obligations alongside CAP01–36. Every supported capability needs an editor, faithful automatic-result presentation, or an explicit Core/public-exposure dependency.
- [ ] Implement source-supported capabilities absent or incomplete in Arcade, including the pre-session roster/mustering, public roster disclosure and newer finite/parameterized contexts above. Unsupported Core behavior remains a Core gap; it is not a license for a private Unreal rules path.
- [ ] Diff each subsequent Core target for schema constraints, family/proposal variants, sequencing/identity/idempotency, redaction, source/resource identity, rule-consumer repairs and support-status changes. Freeze the actual target before adaptation instead of chasing a moving HEAD at runtime.
- [ ] Keep automatic rule/content support separate from UI controls: engine movement/attack/death/reserve/mission/faction effects must be reflected faithfully, not reimplemented in the client. Cross-check source/section coverage when older capability manifests/support matrices have not changed.

Verification:

- [ ] Close representative public workflows as each feature lands; expand per-family/variant and rule/content coverage incrementally without promoting envelope-only examples or unchanged manifests to gameplay acceptance.
- [ ] Verify viewer disclosure, accepted/rejected/stale/uncertain results and authoritative presentation for each adopted extension; keep exact runtime/source/data identities with results.
- [ ] Reach a declared latest-source coverage snapshot with all supported obligations implemented and verified or explicitly blocked by Core. Arcade parity alone does not close this target, and a blocked Core capability stays open until its supported public path exists.

## Capability-to-milestone coverage

Every CAP ID remains traceable to its detailed variant/source/test checklist; grouped rows below enumerate all 36 IDs without promoting unimplemented baseline behavior into shipped parity.

| Capability IDs | Coverage and target milestone |
|---|---|
| CAP01, CAP02, CAP03 | Startup, exact compatibility and sole-Core mutation authority: P1/P2; continued regression throughout. |
| CAP04 | Finite/nested/dice/ordered/confirmation families: P2 foundation, P4/P5 concrete workflows. |
| CAP05, CAP06 | Movement and placement variants: P3 geometry prerequisites, P4 editors/real outcomes. |
| CAP07, CAP08, CAP09 | Assignment/reaction/opportunity and supported progression: P2 lifecycle, P4/P5 workflows. |
| CAP10, CAP11, CAP12 | Selection/roster, supported-versus-unsupported data and input ownership: P0/P3/P5. |
| CAP13, CAP14, CAP15, CAP16, CAP17 | 3D camera, display/query/support geometry, bases, Z/facing and terrain/deployment/objectives: P0/P1/P3/P4. |
| CAP18, CAP19, CAP20, CAP21, CAP22 | Nonsnapping grid, advisory overlays, icons/fallback, local-only interaction and token/mesh equivalence: P1/P3/P6. |
| CAP23, CAP24, CAP25, CAP26, CAP27 | Composition/schema, layouts, accessibility, preference preservation and shared live/preview renderer: P6; interfaces start P2/P3. |
| CAP28 | Actual HTTP/error/uncertainty diagnostics: P2; trace/config/crash product behavior: P6. |
| CAP29, CAP30 | Viewer/actor/cache isolation and exact-Core recovery/coexistence: P2/P7/P8. Remote/spectator product support is required new work. |
| CAP31 | 44.1→tested44.3.33→selected44.5/beyond adaptation, source/inventory/copy/nullable/membership/committed-target semantics: P1c/P2/P4/P5/P10, per-variant ledger. |
| CAP32, CAP33 | Executable bundles, native Windows/Linux and measured performance: P1/P8. |
| CAP34 | Shared synthetic tabletop presentation reuse: P9, distinct from parity acceptance. |
| CAP35, CAP36 | Detailed art, new rules/gravity and production recognition exclusions: all milestones; no completion claim by omission. |

## Supported baseline versus new work and dependencies

- The baseline implements eight movement kinds, ten model-placement kinds and three assignment families. Its generic opportunity/intent tray is proposed; arbitrary roster construction, battlefield-point placement and explicit multi-variant selection are unsupported there. These are baseline gaps, not permanent target exclusions. Core-supported Cult Ambush/placement, melee and roster extensions belong to P2/P4/P5/P10 with actual public-path/exposure evidence.
- Registered controls, DTO role enums, archived plan titles and tests allowing `supported OR diagnostic` do not establish working features. Characterize inactive preference fields, registered-only measure/debug options and unconsumed standalone local-command HUD buttons before deciding whether to preserve inactive semantics or implement an explicit enhancement.
- No working remote/spectator join UI or saved-session/replay entrypoint is established by the current Python baseline inventory. These target product requirements and Core-dependent recovery work are tracked in P7, rather than misrepresented as existing parity.
- The Core development host has fixed development principals, in-memory sessions and limited remote guarantees. Preserve [Core #589](https://github.com/SobolGaming/Warhammer_40k_AI/issues/589) port-ownership limits and [Core #590](https://github.com/SobolGaming/Warhammer_40k_AI/issues/590) responsiveness evidence; the original 30-second failure remains a failure despite a separate successful longer diagnostic. Show actual HTTP status and any missing diagnostic fidelity.
- Changes to a tested runtime pin require explicit compatibility/inventory updates. Fetch and compare newer Core source without editing/resetting the shared checkout; do not silently upgrade the running client or relabel old results. Latest Core source support is the goal, while every actual adoption remains an exact, staged, tested snapshot. Routine implementation in an agreed bounded slice does not require repeated approval.

## Definition of feature-parity completion

- [ ] Every supported baseline family/variant, active preference/HUD behavior and intentional redesign has an implemented, user-operable Unreal equivalent with linked acceptance evidence; unsupported/inactive baseline behavior is honestly preserved or explicitly dispositioned.
- [ ] All required target product modes, viewer privacy, exact-Core continuity, Windows and native Linux packages have applicable real runtime evidence. Missing external Core capability or a missing Linux host stays open, not silently waived into PASS.
- [ ] Positive, rejected, stale, cancelled, incompatible and uncertain outcomes are exercised; profiles/original artifacts are preserved and local presentation never becomes a second rules path.
- [ ] Packaging, clean-machine startup, diagnostics/redaction, accessibility and measured performance meet the recorded release criteria. Independent reviews and owner acceptance cover the final scope before cutover.

This document can be complete as a development roadmap while these implementation and verification checkboxes remain open. Closing a bounded milestone PR does not close full feature parity.

## Definition of the ultimate latest-Core target

- [ ] The initial Arcade milestone above is complete, and every supported capability of the explicitly selected current Core snapshot is mapped to its public editor, public data/service use, faithful automatic presentation or unresolved Core exposure gap.
- [ ] All supported mapped obligations have user-operable implementation and appropriate runtime evidence across required viewers/platforms. No capability is excluded merely because Arcade lacked it; Core-unsupported or unexposed obligations remain explicit open dependencies.
- [ ] The current tested source/runtime/data identities and next development candidate are clear, with a repeatable staged update process. New Core work can extend the backlog without invalidating or rewriting previous exact-Core results.
