#!/usr/bin/env python3
# Copyright (C) 2026 Darling Developers
"""Host-side tests for darling-appinfo (src/appinfo/darling-appinfo).

Usage: darling-appinfo.py <script>

Every bundle the test reads is one it builds itself in a temporary directory: a property list (mostly
binary, one XML), a Mach-O header (fat with two or three CPUs, one thin, one that is not a Mach-O)
and an .icns holding PNGs of two sizes. That way the test needs neither a Darling installation nor an
application someone else made.
"""
import json
import os
from pathlib import Path
import plistlib
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

SCRIPT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None


def png(width, height, marker=b"\x00"):
    """A minimal PNG with the given size: the tool only reads the signature and IHDR, but the bytes
    are a real PNG for the size to be believable."""

    def chunk(kind, payload):
        return struct.pack(">I", len(payload)) + kind + payload + struct.pack(">I", zlib.crc32(kind + payload))

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    # One pixel row, filtered; enough for the file to be a PNG in shape.
    raw = (b"\x00" + b"\x00\x00\x00\x00" * width) * height
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw))
            + chunk(b"IEND", b"") + marker)


def icns(entries):
    """An .icns holding the given (type, payload) entries."""
    body = b"".join(kind + struct.pack(">I", len(payload) + 8) + payload for kind, payload in entries)
    return b"icns" + struct.pack(">I", len(body) + 8) + body


def fat_macho(cpus, little_endian=False):
    """A fat Mach-O header whose entries name the given CPUs."""
    order = "<" if little_endian else ">"
    magic = struct.pack(order + "I", 0xCAFEBABE)
    body = struct.pack(order + "I", len(cpus))
    for index, cpu in enumerate(cpus):
        body += struct.pack(order + "IIIII", cpu, 3, 4096 + index * 4096, 4096, 12)
    return magic + body + b"\x00" * 4096


def thin_macho(cpu, little_endian=True):
    order = "<" if little_endian else ">"
    magic = struct.pack(order + "I", 0xFEEDFACF if little_endian else 0xFEEDFACF)
    return magic + struct.pack(order + "II", cpu, 3) + b"\x00" * 16


class AppInfoTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="darling-appinfo-test-")
        self.root = Path(self.temp.name)

    def tearDown(self):
        self.temp.cleanup()

    def make_bundle(self, name="Chess.app", plist=None, executable=b"", executable_name=None,
                    icon=None, plist_format=plistlib.FMT_BINARY):
        bundle = self.root / name
        contents = bundle / "Contents"
        (contents / "MacOS").mkdir(parents=True)
        (contents / "Resources").mkdir()

        if executable:
            exe_name = executable_name or (plist or {}).get("CFBundleExecutable") or (plist or {}).get("NSExecutable") or name[:-4]
            (contents / "MacOS" / exe_name).write_bytes(executable)
        if icon is not None:
            (contents / "Resources" / "AppIcon.icns").write_bytes(icon)
        if plist is not None:
            with open(contents / "Info.plist", "wb") as handle:
                plistlib.dump(plist, handle, fmt=plist_format)
        return bundle

    def run_tool(self, *arguments):
        return subprocess.run([sys.executable, str(SCRIPT), *arguments], capture_output=True, text=True)

    def json_of(self, *arguments):
        result = self.run_tool(*arguments, "--json")
        self.assertEqual(result.returncode, 0, result.stderr)
        return json.loads(result.stdout)

    def test_full_bundle(self):
        plist = {
            "CFBundleName": "Chess",
            "CFBundleDisplayName": "Chess!",
            "CFBundleIdentifier": "com.apple.Chess",
            "CFBundleExecutable": "Chess",
            "CFBundleShortVersionString": "3.18",
            "CFBundleVersion": "3.18.1",
            "LSMinimumSystemVersion": "10.9.0",
            "CFBundlePackageType": "APPL",
            "CFBundleIconFile": "AppIcon",
        }
        icon = icns([(b"ic07", png(128, 128)), (b"ic09", png(512, 512)), (b"il32", b"\x00" * 16)])
        bundle = self.make_bundle(plist=plist, executable=fat_macho([0x01000007, 0x0100000C]), icon=icon)

        document = self.json_of(str(bundle))
        self.assertEqual(document["schema"], 1)
        self.assertEqual(len(document["apps"]), 1)
        app = document["apps"][0]
        self.assertIsNone(app["error"])
        self.assertEqual(app["name"], "Chess")
        self.assertEqual(app["display_name"], "Chess!")
        self.assertEqual(app["identifier"], "com.apple.Chess")
        self.assertEqual(app["version"], "3.18")
        self.assertEqual(app["build"], "3.18.1")
        self.assertEqual(app["minimum_system_version"], "10.9.0")
        self.assertEqual(app["package_type"], "APPL")
        self.assertEqual(app["executable_relative"], "Contents/MacOS/Chess")
        self.assertEqual(app["executable_source"], "CFBundleExecutable")
        self.assertEqual(app["architectures"], ["x86_64", "arm64"])
        # The .icns is named without its extension.
        self.assertTrue(app["icon"]["file"].endswith("Contents/Resources/AppIcon.icns"))
        self.assertEqual(sorted(app["icon"]["png"]), [[128, 128], [512, 512]])
        # The older entry is not a PNG and is not a warning on its own.
        self.assertEqual(app["warnings"], [])

    def test_short_fat_table_does_not_report_a_partial_architecture_list(self):
        for order in (">", "<"):
            for magic, layout in ((0xCAFEBABE, "IIIII"), (0xCAFEBABF, "IIQQII")):
                with self.subTest(order=order, magic=magic):
                    # Two entries promised, but the final byte of the second is missing.
                    entry = struct.Struct(order + layout)
                    header = struct.pack(order + "II", magic, 2)
                    table = b"".join(struct.pack(order + "I", cpu).ljust(entry.size, b"\x00")
                                     for cpu in (0x01000007, 0x0100000C))
                    bundle = self.make_bundle(name="Test%d%s.app" % (magic, order), plist={},
                                              executable=header + table[:-1])
                    app = self.json_of(str(bundle))["apps"][0]
                    self.assertIsNone(app["architectures"])
                    self.assertTrue(app["warnings"])

    def test_icon_out_writes_the_largest_png(self):
        small, large = png(64, 64, b"\x01"), png(512, 512, b"\x02")
        icon = icns([(b"ic07", small), (b"ic09", large)])
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Chess", "CFBundleIconFile": "AppIcon"},
                                  executable=fat_macho([0x01000007]), icon=icon)
        out = self.root / "icon.png"

        result = self.run_tool(str(bundle), "--icon-out", str(out))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(out.read_bytes(), large)

    def test_executable_fallbacks(self):
        # NSExecutable names the executable when CFBundleExecutable does not.
        bundle = self.make_bundle(name="Notes.app", plist={"NSExecutable": "Notes"},
                                  executable=thin_macho(0x01000007))
        app = self.json_of(str(bundle))["apps"][0]
        self.assertEqual(app["executable_source"], "NSExecutable")
        self.assertEqual(app["executable_relative"], "Contents/MacOS/Notes")
        # The thin file is one architecture, not a slice list.
        self.assertEqual(app["architectures"], ["x86_64"])

        # Without either key the bundle's own name is the executable's.
        bundle = self.make_bundle(name="Preview.app", plist={}, executable=thin_macho(18, little_endian=False))
        app = self.json_of(str(bundle))["apps"][0]
        self.assertEqual(app["executable_source"], "bundle name")
        self.assertEqual(app["executable_relative"], "Contents/MacOS/Preview")
        self.assertEqual(app["architectures"], ["ppc"])

    def test_executables_outside_the_bundle_do_not_interrupt_a_batch(self):
        outside = self.root / "Other"
        outside.write_bytes(thin_macho(0x0100000C))
        absolute = self.make_bundle(name="Absolute.app", plist={"CFBundleExecutable": str(outside)})
        relative = self.make_bundle(name="Relative.app", plist={"NSExecutable": "../../../Other"})
        linked = self.make_bundle(name="Linked.app", plist={})
        (linked / "Contents/MacOS/Linked").symlink_to(outside)
        good = self.make_bundle(name="Good.app", plist={"CFBundleExecutable": "bin/Start"},
                                executable=thin_macho(0x01000007), executable_name="Good")
        folder = good / "Contents/MacOS/bin"
        folder.mkdir()
        (folder / "Start").symlink_to("../Good")

        result = self.run_tool("--json", str(absolute), str(relative), str(linked), str(good))
        self.assertEqual(result.returncode, 1)
        apps = json.loads(result.stdout)["apps"]
        self.assertEqual(len(apps), 4)
        for app in apps[:3]:
            self.assertIn("outside", app["error"])
            self.assertIsNone(app["executable"])
            self.assertIsNone(app["architectures"])
        self.assertIsNone(apps[3]["error"])
        self.assertEqual(apps[3]["executable_relative"], "Contents/MacOS/bin/Start")
        self.assertEqual(apps[3]["architectures"], ["x86_64"])

    def test_xml_plist_and_missing_executable(self):
        plist = {"CFBundleExecutable": "Gone", "CFBundleName": "Gone"}
        bundle = self.make_bundle(plist=plist, executable=b"", plist_format=plistlib.FMT_XML)
        result = self.run_tool(str(bundle), "--json")
        self.assertEqual(result.returncode, 1)
        app = json.loads(result.stdout)["apps"][0]
        self.assertIn("no executable", app["error"])
        self.assertEqual(app["name"], "Gone")

    def test_not_a_bundle(self):
        directory = self.root / "plain"
        directory.mkdir()
        result = self.run_tool(str(directory), "--json")
        self.assertEqual(result.returncode, 1)
        app = json.loads(result.stdout)["apps"][0]
        self.assertIn("no Contents directory", app["error"])

        bundle = self.root / "NoPlist.app" / "Contents"
        bundle.mkdir(parents=True)
        result = self.run_tool(str(bundle.parent), "--json")
        self.assertEqual(result.returncode, 1)
        app = json.loads(result.stdout)["apps"][0]
        self.assertIn("no Contents/Info.plist", app["error"])

    def test_one_bad_app_does_not_hide_another(self):
        good = self.make_bundle(plist={"CFBundleExecutable": "Chess"}, executable=fat_macho([7]))
        bad = self.root / "broken"
        bad.mkdir()
        result = self.run_tool(str(bad), str(good), "--json")
        self.assertEqual(result.returncode, 1)
        apps = json.loads(result.stdout)["apps"]
        self.assertIsNotNone(apps[0]["error"])
        self.assertIsNone(apps[1]["error"])
        self.assertEqual(apps[1]["architectures"], ["i386"])

    def test_icon_without_png(self):
        icon = icns([(b"ic04", b"jpeg2000 would be here")])
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Old", "CFBundleIconFile": "AppIcon"},
                                  executable=fat_macho([0x01000007]), icon=icon)
        app = self.json_of(str(bundle))["apps"][0]
        self.assertEqual(app["icon"]["png"], [])
        self.assertTrue(any("holds no PNG" in warning for warning in app["warnings"]))

        out = self.root / "icon.png"
        result = self.run_tool(str(bundle), "--icon-out", str(out))
        self.assertEqual(result.returncode, 1)
        self.assertFalse(out.exists())

    def test_named_icon_that_is_missing(self):
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Chess", "CFBundleIconFile": "NotThere"},
                                  executable=fat_macho([0x01000007]))
        app = self.json_of(str(bundle))["apps"][0]
        self.assertIsNone(app["icon"])
        self.assertTrue(any("not in Contents/Resources" in warning for warning in app["warnings"]))

    def test_the_only_icon_is_used_when_none_is_named(self):
        icon = icns([(b"ic07", png(16, 16))])
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Quiet"}, executable=fat_macho([0x01000007]), icon=icon)
        app = self.json_of(str(bundle))["apps"][0]
        self.assertEqual(app["icon"]["source"], "the only icon in Resources")
        self.assertEqual(app["icon"]["png"], [[16, 16]])

    def test_icon_out_needs_one_app(self):
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Chess"}, executable=fat_macho([0x01000007]))
        result = self.run_tool(str(bundle), str(bundle), "--icon-out", str(self.root / "icon.png"))
        self.assertEqual(result.returncode, 2)
        self.assertIn("exactly one app", result.stderr)

    def test_a_reader_that_goes_away_is_not_an_error(self):
        # `darling-appinfo --json | head -1` must not print a traceback or fail.
        bundle = self.make_bundle(plist={"CFBundleExecutable": "Chess"}, executable=fat_macho([0x01000007]))
        result = subprocess.run(
            "%s %s %s --json | head -1" % (sys.executable, SCRIPT, bundle),
            shell=True, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertNotIn("Traceback", result.stderr)
        # The document is pretty-printed, so the first line is its opening brace.
        self.assertEqual(result.stdout.strip(), "{")

    def test_human_output(self):
        plist = {"CFBundleName": "Chess", "CFBundleIdentifier": "com.apple.Chess",
                 "CFBundleExecutable": "Chess", "CFBundleShortVersionString": "3.18",
                 "LSMinimumSystemVersion": "10.9.0", "CFBundleIconFile": "AppIcon"}
        icon = icns([(b"ic07", png(128, 128))])
        bundle = self.make_bundle(plist=plist, executable=fat_macho([0x01000007, 0x0100000C]), icon=icon)
        result = self.run_tool(str(bundle))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("name: Chess", result.stdout)
        self.assertIn("identifier: com.apple.Chess", result.stdout)
        self.assertIn("needs macOS: 10.9.0 or later", result.stdout)
        self.assertIn("executable: Contents/MacOS/Chess (CFBundleExecutable)", result.stdout)
        self.assertIn("architectures: x86_64, arm64", result.stdout)
        self.assertIn("icon:", result.stdout)


if __name__ == "__main__":
    if SCRIPT is None or not SCRIPT.is_file():
        print("usage: darling-appinfo.py <script>", file=sys.stderr)
        sys.exit(2)
    unittest.main(argv=[sys.argv[0], "-v"])
