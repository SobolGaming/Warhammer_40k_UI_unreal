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
