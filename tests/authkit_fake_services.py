# Copyright (C) 2026 Lubos Dolezel
#
# An anisette server and Apple's account services, as far as authkit-appleid.py needs them. Not a test by itself.
# Everything listens on 127.0.0.1 only. The first part of a path selects the behaviour ("mode"):
#   /<mode>/v3/...                 the anisette server (protocol version 3)
#   /<mode>/apple/<host>/<path>    what the program sends to https://<host>/<path>; authkit-appleid-harness.m rewrites it
# Written from the description of the protocols, not from Darling's client. Requests that a real service would not
# understand are recorded in Services.bad.
import base64
import hashlib
import http.server
import json
import plistlib
import struct
import threading
import time
import uuid

CLIENT_INFO = "<Fake1,1> <macOS;1.0;1A1> <com.apple.AuthKit/1 (org.example.fake/1.0)>"
USER_AGENT = "fake/1.0"
SPIM, CPIM, PTM, TK = "c3BpbQ==", "Y3BpbQ==", "cHRt", "dGs="
GSA = "https://gsa.apple.com"


class Services(http.server.ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), Handler)
        self.lock = threading.Lock()
        self.reset()
        threading.Thread(target=self.serve_forever, daemon=True).start()

    @property
    def port(self):
        return self.server_address[1]

    def reset(self):
        self.bad = []            # what was wrong with requests
        self.requests = []       # "METHOD path" without the mode, in order
        self.identifiers = []    # those that identities were created with

    def handle_error(self, request, client_address):
        pass                     # the program closed the connection, which some cases are about


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *arguments):
        pass

    def expect(self, condition, what):
        if not condition:
            self.server.bad.append("%s %s: %s" % (self.command, self.path, what))

    def reply(self, status, body=b"", kind="application/json", extra=()):
        if isinstance(body, dict):
            body = json.dumps(body).encode()
        self.send_response(status)
        for name, value in extra:
            self.send_header(name, value)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(body)
        self.close_connection = True

    def reply_plist(self, value, status=200):
        self.reply(status, plistlib.dumps(value), "text/x-xml-plist")

    def reply_response(self, response, status=200):
        self.reply_plist({"Header": {}, "Response": response}, status)

    def handle_any(self):
        _, mode, rest = self.path.split("/", 2)
        with self.server.lock:
            self.server.requests.append("%s %s" % (self.command, rest))
        self.mode = mode
        self.body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if rest.startswith("apple/"):
            self.apple("https://" + rest[len("apple/"):])
        else:
            self.anisette(rest)

    do_GET = do_POST = do_PUT = handle_any

    # The anisette server

    def anisette(self, path):
        self.expect(not [name for name in self.headers if name.lower().startswith("x-")], "header fields for Apple")
        if self.mode == "ani-500":
            self.reply(500)
        elif path == "v3/client_info" and self.command == "GET":
            info = {"client_info": CLIENT_INFO, "user_agent": USER_AGENT}
            if self.mode == "info-newline":
                info["client_info"] += "\r\nX-Injected: yes"
            if self.mode == "info-agent-newline":
                info["user_agent"] += "\r\nX-Injected: yes"
            if self.mode == "info-missing":
                del info["user_agent"]
            self.reply(200, info)
        elif path == "v3/get_headers" and self.command == "POST":
            self.get_headers()
        elif path == "v3/provisioning_session" and self.command == "GET":
            self.provisioning_session()
        else:
            self.expect(False, "unknown request")
            self.reply(404)

    def get_headers(self):
        message = json.loads(self.body)
        self.expect(set(message) == {"identifier", "adi_pb"}, "keys")
        identifier = base64.b64decode(message["identifier"], validate=True)
        self.expect(base64.b64decode(message["adi_pb"], validate=True) == b"adi:" + identifier, "adi_pb")
        otp = "otp" + identifier.hex()
        if self.mode == "otp-newline":
            otp += "\r\nX-Injected: yes"
        self.reply(200, {"result": "Headers", "X-Apple-I-MD": otp, "X-Apple-I-MD-M": "mid" + identifier.hex(),
                         "X-Apple-I-MD-RINFO": "17106176"})

    def send_frame(self, payload, opcode=1):
        length = len(payload)
        if length < 126:
            header = struct.pack("!BB", 0x80 | opcode, length)
        elif length < 65536:
            header = struct.pack("!BBH", 0x80 | opcode, 126, length)
        else:
            header = struct.pack("!BBQ", 0x80 | opcode, 127, length)
        self.wfile.write(header + payload)
        self.wfile.flush()

    def read_message(self):
        # The program's messages are short and not fragmented. None at the end of the session.
        while True:
            head = self.rfile.read(2)
            if len(head) < 2:
                return None
            length = head[1] & 0x7f
            self.expect(head[1] & 0x80, "frame without a mask")
            if length == 126:
                length = struct.unpack("!H", self.rfile.read(2))[0]
            mask = self.rfile.read(4)
            payload = bytes(b ^ mask[i % 4] for i, b in enumerate(self.rfile.read(length)))
            if head[0] & 0x0f == 8:
                return None
            if head[0] & 0x0f == 1:
                return json.loads(payload)

    def provisioning_session(self):
        mode = self.mode
        if mode == "ws-redirect":
            location = "http://127.0.0.1:%d/ok/v3/provisioning_session" % self.server.port
            return self.reply(302, extra=[("Location", location)])
        if mode == "ws-404":
            return self.reply(404)
        accept = hashlib.sha1((self.headers["Sec-WebSocket-Key"] + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()
        self.send_response(101)
        self.send_header("Upgrade", "websocket")
        self.send_header("Connection", "Upgrade")
        self.send_header("Sec-WebSocket-Accept", base64.b64encode(accept).decode())
        self.end_headers()
        self.close_connection = True

        def ask(result, keys, **more):
            self.send_frame(json.dumps(dict(more, result=result)).encode())
            answer = self.read_message()
            if answer is not None:
                self.expect(set(answer) == keys, "answer to " + result)
            return answer

        if mode == "ws-close":
            return self.send_frame(b"", 8)
        if mode == "ws-drop":
            return
        if mode == "ws-silent":
            return time.sleep(200)
        if mode == "ws-binary":
            return self.send_frame(b'{"result":"GiveIdentifier"}', 2)
        if mode == "ws-garbage":
            return self.send_frame(b"[not json")
        if mode == "ws-array":
            return self.send_frame(b"[]")
        if mode == "ws-large":
            return self.send_frame(b'{"result":"GiveIdentifier","x":"' + b"x" * 300000 + b'"}')
        if mode in ("Timeout", "InvalidIdentifier"):
            return self.send_frame(json.dumps({"result": mode}).encode())
        if mode == "ws-early-success":
            return self.send_frame(json.dumps({"result": "ProvisioningSuccess", "adi_pb": "AAAA"}).encode())
        answer = ask("GiveIdentifier", {"identifier"})
        if answer is None:
            return
        identifier = base64.b64decode(answer["identifier"], validate=True)
        self.expect(len(identifier) == 16, "length of the identifier")
        with self.server.lock:
            self.server.identifiers.append(identifier)
        if mode == "StartProvisioningError":
            return self.send_frame(json.dumps({"result": mode, "message": "server-text"}).encode())
        answer = ask("GiveStartProvisioningData", {"spim"})
        if answer is None:
            return
        self.expect(answer["spim"] == SPIM, "spim")
        if mode == "ws-repeat":
            ask("GiveStartProvisioningData", {"spim"})
            return
        if mode == "EndProvisioningError":
            return self.send_frame(json.dumps({"result": mode, "message": "server-text"}).encode())
        cpim = {"cpim-control": "a\x01b", "cpim-number": 5}.get(mode, CPIM)
        answer = ask("GiveEndProvisioningData", {"ptm", "tk"}, cpim=cpim)
        if answer is None:
            return
        self.expect(answer == {"ptm": PTM, "tk": TK}, "ptm and tk")
        adi_pb = {"adi-missing": None, "adi-empty": "", "adi-bad": "not base64!"}.get(
            mode, base64.b64encode(b"adi:" + identifier).decode())
        self.send_frame(json.dumps({"result": "ProvisioningSuccess", "adi_pb": adi_pb}).encode())
        self.read_message()

    # Apple's services

    def apple(self, url):
        fields = self.headers
        self.expect(fields["X-Mme-Client-Info"] == CLIENT_INFO, "X-Mme-Client-Info")
        self.expect(fields["User-Agent"] == USER_AGENT, "User-Agent")
        self.expect("X-Injected" not in fields, "an injected header field")
        if url == GSA + "/grandslam/GsService2/lookup":
            self.lookup()
        elif url == GSA + "/grandslam/MidService/startMachineProvisioning":
            self.machine_provisioning("spim")
        elif url == GSA + "/grandslam/MidService/finishMachineProvisioning":
            self.machine_provisioning("ptm")
        else:
            self.expect(False, "unknown request to Apple")
            self.reply(404)

    def lookup(self):
        self.expect(self.command == "GET", "method")
        urls = {
            "midStartProvisioning": GSA + "/grandslam/MidService/startMachineProvisioning",
            "midFinishProvisioning": GSA + "/grandslam/MidService/finishMachineProvisioning",
        }
        if self.mode == "lookup-404":
            return self.reply(404)
        if self.mode == "lookup-503":
            return self.reply(503)
        if self.mode == "lookup-garbage":
            return self.reply(200, b"garbage")
        if self.mode == "lookup-no-urls":
            return self.reply_plist({"urls": []})
        if self.mode == "lookup-missing":
            urls = {}
        if self.mode == "lookup-number":
            urls = dict.fromkeys(urls, 5)
        if self.mode == "lookup-foreign":
            urls = {name: url.replace("gsa.apple.com", "gsa.apple.com.evil.example") for name, url in urls.items()}
        if self.mode == "lookup-http":
            urls = {name: url.replace("https:", "http:") for name, url in urls.items()}
        self.reply_plist({"urls": urls})

    def machine_provisioning(self, step):
        identifier = self.server.identifiers[-1]
        self.expect(self.command == "POST", "method")
        self.expect(self.headers["Content-Type"] == "text/x-xml-plist", "Content-Type")
        self.expect(self.headers["X-Mme-Device-Id"] == str(uuid.UUID(bytes=identifier)).upper(), "X-Mme-Device-Id")
        self.expect(self.headers["X-Apple-I-MD-LU"] == hashlib.sha256(identifier).hexdigest(), "X-Apple-I-MD-LU")
        self.expect(plistlib.loads(self.body) == {"Header": {}, "Request": {} if step == "spim" else {"cpim": CPIM}}, "body")
        if self.mode == step + "-503":
            return self.reply(503)
        if self.mode == step + "-error":
            return self.reply_response({"Status": {"ec": -45054, "em": "apple-text\x1b[2J\u202e".replace("\x1b", "\u0085")}})
        if self.mode == step + "-missing":
            return self.reply_response({"Status": {"ec": 0}})
        if self.mode == step + "-number":
            return self.reply_response({"Status": {"ec": 0}, "spim": 1, "ptm": 1, "tk": 1})
        if self.mode == step + "-garbage":
            return self.reply(200, b"<plist>")
        values = {"spim": SPIM} if step == "spim" else {"ptm": PTM, "tk": TK}
        self.reply_response(dict(values, Status={"ec": 0, "em": "", "hsc": 200}))
