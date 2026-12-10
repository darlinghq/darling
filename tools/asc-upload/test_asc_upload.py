# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

from contextlib import ExitStack, redirect_stderr, redirect_stdout
import hashlib
from http.client import HTTPConnection
from http.server import BaseHTTPRequestHandler, HTTPServer
import io
import json
from pathlib import Path
import plistlib
import tempfile
from threading import Thread
import unittest
from unittest.mock import patch
import zipfile

import asc_upload


TOKEN = "mock.header.signature"
STORAGE_URL = "https://storage.example.invalid/part%2F"
SIGNED_QUERY = "?signature=mock%2Bsecret&part="
CREATE = "/v1/buildUploads"
RESERVE = "/v1/buildUploadFiles"
COMMIT = RESERVE + "/file-id"
STATUS = CREATE + "/upload-id"


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def serve(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.server.calls.append((self.command, self.path, self.headers, body))
        status, headers, payload = self.server.replies.pop(0)
        self.send_response(status)
        for name, value in headers.items():
            self.send_header(name, value)
        self.end_headers()
        if payload is not None:
            self.wfile.write(json.dumps(payload).encode())

    do_GET = do_POST = do_PATCH = do_PUT = serve


class UploadTests(unittest.TestCase):
    def setUp(self):
        self.contexts = ExitStack()
        self.addCleanup(self.contexts.close)
        self.api = self.server()
        self.storage = self.server()
        self.contexts.enter_context(patch.object(asc_upload.http.client, "HTTPSConnection",
                                       side_effect=self.loopback_connection))
        directory = Path(self.contexts.enter_context(tempfile.TemporaryDirectory()))
        self.ipa = directory / "Distribution App.ipa"
        self.write_ipa({"CFBundleShortVersionString": "1.2", "CFBundleVersion": "34"})
        self.bytes = self.ipa.read_bytes()

    def server(self):
        server = self.contexts.enter_context(HTTPServer(("127.0.0.1", 0), Handler))
        server.calls = []
        server.replies = []
        thread = Thread(target=server.serve_forever, kwargs={"poll_interval": 0.01})
        thread.start()
        self.addCleanup(thread.join)
        self.addCleanup(server.shutdown)
        return server

    def loopback_connection(self, host, port, timeout):
        servers = {
            ("api.appstoreconnect.apple.com", None): self.api,
            ("storage.example.invalid", 443): self.storage,
        }
        server = servers[host, port]
        return HTTPConnection("127.0.0.1", server.server_port, timeout=min(timeout, 2))

    def write_ipa(self, info):
        with zipfile.ZipFile(self.ipa, "w") as archive:
            archive.writestr("Payload/Test.app/Info.plist", plistlib.dumps(info, fmt=plistlib.FMT_BINARY))
            archive.writestr("Payload/Test.app/PlugIns/Test.appex/Info.plist", b"ignored")

    def begin(self, operations):
        self.api.replies.extend([
            (201, {}, {"data": {"type": "buildUploads", "id": "upload-id"}}),
            (201, {}, {"data": {"type": "buildUploadFiles", "id": "file-id",
                               "attributes": {"uploadOperations": operations}}}),
        ])

    def part(self, offset, length):
        return {"method": "PUT", "offset": offset, "length": length,
                "url": STORAGE_URL + SIGNED_QUERY + str(offset),
                "requestHeaders": [{"name": "Content-Type", "value": "application/octet-stream"},
                                   {"name": "X-Storage-Part", "value": str(offset)}]}

    def processing(self, state):
        self.api.replies.append((200, {}, {"data": {
            "id": "upload-id", "type": "buildUploads",
            "attributes": {"state": {"state": state, "errors": [{"description": STORAGE_URL}]}}
        }}))

    def run_cli(self, *args, token=TOKEN):
        stdout, stderr = io.StringIO(), io.StringIO()
        with (patch("sys.stdin", io.StringIO(token + "\n")),
              redirect_stdout(stdout), redirect_stderr(stderr)):
            result = asc_upload.main(args)
        output = stdout.getvalue() + stderr.getvalue()
        for secret in (TOKEN, STORAGE_URL, "mock%2Bsecret"):
            self.assertNotIn(secret, output)
        return result, output

    def run_upload(self, wait=0):
        return self.run_cli("upload", "--app-id", "123", str(self.ipa),
                            "--wait-seconds", str(wait))

    def test_create_reserve_ranges_commit_and_poll(self):
        split = 37
        self.begin([self.part(split, len(self.bytes) - split), self.part(0, split)])
        self.storage.replies.extend([(200, {}, None), (204, {}, None)])
        self.api.replies.append((200, {}, None))
        self.processing("PROCESSING")
        self.processing("COMPLETE")
        with (patch.object(asc_upload.time, "sleep") as sleep,
              patch.object(asc_upload, "BLOCK_SIZE", 16)):
            code, output = self.run_upload(wait=10)
        self.assertEqual(code, 0)
        self.assertEqual(output, "Build upload ID upload-id\nupload-id PROCESSING\nupload-id COMPLETE\n")
        sleep.assert_called_once()

        self.assertEqual([(m, path) for m, path, _, _ in self.api.calls],
                         [("POST", CREATE), ("POST", RESERVE), ("PATCH", COMMIT),
                          ("GET", STATUS), ("GET", STATUS)])
        for _, _, headers, _ in self.api.calls:
            self.assertEqual(headers["Authorization"], f"Bearer {TOKEN}")
        create, reserve, commit = [json.loads(body)["data"]
                                   for _, _, _, body in self.api.calls[:3]]
        self.assertEqual(create, {
            "type": "buildUploads",
            "attributes": {"cfBundleShortVersionString": "1.2", "cfBundleVersion": "34",
                           "platform": "IOS"},
            "relationships": {"app": {"data": {"type": "apps", "id": "123"}}},
        })
        self.assertEqual(reserve, {
            "type": "buildUploadFiles",
            "attributes": {"fileName": self.ipa.name, "fileSize": len(self.bytes),
                           "uti": "com.apple.ipa", "assetType": "ASSET"},
            "relationships": {"buildUpload": {"data": {"type": "buildUploads", "id": "upload-id"}}},
        })
        self.assertEqual(commit, {
            "type": "buildUploadFiles", "id": "file-id", "attributes": {
                "uploaded": True, "sourceFileChecksums": {
                    "file": {"algorithm": "MD5",
                             "hash": hashlib.md5(self.bytes, usedforsecurity=False).hexdigest()},
                },
            },
        })

        self.assertEqual(len(self.storage.calls), 2)
        for (method, path, headers, body), (offset, expected) in zip(
                self.storage.calls, [(0, self.bytes[:split]), (split, self.bytes[split:])]):
            self.assertEqual(method, "PUT")
            self.assertEqual(path, "/part%2F" + SIGNED_QUERY + str(offset))
            self.assertEqual(headers["Content-Length"], str(len(expected)))
            self.assertEqual(headers["Content-Type"], "application/octet-stream")
            self.assertEqual(headers["X-Storage-Part"], str(offset))
            self.assertNotIn("Authorization", headers)
            self.assertNotIn("Transfer-Encoding", headers)
            self.assertEqual(body, expected)

    def test_invalid_plans_stop_before_storage_or_commit(self):
        size = len(self.bytes)
        part = self.part(0, size)
        plans = [
            [], [self.part(1, size - 1)], [self.part(0, size - 1)],
            [self.part(0, 10), self.part(9, size - 9)], [self.part(0, size + 1)],
            [{**part, "url": "http://storage.example.invalid"}],
            [{**part, "requestHeaders": [{"name": "authorization", "value": TOKEN}]}],
            [{**part, "requestHeaders": [{"name": "Content-Length", "value": "1"}]}],
        ]
        for plan in plans:
            with self.subTest(plan=plan):
                self.api.calls.clear()
                self.begin(plan)
                self.assertEqual(self.run_upload()[0], 1)
                self.assertEqual([path for _, path, _, _ in self.api.calls], [CREATE, RESERVE])
                self.assertEqual(self.storage.calls, [])

    def test_storage_errors_and_redirects_do_not_commit(self):
        for status in (307, 403):
            with self.subTest(status=status):
                self.api.calls.clear()
                self.storage.calls.clear()
                self.begin([self.part(0, len(self.bytes))])
                self.storage.replies.append((status, {"Location": STORAGE_URL + SIGNED_QUERY},
                                             {"message": TOKEN + STORAGE_URL}))
                code, output = self.run_upload()
                self.assertEqual(code, 1)
                self.assertIn(f"upload range at byte 0: HTTP {status}", output)
                self.assertEqual([path for _, path, _, _ in self.api.calls], [CREATE, RESERVE])
                self.assertEqual(len(self.storage.calls), 1)

    def test_api_errors_and_redirects_keep_response_private(self):
        for status in (307, 401, 409, 429):
            with self.subTest(status=status):
                self.api.calls.clear()
                self.api.replies.append((status, {"Location": STORAGE_URL + SIGNED_QUERY},
                                         {"message": TOKEN + STORAGE_URL}))
                code, output = self.run_upload()
                self.assertEqual(code, 1)
                self.assertIn(f"create build upload: HTTP {status}", output)
                self.assertEqual(len(self.api.calls), 1)
                self.assertEqual(self.storage.calls, [])

    def test_storage_connection_error_keeps_diagnostics_private(self):
        self.begin([self.part(0, len(self.bytes))])

        def connect(host, port, timeout):
            if host == "storage.example.invalid":
                raise OSError(STORAGE_URL + SIGNED_QUERY + TOKEN)
            return self.loopback_connection(host, port, timeout)

        with patch.object(asc_upload.http.client, "HTTPSConnection", side_effect=connect):
            code, output = self.run_upload()
        self.assertEqual(code, 1)
        self.assertIn("upload range at byte 0: HTTPS request failed", output)
        self.assertEqual([path for _, path, _, _ in self.api.calls], [CREATE, RESERVE])

    def test_commit_failure_never_reports_processing_success(self):
        self.begin([self.part(0, len(self.bytes))])
        self.storage.replies.append((200, {}, None))
        self.api.replies.append((422, {}, {"message": STORAGE_URL}))
        code, output = self.run_upload()
        self.assertEqual(code, 1)
        self.assertIn("Build upload ID upload-id", output)
        self.assertIn("commit IPA: HTTP 422", output)
        self.assertEqual([path for _, path, _, _ in self.api.calls], [CREATE, RESERVE, COMMIT])

    def test_status_is_read_only_and_returns_documented_states(self):
        for state, expected in (("AWAITING_UPLOAD", 2), ("PROCESSING", 2),
                                ("FAILED", 1), ("COMPLETE", 0)):
            with self.subTest(state=state):
                self.processing(state)
                self.assertEqual(self.run_cli("status", "upload-id"), (expected, f"upload-id {state}\n"))
        self.assertEqual([(m, p) for m, p, _, _ in self.api.calls], [("GET", STATUS)] * 4)

    def test_bad_ipa_or_token_stops_before_api_calls(self):
        self.assertEqual(self.run_cli("status", "upload-id", token="")[0], 1)
        for info in (None, {}, {"CFBundleShortVersionString": "1.2", "CFBundleVersion": 34}):
            with self.subTest(info=info):
                if info is None:
                    self.ipa.write_bytes(b"not an IPA")
                else:
                    self.write_ipa(info)
                self.assertEqual(self.run_upload()[0], 1)
        self.assertEqual(self.api.calls, [])


if __name__ == "__main__":
    unittest.main()
