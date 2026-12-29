#!/usr/bin/env python3
# Host test: mig() (cmake/mig.cmake) passes every include directory and definition as one argument when the
# source and build paths contain a space, its depfile is read back, and make can run it for several targets at once. The real mig.cmake is used by a small project in such a directory;
# build-mig and the C compiler are stand-ins that record their arguments.
# usage: python3 tests/cmake-mig-paths.py [REPO_ROOT]     (CMAKE selects cmake)
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time

CMAKE = os.environ.get('CMAKE', 'cmake')

RECORDER = '''#!/usr/bin/env python3
import json, os, sys, time
args = sys.argv[1:]
with open({log!r}, 'a') as log:
    log.write(json.dumps([{name!r}] + args) + '\\n')
for flag in ('-user', '-header', '-server', '-sheader', '-xtracemig'):
    if flag in args:
        open(args[args.index(flag) + 1], 'w').close()
if args[-1].endswith('/shared.defs') and '-user' in args:
    # fails when another run is writing to the same directory
    busy = args[args.index('-user') + 1] + '.busy'
    os.mkdir(busy)
    time.sleep(0.5)
    os.rmdir(busy)
if '-user' in args and os.environ.get('MIG_FAILS'):
    sys.exit(1)
if '-MF' in args:
    # a depfile as a compiler writes it: -MQ escapes the target, -MT takes it as it is
    escape = lambda path: path.replace(' ', '\\\\ ')
    target = escape(args[args.index('-MQ') + 1]) if '-MQ' in args else args[args.index('-MT') + 1]
    included = args[-1].rsplit('/', 1)[0] + '/included.defs'
    with open(args[args.index('-MF') + 1], 'w') as depfile:
        depfile.write('%s: %s %s\\n' % (target, escape(args[-1]), escape(included)))
'''

PROJECT = '''cmake_minimum_required(VERSION 3.13)
project(t NONE)
set(CMAKE_C_COMPILER "${CMAKE_BINARY_DIR}/record-cc")
set(APPLE_ARCH_PRIMARY x86_64)
set(APPLE_TARGET_TRIPLET_PRIMARY x86_64-apple-darwin20)
set(MIG_NO_XTRACE TRUE)
add_custom_target(migexe)
add_custom_target(migcom)
include("${CMAKE_SOURCE_DIR}/cmake/mig.cmake")
add_subdirectory(flags)
add_subdirectory(none)
add_subdirectory(shared)
'''

FLAGS = '''include_directories("${CMAKE_CURRENT_SOURCE_DIR}/first dir" "${CMAKE_CURRENT_BINARY_DIR}/second"
    "$<$<BOOL:1>:${CMAKE_SOURCE_DIR}/from genex>")
add_compile_definitions(PLAIN VALUE=1 "$<$<BOOL:1>:FROM_GENEX>")
mig(a.defs -novouchers)
add_custom_target(flags ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/aUser.c")
'''

NONE = '''mig(b.defs)
add_custom_target(none ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/bUser.c")
'''

# more than one target compiles the stubs of a .defs file, and none of them waits for another
SHARED = '''mig(shared.defs)
foreach(kind User Server XtraceMig)
    add_custom_target(compile${kind} ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/shared${kind}.c")
endforeach()
'''


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)


def record(cmake_dir, source, generator):
    """Configures and builds the project under source; returns the recorded argument lists."""
    build = os.path.join(source, 'build')
    log = os.path.join(build, 'args.jsonl')
    os.makedirs(os.path.join(source, 'cmake'))
    for name in ('mig.cmake', 'mig-generate.sh'):
        shutil.copy(os.path.join(cmake_dir, name), os.path.join(source, 'cmake'))
    write(os.path.join(source, 'CMakeLists.txt'), PROJECT)
    write(os.path.join(source, 'flags', 'CMakeLists.txt'), FLAGS)
    write(os.path.join(source, 'flags', 'a.defs'), '')
    write(os.path.join(source, 'flags', 'included.defs'), '')
    write(os.path.join(source, 'none', 'included.defs'), '')
    write(os.path.join(source, 'none', 'CMakeLists.txt'), NONE)
    write(os.path.join(source, 'none', 'b.defs'), '')
    write(os.path.join(source, 'shared', 'CMakeLists.txt'), SHARED)
    write(os.path.join(source, 'shared', 'shared.defs'), '')
    write(os.path.join(source, 'shared', 'included.defs'), '')
    for tool, name in (('build-mig', 'mig'), ('record-cc', 'cc')):
        write(os.path.join(build, tool), RECORDER.format(log=log, name=name))
        os.chmod(os.path.join(build, tool), 0o755)
    run([CMAKE, '-G', generator, '-S', source, '-B', build])
    run([CMAKE, '--build', build, '--parallel', '4'])
    if not os.path.exists(log):
        sys.exit('neither build-mig nor the compiler was run')
    return calls_of(log)


def run(command):
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    if done.returncode:
        sys.exit('%s failed:\n%s' % (' '.join(command), done.stdout))


def calls_of(log):
    with open(log) as f:
        return [json.loads(line) for line in f]


def check_depfiles(source):
    """A second build runs nothing; touching an included .defs file regenerates its stubs, which keep their
    timestamps when they come out the same. A failure of MIG fails the build."""
    build = os.path.join(source, 'build')
    log = os.path.join(build, 'args.jsonl')
    stub = os.path.join(build, 'flags', 'aUser.c')
    generated = os.stat(stub).st_mtime_ns
    failures = []
    for label, want in (('second build', 0), ('after touching an included file', 2)):
        if want:
            later = os.path.getmtime(log) + 2
            time.sleep(2.1)
            os.utime(os.path.join(source, 'flags', 'included.defs'), (later, later))
        before = len(calls_of(log))
        run([CMAKE, '--build', build])
        ran = len(calls_of(log)) - before
        if ran != want:
            failures.append('%s: %d tool runs, expected %d' % (label, ran, want))
    if os.stat(stub).st_mtime_ns != generated:
        failures.append('a stub that did not change was written again')
    time.sleep(0.1)
    os.utime(os.path.join(source, 'flags', 'included.defs'))
    if subprocess.run([CMAKE, '--build', build], env=dict(os.environ, MIG_FAILS='1'), stdout=subprocess.DEVNULL,
                      stderr=subprocess.DEVNULL).returncode == 0:
        failures.append('the build passed although MIG failed')
    return failures


def check_partial(script, tmp):
    """Stops mig-generate.sh at each file it puts in place: what another target can read by then is a whole file, and
    the user source, which tells make that the rule is done, is new only when all the others are."""
    names = ['xUser.c', 'x.h', 'xServer.c', 'xServer.h', 'xXtraceMig.c']
    old, new = 'old\n' * 9, 'new\n' * 9
    tools = os.path.join(tmp, 'tools')
    count = os.path.join(tmp, 'count')
    stop = '#!/bin/sh\necho >> "$COUNT"\n[ $(wc -l < "$COUNT") = "$STOP_AT" ] || exec %s "$@"\n%sexit 1\n'
    half = 'for to; do from=${last-}; last=$to; done\nhead -c 10 "$from" > "$to"\n'
    write(os.path.join(tools, 'cp'), stop % (shutil.which('cp'), half))
    write(os.path.join(tools, 'mv'), stop % (shutil.which('mv'), ''))
    write(os.path.join(tools, 'mig'), '#!/bin/sh\nwhile [ $# -gt 0 ]; do printf %%s "%s" > "$2"; shift 2; done\n' % new)
    for tool in os.listdir(tools):
        os.chmod(os.path.join(tools, tool), 0o755)
    failures = []
    for before in (None, old):
        for stop_at in range(1, len(names) + 1):
            out = os.path.join(tmp, 'out %s %d' % ('old' if before else 'none', stop_at))
            os.makedirs(out)
            for name in names if before else ():
                write(os.path.join(out, name), before)
            write(count, '')
            env = dict(os.environ, PATH=tools + os.pathsep + os.environ['PATH'], COUNT=count, STOP_AT=str(stop_at))
            code = subprocess.run(['sh', script, os.path.join(tmp, 'mig.tmp'), out] + names + [os.path.join(tools, 'mig')],
                                  env=env).returncode
            found = {}
            for name in names:
                path = os.path.join(out, name)
                found[name] = open(path).read() if os.path.exists(path) else None
            label = 'stopped at file %d, %s' % (stop_at, 'old files there' if before else 'no files there')
            if code == 0:
                failures.append(label + ': the script did not stop')
            failures += ['%s: %s is half written' % (label, n) for n in names if found[n] not in (before, new)]
            if found[names[0]] != before and any(found[n] != new for n in names[1:]):
                failures.append(label + ': the user source is there before the other files')
    return failures


def check(calls, source):
    failures = []
    flags = ['-DPLAIN', '-DVALUE=1', '-DFROM_GENEX',
             '-I%s/flags/first dir' % source, '-I%s/build/flags/second' % source,
             '-I%s/from genex' % source]
    for name, defs in (('mig', 'a.defs'), ('cc', 'a.defs'), ('mig', 'b.defs'), ('cc', 'b.defs')):
        found = [c for c in calls if c[0] == name and c[-1].endswith('/' + defs)]
        if len(found) != 1:
            failures.append('%s ran %d times for %s' % (name, len(found), defs))
            continue
        args = found[0][1:-1]
        got = [a for a in args if a.startswith(('-D', '-I')) and a != '-D__MACH30__']
        want = list(flags) if defs == 'a.defs' else []
        if name == 'cc':
            # the depfile run names the directory of the .defs file as a separate argument
            want.append('-I')
            directory = 'flags' if defs == 'a.defs' else 'none'
            if args[-2:] != ['-I', '%s/%s' % (source, directory)]:
                failures.append('cc %s: ends with %r' % (defs, args[-2:]))
        if got != want:
            failures.append('%s %s:\n  got  %r\n  want %r' % (name, defs, got, want))
    return failures


def main():
    root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), '..'))
    generators = ['Unix Makefiles'] + (['Ninja'] if shutil.which('ninja') else [])
    with tempfile.TemporaryDirectory(prefix='mig partial ') as tmp:
        failures = check_partial(os.path.join(root, 'cmake', 'mig-generate.sh'), tmp)
    with tempfile.TemporaryDirectory(prefix='mig paths ') as tmp:
        for i, generator in enumerate(generators):
            source = os.path.join(os.path.realpath(tmp), 'dar ling %d' % i)
            try:
                calls = record(os.path.join(root, 'cmake'), source, generator)
            except SystemExit as error:
                failures.append('[%s] %s' % (generator, error))
                continue
            failures += ['[%s] %s' % (generator, f) for f in check(calls, source) + check_depfiles(source)]
    if failures:
        sys.exit('\n'.join(failures))
    print('PASS: mig() keeps paths with spaces whole and can run for several targets at once (%s)' % ', '.join(generators))


if __name__ == '__main__':
    main()
