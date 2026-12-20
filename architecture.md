# Architecture

This repository is a C++ Unreal Engine 5.8 presentation client for the separately maintained Python rules Core. It displays authenticated projections and collects player intent; **Core alone validates rules and changes authoritative game state**.

This guide describes the source tree and current component boundaries. The [canonical migration plan](docs/plans/unreal-migration-plan.md) owns scope, priorities and implementation/verification status. P1b completed bounded Windows build, affected-source review, non-visible checks and visible packaged Managed/Attach workflows for typed decision presentation/invalidation, immediate-submission labels and focus guidance. These results cover the limited setup-choice preview. Use the [README](README.md) for commands and the [evidence index](docs/plans/README.md) for exact results and remaining limits.

P1c completed explicit selected44.5 protocol/runtime adoption with a narrow typed public-roster seam. The [native results](docs/plans/evidence/2026-10-24-p1c-core-adoption.md) cover the affected build, focused tests, real Managed/Attach setup workflow and repaired preparation recipe. Fresh CODE/REQ SOURCE reviews passed separately at a31f64f. This adds no roster editor or new rendered/Linux result.

P4-SC1 retains [Core 49.3.0](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md) for the existing preview, including the public roster added by [PR #10](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/10), merged as `674e9e1`. The [P3c verification guide](docs/development/p3c-manual-testing.md) covers both launch modes and a position with five placed models. The [canonical plan](docs/plans/unreal-migration-plan.md) records the tested package and results. The earlier [P2c rendered checks](docs/plans/evidence/2026-11-16-p2c-visible.json) remain specific to Core 46.

## Repository map

```text
WarhammerClient.uproject             Runtime module and enabled engine plugins
Source/
  WarhammerClient.Target.cs          Ordinary standalone Game target
  WarhammerClientEditor.Target.cs    Ordinary Editor development target
  WarhammerClientE04A*.Target.cs      Dedicated historical proof targets
  WarhammerClient/
    WarhammerClient.Build.cs         Module dependencies and build-time guards
    Public/                         Reflected public GameMode declaration
    Private/
      WarhammerClient.cpp           Primary game-module registration
      WarhammerClientGameMode.cpp   Live Slate UI, world presentation and lifecycle
      LiveCore/                     HTTP/session state, protocol, runtime data, camera
      Migration/                    Contract/geometry/input helpers and proof GameMode
      Tests/                        Geometry, camera and boundary automation tests
Config/                             Startup map/GameMode, platform and packaging settings
Content/RuntimeData/Core/<revision>/ Pinned development input and provenance
Plugins/E04ProfileProof/             Opt-in profile/parser proof modules
scripts/                            User launchers, Core ownership and development tools
  migration/                        Historical bounded migration proof tooling
tests/migration/                    Script tests and versioned reference fixtures
docs/development/                   Setup and Core runtime instructions
docs/plans/                         Canonical plan, supporting research and public evidence
.local/                             Ignored local runtimes, experiments and private evidence
```

`Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` and IDE output are generated and ignored. Authored `Source/`, `Config/`, `Content/` and `Plugins/` are tracked. A runnable package is generated output, not a second source tree.

The [separate 49.4.0 development host](docs/development/p10-core494-runtime.md) is available to the Windows preparation and server scripts with `-CoreVersion 49.4.0`. The opt-in profile pins `743670faed17002c2dfbb846c682e4aa34f8c23e` in `.local/core-source-49.4.0` and `.local/core-49.4.0`. Managed verifies the build and all 3,512 resources. Attach verifies catalog health only. The client and delayed spectator still use 49.3.0.

The [Warhammer_40k_AI](../Warhammer_40k_AI/) checkout stays at `5f509724da25a2f6ded0c2739a8e7c84bdf59c91` for the historical 44.3.33 preview. [Preparation](scripts/Prepare-CoreDevelopmentRuntime.ps1) clones the selected Git object into `.local/core-source-49.3.0` and installs a separate Python environment at `.local/core-49.3.0`. The [runtime profiles](scripts/CoreRuntimeProfile.ps1) default to commit `c343c5b43614dfe6b2c42a50818c38dbdf8d98d1` and retain independent 46.0.0, 44.5.0 and 44.3.33 identities. The [Core 46 delta](docs/plans/research/2026-11-16-core-46-reference.md) and [44.5 capability inventory](docs/plans/research/2026-10-24-latest-core-capabilities.md) preserve earlier scope.

[Warhammer_40k_UI_arcade](../Warhammer_40k_UI_arcade/) at `5088c1c49dcaff29eb59fb64b3063d30214dde73` provides the Python UI parity baseline. The longer-term goal covers the selected Core’s full public interface and presentation of automatic rule outcomes. Neither sibling requires edits for client development.

## Components and authority

```mermaid
flowchart LR
    User[Player]
    subgraph Unreal[Unreal client process]
        Panel[Slate session and choices panel]
        Draft[Ground placements or ordered movement paths for one unit]
        Surface[Slate board input surface]
        Session[FLiveCoreSession and LiveCoreProtocol]
        State[Viewer-scoped state, roster subset and decision status]
        Scene[FLiveCoreScene and world actors]
        Camera[FTabletopCamera]
        Data[Pinned JSON loader and secure private seed]
        Policy[Local FInputPolicy]
    end
    subgraph External[Separate Python process]
        Host[Existing development HTTP host]
        Core[Authoritative rules and session state]
        Host --> Core
    end
    User --> Panel
    User --> Surface
    Panel -->|Review, edit, cancel| Draft
    Draft -->|Advisory markers| Scene
    Panel -->|Explicit create, reopen, handoff/Ready, choice, confirm placement, refresh, reconcile| Session
    Data -->|Development create input| Session
    Session -->|Public HTTP requests| Host
    Host -->|Receipts and player projection| Session
    Session -->|Validated update| State
    State --> Panel
    State --> Scene
    Surface --> Policy
    Policy -->|Local navigation effects only| Camera
    Camera --> Scene
```

The live client creates as **player-a** and opens an existing session as A by default. [Open as B](docs/development/p2-open-as-b.md) starts with **player-b**. Both support local handoff over a loopback `http://127.0.0.1:<port>` endpoint. Admin credentials are used for catalog/create/start operations; displayed state, placements and finite choices come from the player projection. Remote participants, a full spectator view, general session selection and complete gameplay remain open.

### Delayed session status

[P7-WATCH1](docs/development/p7-delayed-status.md) uses a distinct Windows Attach mode and the development registry’s delayed spectator principal. The launcher probes the trusted Core 49.3.0 catalog, isolates the child from administrator and player credentials and restores the parent environment. Both observer paths pass `-HttpNoProxy=127.0.0.1` and verify Unreal’s loopback exemption before dispatch. The dedicated observer and native observer test limit Unreal’s LogHttp to errors or stricter from the first real request until process exit. This keeps private URLs out of connection and timeout warnings, including during teardown. Leave HTTP tracing off. The observer requests metadata for a known session ID and displays a limited set of validated fields. It does not request a player projection or issue game commands. The HTTP stack can follow redirects automatically. The client checks the effective URL before displaying results. Use only the trusted local development service. [Core #870](https://github.com/SobolGaming/Warhammer_40k_AI/issues/870) tracks the visibility contract for a future board view.

### Session, HTTP and protocol

[LiveCoreSession.h](Source/WarhammerClient/Private/LiveCore/LiveCoreSession.h) defines the presentation DTOs and `FLiveCoreSession`. [LiveCoreSession.cpp](Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp) contains two related layers:

| Layer | Responsibility |
|---|---|
| `LiveCoreProtocol` | Validate the supported endpoint, metadata/build/contract identity, exact revisions, receipts and viewer-scoped projections; construct public command envelopes. |
| `FLiveCoreSession` | Serialize asynchronous HTTP operations, retain command identity, manage busy/unknown/error state and publish `OnChanged` on the game thread. |
| `FLiveCoreState` | Hold the current viewer's offered choices, typed decision presentation, board/terrain/objective/placed-model DTOs, known outcome and applied projection identity. It is a presentation snapshot, not a game rules model. |

The live client explicitly selects the current profile of [Migration/CoreBoundaryEvidence](Source/WarhammerClient/Private/Migration/CoreBoundaryEvidence.h) for strict JSON, revision and receipt handling. Historical E01 callers retain their original default. Live metadata must match the exact external contract `49.3.0` and [runtime fingerprint](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/_engine_build_manifest.json). The [fixed sample ID](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/README.md#L101-L104) in published examples is unsuitable for a live session.

The external version and individual schema versions advance independently. Authenticated creation uses `session-create-v6-numerical-identity`. Metadata and command outcomes use the v47 schema family. Command envelopes stay at v3, projections at v10, GameView at v14, decision requests at v6 and error envelopes at v2. Later editors must use the public choices and aliases issued to the current viewer.

Only one request is active at a time. HTTP completion is delivered on the game thread, and weak callbacks plus generation/request checks discard obsolete completions after shutdown. Credentials stay in memory/environment and are not rendered or written into command logs. Current reads have a 30-second request timeout and mutations 120 seconds; these are transport budgets, not a Core responsiveness guarantee. Response decoding/parsing rejects unsupported or incompatible content rather than inventing state.

`SessionRevision` and `ProjectionRevision` carry the current authenticated viewer namespace. Player revisions count visible events: a committed receipt can jump by several events or leave the count unchanged; administrator command-boundary revisions and another player's counts are separate. First player load after administrator start and handoff after another player's view establish a fresh same-viewer baseline. The client copies issued request/option/entity aliases and never reconstructs them or compares revision values across viewers. `ProjectionRevision` changes only after a validated projection; `ProjectionVersion` is a local delivery counter, including a same-revision refresh. The scene uses that delivery counter; a receipt alone never pretends new geometry arrived. Player `last_activity_at` is null. HTTP cursors remain opaque viewer-bound tokens.

`ELiveCoreDecisionPresentation` separates unavailable data, no pending decision, a hidden placeholder, an unsupported parameterized editor, another actor, an unsupported actor, own finite options and supported deployment, redeployment, Scout movement, Scout reserve setup, Normal Move, Advance, Deep Strike, Strategic Reserves, Tactical, Combat or Rapid Disembark, Normal shooting or optional Fire Overwatch offers. Empty finite inventories stay distinct from no pending decision. Only the current authenticated player receives submission controls for their supported requests. Hidden placeholders yield no actor, request identity or options for display. `InvalidateDecisionPresentation` clears the ground, shooting and Overwatch offers, local options, request identity and type together before refresh, on dispatch and on unknown completion or projection-parse failure; it preserves the separately retained command and authoritative revision. A valid atomic snapshot restores the current presentation. These are UI states, not inferred legality or permission to fetch another viewer's data.

### Public army roster seam

The selected player projection may include `public_army_rosters` with the same typed public structure introduced in 44.5; emitted runtime/entity IDs now use Core's viewer namespace. `FLiveCorePublicArmyRoster` retains a typed subset: issued army/player/faction/detachment/unit-selection IDs, Warlord/Enhancement bearer profile and one-based model index/source IDs, and disclosed attachment/cargo selection IDs. No arbitrary JSON or private configuration is retained. Absent inventory is unavailable; present empty inventory is available and empty. Null attachment/cargo fields stay undisclosed rather than being replaced with guessed empty declarations. A new accepted snapshot clears prior rows/disclosure before replacement; malformed supported fields reject the snapshot atomically after authenticated viewer validation.

[Ranger reaction](docs/development/p4-ranger-reaction.md) distinguishes the current turn from the viewer entitled to answer. The client verifies the Ranger ability, trigger, placement, allowance and both supplied payloads before labeling a finite choice. Commands reuse the current option ID. A fresh projection independently describes the pending path. Core 49.3.0 names it `surge_move` with `movement_mode` inside the triggered movement descriptor. In the shared ground editor, the [model ID](docs/development/p3-ground-model-ids.md) occupies a full line below the row number and pick button. Slate may wrap within an unbroken identifier. In a scrolled review the final row can shift vertically. The ground editor keeps Confirm outside the Review button’s horizontal span and consumes double clicks on the new Edit and Confirm buttons. The same issued string identifies the row in review and on the wire. The [Ranger editor](docs/development/p4-ranger-path.md) binds the same-viewer board and allowance to a direct path for each of up to five placed members. Its payload omits the descriptor’s mode. Unsupported paths remain read-only. The integration verifier compares viewer-local request and result links across the three public events and checks both model maps and CP ledgers.

[Board hover](docs/development/p3-board-hover.md) shares the click ray and exact model picker. The camera surface displays a temporary readout that ignores pointer input. It has no access to gameplay commands through the hover state. Viewer, delivery and model checks prevent showing a stale record. Session changes and camera cancellation clear the readout independently of the selected model. [Objective hover](docs/development/p3-objective-hover.md) uses the same ray when there is no model hit. The marker card shows Core’s public identity, role, position and diameter. It leaves clicks and scoring unchanged.

[Battle Focus](docs/development/p4-battle-focus.md) uses the finite movement grant options from the current player’s projection. The grant, quoted effects and pending path share the original movement action. Core accounts for the Battle Focus token separately from command points. This check uses a disposable development catalog combining the two published catalogs with reduced rosters. It makes no tournament legality claim.

[Flitting Shadows paths](docs/development/p4-flitting-shadows.md) reuse the ground editor for five Rangers with a verified Normal Move grant. Review the models together. Submit only the path witness against the current request. The grant remains part of Core’s request context.

[Swift as the Wind](docs/development/p4-swift-as-the-wind.md) uses the same editor. Bind exactly one selected grant and its original action to the current five-model offer. The UI displays the issued effect and never computes movement legality. A new board, changed grant or fresh delivery invalidates the earlier preview.

[Board grid](docs/development/p3-board-grid.md) uses the same public bounds and world transform as the table. One transient instanced mesh draws interior lines. It has no collision, picking or camera framing role. The scene owns the spacing and checks the rendered session, viewer and delivery before use. A change notification removes the batch. At distant or shallow camera angles the scene hides lines when the spacing at focus falls below three pixels.

[Deployment zones](Source/WarhammerClient/Private/LiveCore/LiveCoreZones.cpp) use only the current player's public battlefield projection. The session reader retains both owners' rectangles together when each has one axis-aligned polygon without cutouts. Missing or unsupported geometry disables the display. The independent Session toggle starts off. Two transient mesh batches draw inside the supplied boundaries using the same colors as the player key. They have no role in picking, camera framing or placement validation. The scene clears both on any session change or teardown.

[Roster focus](docs/development/p3-roster-focus.md) derives placed units separately from the current viewer’s board. LiveCoreInspection groups exact public owner and current unit identities for ordinary placements. It validates the model membership and delivery before selecting a representative. The Roster tab and wide inspector share the scene selection, with the current issued option supplying action focus. Refresh, handoff and invalidation discard the old rows. The original army disclosures stay independent of placement.

P3a adds [LiveCoreRosterPresentation](Source/WarhammerClient/Private/LiveCore/LiveCoreRosterPresentation.h), a pure read-only text builder over this existing DTO. The Slate panel places its wrapped summary after the action controls in the existing scrollbox. Unhandled left clicks on panel text/background focus the panel, so read-only roster clicks take keyboard ownership from the board; interactive children retain their normal handlers. It reads the current state on every text evaluation, including invalidation without a changed projection version; no outgoing roster string is cached. Busy/UNKNOWN, unavailable projection, handoff and detach suppress prior identities. Disclosure flags govern whether stored attachment/cargo arrays may be rendered. The helper has no Core, HTTP, catalog, session mutation or camera dependency. P3a native/SOURCE and required graphical checks passed within the canonical finite checklist; [visible results](docs/plans/evidence/2026-11-16-p3a-visible.json) record actual scrolling, focus, viewer disclosure, failure/reopen and normal ownership cleanup. PR #10 merged as `674e9e1`. Broader P3 and Linux checks remain open.

The summary labels original selections and supplied IDs rather than current battlefield formations or invented names. It is not a roster editor or completed physical-instance join. Points/options/detailed compositions, catalog-name resolution, broader picking and selected-entity synchronization remain P2–P5 work. Coherency casualty and source-reposition choices still need the appropriate public-request editor in P4; Core determines legal offers, validates and applies the player-selected removal; the client only collects the public choice. The panel handles finite choices and the ground editors below.

### Create, submit and refresh

Startup creates the UI and camera but makes no automatic session. **Connect / create session** is an explicit operation; invalid endpoint input cannot fall back to a previous endpoint.

```mermaid
sequenceDiagram
    actor Player
    participant UI as Slate panel
    participant Session as FLiveCoreSession
    participant Data as Runtime data loader
    participant Core as Python Core HTTP host
    participant Scene as Live scene
    Player->>UI: Connect / create session
    UI->>Session: CreateAndStart(endpoint)
    Session->>Core: GET /rules-catalog (admin)
    Core-->>Session: Authenticated catalog response
    Session->>Data: Read pinned session-create JSON
    Data-->>Session: Authenticated v6 payload with numerical identity and fresh private seed
    Session->>Core: POST /sessions (fresh game ID and private seed)
    Core-->>Session: Created session with v47 administrator metadata
    Session->>Core: POST /sessions/{id}/commands (start)
    Core-->>Session: Validated v47 administrator start receipt
    Session->>Core: GET /sessions/{id}/projection (player-a)
    Core-->>Session: Player-scoped revision, aliases and options
    Session-->>UI: OnChanged
    Session-->>Scene: Applied projection version
    Player->>UI: Press Submit now for an offered option
    UI->>Session: Submit original option ID
    Session->>Session: Invalidate local decision controls
    Session->>Core: POST exact command envelope and revision
    alt Known receipt with authoritative outcome flags
        Core-->>Session: Accepted or rejected recorded outcome
        Session->>Core: GET player projection
        Core-->>Session: Authoritative refreshed state
        Session-->>UI: Outcome, revision and diagnostics
        Session-->>Scene: Applied projection version
    else Missing, incomplete or flagless outcome
        Session-->>UI: UNKNOWN, new mutations disabled
        Note over UI,Session: Explicit reconcile resends the same retained command bytes and ID
    end
```

The initial action `select_secondary_missions` is a finite setup choice. P1b labels each button **Submit now: …** because clicking dispatches immediately without a second confirmation step. A current offered option's original request/option IDs and revision are preserved. The client never creates a legal choice or a movement witness merely to satisfy its UI. Typed rejection diagnostics retain their authenticated Core codes and nullable fields or unsupported reason code; generic/no-detail branches retain the explicit fidelity gap. No raw engine object or invented violation is exposed. HTTP422 error envelopes are uncommitted and differ from recorded-invalid command outcomes; HTTP status alone does not choose the branch. Known rejection diagnostics remain distinct from transient projection-read errors. A failed refresh clears actionable options and request presentation; stale choices are not re-enabled.

An uncertain command retains its exact envelope, ID and credential/viewer scope for explicit reconciliation. A matching journalled response is the original receipt and can precede the latest projection; it does not authorize replacing newer applied geometry with historical state. Reconcile that command, then read the current same-viewer projection. **Uncertain session creation is different:** the create operation has no retry identity in this client, so it blocks automatic retry/recreation. HTTP status and available Core messages remain visible; a timeout or generic error envelope is not treated as proof of rollback.

### Open an existing active session

`OpenExistingSession(endpoint, sessionId, playerId)` is a separate read path. Only the two local player identities are supported. The default is A. An explicit B open starts with B’s credentials. The launcher separately checks the catalog with administrator credentials before starting the client. It validates the loopback endpoint and bounded path-token ID before credential access/HTTP, uses the chosen player credential, reads player-scoped metadata at `GET /sessions/{id}`, then reads that player's projection. `ReadExistingSession` binds exact selected Core/schema, requested ID, supported lifecycle, nonnegative revision and the complete current player visibility policy. Creation's administrator/revision0 parser remains strict and separate. Projection revision may advance concurrently but cannot precede the metadata minimum from that same player read. Administrator start and other-player revisions are not that minimum.

The method rejects busy, stopped, already attached or UNKNOWN/pending-command state and never discards uncertain commands. A fresh open clears derived state; an invalid read cannot publish invented scene/options. No POST/start/reset/gameplay request is sent by opening. Core may touch read-side activity timestamps, so this is gameplay/revision invariance rather than byte-identical server metadata. The Slate ID field is editable before attachment and remains read-only/selectable afterward for ordinary copying; Open uses the same guarded session method. Local accepted-action count begins at0 in a fresh client.

Cross-client reopen requires a separately kept-alive Core with client Attach mode. A Managed client stops its in-memory host on exit. Reopening does not restore a lost uncertain-command envelope, provide durable persistence or add session listing/new-principal joining. Those remain later slices. The canonical plan's P2A-V1/V2 passed [actual visible control/input/error checks](docs/plans/evidence/2026-10-24-p2a-visible.md) at source20600a5; native protocol checks separately establish the two player GETs and unchanged gameplay revision.

### Completed games

[P5-END3](docs/development/p5-game-complete.md) pairs terminal metadata with a completed player projection. Core must supply a `game_complete` result for the same game, session, viewer, round, visible revision and projection hash. Only a valid pair can publish `GameComplete`. Core’s final VP rows and declared outcome replace the running balances on the HUD. The client does not calculate scoring caps. A completed board cannot dispatch gameplay commands.

When a projection first reports completion after an active read, hold it privately until the same viewer’s metadata confirms it. Refresh on a completed game re-reads both responses. Handoff clears the result and fetches an independent pair after Ready. Each player has a separate revision sequence. A failed read never authorizes a stale action.

### Local two-player handoff

P2b introduces an explicit viewer binding for the two fixed development players. The session layer validates metadata, projection, decision actor, own-mission extraction and command-outcome scope against the expected player. It never accepts an arbitrary returned viewer or uses administrator projection data as a fallback. Creation and ordinary known-ID opening retain their player-a defaults.

`CanBeginPlayerHandoff`/`BeginPlayerHandoff` refuse busy, UNKNOWN or retained-command state. Begin retains only endpoint/session continuation privately, advances the callback generation, clears the old public state and credentials, and identifies the other fixed player as the pending target. It performs no HTTP. The scene destroys board actors, clears cached presentation identity/navigation and releases camera capture; an opaque Slate privacy screen covers the world area and the panel clears the ID/mission/options/outcome/error display. No target projection is fetched before Ready.

`ContinuePlayerHandoff` reads the target's separate environment credential and performs the existing player metadata/projection GETs for that same session. Wrong scope, failed reads and malformed projections keep the display hidden and retryable. Only a validated target projection removes the privacy screen. Local accepted-action count starts at0 in each newly loaded view; it is not the session's total action count. Old callbacks cannot republish an earlier viewer generation.

The existing launchers supply player-a and player-b through distinct environment variables, independently of administrator lifecycle credentials. The development registry already supplies both principals through existing public routes; no join endpoint or Core implementation is added. This remains local convenience on a trusted host, rather than human login, arbitrary role selection, remote/spectator UI or durable recovery. P2B-V1/V2 passed for their historical44.5 candidate; the owner subsequently reported the manual repeat passed and PR #8 merged. Core 46 passed its own P2C-V1/V2 rendered criteria; the [complete manual guide](docs/development/p2c-manual-testing.md) and actual results are mirrored in PR #9. Describing the source does not transfer those old observations.

## Unreal startup, UI and world presentation

[WarhammerClient.cpp](Source/WarhammerClient/Private/WarhammerClient.cpp) registers the runtime module. [DefaultEngine.ini](Config/DefaultEngine.ini) selects `/Engine/Maps/Entry` and `AWarhammerClientGameMode`; the project currently has no authored gameplay map dependency.

[WarhammerClientGameMode.cpp](Source/WarhammerClient/Private/WarhammerClientGameMode.cpp) owns `FLiveCoreScene`. Session lifetime is world/GameMode-scoped, not a GameInstance subsystem that survives level travel. The live UI is C++ Slate rather than an implemented UMG/Blueprint application layer:


- `BeginPlay` initializes the session object, required meshes/material, transient camera and light. Tick attaches the Slate overlay when the viewport/controller is available.
- The attached game viewport broadcasts `OnCloseRequested` before UE 5.8 drops its scene viewport reference. The client drains queued Slate draws here so the render thread can release any temporary references while the game thread still owns the viewport. The captureless callback runs only on close. Scene shutdown removes it through a weak reference to the subscribed viewport client.
- `SLiveCorePanel` contains endpoint, create, known-session ID/Open, typed decision explanations, immediate-submit options, the deployment editor, outcome/errors, refresh, reconcile and Frame board controls. The board occupies a separate hit-testable camera surface beside the panel.
- `Changed` rebuilds presentation actors only for a newly applied session/projection delivery. The board is a flat display mesh; real terrain polygon boundaries are thin raised outlines; objectives and placed models use discs. These meshes have no gameplay collision and do not define legality.
- Core coordinates are inches. `DisplayPoint` recenters the board, converts to centimetres and reverses the table Y axis for Unreal display. Models without authoritative poses stay absent; no deployment position is fabricated.
- Teardown unbinds session/application callbacks, detaches widgets before freeing their scene, cancels active HTTP, releases owned input and destroys transient actors. Mesh/material references are held strongly while the scene needs them.

The renderer loads `/Engine/BasicShapes/Cube`, `Cylinder` and `BasicShapeMaterial`; the material must expose its `Color` parameter. These are explicit package resources, not imported miniature art. The current board is an advisory rendering of a narrow DTO subset, not complete terrain/line-of-sight or gameplay visualization.

### Live battlefield HUD

The [built-in live layout](docs/development/p6-live-hud.md) splits the action controls from the inspector so inspection cannot move the submit controls. [LiveCoreHudLayout](Source/WarhammerClient/Private/LiveCore/LiveCoreHudLayout.h) derives a scale relative to the outer viewport and switches to a separate right inspector and public roster at 1,320 logical units. Smaller windows keep the roster tab and move the inspector below the camera. Header and footer expose the current player, phase, mission, revision, HTTP result and accepted action count. The session tab retains full detail. Session and decision data still come from the viewer’s snapshot. During handoff the content collapses behind an opaque Ready screen and local page selection resets.

The viewport owns the camera. The arranged central widget supplies screen bounds through the root transform. Pan scale includes the nested DPI scaler. The action and roster scroll boxes consume wheel input separately. Profile loading, editable layouts, another preset and preview export are separate work.

### Movement unit focus

For [Movement unit selection](docs/development/p3-movement-focus.md), Core’s finite options disclose an instance ID, component list, model list and location. Treat the label as display text. The optional typed details on a choice require an exact match to the active player’s public projection. A missing or unsupported join leaves a plain finite choice. There is no roster-selection lookup or synthetic position for absent models.

[Inspection](Source/WarhammerClient/Private/LiveCore/LiveCoreInspection.cpp) maps placed model indices to the current option and back using case-sensitive membership. Inspecting one token preserves its individual readout and highlights all verified members. Showing a unit from the list keeps the current member when possible, otherwise it inspects the first issued member. An unlisted model still supports ordinary inspection. Local highlighting has no session mutation or HTTP dependency. Rebuilding the controls invalidates old button callbacks even at the same revision. A separate immediate-submit button copies the current option ID before dispatch.

### Shooting unit focus

[Selecting a shooter](docs/development/p5-shooting-selection.md) reuses the two-way local highlight. An ordinary Shooting option provides a unit ID alone. Require the exact own finite entity request in the Shooting phase and the exact unit payload. Use only same-viewer placed rows from this snapshot whose rules unit and physical unit match. Unsupported groups and phase completion stay plain finite choices. Identify completion by its exact option ID anywhere in the issued order. The candidate list must agree with the option order. Selection and shooting type use separate immediate submissions. Clear focus on a new projection or handoff. Never derive targets or shot outcomes on the client.

[Ordered Retreat](docs/development/p4-ordered-retreat.md) keeps the issued Fall Back mode separate from the movement mode. A confirmed path is bound to the exact current proposal, single mover and board. A refresh discards the review. Core owns movement legality and any follow-up reaction. [Desperate Escape](docs/development/p4-desperate-escape.md) shares this editor. The option, proposal context and outgoing mode must agree with the exact variant in each issued decision. Only refreshed player data supplies movement and remaining wounds. The test verifier checks public hazard events separately from the client.

[End of turn scoring order](docs/development/p5-score-order.md) gives the two public missions readable labels after checking the boundary, active cards, participant identities and both options. Each button sends the unchanged Core choice. The separate test verifier checks both public histories and the victory point ledgers. The [HUD](docs/development/p5-public-points.md) reads both totals per participant from the two public ledgers. The balances belong to one viewer, session, revision and projection version. Missing or ambiguous data hides the line. No local score calculation enters the HUD.

[Counteroffensive diagnostic](docs/development/p5-counteroffensive.md) checks the acting player, eligible unit, completed activation, catalog and reaction window before offering a diagnostic decline. It shares the Fire Overwatch decline command and repeat prevention. The UI shows the actual HTTP failure. Only Core can resume the interrupted Fight.

[Paid invulnerable save](docs/development/p5-melee-save.md) matches A’s accepted Command Re-roll to the current viewer’s public events and next decision. Reuse the single bounded read for transient results. Missing or conflicting evidence suppresses the result. A handoff or refresh clears it even if a read is still in flight.

[Return attack and ongoing Consolidation](docs/development/p5-return-fight.md) distinguishes the active player from the fighter who can answer. A's Remaining Combats activation and the reversed attacker and target are bound to public engagement and the issued effective profile counts. Ongoing Consolidation binds both survivors and the current actor. Each explicit Stay uses the existing review and confirmation path without a drawn route. No status, wound penalty or turn transition is derived in the client.

[Consolidate in place](docs/development/p4-fight-consolidate.md) reuses the reviewed movement choice for an explicit Stay. Bind the current survivor, destroyed enemy and objective layout to the offer. This narrow path takes no coordinate rows and sends only the five movement identity fields. Reject a path, a target or a mode on that response. Core owns the resulting Fight progression.

[Defender saves and damage](docs/development/p5-melee-damage.md) joins placed battle models to the current viewer’s public unit and model display rows by exact IDs. Omit counts if an identity, visibility or value check fails. Removed models have no selectable token even when Core preserves the historical pose. The inspector only presents the current projection. It does not apply damage or reconstruct hidden model state.

[Melee wound re-roll](docs/development/p5-melee-reroll.md) uses B’s committed event range to match the paid action, CP debit, replacement and resolved wound when A is offered an invulnerable save. Show the outcome to B until the next refresh or handoff. In this window the acting and active player remain B. The request, die, priority, eligible player, paid controller and defender all belong to A. Never use the active player to authorize a submission.

[Hit result and wound offer](docs/development/p5-fight-wound.md) binds a declined hit to the immediate next hit or wound offer for B. Read at most one exact page of the same viewer’s public history. A hit decline permits a four-event transition. Existing attack-count, Charge and Battle-shock readers retain their six-event minimum. Keep outcome flags from Core in the transient HUD and clear them on the next session change. Failed or ambiguous reads omit the result.

[Melee hit roll](docs/development/p5-melee-hit-roll.md) shares the Command Re-roll window checks with Charge and attack count. The single-die descriptor uses Core’s runtime type `attack_sequence.hit` and the catalog class `hit_roll`. Match the current window and both legal actions. Never infer roll identity from the displayed face.

[Melee declaration](docs/development/p5-melee-declaration.md) shares the allocation interaction check with Shooting. The melee editor binds the chosen profile to the current immutable offer, the one physical weapon, the activation and the only engaged target. It sends the effective fixed count supplied by Core, which may differ from the printed weapon value. The live verifier checks both players’ histories through the first Command Re-roll window or an earlier Frenzied Resilience window for the target.

[Frenzied Resilience](docs/development/p5-frenzied-resilience.md) shares the Warband catalog checks with Hack and Slash. The current target window binds one placed defender and the opposing attacker. Only a matching public effect and timing supply the custom summary. Unknown combinations retain the generic issued choices. The window does not identify the weapon profile. The separate test verifier checks the preceding Sweep, payment and first hit offer in both histories.

[Apoplectic Clarity](docs/development/p5-selected-fighter.md) uses the selected fighter’s activation and timing context on the current projection. Distinguish its optional modifier permission from the earlier melee AP effect. Verify the activation request and result IDs against both histories in the live fixture. The client neither calculates nor applies modifiers.

[Fight activation](docs/development/p5-fight-activation.md) connects the current normal Fights First option to a visible model through its issued eligibility context and unit identity. The option ID can differ from the unit ID. Use the former for submission and the projected member for local focus. Other Fight activations retain the generic finite controls.

[Fight stratagem](docs/development/p5-fight-stratagem.md) recognizes B’s first Fights First opportunity on the two-model board. Compare the exact issued contexts, target, cost and phase-long melee modifier before adding the Hack and Slash summary. Keep unfamiliar choices generic. Submit only the chosen option ID and let Core handle spending and activation order.

[Pile In](docs/development/p4-fight-pile-in.md) shares the direct path editor with Charge. Bind the offer to the acting viewer even during the opponent’s turn. Require one placed model per side, one issued enemy and an unchanged battlefield. Freeze the projected start and one destination on review. Staying requires a separate explicit review and confirmation. Send only the five common fields for Stay and include both the enemy and path for a move. Core decides legality.

[Battle-shock result](docs/development/p5-battle-shock-result.md) uses the accepted command’s visible event range and the digest of A’s next ability request. Only B’s recognized round-one selection can trigger the additional lookup. Bind the selection, roll and both resolution records to the precise effect. Inconsistent or unavailable history omits the result and leaves the command accepted. Keep no result on refresh or handoff.

[Fight start](docs/development/p5-fight-start.md) binds a unit-level catalog choice to the acting viewer, source, target and forced-test effect. Turn ownership and decision ownership can differ. The ability summary requires one coherent target and the issued -1 modifier. Both immediate commands remain Core’s original finite options. Core resolves the roll and any status change.

[Crushing Impact](docs/development/p5-crushing-impact.md) annotates one finite after-move choice. Bind the authenticated player, source, trigger, catalog, descriptor, target binding and effect selection to the public models. Show only the base price. Preserve both issued options and leave final costs and effects to Core. Losing the annotation does not disable the ordinary finite controls.

[Missed Charge](docs/development/p5-charge-miss.md) shares the bounded event lookup below. Limit the GET to the difference between the verified viewer revisions and reject any later events or additional page. Retain the exact request digest for a declined initial Charge re-roll. Require the same actor’s accepted checkpoint and their next projection showing the other player’s Movement decision. Match the recorded pass, timing window, original roll, duplicate resolution and no-move events, empty reachability and next request. Only display the charger, two faces, total and no-move result for this unmodified ground roll. Core determines whether movement is possible. A missing or conflicting history leaves the next view usable without an annotation. Refresh and handoff clear it.

[Charge Move](docs/development/p4-charge-move.md) reuses the live deployment editor for one ordinary ground model and one committed target. Match the public path descriptor, active Charge phase, selection, dice, limit, current models and both proposal copies. Keep the target, support geometry and proposal digest with the draft. Centered rectangular previews use the model’s dimensions and the edited final facing. Serialize the committed unit ID alongside the path witness. Only a fresh Core view updates authoritative tokens. Local cancellation leaves the decision pending.

[Charge target selection](docs/development/p5-charge-target.md) annotates an existing finite offer only for the matching player. Bind the two option contexts to the request, compare roll and target authority, and resolve charger and enemy ownership from this projection. Request IDs and action IDs have separate viewer mappings. Preserve the original option labels and IDs and discard the annotation on refresh, handoff or submission.

[Charge roll](docs/development/p5-charge-roll.md) shares the initial 2D6 and Command Re-roll validation with shooting. Match the specific phase, roll type, action or attack scope, both dice, legal action copies and CP cost. Only annotate the active player’s matching offer. Reuse the original options for submission, preserve generic finite controls for other shapes and invalidate both summaries with their projection. Only shooting exposes a private attack-die choice. Core resolves Charge re-rolls as a pair.

[Charge unit selection](docs/development/p5-charge-selection.md) reuses the movement and shooting focus path. Only annotate ordinary ground choices with a matching battle context, unit eligibility, completion set and unambiguous live membership in the current player projection. Use the issued candidate order for both focus directions. Discard the mapping when the view changes. Flight and interrupted offers retain Core’s finite commands. The client computes no targets or range.

[Attack roll result](docs/development/p5-attack-outcome.md) follows a supported re-roll through the finite command path. Keep a digest of the offered request, the selected ID and position with the exact pending command. On a committed acceptance, bind the player checkpoint to the next validated projection. Before publishing the next controls, allow one optional player GET of at most 500 events, with a five-second timeout. [The event reader](Source/WarhammerClient/Private/LiveCore/LiveCoreAttackOutcome.h) checks the range, selection, roll and next decision. Copy only the position, faces, total and single Core attack count into the HUD. Failure omits the summary while preserving the command outcome and new controls. Invalidation clears the summary. No retry or event cache is introduced.

[Weapon group order](docs/development/p5-weapon-order.md) annotates an existing finite decision. For two pending single-weapon groups between two single models, match the sequence, shooter, target, range and visibility, the offered ID set and distinct pool contributions. Format the slug in each standard profile ID for display only. Zero pending attacks has no final value yet. Keep option order and submit the unchanged issued ID. Unsupported shapes keep their original finite controls. No declaration draft or prior player’s label crosses a refresh or handoff.

[Goaded to Fury](docs/development/p4-goaded-to-fury.md) enriches the finite post-shooting offer to B in the Ranger and Forgefiend match. The player decides whether to spend the displayed cost. Core owns the payment, die roll, distance and available Surge targets. Only the next projection supplies the Surge offer. Handoff clears both presentations. Other unit combinations keep their existing finite controls.

[Forgefiend Surge](docs/development/p4-forgefiend-surge.md) reuses the same grant validation for a fresh path projection. The selected target stays in Core’s proposal. The ground editor binds the issued target, allowance, current model positions and request to the review and sends the one-model witness. Core alone evaluates closest approach and supplies the resolved pose.

The [Ranger rifle](docs/development/p5-ranger-rifle.md) extends Normal shooting to one five-model Ranger unit against one Forgefiend. Each Ranger must have one long rifle and one shuriken pistol. Only one rifle may be eligible. Bind its observer and visibility evidence to the bearer of that physical copy. Keep the other nine weapons read-only with the supplied out-of-range reason. All shooting reviews store the selected indices and intent with the original immutable offer. Confirmation rechecks that offer and serializes the bearer associated with each selected row.

[Normal shooting](docs/development/p5-normal-declaration.md) binds both proposal copies to the current interaction, game, active player, request, source decision and visibility key. Join each physical weapon to its profile and sole candidate. For single-model units require one to three legal Normal rows with a single observer and the same visible in-range enemy model. The [two-weapon editor](docs/development/p5-shooting-multiple.md) and [three-weapon editor](docs/development/p5-physical-weapons.md) begin empty. The displayed number is the original inventory position. The submitted row uses the exact physical copy ID even when the profile and display name match other copies. Toggle by index in the current offer. Cancel returns to the selection. Refresh and handoff discard it. Confirmation sends the chosen rows in original weapon order and rejects invalid, unavailable or duplicate indices. The original single choice starts selected. [Holding fire](docs/development/p5-hold-fire.md) uses its own review state. The panel keeps the weapon choices for cancellation. Confirmation passes an explicit HoldFire intent and no indices to the same guarded command builder. Only that combination serializes an empty declarations list. Core determines how the sequence completes. Render other weapons with Core’s unavailability reasons. Only the exact immutable offer from this projection can pass confirmation. The panel holds a weak reference for review, invalidates old callbacks on rebuild and drops the review on session changes. The ordinary command path sends one declaration and owns uncertain outcomes. Core controls automatic target and weapon selection, dice and any following choices.

[A single D3 attack count](docs/development/p5-d3-attack-count.md) uses the shooting opportunity window with one unmodified three-sided die. Match the shooter, actor, scope and both choices before displaying the roll and offered cost. The history check verifies the first physical cannon through the accepted declaration and pool order. The existing 2D6 die picker remains separate.

[The attack count panel](docs/development/p5-attack-count-reroll.md) annotates the acting player’s finite Command Re-roll opportunity for the initial unmodified 2D6 number-of-attacks roll. Read the current dice and total from Core. Require the same roll, target, timing and action in the trigger, legal actions and issued submission copies. Require a matching Command Re-roll catalog entry and the unassigned pass action. Display the offered CP price, including zero. Core may offer cost modifiers before spending. Keep ordinary finite choices without the annotation for other or inconsistent shapes. Clear the annotation with the current decision on every new projection, handoff, refresh or dispatch. The command route sends the selected option ID. Core owns spending, rolling, visibility and the next private choice.

[Attack die selection](docs/development/p5-attack-die.md) annotates the acting player’s private finite choice after a resolved Command Re-roll. Match the permission, roll, use and interaction. Each singleton selection identifies a position in the roll. Label the issued options by that position plus one and the corresponding face, including ties. Only the original option ID goes to Core. Both views discard this annotation on invalidation. The test verifier checks the gathered attack count in both event streams, including the fixed fixture’s Rapid Fire bonus.

The disposable [Shooting verifier](tests/migration/prepare_p5_shooting.py) uses the P4-IN1 public roster variant. It checks unchanged model rows and a continuous sequence of events from each player's own cursor through Core’s completion without attacks. These verification reads do not add an event feed to the client.

### Read-only model inspection

[LiveCoreInspection](Source/WarhammerClient/Private/LiveCore/LiveCoreInspection.cpp) reads the authenticated projection. Only explicitly placed models with a valid pose and centered circular, rectangular or elliptical support become tokens. Other supplied placement states contribute to a single unplaced count. Their previous poses, if any, never become targets. The client makes no inference about absent models or hidden formations.

By default a left release inside the board after less than four logical units of travel requests a model pick. The scene converts the absolute Slate pointer to full viewport pixels, including the panel offset and DPI, then deprojects through the current player camera. The nearest intersected circular cylinder, elliptical cylinder or oriented box wins, with case-sensitive issued ID order breaking an exact tie. Core supplies the support radius or full length and width. The client treats this as display geometry only. Measurement shapes and measurement basis remain separate. The 1.4 cm display height is cosmetic. For rectangles and ellipses Core local X is length and Y is width. Core requires an oval base’s length to be at least its width. Rectangle dimensions may have either order. Both rendering and picking reflect Y and negate the sum of facing and local shape rotation for Unreal yaw. Picking tests the ray in box-local coordinates for rectangles. For [ellipses](docs/development/p3-oval-inspection.md), divide the local ray origin and direction by the two semi-axes to intersect a unit disc. Preserve the ray parameter so height clipping and distance comparisons still agree. The rendered cylinder uses independent X and Y scales. [P3-RECT1](docs/development/p3-rectangular-hulls.md) covers inspection and focus. The one-model deployment, Normal Move and Charge Move editors accept centered rectangles in their supported cases. The [ordinary deployment editor](docs/development/p4-oval-deployment.md) also accepts a single centered ellipse. It checks the same mission, zone and membership constraints and previews the reviewed pose with the same geometry used for placed models. The [straight Normal Move editor](docs/development/p4-oval-normal-move.md) uses the same geometry for one placed oval model. It binds the current pose and board to the offer and sends one direct ground segment. Other ground editors still exclude ellipses. Disembark carriers still require centered circles. This test has no rules or line-of-sight meaning.

The selected array index and weak token components belong to one scene delivery. The panel resolves the issued model ID, owner, position and facing directly from that delivery. Session notifications cancel pending clicks and clear the tint and index, including same-revision refresh and invalidation before a failed read. Handoff and teardown remove the actors. No selection enters a request, roster mapping or saved game.

The [P3c setup helper](tests/migration/prepare_p3c_session.py) runs only in tests. It uses authenticated HTTP to create a separate disposable position, then compares both viewer revisions and hashes on request. P4-DEP1 reuses only its initial position. The [deployment verifier](tests/migration/verify_p4_deployment.py) reads both player views and checks the actual model identities and poses. It cannot mutate a session.

### Ordinary unit deployment

`LiveCoreProtocol` checks the public pending decision against the matching proposal, actor, mission, single component and unique disclosed player army. `FLiveCoreDeploymentRequest` carries the proposal digest and one to five ordered members with exact model IDs and individual base radii. The reader checks the full visible physical and rules-unit membership against the request. A missing member, unsupported geometry, split successor or attachment disables the entire editor. The five-row limit belongs to this preview.

The Slate panel presents one row per issued member. [FDeploymentDraft](Source/WarhammerClient/Private/LiveCore/LiveCoreDeploymentDraft.h) keeps editable text separate from the complete reviewed array of model IDs, decimal inches and facing angles. Invalid fields cannot produce a partial preview. Each pink marker uses that member's base radius. Markers stay outside picking, counts and camera bounds. Marker creation must succeed for the entire group. Edit, cancel, refresh and handoff remove the preview.

Confirm calls `FLiveCoreSession::SubmitDeployment`. Only the exact current offer can create a v3 player command. The public parameterized payload contains all reviewed poses at Z zero in one command. The encoder checks member identity and order again. The client shows a placed token only after reading it back from Core. The [pinned server](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/adapters/server.py#L719-L790) looks up committed IDs before checking the revision and publishes only committed staged outcomes. A bare 422 has no commitment flags. The client locks mutations, displays the returned error and keeps the exact command. Only a repeated `proposal_invalid` on explicit reconciliation of that deployment can initiate an authenticated offer check. Editing resumes only for an unchanged player, revision, offer and context. This does not manufacture a receipt. Other ambiguous cases remain locked. The [group test](Source/WarhammerClient/Private/LiveCore/LiveCoreGroupDeploymentIntegrationTests.cpp) follows the [fresh game workflow](docs/development/p4-group-deployment-testing.md). It starts from a new session, switches between the two players and verifies B’s complete five-model submission in both views. The [single-model regression](Source/WarhammerClient/Private/LiveCore/LiveCoreDeploymentIntegrationTests.cpp) and [reproduction guide](docs/development/p4-deployment-testing.md) cover the original single-model workflow.

### Standard prebattle redeployment

[Core 49.3 prebattle placements](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L3311-L3343) use a distinct request and payload. For `submit_redeploy_placement`, the same editor accepts only `redeploy_units` with action and placement `redeploy`, source `core_rules:redeploy`, null Scout distance and matching typed context. The proposal carries its mission IDs inside mission setup. Each member must already be placed on the ground. A digest of the original pose joins the existing offer identity so a same-revision pose change also prevents stale picking or recovery.

The board retains its authoritative tokens for inspection during review. Pink replacement markers never change model selection or counts. Confirmation sends one `redeploy_placement` proposal with the issued rule and action at the top level and in context. Only a refreshed player projection changes the displayed poses. The [disposable setup helper](tests/migration/prepare_p4_redeployment.py) uses public HTTP for test preparation and verifies both viewers after the [live client test](Source/WarhammerClient/Private/LiveCore/LiveCoreRedeploymentIntegrationTests.cpp). See the [reproduction guide](docs/development/p4-redeployment-testing.md).

### Scout reserve setup

The [prebattle setup control](docs/development/p4-scout-reserve-setup.md) accepts `submit_scout_reserve_setup` at `resolve_prebattle_actions` only for the standard `core_rules:scouts` source. Require `scout_reserve_setup` for the proposal and action, `strategic_reserves` placement and a null Scout distance. Require a single parameterized multi-model placement variant referencing the prebattle placement schema. Its selected entity must match the unit and all three selection counts must match the squad size. Each issued member must be unplaced in Strategic Reserves and belong to the same unattached rules unit. An ordered ground draft supplies poses for up to five models. Confirmation sends `model_placements` directly on the prebattle payload. A path, start pose or Movement arrival wrapper would be incorrect here.

The [disposable test helper](tests/migration/prepare_p4_scout_reserve.py) replaces the vehicle selection with a second Scout squad before starting a new game. This permits a real prebattle choice between moving the original squad and placing the reserve squad. Both viewers must see the exact five placements with all other model rows unchanged. The packaged session creation fixture stays intact.

### Standard Scout move

After a finite Scout selection, the [session reader](Source/WarhammerClient/Private/LiveCore/LiveCoreSession.cpp) accepts only a standard `submit_scout_move` with `core_rules:scouts`, null placement kind, positive issued distance and exact prebattle context. The shared ground editor distinguishes its actions with `ELiveCoreGroundAction`. Each ordered Scout member carries the projected ground coordinates and facing at double precision alongside the pose digest. The offer, starts and distance participate in matching for picks, confirmation and recovery.

Slate shows the starts, issued distance, editable destinations and up to eight intermediate ground poses per model. Each waypoint has independent X, Y and facing fields. Rebuilding the editor invalidates pending picks. Review draws amber segments and waypoint discs as well as the pink endpoints. All these advisory meshes share the same cleanup and stay outside inspection and camera bounds. The five-model limit, ground picks, inspectable originals, endpoint markers and handoff cleanup follow the existing editor. The player reviews each straight segment. Confirmation builds a [ScoutMoveProposal](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/prebattle.py#L698-L814) with one ordered `witness.model_paths` entry per member. Every path uses the original start, ordered player-entered waypoints and the reviewed end, even for zero displacement. The encoder omits placement fields and preserves the issued distance. Core validates and samples paths. The same retained-command recovery applies to a rejected Scout move.

The [live test](Source/WarhammerClient/Private/LiveCore/LiveCoreScoutIntegrationTests.cpp) uses a [disposable public game](tests/migration/prepare_p4_scout.py) to exercise rejection and confirmation through both views. [Verification steps](docs/development/p4-scout-testing.md) stop at B’s choices. The [waypoint flow](docs/development/p4-scout-waypoints.md) exercises a detour and recovery with identical endpoints. Transports and other movement editors remain open.

### Ordinary Normal Move

A finite unit selection followed by the offered Normal Move opens a [battle movement request](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L4648-L4695). Require the active viewer, Movement phase, matching positive battle round, issued Normal Move path editor and ordinary context. The offer digest binds the full proposal including source request, source result and opaque spatial hash. A changed proposal or changed starts invalidates existing inputs. This action carries no Scout distance or setup envelope.

Use the projection’s current placed model rows in map traversal order, matching the selected rules and physical unit IDs. Omit destroyed or removed members. Reject ambiguous membership, other unplaced members in the unit, attachments, splits, grants, unsupported bases and heights. The editor and pick checks use the same model sequence. Confirm sends proposal request, kind, unit, action, movement mode and the reviewed paths. Core computes distance and resolves the move.

[Rectangular deployment](docs/development/p4-rectangular-deployment.md) reuses the ordinary setup editor for a single centered rectangular support. Require an unplaced model, the original deployment and mission context, an authenticated game ID and a consistent board and interaction. Match the public battlefield IDs and dimensions, then compare the board vertices with each mission polygon in Core’s counterclockwise order. Reject zero-area polygons. This variant supports polygonal zones without cutouts. Bind the review to that board. Preview the support at the requested pose using the local shape rotation and submit the placement without any path. The [native test](Source/WarhammerClient/Private/LiveCore/LiveCoreRectDeployIntegrationTests.cpp) and [both player histories](tests/migration/prepare_p4_rect_deploy.py) cover the defender’s first placement through the attacker’s next choice.

[Rectangular Normal Move](docs/development/p4-rectangular-normal-move.md) uses the same direct witness for one centered rectangular support. Require a placed model outside a transport and without a reserve marker. An authenticated game ID, the public battlefield digest, member geometry and original pose bind this review. Use the supplied dimensions and support rotation for the destination, and raise the path above it. Core evaluates the move. This variant has no intermediate poses and leaves circular units and other movement kinds unchanged. The [native test](Source/WarhammerClient/Private/LiveCore/LiveCoreRectMoveIntegrationTests.cpp) exercises the editor and [both player histories](tests/migration/prepare_p4_rect_move.py) confirm the first Shooting decision.

A recorded invalid move can advance the session revision without moving the unit. The existing receipt handler displays the HTTP error, fetches the new proposal and discards stale edits. A [live test](Source/WarhammerClient/Private/LiveCore/LiveCoreNormalIntegrationTests.cpp) uses [both public player views](tests/migration/prepare_p4_normal.py) and checks stale offer rejection before the correction. The [packaged walkthrough](docs/development/p4-normal-move.md) stops at the next unit choice.

### Ordinary Advance

The [Advance flow](docs/development/p4-advance.md) shares battle movement membership, aiming, review and submission with Normal Move. On the issued `advance` variant, require a [settled Core roll](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/advance_roll.py#L217-L257) for the matching round, game, viewer and actor. This increment accepts one unmodified D6 result with consistent original, current and final values. It rejects modifiers, rerolls, overrides and special grants. Request and roll aliases stay opaque. Both the original proposal and a digest of the roll bind the draft. A different roll with the same bonus invalidates picks and drafts.

Slate shows the issued bonus in inches during editing and review. Core owns the movement allowance. The client sends the issued request ID, unit ID, `advance` kind, action and mode plus the ordered witness. It omits the die and roll context. The [live test](Source/WarhammerClient/Private/LiveCore/LiveCoreNormalIntegrationTests.cpp) compares both the bonus and the roll digest across a recorded rejection and a fresh request before retrying with the shorter route.

### Round-one Tactical, Combat and Rapid Disembark

The [Tactical Disembark editor](docs/development/p4-tactical-disembark.md) uses the same ground draft as other placements. Core issues a single generic placement interaction for `disembark_placement`. The [ordinary context](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/src/warhammer40k_core/engine/phases/movement_transports.py#L240-L294) carries the selected tactical mode, a list allowing Tactical and Combat, unmoved transport status and empty overrides. Tactical is the default. The [Combat Disembark control](docs/development/p4-combat-disembark.md) is available only while editing that exact two-mode offer. Store the explicit choice separately from the immutable offer. Freeze it at review and use it only in the submitted mode field. The session rechecks the current offer and permitted choice. Core alone evaluates Tactical availability. An unbound HTTP 422 locks editing. Reconcile the retained command and compare a fresh authorized projection before returning the draft on the same offer. A player must explicitly switch back to Tactical and confirm again to send that command.

For [Rapid Disembark](docs/development/p4-rapid-disembark.md) after a Normal Move, Core must specify `rapid_disembark` both as the selected mode and as the sole allowed mode. Require `normal_move` transport status and an empty override list. Both routes check the exact seven context fields. Mode is part of the action identity. Validate each selected mode against the allowed set and transport status of that offer. Reject other mode combinations, special overrides and attached or split groups.

Require the single passenger’s unplaced, embarked row to name the issued carrier. Resolve exactly one placed carrier on the ground by matching its physical and rules identities to that transport in the same authenticated projection. Both must be owned by the player. Include the carrier row digest in draft matching. The submitted ground pose belongs only to the passenger. Retain transport ID, mode, movement status and empty overrides in the generic payload. A recorded distance violation returns to unit selection. Show the supplied reason and discard the old controls. After successful placement show only the follow-up decisions Core actually issues.

The [test helper](tests/migration/prepare_p4_disembark.py) uses an explicit starting cargo manifest in the non-strict development profile via public session creation. The default creation fixture is unchanged. The [native test](Source/WarhammerClient/Private/LiveCore/LiveCoreDisembarkIntegrationTests.cpp) checks the passenger’s follow-up choices for Tactical. Its Rapid variant keeps another unit in reserve and stops when only that unit is offered. Verify all unchanged rows through both public player snapshots, including reserve models absent from the rendered board.

### Round-two reserve arrivals

The current actor can choose a reserve unit and Ingress. The editor for [ordinary Deep Strike](docs/development/p4-deep-strike.md) or [Strategic Reserves](docs/development/p4-strategic-reserves.md) opens on a scoped `submit_placement_proposal` in round-two Movement. It matches the authoritative game, viewer, active player, decision, source identifiers, spatial hash shape, single method and interaction. The ordered physical inventory comes from `context.model_instance_ids`. Match each row to a living reserve model with the same rules and physical unit, owner, matching reserve state, null pose and no transport. Reject mixed units, attached components, splits, special methods or ambiguous membership.

Bind the proposal kind (`deep_strike_placement` or `strategic_reserves_placement`) to exactly one corresponding placement kind (`deep_strike` or `strategic_reserves`) across the proposal, interaction, reserve record, source rule and physical rows. The ordinary editor takes one to five models for Deep Strike and exactly one for Strategic Reserves. It omits large-model exceptions. Core alone checks the battlefield edge and enemy distances. The vehicle is the test case. No offer depends on a unit name or inferred keyword.

The draft uses the same ground editor, picker and advisory markers as deployment. X, Y and facing start empty. Confirmation sends a [generic placement](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/contracts/schemas/proposal-payload.schema.json#L1117-L1188) with the model rows under `attempted_placement`. A recorded HTTP 422 can carry direct reinforcement violations. Display the supplied codes and messages after checking receipt identity and viewer scope. [Core returns to unit selection](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L6929-L6947). Discard the old draft and wait for explicit reselection. A transport failure retains the original command.

The [live check](Source/WarhammerClient/Private/LiveCore/LiveCoreDeepStrikeIntegrationTests.cpp) uses a [test-only roster variant](tests/migration/prepare_p4_ingress.py) with B solely in reserve. This avoids the blocked Overwatch window without modifying game state outside the public API. Client creation still uses the canonical roster.

### Optional Fire Overwatch

During Movement, the responder can differ from the active player. The client exposes a diagnostic only for the authenticated responder on a [declinable end-phase request](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/ADAPTER_DECISION_CONTRACT.md#L2222). The session privately binds the authenticated metadata game ID across opening, refresh and handoff. A mismatched game cannot publish a projection. The parser checks the duplicated proposal and handler payload, timing, actor, catalog target type and complete parameterized option. It retains a small immutable offer per snapshot. Slate holds a weak reference. Replacing or invalidating a snapshot disallows submission from the old control.

The client warns before sending the documented decline. The existing authenticated command queue retains the exact command and displays the actual HTTP error. A generic schema error supplies no command receipt. The diagnostic disables replay on HTTP 400 `canonical_schema_invalid`. A transport failure still permits explicit reconciliation of the original command. During dispatch and this schema failure, the scene keeps the existing tokens visible only for the matching session, viewer and projection version. The board is read-only. Inspection and new actions remain locked. A transport failure still hides the tokens. The [verification helper](tests/migration/prepare_p4_overwatch.py) compares the two authenticated snapshots independently without granting the UI a second viewer. Targeting and successful reaction resolution remain open.

### Picking one deployment position

The [Slate panel and camera surface](Source/WarhammerClient/Private/WarhammerClientGameMode.cpp) share a local [FDeploymentAim](Source/WarhammerClient/Private/LiveCore/LiveCoreDeploymentAim.cpp) through the scene. Pick X/Y focuses the board for one row. The target binds the viewer, request, exact ordered offer, board bounds and projection delivery. Ordinary clicks inspect placed tokens. While targeting, a click requests ground coordinates even if no model is placed. Both routes use the same camera deprojection and existing captured-click threshold. The panel and help strip are outside the board input surface.

[DeploymentGroundInches](Source/WarhammerClient/Private/LiveCore/LiveCoreDeploymentGround.cpp) intersects a forward ray with the displayed board top at Z zero. It reverses the display Y axis, converts centimetres to inches and restores the battlefield centre. Off-board hits leave targeting active and never clamp. A hit inside the rectangle replaces only the selected row’s X/Y text at three decimal places. Terrain, models and game legality play no part in the intersection. The board help line identifies the active row. Escape, focus loss, application deactivation, layout invalidation, session notification, editor rebuild or teardown cancels targeting. The normal review and confirmation path owns any submission.

### Camera and input ownership

[LiveCoreCamera.h/.cpp](Source/WarhammerClient/Private/LiveCore/LiveCoreCamera.h) implements `FTabletopCamera`, a pure local navigation model with no session/HTTP interface. It solves perspective framing from board bounds, the full viewport and the arranged board surface. The camera's lateral shift keeps the full board beside the panel without changing its orientation back toward the unshifted center. Invalid or too-small layouts produce a diagnostic instead of an invalid projection.

The live Slate surface reuses [E02InputPolicy](Source/WarhammerClient/Private/Migration/E02InputPolicy.h) as a local input reducer. Slate owns hit testing, focus and actual capture; the reducer returns local click and camera effects. RMB orbits, MMB pans, focused-board wheel zooms, and F or the panel button frames the board. Panel input stays with its controls; only explicit action controls submit Core requests. Camera gestures never submit game commands. Capture is tracked by exact Slate user and pointer, and cancellation handles Escape, focus/capture loss, application events and layout changes.

Same-bounds HTTP refresh preserves navigation; a layout resize may deliberately reframe. The current input implementation is `UIOnly` with an explicit camera surface, not a global input preprocessor or new player pawn.

The board help overlay reads actual Slate keyboard focus: **Click board for keyboard focus** changes to **Board has keyboard focus**. Focus arrival/loss invalidates its paint so the help follows the surface rather than relying on remembered clicks. This guidance does not transfer panel focus or change camera/Core ownership.

## Configuration, runtime input and packaging

| Location | Role |
|---|---|
| [WarhammerClient.uproject](WarhammerClient.uproject) | Runtime module and engine plugin selection; ordinary project startup. |
| [WarhammerClient.Build.cs](Source/WarhammerClient/WarhammerClient.Build.cs) | Engine/HTTP/JSON/Slate/procedural-mesh and private PlatformCrypto dependencies. AutomationDriver support is enabled only for eligible Editor builds. Historical E02 toolchain guards remain opt-in. |
| [Config/DefaultEngine.ini](Config/DefaultEngine.ini) | Default map/GameMode and Windows DX12/Linux Vulkan target settings. Linux settings do not establish execution. |
| [Config/DefaultGame.ini](Config/DefaultGame.ini) | Project identity and P1a packaging declarations: Entry, engine BasicShapes and the selected runtime-data UFS directory. |
| [LiveCoreRuntimeData](Source/WarhammerClient/Private/LiveCore/LiveCoreRuntimeData.cpp) | Resolve pinned `session-create.json`, check exact size/checksum, UTF-8 and the authenticated v6 schema, then replace its published example seed with 32 secure random bytes for each returned create payload. Missing/corrupt input or secure-random failure prevents creation. |
| [Runtime provenance](Content/RuntimeData/Core/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/provenance.json) | Selected Core origin, contract and byte identities. Runtime checksum is a consistency check, not authentication. The session receives a fresh private seed and replaces `config.game_id` before the privileged create request. |

Creation preserves Core’s `engine-numerical-identity-v1` declaration with `binary-float-pose-v1` and `binary-inch-milli-inch-movement-budget-v1`. The [distance contract](https://github.com/SobolGaming/Warhammer_40k_AI/blob/c343c5b43614dfe6b2c42a50818c38dbdf8d98d1/docs/DISTANCE_PRECISION.md) assigns rounding to Core. It rounds the full movement path once to 0.001 inch for the budget comparison. Preserve original waypoints and facings for future movement submissions. Collision, terrain, contact and range retain their own Core rules. Geometry hashes include numerical identity, so caches from older runtimes cannot be reused.

The enabled `PlatformCrypto` plugin and direct private `PlatformCrypto` / `PlatformCryptoContext` module dependencies supply `IPlatformCrypto::CreateContext()->CreateRandomBytes` through the installed backend (OpenSSL `RAND_bytes` on this Windows toolchain). The 32-byte seed is lower-hex encoded in memory for the administrator create payload; raw temporary bytes are cleared. It is independent of game ID and is not copied into the presentation DTO, rendered, logged or written back to the packaged fixture. Entropy failure fails closed. The shipped public example seed remains source data only and is not reused for a live session. This client-side seed handling does not embed Core RNG or expose operator config as player state.

The runtime JSON is deliberately separate from [tests/migration/fixtures](tests/migration/fixtures/). Packaging must not rely on the source checkout's test tree. UFS staging lets Unreal's file APIs read the same content from a checkout or packaged container. `Content` here supplies development input; it does not embed the authoritative Python engine.

The ordinary [Game target](Source/WarhammerClient.Target.cs) is the standalone target; [Editor target](Source/WarhammerClientEditor.Target.cs) retains the normal development route. [Build-ClientPackage.ps1](scripts/Build-ClientPackage.ps1) is the build/cook/stage/archive entry point. It invokes the installed engine's AutomationTool through its bundled .NET runtime without a command shell, runs the cooker with NullRHI/RenderOffScreen, and never runs the game or prerequisite installer. [OwnedBuildProcess.cs](scripts/OwnedBuildProcess.cs) creates the build suspended, assigns a private Windows job before resuming, restricts inherited handles and owns descendants independently of the parent process. Bounded cleanup terminates that job even after an abnormal UAT exit; kill-on-close also protects owner termination. Logs remain open through cleanup, with time/output limits monitored by the script. Fresh package/log output is ignored; generated `Build/*/FileOpenOrder/` logs are ignored separately from authored Build resources. Build and runtime verification remain separate. The Windows Development bundle contains the Game executable, cooked Entry/BasicShapes and dependencies, UFS runtime JSON, configuration and staged engine prerequisites; its generated exact shape belongs to the build result.

[DefaultEngine.ini](Config/DefaultEngine.ini) explicitly selects `WarhammerClientEditor` and `WarhammerClient` as the ordinary build defaults. Historical proof targets remain separate and must not make AutomationTool choose an ambiguous Editor target.

The launchers support explicit packaged executable selection. [Start-Client.ps1](scripts/Start-Client.ps1) accepts `-ClientExecutable`; [Start-Client.py](scripts/Start-Client.py) accepts `--client-executable`. Packaged execution omits the Editor's `.uproject -game` arguments and uses the executable's directory. Editor launch remains available. P1b rebuilt source `388b4fda24ad3bbdb5b5d92c799de9a2c2a71cee`, copied the complete runnable folder outside the checkout and exercised the actual PowerShell launcher in Managed/Attach modes. The [visible results](docs/plans/evidence/2026-10-24-p1b-visible-preview.md) establish only the observed Windows preview; [earlier P1a evidence](docs/plans/evidence/2026-10-24-p1a-windows-package.md) and clean-machine/Linux gaps retain their separate scopes.

[Test-ClientPackage.ps1](scripts/Test-ClientPackage.ps1) is separate non-visible verification tooling. It requires a complete bundle outside the source checkout, accepts ordinary absolute local-drive paths and rejects extended/device/UNC namespaces, short-name aliases and reparse paths before startup. It records the selected accepted absolute executable and runs the actual nested Development Game executable with fixed NullRHI/RenderOffScreen flags. It validates an exact automation report and records binary/config/stream/lifecycle evidence. Resources mode has no Core credentials; Core mode uses the existing managed/attached development-host helpers, restores the parent environment and stops only an owned host. It does not automate player input or certify rendered behavior.

## Core process ownership

The C++ process attaches to a service; closing its GameMode does not stop Core or close server sessions. Ownership belongs to the launcher layer, documented in [Core startup](docs/development/core-startup.md):

| Entry point | Ownership |
|---|---|
| [Start-Client.ps1](scripts/Start-Client.ps1), Managed | Start the existing prepared Windows development Core hidden, verify readiness, run the selected client, then stop only the owned Core in cleanup. |
| [Start-Client.ps1](scripts/Start-Client.ps1), Attach | Check the existing service and run the client; closing it leaves the service running. |
| [Start-Client.py](scripts/Start-Client.py) | Manual client launch against an already running Core; verify selected runtime/reference and supply a copied environment. It neither starts nor stops Core. |
| [Start-CoreDevelopmentServer.ps1](scripts/Start-CoreDevelopmentServer.ps1) / [Stop-CoreDevelopmentServer.ps1](scripts/Stop-CoreDevelopmentServer.ps1) | Managed/Attach readiness and owned-process receipts. Windows Managed observes the retained launcher and server executable paths within the readiness deadline. Only a missing module, blank path or partial copy warrants a brief retry. A different executable fails immediately. Shutdown checks recorded process identity. The default grace is five seconds. The owner of a long-running test game can request up to fifteen seconds for normal shutdown. The separate three-second cleanup limit is unchanged. |

The one-time Core preparation script also uses `OwnedBuildProcess` for each Git/uv/Python stage. Each tool starts suspended and joins an owned job before resuming. Parent exit does not release descendant ownership: a bounded drain, output limits and confirmed job cleanup apply even when a child retains output handles. This affects preparation only; it does not change service ownership or the client protocol.

Credentials are inherited through named environment variables, never command-line tokens or content assets. The Windows interactive launcher snapshots and restores all five Core variables independently of client disposal or host-stop failures. The Core startup helper rejects unsupported endpoint origins before reading credentials or making requests; this client currently supports only numeric IPv4 loopback HTTP ports 1024–65535. Failed owned startup uses retained process handles for bounded cleanup even when identity or receipt writing fails; receipts are evidence, not the prerequisite for cleanup. Ordinary owned shutdown first verifies every process identity, then attempts each retained process independently even if marker writing, another stop or receipt persistence fails. A STOPPED outcome requires confirmed exit. The development host has development credentials, in-memory state and limited remote guarantees; it is not a production hosting architecture. The prepared Windows environment is not portable. A fresh 49.3.0 preparation verifies exact build/resources and interpreter hashes and writes development provenance; a plain pip install uses foreground/Attach instead. Explicit 46.0.0, 44.5.0 or 44.3.33 selection retains each old executable/session/provenance boundary. The current default development host is native `LocalGameSession`; Core's optional registered LinuxAuthority backend is not provisioned by these launchers. Windows/Linux numerical equivalence and native Linux rendering are untested.

Three completed P1b visible launches used the actual packaged manual route: Managed, Attach and an Attach player-authentication diagnostic. Each Game/launcher exited normally with code 0, unchanged binary/four Config files and restored parent environment. Managed stopped its owned host. Attached hosts remained alive and returned authenticated HTTP200 after client close, then their separate owner stopped them. The diagnostic changed only the child's player credential: admin start committed, but the viewer projection returned HTTP401 `authentication_required`. The UI displayed the actual message and unavailable projection without inventing scene data or finite options. This is a bounded failure-path observation, not an additional supported hosting mode.

## Tests, experiments and evidence

| Area | What it establishes, within its recorded scope |
|---|---|
| [LiveCore tests](Source/WarhammerClient/Private/LiveCore/) | Protocol/identity/visibility/uncertainty regressions, creation/reopen safety, runtime-data failure handling and explicitly opted-in real-Core create and reopen/action/refresh checks. P2a passed16 Unit,4 resources and both integration workflows in Managed and Attach modes:24 executions/22 distinct names. The native reopen test replaces client objects within one process; separate-process copy/paste belongs to visible verification. |
| [LiveCoreCameraTests](Source/WarhammerClient/Private/Tests/LiveCoreCameraTests.cpp) | Pure framing, finite bounds, navigation preservation and local input policy. |
| [LiveCoreCameraRenderedTests](Source/WarhammerClient/Private/Tests/LiveCoreCameraRenderedTests.cpp) | Dedicated ordinary live Slate/CameraActor input checks with synthetic advisory bounds; requires eligible Editor AutomationDriver support and a real RHI. |
| [Migration tests](Source/WarhammerClient/Private/Tests/) and [script tests](tests/migration/) | Versioned contract/fixture checks, geometry/input and launcher/tool regressions. A parser fixture is not a completed gameplay workflow. |
| [E04ProfileProof plugin](Plugins/E04ProfileProof/E04ProfileProof.uplugin) | Disabled-by-default profile/parser and private ABI experiments selected by dedicated targets. It is not the live HUD/profile implementation. |
| [scripts/migration](scripts/migration/) | Historical E01/E02/E04 bounded proof orchestration and reference capture. Their closed run authority and output do not transfer to routine launch or new packages. Authored roundtrip work remains deferred. |
| [docs/plans/evidence](docs/plans/evidence/) | Public, scoped result summaries. Private raw logs, captures, runtimes and review packets remain under ignored local directories. |

Development automation is conditional on `WITH_DEV_AUTOMATION_TESTS`; fixture-dependent tests need their declared data. The real-Core integration source is Game-compatible, while the rendered camera driver is intentionally Editor-only. NullRHI/RenderOffScreen checks can test package startup/resources and HTTP behavior without a window, but cannot prove pixels, fonts, shaders or physical input. A successful old cooked parser proof is not a successful current live-client package.

## Extension points and current limits

Extend the protocol/session layer for new public Core request families and typed presentation DTOs, then add user-operable controls and scene rendering. Keep rules/visibility in Core, camera/drafts local, and mutation identity/reconciliation centralized. Work toward all capabilities supported by the latest explicitly selected Core; Arcade behavior is a reference milestone, not a ceiling. Record unsupported or unexposed Core features as external gaps rather than implementing rules in Unreal. General deployment/movement/turn flows, roster/selection synchronization, adaptive profiles/HUD, remote/spectator UI and durable recovery remain open in the [canonical plan](docs/plans/unreal-migration-plan.md).

At source `388b4fda24ad3bbdb5b5d92c799de9a2c2a71cee`, P1b's [build/native checks](docs/plans/evidence/2026-10-24-p1b-native-checks.md) passed the 83.439-second package build and 17 test executions across four native launches/16 distinct names. [CODE and separate requirements reviews](docs/plans/evidence/2026-10-24-p1b-source-reviews.json) passed their finite affected-source scope, not a full-source certification. The native record retains the original failed build/harness attempts and nonfatal log diagnostics.

The [packaged visible checks](docs/plans/evidence/2026-10-24-p1b-visible-preview.md) observed one accepted/committed mission choice at revision 2 and explicit refresh to a hidden decision in each normal mode, readable board/fonts, actual focus help, wheel zoom, F/Frame board, refresh preservation and panel F/wheel isolation. Native Maximize/Restore changed outer window dimensions to 3840×2088 and 2882×1668 with the board fitting; the initial corner drag did not resize and supplies no resize PASS. Earlier supervisor failure and the approval/access timeout remain failed attempts. The earlier manual F failure has cause unestablished; current packaged F success does not explain or rewrite it.

P2a's [native checks](docs/plans/evidence/2026-10-24-p2a-native.json) and [fresh CODE and requirements SOURCE reviews](docs/plans/evidence/2026-10-24-p2a-source-reviews.json) passed at `20600a5b37ab2cf443d884fe8e2f86b71388d534`. Its [visible checks](docs/plans/evidence/2026-10-24-p2a-visible.md) used three sequential standalone Attach clients against the same exact4f9 /44.5 Core: copy/paste reopened revision1 with local count0, an offered choice committed at revision2, and a fresh client reopened revision2 after invalid-ID and actual HTTP404 recovery. Board wheel zoom, read-only ID-field F/panel-wheel isolation and Frame board were observed. All clients/launchers exited0; Core survived each attached client and its owner then stopped it normally. These are new bounded44.5 observations, separate from the earlier44.3 P1b results.

The owner's standing visible-test permission remains active until explicitly revoked; each launch still uses one owned window and exact Core cleanup. Packaged held-button orbit/pan, actual OS switching/teardown, native Linux build/render/package, a Windows machine without Unreal installed and general gameplay remain unverified. Earlier synthetic native input/cancellation evidence is not transferred to these unexecuted packaged cases. Full P1 and general gameplay remain separate work; the canonical plan retains individual deferred human/platform criteria HV-01–HV-06. P2a implementation and bounded verification are complete, and PR #7 merged normally as f490bf05. P2b/PR #8 is merged with its bounded44.5 evidence preserved. P2c/PR #9 completed the separate Core 46 adoption slice with its own build/native/SOURCE/visible results and merged as11280a1.

When components, directory responsibilities, dependencies, startup/data flow or package ownership change, update this guide with the code and keep its diagrams/links accurate. Record implementation and observed verification separately in the canonical plan; do not turn an architecture description into an acceptance claim.
