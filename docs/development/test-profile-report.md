# Profiling the test suite

Step 1 of the [test update](../plans/test-update.md#bounded-implementation-prs) is test maintenance on base `a80822e577bf0c5bac003ed5d56e01e70bda2f62`. The [migration plan](../plans/unreal-migration-plan.md#balanced-live-regression) owns acceptance. No client, Core, package or graphical changes. No manual verification is required.

## Acceptance

- [ ] Time discovery and every synthetic history. Keep ordinary execution available. Check identity, order, exact execution, skips, failures and first failure time. Recheck the full 1,987 histories against the prior independent digest.
- [ ] Verify the archived inputs for PRs #259 through #262. Reconstruct the measured intervals, overlaps, gaps and membership from machine-readable evidence. Reject missing or inconsistent evidence. Keep private material local.
- [ ] Report which live cases would be required or deferred in eligible slots, plus the full case. Rank three experiments by estimated removable wall seconds over five merges. State limits on attribution and verify with negative controls and independent reviews.

Every existing test remains required. The report cannot select tests for execution or certify a later candidate. Later work owns fixture changes, client instrumentation and rendered pilot runs.
