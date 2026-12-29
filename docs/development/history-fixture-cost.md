# Reducing repeated synthetic setup

Python portion of [step 2](../plans/test-update.md#bounded-implementation-prs), following the [test profile](test-profile-report.md). Base `5d226b2102b46c1b6d45e2a1251a38abf930d52e`. The [migration plan](../plans/unreal-migration-plan.md#reducing-repeated-test-setup) owns acceptance. This is offline test maintenance and has no manual, live, package or graphical checks.

## Acceptance

- [x] Build the repeated paired declaration once per viewer and order. Keep only immutable test data and provide independent nested containers to every caller. Preserve reference sharing within a page and compare against fresh construction.
- [x] Reduce the cost of copying attached event pages. Read the current synthetic data every time, including in-place changes, both viewers and both halves. Preserve missing fields, nulls, aliases and negative tests. No private or external serialized input.
- [x] Keep every existing verifier call and assertion. Match the reviewed count, exact IDs and order. Run the full suite and independent reviews. Check both targeted cases individually, in both orders and in at least three alternating unprofiled comparisons on the same machine. Require repeatable gains beyond run-to-run variation.

Native DraughtCommand optimization belongs to [PR #274](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/274), which builds on later attached gameplay. Its single timing pair and pending parent integration are separate from these Python results.

## Experiment

The [paired fixture](../../tests/migration/test_prepare_p4_pair_declare495.py) keeps up to eight declarations as immutable in-memory bytes. Keys include viewer, order, alias bases, starting and ending layouts and unit mappings. The [attached fixture](../../tests/migration/test_prepare_attached495.py) clones each requested half of the current event page without caching it. Both use Python's marshal format exclusively on synthetic containers produced in this process. Never decode external bytes. The production verifier, parser and command paths are unchanged.

Compare the two cases in [the initial profile](../plans/test-update.md#first-measurements) against base using a clean checkout of each revision. In PowerShell 7 with Python 3.12, run the following from each checkout. Alternate base then candidate, candidate then base, base then candidate. Reverse the case order in the middle pair. Require one named success per command. Record both unittest time and process time.

```powershell
$cases = @(
    @('test_prepare_attached495.py', 'test_binding_checks_both_turn_snapshots_and_command_proximity_before_scoring'),
    @('test_prepare_p4_pair_return_volley495.py', 'test_both_orders_and_two_to_five_return_rifles')
)
foreach ($case in $cases) {
    $timer = [Diagnostics.Stopwatch]::StartNew()
    python -I -B -m unittest discover -s tests/migration -p $case[0] -k $case[1] -v
    if ($LASTEXITCODE) { throw 'Targeted history failed' }
    $timer.Elapsed.TotalSeconds
}
```

Run the [full history command](test-profile-report.md#reproduce-the-measurements) with the same 1,987 count and digest. Use the separate [launcher and host checks](p5-attached-defender-495.md#check-the-launchers-offline) from the checkout being verified. Keep ordinary history execution and all existing acceptance gates.

## Windows results

On 2026-12-29 UTC, compare `5eb650fdfa879763a8373afd4c0df227d9234a4e` with a Git archive of the base migration tests. Windows x64, CPython 3.12.6, three unprofiled pairs, fresh interpreter per sample, one background history run throughout. No Core or Unreal process participated in these samples.

| Target | Base median seconds (range) | Candidate median seconds (range) | Reduction |
| --- | ---: | ---: | ---: |
| Binding case | 3.488 (3.421–3.540) | 2.525 (2.465–2.614) | 27.6% |
| Binding process | 4.198 (4.118–4.332) | 3.212 (3.175–3.337) | 23.5% |
| Return volley case | 7.871 (7.850–8.086) | 6.145 (6.137–6.423) | 21.9% |
| Return volley process | 11.986 (11.940–12.131) | 10.116 (10.059–10.470) | 15.6% |

Each median difference exceeded the range within either version. Both cases and the two isolation checks also passed together in both orders in one interpreter. Across both viewers and orders, two decoded declarations and a fresh one had identical values and reference structure with disjoint sets of mutable dictionaries and lists. The 301 launcher and host checks passed separately.

Review caught stale cached declarations in `46ae3597`. Reversing the target layout reproduced the mismatch. Discard the earlier timings and the run that overlapped the repair. The revised test exercises warm, patched and restored inputs for layout and alias changes. Fresh independent CODE and requirements agents passed the revised source. Both used read-only local inspection without inherited conversation, memory, approvals, network, author notes, peer verdicts or test execution. The implementer ran the checks separately. Keep reports private under `.local/development/278/b` in the profiling worktree. Native Linux remains untested.

The repaired source passed all 1,987 histories once with no skips or problems and the same ordered ID digest as [the baseline](test-profile-report.md#acceptance-results). The actual ID lists matched entry for entry. Discovery took 96.517 s, execution 768.779 s and the process 883.067 s. Baseline execution took 790.292 s. With different concurrent builds and tests, this single comparison cannot establish a whole-suite gain. The paired group took 581.95 s versus 580.76 s on the baseline and the attached group 77.55 s versus 69.56 s. Recheck group costs on later full runs with comparable load. Only the isolated matched gains above are established.
