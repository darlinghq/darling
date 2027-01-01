#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
"""The mapping of name extensions and HFS type codes to disk image types that DiskImageMounter.app declares.

The identifiers, names and tags are those UTTypeCreateAllIdentifiersForTag and UTTypeCopyDeclaration report on
macOS 10.14.4. macOS declares no type for .dsk, .image, .2mg, .2img, .hdv and .moof; Darling's own type for them is claimed with the
rank that keeps every other application ahead (tests/launchservices-platform-handlers.py)."""
import pathlib
import plistlib
import unittest

INFO = pathlib.Path(__file__).resolve().parents[1] / "src/DiskImageMounter/Info.plist"
OWN = "org.darlinghq.disk-image-classic"
EXTENSIONS = {
    "dmg": "com.apple.disk-image-udif", "udif": "com.apple.disk-image-udif",
    "img": "com.apple.disk-image-ndif", "ndif": "com.apple.disk-image-ndif",
    "dc42": "com.apple.disk-image-dc42", "diskcopy42": "com.apple.disk-image-dc42",
    "smi": "com.apple.disk-image-smi",
    "dsk": OWN, "image": OWN, "2mg": OWN, "2img": OWN, "hdv": OWN, "moof": OWN,
}
OSTYPES = {
    "devi": "com.apple.disk-image-udif",
    "dimg": "com.apple.disk-image-ndif", "hdro": "com.apple.disk-image-ndif",
    "rohd": "com.apple.disk-image-ndif", "hdcm": "com.apple.disk-image-ndif",
    "dImg": "com.apple.disk-image-dc42",
    "hdrv": "com.apple.disk-image-raw", "DDim": "com.apple.disk-image-raw", "devr": "com.apple.disk-image-raw",
}


class DiskImageTypes(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with INFO.open("rb") as file:
            cls.info = plistlib.load(file)
        cls.types = {t["UTTypeIdentifier"]: t for t in cls.info["UTExportedTypeDeclarations"]}

    def tagged(self, tag_class):
        found = {}
        for identifier, declaration in self.types.items():
            for tag in declaration["UTTypeTagSpecification"].get(tag_class, []):
                self.assertNotIn(tag, found, "one type for each tag")
                found[tag] = identifier
        return found

    def test_extensions(self):
        self.assertEqual(self.tagged("public.filename-extension"), EXTENSIONS)

    def test_ostypes(self):
        self.assertEqual(self.tagged("com.apple.ostype"), OSTYPES)

    def test_every_type_is_a_disk_image(self):
        for identifier, declaration in self.types.items():
            self.assertIn("com.apple.disk-image", declaration["UTTypeConformsTo"], identifier)

    def test_claims(self):
        ranks = {}
        for document in self.info["CFBundleDocumentTypes"]:
            for identifier in document["LSItemContentTypes"]:
                ranks[identifier] = document.get("LSHandlerRank")
        self.assertEqual(set(ranks), set(self.types) | {"public.disk-image"})
        self.assertEqual({i for i, rank in ranks.items() if rank == "DarlingFallback"}, {OWN})
        # the fallback type carries only extensions macOS leaves undeclared
        self.assertEqual(sorted(self.types[OWN]["UTTypeTagSpecification"]["public.filename-extension"]),
                         ["2img", "2mg", "dsk", "hdv", "image", "moof"])


if __name__ == "__main__":
    unittest.main()
