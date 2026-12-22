# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers
"""Sources of a placeholder framework from its json. The CMake and header shape follows
tools/darling-tier1-stub-gen:258-310; that script reads Mach-O and is not importable."""
import os

from tbd import Fail

LICENSE_C = "// SPDX-License-Identifier: GPL-3.0-only\n// Copyright (C) 2026 Darling Developers\n\n"
LICENSE_CMAKE = "# SPDX-License-Identifier: GPL-3.0-only\n# Copyright (C) 2026 Darling Developers\n\n"
FUNCS_PER_FILE = 400


def padded(version):
    if version is None:
        return "1.0.0"
    parts = str(version).split(".")
    return ".".join((parts + ["0", "0"])[:3])


def dependencies(j):
    deps = ["system", "darlingstubs"]
    if j["classes"]:
        deps += ["objc", "Foundation"]
    if j["strings"]:
        deps.append("CoreFoundation")
    return list(dict.fromkeys(deps))


def cmake_framework(j, sources, deps):
    parent = '\n\tPARENT "%s"' % j["parent"] if j["parent"] else ""
    return LICENSE_CMAKE + """project({n})

set(DYLIB_COMPAT_VERSION "{compat}")
set(DYLIB_CURRENT_VERSION "{cur}")

set(FRAMEWORK_VERSION "{v}")

# The names come from 64-bit SDK stubs, and the runtime they call is 64-bit only.
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework({n}
	CURRENT_VERSION
	PRIVATE{parent}
	VERSION ${{FRAMEWORK_VERSION}}

	SOURCES
{src}

	DEPENDENCIES
{deps}
)
""".format(n=j["name"], compat=padded(j["compat_version"]), cur=padded(j["current_version"]), v=j["framework_version"],
           parent=parent, src="\n".join("\t\t" + s for s in sources), deps="\n".join("\t\t" + d for d in deps))


def target_name(j):
    return j["name"][3:] if j["kind"] == "dylib" and j["name"].startswith("lib") else j["name"]


def cmake_dylib(j, sources, deps):
    target = target_name(j)
    install_dir = os.path.dirname(j["install_name"])
    return LICENSE_CMAKE + """project({n})

set(DYLIB_INSTALL_NAME "{inst}")
set(DYLIB_COMPAT_VERSION "{compat}")
set(DYLIB_CURRENT_VERSION "{cur}")

# The names come from 64-bit SDK stubs, and the runtime they call is 64-bit only.
set(DARLING_LIB_64BIT_ONLY TRUE)
add_darling_library({t} SHARED
{src}
)
set(DARLING_LIB_64BIT_ONLY FALSE)

install(TARGETS {t} DESTINATION libexec/darling{dir})

target_link_libraries({t} PRIVATE {deps})
""".format(n=j["name"], inst=j["install_name"], compat=padded(j["compat_version"]), cur=padded(j["current_version"]),
           t=target, src="\n".join("\t" + s for s in sources), dir=install_dir, deps=" ".join(deps))


CLASS_MACRO = """#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \\
	@implementation name \\
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \\
	{ \\
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \\
	} \\
	- (void)forwardInvocation:(NSInvocation *)anInvocation \\
	{ \\
		DarlingStubForwardInvocationLogged(self, anInvocation); \\
	} \\
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \\
	{ \\
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \\
	} \\
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \\
	{ \\
		DarlingStubForwardInvocationLogged(self, anInvocation); \\
	} \\
	@end

"""


def parents_first(classes):
    """Classes ordered so that a superclass of the same framework precedes its subclasses; otherwise as given."""
    by_name = {c["name"]: c for c in classes}
    out, active = {}, set()

    def visit(c):
        if c["name"] in out:
            return
        if c["name"] in active:
            raise Fail("%s: superclass cycle" % c["name"])
        active.add(c["name"])
        if c["superclass"] in by_name:
            visit(by_name[c["superclass"]])
        active.discard(c["name"])
        out[c["name"]] = c

    for c in classes:
        visit(c)
    return list(out.values())


def classes_source(j):
    out = LICENSE_C + CLASS_MACRO
    for c in parents_first(j["classes"]):
        if c["superclass"] is None:
            raise Fail("%s: root class %s is not emitted yet" % (j["name"], c["name"]))
        iv = "".join("\tid %s;\n" % v for v in c["ivars"])
        out += "@interface %s : %s {\n%s}\n@end\nSTUBGEN_CLASS_IMPL(%s)\n" % (c["name"], c["superclass"], iv, c["name"])
    return out


def generate(j):
    """Returns {path relative to the repo root: content} for one framework json."""
    files, sources = {}, []
    base = j["out_dir"]
    weak = set(j["weak"])

    def attr(sym):
        return "__attribute__((weak)) " if sym in weak else ""

    funcs = j["functions"]
    spec = dict(j.get("swift_argspecs", []))
    for i in range(0, len(funcs), FUNCS_PER_FILE):
        part = funcs[i:i + FUNCS_PER_FILE]
        fn = "src/Functions.c" if len(funcs) <= FUNCS_PER_FILE else "src/Functions%d.c" % (i // FUNCS_PER_FILE + 1)
        body = "".join('%sDARLING_STUB_FUNCTION(stub_f%04d, "%s", "%s")\n' % (attr(s), i + k, s, spec.get(s, ""))
                       for k, s in enumerate(part))
        files[base + "/" + fn] = LICENSE_C + "#include <darling-stubs.h>\n\n" + body
        sources.append(fn)
    if j["pointers"] or j["strings"] or j.get("version_numbers", []) or j.get("version_strings", []) \
            or j.get("zero_blobs", []):
        out = LICENSE_C + "#include <stddef.h>\n"
        if j["strings"]:
            out += "#include <CoreFoundation/CoreFoundation.h>\n"
        out += "\n"
        out += "// Zero data and self-named strings: the .tbd lists names only, so values are guesses (see the PR body).\n"
        for k, s in enumerate(j["pointers"]):
            out += '%svoid *stub_p%04d __asm__("%s") = NULL;\n' % (attr(s), k, s)
        for k, s in enumerate(j["strings"]):
            out += '%sconst CFStringRef stub_s%04d __asm__("%s") = CFSTR("%s");\n' % (attr(s), k, s, s[1:])
        # <Name>VersionNumber is a double and <Name>VersionString a char array in the real libraries; the value is not known
        for k, s in enumerate(j.get("version_numbers", [])):
            out += '%sconst double stub_n%04d __asm__("%s") = 0;\n' % (attr(s), k, s)
        for k, s in enumerate(j.get("version_strings", [])):
            out += '%sconst unsigned char stub_v%04d[] __asm__("%s") = "";\n' % (attr(s), k, s)
        if j.get("zero_blobs"):
            out += "// Swift data other than async function pointers: 64 zero bytes, so a reader of a small metadata header stays\n"
            out += "// inside the object. A real use of a Swift type still fails.\n"
        for k, s in enumerate(j.get("zero_blobs", [])):
            out += '%sunsigned char stub_z%04d[64] __asm__("%s") __attribute__((aligned(16))) = {0};\n' % (attr(s), k, s)
        files[base + "/src/Data.c"] = out
        sources.append("src/Data.c")
    if j["classes"]:
        files[base + "/src/Classes.m"] = classes_source(j)
        sources.append("src/Classes.m")
    deps = dependencies(j)
    if j["kind"] == "framework":
        files[base + "/CMakeLists.txt"] = cmake_framework(j, sources, deps)
    else:
        files[base + "/CMakeLists.txt"] = cmake_dylib(j, sources, deps)
    return files


def presence_source(j):
    data = (j["pointers"] + j["strings"] + j.get("version_numbers", []) + j.get("version_strings", [])
            + j.get("zero_blobs", []))
    syms = [s[1:] for s in j["functions"] + data] + ["OBJC_CLASS_$_" + c["name"] for c in j["classes"]]
    names = "".join('\t"%s",\n' % s for s in syms)
    strs = "".join('\t"%s",\n' % s[1:] for s in j["strings"])
    return LICENSE_C + """// Generated by `tools/stubgen/stubgen.py presence %(n)s`: dlsyms every name of %(n)s.
// cc -o presence presence.c -framework CoreFoundation
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

// functions, data and OBJC_CLASS_$_ names
static const char *const symbols[] = {
%(names)s	NULL
};

// self-named CFStrings: the value must equal the name
static const char *const strings[] = {
%(strs)s	NULL
};

int main(void)
{
	void *lib = dlopen("%(inst)s", RTLD_NOW);
	int failures = 0;
	char buf[512];

	if (!lib) {
		fprintf(stderr, "FAIL: %%s\\n", dlerror());
		return 1;
	}
	for (size_t i = 0; symbols[i]; i++) {
		if (!dlsym(lib, symbols[i])) {
			fprintf(stderr, "FAIL: symbol %%s\\n", symbols[i]);
			failures++;
		}
	}
	for (size_t i = 0; strings[i]; i++) {
		CFStringRef *p = dlsym(lib, strings[i]);
		if (!p || !*p || !CFStringGetCString(*p, buf, sizeof(buf), kCFStringEncodingUTF8) || strcmp(buf, strings[i])) {
			fprintf(stderr, "FAIL: string %%s\\n", strings[i]);
			failures++;
		}
	}
	if (failures) {
		return 1;
	}
	puts("PASS");
	return 0;
}
""" % {"n": j["name"], "names": names, "strs": strs, "inst": j["install_name"]}
