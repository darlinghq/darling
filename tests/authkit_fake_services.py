# Copyright (C) 2026 Lubos Dolezel
#
# An anisette server and Apple's account services, as far as authkit-appleid.py needs them. Not a test by itself.
# Everything listens on 127.0.0.1 only. The first part of a path selects the behaviour ("mode"):
#   /<mode>/v3/...                 the anisette server (protocol version 3)
#   /<mode>/apple/<host>/<path>    what the program sends to https://<host>/<path>; authkit-appleid-harness.m rewrites it
# Written from the description of the protocols, not from Darling's client. Requests that a real service would not
# understand are recorded in Services.bad.
# The server's side of SRP is that of pysrp (https://github.com/cocagne/pysrp, MIT licence), and the encryption that of the
# package cryptography (Apache 2.0 or BSD licence), so that a mistake in the program is not repeated here. Only the tests need
# them:  pip install srp cryptography
import base64
import hashlib
import hmac
import http.server
import json
import plistlib
import struct
import threading
import time
import uuid

import srp._pysrp as srp
from cryptography.hazmat.primitives import padding
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

srp.rfc5054_enable()
srp.no_username_in_x()

CLIENT_INFO = "<Fake1,1> <macOS;1.0;1A1> <com.apple.AuthKit/1 (org.example.fake/1.0)>"
USER_AGENT = "fake/1.0"
SPIM, CPIM, PTM, TK = "c3BpbQ==", "Y3BpbQ==", "cHRt", "dGs="
GSA = "https://gsa.apple.com"

USER, PASSWORD = "p\u0159\u00edklad&co@example.com", "P\u00e4ss word\u2713<1>"
SALT, ITERATIONS = b"\0salt5678", 21000
ADSID, IDMS_TOKEN = "000123-08-adsidvalue", "idmstokenvalue"
APP, TOKEN, EXPIRY, DURATION = "com.apple.gs.xcode.auth", "xcodetokenvalue==", 1999999999000, 31536000
APPLICATION_KEY, COOKIE = hashlib.sha256(b"sk").digest(), b"\1\2cookie"
CODE = "123456"
NUMBERS = [{"id": 7, "numberWithDialCode": "+420 \u2022\u2022\u2022 \u2022\u2022\u2022 \u202212", "lastTwoDigits": "12", "pushMode": "sms"},
           {"id": 9, "numberWithDialCode": "+420 \u2022\u2022\u2022 \u2022\u2022\u2022 \u202234", "lastTwoDigits": "34", "pushMode": "sms"}]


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
        self.operations = []     # those of gsService
        self.sessions = {}       # by the cookie of the sign-in
        self.trusted = set()     # identifiers of machines for which a code was entered
        self.refused = set()     # identifiers that were refused
        self.codes_sent = []     # "device", or the number of a telephone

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
        elif url == GSA + "/grandslam/GsService2":
            self.gs_service()
        elif url in (GSA + "/auth/verify/trusteddevice", GSA + "/grandslam/GsService2/validate"):
            self.trusted_device(url)
        elif url.startswith(GSA + "/auth"):
            self.telephone(url[len(GSA):])
        else:
            self.expect(False, "unknown request to Apple")
            self.reply(404)

    def lookup(self):
        self.expect(self.command == "GET", "method")
        urls = {
            "midStartProvisioning": GSA + "/grandslam/MidService/startMachineProvisioning",
            "midFinishProvisioning": GSA + "/grandslam/MidService/finishMachineProvisioning",
            "gsService": GSA + "/grandslam/GsService2",
            "trustedDeviceSecondaryAuth": GSA + "/auth/verify/trusteddevice",
            "validateCode": GSA + "/grandslam/GsService2/validate",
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

    def machine(self, fields):
        """Checks the machine data and returns the identifier of the machine."""
        identifier = bytes.fromhex(fields["X-Apple-I-MD"][len("otp"):])
        self.expect(fields["X-Apple-I-MD-M"] == "mid" + identifier.hex(), "X-Apple-I-MD-M")
        self.expect(fields["X-Mme-Device-Id"] == str(uuid.UUID(bytes=identifier)).upper(), "X-Mme-Device-Id")
        return identifier

    def gs_service(self):
        self.expect(self.command == "POST" and self.headers["Content-Type"] == "text/x-xml-plist", "method or type")
        self.expect(PASSWORD.encode() not in self.body, "the password is in the request")
        message = plistlib.loads(self.body)
        self.expect(set(message) == {"Header", "Request"} and message["Header"] == {"Version": "1.0.1"}, "header")
        request = message["Request"]
        cpd = request.pop("cpd")
        identifier = self.machine(cpd)
        operation = request.pop("o")
        with self.server.lock:
            self.server.operations.append(operation)
        self.expect(set(cpd) == {"bootstrap", "icscrec", "loc", "pbe", "prkgen", "svct", "X-Mme-Device-Id", "X-Apple-I-MD",
                                 "X-Apple-I-MD-M"}, "cpd")
        first, _, rest = self.mode.partition("-")
        if first == operation and rest.startswith("status"):
            return self.reply(int(rest[6:]))
        if first == operation and rest.startswith("ec"):
            return self.reply_response({"Status": {"ec": -int(rest[2:]), "em": "apple-text\nsecond line", "hsc": 401}})
        if first == operation and rest == "sync":
            return self.reply_response({"Status": {"ec": 0, "hsc": 434, "X-Apple-I-MD-DATA": b"sim"}})
        if first == operation and rest == "garbage":
            return self.reply(200, b"<plist><dict>")
        if first == operation and rest == "empty":
            return self.reply_response({})
        getattr(self, "gs_" + operation)(request, identifier)

    def gs_init(self, request, identifier):
        self.expect(set(request) == {"u", "A2k", "ps"} and request["ps"] == ["s2k", "s2k_fo"], "init")
        if self.mode.startswith("refuse"):
            # refuse<N>: the first N machines are refused
            with self.server.lock:
                if len(self.server.refused) < int(self.mode[len("refuse"):]):
                    self.server.refused.add(identifier)
                refused = identifier in self.server.refused
            if refused:
                return self.reply_response({"Status": {"ec": -29004, "em": "apple-text", "hsc": 401}})
        protocol = "s2k_fo" if self.mode == "fo" else "s2k"
        digest = hashlib.sha256(PASSWORD.encode()).digest()
        stretched = hashlib.pbkdf2_hmac("sha256", digest.hex().encode() if protocol == "s2k_fo" else digest, SALT, ITERATIONS, 32)
        N, g = srp.get_ng(srp.NG_2048, None, None)
        verifier = srp.long_to_bytes(pow(g, srp.gen_x(hashlib.sha256, SALT, USER, stretched), N))
        # A program with another user name gets the same, as if there were such an account.
        server = srp.Verifier(request["u"], SALT, verifier, request["A2k"], hash_alg=srp.SHA256)
        salt, B = server.get_challenge()
        cookie = "c%d" % len(self.server.sessions)
        self.server.sessions[cookie] = server
        response = {"s": salt, "B": B, "i": ITERATIONS, "sp": protocol, "c": cookie, "Status": {"ec": 0, "em": "", "hsc": 200}}
        response.update({
            "zero-B": {"B": b"\0" * 256}, "N-B": {"B": srp.long_to_bytes(N)}, "long-B": {"B": b"\1" * 257}, "string-B": {"B": "x"},
            "few-iterations": {"i": 1}, "many-iterations": {"i": 2 ** 40}, "negative-iterations": {"i": -1},
            "short-salt": {"s": b"s"}, "unknown-protocol": {"sp": "plain"}, "number-cookie": {"c": 5},
        }.get(self.mode, {}))
        self.reply_response(response)

    def gs_complete(self, request, identifier):
        self.expect(set(request) == {"u", "c", "M1"}, "complete")
        server = self.server.sessions.pop(request["c"])
        M2 = server.verify_session(request["M1"])
        if M2 is None or request["u"] != USER:
            return self.reply_response({"Status": {"ec": -22406, "em": "apple-text", "hsc": 401}})
        key = server.get_session_key()
        session = {"adsid": ADSID, "GsIdmsToken": IDMS_TOKEN, "sk": APPLICATION_KEY, "c": COOKIE, "acname": USER}
        session.update({"adsid-newline": {"adsid": "a\r\nX-Injected: yes"}, "short-key": {"sk": b"short"},
                        "no-cookie": {"c": "x"}, "idms-number": {"GsIdmsToken": 5}}.get(self.mode, {}))
        padder = padding.PKCS7(128).padder()
        encryptor = Cipher(algorithms.AES(hmac.digest(key, b"extra data key:", "sha256")),
                           modes.CBC(hmac.digest(key, b"extra data iv:", "sha256")[:16])).encryptor()
        spd = encryptor.update(padder.update(plistlib.dumps(session)) + padder.finalize()) + encryptor.finalize()
        status = {"ec": 0, "em": "", "hsc": 200}
        if identifier not in self.server.trusted or self.mode == "asks-again":
            step = {"trusted": "trustedDeviceSecondaryAuth", "asks-again": "trustedDeviceSecondaryAuth", "sms": "secondaryAuth",
                    "repair": "repair", "step": "otherStep\x7f"}.get(self.mode.split("+")[0])
            if step:
                status["au"] = step
            if self.mode == "sent":
                status["hsc"] = 409
            if self.mode == "au-number":
                status["au"] = 5
        if self.mode == "wrong-M2":
            M2 = bytes([M2[0] ^ 1]) + M2[1:]
        if self.mode == "short-M2":
            M2 = M2[:8]
        if self.mode == "spd-changed":
            # In the first block, which makes the start of the property list unreadable. The protocol does not authenticate spd,
            # so changes elsewhere are not always noticed.
            spd = bytes([spd[0] ^ 1]) + spd[1:]
        response = {"M2": M2, "spd": spd, "Status": status}
        if self.mode == "no-M2":
            del response["M2"]
        if self.mode == "no-spd":
            del response["spd"]
        self.reply_response(response)

    def gs_apptokens(self, request, identifier):
        self.expect(set(request) == {"u", "app", "t", "c", "checksum"}, "apptokens")
        self.expect(request["u"] == ADSID and request["app"] == [APP] and request["t"] == IDMS_TOKEN and request["c"] == COOKIE, "values")
        self.expect(request["checksum"] == hmac.digest(APPLICATION_KEY, b"apptokens" + ADSID.encode() + APP.encode(), "sha256"), "checksum")
        details = {"token": TOKEN, "expiry": EXPIRY, "duration": DURATION}
        details.update({"token-newline": {"token": "a\nb"}, "token-number": {"token": 5}, "expiry-string": {"expiry": "x"}}.get(self.mode, {}))
        contents = {"status-code": 403 if self.mode == "token-status" else 200, "t": {APP: details}}
        if self.mode == "token-other":
            contents["t"] = {"com.apple.gs.other": details}
        vector = hashlib.sha256(b"iv").digest()[:16]
        token = b"XYZ" + vector + AESGCM(APPLICATION_KEY).encrypt(vector, plistlib.dumps(contents), b"XYZ")
        if self.mode == "token-changed":
            token = token[:60] + bytes([token[60] ^ 1]) + token[61:]
        if self.mode == "token-header":
            token = b"XYY" + token[3:]
        if self.mode == "token-short":
            token = token[:20]
        self.reply_response({"et": token, "Status": {"ec": 0, "em": "", "hsc": 200}})

    def second_factor_fields(self):
        identifier = self.machine(self.headers)
        self.expect(self.headers["X-Apple-I-MD-RINFO"] == "17106176", "X-Apple-I-MD-RINFO")
        self.expect(self.headers["X-Apple-Identity-Token"] == base64.b64encode((ADSID + ":" + IDMS_TOKEN).encode()).decode(),
                    "X-Apple-Identity-Token")
        return identifier

    def trusted_device(self, url):
        identifier = self.second_factor_fields()
        self.expect(self.command == "GET", "method")
        if not url.endswith("/validate"):
            self.server.codes_sent.append("device")
            return self.reply(500 if self.mode == "trusted+send500" else 200)
        if self.mode == "trusted+garbage":
            return self.reply(200, b"garbage")
        if self.mode == "trusted+validate500":
            return self.reply(500)
        if self.mode == "trusted+locked":
            return self.reply_plist({"ec": -20101, "em": "apple-text"})
        if self.headers["security-code"] != CODE:
            return self.reply_plist({"ec": -21669, "em": "apple-text"})
        self.server.trusted.add(identifier)
        self.reply_plist({"ec": 0, "em": "", "hsc": 200})

    def telephone(self, path):
        identifier = self.second_factor_fields()
        self.expect(self.headers["Content-Type"] == "application/json", "Content-Type")
        extra = self.mode.partition("+")[2]
        request = "%s %s" % (self.command, path)

        def service_error(code, status=423):
            self.reply(status, {"serviceErrors": [{"code": code, "title": "t", "message": "apple-text"}], "hasError": True})

        if request == "GET /auth":
            numbers = {"many": NUMBERS, "none": [], "bad": [{"id": "x"}, 5]}.get(extra, NUMBERS[:1])
            return self.reply(200, {"trustedPhoneNumbers": numbers})
        message = json.loads(self.body)
        if request == "PUT /auth/verify/phone":
            number = message["phoneNumber"]["id"]
            self.expect(message == {"phoneNumber": {"id": number}, "mode": "sms"} and number in (7, 9), "message")
            if extra == "again":
                return service_error("-22981")
            if extra == "refused":
                return service_error("-28248")
            if extra in ("active", "locked"):
                return self.reply(412, {
                    "mode": "sms", "type": "verification", "authenticationType": "hsa2", "trustedPhoneNumbers": NUMBERS,
                    "trustedPhoneNumber": NUMBERS[0], "securityCode": {
                        "length": 6, "tooManyCodesSent": False, "tooManyCodesValidated": False, "securityCodeLocked": extra == "locked",
                        "securityCodeCooldown": False}})
            self.server.codes_sent.append(number)
            return self.reply(200, {})
        if request == "POST /auth/verify/phone/securitycode":
            self.expect(message == {"securityCode": {"code": message["securityCode"]["code"]}, "mode": "sms",
                                    "phoneNumber": {"id": (self.server.codes_sent or [7])[-1]}}, "message")
            if message["securityCode"]["code"] != CODE:
                return service_error("-21669", 401)
            self.server.trusted.add(identifier)
            return self.reply(200, {})
        self.expect(False, "unknown request")
        self.reply(404)
