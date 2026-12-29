# Defender panel pilot

Step 3 of the [test update](../plans/test-update.md#bounded-implementation-prs) starts at `261ffb7a64288f5c29a40815a12bc555d11bec70`. The [migration plan](../plans/unreal-migration-plan.md#cqtest-and-the-defender-panel) governs acceptance. Keep the pilot separate from shipped builds and existing unit selectors. This PR adds fast synthetic coverage only. No gameplay behavior, test deferral, manual check or graphical run is in scope.

## Acceptance

- [ ] Use a development Editor CQTest fixture with an explicit filter, a fresh session per case and bounded conditional waits. Reuse synthetic 49.5.0 documents and exercise the real session parser and Slate handler for selecting B’s defender. Do not open a window or contact a server.
- [ ] B can act once. A waits. An old delivery, a second click and clicks during the request cannot send a second command. Delay one answer, check the matching receipt, projection and next prompt, and confirm selection keeps model positions. Distinguish explicit refusal from a lost response. Preserve command identity through reconciliation.
- [ ] Verify teardown and independent replay after success, timeout and cancellation. Build Development Editor, check automation names, timings, warnings and failures, run relevant regressions and obtain independent reviews. Treat synthetic outcomes separately from HTTP and rendered results.
- [ ] Identify the remaining routed input and graphical checks. Preserve all existing live and desktop requirements. The later rendered pilot owns physical focus, hit testing, clipping, obstruction and presentation.
