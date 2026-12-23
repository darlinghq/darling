#!/usr/bin/env python3
"""Runs tools/darling-stub-gen with fake nm, otool and class-dump, which print
hand-written text, and checks the names and contents of the files it generates.
No Mach-O file is read."""

import os
import subprocess
import sys
import tempfile
import unittest

STUB_GEN = os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "tools", "darling-stub-gen")
BINARY = "/System/Library/Frameworks/Fake.framework/Versions/A/Fake"

# The layout class-dump prints, with made-up declarations
CLASS_DUMP = """\
@protocol FKForwardOnly;
@protocol FKListed, FKAlsoListed;

@protocol FKDelegate <NSObject>
- (void)fakeDidFinish:(id)arg1;
@end

@protocol FKPlain
@end

@protocol NSCopying
- (id)copyWithZone:(struct _NSZone *)arg1;
@end

@protocol NSWindowDelegate <NSObject>
@end

@protocol OS_os_log <NSObject>
@end

__attribute__((visibility("hidden")))
@interface FKRoot
{
    Class isa;
}

+ (id)alloc;

@end

@interface FKRootConforming <NSObject>
{
    Class isa;
}

@end

@interface FKBare
@end

@interface NSObject <NSObject>
{
    Class isa;
}

@end

@interface NSString (FKAdditions)
- (id)fk_trimmed;
@end

@interface FKDerived : NSObject <FKDelegate, FKPlain>
{
    id _delegate;
}

- (void)fakeDidFinish:(id)arg1;

@end

@protocol FK$Proto
@end

@interface FK$Dollar : NSObject
@end

@protocol ../FKEscapeProtocol
@end

@interface ../FKEscape : NSObject
@end

@interface FKSlash/../../FKEscape
@end

@interface FKModule.FKSwift : NSObject
@end
"""

PROTOCOLS = ["FKDelegate", "FKPlain", "FK$Proto"]
# Protocols that system headers define, which get no stub
SYSTEM_PROTOCOLS = ["NSCopying", "NSWindowDelegate", "OS_os_log"]
CLASSES = ["FKRoot", "FKRootConforming", "FKBare", "FKDerived", "FK$Dollar"]
# Declarations with no usable name, which are reported
UNUSABLE = ["@protocol ../FKEscapeProtocol", "@interface ../FKEscape : NSObject",
            "@interface FKSlash/../../FKEscape", "@interface FKModule.FKSwift : NSObject"]


def without_copyright(path):
    with open(path) as f:
        text = f.read()
    return text[text.index("*/\n\n") + 4:]


class StubGen(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        tools = os.path.join(cls.tmp.name, "tools")
        os.mkdir(tools)
        outputs = {
            "nm": "0000000000000f00 T _FKFunction\n",
            "otool": BINARY + ":\n\t" + BINARY + " (compatibility version 1.0.0, current version 2.0.0)\n",
            "class-dump": CLASS_DUMP,
        }
        for name, output in outputs.items():
            path = os.path.join(tools, name)
            with open(path + ".out", "w") as f:
                f.write(output)
            with open(path, "w") as f:
                f.write('#!/bin/sh\nexec cat "$0.out"\n')
            os.chmod(path, 0o755)
        cls.out = os.path.join(cls.tmp.name, "out")
        env = dict(os.environ, PATH=tools + os.pathsep + os.defpath,
                   CLASS_DUMP=os.path.join(tools, "class-dump"))
        cls.result = subprocess.run([sys.executable, STUB_GEN, BINARY, cls.out], env=env,
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def setUp(self):
        self.assertEqual(self.result.returncode, 0, self.result.stderr)

    def read(self, name):
        return without_copyright(os.path.join(self.out, name))

    def test_file_names(self):
        files = {os.path.relpath(os.path.join(root, name), self.out)
                 for root, _, names in os.walk(self.out) for name in names}
        expected = {"CMakeLists.txt", "include/Fake/Fake.h", "src/Fake.m"}
        expected.update("include/Fake/%s.h" % name for name in PROTOCOLS + CLASSES)
        expected.update("src/%s.m" % name for name in CLASSES)
        self.assertEqual(files, expected)

    def test_warnings(self):
        warnings = [line for line in self.result.stderr.splitlines() if line.startswith("warning: ")]
        self.assertEqual(warnings, ["warning: no stub for: " + line for line in UNUSABLE])

    def test_system_protocols(self):
        skipped = [line for line in self.result.stderr.splitlines() if line.startswith("skipped ")]
        self.assertEqual(skipped, ["skipped system protocol: " + name for name in SYSTEM_PROTOCOLS])

    def test_protocols(self):
        for name in PROTOCOLS:
            self.assertEqual(self.read("include/Fake/%s.h" % name),
                             "#include <Foundation/Foundation.h>\n\n@protocol %s\n\n@end\n" % name)

    def test_classes(self):
        for name in CLASSES:
            self.assertEqual(self.read("include/Fake/%s.h" % name),
                             "#include <Foundation/Foundation.h>\n\n@interface %s : NSObject\n\n@end\n" % name)
            source = self.read("src/%s.m" % name)
            self.assertIn("#import <Fake/%s.h>\n" % name, source)
            self.assertIn("@implementation %s\n\n" % name, source)
            self.assertIn("forwardInvocation", source)

    def test_umbrella_header(self):
        imports = [line for line in self.read("include/Fake/Fake.h").splitlines() if line.startswith("#import <Fake/")]
        self.assertEqual(imports, ["#import <Fake/%s.h>" % name for name in PROTOCOLS + CLASSES])

    def test_cmake_sources(self):
        sources = [line.strip() for line in self.read_cmake().splitlines() if line.strip().startswith("src/")]
        self.assertEqual(sources, ["src/Fake.m"] + ["src/%s.m" % name for name in CLASSES])

    def read_cmake(self):
        with open(os.path.join(self.out, "CMakeLists.txt")) as f:
            return f.read()


if __name__ == "__main__":
    unittest.main()
