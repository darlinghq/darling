#!/usr/bin/env python3
# Writes a copy of a C++ source for the PPC slice, which GCC compiles: g++ takes an array designator only when it names
# the next element, so this fills each gap of a "[number] = ..." table with empty elements. Clang takes the source as is.
import re
import sys

# also the "} name[] = {" that closes the struct type of a table
TABLE = re.compile(r'^[\w \t:*}]+\[[^\]]*\]\s*=\s*\{\s*$')
DESIGNATOR = re.compile(r'^\s*\[\s*(\d+)\s*\]\s*=')


def expand(lines):
    next_index = None  # None outside a table
    for line in lines:
        if next_index is None:
            if TABLE.match(line):
                next_index = 0
        elif line.strip() == '};':
            next_index = None
        else:
            match = DESIGNATOR.match(line)
            if match:
                index = int(match.group(1))
                if index < next_index:
                    sys.exit(f'designator [{index}] is out of order')
                for gap in range(next_index, index):
                    yield f'\t[{gap}] = {{}},\n'
                next_index = index + 1
        yield line


source, output = sys.argv[1:]
with open(source) as f:
    text = list(expand(f))
with open(output, 'w') as f:
    f.write(f'#line 1 "{source}"\n')
    f.writelines(text)
