#!/usr/bin/env python3
# Copyright (C) 2026 Darling Developers
"""Host-side tests for the desktop integration (src/desktop-integration).

Usage: darling-desktop.py <script> <mime xml> <binary desktop> <bundle desktop> <install bindir>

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
BINDIR = sys.argv[5] if len(sys.argv) > 5 else None


# These only bound a hang. The helper syncs what it writes to disk and runs a second Python
# process, so on a loaded machine or a slow disk a single run can take many seconds.
TIMEOUT = 60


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
        return subprocess.run([str(self.helper), *args], env=self.env, check=check, timeout=TIMEOUT,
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
        subprocess.run(["gio", "launch", str(self.desktop_for(app))], env=self.env, check=True, timeout=TIMEOUT)
        for _ in range(TIMEOUT * 50):
            if self.received.is_file():
                break
            time.sleep(0.02)
        self.assertEqual(json.loads(self.received.read_text()), ["launch", app["path"], app["bundle_id"]])

    def test_generic_entries(self):
        self.assertEqual(len(DESKTOPS), 2)
        binary = entry_values(DESKTOPS[0])
        bundle = entry_values(DESKTOPS[1])
        self.assertEqual(binary["MimeType"], "application/x-mach-binary;")
        self.assertEqual(desktop_exec_args(binary["Exec"]), [BINDIR + "/darling", "%f"])
        self.assertEqual(bundle["MimeType"], "application/x-apple-app-bundle;")
        self.assertEqual(desktop_exec_args(bundle["Exec"]), [BINDIR + "/darling", "open", "%f"])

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

    def test_list_json_reports_every_app(self):
        self.run_helper("sync")
        result = self.run_helper("list", "--json")
        document = json.loads(result.stdout)
        self.assertEqual(document["schema"], 1)
        self.assertEqual(document["prefix"], str(self.prefix))
        self.assertEqual(document["output_dir"], str(self.output))
        self.assertEqual(len(document["apps"]), 2)

        by_path = {app["path"]: app for app in document["apps"]}
        viewer = by_path["/Applications/Viewer.app"]
        self.assertEqual(viewer["name"], "Viewer")
        self.assertEqual(viewer["bundle_id"], "org.example.viewer")
        self.assertEqual(viewer["app_id"], hashlib.sha256(b"/Applications/Viewer.app").hexdigest())
        self.assertEqual(viewer["entry"], str(self.desktop_for(self.apps[0])))
        self.assertTrue(viewer["published"])
        self.assertFalse(viewer["packaged"])

        # The identity is the one `launch` takes, so a launcher can start an application with it.
        self.assertTrue(self.run_helper("list", "--json").stdout.count(viewer["app_id"]) >= 1)
        self.assertIn(viewer["app_id"], str(self.desktop_for(self.apps[0])))

    def test_list_without_sync_reports_unpublished(self):
        result = self.run_helper("list", "--json")
        apps = json.loads(result.stdout)["apps"]
        self.assertEqual(len(apps), 2)
        self.assertFalse(any(app["published"] for app in apps))
        # Nothing was written: not even the state directory, and certainly no entry.
        self.assertEqual(list(self.output.glob("*.desktop")), [])
        self.assertFalse((self.root / "state/darling").exists())

    def test_list_is_readable_as_text(self):
        result = self.run_helper("list")
        self.assertIn("Viewer", result.stdout)
        self.assertIn("org.example.viewer", result.stdout)
        self.assertIn("/Applications/Viewer.app", result.stdout)

    def test_list_sorts_by_name(self):
        apps = json.loads(self.run_helper("list", "--json").stdout)["apps"]
        names = [app["name"].casefold() for app in apps]
        self.assertEqual(names, sorted(names))

    def test_list_names_packaged_apps(self):
        finder = {"path": "/System/Library/CoreServices/Finder.app", "bundle_id": "com.apple.finder",
                  "name": "Finder"}
        self.write_snapshot([finder, self.apps[0]])
        desktop_dir = self.prefix / "share/applications"
        desktop_dir.mkdir(parents=True, exist_ok=True)
        (desktop_dir / "org.darlinghq.Darling.Finder.desktop").touch()
        apps = json.loads(self.run_helper("list", "--json").stdout)["apps"]
        by_path = {app["path"]: app for app in apps}
        self.assertTrue(by_path["/System/Library/CoreServices/Finder.app"]["packaged"])
        self.assertFalse(by_path["/Applications/Viewer.app"]["packaged"])

    def test_json_is_refused_outside_list(self):
        self.assertNotEqual(self.run_helper("sync", "--json", check=False).returncode, 0)
        self.assertNotEqual(self.run_helper("clean", "--json", check=False).returncode, 0)

    def test_list_reports_a_broken_snapshot(self):
        self.snapshot.write_bytes(b"not a property list")
        result = self.run_helper("list", "--json", check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("darling-desktop:", result.stderr)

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
    if any(item is None for item in (SCRIPT, MIME_XML, BINDIR)) or len(DESKTOPS) != 2:
        sys.exit(__doc__)
    unittest.main(argv=sys.argv[:1])
