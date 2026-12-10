#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

"""Upload an existing iOS IPA with the App Store Connect Build Uploads API."""

import argparse
from contextlib import closing
from dataclasses import dataclass
import hashlib
import http.client
import json
import lzma
import os
from pathlib import Path
import plistlib
import re
import stat
import sys
import time
from urllib.parse import urlsplit
import zipfile
import zlib
from xml.parsers.expat import ExpatError


API_HOST = "api.appstoreconnect.apple.com"
RESOURCE_ID = re.compile(r"[A-Za-z0-9_-]+")
JWT = re.compile(r"[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+){2}")
HEADER_NAME = re.compile(r"[!#$%&'*+.^_`|~0-9A-Za-z-]+")
MAX_RESPONSE = 8 * 1024 * 1024
MAX_PLIST = 1024 * 1024
BLOCK_SIZE = 1024 * 1024


class UploadError(Exception):
    pass


def resource_id(value):
    if not isinstance(value, str) or not RESOURCE_ID.fullmatch(value):
        raise UploadError("invalid App Store Connect resource ID")
    return value


def request(stage, host, port, method, target, headers, body, expected, timeout,
            *, read_json=False):
    # HTTPSConnection uses the system trust store and does not follow redirects
    # or consult proxy environment variables.
    try:
        with closing(http.client.HTTPSConnection(host, port, timeout=timeout)) as conn:
            conn.request(method, target, body=body, headers=headers)
            with conn.getresponse() as response:
                if response.status not in expected:
                    raise UploadError(f"{stage}: HTTP {response.status}")
                if read_json:
                    data = response.read(MAX_RESPONSE + 1)
                    if len(data) > MAX_RESPONSE:
                        raise UploadError(f"{stage}: API response exceeds size limit")
                    return data
    except (OSError, http.client.HTTPException, ValueError):
        # Exception messages and response bodies can contain signed URLs.
        raise UploadError(f"{stage}: HTTPS request failed") from None


def api_request(token, stage, method, path, status, payload=None):
    headers = {"Authorization": f"Bearer {token}", "Accept": "application/json"}
    body = None
    if payload is not None:
        headers["Content-Type"] = "application/json"
        body = json.dumps({"data": payload}).encode("utf-8")
    response = request(stage, API_HOST, None, method, path, headers, body, (status,), 30,
                       read_json=method != "PATCH")
    if method == "PATCH":
        return None
    try:
        data = json.loads(response)["data"]
        if not isinstance(data, dict):
            raise ValueError
        return data
    except (KeyError, TypeError, ValueError, RecursionError):
        raise UploadError(f"{stage}: invalid API response") from None


def ipa_versions(ipa):
    try:
        with zipfile.ZipFile(ipa) as archive:
            entries = [entry for entry in archive.infolist()
                       if re.fullmatch(r"Payload/[^/]+\.app/Info\.plist", entry.filename)]
            if len(entries) != 1 or entries[0].file_size > MAX_PLIST:
                raise UploadError("expected one top-level app Info.plist of at most 1 MiB")
            info = plistlib.loads(archive.read(entries[0]))
    except (OSError, zipfile.BadZipFile, plistlib.InvalidFileException, ExpatError,
            ValueError, OverflowError, RuntimeError, zlib.error, lzma.LZMAError):
        raise UploadError("could not read the IPA's app Info.plist") from None

    versions = {}
    for key, field in (("CFBundleShortVersionString", "cfBundleShortVersionString"),
                       ("CFBundleVersion", "cfBundleVersion")):
        value = info.get(key) if isinstance(info, dict) else None
        if not isinstance(value, str) or not value.strip():
            raise UploadError(f"app Info.plist requires a nonempty {key} string")
        versions[field] = value
    return versions


@dataclass
class Part:
    offset: int
    length: int
    host: str
    port: int
    target: str
    headers: dict


def upload_parts(operations, size):
    if not isinstance(operations, list) or not operations:
        raise UploadError("reservation returned no upload operations")
    parts = []
    for operation in operations:
        try:
            offset = operation["offset"]
            length = operation["length"]
            url = operation["url"]
            if (type(offset) is not int or type(length) is not int
                    or offset < 0 or length < 1 or offset + length > size
                    or operation["method"] != "PUT"
                    or not isinstance(url, str)
                    or any(not 33 <= ord(char) <= 126 for char in url)):
                raise ValueError
            target = urlsplit(url)
            if (target.scheme != "https" or not target.hostname or target.username is not None
                    or "#" in url or "\\" in url or target.port == 0):
                raise ValueError

            headers = {}
            names = set()
            for header in operation.get("requestHeaders", []):
                name, value = header["name"], header["value"]
                normalized = name.lower()
                if (not HEADER_NAME.fullmatch(name) or not isinstance(value, str)
                        or any(not 32 <= ord(char) <= 126 for char in value)
                        or normalized in names
                        or normalized in {"authorization", "proxy-authorization", "cookie",
                                          "transfer-encoding"}
                        or (normalized == "content-length" and value != str(length))):
                    raise ValueError
                headers[name] = value
                names.add(normalized)
            if "content-length" not in names:
                headers["Content-Length"] = str(length)
            path = target.path or "/"
            if "?" in url:
                path += "?" + target.query
            parts.append(Part(offset, length, target.hostname, target.port or 443, path, headers))
        except (AttributeError, KeyError, TypeError, ValueError):
            raise UploadError("reservation returned an invalid PUT operation") from None

    # Validate the entire plan before sending data. In offset order the same
    # reads also compute the whole-file checksum in byte order.
    parts.sort(key=lambda part: part.offset)
    end = 0
    for part in parts:
        if part.offset != end:
            raise UploadError("upload ranges overlap or leave a gap")
        end += part.length
    if end != size:
        raise UploadError("upload ranges do not cover the IPA")
    return parts


def part_body(ipa, length, checksum):
    while length:
        chunk = ipa.read(min(BLOCK_SIZE, length))
        if not chunk:
            raise UploadError("IPA ended during upload")
        checksum.update(chunk)
        length -= len(chunk)
        yield chunk


def upload(token, path, app_id):
    app_id = resource_id(app_id)
    if not path.is_file():
        raise UploadError("expected a regular IPA file")
    with path.open("rb") as ipa:
        original = os.fstat(ipa.fileno())
        size = original.st_size
        if not stat.S_ISREG(original.st_mode) or not 1 <= size <= 9007199254740991:
            raise UploadError("expected a nonempty regular IPA file within the API size range")
        attributes = ipa_versions(ipa)
        attributes["platform"] = "IOS"
        try:
            checksum = hashlib.md5(usedforsecurity=False)
        except ValueError:
            raise UploadError("Python does not provide the required MD5 checksum") from None
        build = api_request(token, "create build upload", "POST", "/v1/buildUploads", 201, {
            "type": "buildUploads",
            "attributes": attributes,
            "relationships": {"app": {"data": {"type": "apps", "id": app_id}}},
        })
        upload_id = resource_id(build.get("id"))
        print(f"Build upload ID {upload_id}", flush=True)

        reservation = api_request(token, "reserve IPA", "POST", "/v1/buildUploadFiles", 201, {
            "type": "buildUploadFiles",
            "attributes": {
                "assetType": "ASSET", "uti": "com.apple.ipa",
                "fileName": path.name, "fileSize": size,
            },
            "relationships": {"buildUpload": {"data": {"type": "buildUploads", "id": upload_id}}},
        })
        file_id = resource_id(reservation.get("id"))
        metadata = reservation.get("attributes")
        operations = metadata.get("uploadOperations") if isinstance(metadata, dict) else None
        parts = upload_parts(operations, size)
        ipa.seek(0)
        for part in parts:
            request(f"upload range at byte {part.offset}", part.host, part.port, "PUT",
                    part.target, part.headers, part_body(ipa, part.length, checksum),
                    range(200, 300), 120)

        current = os.fstat(ipa.fileno())
        if (current.st_size, current.st_mtime_ns, current.st_ctime_ns) != (
                size, original.st_mtime_ns, original.st_ctime_ns):
            raise UploadError("IPA changed during upload")
        api_request(token, "commit IPA", "PATCH", f"/v1/buildUploadFiles/{file_id}", 200, {
            "type": "buildUploadFiles",
            "id": file_id,
            "attributes": {
                "uploaded": True,
                "sourceFileChecksums": {"file": {"hash": checksum.hexdigest(), "algorithm": "MD5"}},
            },
        })
        return upload_id


def status(token, upload_id, wait_seconds):
    deadline = time.monotonic() + wait_seconds
    previous = None
    while True:
        build = api_request(token, "read build upload status", "GET",
                            f"/v1/buildUploads/{upload_id}", 200)
        try:
            state = build["attributes"]["state"]["state"]
        except (KeyError, TypeError):
            raise UploadError("invalid build upload status response") from None
        if state not in ("COMPLETE", "FAILED", "AWAITING_UPLOAD", "PROCESSING"):
            raise UploadError("unrecognized build upload state")
        if state != previous:
            print(f"{upload_id} {state}", flush=True)
            previous = state
        if state == "COMPLETE":
            return 0
        if state == "FAILED":
            return 1
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            return 2
        time.sleep(min(15, remaining))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    commands = parser.add_subparsers(dest="command", required=True)
    send = commands.add_parser("upload", help="create, reserve, transfer and commit an IPA",
                               allow_abbrev=False)
    send.add_argument("--app-id", required=True, help="existing App Store Connect app resource ID")
    send.add_argument("ipa", type=Path)
    read = commands.add_parser("status", help="read an existing build upload's processing status",
                               allow_abbrev=False)
    read.add_argument("upload_id")
    for command, default in ((send, 120), (read, 0)):
        command.add_argument("--wait-seconds", type=int, default=default,
                             help="processing wait budget in seconds (default: %(default)s)")
    args = parser.parse_args(argv)
    if not 0 <= args.wait_seconds <= 1200:
        parser.error("--wait-seconds must be between 0 and 1200")

    try:
        token = sys.stdin.readline(8192).strip()
        if not JWT.fullmatch(token):
            raise UploadError("provide a short-lived App Store Connect JWT on stdin")
        if args.command == "upload":
            upload_id = upload(token, args.ipa, args.app_id)
        else:
            upload_id = resource_id(args.upload_id)
        return status(token, upload_id, args.wait_seconds)
    except UploadError as error:
        print(f"asc-upload: {error}", file=sys.stderr)
        return 1
    except (OSError, UnicodeError):
        print("asc-upload: local I/O or encoding error", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
