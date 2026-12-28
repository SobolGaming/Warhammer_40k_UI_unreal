# Offline history discovery

This test tooling change follows [the unit test optimization](unit-test-performance.md). The [migration plan](../plans/unreal-migration-plan.md) owns client acceptance. The baseline is `afde8f4db5b937b790cfb188715774eec5423d95`. Only synthetic Python histories are in scope. There is no manual, graphical, Core or package test for this change.

## Acceptance

- [ ] Reduce repeated work during discovery. Use the standard unittest loader and the existing `test_prepare_*.py` pattern. Include the same 1,944 test identities in the same order and execute each once. Keep all assertions and integration checks.
- [ ] Reuse only immutable compiled code within one discovery pass. Load files normally and execute them in fresh namespaces. Preserve changed source, filenames, exceptions and independent mutations. Restore ordinary behavior before tests run, including when discovery raises. Leave the normal discovery command available.
- [ ] Fail the run for missing tests, failures, errors, unexpected successes or skips. Exercise passing and failing controls, obtain fresh code and requirements reviews, and report both discovery and execution time. Do not claim an improvement from omitting tests.

## Commands

From the Unreal repository root on Windows with Python 3.12, run one of these in PowerShell. Use a fresh process per run. Replace 1944 with the expected count on later revisions. Check the exit code and compare the reported number of tests to the expected count for the candidate.

```powershell
python -I -B tests/migration/run_history_tests.py --expected 1944
if ($LASTEXITCODE) { throw 'History suite failed' }
```

For an independent comparison, use the original command.

```powershell
python -I -B -m unittest discover -s tests/migration -p 'test_prepare_*.py'
if ($LASTEXITCODE) { throw 'Standard discovery failed' }
```
