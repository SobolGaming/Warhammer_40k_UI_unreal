# Faster synthetic Draught of Terror tests

This test-only change starts from the [round-two Command milestone](p5-attached-second-command-495.md). The [migration plan](../plans/unreal-migration-plan.md#balanced-live-regression) governs acceptance. Keep its live games and rendered steps unchanged. Test maintenance does not consume a gameplay slot.

## Scope

`Warhammer.LiveCore.Unit.Attached495.DraughtCommand` repeats early setup, handoff, malformed deliveries and recovery on the way to later decisions. Rebuilding identical JSON and recalculating the projection hash for every scenario adds recurring cost. Reuse only the serialized synthetic inputs for this automation test. Keep every client session independent. Never reuse the client’s parsed result or command response.

- Match each builder, viewer, stage, effect, choice and source argument. For modified inputs require the same complete source documents, replacement strings and copy count. Keep failed builds out of the collection.
- Give callers independent strings. Compare original and altered inputs against fresh construction. Verify edits in one case cannot affect a later case. Release the collection when the test exits.
- Preserve all previous assertions and alternate paths including refused and uncertain commands, stale input, private aliases and round-two choices. Run the unchanged client parser for every delivery.

## Verification

Compare the same test on the parent and candidate on Windows x64 with UE 5.8.3. Build the Development Editor target and follow the [non-visible test instructions](p5-attached-second-command-495.md#prepare-and-compile). For a timing sample select only `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` in the automation command. In its report require precisely that one success, no errors or warnings, and no unfinished or skipped cases. Compare the test's duration separately from compilation, Editor startup and wall time. Record the candidate and observed load. Verify matching registration and independent reviews. Before acceptance run the full Unit and Camera suites on the integrated candidate.

There are no manual or rendered checks for this test-only change. No gameplay or compatibility results are claimed.

## Windows results before parent integration

Both independent source reviews passed on `c0e00d94798ed1f55a6c112ca4eb416398455aaa`. The 387 previous assertions remain, with three new comparisons for fresh construction and isolation. Development Editor ran with UE 5.8.3 and NullRHI on Windows x64 on 2026-12-28 UTC.

| Run | Passed | DraughtCommand | Total time in tests |
| --- | ---: | ---: | ---: |
| Isolated baseline `4764b2e3` | 1 | 357.47 s | 357.47 s |
| Isolated candidate `c0e00d94` | 1 | 205.36 s | 205.36 s |
| Candidate Unit and Camera | 560 | 282.26 s | 678.81 s |

The baseline and parent `98bae639` differ only in documentation. Each isolated sample ran once. The measured difference is 152.11 seconds (42.6%). The machine was shared with other validation, including a graphical test during the full suite. These timings exclude builds and startup. Load varies, so the isolated difference is an estimate for this test only. The automation reports had zero failures, skipped cases and test warnings. The baseline build emitted two C4701 compiler warnings. Both candidate build logs were clear of those warnings. After integrating the parent, repeat the full suite on the merged source.

## Integrated Windows results on 2026-12-29 UTC

Codex compared the clean [#266 tree](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/commit/c2c33ddcebb9616c0d20441160d6049ca457ce7f) at `c2c33ddc` with [the integrated source](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/commit/180c1bfd2abc212872a1297a2f0abccec8dc7635) at `180c1bfd`. The baseline tree matches the merge `7fa211fc`. Only documentation changed after its Editor build at `bca5f756`. All three runs used the same checkout, Windows x64, UE 5.8.3 Development Editor, NullRHI and a fresh process for each row. The parent used its existing build. An incremental build for the candidate took about 124 seconds. MSVC repeated two existing C4701 warnings for `Origin` and `Pixel` in the E02 sources. Build times are excluded from the table.

| Check | Passed | DraughtCommand | All test bodies | Process elapsed |
| --- | ---: | ---: | ---: | ---: |
| Isolated parent | 1 | 214.35 s | 214.35 s | 233.62 s |
| Isolated candidate | 1 | 153.87 s | 153.87 s | 172.73 s |
| Candidate Unit and Camera | 560 | 152.01 s | 421.84 s | 446.08 s |

The integrated comparison is a single spot check. The isolated test took 60.48 seconds less (28.2%). The Editor processes ran serially, with light source and reporting work on the workstation. No other Editor, live game or history suite ran concurrently. The [three alternating pairs before integration](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/blob/7fa211fc32048221f9e97d3677b1576994f0805b/docs/plans/test-update.md) provide the repeated measurement. Their test times ranged from 312.87 to 333.16 seconds before and from 234.26 to 251.25 seconds after. Comparing medians gives 22.1% less time in this test. Keep the series separate. These checks establish no percentage for the full suite or live games.

The reports contained no errors, warnings, skips or unfinished cases. Every process exited normally. All 560 names matched #266 in the same order. The SHA-256 of sorted case-sensitive names joined by LF without a trailing newline was `811717eade6da9c1f89bf8f897daa839f2ca0ee89a8ab5d3199e20d53823958f`. Codex kept the original reports, order and module hashes locally under `.local/development/274-verified`. The integrated full report SHA-256 was `2c2af4ad11f73afd97769631ba1910643dfd6137192dc5859a8bc1cd180fba4b`.

Fresh independent code and requirements reviewers passed the frozen source. Both used separate Codex contexts with instructions for read-only review, no memory, no networking and no approvals. An earlier audit closed without a verdict after seeing historical results. The replacement reviewed only the original criteria and relevant source. All 24 scenario call sites and 387 existing assertion labels remain. Three checks cover fresh construction and independence after editing. Each case parses its own deliveries. No Core service, packaged game, native Linux execution or owner check is part of this test-only change.
