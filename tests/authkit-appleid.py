#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Tests darling-appleid (src/private-frameworks/AuthKit/tool), Darling's own feature, described in the README.md of AuthKit.
# Nothing here is a behaviour of macOS. Only servers of the test's own on 127.0.0.1 are contacted, and the user's settings and
# home directory are not touched.
#
# On macOS, or inside Darling with a Python there:   tests/authkit-appleid.py
#   It builds authkit-appleid-harness.m with $CC $CFLAGS (clang).
# From a Linux host, with a harness that was built for Darling (see build() for the command):
#   tests/authkit-appleid.py --harness /path/on/host --runner "darling shell" --root /Volumes/SystemRoot
#   The guest sees the host's files below the root; servers on the host's 127.0.0.1 can be reached from the guest.
# --slow adds a case that waits for a timeout (90 seconds). Needs the openssl command for the certificates of the TLS cases.
import argparse
import glob
import os
import plistlib
import shlex
import shutil
import ssl
import stat
import subprocess
import sys
import tempfile
import threading
import http.server
import unittest

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import authkit_fake_services as fake

AUTHKIT = os.path.join(HERE, "../src/private-frameworks/AuthKit")
IDENTITY = "Library/Application Support/org.darlinghq.AuthKit/identity.plist"
options = None


def build(directory):
    program = os.path.join(directory, "authkit-appleid-harness")
    sources = [s for s in sorted(glob.glob(AUTHKIT + "/tool/*.m")) if os.path.basename(s) != "main.m"]
    subprocess.run(shlex.split(os.environ.get("CC", "clang")) + ["-fno-objc-arc", "-g", "-Wall", "-I" + AUTHKIT + "/src",
                   "-I" + AUTHKIT + "/tool", os.path.join(HERE, "authkit-appleid-harness.m"),
                   AUTHKIT + "/src/DarlingAnisetteClient.m"] + sources + ["-framework", "Foundation", "-lcurl", "-o", program]
                   + shlex.split(os.environ.get("CFLAGS", "")), check=True)
    return program


def guest(path):
    return options.root + path


class Case(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.services = fake.Services()

    @classmethod
    def tearDownClass(cls):
        cls.services.shutdown()
        cls.services.server_close()

    def setUp(self):
        self.home = os.path.realpath(tempfile.mkdtemp(dir=options.directory))
        self.path = os.path.join(self.home, IDENTITY)
        self.services.reset()

    def tearDown(self):
        self.assertEqual(self.services.bad, [])
        shutil.rmtree(self.home)

    def start(self, mode, *arguments, setting=None):
        base = "http://127.0.0.1:%d/%s" % (self.services.port, mode)
        command = shlex.split(options.runner) + [guest(options.harness), "command", guest(self.home), base,
                                                 base if setting is None else setting] + list(arguments)
        # A stray proxy setting must not send anything elsewhere.
        environment = {name: value for name, value in os.environ.items() if not name.lower().endswith("_proxy")}
        return command, environment

    def run_tool(self, mode, *arguments, setting=None):
        command, environment = self.start(mode, *arguments, setting=setting)
        result = subprocess.run(command, env=environment, capture_output=True, timeout=120)
        self.output = result.stderr.decode()
        self.stdout = result.stdout
        self.assertNotIn("Sanitizer", self.output)
        self.check_secrets()
        return result.returncode

    def check_secrets(self):
        text = self.output + self.stdout.decode(errors="replace")
        for secret in ["server-text", fake.SPIM, fake.CPIM, "X-Injected"]:
            self.assertNotIn(secret, text)
        for identifier in self.services.identifiers:
            self.assertNotIn(identifier.hex(), text.lower().replace("-", ""))
        self.assertFalse([c for c in text if ord(c) < 32 and c != "\n" or c in "\x7f\x85\u202e"], "control characters")

    def files(self):
        directory = os.path.dirname(self.path)
        return sorted(os.listdir(directory)) if os.path.isdir(directory) else []

    def mode_of(self, path):
        return stat.S_IMODE(os.stat(path).st_mode)


class CreateIdentity(Case):
    def test_success(self):
        self.assertEqual(self.run_tool("ok", "create-identity"), 0, self.output)
        self.assertEqual(self.files(), ["identity.plist"])
        self.assertEqual(self.mode_of(self.path), 0o600)
        self.assertEqual(self.mode_of(os.path.dirname(self.path)), 0o700)
        with open(self.path, "rb") as file:
            identity = plistlib.load(file)
        identifier = self.services.identifiers[0]
        self.assertEqual(identity, {"identifier": identifier, "adi_pb": b"adi:" + identifier, "client_info": fake.CLIENT_INFO,
                                    "user_agent": fake.USER_AGENT})
        self.assertIn(self.path[self.path.index("/Library"):], self.output)
        self.assertEqual(self.services.requests, [
            "GET v3/client_info", "GET v3/provisioning_session", "GET apple/gsa.apple.com/grandslam/GsService2/lookup",
            "POST apple/gsa.apple.com/grandslam/MidService/startMachineProvisioning",
            "POST apple/gsa.apple.com/grandslam/MidService/finishMachineProvisioning"])

    def test_existing_identity(self):
        self.assertEqual(self.run_tool("ok", "create-identity"), 0)
        with open(self.path, "rb") as file:
            first = file.read()
        self.services.reset()

        # Not replaced, and nobody is asked for a new one.
        self.assertEqual(self.run_tool("ok", "create-identity"), 1)
        self.assertIn("--replace", self.output)
        self.assertEqual(self.services.requests, [])
        with open(self.path, "rb") as file:
            self.assertEqual(file.read(), first)

        # A failure with --replace leaves it alone.
        self.assertEqual(self.run_tool("ptm-503", "create-identity", "--replace"), 1)
        with open(self.path, "rb") as file:
            self.assertEqual(file.read(), first)
        self.assertEqual(self.files(), ["identity.plist"])

        # Two replacements within a second or so keep two backups.
        os.chmod(os.path.dirname(self.path), 0o755)
        for count in (1, 2):
            self.assertEqual(self.run_tool("ok", "create-identity", "--replace"), 0, self.output)
            backups = [name for name in self.files() if name.startswith("identity.plist.backup-")]
            self.assertEqual(len(backups), count)
            self.assertEqual(len(self.files()), count + 1)
        contents = []
        for name in backups:
            path = os.path.join(os.path.dirname(self.path), name)
            self.assertEqual(self.mode_of(path), 0o600)
            with open(path, "rb") as file:
                contents.append(file.read())
        self.assertIn(first, contents)
        with open(self.path, "rb") as file:
            self.assertNotIn(file.read(), contents)
        self.assertEqual(self.mode_of(os.path.dirname(self.path)), 0o700)

    def test_unreadable_things_in_place(self):
        os.makedirs(os.path.dirname(self.path))
        os.symlink("nowhere", self.path)
        self.assertEqual(self.run_tool("ok", "create-identity"), 1)
        self.assertEqual(self.services.requests, [])
        os.unlink(self.path)
        with open(self.path, "w") as file:
            file.write("not a property list")
        self.assertEqual(self.run_tool("ok", "create-identity"), 1)
        self.assertEqual(self.services.requests, [])

    def test_directory_cannot_be_written(self):
        os.makedirs(os.path.join(self.home, "Library"))
        with open(os.path.join(self.home, "Library/Application Support"), "w"):
            pass
        self.assertEqual(self.run_tool("ok", "create-identity"), 1)
        self.assertIn("Cannot use the directory", self.output)

    def test_settings(self):
        self.assertEqual(self.run_tool("ok", "create-identity", setting=""), 1)
        self.assertIn("defaults write org.darlinghq.AuthKit AnisetteServerURL", self.output)
        for setting in ["http://ani.example/", "ftp://127.0.0.1/", "https://user:password@ani.example/", "https://ani.example/?x", "x"]:
            self.assertEqual(self.run_tool("ok", "create-identity", setting=setting), 1)
            self.assertIn("not usable", self.output)
            self.assertNotIn("password", self.output)
        self.assertEqual(self.services.requests, [])
        self.assertEqual(self.files(), [])

    def test_arguments(self):
        for arguments in [[], ["create"], ["create-identity", "--force"], ["create-identity", "--replace", "x"], ["", ""]]:
            self.assertEqual(self.run_tool("ok", *arguments), 64)
            self.assertIn("usage:", self.output)
        self.assertEqual(self.run_tool("ok", "--help"), 0)
        self.assertEqual(self.services.requests, [])

    def test_failures(self):
        # mode, a part of the message, the most requests that may have been sent to Apple
        cases = [
            ("ani-500", "HTTP status 500", 0),
            ("info-newline", "client description", 0),
            ("info-agent-newline", "user agent", 0),
            ("info-missing", "user agent", 0),
            ("ws-404", "connection to the anisette server", 0),
            ("ws-redirect", "connection to the anisette server", 0),
            ("ws-close", "connection to the anisette server", 0),
            ("ws-drop", "connection to the anisette server", 0),
            ("ws-binary", "connection to the anisette server", 0),
            ("ws-large", "connection to the anisette server", 0),
            ("ws-garbage", "could not be understood", 0),
            ("ws-array", "could not be understood", 0),
            ("ws-early-success", "not expected", 0),
            ("Timeout", "waited too long", 0),
            ("InvalidIdentifier", "identifier", 0),
            ("StartProvisioningError", "StartProvisioningError", 0),
            ("ws-repeat", "not expected", 2),
            ("EndProvisioningError", "EndProvisioningError", 2),
            ("cpim-control", "not expected", 2),
            ("cpim-number", "not expected", 2),
            ("adi-missing", "not expected", 3),
            ("adi-empty", "not expected", 3),
            ("adi-bad", "not expected", 3),
            ("lookup-404", "HTTP status 404", 1),
            ("lookup-503", "503", 1),
            ("lookup-garbage", "could not be understood", 1),
            ("lookup-no-urls", "could not be understood", 1),
            ("lookup-missing", "midStartProvisioning", 1),
            ("lookup-number", "midStartProvisioning", 1),
            ("lookup-foreign", "does not belong to Apple", 1),
            ("lookup-http", "does not belong to Apple", 1),
            ("spim-503", "503", 2),
            ("spim-error", "-45054: apple-text", 2),
            ("spim-missing", "without the data", 2),
            ("spim-number", "without the data", 2),
            ("spim-garbage", "could not be understood", 2),
            ("ptm-503", "503", 3),
            ("ptm-error", "-45054: apple-text", 3),
            ("ptm-missing", "without the data", 3),
        ]
        for mode, message, most in cases:
            with self.subTest(mode=mode):
                self.services.reset()
                self.assertEqual(self.run_tool(mode, "create-identity"), 1)
                self.assertIn(message, self.output)
                self.assertEqual(self.files(), [])
                apple = [request for request in self.services.requests if " apple/" in request]
                self.assertEqual(len(apple), most, apple)
                self.assertEqual(self.services.bad, [])
                # The redirect of the session was not followed.
                self.assertEqual(len([r for r in self.services.requests if "provisioning_session" in r]), 0 if most == 0 and
                                 (mode.startswith("info") or mode == "ani-500") else 1)

    def test_no_server(self):
        self.assertEqual(self.run_tool("ok", "create-identity", setting="http://127.0.0.1:1"), 1)
        self.assertIn("could not be reached", self.output)

    def test_silent_server(self):
        if not options.slow:
            self.skipTest("needs --slow")
        self.assertEqual(self.run_tool("ws-silent", "create-identity"), 1)
        self.assertIn("connection to the anisette server", self.output)


class TLSHandler(http.server.BaseHTTPRequestHandler):
    seen = []

    def log_message(self, *arguments):
        pass

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        self.seen.append((self.path, body, self.headers["X-Test"]))
        if self.path == "/redirect":
            self.send_response(302)
            self.send_header("Location", "/target")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        data = b"x" * (2 * 1024 * 1024 if self.path == "/large" else 1000 * 1000 if self.path == "/allowed" else 5)
        self.send_response(200)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)


class Transport(unittest.TestCase):
    # The transport that the program uses for Apple's services.
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.mkdtemp(dir=options.directory)
        path = lambda name: os.path.join(cls.directory, name)

        def openssl(*arguments):
            subprocess.run(["openssl", *arguments], cwd=cls.directory, check=True, capture_output=True)
        for ca in ("ca", "other"):
            openssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", ca + ".key", "-out", ca + ".pem", "-days", "2",
                    "-subj", "/CN=Test " + ca)
        cls.servers = {}
        for name, host, days in [("good", "DNS:localhost", "2"), ("host", "DNS:other.example", "2"), ("expired", "DNS:localhost", "-1")]:
            with open(path(name + ".ext"), "w") as file:
                file.write("subjectAltName=%s\n" % host)
            openssl("req", "-newkey", "rsa:2048", "-nodes", "-keyout", name + ".key", "-out", name + ".csr", "-subj", "/CN=" + name)
            if days == "-1":
                with open(path("index.txt"), "w"), open(path("index.txt.attr"), "w"):
                    pass
                with open(path("ca.cnf"), "w") as file:
                    file.write("[ca]\ndefault_ca=d\n[d]\ndatabase=index.txt\nnew_certs_dir=.\nserial=serial\ndefault_md=sha256\n"
                               "policy=p\ncertificate=ca.pem\nprivate_key=ca.key\n[p]\ncommonName=supplied\n")
                with open(path("serial"), "w") as file:
                    file.write("1000\n")
                openssl("ca", "-batch", "-config", "ca.cnf", "-in", name + ".csr", "-out", name + ".pem", "-extfile", name + ".ext",
                        "-startdate", "200101000000Z", "-enddate", "210101000000Z", "-notext")
            else:
                openssl("x509", "-req", "-in", name + ".csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial", "-days", days,
                        "-extfile", name + ".ext", "-out", name + ".pem")
            server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), TLSHandler)
            server.daemon_threads = True
            server.handle_error = lambda *arguments: None
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(path(name + ".pem"), path(name + ".key"))
            server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
            threading.Thread(target=server.serve_forever, daemon=True).start()
            cls.servers[name] = server

    @classmethod
    def tearDownClass(cls):
        for server in cls.servers.values():
            server.shutdown()
            server.server_close()

    def run_transport(self, server, path="/", ca="ca", scheme="https"):
        TLSHandler.seen.clear()
        url = "%s://localhost:%d%s" % (scheme, self.servers[server].server_address[1], path)
        command = shlex.split(options.runner) + [guest(options.harness), "tls", url]
        if ca:
            command.append(guest(os.path.join(self.directory, ca + ".pem")))
        environment = {name: value for name, value in os.environ.items() if not name.lower().endswith("_proxy")}
        return subprocess.run(command, env=environment, capture_output=True, timeout=60).stdout.decode()

    def test_success(self):
        self.assertEqual(self.run_transport("good"), "status 200, 5 bytes: xxxxx\n")
        self.assertEqual(TLSHandler.seen, [("/", b"body", "value")])

    def test_not_trusted(self):
        # An unknown authority, the program's own certificates (the generally trusted ones and Apple's), a certificate for another
        # host, one that has expired
        for server, ca in [("good", "other"), ("good", None), ("host", "ca"), ("expired", "ca")]:
            with self.subTest(server=server, ca=ca):
                self.assertIn("is not trusted", self.run_transport(server, ca=ca))
                self.assertEqual(TLSHandler.seen, [])

    def test_not_https(self):
        self.assertIn("error", self.run_transport("good", scheme="http"))
        self.assertEqual(TLSHandler.seen, [])

    def test_redirect_is_not_followed(self):
        self.assertEqual(self.run_transport("good", "/redirect"), "status 302, 0 bytes: \n")
        self.assertEqual(len(TLSHandler.seen), 1)

    def test_size(self):
        self.assertIn("status 200, 1000000 bytes", self.run_transport("good", "/allowed"))
        self.assertIn("too long", self.run_transport("good", "/large"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--harness")
    parser.add_argument("--runner", default="")
    parser.add_argument("--root", default="")
    parser.add_argument("--slow", action="store_true")
    options, rest = parser.parse_known_args()
    with tempfile.TemporaryDirectory() as options.directory:
        options.harness = os.path.abspath(options.harness) if options.harness else build(options.directory)
        unittest.main(argv=[sys.argv[0]] + rest)
