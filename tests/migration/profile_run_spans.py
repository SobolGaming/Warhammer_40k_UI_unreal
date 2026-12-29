"""Reconstruct the measured parts of a final Windows run (#259–262). Read-only."""

import argparse
import hashlib
import json
import re
from collections import Counter
from datetime import datetime, timedelta
from pathlib import Path
from statistics import median


# SHA-256 of json.dumps([native, visible], sort_keys=True). Each reviewed pair
# binds the runtime, launch checkpoint, package, selectors and private digests.
PAIRS = {
    "041cb921f34cec1a5b3a792a870dd77f73c6300e026025ef2d905ca504408eef": 259,
    "1b3fddd585902d1a4ad518c49c68291aaf8a8de0e22cf2dddcae7737b9e32a44": 260,
    "4b503bfeac1d680aced0e2d5a2643ceda83289b9d5f2becd2745c93df4358ca8": 261,
    "a90370a3fd5970ddd3322c35524e2a86b087778fd35ceadc286d3b971b93d032": 262,
}
PACKAGE = ("Resources", "Managed", "Attach", "Earlier", "Default")
RESOURCES = {"Warhammer.RuntimeData." + name for name in
             ("CanonicalSession", "MissingSessionFails", "CorruptSessionFails", "StartupResources")}
INTEGRATION = {"Warhammer.LiveCore.Integration." + name for name in
               ("RealSessionAction", "ReopenSessionAction", "LocalPlayerHandoffAction")}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def indices(native, visible):
    n, v = json.loads(native.read_bytes()), json.loads(visible.read_bytes())
    digest = hashlib.sha256(json.dumps([n, v], sort_keys=True).encode()).hexdigest()
    require(digest in PAIRS, "unrecognized index pair")
    return PAIRS[digest], n, v


def verified_bytes(root, ref):
    path = (root / ref["privatePath"]).resolve()
    require(path.is_relative_to(root / ".local"), "outside private evidence tree")
    data = path.read_bytes()
    require(hashlib.sha256(data).hexdigest() == ref["sha256"].lower(), "report digest mismatch")
    return data


def private(root, ref):
    return json.loads(verified_bytes(root, ref))


def command_activity(data):
    """Whole-second access log gaps include every delay between two responses."""
    counts, commands = Counter(), []
    for line in data.decode("utf-8").splitlines():
        match = re.search(r'\[(\d\d/\w+/\d+ \d\d:\d\d:\d\d)\] "(GET|POST) ([^ ?]+)[^"]+" (\d{3}) ', line)
        require(match, "unexpected access log format")
        stamp, method, path, status = match.groups()
        # Export no path, host, player, cursor, query string or log text.
        category = next((k for k in ("commands", "projection", "events") if path.endswith("/" + k)), "other")
        counts[f"{method} {status} {category}"] += 1
        if method == "POST" and category == "commands":
            commands.append(datetime.strptime(stamp, "%d/%b/%Y %H:%M:%S"))
    gaps = [(b - a).total_seconds() for a, b in zip(commands, commands[1:])]
    require(gaps and min(gaps) >= 0, "missing or unordered commands")
    return dict(counts=dict(counts), medianGapSeconds=median(gaps), maxGapSeconds=max(gaps),
                largestGapAfterCommand=gaps.index(max(gaps)) + 1)


def unit_export(pr, native):
    if pr == 259:
        return None
    if pr == 260:
        # The next measured run linked its predecessor's raw Editor export.
        folder = Path(__file__).resolve().parents[2] / "docs/plans/evidence"
        number, following, _ = indices(folder / "2026-12-28-p5attacheddeath495-native.json",
                                       folder / "2026-12-29-p5attacheddeath495-visible.json")
        require(number == 261, "wrong comparison index")
        sample = following["testSeconds"]["previous"]
    else:
        sample = native["testSeconds"]["current"]
    ref = sample["editorTestIndex"]
    run = Path(native["native"]["UnitAndCamera"]["report"]["privatePath"]).parent
    require(sample["source"] == native["runtimeSource"]
            and Path(ref["privatePath"]) == run / "report/index.json", "wrong editor export")
    return ref


def utc(value):
    require(re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d{1,7})?Z", value), "invalid UTC")
    return datetime.fromisoformat(value)


def interval(start, end):
    require(start < end, "empty or reversed span")
    return dict(startUtc=start.isoformat().replace("+00:00", "Z"),
                endUtc=end.isoformat().replace("+00:00", "Z"), seconds=(end - start).total_seconds())


def bounds(report):
    return utc(report["startedUtc"]), utc(report["finishedUtc"])


def timeline(spans):
    """Merge UTC intervals. Only histories may overlap the serialized game/build work."""
    spans.sort(key=lambda row: utc(row["startUtc"]))
    first = cursor = serial = utc(spans[0]["startUtc"])
    gaps, phases = [], {}
    for row in spans:
        start, end = utc(row["startUtc"]), utc(row["endUtc"])
        require(0 < row["seconds"] == (end - start).total_seconds(), "inconsistent span")
        phase = row["phase"]
        if phase != "history":
            require(serial <= start, "overlapping serialized work")
            serial = end
        if cursor < start:
            gaps.append(interval(cursor, start))
        cursor = max(cursor, end)
        phases[phase] = phases.get(phase, 0) + row["seconds"]
    gap = sum(row["seconds"] for row in gaps)
    wall = (cursor - first).total_seconds()
    union = round(wall - gap, 6)
    headless = max(utc(row["endUtc"]) for row in spans if row["phase"] != "desktop")
    return dict(spans=spans, gaps=gaps, phaseSeconds={k: round(v, 6) for k, v in phases.items()},
                wallSeconds=wall, unionSeconds=union, gapSeconds=round(gap, 6),
                overlapSeconds=round(sum(phases.values()) - union, 6),
                headlessWallSeconds=(headless - first).total_seconds())


def history(report, expected):
    # No start timestamp. Anchor the two measured durations at verifier completion.
    lines = report["output"].splitlines()
    require(report["count"] == expected and len(lines) == 7 and lines[2] == "." * expected
            and lines[-1] == "OK", "history membership or outcome")
    found = re.fullmatch(rf"Discovered {expected} tests in (\d+\.\d+)s, ordered ID SHA256 ([a-f0-9]{{64}})", lines[1])
    ran = re.fullmatch(rf"Ran {expected} tests in (\d+\.\d+)s", lines[4])
    require(found and ran, "history timings")
    discovery, tests = float(found[1]), float(ran[1])
    require(discovery > 0 and tests > 0, "history duration")
    end = utc(report["finishedUtc"])
    return dict(phase="history", name="Python", passed=expected, startEstimated=True,
                orderedIdSha256=found[2], discoverySeconds=discovery, testSeconds=tests,
                **interval(end - timedelta(seconds=discovery + tests), end))


def identities(report, count, field="fullTestPath", *, summary=True):
    tests = report["tests"]
    names = [test[field] for test in tests]
    require(len(names) == len(set(names)) == count, "missing or duplicate test")
    require(all(test["state"] == "Success" and test["errors"] == test["warnings"] == 0
                for test in tests), "unsuccessful test")
    if summary:
        require(report["succeeded"] == count and all(report[key] == 0 for key in
                ("succeededWithWarnings", "failed", "notRun", "inProcess")), "incomplete suite")
    return names


def profile(root: Path, native: Path, visible: Path) -> dict:
    root = root.resolve()
    pr, n, v = indices(native, visible)
    source, launch = n["runtimeSource"], v["launchCheckpoint"]
    cases, package = n["native"], n["package"]
    binary = package["executableSha256"]
    require(source == v["runtimeSource"] and binary == v["visibleInstallation"]["sha256"].lower(),
            "mixed candidate")

    def result(ref, head=source, status="PASS"):
        report = private(root, ref)
        require(report["sourceHead"] == head and report["status"] == status, "source or outcome")
        return report

    def check_binary(report):
        require(all(report[key]["sha256"].lower() == binary for key in ("binaryBefore", "binaryAfter")),
                "wrong executable")

    def host(case, name):
        owner = private(root, case["owner"])
        version, commit = {"Earlier": ("earlierContract", "earlierCommit"),
                           "Default": ("defaultContract", "defaultCommit")}.get(name, ("contract", "coreCommit"))
        require(owner["owned"] and owner["status"] == "STOPPED" and not owner["forcedTermination"]
                and owner["contractVersion"] == n[version] and owner["coreCommit"] == n[commit], "host")
        start, ready, shutdown, end = (utc(owner[k]) for k in
                                      ("createdUtc", "readyUtc", "shutdownRequestedUtc", "stoppedUtc"))
        require(start < ready < shutdown <= end, "host chronology")
        return start, ready, end

    build = result(package["buildResult"], status="PACKAGE_CREATED_RUNTIME_UNVERIFIED")
    require(bounds(build) == bounds(package) and build["exitCode"] == 0, "build")
    offline = result(n["offlineReport"])
    require(offline["tests"] == n["offlinePassed"], "launcher counts")
    verifier = n["offlineVerifier"]
    spans = [dict(phase="build", name="Build", **interval(*bounds(build))),
             history(result(verifier["report"]), verifier["passed"])]

    unit = cases["UnitAndCamera"]
    report = result(unit["report"])
    names = identities(report, unit["passed"], summary=False)
    require(all(name.startswith(("Warhammer.LiveCore.Unit.", "Warhammer.LiveCore.Camera."))
                for name in names) and report["exitCode"] == 0, "unit suite")
    row = dict(phase="unit", name="UnitAndCamera", passed=len(names), **interval(*bounds(report)),
               orderedIdSha256=hashlib.sha256("\n".join(names).encode()).hexdigest())
    ref = unit_export(pr, n)
    if ref:
        raw = private(root, ref)
        require(identities(raw, len(names)) == names, "editor export membership")
        command = names.index("Warhammer.LiveCore.Unit.Attached495.DraughtCommand")
        row.update(bodySeconds=raw["totalDuration"], draughtCommandSeconds=raw["tests"][command]["duration"])
        require(0 < row["draughtCommandSeconds"] <= row["bodySeconds"] <= row["seconds"], "unit timings")
    spans.append(row)

    for name in PACKAGE:
        case = cases[name]
        client = result(case["report"])
        check_binary(client)
        count = case["passed"]
        expected = RESOURCES if name == "Resources" else INTEGRATION
        require(set(identities(client["automation"], count, "name")) == expected, "packaged selectors")
        export = Path(case["report"]["privatePath"]).parent / "report/index.json"
        raw = private(root, dict(privatePath=export, sha256=client["raw"]["automationIndex"]["sha256"]))
        require(set(identities(raw, count)) == expected and client["nativeExitCode"] == 0,
                "package export membership")
        outer = result(case["survivalAndStop"]) if name == "Attach" else client
        start, end = bounds(outer)
        opened, closed = bounds(client)
        require(start <= opened < closed <= end, "client chronology")
        if name != "Resources":
            created, ready, stopped = host(case, name)
            require(start <= created < stopped <= end, "packaged host chronology")
            if name == "Attach":
                require(ready <= opened < closed <= stopped, "attach chronology")
        spans.append(dict(phase="package", name=name, passed=count, **interval(start, end)))

    live = sorted(cases.keys() - set(PACKAGE) - {"UnitAndCamera"})
    for name in live:
        case = cases[name]
        record, raw = result(case["record"]), private(root, case["report"])
        require(identities(raw, 1) == ["Warhammer.LiveCore.Setup." + name], "live selector")
        start, ready, end = host(case, name)
        body = raw["totalDuration"]
        require(0 < body <= (end - ready).total_seconds() and end <= utc(record["finishedUtc"]), "live timing")
        spans.append(dict(phase="live", name=name, selector=name, passed=1, **interval(start, end),
                          startupSeconds=(ready - start).total_seconds(), bodySeconds=body))
        if name == "PairReturnHoldDeepFirst495":
            spans[-1]["activity"] = command_activity(verified_bytes(root, case["accessLog"]))

    for name, prefix in (("one", "AttachedCommanderWreathed"), ("two", "AttachedShadowLord")):
        case = v[name]
        selector, = [k for k in live if k.startswith(prefix) and k != "AttachedShadowLordUseShooter495"]
        client = result(case["launch"], launch, "NORMAL_MANUAL_LAUNCHER_ROUTE_CLOSED_UI_RESULTS_SEPARATE")
        check_binary(client)
        verify = result(case["verification"], launch)
        stop = private(root, case["ownerStop"])
        require(client["launcherExit"] == client["gameExit"] == 0 and client["coreCleanupConfirmed"]
                and verify["confirmedViews"] == 2 and stop["status"] == "STOPPED"
                and not stop["forcedTermination"], "desktop completion")
        start, ready, end = host(case, name)
        opened, closed = bounds(client)
        require(ready <= opened < closed <= utc(verify["verifiedUtc"]) <= end, "desktop chronology")
        spans.append(dict(phase="desktop", name=name, selector=selector, **interval(start, end),
                          startupSeconds=(ready - start).total_seconds(),
                          launchSeconds=(closed - opened).total_seconds()))
        if name == "two":
            spans[-1]["activity"] = command_activity(verified_bytes(root, case["hostLog"]))

    launcher = sum(offline["tests"].values())
    total = launcher + sum(row.get("passed", 0) for row in spans)
    require(total == n["automatedPassed"] and len(live) == 7, "incomplete run")
    return dict(pr=pr, runtimeSource=source, coreCommit=n["coreCommit"], contract=n["contract"],
                launchCheckpoint=launch,
                executableSha256=binary, automatedPassed=total, expectedLive=live, launcherPassed=launcher,
                limits="Final run only. Launcher untimed. No independent discovery inventory for Unit or histories. "
                       "Desktop selectors identify corresponding routes. Host spans include client and setup.",
                **timeline(spans))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("--root", "--native", "--visible"):
        parser.add_argument(option, type=Path, required=True)
    try:
        print(json.dumps(profile(**vars(parser.parse_args())), indent=2, allow_nan=False))
    except (OSError, ValueError, KeyError, TypeError, OverflowError):
        parser.error("Missing, inconsistent or unsupported final-run evidence")
