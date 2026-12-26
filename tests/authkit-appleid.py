#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Tests darling-appleid (src/private-frameworks/AuthKit/tool), Darling's own feature, described in the README.md of AuthKit.
# Nothing here is a behaviour of macOS. Only servers of the test's own on 127.0.0.1 are contacted, and the user's settings and
# home directory are not touched.
#
# On macOS, or inside Darling with a Python there:   tests/authkit-appleid.py
#   It builds authkit-appleid-harness.m with $CC $CFLAGS (clang). CFLAGS has to name the headers and the libcrypto of LibreSSL
#   or OpenSSL, for example: CFLAGS="-I<libressl>/include <libressl>/lib/libcrypto.a"
# From a Linux host, with a harness that was built for Darling (see build() for the command):
#   tests/authkit-appleid.py --harness /path/on/host --runner "darling shell" --root /Volumes/SystemRoot
#   The guest sees the host's files below the root; servers on the host's 127.0.0.1 can be reached from the guest.
# Needs the Python packages of authkit_fake_services.py:  pip install srp cryptography
# --slow adds a case that waits for a timeout (90 seconds). Needs the openssl command for the certificates of the TLS cases.
import argparse
import glob
import os
import plistlib
import pty
import select
import shlex
import shutil
import ssl
import stat
import subprocess
import sys
import tempfile
import threading
import time
import http.server
import unittest
import warnings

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
                   AUTHKIT + "/src/DarlingAnisetteClient.m"] + sources + ["-framework", "Foundation", "-framework",
                   "Security", "-lcurl", "-o", program]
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

    def start(self, mode, *arguments, setting=None, console="command"):
        base = "http://127.0.0.1:%d/%s" % (self.services.port, mode)
        command = shlex.split(options.runner) + [guest(options.harness), console, guest(self.home), base,
                                                 base if setting is None else setting] + list(arguments)
        # A stray proxy setting must not send anything elsewhere.
        environment = {name: value for name, value in os.environ.items() if not name.lower().endswith("_proxy")}
        return command, environment

    def run_tool(self, mode, *arguments, setting=None, answers=()):
        command, environment = self.start(mode, *arguments, setting=setting)
        result = subprocess.run(command, env=environment, capture_output=True, timeout=120,
                                input="".join(answer + "\n" for answer in answers).encode())
        self.output = result.stderr.decode()
        self.stdout = result.stdout
        self.assertNotIn("Sanitizer", self.output)
        self.check_secrets()
        return result.returncode

    def check_secrets(self):
        text = self.output
        for secret in ["server-text", fake.SPIM, fake.CPIM, "X-Injected", fake.PASSWORD, fake.ADSID, fake.IDMS_TOKEN,
                       fake.APPLICATION_KEY.hex(), "otp", "midMachine", fake.CODE]:
            self.assertNotIn(secret, text)
        self.assertNotIn(fake.TOKEN, self.output)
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


class SignIn(Case):
    def setUp(self):
        super().setUp()
        self.target = os.path.join(self.home, "token.plist")
        os.makedirs(os.path.dirname(self.path))
        identifier = bytes(range(16))
        self.identity = {"identifier": identifier, "adi_pb": b"adi:" + identifier, "client_info": fake.CLIENT_INFO,
                         "user_agent": fake.USER_AGENT}
        self.store(self.identity)

    def store(self, identity):
        with open(self.path, "wb") as file:
            plistlib.dump(identity, file)

    def stored(self):
        with open(self.path, "rb") as file:
            return plistlib.load(file)

    def sign_in(self, mode, *arguments, answers=(), user=fake.USER, password=fake.PASSWORD, output=True):
        self.services.reset()
        if os.path.exists(self.target):
            os.unlink(self.target)
        options_ = ["--output", guest(self.target)] if output else []
        return self.run_tool(mode, "sign-in", *options_, *arguments, answers=[user, password, *answers])

    def check_token(self, data=None):
        if data is None:
            self.assertEqual(self.mode_of(self.target), 0o600)
            with open(self.target, "rb") as file:
                data = file.read()
        self.assertEqual(plistlib.loads(data), {
            "user_name": fake.USER, "alternate_dsid": fake.ADSID, "application": fake.APP, "token": fake.TOKEN,
            "expiry": fake.EXPIRY, "duration": fake.DURATION})

    def check_failure(self, mode, message, operations, *arguments, **more):
        self.assertEqual(self.sign_in(mode, *arguments, **more), 1, self.output)
        self.assertIn(message, self.output)
        self.assertEqual(self.services.operations, operations)
        self.assertFalse(os.path.exists(self.target))
        self.assertEqual(self.services.bad, [])
        self.assertEqual(self.stored(), self.identity)

    def test_success(self):
        for mode in ("ok", "fo", "repair"):
            with self.subTest(mode=mode):
                self.assertEqual(self.sign_in(mode), 0, self.output)
                self.assertEqual(self.services.operations, ["init", "complete", "apptokens"])
                self.assertEqual(self.stdout, b"")
                self.check_token()
        self.assertEqual(self.sign_in("ok", output=False), 0, self.output)
        self.check_token(self.stdout)
        # An identity from another program, without the two values that the anisette server has as well
        self.store({name: self.identity[name] for name in ("identifier", "adi_pb")})
        self.assertEqual(self.sign_in("ok"), 0, self.output)
        self.check_token()

    def test_many_times(self):
        # The numbers of SRP are random; about every 80th exchange has one with a leading zero.
        for _ in range(60):
            self.assertEqual(self.sign_in("ok"), 0, self.output)

    def test_second_factor(self):
        twice = ["init", "complete", "init", "complete", "apptokens"]
        for mode, answers, sent in [
                ("trusted", [fake.CODE], ["device"]),
                ("trusted", ["12345", "abcdef", "1234567", "\u0661\u0662\u0663\u0664\u0665\u0666", "000000", " 123456 "], ["device"]),
                ("sent", [fake.CODE], []),
                ("trusted", ["sms", "000000", fake.CODE], ["device", 7]),
                ("sms", [fake.CODE], [7]),
                ("sms+many", ["2", "000000", fake.CODE], [9]),
                ("sms+again", [fake.CODE], []),
                ("sms+active", [fake.CODE], [])]:
            with self.subTest(mode=mode, answers=answers):
                self.assertEqual(self.sign_in(mode, answers=answers), 0, self.output)
                self.assertEqual(self.services.operations, twice)
                self.assertEqual(self.services.codes_sent, sent)
                self.check_token()

    def test_second_factor_failures(self):
        once = ["init", "complete"]
        for mode, message, answers in [
                ("trusted", "wrong 3 times", ["000000"] * 9),
                ("trusted", "No code was entered", []),
                ("trusted", "No code was entered", [""]),
                ("trusted+send500", "HTTP status 500", []),
                ("trusted+validate500", "HTTP status 500", [fake.CODE]),
                ("trusted+garbage", "could not be understood", [fake.CODE]),
                ("trusted+locked", "-20101: apple-text", [fake.CODE]),
                ("sms", "wrong 3 times", ["000000"] * 9),
                ("sms+none", "did not provide a telephone number", []),
                ("sms+bad", "did not provide a telephone number", []),
                ("sms+many", "No telephone number was chosen", ["3"]),
                ("sms+many", "No telephone number was chosen", []),
                ("sms+refused", "-28248: apple-text", []),
                ("sms+locked", "HTTP status 412", []),
                ("step", "a step that darling-appleid does not know (otherStep", []),
                ("au-number", "could not be understood", [])]:
            with self.subTest(mode=mode, answers=answers):
                self.check_failure(mode, message, once, answers=answers)
        self.check_failure("asks-again", "still wants another step", once * 2, answers=[fake.CODE] * 5)

    def test_wrong_name_or_password(self):
        # One attempt, also with the option that allows new identities.
        for more in ({"password": "wrong"}, {"user": "other@example.com"}):
            for arguments in ((), ("--new-identity-on-refusal=20",)):
                self.check_failure("ok", "The Apple ID or the password is wrong.", ["init", "complete"], *arguments, **more)
                self.assertIn("-22406", self.output)
        self.check_failure("ok", "No password was entered", [], password="")
        self.check_failure("ok", "not an Apple ID", [], user="")
        self.check_failure("ok", "not an Apple ID", [], user="a\x01b")

    def test_service_errors(self):
        for operation, before in [("init", []), ("complete", ["init"]), ("apptokens", ["init", "complete"])]:
            for behaviour, message in [("ec20101", "-20101: apple-text"), ("ec20970", "-20970: apple-text"), ("ec22406", "-22406"),
                                       ("status503", "503"), ("status429", "too many requests"), ("status500", "HTTP status 500"),
                                       ("sync", "synchronised"), ("garbage", "could not be understood"), ("empty", "")]:
                with self.subTest(operation=operation, behaviour=behaviour):
                    self.check_failure(operation + "-" + behaviour, message, before + [operation], "--new-identity-on-refusal")
                    self.assertEqual(self.services.identifiers, [])
                    if behaviour == "ec20101":
                        self.assertIn("If the account is locked", self.output)
        # After the proof was sent, a refusal does not lead to another attempt either.
        self.check_failure("complete-ec29004", "-29004", ["init", "complete"], "--new-identity-on-refusal")
        self.assertEqual(self.services.identifiers, [])

    def test_hostile_replies(self):
        for mode, message in [("zero-B", "not safe"), ("N-B", "not safe"), ("long-B", "not safe"), ("string-B", "understood"),
                              ("few-iterations", "not safe"), ("many-iterations", "not safe"), ("negative-iterations", "not safe"),
                              ("short-salt", "not safe"), ("unknown-protocol", "not safe"), ("number-cookie", "understood")]:
            with self.subTest(mode=mode):
                self.check_failure(mode, message, ["init"])
        for mode, message in [("wrong-M2", "could not prove"), ("short-M2", "could not prove"), ("no-M2", "could not prove"),
                              ("spd-changed", "understood"), ("no-spd", "understood"), ("adsid-newline", "understood"),
                              ("idms-number", "understood"), ("short-key", "understood"), ("no-cookie", "understood")]:
            with self.subTest(mode=mode):
                self.check_failure(mode, message, ["init", "complete"])
        for mode, message in [("token-changed", "understood"), ("token-header", "understood"), ("token-short", "understood"),
                              ("token-newline", "understood"), ("token-number", "understood"), ("token-other", "understood"),
                              ("expiry-string", "understood"), ("token-status", "status 403")]:
            with self.subTest(mode=mode):
                self.check_failure(mode, message, ["init", "complete", "apptokens"])
        self.check_failure("otp-newline", "no machine data", [])
        self.check_failure("ani-500", "no machine data", [])
        self.check_failure("lookup-foreign", "does not belong to Apple", [])

    def test_refused_identity(self):
        self.check_failure("refuse9", "refuses this computer's machine identity", ["init"])
        self.assertIn("--new-identity-on-refusal", self.output)
        self.assertEqual(self.services.identifiers, [])

        # Bounded, and nothing is stored if none is accepted.
        for option, count in [("--new-identity-on-refusal", 5), ("--new-identity-on-refusal=1", 1), ("--new-identity-on-refusal=20", 20)]:
            self.check_failure("refuse99", "None of the new identities was accepted", ["init"] * (count + 1), option)
            self.assertEqual(len(self.services.identifiers), count)
            self.assertEqual(self.files(), ["identity.plist"])

        # The third new identity is accepted and stored, the old one is kept.
        self.assertEqual(self.sign_in("refuse3", "--new-identity-on-refusal"), 0, self.output)
        self.assertEqual(self.services.operations, ["init"] * 4 + ["complete", "apptokens"])
        self.check_token()
        self.assertEqual(self.stored()["identifier"], self.services.identifiers[2])
        self.assertEqual(self.mode_of(self.path), 0o600)
        backups = [name for name in self.files() if name != "identity.plist"]
        self.assertEqual(len(backups), 1)
        with open(os.path.join(os.path.dirname(self.path), backups[0]), "rb") as file:
            self.assertEqual(plistlib.load(file), self.identity)

    def test_accepted_identity_is_kept_with_a_wrong_password(self):
        self.assertEqual(self.sign_in("refuse1", "--new-identity-on-refusal", password="wrong"), 1)
        self.assertEqual(self.services.operations, ["init", "init", "complete"])
        self.assertEqual(self.stored()["identifier"], self.services.identifiers[0])
        self.assertEqual(len(self.files()), 2)

    def test_output(self):
        # An existing file, or a link, is not touched, and nobody is asked for anything.
        victim = os.path.join(self.home, "victim")
        with open(victim, "w") as file:
            file.write("contents")
        os.symlink(victim, os.path.join(self.home, "link"))
        os.symlink("nowhere", os.path.join(self.home, "dangling"))
        for name in ("victim", "link", "dangling"):
            self.assertEqual(self.run_tool("ok", "sign-in", "--output", guest(os.path.join(self.home, name))), 1)
            self.assertIn("not overwritten", self.output)
        with open(victim) as file:
            self.assertEqual(file.read(), "contents")
        self.assertEqual(self.run_tool("ok", "sign-in", "--output", "/nonexistent/file"), 1)
        self.assertIn("No file can be created", self.output)
        self.assertNotIn("Password", self.output)
        self.assertEqual(self.services.requests, [])

    def test_arguments(self):
        for arguments in [["--output"], ["--output", ""], ["--output", "a", "--output", "b"], ["x"], ["--password", "x"],
                          ["--new-identity-on-refusal=0"], ["--new-identity-on-refusal=21"], ["--new-identity-on-refusal=-1"],
                          ["--new-identity-on-refusal=5x"], ["--new-identity-on-refusal="], ["--new-identity-on-refusal=4294967297"],
                          ["--new-identity-on-refusal", "--new-identity-on-refusal=20"]]:
            self.assertEqual(self.run_tool("ok", "sign-in", *arguments), 64, arguments)
        self.assertEqual(self.services.requests, [])

    def test_no_identity(self):
        for contents in (None, b"garbage", plistlib.dumps({"identifier": b"short"})):
            os.unlink(self.path)
            if contents is not None:
                with open(self.path, "wb") as file:
                    file.write(contents)
            else:
                self.assertEqual(self.run_tool("ok", "sign-in", "--output", guest(self.target)), 1)
                self.assertIn("darling-appleid create-identity", self.output)
                self.store(self.identity)
                continue
            self.assertEqual(self.run_tool("ok", "sign-in", "--output", guest(self.target)), 1)
            self.assertIn("not valid", self.output)
        self.assertNotIn("Password", self.output)

    def run_on_terminal(self, mode, answers, *arguments):
        command, environment = self.start(mode, "sign-in", *arguments, console="terminal")
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")  # about the threads of the servers; the child only calls exec
            pid, terminal = pty.fork()
        if pid == 0:
            os.execvpe(command[0], command, environment)
        text, questions, end = b"", 0, time.time() + 60
        while time.time() < end:
            if not select.select([terminal], [], [], 1)[0]:
                continue
            try:
                data = os.read(terminal, 4096)
            except OSError:
                break
            if not data:
                break
            text += data
            if text.endswith(b": ") and text.count(b": ") > questions and answers:
                questions = text.count(b": ")
                os.write(terminal, answers.pop(0).encode() + b"\n")
        os.close(terminal)
        return os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1]), text.decode()

    def test_terminal(self):
        status, text = self.run_on_terminal("trusted", [fake.USER, fake.PASSWORD, fake.CODE], "--output", guest(self.target))
        self.assertEqual(status, 0, text)
        self.assertIn(fake.USER, text)
        self.assertNotIn(fake.PASSWORD, text)
        self.check_token()

        self.services.reset()
        status, text = self.run_on_terminal("ok", [])
        self.assertEqual(status, 1)
        self.assertIn("not shown on a terminal", text)
        self.assertEqual(self.services.requests, [])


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
