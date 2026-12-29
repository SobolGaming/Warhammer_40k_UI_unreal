"""Offline, synthetic checks for the isolated request profiler. No Core or sockets."""

from contextlib import redirect_stderr, redirect_stdout
from http.server import BaseHTTPRequestHandler
import io
import json
from pathlib import Path
import runpy
import sys
import time
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, Mock, patch


HERE = Path(__file__).resolve()
tool = SimpleNamespace(**runpy.run_path(str(HERE.with_name("profile_core_requests.py"))))


class Adapter:
    def rules_catalog_provider(self):
        pass

    def handle(self, **request):
        self.received = request
        return 422 if request["body"] else 200


def synthetic_server(*, host, port, api):
    class Handler(BaseHTTPRequestHandler):
        def setup(self):
            self.rfile, self.wfile = io.BytesIO(self.request), io.BytesIO()

        def do_GET(self):
            body = self.rfile.read()
            code = 400 if body == b"bad" else api.handle(
                method=self.command, path=self.path, body=body, authorization=self.headers["Authorization"])
            self.send_response(code)
            self.end_headers()

        do_POST = do_GET

    return SimpleNamespace(host=host, port=port, api=api, RequestHandlerClass=Handler)


def submit(server, request):
    raw = request.replace("\n", "\r\n").encode()
    server.RequestHandlerClass(raw, ("private", 1234), server)


class ProfileTests(unittest.TestCase):
    def test_serial_requests_preserve_inputs_and_record_only_anonymous_spans(self):
        stream, errors = io.StringIO(), io.StringIO()
        profile = tool.Profile(Mock(wraps=stream))
        with (patch.object(time, "time_ns", return_value=1000),
              patch.object(time, "perf_counter_ns", side_effect=(1, 3, 7, 11, 12, 14, 17, 20, 21, 24)),
              patch.object(time, "thread_time_ns", side_effect=(1, 4, 6, 8), create=True),
              redirect_stderr(errors)):
            server = profile.server(synthetic_server, Adapter)
            self.assertEqual((server.host, server.port), ("127.0.0.1", 19159))
            submit(server, "GET /sessions/private/events?cursor=private HTTP/1.0\n\n")
            submit(server, "POST /sessions/private/commands HTTP/1.0\nAuthorization: private\n\nprivate")
            self.assertEqual(server.api.received, dict(method="POST", path="/sessions/private/commands",
                                                       body=b"private", authorization="private"))
            submit(server, "POST /sessions HTTP/1.0\n\nbad")
        self.assertFalse(profile.failed.is_set())
        self.assertEqual(errors.getvalue(), "")
        self.assertEqual(profile.output.flush.call_count, 3)
        self.assertEqual([json.loads(line) for line in stream.getvalue().splitlines()], [
            dict(seq=1, method="GET", kind="events", status=200, start_ns=1000, elapsed_ns=10, api_ns=4, cpu_ns=3),
            dict(seq=2, method="POST", kind="command", status=422, start_ns=1000, elapsed_ns=8, api_ns=3, cpu_ns=2),
            dict(seq=3, method="POST", kind="create", status=400, start_ns=1000, elapsed_ns=3, api_ns=0, cpu_ns=None),
        ])

    def test_routes_and_missing_thread_clock(self):
        for path, expected in (("/rules-catalog", "catalog"), ("/sessions/a/catalog", "catalog"),
                               ("/sessions/a", "metadata"), ("/sessions/a/projection?x=y", "view"),
                               ("/sessions/a/commands", "other"), ("/sessions/a/b/events", "other")):
            with self.subTest(path=path):
                self.assertEqual(tool.kind("GET", path), expected)
        profile = tool.Profile(io.StringIO())
        with patch.object(time, "thread_time_ns", None, create=True):
            submit(profile.server(synthetic_server, Adapter), "GET /unknown HTTP/1.0\n\n")
        self.assertIsNone(json.loads(profile.output.getvalue())["cpu_ns"])

    def test_ambiguous_or_incomplete_runs_fail(self):
        request = "GET /sessions/private HTTP/1.0\n\n"
        for case in ("overlap", "limit", "transport", "request", "write"):
            with self.subTest(case=case), redirect_stderr(io.StringIO()) as errors:
                profile = tool.Profile(io.StringIO())
                server = profile.server(synthetic_server, Adapter)
                if case == "overlap":
                    with profile.active:
                        submit(server, request)
                elif case == "limit":
                    profile.seq = tool.MAX_REQUESTS
                    submit(server, request)
                elif case == "transport":
                    submit(server, "PUT /private HTTP/1.0\n\n")
                elif case == "request":
                    with patch.object(Adapter, "handle", side_effect=RuntimeError("private")), self.assertRaises(RuntimeError):
                        submit(server, request)
                    server.handle_error("private", "private")
                else:
                    profile.output.close()
                    with self.assertRaises(ValueError):
                        submit(server, request)
                self.assertTrue(profile.failed.is_set())
                self.assertEqual(errors.getvalue(), "")

    def test_paths_bounds_and_redacted_startup_failure(self):
        out, stop = HERE.with_name("new.jsonl"), HERE.with_name("stop")
        with patch.dict(tool.validate.__globals__, PRIVATE=HERE.parent):
            tool.validate(out, stop, 3600)
            for args in ((Path("local.jsonl"), stop, 1), (out, out, 1), (out, HERE, 1),
                         (out, HERE.parents[1] / "stop", 1), (out, stop, 0), (out, stop, 3601),
                         (out.with_suffix(".txt"), stop, 1), (out.parent / "../new.jsonl", out.parent / "../stop", 1)):
                with self.subTest(args=args), self.assertRaises(ValueError):
                    tool.validate(*args)
        console = io.StringIO()
        with (patch.object(sys, "argv", ["host", "--output", "private", "--shutdown-file", "private"]),
              redirect_stdout(console), redirect_stderr(console)):
            self.assertEqual(tool.main(), 1)
        self.assertEqual(console.getvalue(), "FAILED\n")

    def test_shutdown_and_timeout_close_the_listener(self):
        for timed_out in (False, True):
            profile, server, stop = tool.Profile(io.StringIO()), MagicMock(), HERE.with_name("stop")
            server.handle_request.side_effect = lambda: server.process_request("socket", "private")
            server.process_request.side_effect = lambda connection, address: server.shutdown_request(connection)
            with (self.subTest(timed_out=timed_out), patch.object(Path, "is_file", side_effect=[False, True]),
                  patch.object(time, "monotonic", side_effect=[0, int(timed_out)])):
                if timed_out:
                    with self.assertRaises(RuntimeError):
                        profile.serve(server, stop, 1, io.StringIO())
                else:
                    profile.serve(server, stop, 1, io.StringIO())
                self.assertEqual(server.handle_request.call_count, int(not timed_out))
                server.__exit__.assert_called_once()


if __name__ == "__main__":
    unittest.main()
