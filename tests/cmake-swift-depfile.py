#!/usr/bin/env python3
# Host test: the step after a Swift compile that merges the dependency files works for a module whose list of them is
# longer than one argument may be, and the command runs again when a listed input changes.
# usage: python3 tests/cmake-swift-depfile.py [REPO_ROOT]     (CMAKE selects cmake)
import os, shutil, subprocess, sys, tempfile

# Linux allows 32 pages for one argument, 128 KiB on x86-64. The build directory has a name of 120 characters.
COUNT = 32 * os.sysconf('SC_PAGE_SIZE') // 120

PROJECT = '''cmake_minimum_required(VERSION 3.20)
project(t NONE)
cmake_policy(SET CMP0116 NEW)
list(APPEND CMAKE_MODULE_PATH "@ROOT@/cmake")
include("@ROOT@/cmake/darling_swift.cmake")
set(files)
foreach(i RANGE 1 @COUNT@)
    list(APPEND files "${CMAKE_BINARY_DIR}/objects/${i}.d")
endforeach()
set(out "${CMAKE_BINARY_DIR}/module.o")
_darling_swift_depfile("${out}.d" "${out}" ${files})
add_custom_command(OUTPUT "${out}"
    COMMAND "@PYTHON@" "${CMAKE_SOURCE_DIR}/compile.py" "${out}" "${CMAKE_BINARY_DIR}/objects" "${CMAKE_SOURCE_DIR}"
    ${_darling_swift_depfile_command}
    ${_darling_swift_depfile_args}
    VERBATIM)
add_custom_target(module ALL DEPENDS "${out}")
'''

# Stands in for swiftc: every dependency file names a header of its own, the last one with a space in its name.
COMPILE = '''import os, sys
out, objects, headers = sys.argv[1:]
os.makedirs(objects, exist_ok=True)
for i in range(1, @COUNT@ + 1):
    name = 'last header.h' if i == @COUNT@ else 'h%d.h' % i
    with open('%s/%d.d' % (objects, i), 'w') as f:
        f.write('%d.o : %s\\n' % (i, os.path.join(headers, name).replace(' ', '\\\\ ')))
with open(out, 'a') as f:
    f.write('compiled\\n')
'''


def check(root, work, generator):
    cmake = os.environ.get('CMAKE', 'cmake')
    source = os.path.join(work, 'source')
    build = os.path.join(work, 'b' * 120)
    os.makedirs(source)
    values = {'@ROOT@': root, '@COUNT@': str(COUNT), '@PYTHON@': sys.executable}
    for name, text in (('CMakeLists.txt', PROJECT), ('compile.py', COMPILE)):
        for key, value in values.items():
            text = text.replace(key, value)
        with open(os.path.join(source, name), 'w') as f:
            f.write(text)
    headers = [os.path.join(source, 'h%d.h' % i) for i in range(1, COUNT)] + [os.path.join(source, 'last header.h')]
    for header in headers:
        open(header, 'w').close()

    def run(*args):
        result = subprocess.run([cmake, *args], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if result.returncode:
            sys.exit('FAIL (%s): cmake %s\n%s' % (generator, args[0], result.stdout[-1500:]))

    def compiled():
        with open(os.path.join(build, 'module.o')) as f:
            return len(f.readlines())

    run('-G', generator, '-S', source, '-B', build)
    for expected, header in ((1, None), (1, None), (2, headers[0]), (3, headers[-1])):
        if header:
            later = os.stat(os.path.join(build, 'module.o')).st_mtime + 5
            os.utime(header, (later, later))
        run('--build', build)
        if compiled() != expected:
            sys.exit('FAIL (%s): %d compiles instead of %d after a change of %s' % (generator, compiled(), expected, header))
        if header:
            os.utime(header, (0, 0))
    print('PASS: ' + generator)


root = os.path.realpath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..'))
generators = [g for g, tool in (('Unix Makefiles', 'make'), ('Ninja', 'ninja')) if shutil.which(tool)]
if not generators:
    sys.exit('neither make nor ninja found')
for generator in generators:
    with tempfile.TemporaryDirectory() as work:
        check(root, work, generator)
