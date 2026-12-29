"""Read a single private Editor diagnostic and emit only aggregate timings."""

from collections import Counter, defaultdict
from dataclasses import dataclass
from datetime import datetime
import json
import math
from pathlib import Path
import re
from statistics import median
import sys


OPENING = "Warhammer.LiveCore.Integration.RealSessionAction"
GAME = "Warhammer.LiveCore.Setup.PairReturnHoldDeepFirst495"
METHOD = dict(catalog="GET", create="POST", command="POST", view="GET", metadata="GET", events="GET")
HOST_FIELDS = {"seq", "method", "kind", "status", "start_ns", "elapsed_ns", "api_ns", "cpu_ns"}
SEND = re.compile(r"send ([0-9]+) ([0-9]+) ([a-z]+)")
REPLY = re.compile(r"reply ([0-9]+) ([0-9]+) ([0-9]+) ([0-9]{3})")
GAME_RESULT = re.compile(
    r"P5-RETURN-HOLD495 order=deep-first .* player-posts=(?P<command>[1-9][0-9]*) "
    r"handoffs=(?P<metadata>[1-9][0-9]*) projection-reads=(?P<view>[1-9][0-9]*)")
SECOND = 1_000_000_000


def require(condition):
    if not condition:
        raise ValueError("Invalid capture")


def unique(pairs):
    result = dict(pairs)
    require(len(result) == len(pairs))
    return result


def positive(value):
    return type(value) in (int, float) and math.isfinite(value) and value > 0


def test_result(report):
    def count(row, field, expected=0):
        require(type(row[field]) is int and row[field] == expected)

    count(report, "succeeded", 1)
    for key in ("succeededWithWarnings", "failed", "notRun", "inProcess"):
        count(report, key)
    test, = report["tests"]
    for key in ("warnings", "errors"):
        count(test, key)
        if key in report:
            count(report, key)
    name = test["fullTestPath"]
    require(name in (OPENING, GAME) and test["state"] == "Success")
    total, duration = report["totalDuration"], test["duration"]
    require(positive(total) and positive(duration))
    require(abs(total - duration) <= 0.001)
    return name, duration, test.get("entries", ())


def validate_game_counts(entries, kinds):
    events = (entry["event"] for entry in entries)
    message, = (event["message"] for event in events
                if event["type"] == "Info" and re.match(r"P5-RETURN-HOLD495\b", event["message"]))
    match = GAME_RESULT.fullmatch(message)
    require(match and Counter(kinds) == {kind: int(count) for kind, count in match.groupdict().items()})


def host_rows(lines):
    rows = []
    previous_end = 0
    for seq, line in enumerate(lines, 1):
        row = json.loads(line, object_pairs_hook=unique)
        require(isinstance(row, dict) and row.keys() == HOST_FIELDS)
        for field in ("seq", "start_ns", "elapsed_ns", "api_ns", "status"):
            require(type(row[field]) is int and row[field] > 0)
        cpu = row["cpu_ns"]
        require(cpu is None or (type(cpu) is int and cpu >= 0))
        require(not rows or (cpu is None) == (rows[0]["cpu_ns"] is None))
        kind = row["kind"]
        require(row["seq"] == seq and METHOD[kind] == row["method"])
        require(row["status"] == (201 if kind == "create" else 200)
                or (kind == "command" and row["status"] == 422))
        require(row["api_ns"] <= row["elapsed_ns"] and row["start_ns"] >= previous_end)
        previous_end = row["start_ns"] + row["elapsed_ns"]
        rows.append(row)
    return rows


@dataclass(frozen=True)
class Request:
    kind: str
    status: int
    sent: int
    received: int
    end: int


def client_rows(lines):
    sends, requests = [], []
    replays = set()
    for line in lines:
        prefix, marker, payload = line.partition("WHLiveTime ")
        if not marker:
            continue
        payload = payload.rstrip()
        # The automation controller echoes earlier Display messages into the same log.
        if re.search(r"\bLogAutomationController: LogTemp: $", prefix):
            require(payload in replays)
            continue
        require(re.search(r"\bLogTemp: Display: $", prefix))
        replays.add(payload + " [log]")
        if match := SEND.fullmatch(payload):
            seq, sent, kind = match.groups()
            sent = int(sent) * 1000
            require(int(seq) == len(sends) + 1 and len(sends) <= len(requests) + 1)
            if requests and len(sends) == len(requests):
                require(sent >= requests[-1].end)
            sends.append((sent, kind))
            continue
        match = REPLY.fullmatch(payload)
        require(match)
        seq, received, end, status = map(int, match.groups())
        received, end = received * 1000, end * 1000
        require(seq == len(requests) + 1 and seq <= len(sends))
        sent, kind = sends[seq - 1]
        require(0 < sent < received <= end and (not requests or requests[-1].end <= received))
        # Reply logging runs on scope exit. A chained send can precede this line.
        if len(sends) > seq:
            require(received <= sends[seq][0] <= end)
        requests.append(Request(kind, status, sent, received, end))
    require(len(sends) == len(requests) > 0)
    return requests


def seconds(values):
    return dict(total=sum(values) / SECOND, median=median(values) / SECOND,
                minimum=min(values) / SECOND, maximum=max(values) / SECOND)


def statistics(rows):
    metrics = {}
    if rows:
        for key, value in rows[0].items():
            metrics[key] = None if value is None else seconds([row[key] for row in rows])
    return dict(count=len(rows), seconds=metrics)


def server_times(row):
    return dict(server=row["elapsed_ns"], api=row["api_ns"], api_cpu=row["cpu_ns"],
                server_other=row["elapsed_ns"] - row["api_ns"])


def summarize(run):
    capture = json.loads((run / "capture.json").read_bytes(), object_pairs_hook=unique)
    report = json.loads((run / "report/index.json").read_bytes(), object_pairs_hook=unique)
    name, duration, entries = test_result(report)
    require(capture["status"] == "CAPTURED" and capture["test"] == name
            and capture["gamePassed"] is True and capture["hostStopped"] is True)
    require(re.fullmatch("[a-f0-9]{40}", capture["source"]) and re.fullmatch("[a-fA-F0-9]{64}", capture["editorModule"]))
    start, finish = (datetime.fromisoformat(capture[key]) for key in ("startedUtc", "finishedUtc"))
    require(start.tzinfo and finish.tzinfo)
    ready, editor = capture["hostReadySeconds"], capture["editorSeconds"]
    elapsed = (finish - start).total_seconds()
    require(positive(ready) and positive(editor) and duration <= editor + 0.001
            and ready + editor <= elapsed + 0.001)
    with (run / "host.jsonl").open(encoding="utf-8") as source:
        host = host_rows(source)
    require(host and start.timestamp() <= host[0]["start_ns"] / SECOND
            and (host[-1]["start_ns"] + host[-1]["elapsed_ns"]) / SECOND <= finish.timestamp())
    with (run / "editor.log").open(encoding="utf-8-sig", errors="replace") as source:
        client = client_rows(source)
    return dict(source=capture["source"], editor_module=capture["editorModule"], editor_seconds=editor,
                host_ready_seconds=ready, elapsed_seconds=elapsed,
                editor_outside_test_seconds=max(0, editor - duration),
                other_harness_seconds=max(0, elapsed - editor - ready),
                **analyze(name, duration, client, host, entries))


def analyze(name, duration, client, host, entries=()):
    bootstrap = []
    if len(host) == len(client) + 1:
        require(host[0]["kind"] == "catalog")
        bootstrap.append(server_times(host[0]))
        host = host[1:]
    kinds = [request.kind for request in client]
    opening = ["catalog", "create", "command", "view"]
    require(kinds[:4] == opening and kinds.count("catalog") == kinds.count("create") == 1)
    if name == OPENING:
        require(kinds == opening + ["command", "view", "view"] and all(r.status != 422 for r in client))
    else:
        # StartObserving starts after the administrator's create/start and initial view.
        validate_game_counts(entries, kinds[len(opening):])
        require(kinds[-1] == "view" and sum(r.status == 422 for r in client) == 2)

    groups = defaultdict(list)
    samples, gaps = [], []
    # Keep the feasible range of the first matched host start in client time.
    # Allow 0.5 ms per sample for timestamp jitter and 100 ppm relative drift
    # between sends. A clock step outside those limits invalidates the capture.
    earliest, latest = -math.inf, math.inf
    for i, (request, row) in enumerate(zip(client, host, strict=True)):
        require((request.kind, request.status) == (row["kind"], row["status"]))
        trip = request.received - request.sent
        require(trip >= row["elapsed_ns"])
        drift = (request.sent - client[i - 1].sent) // 10_000 if i else 0
        relative = row["start_ns"] - host[0]["start_ns"]
        earliest = max(earliest - drift, request.sent - relative - 500_000)
        latest = min(latest + drift, request.received - relative - row["elapsed_ns"] + 500_000)
        require(earliest <= latest)
        overlap = 0
        if i + 1 < len(client):
            gap = client[i + 1].sent - request.end
            gaps.append(max(0, gap))
            overlap = max(0, -gap)
        callback = request.end - request.received
        sample = dict(**server_times(row), round_trip=trip, transport_and_scheduling=trip - row["elapsed_ns"],
                      callback=callback, callback_overlap=overlap, apply=callback - overlap)
        samples.append(sample)
        groups[f"{row['method']} {request.kind} {request.status}"].append(sample)
    window = (client[-1].end - client[0].sent) / SECOND
    require(window <= duration + 0.001)
    return dict(test=name, test_seconds=duration, window_seconds=window,
                outside_window_seconds=max(0, duration - window), host_only_catalog=statistics(bootstrap),
                all_requests=statistics(samples), operations={key: statistics(rows) for key, rows in groups.items()},
                inter_request_gaps=dict(count=len(gaps), seconds=seconds(gaps)),
                limits="Matched by serial order, operation and status across separate clocks. "
                       "Handler intervals must fit trips within 0.5 ms per sample and 100 ppm relative drift. "
                       "Round trip includes server and a residual covering transport, scheduling and instrumentation. "
                       "API includes work beyond game rules. Thread CPU is separate and may be coarse or unavailable. "
                       "Apply excludes callback tails overlapping the next trip. Gaps include zero for chained sends. "
                       "Outside time uses the rounded test duration. A leading host-only catalog is assumed to be startup.")


def main(args):
    if len(args) != 2 or args[0] != "--run":
        print("Usage: summarize_live_timing.py --run DIRECTORY", file=sys.stderr)
        return 2
    try:
        result = json.dumps(summarize(Path(args[1])), indent=2, allow_nan=False)
    except (OSError, ValueError, KeyError, TypeError, OverflowError, RecursionError):
        print("Missing, inconsistent or unsupported live timing evidence.", file=sys.stderr)
        return 1
    print(result)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
