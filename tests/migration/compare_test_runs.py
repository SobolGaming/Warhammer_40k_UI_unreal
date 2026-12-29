"""Replay four archived final runs. Hypothetical schedules only, no test filtering."""

import argparse
import json
import runpy
from pathlib import Path
from statistics import median

reader = runpy.run_path(str(Path(__file__).with_name("profile_run_spans.py")))
ODD = {"PairReturnHoldDeepFirst495", "FixedMovementScoutFirst495"}
EVEN = {"PairReturnHoldScoutFirst495", "TacticalDrawADeepFirst495"}
PAID = "AttachedShadowLordUseShooter495"
STAGES = {259: "PassWarp", 260: "PassBinding", 261: "PassDeath", 262: "DefenderUnit"}


def proposal(run, slot, *, full=True, affected=()):
    """Model only the reviewed 49.5 attached cases, in recorded execution order."""
    suffix = STAGES[run["pr"]] + "495"
    free = {"AttachedCommanderWreathed" + suffix, "AttachedShadowLord" + suffix}
    roster = ODD | EVEN | free | {PAID}
    affected = set(affected)
    games = [s for s in run["spans"] if s["phase"] == "live"]
    if (run["contract"] != "49.5.0" or sorted(s["name"] for s in games) != sorted(roster)
            or sorted(run["expectedLive"]) != sorted(roster) or not affected <= roster
            or not all(s["passed"] == 1 for s in games)):
        raise ValueError("Unreviewed live coverage")
    if type(slot) is not int or slot < 1:
        raise ValueError("Unknown merge slot")
    sweep = full or slot % 5 == 0
    keep = roster if sweep else (ODD if slot % 2 else EVEN) | free | affected
    due = slot + 5 - slot % 5
    return dict(slot=slot, nextFullSlot=due, reason="full" if sweep else "eligible attached only",
                required=[s["name"] for s in games if s["name"] in keep],
                deferred=[dict(name=s["name"], due=due if s["name"] == PAID else slot + 1)
                          for s in games if s["name"] not in keep],
                deferredSeconds=sum(s["seconds"] for s in games if s["name"] not in keep))


def potential(run):
    # Use the same workload in each of the five slots. These are separate
    # what-if experiments. No profiler times or assumed speedup from PR #274.
    schedule = [proposal(run, i, full=False) for i in range(1, 6)]
    rows = run["spans"]
    unit, = [r for r in rows if r["phase"] == "unit"]
    history, = [r for r in rows if r["phase"] == "history"]
    desktop, = [r for r in rows if r["phase"] == "desktop" and r["name"] == "two"]
    # Python and the serial build/Editor/package lane must both finish before
    # live acceptance. Account for how much the shorter lane can hide.
    end = reader["utc"]
    lead = (max(end(r["endUtc"]) for r in rows if r["phase"] == "package")
            - end(history["endUtc"])).total_seconds()
    savings = dict(eligibleLiveRotation=sum(s["deferredSeconds"] for s in schedule),
                   desktopTwoToFiveMinutes=4 * max(0, desktop["seconds"] - 300),
                   quarterOffHistoryExecution=5 * min(max(0, -lead), history["testSeconds"] / 4))
    if "draughtCommandSeconds" in unit:
        savings["quarterOffDraughtCommand"] = 5 * min(max(0, lead), unit["draughtCommandSeconds"] / 4)
    return dict(eligibleSchedule=schedule, forcedFull=proposal(run, 1), secondsPerFive=savings,
                packageEndMinusHistoryEndSeconds=lead)


def compare(root):
    indexes = Path(__file__).resolve().parents[2] / "docs/plans/evidence"
    runs = []
    for pr, stage in STAGES.items():
        tag = "p5attached" + stage.removeprefix("Pass").removesuffix("Unit").lower() + "495"
        native, = indexes.glob(f"*-{tag}-native.json")
        visible, = indexes.glob(f"*-{tag}-visible.json")
        run = reader["profile"](root, native, visible)
        if run["pr"] != pr:
            raise ValueError("Unexpected archived run")
        runs.append(dict(**run, model=potential(run)))
    samples = {}
    for run in runs:
        for key, seconds in run["model"]["secondsPerFive"].items():
            samples.setdefault(key, []).append(seconds)
    ranking = [dict(experiment=k, samples=len(v), medianSeconds=median(v),
                    minSeconds=min(v), maxSeconds=max(v)) for k, v in samples.items()]
    return dict(runs=runs, estimatedSavingsPerFive=sorted(ranking, key=lambda r: -r["medianSeconds"]),
                limits="Model only. Four eligible slots then full. Hold gaps fixed, no contention model. "
                       "Do not sum. No savings proven and no deferred test earns a pass.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", required=True, type=Path, help="Checkout with private evidence")
    try:
        print(json.dumps(compare(parser.parse_args().root), indent=2, allow_nan=False))
    except (OSError, ValueError, KeyError, TypeError, OverflowError):
        parser.error("Missing, inconsistent or unsupported final-run evidence")
