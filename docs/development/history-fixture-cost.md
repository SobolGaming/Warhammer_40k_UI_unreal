# Reducing repeated synthetic setup

Python portion of [step 2](../plans/test-update.md#bounded-implementation-prs), following the [test profile](test-profile-report.md). Base `5d226b2102b46c1b6d45e2a1251a38abf930d52e`. The [migration plan](../plans/unreal-migration-plan.md#reducing-repeated-test-setup) owns acceptance. This is offline test maintenance and has no manual, live, package or graphical checks.

## Acceptance

- [ ] Build the repeated paired declaration once per viewer and order. Keep only immutable test data and provide independent nested containers to every caller. Preserve reference sharing within a page and compare against fresh construction.
- [ ] Reduce the cost of copying attached event pages. Read the current synthetic data every time, including in-place changes, both viewers and both halves. Preserve missing fields, nulls, aliases and negative tests. No private or external serialized input.
- [ ] Keep every existing verifier call and assertion. Match the reviewed count, exact IDs and order. Run the full suite and independent reviews. Check both targeted cases individually, in both orders and in at least three alternating unprofiled comparisons on the same machine. Require repeatable gains beyond run-to-run variation.

Native DraughtCommand optimization belongs to [PR #274](https://github.com/SobolGaming/Warhammer_40k_UI_unreal/pull/274), which builds on later attached gameplay. Its single timing pair and pending parent integration are separate from these Python results.
