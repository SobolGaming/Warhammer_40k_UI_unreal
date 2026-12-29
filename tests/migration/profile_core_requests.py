"""Disposable Core 49.5.0 diagnostic host. Run only with the prepared Python -I -B -S."""

import argparse
from contextlib import redirect_stderr, redirect_stdout
import json
import os
from pathlib import Path
import runpy
import sys
import threading
import time


ROOT = Path(__file__).resolve().parents[2]
PRIVATE = ROOT / ".local/development"
MAX_REQUESTS = 10_000


def installed_core():
    runtime = Path(sys.prefix).resolve()
    if not (sys.flags.isolated and sys.flags.no_site and sys.dont_write_bytecode
            and sys.version_info[:3] == (3, 14, 5) and runtime.name == "core-49.5.0"
            and Path(sys.executable).resolve() == runtime / "Scripts/python.exe"):
        raise RuntimeError("Use the prepared Core interpreter.")
    sys.path.append(str(runtime / "Lib/site-packages"))
    launcher = runpy.run_path(str(ROOT / "scripts/Start-Client.py"))
    launcher["verify_installed_core"]("49.5.0")
    from warhammer40k_core.adapters.external_contract import EXTERNAL_CONTRACT_VERSION
    from warhammer40k_core.adapters.http_transport import create_http_server
    from warhammer40k_core.adapters.server import AdapterGameServer

    if EXTERNAL_CONTRACT_VERSION != "49.5.0":
        raise RuntimeError("Wrong Core contract.")
    return create_http_server, AdapterGameServer


def validate(output, shutdown, seconds):
    if not (1 <= seconds <= 3600 and output.suffix == ".jsonl"
            and output != shutdown and output.parent == shutdown.parent
            and output.is_relative_to(PRIVATE) and output.parent.resolve(strict=True) == output.parent):
        raise ValueError("Expected two new sibling files under .local/development and a bounded timeout.")
    for path in (output, shutdown):
        if (os.path.lexists(path) or ":" in path.name or path.name.endswith((" ", "."))
                or (hasattr(os.path, "isreserved") and os.path.isreserved(path))):
            raise ValueError("Invalid or existing diagnostic file.")


def kind(method, target):
    path = target.partition("?")[0].split("/")
    if method == "GET" and path == ["", "rules-catalog"]:
        return "catalog"
    if method == "POST" and path == ["", "sessions"]:
        return "create"
    if len(path) >= 3 and path[:2] == ["", "sessions"] and path[2]:
        if len(path) == 3 and method == "GET":
            return "metadata"
        if len(path) == 4:
            if method == "GET":
                return {"projection": "view", "events": "events", "catalog": "catalog"}.get(path[3], "other")
            if method == "POST" and path[3] == "commands":
                return "command"
    return "other"


class Profile:
    """One ordered, serial stream. Invalidate ambiguous or incomplete samples."""

    def __init__(self, output):
        self.output = output
        self.active = threading.Lock()
        self.failed = threading.Event()
        self.seq = 0
        self.failure = "unknown"

    def request(self, handler, method, dispatch):
        if not self.active.acquire(timeout=1):
            self.failure = "lock"
            self.failed.set()
            return
        committed = False
        try:
            if self.failed.is_set() or self.seq >= MAX_REQUESTS:
                return
            self.api_ns, self.cpu_ns = 0, None  # HTTP decoding can reject before dispatch.
            start_ns = time.time_ns()
            begin = time.perf_counter_ns()
            dispatch()
            elapsed_ns = time.perf_counter_ns() - begin
            self.seq += 1
            row = dict(seq=self.seq, method=method, kind=kind(method, handler.path), status=handler.status,
                       start_ns=start_ns, elapsed_ns=elapsed_ns, api_ns=self.api_ns, cpu_ns=self.cpu_ns)
            self.output.write(json.dumps(row) + "\n")
            self.output.flush()
            committed = True
        finally:
            if not committed:
                self.failure = "dispatch"
                self.failed.set()
            self.active.release()

    def server(self, create_http_server, adapter):
        profile = self
        cpu = getattr(time, "thread_time_ns", None)

        class MeasuredAPI(adapter):
            def handle(self, **request):
                started = cpu() if cpu else None
                begin = time.perf_counter_ns()
                response = super().handle(**request)
                profile.api_ns = time.perf_counter_ns() - begin
                profile.cpu_ns = cpu() - started if cpu else None
                return response

        api = MeasuredAPI()
        # Managed runs also read the catalog before the game. Pay cold provider
        # initialization in hostReadySeconds, before the normal 3 s Attach check.
        # This makes the client request a warm sample, never a cold-start claim.
        api.rules_catalog_provider()
        server = create_http_server(host="127.0.0.1", port=19159, api=api)

        class MeasuredHandler(server.RequestHandlerClass):
            timeout = 30

            def do_GET(self):
                profile.request(self, "GET", super().do_GET)

            def do_POST(self):
                profile.request(self, "POST", super().do_POST)

            def log_request(self, code="-", size="-"):
                self.status = int(code)

            def log_message(self, *args):
                profile.failure = "message"
                profile.failed.set()  # Suppress request text on transport errors.

        server.RequestHandlerClass = MeasuredHandler
        def failed(*args):
            profile.failure = "handler"
            profile.failed.set()  # No request traceback.

        server.handle_error = failed
        server.timeout = 0.1
        return server

    def serve(self, server, shutdown, seconds, console):
        # The production server uses daemon workers. Count from socket admission
        # through shutdown, including reads that haven't reached do_GET/POST yet.
        pending = set()
        idle = threading.Condition()
        process, finish = server.process_request, server.shutdown_request

        def admit(connection, address):
            with idle:
                pending.add(connection)
            process(connection, address)

        def release(connection):
            finish(connection)
            with idle:
                pending.discard(connection)
                idle.notify()

        with server:
            server.process_request, server.shutdown_request = admit, release
            if os.path.lexists(shutdown):
                raise ValueError("Stale shutdown marker.")
            deadline = time.monotonic() + seconds
            print("READY", file=console, flush=True)
            while not self.failed.is_set() and not shutdown.is_file():
                if time.monotonic() >= deadline:
                    self.failed.set()
                    break
                server.handle_request()
        with idle:
            if not idle.wait_for(lambda: not pending, timeout=5) or self.failed.is_set():
                raise RuntimeError("Core request capture failed.")


def main():
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--shutdown-file", type=Path, required=True)
    parser.add_argument("--timeout-seconds", type=int, default=1800)
    console = sys.stdout
    with open(os.devnull, "w") as sink, redirect_stderr(sink):
        args = parser.parse_args()
        # Only emit fixed status markers even when a dependency fails.
        with redirect_stdout(sink):
            try:
                validate(args.output, args.shutdown_file, args.timeout_seconds)
                core = installed_core()
                with args.output.open("x", encoding="utf-8", newline="\n") as output:
                    profile = Profile(output)
                    profile.serve(profile.server(*core), args.shutdown_file, args.timeout_seconds, console)
            except (Exception, KeyboardInterrupt):
                print("FAILED" if "profile" not in locals() else "FAILED " + profile.failure, file=console, flush=True)
                return 1
    print("STOPPED", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
