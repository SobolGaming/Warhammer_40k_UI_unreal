# Current Core launch profiles

The [migration plan](../plans/unreal-migration-plan.md#supported-core-contracts) limits active support to three integrated contracts. This launcher maintenance change starts at `b1abf3ba32839d0d78ba6e3956fca17ef7c125ae`. There are no new server features, changes to player or spectator behavior, packaged game changes, graphical tests or manual criteria.

## Acceptance

- [ ] Match Windows preparation, host, player, package checks and Python Attach choices to the current client. Keep the exact existing 49.5.0, 49.4.0 and 49.3.0 pins, default, arguments, credentials and ownership checks. Maintain Attach-only delayed spectator support on 49.4.0 and 49.3.0.
- [ ] Refuse 46.0.0, 44.5.0 and 44.3.33 before process launch or installation. Remove inactive special cases from normal launch tooling. Preserve old evidence and parser regression inputs. No conversion of sessions, deletion of local environments or changes to the reference checkout.
- [ ] Exercise the launcher, host and profile controls, review the active instructions and obtain independent source reviews. No reduction to gameplay checks.
