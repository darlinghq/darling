#!/usr/bin/env python3
# UTTypeAHAP and the UTType constants of macOS 15 (VibeDarling/darling#861): UTTypeConstants.h and UTCoreTypes.h
# name the same constants, and the bundles that declare the system's types give each new one the
# documented identifier, supertypes and tags. Identifiers and supertypes are those of Apple's UTType
# documentation; public.geojson's supertype is RFC 7946's; tags are IANA's and the DNG specification's.
# UTTypeAHAP, UTTypeDNG and the tags of UTTypeTarArchive follow what macOS 26.7.3 reports.
# Usage: python3 tests/uttype-newer-constants.py [source directory]
import os
import plistlib
import re
import sys

root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..')
framework = os.path.join(root, 'src/frameworks/UniformTypeIdentifiers')

# constant: (identifier, documented supertypes, filename extension, MIME types)
EXPECTED = {
    'UTTypeAHAP': ('com.apple.haptics.ahap', ['public.json', 'public.haptics-content'], 'ahap', None),
    'UTTypeCSS': ('public.css', ['public.text'], 'css', 'text/css'),
    'UTTypeTarArchive': ('public.tar-archive', ['public.data', 'public.archive'], 'tar', ['application/x-tar', 'application/tar']),
    'UTTypeHEICS': ('public.heics', ['public.heif-standard'], 'heics', 'image/heic-sequence'),
    'UTTypeEXR': ('com.ilm.openexr-image', ['public.image'], 'exr', None),
    'UTTypeDNG': ('com.adobe.raw-image', ['public.camera-raw-image', 'public.image'], 'dng', 'image/x-adobe-dng'),
    'UTTypeJPEGXL': ('public.jpeg-xl', ['public.image'], 'jxl', 'image/jxl'),
    'UTTypeGeoJSON': ('public.geojson', ['public.json'], 'geojson', 'application/geo+json'),
    'UTTypeLinkPresentationMetadata': ('com.apple.linkpresentation.metadata', ['public.data'], None, None),
}

failures = []


def check(ok, message):
    if not ok:
        failures.append(message)


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()


table = dict(re.findall(r'^UT_CONSTANT\((\w+), "([^"]+)"\)$',
                        read(os.path.join(framework, 'src/UTTypeConstants.h')), re.M))
header = re.findall(r'^extern UTType \*const (\w+)\b',
                    read(os.path.join(framework, 'include/UniformTypeIdentifiers/UTCoreTypes.h')), re.M)
check(len(header) == len(set(header)), 'UTCoreTypes.h declares a constant twice')
for name in sorted(set(header) - set(table)):
    failures.append(name + ' is declared in UTCoreTypes.h but not in UTTypeConstants.h')
for name in sorted(set(table) - set(header)):
    failures.append(name + ' is in UTTypeConstants.h but not declared in UTCoreTypes.h')


def as_list(value):
    return value if isinstance(value, list) else [] if value is None else [value]


# launchservicesd registers CoreTypes.bundle first and prefers its declarations.
declarations = {}
for path in ('src/frameworks/CoreServices/CoreTypes/Info.plist', 'src/frameworks/CoreServices/Info.plist'):
    with open(os.path.join(root, path), 'rb') as f:
        plist = plistlib.load(f)
    for key in ('UTExportedTypeDeclarations', 'UTImportedTypeDeclarations'):
        for declaration in plist.get(key, []):
            declarations.setdefault(declaration['UTTypeIdentifier'], declaration)


def supertypes(identifier):
    seen, pending = set(), [identifier]
    while pending:
        for parent in as_list(declarations.get(pending.pop(), {}).get('UTTypeConformsTo')):
            if parent not in seen:
                seen.add(parent)
                pending.append(parent)
    return seen


for name, (identifier, parents, extension, mime) in EXPECTED.items():
    check(table.get(name) == identifier, '%s is %s, not %s' % (name, table.get(name), identifier))
    declaration = declarations.get(identifier)
    if declaration is None:
        failures.append(identifier + ' is not declared')
        continue
    for parent in parents:
        check(parent in supertypes(identifier), '%s does not conform to %s' % (identifier, parent))
        check(parent in declarations, 'the supertype %s is not declared' % parent)
    tags = declaration.get('UTTypeTagSpecification', {})
    for tag_class, tag in (('public.filename-extension', extension), ('public.mime-type', mime)):
        found = as_list(tags.get(tag_class))
        check(found == as_list(tag), '%s: %s is %s, not %s' % (identifier, tag_class, found, as_list(tag)))
        for one in as_list(tag):
            others = [i for i, d in declarations.items()
                      if i != identifier and one in as_list(d.get('UTTypeTagSpecification', {}).get(tag_class))]
            check(not others, '%s %s is also claimed by %s' % (tag_class, one, ', '.join(others)))

for failure in failures:
    print('FAIL: ' + failure)
if not failures:
    print('PASS: %d constants' % len(table))
sys.exit(1 if failures else 0)
