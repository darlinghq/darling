#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""The order kHandlerOrderSQL (LSInfo.m) gives the applications that claim a type or a name extension, run against
launchservicesd's schema: platform applications (under /System, or with a bundle identifier of the system's vendors,
Apple's and Darling's, which is how the applications Darling installs under /Applications are told) first whatever
their rank, then the handler ranks, then the bundle registered first. TextEdit (rank Default) stays the handler of
text files when another application claims them with rank Owner (observed on macOS 10.14.4, see
tests/launchservices-text-handler.m)."""
import pathlib
import re
import sqlite3
import sys
import unittest

root = pathlib.Path(__file__).resolve().parents[1]
ls = root / "src/frameworks/CoreServices/src/LaunchServices"
source = pathlib.Path(sys.argv.pop(1)) if len(sys.argv) == 2 else ls / "LSInfo.m"
text = source.read_text()
match = re.search(r'kHandlerOrderSQL = (.*?);', text, re.S)
order = "".join(re.findall(r'@"([^"\n]*)"', match.group(1))) if match else None
# the queries are built from the same pieces as LSGetApplicationForInfo's: bundles with their document types
base = "select path from bundle INNER JOIN app_doc AD on AD.bundle=bundle.id where bundle.package_type='APPL'"


class HandlerOrder(unittest.TestCase):
    def setUp(self):
        self.assertIsNotNone(order, "LSInfo.m has no kHandlerOrderSQL")
        self.db = sqlite3.connect(":memory:")
        self.addCleanup(self.db.close)
        self.db.executescript((ls / "launchservicesd/schema.sql").read_text())

    def claim(self, ident, path, bundle_id, rank="Default"):
        self.db.execute("INSERT INTO bundle(id,path,bundle_id,checksum,package_type) VALUES(?,?,?,?,?)",
                        (ident, path, bundle_id, 1, "APPL"))
        self.db.execute("INSERT INTO app_doc(id,bundle,role,rank) VALUES(?,?,?,?)", (ident, ident, "Editor", rank))

    def apps(self):
        return [row[0] for row in self.db.execute(base + order)]

    def test_darling_application_outranks_a_user_application_with_a_higher_rank(self):
        # a database kept from an earlier version: the user's application was registered first
        self.claim(34, "/Applications/Editor.app", "org.example.editor", "Owner")
        self.claim(35, "/Applications/TextEdit.app", "com.apple.TextEdit", "Default")
        self.assertEqual(self.apps(), ["/Applications/TextEdit.app", "/Applications/Editor.app"])

    def test_apple_identifier_counts_as_platform(self):
        self.claim(1, "/Applications/Editor.app", "org.example.editor", "Owner")
        self.claim(2, "/Applications/Notes.app", "com.apple.Notes", "Alternate")
        self.assertEqual(self.apps(), ["/Applications/Notes.app", "/Applications/Editor.app"])

    def test_system_path_counts_as_platform(self):
        self.claim(1, "/Applications/Editor.app", "org.example.editor", "Owner")
        self.claim(2, "/System/Library/CoreServices/Viewer.app", "org.example.viewer", "Alternate")
        self.assertEqual(self.apps(), ["/System/Library/CoreServices/Viewer.app", "/Applications/Editor.app"])

    def test_identifier_of_another_vendor_is_not_platform(self):
        self.claim(1, "/Applications/A.app", "org.example.com.apple.A", "Alternate")
        self.claim(2, "/Applications/B.app", "org.example.B", "Owner")
        self.assertEqual(self.apps(), ["/Applications/B.app", "/Applications/A.app"])

    def test_rank_orders_the_applications_of_the_user(self):
        for ident, rank in ((1, "Alternate"), (2, "Default"), (3, "Owner"), (4, "None")):
            self.claim(ident, f"/Applications/{ident}.app", f"org.example.{ident}", rank)
        self.assertEqual(self.apps(), [f"/Applications/{i}.app" for i in (3, 2, 1, 4)])

    def test_equal_ranks_prefer_the_bundle_registered_first(self):
        self.claim(7, "/Applications/Late.app", "org.example.late")
        self.claim(3, "/Applications/Early.app", "org.example.early")
        self.assertEqual(self.apps(), ["/Applications/Early.app", "/Applications/Late.app"])

    def test_platform_applications_are_ordered_by_rank(self):
        self.claim(1, "/Applications/TextEdit.app", "com.apple.TextEdit", "Alternate")
        self.claim(2, "/System/Library/CoreServices/Finder.app", "com.apple.finder", "Default")
        self.assertEqual(self.apps(), ["/System/Library/CoreServices/Finder.app", "/Applications/TextEdit.app"])

    def test_darling_fallback_claim_yields_to_every_other_application(self):
        # .dsk and .image: macOS declares them for no application, so whoever else claims them comes first
        self.claim(1, "/System/Library/CoreServices/DiskImageMounter.app", "com.apple.DiskImageMounter",
                   "DarlingFallback")
        self.claim(2, "/Applications/Emulator.app", "org.example.emulator", "Alternate")
        self.claim(3, "/Applications/Unranked.app", "org.example.unranked", "None")
        self.assertEqual(self.apps(), ["/Applications/Emulator.app", "/Applications/Unranked.app",
                                       "/System/Library/CoreServices/DiskImageMounter.app"])


unittest.main()
