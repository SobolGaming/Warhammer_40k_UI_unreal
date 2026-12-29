# Measure and reduce repeated JSON work in attached-unit tests

The Windows x64 headless Editor on [the parent client](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/272) spent 235.27 of 560.22 test seconds in `Warhammer.LiveCore.Unit.Attached495.DraughtCommand` on `63cec41d`. Python histories ran concurrently during part of this check. The same test took 158.3 seconds in the preceding client run. Neither is an isolated comparison. The case uses synthetic documents and no Core connection.

## Scope

Measure where the local time goes, including fixture creation and resealing, JSON validation, sorting, serialization and reply handling. Address avoidable repeated work in this one path. Preserve every scenario, assertion, delivery, parser call and command. Preserve exact input bytes, numeric spelling, array order, viewer isolation, malformed cases and recovery. Keep the tests independent. Never share mutable sessions or cache validated outcomes.

## Checks

- [ ] Profile one representative run separately. Record counts and elapsed times without logging private data or adding overhead to routine tests.
- [ ] Choose the change based on measured cost. Prefer test-only improvements. If the issue is in the shared production path, scope any production change in its own gameplay PR and apply full migration checks there.
- [ ] Compare at least three alternating, uninstrumented baseline and candidate pairs on the same UE 5.8.3 machine with the same load. Check the single exact name, run status, report, warnings, errors, skipped tests and normal exit. Compare medians, ranges and process time separately. Retain only a reproducible improvement.
- [ ] Confirm matching assertion coverage, identical fixture outputs and isolation. Run the affected headless tests and full Unit and Camera comparison if retaining a change. Obtain fresh independent code and requirements reviews.

The [measurement plan](../plans/test-update.md#trace-the-rest-of-the-critical-path) and [previous test optimization](attached-test-performance.md) give the comparison method. This diagnostic and test-only work changes no game behavior or acceptance schedule. No manual or graphical check is required. Native Linux remains untested.
