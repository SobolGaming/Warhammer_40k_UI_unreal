# Current Core launch profiles

**Version history.** Use [Core startup](core-startup.md) for the current version table and commands. P10-C496 adopts 49.6.0 for standard player setup, retains 49.5.0 and makes 49.4.0 the default and only delayed viewer (setup only). Older launchers, including the 49.3.0 observer for battle and completed games, require the original client and Core. The following record describes the previous three versions.

The [migration plan](../plans/unreal-migration-plan.md#supported-core-contracts) limits active support to three integrated contracts. This launcher maintenance change starts at `b1abf3ba32839d0d78ba6e3956fca17ef7c125ae`. There are no new server features, changes to player or spectator behavior, packaged game changes, graphical tests or manual criteria.

## Acceptance

- [x] Match Windows preparation, host, player, package checks and Python Attach choices to the current client. Keep the exact existing 49.5.0, 49.4.0 and 49.3.0 pins, default, arguments, credentials and ownership checks. Maintain Attach-only delayed spectator support on 49.4.0 and 49.3.0.
- [x] Refuse 46.0.0, 44.5.0 and 44.3.33 before process launch or installation. Remove inactive special cases from normal launch tooling. Preserve old evidence and parser regression inputs. No conversion of sessions, deletion of local environments or changes to the reference checkout.
- [x] Exercise the launcher, host and profile controls, review the active instructions and obtain independent source reviews. No reduction to gameplay checks.

## Verification on 2026-12-29 UTC

On Windows x64, [the offline launcher checks](p5-attached-defender-495.md#check-the-launchers-offline) passed all 301 cases against scripts `97a22bde3964bd2a8f201aa3f99d5e26567ef07d` and again at `65115d022fbf7d8b79b65725c51dcddc391b8911`. New checks exercise retired choices at parameter binding, including the installer and package runner with inert arguments. The first isolated preparation parameter test lacked a script directory for its default reference path. Giving the test a dummy root fixed the harness. Neither the tests nor preparation changed the sibling checkout.

For all three profiles the implementer also compared the PowerShell and Python pins, checked the prepared Windows environments and called `verify_core_reference` and `verify_installed_core` with each corresponding Python 3.14 interpreter in isolated mode. Each exact source, build and resource verification passed. No client, live server, package or rendered test was needed for these changes. Linux remains untested. The private results are in `.local/development/279` in the profiling worktree.

The independent CODE review passed on `97a22bde`. Requirements review identified outdated historical instructions. The revised guides distinguish client sources from guide and tooling revisions. Checked each archived guide against Git and verified the recorded version flags in the corresponding scripts. Fresh requirements review passed on `da07ebc0753edb2bd40eb3d154b313bcc84feb72`. Only documentation changed after CODE review. Reviewers used read-only local source and supplied evidence without inherited conversation, memory, approvals, network, author notes, peer verdicts or test execution.
