#!/usr/bin/env python3
# Host test: the compile and link helpers of cmake/ keep each path whole when the source and build paths
# contain a space, and leave out the host's LDFLAGS. The real modules build a small project there; a stand-in
# records the arguments.
# usage: python3 tests/cmake-link-paths.py [REPO_ROOT]     (CMAKE selects cmake)
import json, os, shutil, subprocess, sys, tempfile

RECORDER = '''#!/usr/bin/env python3
import json, sys
with open({log!r}, 'a') as log:
    log.write(json.dumps(sys.argv[1:]) + '\\n')
open(sys.argv[2], 'w').close()
'''

PROJECT = '''cmake_minimum_required(VERSION 3.13)
project(t C)
set(rec "\\"${CMAKE_BINARY_DIR}/record\\"")
set(CMAKE_C_COMPILE_OBJECT "${rec} compile <OBJECT> <FLAGS>")
foreach(rule CREATE_SHARED_LIBRARY LINK_EXECUTABLE CREATE_STATIC_LIBRARY)
    set(CMAKE_C_${rule} "${rec} link <TARGET> <LINK_FLAGS> <LINK_LIBRARIES>")
endforeach()
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
set(DARLING_ARCHS i386 x86_64)
set(DARLING_SWIFT_FRAMEWORKS Combine)
set(DARLING_ARCHS_64BIT x86_64)
set(APPLE_TARGET_TRIPLET_PRIMARY x86_64-apple-darwin20)
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0)
set(NO_DSYM TRUE)
set(_pie_flag -pie)
include(macho_linker_flags)
include(darling_static_lib)
include(darling_exe)
include(darling_bundle)
foreach(tool lipo ranlib ${APPLE_TARGET_TRIPLET_PRIMARY}-ar ${APPLE_TARGET_TRIPLET_PRIMARY}-ld crt1.10.6)
    add_custom_target(${tool})
endforeach()
add_library(system INTERFACE)
add_darling_library(shared a.c)
reexport(shared system "${CMAKE_BINARY_DIR}/reexported.dylib")
add_darling_executable(program a.c)
add_darling_static_library(archive SOURCES a.c)
add_darling_bundle(bundle "${CMAKE_BINARY_DIR}/loader" a.c)
add_darling_object_library(objects a.c)
add_library(fat SHARED a.c)
make_fat(fat)
add_darling_executable(both ARCHS i386 x86_64 SOURCES a.c)
add_circular(below SOURCES a.c)
add_circular(above SOURCES a.c UPWARD below)
'''

def record(modules, source, generator):
    """Builds the project under source with the modules directory; returns the recorded argument lists."""
    build = os.path.join(source, 'build')
    log = os.path.join(build, 'args.jsonl')
    shutil.copytree(modules, os.path.join(source, 'cmake'))
    os.makedirs(build)
    os.makedirs(os.path.join(source, 'src/external/swift'))
    for path, text in (('CMakeLists.txt', PROJECT), ('a.c', ''), ('src/external/swift/libswiftExtra.dylib', ''),
                       ('build/record', RECORDER.format(log=log))):
        with open(os.path.join(source, path), 'w') as f:
            f.write(text)
    os.chmod(os.path.join(build, 'record'), 0o755)
    cmake = os.environ.get('CMAKE', 'cmake')
    env = {k: v for k, v in os.environ.items() if k not in ('CFLAGS', 'CXXFLAGS', 'CPPFLAGS')}
    env['LDFLAGS'] = '-Wl,--as-needed'
    for command in ([cmake, '-G', generator, '-S', source, '-B', build], [cmake, '--build', build]):
        done = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        if done.returncode:
            sys.exit('%s failed:\n%s' % (' '.join(command), done.stdout[-3000:]))
    with open(log) as f:
        return [json.loads(line) for line in f]

def check(calls, source, generator):
    args = [a for c in calls for a in c]
    left, right = os.path.basename(source).split(' ', 1)
    split = [a for a in args if (right in a and source not in a) or a.endswith('/' + left)]
    if split:
        sys.exit('[%s] split arguments, %d of %d, first: %r' % (generator, len(split), len(args), split[:4]))
    if '-Wl,--as-needed' in args:
        sys.exit("[%s] the host's LDFLAGS reached a Mach-O link" % generator)
    if '-pie' not in args:
        sys.exit('[%s] the executables lost -pie' % generator)
    build = source + '/build'
    misc = build + '/src/external/cctools-port/cctools/misc/'
    crt = build + '/src/external/csu/CMakeFiles/crt1.10.6.dir/start.S.o'
    for wanted in (misc, crt, '-Wl,-bundle_loader,%s/loader' % build, '-Wl,-reexport_library,%s/reexported.dylib' % build):
        if wanted not in args:
            sys.exit('[%s] missing argument %r' % (generator, wanted))
    if sum(a.startswith('-Wl,-dylib_file,') and source in a for a in args) < 160:
        sys.exit('[%s] the -dylib_file arguments are missing' % generator)
    if not any(a.startswith('-Wl,-upward_library,' + build) for a in args):
        sys.exit('[%s] the upward library is missing' % generator)
    # the object library, make_fat() and the two-slice executable each name the directory of lipo
    for target in ('objects.dir', 'fat.dir', 'both.dir'):
        if not any(c[0] == 'compile' and target in c[1] and misc in c for c in calls):
            sys.exit('[%s] %s was compiled without %r' % (generator, target, misc))


def check_include(root):
    """src/CMakeLists.txt drops LDFLAGS after the Linux programs and before the first Mach-O unit; the top level sets -pie."""
    with open(os.path.join(root, 'src/CMakeLists.txt')) as f:
        text = f.read()
    places = [text.find(t) for t in ('\nif (NOT DARLING_BUILD_MACHO)', '\ninclude(macho_linker_flags)', '\ndarling_add_unit(')]
    if -1 in places or places != sorted(places):
        sys.exit('src/CMakeLists.txt does not include macho_linker_flags where the Mach-O part starts: %r' % places)
    with open(os.path.join(root, 'CMakeLists.txt')) as f:
        if 'set(_pie_flag "-pie")' not in f.read():
            sys.exit('CMakeLists.txt does not set the _pie_flag that macho_linker_flags uses')


def main():
    root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..'))
    check_include(root)
    generators = ['Unix Makefiles'] + (['Ninja'] if shutil.which('ninja') else [])
    with tempfile.TemporaryDirectory(prefix='link paths ') as tmp:
        for i, generator in enumerate(generators):
            source = os.path.join(os.path.realpath(tmp), 'dir_left dir_right_%d' % i)
            check(record(os.path.join(root, 'cmake'), source, generator), source, generator)
    print('PASS: compile and link helpers keep paths with spaces whole and drop LDFLAGS (%s)' % ', '.join(generators))


if __name__ == '__main__':
    main()
