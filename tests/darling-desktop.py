#!/usr/bin/env python3
# Copyright (C) 2026 Darling Developers
"""Host-side tests for the desktop integration (src/desktop-integration).

Usage: darling-desktop.py <script> <mime xml> <binary desktop> <bundle desktop> <install prefix>

Runs the installed host helper against a stand-in launcher returning LaunchServices snapshots,
and checks reconciliation and launch arguments. Where the host has the
freedesktop.org tools, the shared-mime-info package and all desktop entries are validated too.
"""
import hashlib
import json
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
import xml.etree.ElementTree as ET

SCRIPT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
MIME_XML = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None
DESKTOPS = [Path(path).resolve() for path in sys.argv[3:5]] if len(sys.argv) > 4 else []
PREFIX = sys.argv[5] if len(sys.argv) > 5 else None


def desktop_exec_args(value):
    """Splits an Exec value as the Desktop Entry specification quotes it."""
    args, cur, quoted, escaped, started = [], "", False, False, False
    i = 0
    while i < len(value):
        ch = value[i]
        if escaped:
            cur += ch
            escaped = False
        elif ch == "%" and i + 1 < len(value) and value[i + 1] == "%":
            cur += "%"
            i += 1
        elif quoted and ch == "\\":
            escaped = True
        elif ch == '"':
            quoted = not quoted
            started = True
        elif ch == " " and not quoted:
            if started or cur:
                args.append(cur)
            cur, started = "", False
        else:
            cur += ch
        i += 1
    if started or cur:
        args.append(cur)
    return args


def entry_values(path):
    values = {}
    for line in path.read_text().splitlines():
        if not line.startswith("#") and "=" in line:
            key, value = line.split("=", 1)
            values[key] = value
    return values


class DesktopIntegration(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="darling-desktop-test-")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.prefix = self.root / 'install with  two spaces 25% $"`\\'
        self.output = self.root / "data/applications"
        launcher = self.prefix / "bin/darling"
        launcher.parent.mkdir(parents=True)
        self.helper = launcher.with_name("darling-desktop")
        shutil.copy2(SCRIPT, self.helper)
        self.snapshot = self.root / "snapshot.plist"
        self.received = self.root / "received.json"
        launcher.write_text("""#!/usr/bin/env python3
import json
import os
from pathlib import Path
import sys
assert sys.argv[1:3] == ["exec", str(Path(sys.argv[0]).parent.parent /
    "libexec/darling/usr/libexec/darling/desktop-apps")]
assert "DPREFIX" not in os.environ and "DARLING_PROFILE" not in os.environ
if sys.argv[3:] == ["snapshot"]:
    sys.stdout.buffer.write(Path(os.environ["SNAPSHOT_FIXTURE"]).read_bytes())
else:
    output = Path(os.environ["ARGUMENT_FIXTURE"])
    output.with_suffix(".tmp").write_text(json.dumps(sys.argv[3:]))
    output.with_suffix(".tmp").replace(output)
""")
        launcher.chmod(0o755)
        self.env = dict(os.environ, HOME=str(self.root), DPREFIX="/wrong", DARLING_PROFILE="wrong",
                        XDG_DATA_HOME=str(self.output.parent), XDG_STATE_HOME=str(self.root / "state"),
                        XDG_CONFIG_HOME=str(self.root / "config"), XDG_DATA_DIRS=str(self.prefix / "share"),
                        SNAPSHOT_FIXTURE=str(self.snapshot), ARGUMENT_FIXTURE=str(self.received),
                        DBUS_SESSION_BUS_ADDRESS="disabled:")
        self.apps = [
            {"path": "/Applications/Viewer.app", "bundle_id": "org.example.viewer", "name": "Viewer"},
            {"path": "/Volumes/Stuff/Another  Viewer %F ä.app", "bundle_id": "org.example.viewer",
             "name": "Another \\ name\n[Desktop Entry]\nExec=%F"},
        ]
        self.write_snapshot(self.apps)

    def write_snapshot(self, apps):
        self.snapshot.write_bytes(plistlib.dumps({"version": 1, "apps": apps}, fmt=plistlib.FMT_BINARY))

    def run_helper(self, *args, check=True):
        return subprocess.run([str(self.helper), *args], env=self.env, check=check, timeout=5,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

    def desktop_for(self, app):
        app_id = hashlib.sha256(app["path"].encode()).hexdigest()
        return self.output / f"org.darlinghq.Darling.App.h{app_id}.desktop"

    def test_registered_apps_reconcile(self):
        self.run_helper("sync")
        first, second = map(self.desktop_for, self.apps)
        self.assertEqual(len(list(self.output.glob("*.desktop"))), 2)
        self.assertEqual(entry_values(first)["Name"], "Viewer")
        self.assertEqual(entry_values(second)["Name"], r"Another \\ name [Desktop Entry] Exec=%F")
        self.assertNotEqual(entry_values(first)["Exec"], entry_values(second)["Exec"])
        self.assertNotIn("%F", entry_values(second)["Exec"])
        self.assertNotIn("MimeType", entry_values(second))

        self.apps[1]["name"] = "Updated Name"
        self.write_snapshot(self.apps[1:])
        self.run_helper()  # default invocation also syncs
        self.assertFalse(first.exists())
        self.assertEqual(entry_values(second)["Name"], "Updated Name")

    def test_incomplete_snapshot_preserves_entries(self):
        self.run_helper("sync")
        path = self.desktop_for(self.apps[0])
        previous = path.read_bytes()
        self.snapshot.write_bytes(b"not a property list")
        self.assertNotEqual(self.run_helper("sync", check=False).returncode, 0)
        self.assertEqual(path.read_bytes(), previous)
        self.write_snapshot([])
        self.run_helper("sync")
        self.assertFalse(path.exists())

    def test_user_entries_are_preserved(self):
        first, second = map(self.desktop_for, self.apps)
        self.output.mkdir(parents=True)
        unrelated = self.root / "unrelated"
        unrelated.write_text("unchanged")
        first.symlink_to(unrelated)
        self.run_helper("sync")
        self.assertTrue(first.is_symlink())
        second.write_text("[Desktop Entry]\nHidden=true\n")
        self.run_helper("clean")
        self.assertEqual(second.read_text(), "[Desktop Entry]\nHidden=true\n")
        self.assertEqual(unrelated.read_text(), "unchanged")

    def test_clean_removes_owned_entries_without_a_guest(self):
        self.run_helper("sync")
        self.snapshot.unlink()
        self.run_helper("clean")
        self.assertEqual(list(self.output.glob("*.desktop")), [])

    def test_packaged_copy_is_omitted(self):
        finder = {"path": "/System/Library/CoreServices/Finder.app", "bundle_id": "com.apple.finder", "name": "Finder"}
        other = dict(finder, path="/Applications/Another Finder.app")
        self.write_snapshot([finder, other])
        desktop_dir = self.prefix / "share/applications"
        desktop_dir.mkdir(parents=True)
        (desktop_dir / "org.darlinghq.Darling.Finder.desktop").touch()
        self.run_helper("sync")
        self.assertFalse(self.desktop_for(finder).exists())
        self.assertTrue(self.desktop_for(other).exists())

    @unittest.skipUnless(shutil.which("gio"), "no gio")
    def test_real_launcher_passes_exact_guest_path(self):
        self.run_helper("sync")
        app = self.apps[1]
        subprocess.run(["gio", "launch", str(self.desktop_for(app))], env=self.env, check=True, timeout=5)
        for _ in range(100):
            if self.received.is_file():
                break
            time.sleep(0.02)
        self.assertEqual(json.loads(self.received.read_text()), ["launch", app["path"], app["bundle_id"]])

    def test_generic_entries(self):
        self.assertEqual(len(DESKTOPS), 2)
        binary = entry_values(DESKTOPS[0])
        bundle = entry_values(DESKTOPS[1])
        self.assertEqual(binary["MimeType"], "application/x-mach-binary;")
        self.assertEqual(desktop_exec_args(binary["Exec"]), [PREFIX + "/bin/darling", "%f"])
        self.assertEqual(bundle["MimeType"], "application/x-apple-app-bundle;")
        self.assertEqual(desktop_exec_args(bundle["Exec"]), [PREFIX + "/bin/darling", "open", "%f"])

    def test_desktop_files_validate(self):
        validator = shutil.which("desktop-file-validate")
        if validator is None:
            self.skipTest("no desktop-file-validate")
        self.run_helper("sync")
        paths = list(self.output.glob("*.desktop")) + DESKTOPS
        for path in paths:
            result = subprocess.run([validator, str(path)], stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            self.assertEqual(result.returncode, 0, f"{path}: {result.stdout}")
            self.assertNotIn("error", result.stdout, f"{path}: {result.stdout}")

    def test_mime_xml(self):
        root = ET.parse(MIME_XML).getroot()
        self.assertEqual(root.tag, "{http://www.freedesktop.org/standards/shared-mime-info}mime-info")
        types = {element.attrib["type"] for element in root}
        self.assertIn("application/x-mach-binary", types)
        self.assertIn("application/x-apple-app-bundle", types)

        if shutil.which("update-mime-database") is None:
            return
        mime_root = self.root / "mime"
        packages = mime_root / "packages"
        packages.mkdir(parents=True)
        shutil.copy(MIME_XML, packages)
        subprocess.run(["update-mime-database", str(mime_root)], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        globs = (mime_root / "globs2").read_text()
        self.assertIn(":application/x-mach-binary:*.dylib", globs)
        self.assertIn(":application/x-apple-app-bundle:*.app", globs)


if __name__ == "__main__":
    if any(item is None for item in (SCRIPT, MIME_XML, PREFIX)) or len(DESKTOPS) != 2:
        sys.exit(__doc__)
    unittest.main(argv=sys.argv[:1])
