#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""The desktop entries, MIME definition and icons installed by Darling's GUI applications.
Host-only; needs a configured build tree.

Usage: desktop-integration.py <build dir> <install prefix> [<install bindir>]

Installs the three app directories into a scratch DESTDIR under the build tree, then checks the files
against the Desktop Entry and Shared MIME-info specifications (freedesktop.org) with the host's own tools:
desktop-file-validate, update-mime-database, update-desktop-database and gio. A missing tool skips its check.
"""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

BUILD = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
PREFIX = sys.argv[2] if len(sys.argv) > 2 else None
BINDIR = sys.argv[3] if len(sys.argv) > 3 else f"{PREFIX}/bin"
ID = "org.darlinghq.Darling.DiskImageMounter"
FINDER_ID = "org.darlinghq.Darling.Finder"
PREFERENCES_ID = "org.darlinghq.Darling.SystemPreferences"
TYPE = "application/x-apple-diskimage"
MACINTOSH_TYPE = "application/x-macintosh-disk-image"
DC42_TYPE = "application/x-diskcopy42-image"
TWOIMG_TYPE = "application/x-2img-image"
MOOF_TYPE = "application/x-moof-image"
TYPES = (TYPE, MACINTOSH_TYPE, DC42_TYPE, TWOIMG_TYPE, MOOF_TYPE)
IMAGES = Path(__file__).resolve().parent / "fixtures" / "make-classic-images.py"
SIZES = (16, 32, 128, 256, 512)
FREEDESKTOP = Path("/usr/share/mime/packages/freedesktop.org.xml")
HAVE_MIME = shutil.which("update-mime-database") is not None


def desktop_exec_args(value):
    """Splits an Exec value as the Desktop Entry specification quotes it"""
    args, cur, quoted, escaped, started = [], "", False, False, False
    for ch in value.replace("\\\\", "\\"):
        if escaped:
            cur += ch
            escaped = False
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
    if started or cur:
        args.append(cur)
    return [arg.replace("%%", "%") for arg in args]


class DesktopIntegration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(prefix="desktop-integration-", dir=BUILD)
        cls.dest = Path(cls.tmp.name)
        for app in ("DiskImageMounter", "Finder", "SystemPreferences"):
            result = subprocess.run(["cmake", "-DCOMPONENT=gui", "-P", str(BUILD / "src" / app / "cmake_install.cmake")],
                                    env=dict(os.environ, DESTDIR=str(cls.dest)), cwd=BUILD,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if result.returncode != 0:
                raise RuntimeError("install failed:\n" + result.stdout)
        cls.share = Path(str(cls.dest) + PREFIX) / "share"

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def entry(self, desktop_id=ID):
        return self.share / "applications" / (desktop_id + ".desktop")

    def entry_keys(self, desktop_id=ID):
        keys = {}
        for line in self.entry(desktop_id).read_text().splitlines():
            if "=" in line and not line.startswith("#"):
                key, value = line.split("=", 1)
                keys[key.strip()] = value.strip()
        return keys

    def scratch_mime(self, with_freedesktop):
        root = Path(tempfile.mkdtemp(dir=self.dest))
        packages = root / "mime" / "packages"
        packages.mkdir(parents=True)
        shutil.copy(self.share / "mime" / "packages" / (ID + ".xml"), packages)
        if with_freedesktop:
            shutil.copy(FREEDESKTOP, packages)
        subprocess.run(["update-mime-database", str(root / "mime")], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return root / "mime"

    def test_files(self):
        self.assertTrue(self.entry().is_file(), self.entry())
        self.assertTrue((self.share / "mime" / "packages" / (ID + ".xml")).is_file())
        for desktop_id in (ID, FINDER_ID):
            for n in SIZES:
                png = self.share / "icons" / "hicolor" / f"{n}x{n}" / "apps" / (desktop_id + ".png")
                data = png.read_bytes()
                self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n", png)
                self.assertEqual(struct.unpack(">II", data[16:24]), (n, n), png)

    def test_desktop_entry(self):
        cases = {
            ID: (ID, ["--", "%F"]),
            FINDER_ID: (FINDER_ID, ["-a", "/System/Library/CoreServices/Finder.app"]),
            PREFERENCES_ID: ("preferences-system", ["-a", "/Applications/System Preferences.app"]),
        }
        launcher = ["env", "-u", "DPREFIX", "-u", "DARLING_PROFILE", BINDIR + "/darling", "open"]
        for desktop_id, (icon, operands) in cases.items():
            with self.subTest(desktop_id=desktop_id):
                if shutil.which("desktop-file-validate"):
                    result = subprocess.run(["desktop-file-validate", str(self.entry(desktop_id))],
                                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                    self.assertEqual(result.returncode, 0, result.stdout)
                keys = self.entry_keys(desktop_id)
                self.assertEqual(keys.get("Type"), "Application")
                self.assertEqual(keys.get("Terminal"), "false")
                self.assertEqual(keys.get("Icon"), icon)
                self.assertEqual(keys.get("NoDisplay"), "true" if desktop_id == ID else None)
                self.assertEqual(keys.get("MimeType"), "".join(t + ";" for t in TYPES) if desktop_id == ID else None)
                self.assertEqual(desktop_exec_args(keys.get("Exec", "")), launcher + operands)

    @unittest.skipUnless(HAVE_MIME, "no update-mime-database (shared-mime-info)")
    def test_mime_alone(self):
        globs = (self.scratch_mime(False) / "globs2").read_text()
        self.assertIn(f":{TYPE}:*.dmg", globs)

    @unittest.skipUnless(HAVE_MIME and FREEDESKTOP.is_file(), "no shared-mime-info on this host")
    def test_mime_with_freedesktop(self):
        mime = self.scratch_mime(True)
        lines = [line for line in (mime / "globs2").read_text().splitlines() if line.endswith(":*.dmg")]
        # update-mime-database keeps one line per package that defines the pattern; identical lines (same weight,
        # same type) can't disagree, so what matters is that every one names this type
        self.assertTrue(lines, "no *.dmg pattern")
        self.assertEqual(lines, [l for l in lines if l.split(":")[1] == TYPE], lines)
        self.assertIn('xml:lang="de"', (mime / "application" / "x-apple-diskimage.xml").read_text())

    @unittest.skipUnless(HAVE_MIME and shutil.which("gio") and shutil.which("update-desktop-database"),
                         "no gio, update-desktop-database or update-mime-database")
    def test_handler(self):
        mime = self.scratch_mime(False)
        share = mime.parent
        shutil.copytree(self.share / "applications", share / "applications")
        subprocess.run(["update-desktop-database", str(share / "applications")], check=True)
        env = dict(os.environ, XDG_DATA_HOME=str(share), XDG_DATA_DIRS=str(share), XDG_CONFIG_HOME=str(share / "config"),
                   XDG_CONFIG_DIRS=str(share / "config"))
        for mime_type in TYPES:
            with self.subTest(mime_type=mime_type):
                result = subprocess.run(["gio", "mime", mime_type], env=env, stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, text=True)
                self.assertIn(ID + ".desktop", result.stdout)

    @unittest.skipUnless(HAVE_MIME and FREEDESKTOP.is_file() and shutil.which("gio"),
                         "no gio or shared-mime-info on this host")
    def test_classic_images_by_content(self):
        share = self.scratch_mime(True).parent
        images = Path(tempfile.mkdtemp(dir=self.dest))
        subprocess.run([sys.executable, "-I", str(IMAGES), str(images)], check=True)
        env = dict(os.environ, XDG_DATA_HOME=str(share), XDG_DATA_DIRS=str(share))

        def type_of(name):
            result = subprocess.run(["gio", "info", "-a", "standard::content-type", str(images / name)], env=env,
                                    check=True, stdout=subprocess.PIPE, text=True)
            return result.stdout.split("content-type: ")[1].strip()

        # by content alone: a name no type claims
        shutil.copy(images / "mfs.dsk", images / "volume")
        shutil.copy(images / "mfs.dc42", images / "diskcopy")
        self.assertEqual(type_of("volume"), MACINTOSH_TYPE)
        self.assertEqual(type_of("diskcopy"), DC42_TYPE)
        self.assertEqual(type_of("mfs.dc42"), DC42_TYPE)
        (images / "container").write_bytes(b"2IMG" + bytes(1020))
        shutil.copy(images / "container", images / "floppy.2mg")
        self.assertEqual(type_of("container"), TWOIMG_TYPE)
        self.assertEqual(type_of("floppy.2mg"), TWOIMG_TYPE)
        # *.dsk and *.image are not ours: where the host's database names them for another type (a newer
        # shared-mime-info has *.dsk for Amstrad and Spectrum floppies), that type stays
        globs = (share / "mime" / "globs2").read_text().splitlines()
        for name in ("mfs.dsk", "mfs.image"):
            if not any(line.endswith(":*" + Path(name).suffix) for line in globs):
                self.assertEqual(type_of(name), MACINTOSH_TYPE, name)
        # *.img is named for every system's images: the desktop's own type stays, ours is not taken from it
        for name in ("mfs.img", "pc.img"):
            self.assertNotIn(type_of(name), TYPES, name)


if __name__ == "__main__":
    if BUILD is None or PREFIX is None:
        sys.exit(__doc__)
    unittest.main(argv=sys.argv[:1])
