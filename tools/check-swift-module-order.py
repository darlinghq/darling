#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Finds Swift compiles that read a module of the build without waiting for it.
#
# A compile takes the overlay of an SDK framework it imports if that module is built by then, and takes the framework
# without it if it is not. A missing dependency therefore goes unnoticed in a build tree that has the module from
# before, and fails (or silently compiles something else) in a build from a clean tree.
#
# usage: check-swift-module-order.py <build dir> [<build dir with the recorded dependencies>]
#
# Needs a Ninja build. What each compile read comes from ninja's record of a finished build, what it waits for from
# build.ninja. To check a change, configure a second, fresh build directory and pass the finished one as the second
# argument; nothing has to be built again. Exits with 1 if something is missing.
import os
import re
import subprocess
import sys


def relative(path, root):
    return os.path.relpath(os.path.normpath(path if os.path.isabs(path) else os.path.join(root, path)), root)


def read_graph(build):
    """Returns the inputs of each output, and all outputs of the edge that makes it."""
    inputs, siblings = {}, {}
    with open(os.path.join(build, 'build.ninja')) as f:
        text = f.read().replace('$\n', ' ')
    words = re.compile(r'(?:\$.|[^ ])+')

    def path(word):
        return relative(re.sub(r'\$(.)', r'\1', word), build)

    for line in text.split('\n'):
        match = re.match(r'build ((?:\$.|[^:$])*):(.*)', line)
        if not match:
            continue
        outputs = [path(w) for w in words.findall(match[1]) if w != '|']
        # The first word after the colon is the rule; "|", "||" and "|@" separate the kinds of inputs.
        needed = [path(w) for w in words.findall(match[2])[1:] if w not in ('|', '||', '|@')]
        for output in outputs:
            inputs[output] = needed
            siblings[output] = outputs
    return inputs, siblings


def waits_for(output, inputs, siblings):
    """Everything that is built before the edge of an output runs."""
    seen, done, todo = set(), set(), [output]
    while todo:
        for needed in inputs.get(todo.pop(), []):
            if needed not in seen:
                seen.add(needed)
                todo.append(needed)
                done.update(siblings.get(needed, [needed]))
    return done | seen


def recorded_dependencies(build):
    """Returns what each Swift compile read, from "ninja -t deps"."""
    log = subprocess.run(['ninja', '-C', build, '-t', 'deps'], capture_output=True, text=True, check=True).stdout
    dependencies, current = {}, None
    for line in log.splitlines():
        if line.startswith('    '):
            if current:
                dependencies[current].append(line.strip())
        elif ': #deps' in line:
            output = line.split(': #deps')[0]
            current = relative(output, build) if '.swift' in output else None
            if current:
                dependencies[current] = []
    return dependencies


def main():
    if len(sys.argv) not in (2, 3):
        sys.exit('usage: %s <build dir> [<build dir with the recorded dependencies>]' % sys.argv[0])
    build = os.path.abspath(sys.argv[1])
    recorded = os.path.abspath(sys.argv[-1])
    inputs, siblings = read_graph(build)
    checked = missing = 0
    for output, read in sorted(recorded_dependencies(recorded).items()):
        if output not in inputs:
            continue
        checked += 1
        modules = {relative(d, recorded) for d in read if d.endswith('.swiftmodule')}
        # Modules outside the build directory come with the toolchain or the sources.
        modules = {m for m in modules if not m.startswith('..')} - set(siblings[output])
        lacking = sorted(os.path.basename(m)[:-len('.swiftmodule')]
                         for m in modules - waits_for(output, inputs, siblings))
        if lacking:
            missing += 1
            print('%s does not wait for: %s' % (output, ' '.join(lacking)))
    if not checked:
        sys.exit('no recorded Swift compile is in the build graph: was %s built with Ninja?' % recorded)
    print('%d Swift compiles checked, %d do not wait for a module they read' % (checked, missing))
    sys.exit(1 if missing else 0)


if __name__ == '__main__':
    main()
